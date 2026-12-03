#include "ota.h"

#include "esp_log.h"
#include "esp_ota_ops.h"
#include "esp_partition.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "ota_fsm.h"
#include "proto.h"
#include "recorder.h"
#include "sha256.h"

static const char *TAG = "ota";

static ota_fsm_t s_fsm;
static esp_ota_handle_t s_handle;
static const esp_partition_t *s_part;
static sha256_ctx_t s_sha;
static bool s_open;
static esp_timer_handle_t s_restart;

static void close_handle(void)
{
    if (s_open) {
        esp_ota_abort(s_handle);
        s_open = false;
    }
}

uint8_t ota_hal_begin(uint32_t size, const uint8_t *sha256_in, uint32_t *offset)
{
    if (recorder_busy()) {
        return PROTO_ST_BUSY;
    }
    s_part = esp_ota_get_next_update_partition(NULL);
    if (!s_part) {
        return PROTO_ST_IO_ERROR;
    }
    bool erase = false;
    uint8_t st = ota_begin(&s_fsm, size, sha256_in, (uint32_t)s_part->size, offset, &erase);
    if (st != PROTO_ST_OK) {
        return st;
    }
    if (erase) {
        close_handle();
        int64_t t0 = esp_timer_get_time();
        if (esp_ota_begin(s_part, size, &s_handle) != ESP_OK) {
            ota_abort(&s_fsm);
            return PROTO_ST_IO_ERROR;
        }
        s_open = true;
        sha256_init(&s_sha);
        ESP_LOGI(TAG, "BEGIN %lu B -> %s (Löschen %lld ms)", (unsigned long)size, s_part->label,
                 (esp_timer_get_time() - t0) / 1000);
    } else {
        ESP_LOGI(TAG, "BEGIN fortsetzen ab %lu", (unsigned long)*offset);
    }
    return PROTO_ST_OK;
}

uint8_t ota_hal_data(uint32_t offset, const uint8_t *data, uint16_t len, uint32_t *next)
{
    uint8_t st = ota_data_check(&s_fsm, offset, len, next);
    if (st != PROTO_ST_OK) {
        return st;
    }
    if (!s_open || esp_ota_write(s_handle, data, len) != ESP_OK) {
        return PROTO_ST_IO_ERROR;
    }
    sha256_update(&s_sha, data, len);
    ota_data_done(&s_fsm, len);
    *next = s_fsm.written;
    return PROTO_ST_OK;
}

static void do_restart(void *arg)
{
    (void)arg;
    esp_restart();
}

uint8_t ota_hal_end(void)
{
    uint8_t digest[32];
    sha256_ctx_t tmp = s_sha;
    sha256_final(&tmp, digest);
    uint8_t st = ota_end_check(&s_fsm, digest);
    if (st == PROTO_ST_CRC_MISMATCH) {
        ESP_LOGW(TAG, "END: SHA-256 passt nicht, Image verworfen");
        close_handle();
        return st;
    }
    if (st != PROTO_ST_OK) {
        return st;
    }
    s_open = false;
    if (esp_ota_end(s_handle) != ESP_OK) { /* prüft das Image (Format, eigene Prüfsumme) */
        ESP_LOGW(TAG, "END: Image ungültig");
        ota_abort(&s_fsm);
        return PROTO_ST_IO_ERROR;
    }
    if (esp_ota_set_boot_partition(s_part) != ESP_OK) {
        ota_abort(&s_fsm);
        return PROTO_ST_IO_ERROR;
    }
    ESP_LOGI(TAG, "END ok, Neustart in %s", s_part->label);
    const esp_timer_create_args_t a = {.callback = do_restart, .name = "ota_rst"};
    if (!s_restart) {
        esp_timer_create(&a, &s_restart);
    }
    esp_timer_start_once(s_restart, 500 * 1000); /* Antwort noch senden lassen */
    return PROTO_ST_OK;
}

uint8_t ota_hal_abort(void)
{
    close_handle();
    ota_abort(&s_fsm);
    return PROTO_ST_OK;
}

bool ota_confirm(bool selftest_ok)
{
    const esp_partition_t *run = esp_ota_get_running_partition();
    esp_ota_img_states_t state;
    if (esp_ota_get_state_partition(run, &state) != ESP_OK || state != ESP_OTA_IMG_PENDING_VERIFY) {
        return false;
    }
    if (selftest_ok) {
        esp_ota_mark_app_valid_cancel_rollback();
        ESP_LOGI(TAG, "neues Image in %s bestätigt", run->label);
        return true;
    } else {
        ESP_LOGE(TAG, "Selbsttest nach Update fehlgeschlagen -> Rollback");
        esp_ota_mark_app_invalid_rollback_and_reboot();
    }
    return false;
}

void ota_log_info(void)
{
    const esp_partition_t *run = esp_ota_get_running_partition();
    esp_ota_img_states_t state = ESP_OTA_IMG_UNDEFINED;
    esp_ota_get_state_partition(run, &state);
    const esp_partition_t *next = esp_ota_get_next_update_partition(NULL);
    ESP_LOGI(TAG, "OTAINFO running=%s state=%d next=%s size=%lu", run->label, (int)state,
             next ? next->label : "-", next ? (unsigned long)next->size : 0UL);
}
