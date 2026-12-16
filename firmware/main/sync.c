#include "sync.h"

#include <string.h>

#include "ble.h"
#include "button_fsm.h"
#include "codec.h"
#include "crc32.h"
#include "dconfig.h"
#include "devtime.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "hal_pins.h"
#include "notes.h"
#include "nvs.h"
#include "ota.h"
#include "power.h"
#include "proto.h"
#include "recorder.h"
#include "storage.h"
#include "timebase.h"

static const char *TAG = "sync";

#define LIST_SCRATCH 127

static SemaphoreHandle_t s_mutex; /* ein Rahmen nach dem anderen (USB und BLE) */
static proto_parser_t s_usb_parser;
static proto_parser_t s_ble_parser;
static sync_write_fn s_ble_write;
static sync_write_fn s_usb_write;
static timebase_t s_tb;
static dconfig_t s_cfg;
static uint8_t s_resp[PROTO_MAX_FRAME];
static proto_list_entry_t s_scratch[LIST_SCRATCH];
static uint8_t s_crc_buf[1024];

static uint32_t now_ms(void)
{
    return devtime_ms();
}

static uint8_t map_err(int err)
{
    switch (err) {
    case DLOG_OK:
        return PROTO_ST_OK;
    case DLOG_ERR_NOT_FOUND:
        return PROTO_ST_NOT_FOUND;
    case DLOG_ERR_ARG:
        return PROTO_ST_BAD_ARG;
    default:
        return PROTO_ST_IO_ERROR;
    }
}

/* ---------- Backend ---------- */

static uint8_t be_hello(void *c, proto_hello_t *h)
{
    (void)c;
    *h = (proto_hello_t){
        .proto = PROTO_VERSION,
        .fw = FW_BUILD,
        .boot_id = storage_boot_id(),
        .rtc_ms = now_ms(),
        .time_state = tb_state(&s_tb, storage_boot_id()),
        .codec = codec_active(),
        .max_payload = PROTO_MAX_PAYLOAD,
    };
    return PROTO_ST_OK;
}

static uint8_t be_set_time(void *c, uint64_t unix_ms, uint8_t *ts)
{
    (void)c;
    tb_add_anchor(&s_tb, storage_boot_id(), now_ms(), unix_ms);
    uint8_t blob[TB_BLOB_SIZE];
    tb_save(&s_tb, blob);
    nvs_handle_t h = storage_nvs();
    if (h) {
        nvs_set_blob(h, "timebase", blob, sizeof blob);
        nvs_commit(h);
    }
    *ts = tb_state(&s_tb, storage_boot_id());
    ESP_LOGI(TAG, "SET_TIME unix_ms=%llu", (unsigned long long)unix_ms);
    return PROTO_ST_OK;
}

static uint8_t be_status(void *c, proto_status_t *s)
{
    (void)c;
    dlog_stats_t st;
    storage_lock();
    rlog_stats(storage_log(), &st);
    uint32_t recs = rlog_rec_count(storage_log());
    storage_unlock();
    *s = (proto_status_t){
        .sectors_total = (uint16_t)st.total,
        .sectors_used = (uint16_t)st.used,
        .sectors_free = (uint16_t)(st.erased + st.free),
        .recs = (uint16_t)recs,
        .recording = recorder_busy(),
        .battery_pct = power_battery_percent(),
        .uptime_s = (uint32_t)(esp_timer_get_time() / 1000000),
        .flags = (uint8_t)((power_imu_fallback() ? PROTO_STATUS_F_IMU_FALLBACK : 0) |
                           (power_battery_low() ? PROTO_STATUS_F_BATTERY_LOW : 0) |
                           (tb_state(&s_tb, storage_boot_id()) ? PROTO_STATUS_F_TIME_SYNCED : 0) |
                           (notes_open() ? PROTO_STATUS_F_NOTE_OPEN : 0) |
                           (power_charging() ? PROTO_STATUS_F_CHARGING : 0)),
        .sleep_mode = s_cfg.sleep_mode,
    };
    return PROTO_ST_OK;
}

static uint8_t be_list(void *c, uint32_t after, uint8_t max, proto_list_entry_t *out,
                       uint8_t *count)
{
    (void)c;
    *count = 0;
    storage_lock();
    dlog_rec_info_t info;
    while (*count < max && rlog_rec_next(storage_log(), after, &info) == DLOG_OK) {
        if (notes_hides(info.note_id)) {
            after = info.rec_id; /* Segment der offenen Notiz: erst nach dem Abschluss melden */
            continue;
        }
        uint64_t unix_ms = 0;
        uint8_t flags = tb_estimate(&s_tb, info.meta.boot_id, info.meta.rtc_ms, &unix_ms);
        out[*count] = (proto_list_entry_t){
            .rec_id = info.rec_id,
            .bytes = info.bytes,
            .frames = info.frames,
            .boot_id = info.meta.boot_id,
            .rtc_ms = info.meta.rtc_ms,
            .unix_s = (uint32_t)(unix_ms / 1000),
            .codec = info.meta.codec,
            .time_flags = flags,
            .preskip = info.meta.codec == CODEC_OPUS ? codec_opus_preskip_48k() : 0,
            .chunks = info.chunks,
            .note_off = (uint16_t)(info.rec_id - info.note_id),
        };
        after = info.rec_id;
        (*count)++;
    }
    storage_unlock();
    return PROTO_ST_OK;
}

static uint8_t be_read(void *c, uint32_t rec, uint32_t off, uint8_t *buf, uint16_t len,
                       uint16_t *got)
{
    (void)c;
    uint32_t g = 0;
    storage_lock();
    dlog_rec_info_t info;
    int err = rlog_rec_find(storage_log(), rec, &info);
    if (err == DLOG_OK && off < info.bytes) {
        err = rlog_read(storage_log(), rec, off, buf, len, &g);
    }
    storage_unlock();
    *got = (uint16_t)g;
    return map_err(err);
}

static uint8_t be_commit(void *c, uint32_t rec, uint32_t crc)
{
    (void)c;
    storage_lock();
    dlog_rec_info_t info;
    int err = rlog_rec_find(storage_log(), rec, &info);
    uint32_t cc = CRC32_INIT, off = 0, g = 0;
    while (err == DLOG_OK && off < info.bytes) {
        err = rlog_read(storage_log(), rec, off, s_crc_buf, sizeof s_crc_buf, &g);
        if (g == 0) {
            break;
        }
        cc = crc32_update(cc, s_crc_buf, g);
        off += g;
    }
    uint8_t st = map_err(err);
    if (st == PROTO_ST_OK) {
        if (crc32_final(cc) != crc || off != info.bytes) {
            st = PROTO_ST_CRC_MISMATCH;
        } else {
            st = map_err(rlog_mark_synced(storage_log(), rec));
        }
    }
    storage_unlock();
    ESP_LOGI(TAG, "COMMIT rec=%lu st=%u", (unsigned long)rec, st);
    return st;
}

static uint8_t be_discard(void *c, uint32_t rec)
{
    (void)c;
    storage_lock();
    int err = rlog_mark_discarded(storage_log(), rec);
    storage_unlock();
    return map_err(err);
}

static void cfg_store(uint16_t key, int32_t v)
{
    nvs_handle_t h = storage_nvs();
    if (h) {
        char name[8] = {'c', 'f', 'g', (char)('0' + key % 10), 0};
        nvs_set_i32(h, name, v);
        nvs_commit(h);
    }
}

static uint8_t be_cfg_get(void *c, uint16_t key, int32_t *v)
{
    (void)c;
    return dcfg_get(&s_cfg, key, v);
}

static uint8_t be_cfg_set(void *c, uint16_t key, int32_t *v)
{
    (void)c;
    uint8_t st = dcfg_set(&s_cfg, key, v);
    if (st == PROTO_ST_OK) {
        cfg_store(key, *v);
        ESP_LOGI(TAG, "CONFIG key=%u value=%ld", key, (long)*v);
    }
    return st;
}

static uint8_t be_ota_begin(void *c, uint32_t size, const uint8_t *sha, uint32_t *offset)
{
    (void)c;
    return ota_hal_begin(size, sha, offset);
}
static uint8_t be_ota_data(void *c, uint32_t offset, const uint8_t *d, uint16_t len, uint32_t *next)
{
    (void)c;
    return ota_hal_data(offset, d, len, next);
}
static uint8_t be_ota_end(void *c)
{
    (void)c;
    return ota_hal_end();
}
static uint8_t be_ota_abort(void *c)
{
    (void)c;
    return ota_hal_abort();
}

static uint8_t be_battery_full(void *c, uint8_t *pct)
{
    (void)c;
    *pct = power_battery_set_full();
    return PROTO_ST_OK;
}
/* Task_26: manueller Sync am Handy/CLI schließt die offene Notiz ab. Läuft gerade ein Segment
 * (Aufnahme oder Schreiben), gehört es noch dazu: BUSY, die Gegenseite fragt erneut. */
static uint8_t be_note_close(void *c)
{
    (void)c;
    if (recorder_finalizing()) {
        return PROTO_ST_BUSY;
    }
    notes_close("sync");
    return PROTO_ST_OK;
}

static uint8_t be_unpair(void *c)
{
    (void)c;
    ble_forget_all();
    return PROTO_ST_OK;
}

static const proto_backend_t k_backend = {
    NULL,       be_hello,     be_set_time,     be_status,  be_list,       be_read,
    be_commit,  be_discard,   be_cfg_get,      be_cfg_set, be_ota_begin,  be_ota_data,
    be_ota_end, be_ota_abort, be_battery_full, be_unpair,  be_note_close,
};

/* ---------- Transport ---------- */

static void handle(const proto_frame_t *f, sync_write_fn write)
{
    size_t n = proto_dispatch(&k_backend, f, s_resp, sizeof s_resp, s_scratch, LIST_SCRATCH);
    if (n && write) {
        write(s_resp, n);
    }
}

static void on_usb_frame(void *ctx, const proto_frame_t *f)
{
    (void)ctx;
    handle(f, s_usb_write);
}

bool sync_usb_feed(uint8_t b, sync_write_fn write)
{
    xSemaphoreTake(s_mutex, portMAX_DELAY);
    s_usb_write = write;
    bool r = proto_parser_feed(&s_usb_parser, b);
    xSemaphoreGive(s_mutex);
    return r;
}

static void on_ble_frame(void *ctx, const proto_frame_t *f)
{
    (void)ctx;
    handle(f, s_ble_write);
}

bool sync_ble_feed(uint8_t b, sync_write_fn write)
{
    xSemaphoreTake(s_mutex, portMAX_DELAY);
    s_ble_write = write;
    bool r = proto_parser_feed(&s_ble_parser, b);
    xSemaphoreGive(s_mutex);
    return r;
}

static sync_write_fn s_frame_write;
static void on_ext_frame(void *ctx, const proto_frame_t *f)
{
    (void)ctx;
    handle(f, s_frame_write);
}

void sync_handle_frame(const uint8_t *frame, size_t len, sync_write_fn write)
{
    static proto_parser_t p;
    xSemaphoreTake(s_mutex, portMAX_DELAY);
    proto_parser_init(&p, on_ext_frame, NULL);
    s_frame_write = write;
    for (size_t i = 0; i < len; i++) {
        proto_parser_feed(&p, frame[i]);
    }
    xSemaphoreGive(s_mutex);
}

uint32_t sync_hold_ms(void)
{
    return s_cfg.hold_ms;
}

uint32_t sync_note_timeout_min(void)
{
    return s_cfg.note_timeout_min;
}

const dconfig_t *sync_config(void)
{
    return &s_cfg;
}

uint8_t sync_time_state(void)
{
    return tb_state(&s_tb, storage_boot_id());
}

void sync_init(void)
{
    s_mutex = xSemaphoreCreateMutex();
    proto_parser_init(&s_usb_parser, on_usb_frame, NULL);
    proto_parser_init(&s_ble_parser, on_ble_frame, NULL);
    tb_init(&s_tb);
    dcfg_defaults_hw(&s_cfg, HAL_HW_V2 ? PROTO_HW_V2 : PROTO_HW_V1);
    nvs_handle_t h = storage_nvs();
    if (h) {
        uint8_t blob[TB_BLOB_SIZE];
        size_t len = sizeof blob;
        if (nvs_get_blob(h, "timebase", blob, &len) == ESP_OK) {
            tb_load(&s_tb, blob, len);
        }
        for (uint16_t key = DCFG_KEY_HOLD_MS; key <= DCFG_KEY_OPUS_KBPS; key++) {
            char name[8] = {'c', 'f', 'g', (char)('0' + key), 0};
            int32_t v;
            if (nvs_get_i32(h, name, &v) == ESP_OK) {
                dcfg_set(&s_cfg, key, &v);
            }
        }
        uint32_t legacy = 0; /* Task_08 speicherte die Haltezeit als "hold_ms" */
        if (nvs_get_u32(h, "hold_ms", &legacy) == ESP_OK) {
            int32_t v = (int32_t)legacy;
            dcfg_set(&s_cfg, DCFG_KEY_HOLD_MS, &v);
            nvs_erase_key(h, "hold_ms");
            cfg_store(DCFG_KEY_HOLD_MS, v);
        }
    }
    ESP_LOGI(TAG, "anchors=%u hold_ms=%lu sleep_mode=%u imu_thr=%u window=%u s", s_tb.n,
             (unsigned long)s_cfg.hold_ms, s_cfg.sleep_mode, s_cfg.imu_threshold,
             s_cfg.awake_window_s);
}
