#include "ble.h"

#include <stdio.h>
#include <string.h>

#include "devtime.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/stream_buffer.h"
#include "freertos/task.h"
#include "host/ble_hs.h"
/* nach ble_hs.h: braucht dessen Typen und Makros */
#include "host/ble_esp_gap.h"
#include "host/util/util.h"
#include "nimble/nimble_port.h"
#include "nimble/nimble_port_freertos.h"
#include "services/gap/ble_svc_gap.h"
#include "services/gatt/ble_svc_gatt.h"
#include "sync.h"

static const char *TAG = "ble";

void ble_store_config_init(void); /* NimBLE: Bonds in NVS (ohne öffentlichen Header) */

/* d1c7000x-7c3e-4b9a-9a52-6469637461a1, Bytes in Little-Endian-Reihenfolge */
#define DICTULA_UUID(x)                                                                            \
    BLE_UUID128_INIT(0xa1, 0x61, 0x74, 0x63, 0x69, 0x64, 0x52, 0x9a, 0x9a, 0x4b, 0x3e, 0x7c, x,    \
                     0x00, 0xc7, 0xd1)

static const ble_uuid128_t k_svc = DICTULA_UUID(0x01);
static const ble_uuid128_t k_cmd = DICTULA_UUID(0x02);
static const ble_uuid128_t k_rsp = DICTULA_UUID(0x03);

static ble_policy_t s_pol;
static volatile bool s_running; /* Stack läuft */
static volatile bool s_synced;  /* Host bereit */
static volatile bool s_advertising;
static volatile uint16_t s_conn = BLE_HS_CONN_HANDLE_NONE;
static volatile bool s_authorized; /* verschlüsselt + gebondet */
static void forget_tick(uint32_t now_ms);
static volatile uint16_t s_mtu = 23;
static uint16_t s_rsp_handle;
static uint8_t s_own_addr_type;
static char s_name[16] = "Dictula";
static StreamBufferHandle_t s_rx; /* CMD-Bytes -> Worker */
static TaskHandle_t s_worker;
static uint32_t s_rx_bytes, s_tx_bytes;
static bool s_ignore_usb; /* Entwicklung: Fenster-Verhalten trotz USB prüfen (BLEUSB 0) */

static int gap_event(struct ble_gap_event *ev, void *arg);

/* ---------- GATT ---------- */

static int cmd_access(uint16_t conn, uint16_t attr, struct ble_gatt_access_ctxt *ctxt, void *arg)
{
    (void)attr;
    (void)arg;
    if (ctxt->op != BLE_GATT_ACCESS_OP_WRITE_CHR) {
        return BLE_ATT_ERR_UNLIKELY;
    }
    if (!s_authorized || conn != s_conn) {
        return BLE_ATT_ERR_INSUFFICIENT_AUTHOR;
    }
    uint8_t buf[256];
    struct os_mbuf *om = ctxt->om;
    while (om) {
        size_t n = om->om_len, off = 0;
        while (off < n) {
            size_t k = n - off > sizeof buf ? sizeof buf : n - off;
            memcpy(buf, om->om_data + off, k);
            if (xStreamBufferSend(s_rx, buf, k, 0) != k) {
                return BLE_ATT_ERR_PREPARE_QUEUE_FULL;
            }
            off += k;
            s_rx_bytes += (uint32_t)k;
        }
        om = SLIST_NEXT(om, om_next);
    }
    return 0;
}

static int rsp_access(uint16_t conn, uint16_t attr, struct ble_gatt_access_ctxt *ctxt, void *arg)
{
    (void)conn;
    (void)attr;
    (void)ctxt;
    (void)arg;
    return BLE_ATT_ERR_READ_NOT_PERMITTED;
}

static const struct ble_gatt_svc_def k_svcs[] = {
    {
        .type = BLE_GATT_SVC_TYPE_PRIMARY,
        .uuid = &k_svc.u,
        .characteristics =
            (struct ble_gatt_chr_def[]){
                {
                    .uuid = &k_cmd.u,
                    .access_cb = cmd_access,
                    .flags = BLE_GATT_CHR_F_WRITE | BLE_GATT_CHR_F_WRITE_NO_RSP |
                             BLE_GATT_CHR_F_WRITE_ENC,
                },
                {
                    .uuid = &k_rsp.u,
                    .access_cb = rsp_access,
                    .flags = BLE_GATT_CHR_F_NOTIFY,
                    .val_handle = &s_rsp_handle,
                },
                {0},
            },
    },
    {0},
};

/* Antwortrahmen in MTU-Stücken als Notifications senden (Flusskontrolle bei vollem Puffer). */
static void notify_write(const uint8_t *data, size_t len)
{
    uint16_t conn = s_conn;
    size_t chunk = (size_t)(s_mtu > 3 ? s_mtu - 3 : 20);
    size_t off = 0;
    int tries = 0;
    while (off < len && s_authorized && conn == s_conn) {
        size_t k = len - off < chunk ? len - off : chunk;
        struct os_mbuf *om = ble_hs_mbuf_from_flat(data + off, (uint16_t)k);
        int rc = om ? ble_gatts_notify_custom(conn, s_rsp_handle, om) : BLE_HS_ENOMEM;
        if (rc == 0) {
            off += k;
            s_tx_bytes += (uint32_t)k;
            tries = 0;
        } else if (rc == BLE_HS_ENOMEM && ++tries < 500) {
            vTaskDelay(pdMS_TO_TICKS(2)); /* Controller-Puffer voll: kurz warten */
        } else {
            ESP_LOGW(TAG, "notify rc=%d, Antwort abgebrochen", rc);
            return;
        }
    }
}

static void worker_task(void *arg)
{
    (void)arg;
    uint8_t buf[256];
    for (;;) {
        size_t n = xStreamBufferReceive(s_rx, buf, sizeof buf, portMAX_DELAY);
        for (size_t i = 0; i < n; i++) {
            sync_ble_feed(buf[i], notify_write);
        }
    }
}

/* ---------- GAP ---------- */

static void adv_start(void)
{
    if (!s_synced || s_advertising || s_conn != BLE_HS_CONN_HANDLE_NONE) {
        return;
    }
    struct ble_hs_adv_fields f = {0};
    f.flags = BLE_HS_ADV_F_DISC_GEN | BLE_HS_ADV_F_BREDR_UNSUP;
    f.uuids128 = (ble_uuid128_t *)&k_svc;
    f.num_uuids128 = 1;
    f.uuids128_is_complete = 1;
    ble_gap_adv_set_fields(&f);
    struct ble_hs_adv_fields sr = {0};
    sr.name = (uint8_t *)s_name;
    sr.name_len = (uint8_t)strlen(s_name);
    sr.name_is_complete = 1;
    ble_gap_adv_rsp_set_fields(&sr);
    struct ble_gap_adv_params p = {0};
    p.conn_mode = BLE_GAP_CONN_MODE_UND;
    p.disc_mode = BLE_GAP_DISC_MODE_GEN;
    p.itvl_min = BLE_GAP_ADV_ITVL_MS(200);
    p.itvl_max = BLE_GAP_ADV_ITVL_MS(250);
    int rc = ble_gap_adv_start(s_own_addr_type, NULL, BLE_HS_FOREVER, &p, gap_event, NULL);
    s_advertising = rc == 0;
    ESP_LOGI(TAG, "ADV start rc=%d", rc);
}

static void adv_stop(void)
{
    if (s_advertising) {
        ble_gap_adv_stop();
        s_advertising = false;
        ESP_LOGI(TAG, "ADV stop");
    }
}

static int gap_event(struct ble_gap_event *ev, void *arg)
{
    (void)arg;
    struct ble_gap_conn_desc d;
    switch (ev->type) {
    case BLE_GAP_EVENT_CONNECT:
        s_advertising = false;
        if (ev->connect.status == 0) {
            s_conn = ev->connect.conn_handle;
            s_authorized = false;
            s_mtu = 23;
            /* Sicherheit selbst anfordern (nicht blockierend): ein gebondeter Host verschlüsselt
             * sofort mit seinem Schlüssel, ein neuer koppelt (gebondet nur im Pairing-Fenster).
             * Keine blockierenden HCI-Befehle hier oder aus anderen Tasks während der
             * Verbindung: das hat Host-Task und Hauptschleife verklemmt (2026-12-03). */
            int rc = ble_gap_security_initiate(s_conn);
            ESP_LOGI(TAG, "Security-Request rc=%d", rc);
            ESP_LOGI(TAG, "CONNECT handle=%u", s_conn);
        }
        break;
    case BLE_GAP_EVENT_DISCONNECT:
        ESP_LOGI(TAG, "DISCONNECT reason=0x%x rx=%lu tx=%lu", ev->disconnect.reason,
                 (unsigned long)s_rx_bytes, (unsigned long)s_tx_bytes);
        s_conn = BLE_HS_CONN_HANDLE_NONE;
        s_authorized = false;
        break;
    case BLE_GAP_EVENT_ENC_CHANGE:
        if (ble_gap_conn_find(ev->enc_change.conn_handle, &d) == 0) {
            bool ok = ev->enc_change.status == 0 && d.sec_state.encrypted && d.sec_state.bonded;
            ESP_LOGI(TAG, "ENC status=%d encrypted=%d bonded=%d", ev->enc_change.status,
                     d.sec_state.encrypted, d.sec_state.bonded);
            if (ok) {
                s_authorized = true;
            } else {
                /* Nicht gebondet (Pairing-Fenster zu) oder Verschlüsselung gescheitert */
                ble_gap_terminate(ev->enc_change.conn_handle, BLE_ERR_AUTH_FAIL);
            }
        }
        break;
    case BLE_GAP_EVENT_REPEAT_PAIRING:
        /* Peer hat den Bond verloren: nur im Pairing-Fenster neu koppeln */
        if (ble_pairing_open(devtime_ms()) &&
            ble_gap_conn_find(ev->repeat_pairing.conn_handle, &d) == 0) {
            ble_store_util_delete_peer(&d.peer_id_addr);
            return BLE_GAP_REPEAT_PAIRING_RETRY;
        }
        return BLE_GAP_REPEAT_PAIRING_IGNORE;
    case BLE_GAP_EVENT_MTU:
        s_mtu = ev->mtu.value;
        ESP_LOGI(TAG, "MTU %u", s_mtu);
        break;
    case BLE_GAP_EVENT_ADV_COMPLETE:
        s_advertising = false;
        break;
    default:
        break;
    }
    return 0;
}

static void on_sync(void)
{
    ble_hs_id_infer_auto(0, &s_own_addr_type);
    uint8_t a[6] = {0};
    ble_hs_id_copy_addr(s_own_addr_type, a, NULL);
    snprintf(s_name, sizeof s_name, "Dictula-%02X%02X", a[1], a[0]);
    /* Lange Link-Layer-Pakete für alle Verbindungen (Controller verhandelt selbst). 2M-PHY bewusst
     * nicht: mit dem Intel-Adapter am Entwicklungs-PC brach die Verbindung danach ab. */
    int rc = ble_gap_write_sugg_def_data_len(251, 2120);
    ESP_LOGI(TAG, "DLE-Vorgabe rc=%d", rc);
    ble_svc_gap_device_name_set(s_name);
    s_synced = true;
    ESP_LOGI(TAG, "bereit als %s", s_name);
}

static void on_reset(int reason)
{
    s_synced = false;
    ESP_LOGW(TAG, "Host-Reset %d", reason);
}

static void host_task(void *arg)
{
    (void)arg;
    nimble_port_run();
    nimble_port_freertos_deinit();
}

static void stack_start(void)
{
    ESP_LOGI(TAG, "heap frei=%u größter Block=%u",
             (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
             (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL));
    if (nimble_port_init() != ESP_OK) {
        ESP_LOGE(TAG, "nimble_port_init fehlgeschlagen");
        return;
    }
    ble_hs_cfg.sync_cb = on_sync;
    ble_hs_cfg.reset_cb = on_reset;
    ble_hs_cfg.store_status_cb = ble_store_util_status_rr;
    ble_hs_cfg.sm_io_cap = BLE_HS_IO_NO_INPUT_OUTPUT; /* Just Works */
    ble_hs_cfg.sm_bonding = ble_pairing_open(devtime_ms()) ? 1 : 0;
    ble_hs_cfg.sm_sc = 1;
    ble_hs_cfg.sm_mitm = 0;
    ble_hs_cfg.sm_our_key_dist = BLE_SM_PAIR_KEY_DIST_ENC | BLE_SM_PAIR_KEY_DIST_ID;
    ble_hs_cfg.sm_their_key_dist = BLE_SM_PAIR_KEY_DIST_ENC | BLE_SM_PAIR_KEY_DIST_ID;
    ble_svc_gap_init();
    ble_svc_gatt_init();
    int rc1 = ble_gatts_count_cfg(k_svcs);
    int rc2 = ble_gatts_add_svcs(k_svcs);
    ESP_LOGI(TAG, "GATT count=%d add=%d", rc1, rc2);
    s_running = true;
    nimble_port_freertos_init(host_task);
    ESP_LOGI(TAG, "Stack an");
}

static void stack_stop(void)
{
    s_synced = false;
    s_advertising = false;
    nimble_port_stop();
    nimble_port_deinit();
    s_running = false;
    s_conn = BLE_HS_CONN_HANDLE_NONE;
    s_authorized = false;
    ESP_LOGI(TAG, "Stack aus");
}

/* ---------- Öffentliche Funktionen ---------- */

void ble_init(void)
{
    blep_init(&s_pol);
    s_rx = xStreamBufferCreate(4096, 1);
    xTaskCreate(worker_task, "ble_rx", 5120, NULL, 5, &s_worker);
}

void ble_tick(uint32_t now_ms, bool usb)
{
    forget_tick(now_ms);
    usb = usb && !s_ignore_usb;
    bool connected = s_conn != BLE_HS_CONN_HANDLE_NONE;
    bool need = blep_radio_needed(&s_pol, now_ms, usb, connected);
    if (need && !s_running) {
        stack_start();
    } else if (!need && s_running) {
        stack_stop();
        return;
    }
    if (!s_running) {
        return;
    }
    ble_hs_cfg.sm_bonding = blep_pairing_open(&s_pol, now_ms) ? 1 : 0;
    if (blep_advertise(&s_pol, now_ms, usb, connected)) {
        adv_start();
    } else {
        adv_stop();
    }
}

void ble_event(blep_event_t ev, uint32_t now_ms)
{
    blep_event(&s_pol, ev, now_ms);
    if (blep_pairing_open(&s_pol, now_ms)) {
        ESP_LOGI(TAG, "Pairing-Fenster offen (%u s)", (unsigned)(BLEP_PAIR_WINDOW_MS / 1000));
    }
}

bool ble_radio_on(void)
{
    return s_running;
}

bool ble_pairing_open(uint32_t now_ms)
{
    return blep_pairing_open(&s_pol, now_ms);
}

static volatile uint32_t s_forget_at; /* 0 = nichts vorgemerkt */

void ble_forget_all(void)
{
    s_forget_at = devtime_ms() + 300;
}

static void forget_tick(uint32_t now_ms)
{
    if (s_forget_at && (int32_t)(now_ms - s_forget_at) >= 0) {
        s_forget_at = 0;
        int rc = s_running ? ble_store_clear() : -1;
        s_authorized = false; /* keine Befehle mehr auf dieser Verbindung */
        ESP_LOGI(TAG, "UNPAIR: Bonds gelöscht rc=%d", rc);
    }
}

bool ble_command(const char *line)
{
    if (strcmp(line, "BLEPAIR") == 0) {
        ble_event(BLEP_EV_PAIR_REQUEST, devtime_ms());
        return true;
    }
    if (strcmp(line, "BLEUNPAIR") == 0) {
        int rc = s_running ? ble_store_clear() : -1;
        ESP_LOGI(TAG, "BLEUNPAIR rc=%d%s", rc, s_running ? "" : " (Stack aus: erst BLEPAIR)");
        return true;
    }
    unsigned long v = 0;
    if (sscanf(line, "BLEUSB %lu", &v) == 1) {
        s_ignore_usb = v == 0;
        ESP_LOGI(TAG, "BLEUSB: USB zählt für Advertising %s", s_ignore_usb ? "nicht" : "wieder");
        return true;
    }
    if (strcmp(line, "BLECLICK") == 0) {
        ble_event(BLEP_EV_CLICK, devtime_ms()); /* wie ein Kurzklick */
        ESP_LOGI(TAG, "BLECLICK: Advertising-Fenster %u s", (unsigned)(BLEP_ADV_WINDOW_MS / 1000));
        return true;
    }
    if (strcmp(line, "BLESTAT") == 0) {
        extern volatile uint32_t g_main_loop_ms;
        ESP_LOGI(TAG,
                 "BLESTAT running=%d adv=%d conn=%d auth=%d mtu=%u pairing=%d name=%s "
                 "hauptschleife_vor=%lu ms",
                 s_running, s_advertising, s_conn != BLE_HS_CONN_HANDLE_NONE, s_authorized, s_mtu,
                 blep_pairing_open(&s_pol, devtime_ms()), s_name,
                 (unsigned long)(devtime_ms() - g_main_loop_ms));
        return true;
    }
    return false;
}
