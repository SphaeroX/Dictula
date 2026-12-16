#include "storage.h"

#include <stdio.h>
#include <string.h>

#include "crc32.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "hal_nor.h"
#include "hal_sd.h"
#include "nvs.h"
#include "nvs_flash.h"
#include "rtcmem.h"

static const char *TAG = "storage";

#if HAL_HW_V2
#define SD_MAX_RECS 512u          /* nicht synchronisierte Aufnahmen im RAM-Index (~14 KB) */
#define SD_IDLE_OFF_US 10000000LL /* SD-NAND nach 10 s ohne Zugriff abschalten */
static sdlog_t s_log;
static sdlog_rec_t s_recs[SD_MAX_RECS];
static int64_t s_sd_last_us;
#else
static dlog_t s_log;
static dlog_sector_t s_idx[HAL_NOR_SIZE / HAL_NOR_SECTOR];
#endif
static SemaphoreHandle_t s_lock;
static uint32_t s_boot_id;
static nvs_handle_t s_nvs;

#if HAL_HW_V2
static int sd_read(void *ctx, uint32_t lba, void *b, uint32_t n)
{
    (void)ctx;
    return hal_sd_read(lba, b, n) == ESP_OK ? 0 : -1;
}

static int sd_write(void *ctx, uint32_t lba, const void *b, uint32_t n)
{
    (void)ctx;
    return hal_sd_write(lba, b, n) == ESP_OK ? 0 : -1;
}
#else
static int f_read(void *ctx, uint32_t a, void *b, size_t n)
{
    (void)ctx;
    return hal_nor_read(a, b, n) == ESP_OK ? 0 : -1;
}

static int f_prog(void *ctx, uint32_t a, const void *b, size_t n)
{
    (void)ctx;
    return hal_nor_program(a, b, n) == ESP_OK ? 0 : -1;
}

static int f_erase(void *ctx, uint32_t a)
{
    (void)ctx;
    return hal_nor_erase_sector(a) == ESP_OK ? 0 : -1;
}

static const dlog_flash_t k_flash = {
    .read = f_read,
    .program = f_prog,
    .erase = f_erase,
    .ctx = NULL,
    .sectors = HAL_NOR_SIZE / HAL_NOR_SECTOR,
};
#endif

static void log_stats(const char *what, int64_t us)
{
    dlog_stats_t st;
    rlog_stats(&s_log, &st);
    ESP_LOGI(TAG, "%s %lld ms: total=%lu used=%lu pool=%lu free=%lu bad=%lu recs=%lu", what,
             (long long)(us / 1000), (unsigned long)st.total, (unsigned long)st.used,
             (unsigned long)st.erased, (unsigned long)st.free, (unsigned long)st.bad,
             (unsigned long)rlog_rec_count(&s_log));
}

static void nvs_setup(void)
{
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        nvs_flash_erase();
        err = nvs_flash_init();
    }
    if (err != ESP_OK || nvs_open("dictula", NVS_READWRITE, &s_nvs) != ESP_OK) {
        ESP_LOGE(TAG, "NVS nicht verfügbar");
        return;
    }
    nvs_get_u32(s_nvs, "boot_id", &s_boot_id);
    if (rtcmem_deep_wake()) {
        /* Deep-Sleep-Wake: gleiche Sitzung, Gerätezeit läuft über die RTC weiter */
        s_boot_id = rtcmem()->boot_id;
        return;
    }
    s_boot_id++;
    nvs_set_u32(s_nvs, "boot_id", s_boot_id);
    nvs_commit(s_nvs);
}

nvs_handle_t storage_nvs(void)
{
    return s_nvs;
}

uint32_t storage_boot_id(void)
{
    return s_boot_id;
}

void storage_note_next_rec(void)
{
    /* rec_id-Untergrenze sichern (docs/flash-format.md, Eindeutige IDs) */
    if (s_nvs) {
        nvs_set_u32(s_nvs, "next_rec", s_log.next_rec);
        nvs_set_u32(s_nvs, "next_seq", s_log.next_seq);
        nvs_commit(s_nvs);
    }
}

void storage_lock(void)
{
    xSemaphoreTake(s_lock, portMAX_DELAY);
#if !HAL_HW_V2
    hal_nor_power_up(); /* aus Deep Power-Down (3 µs) */
#endif
}

void storage_unlock(void)
{
#if HAL_HW_V2
    s_sd_last_us = esp_timer_get_time(); /* SD-NAND schaltet sich beim Zugriff selbst ein */
#else
    hal_nor_power_down(); /* ~1 µA statt ~10 µA Standby */
#endif
    xSemaphoreGive(s_lock);
}

void storage_idle(void)
{
#if HAL_HW_V2
    if (hal_sd_is_on() && esp_timer_get_time() - s_sd_last_us > SD_IDLE_OFF_US &&
        xSemaphoreTake(s_lock, 0) == pdTRUE) {
        if (!s_log.rec_open) {
            hal_sd_power_off();
        }
        xSemaphoreGive(s_lock);
    }
#endif
}

void storage_power_off(void)
{
#if HAL_HW_V2
    hal_sd_power_off();
#endif
}

bool storage_init(void)
{
    s_lock = xSemaphoreCreateMutex();
    nvs_setup();
    int64_t t0 = esp_timer_get_time();
#if HAL_HW_V2
    if (hal_sd_power_on() != ESP_OK) {
        return false;
    }
    sdlog_dev_t dev = {.read = sd_read, .write = sd_write, .ctx = NULL, .blocks = hal_sd_blocks()};
    int err = sdlog_mount(&s_log, &dev, s_recs, SD_MAX_RECS);
#else
    if (hal_nor_init() != ESP_OK) {
        return false;
    }
    int err = dlog_mount(&s_log, &k_flash, s_idx);
#endif
    uint32_t next_rec = 0, next_seq = 0;
    if (s_nvs) {
        nvs_get_u32(s_nvs, "next_rec", &next_rec);
        nvs_get_u32(s_nvs, "next_seq", &next_seq);
        rlog_set_id_floor(&s_log, next_rec, next_seq);
    }
    if (err == DLOG_OK) {
        /* Notizen, die vor dem Neustart/Deep Sleep offen waren, gelten als abgeschlossen. */
        int n = rlog_close_dangling_notes(&s_log);
        ESP_LOGI(TAG, "notes closed after boot: %d", n);
    }
    ESP_LOGI(TAG, "boot_id=%lu next_rec=%lu", (unsigned long)s_boot_id,
             (unsigned long)s_log.next_rec);
    log_stats(err == DLOG_OK ? "MOUNT ok" : "MOUNT FAIL", esp_timer_get_time() - t0);
#if HAL_HW_V2
    s_sd_last_us = esp_timer_get_time();
#else
    hal_nor_power_down();
#endif
    return err == DLOG_OK;
}

rlog_t *storage_log(void)
{
    return &s_log;
}

bool storage_maintain(unsigned n)
{
#if HAL_HW_V2
    (void)n; /* SD-NAND: kein Löschen nötig (Format 3) */
    return false;
#endif
    storage_lock();
    dlog_stats_t st;
    rlog_stats(&s_log, &st);
    bool more = false;
    if (st.erased < DLOG_POOL_TARGET && st.free > 0) {
        int k = rlog_maintain(&s_log, n);
        more = k > 0 && st.erased + (uint32_t)k < DLOG_POOL_TARGET && st.free > (uint32_t)k;
    }
    storage_unlock();
    return more;
}

#if !HAL_HW_V2
static uint32_t pattern_word(uint32_t addr)
{
    uint32_t x = addr * 2654435761u ^ 0xA5C35A3Cu;
    return x ^ (x >> 15);
}

/* 16 MB mit adressabhängigem Muster füllen und zurücklesen. Zerstört den Inhalt. */
static void nor_test(void)
{
    static uint8_t page[HAL_NOR_PAGE];
    uint32_t errors = 0, ref_crc = CRC32_INIT, rd_crc = CRC32_INIT;
    int64_t t0 = esp_timer_get_time();
    for (uint32_t a = 0; a < HAL_NOR_SIZE; a += HAL_NOR_SECTOR) {
        if (hal_nor_erase_sector(a) != ESP_OK) {
            errors++;
        }
        for (uint32_t p = 0; p < HAL_NOR_SECTOR; p += HAL_NOR_PAGE) {
            for (uint32_t i = 0; i < HAL_NOR_PAGE; i += 4) {
                uint32_t w = pattern_word(a + p + i);
                memcpy(&page[i], &w, 4);
            }
            ref_crc = crc32_update(ref_crc, page, sizeof page);
            if (hal_nor_program(a + p, page, sizeof page) != ESP_OK) {
                errors++;
            }
        }
        if ((a / HAL_NOR_SECTOR) % 512 == 511) {
            ESP_LOGI(TAG, "NORTEST write %lu %%",
                     (unsigned long)((a + HAL_NOR_SECTOR) * 100ull / HAL_NOR_SIZE));
        }
    }
    int64_t t1 = esp_timer_get_time();
    uint32_t mismatch = 0;
    for (uint32_t a = 0; a < HAL_NOR_SIZE; a += HAL_NOR_PAGE) {
        hal_nor_read(a, page, sizeof page);
        rd_crc = crc32_update(rd_crc, page, sizeof page);
        for (uint32_t i = 0; i < HAL_NOR_PAGE; i += 4) {
            uint32_t w;
            memcpy(&w, &page[i], 4);
            mismatch += w != pattern_word(a + i);
        }
    }
    int64_t t2 = esp_timer_get_time();
    ESP_LOGI(TAG,
             "NORTEST done write=%lld s read=%lld s io_errors=%lu word_mismatch=%lu crc_w=%08lx "
             "crc_r=%08lx %s",
             (long long)((t1 - t0) / 1000000), (long long)((t2 - t1) / 1000000),
             (unsigned long)errors, (unsigned long)mismatch, (unsigned long)crc32_final(ref_crc),
             (unsigned long)crc32_final(rd_crc), (errors == 0 && mismatch == 0) ? "OK" : "FAIL");
}

#endif

static void dlog_fill(uint32_t frames)
{
    dlog_meta_t meta = {.codec = 0xEE, .boot_id = 0, .rtc_ms = 0, .unix_est = 0};
    uint32_t id;
    uint8_t buf[40];
    int64_t t0 = esp_timer_get_time();
    int err = rlog_rec_begin(&s_log, &meta, &id);
    uint32_t i = 0;
    for (; err == DLOG_OK && i < frames; i++) {
        for (uint32_t k = 0; k < sizeof buf; k++) {
            buf[k] = (uint8_t)(id * 31u + i * 7u + k);
        }
        err = rlog_rec_append(&s_log, buf, sizeof buf, (uint32_t)(esp_timer_get_time() / 1000));
        if (i % 500 == 0) {
            ESP_LOGI(TAG, "DLOGFILL rec=%lu frames=%lu", (unsigned long)id, (unsigned long)i);
        }
    }
    int end = rlog_rec_end(&s_log);
    ESP_LOGI(TAG, "DLOGFILL rec=%lu frames=%lu err=%d end=%d %lld ms", (unsigned long)id,
             (unsigned long)i, err, end, (long long)((esp_timer_get_time() - t0) / 1000));
}

/* Alle Aufnahmen vollständig lesen (Page-CRCs) und Frames prüfen. */
static void dlog_check(void)
{
    static uint8_t buf[512];
    dlog_rec_info_t info;
    uint32_t after = 0, recs = 0, bad = 0;
    while (rlog_rec_next(&s_log, after, &info) == DLOG_OK) {
        after = info.rec_id;
        recs++;
        uint32_t off = 0, got = 0, frames = 0, fpos = 0, flen = 0, fidx = 0;
        uint8_t lb[2];
        int err = DLOG_OK;
        bool ok = true;
        while (off < info.bytes && err == DLOG_OK) {
            err = rlog_read(&s_log, info.rec_id, off, buf, sizeof buf, &got);
            /* Frames parsen und Testmuster (codec 0xEE) prüfen */
            for (uint32_t i = 0; i < got; i++, fpos++) {
                if (fpos < 2) {
                    lb[fpos] = buf[i];
                    if (fpos == 1) {
                        flen = (uint32_t)(lb[0] | (lb[1] << 8));
                    }
                } else if (info.meta.codec == 0xEE &&
                           buf[i] != (uint8_t)(info.rec_id * 31u + fidx * 7u + (fpos - 2))) {
                    ok = false;
                }
                if (fpos >= 2 && fpos + 1 == 2 + flen) {
                    fpos = (uint32_t)-1;
                    frames++;
                    fidx++;
                }
            }
            off += got;
            if (got == 0) {
                break;
            }
        }
        if (err != DLOG_OK || !ok || frames != info.frames) {
            bad++;
        }
        ESP_LOGI(TAG, "REC id=%lu chunks=%u bytes=%lu frames=%lu/%lu err=%d pattern=%s",
                 (unsigned long)info.rec_id, info.chunks, (unsigned long)info.bytes,
                 (unsigned long)frames, (unsigned long)info.frames, err, ok ? "ok" : "BAD");
    }
    ESP_LOGI(TAG, "DLOGSTAT recs=%lu bad=%lu %s", (unsigned long)recs, (unsigned long)bad,
             bad ? "FAIL" : "OK");
}

bool storage_command(const char *line)
{
    unsigned long n = 0;
    bool handled = true;
    storage_lock();
    if (false) {
#if !HAL_HW_V2
    } else if (strcmp(line, "NORTEST") == 0) {
        nor_test();
        int64_t t0 = esp_timer_get_time();
        dlog_mount(&s_log, &k_flash, s_idx);
        log_stats("REMOUNT", esp_timer_get_time() - t0);
#endif
    } else if (sscanf(line, "DLOGFILL %lu", &n) == 1) {
        dlog_fill((uint32_t)n);
    } else if (strcmp(line, "DLOGSTAT") == 0) {
        log_stats("STAT", 0);
        dlog_check();
    } else if (strcmp(line, "DLOGWIPE") == 0) {
        /* Entwicklung: alle Aufnahmen verwerfen (Sektoren werden im Leerlauf gelöscht) */
        dlog_rec_info_t info;
        uint32_t k = 0;
        while (rlog_rec_next(&s_log, 0, &info) == DLOG_OK &&
               rlog_mark_discarded(&s_log, info.rec_id) == DLOG_OK) {
            k++;
        }
        ESP_LOGI(TAG, "DLOGWIPE discarded=%lu", (unsigned long)k);
#if !HAL_HW_V2
    } else if (sscanf(line, "DLOGPOOL %lu", &n) == 1) {
        int64_t t0 = esp_timer_get_time();
        int k = dlog_maintain(&s_log, (uint32_t)n);
        ESP_LOGI(TAG, "DLOGPOOL erased=%d", k);
        log_stats("POOL", esp_timer_get_time() - t0);
#endif
    } else {
        handled = false;
    }
    storage_unlock();
    return handled;
}
