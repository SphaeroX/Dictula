#include "pcm_dump.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "audio_dsp.h"
#include "ble.h"
#include "codec.h"
#include "crc32.h"
#include "driver/usb_serial_jtag.h"
#include "driver/usb_serial_jtag_vfs.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "hal_mic.h"
#include "ota.h"
#include "power.h"
#include "recorder.h"
#include "storage.h"
#include "sync.h"

#define BLOCK_FRAMES 320 /* 20 ms bei 16 kHz */
#define SETTLE_BLOCKS 5  /* erste ~100 ms nach Mic-Start verwerfen */
#define TYPE_MONO 0
#define TYPE_STEREO 1
#define TYPE_END 2

static const char *TAG = "pcm_dump";

static volatile bool s_button_armed; /* Host wartet auf Button */
static volatile bool s_button_active;
static volatile bool s_stop;
static TaskHandle_t s_capture_task;
static uint32_t s_dump_ms;
static bool s_stereo;

static int32_t s_lr[2 * BLOCK_FRAMES];
static int16_t s_out[2 * BLOCK_FRAMES];
static uint8_t s_frame[4 + 11 + 2 * 2 * BLOCK_FRAMES + 4];

static void put_u32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
    p[2] = (uint8_t)(v >> 16);
    p[3] = (uint8_t)(v >> 24);
}

static bool send_frame(uint8_t type, uint32_t seq, uint32_t dropped, const void *payload,
                       uint16_t len)
{
    memcpy(s_frame, "DPCM", 4);
    uint8_t *b = s_frame + 4;
    b[0] = type;
    put_u32(b + 1, seq);
    put_u32(b + 5, dropped);
    b[9] = (uint8_t)len;
    b[10] = (uint8_t)(len >> 8);
    memcpy(b + 11, payload, len);
    put_u32(b + 11 + len, crc32_compute(b, 11u + len));
    size_t total = 4u + 11u + len + 4u;
    return usb_serial_jtag_write_bytes(s_frame, total, pdMS_TO_TICKS(200)) == (int)total;
}

static void capture_task(void *arg)
{
    (void)arg;
    for (;;) {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        esp_log_level_set("*", ESP_LOG_WARN);
        audio_dsp_t dsp;
        audio_dsp_init(&dsp, AUDIO_GAIN_DEFAULT_Q8);
        uint32_t ovf0 = hal_mic_overflows();
        uint32_t seq = 0, dropped = 0, blocks = 0;
        uint32_t max_blocks = s_dump_ms ? s_dump_ms / 20 : UINT32_MAX;
        if (hal_mic_start(AUDIO_SAMPLE_RATE_HZ) == ESP_OK) {
            size_t got;
            for (int i = 0; i < SETTLE_BLOCKS; i++) {
                hal_mic_read(s_lr, BLOCK_FRAMES, &got, 100);
            }
            while (!s_stop && blocks < max_blocks) {
                if (hal_mic_read(s_lr, BLOCK_FRAMES, &got, 100) != ESP_OK || got != BLOCK_FRAMES) {
                    dropped++;
                    continue;
                }
                uint16_t len;
                uint8_t type;
                if (s_stereo) {
                    for (size_t k = 0; k < 2 * BLOCK_FRAMES; k++) {
                        s_out[k] = (int16_t)(s_lr[k] >> 16);
                    }
                    len = 2 * 2 * BLOCK_FRAMES;
                    type = TYPE_STEREO;
                } else {
                    audio_dsp_process(&dsp, s_lr, BLOCK_FRAMES, s_out);
                    len = 2 * BLOCK_FRAMES;
                    type = TYPE_MONO;
                }
                uint32_t d = dropped + (hal_mic_overflows() - ovf0);
                if (!send_frame(type, seq, d, s_out, len)) {
                    dropped++;
                }
                seq++;
                blocks++;
            }
            hal_mic_stop();
        } else {
            dropped = UINT32_MAX;
        }
        dropped += hal_mic_overflows() - ovf0;
        send_frame(TYPE_END, seq, dropped, NULL, 0);
        esp_log_level_set("*", ESP_LOG_INFO);
        ESP_LOGI(TAG, "dump done blocks=%lu dropped=%lu", (unsigned long)blocks,
                 (unsigned long)dropped);
        s_button_active = false;
    }
}

bool pcm_dump_armed(void)
{
    return s_button_armed;
}

bool pcm_dump_active(void)
{
    return s_button_active;
}

static void start_capture(void)
{
    if (recorder_busy()) {
        ESP_LOGW(TAG, "DUMP abgelehnt: Aufnahme läuft");
        return;
    }
    s_stop = false;
    xTaskNotifyGive(s_capture_task);
}

void pcm_dump_button(bool pressed)
{
    if (pressed && s_button_armed && !s_button_active) {
        s_button_armed = false;
        s_button_active = true;
        start_capture();
    } else if (!pressed && s_button_active) {
        s_stop = true;
    }
}

static void usb_write(const uint8_t *data, size_t len)
{
    usb_serial_jtag_write_bytes(data, len, pdMS_TO_TICKS(500));
}

static void cmd_task(void *arg)
{
    (void)arg;
    char line[64];
    size_t n = 0;
    for (;;) {
        char c;
        if (usb_serial_jtag_read_bytes(&c, 1, portMAX_DELAY) != 1) {
            continue;
        }
        /* Protokollrahmen (docs/protocol.md) haben Vorrang; der Rest ist Text. */
        if (sync_usb_feed((uint8_t)c, usb_write)) {
            continue;
        }
        if (c != '\n' && n < sizeof line - 1) {
            line[n++] = c;
            continue;
        }
        line[n] = 0;
        n = 0;
        unsigned long ms = 0;
        char mode = 'm';
        if (sscanf(line, "DUMP %lu %c", &ms, &mode) >= 1) {
            s_dump_ms = (uint32_t)ms;
            s_stereo = mode == 's';
            ESP_LOGI(TAG, "DUMP ms=%lu stereo=%d", ms, s_stereo);
            if (ms == 0) {
                s_button_armed = true;
            } else {
                start_capture();
            }
        } else if (strcmp(line, "OTAINFO") == 0) {
            ota_log_info();
        } else if (sscanf(line, "BENCH %lu %c", &ms, &mode) == 2) {
            codec_bench(mode == 'a' ? CODEC_ADPCM : CODEC_OPUS, (unsigned)ms);
        } else if (n == 0 && line[0] && !storage_command(line) && !recorder_command(line) &&
                   !power_command(line) && !ble_command(line)) {
            ESP_LOGW(TAG, "unbekannter Befehl: %s", line);
        }
    }
}

void pcm_dump_init(void)
{
    /* RX fasst einen ganzen Rahmen (OTA_DATA 4108 B): Bytes, die während eines
     * Flash-Schreibvorgangs ankommen und nicht in den Puffer passen, verwirft der Treiber
     * (Task_19). */
    usb_serial_jtag_driver_config_t cfg = {.tx_buffer_size = 8192, .rx_buffer_size = 4608};
    ESP_ERROR_CHECK(usb_serial_jtag_driver_install(&cfg));
    usb_serial_jtag_vfs_use_driver();
    xTaskCreate(capture_task, "pcm_cap", 4096, NULL, 6, &s_capture_task);
    xTaskCreate(cmd_task, "pcm_cmd", 6144, NULL, 4, NULL);
}
