#include "recorder.h"

#include <stdio.h>
#include <string.h>

#include "audio_dsp.h"
#include "beep.h"
#include "codec.h"
#include "devtime.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/ringbuf.h"
#include "freertos/task.h"
#include "hal_mic.h"
#include "notes.h"
#include "power.h"
#include "storage.h"

static const char *TAG = "rec";

#define PCM_QUEUE_FRAMES 25        /* 500 ms PCM-Puffer (16 KB) */
#define PKT_RING_BYTES (12 * 1024) /* Pre-Roll bis 2 s Haltezeit (4 KB) + Inline-Erase (400 ms) */
#define SETTLE_BLOCKS 5            /* erste 100 ms nach Mic-Start verwerfen */
#define END_SEQ UINT32_MAX

typedef struct {
    uint32_t seq;
    int16_t s[CODEC_FRAME_SAMPLES];
} pcm_frame_t;

typedef enum { END_KEEP, END_DISCARD, END_CANCEL } end_action_t;

static rec_event_cb s_cb;
static QueueHandle_t s_pcm_q;
static RingbufHandle_t s_pkt_rb;
static TaskHandle_t s_cap_task;
static volatile bool s_busy;
static volatile bool s_capture;
static volatile bool s_started;
static volatile end_action_t s_end;
static volatile uint32_t s_press_ms;
/* Drop-Zähler der laufenden Aufnahme */
static volatile uint32_t s_drop_pcm, s_drop_pkt, s_drop_i2s;

static int32_t s_lr[2 * CODEC_FRAME_SAMPLES];
static pcm_frame_t s_cap_frame;

static void capture_task(void *arg)
{
    (void)arg;
    audio_dsp_t dsp;
    for (;;) {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        audio_dsp_init(&dsp, AUDIO_GAIN_DEFAULT_Q8);
        uint32_t ovf0 = hal_mic_overflows();
        uint32_t seq = 0;
        if (hal_mic_start(AUDIO_SAMPLE_RATE_HZ) != ESP_OK) {
            ESP_LOGE(TAG, "Mic-Start fehlgeschlagen");
            s_capture = false;
            s_end = END_CANCEL;
        } else {
            size_t got;
            for (int i = 0; i < SETTLE_BLOCKS; i++) {
                hal_mic_read(s_lr, CODEC_FRAME_SAMPLES, &got, 100);
            }
            if (notes_current() != 0) {
                /* Task_26: Folgesegment einer offenen Notiz -> kurzer Piepton vor dem Audio,
                 * damit die Grenze in der zusammengefügten Datei hörbar ist. */
                uint32_t total = beep_samples(AUDIO_SAMPLE_RATE_HZ);
                for (uint32_t off = 0; off < total; off += CODEC_FRAME_SAMPLES) {
                    beep_fill(s_cap_frame.s, CODEC_FRAME_SAMPLES, off, AUDIO_SAMPLE_RATE_HZ);
                    s_cap_frame.seq = seq++;
                    if (xQueueSend(s_pcm_q, &s_cap_frame, pdMS_TO_TICKS(20)) != pdTRUE) {
                        s_drop_pcm++;
                    }
                }
            }
            bool first = true;
            while (s_capture) {
                if (hal_mic_read(s_lr, CODEC_FRAME_SAMPLES, &got, 100) != ESP_OK ||
                    got != CODEC_FRAME_SAMPLES) {
                    s_drop_i2s++;
                    continue;
                }
                if (first) {
                    /* Wake-to-Record: Druck (FSM-Flanke bzw. Interrupt) bis erster Audioblock */
                    int64_t now = esp_timer_get_time();
                    int64_t isr = power_button_isr_us();
                    ESP_LOGI(TAG, "LATENCY erster Audioblock %lld ms nach Druck, %lld ms nach IRQ",
                             (long long)((int32_t)(devtime_ms() - s_press_ms)),
                             isr ? (long long)((now - isr) / 1000) : -1LL);
                    first = false;
                }
                audio_dsp_process(&dsp, s_lr, CODEC_FRAME_SAMPLES, s_cap_frame.s);
                s_cap_frame.seq = seq++;
                if (xQueueSend(s_pcm_q, &s_cap_frame, 0) != pdTRUE) {
                    s_drop_pcm++;
                }
            }
            hal_mic_stop();
            s_drop_i2s += hal_mic_overflows() - ovf0;
        }
        s_cap_frame.seq = END_SEQ;
        xQueueSend(s_pcm_q, &s_cap_frame, portMAX_DELAY);
    }
}

static void encoder_task(void *arg)
{
    (void)arg;
    static pcm_frame_t f;
    static uint8_t item[1 + CODEC_MAX_PACKET];
    for (;;) {
        xQueueReceive(s_pcm_q, &f, portMAX_DELAY);
        if (f.seq == END_SEQ) {
            item[0] = 'E';
            xRingbufferSend(s_pkt_rb, item, 1, portMAX_DELAY);
            continue;
        }
        int n = codec_encode(f.s, &item[1], CODEC_MAX_PACKET);
        if (n <= 0) {
            s_drop_pkt++;
            continue;
        }
        item[0] = 'P';
        if (xRingbufferSend(s_pkt_rb, item, 1 + (size_t)n, 0) != pdTRUE) {
            s_drop_pkt++;
        }
    }
}

static void notify(rec_event_t ev, uint32_t id)
{
    if (s_cb) {
        s_cb(ev, id);
    }
}

static void request_end(end_action_t a)
{
    s_end = a;
    s_capture = false;
}

static void writer_task(void *arg)
{
    (void)arg;
    bool open = false, full = false;
    uint32_t rec_id = 0, frames = 0, bytes = 0;
    int64_t idle_since = esp_timer_get_time();
    bool pool_full = false;
    for (;;) {
        /* Vor RECORD_START bleiben die Pakete (Pre-Roll) im Ring liegen. */
        if (s_busy && !s_started && s_capture) {
            vTaskDelay(pdMS_TO_TICKS(10));
            continue;
        }
        size_t len = 0;
        TickType_t wait = (pool_full && !s_busy) ? portMAX_DELAY : pdMS_TO_TICKS(200);
        uint8_t *it = xRingbufferReceive(s_pkt_rb, &len, wait);
        if (!it) {
            if (!s_busy && esp_timer_get_time() - idle_since > 1000000) {
                /* Pool im Leerlauf auffüllen; ist er voll, schläft der Writer bis zum nächsten
                 * Paket (kein periodisches Aufwachen im Standby). */
                pool_full = !storage_maintain(1);
                idle_since = esp_timer_get_time();
            }
            continue;
        }
        if (it[0] == 'P') {
            bool keep = s_started && s_end != END_CANCEL && !full;
            if (keep && !open) {
                dlog_meta_t meta = {
                    .codec = codec_active(),
                    .time_flags = 0,
                    .boot_id = storage_boot_id(),
                    .rtc_ms = s_press_ms,
                    .unix_est = 0,
                    .note_id = notes_current(), /* Task_26: an offene Notiz anhängen */
                };
                storage_lock();
                int err = dlog_rec_begin(storage_log(), &meta, &rec_id);
                storage_note_next_rec();
                storage_unlock();
                if (err == DLOG_OK) {
                    open = true;
                    frames = bytes = 0;
                } else {
                    full = true;
                    keep = false;
                    request_end(END_CANCEL);
                    notify(err == DLOG_ERR_FULL ? REC_EV_FULL : REC_EV_ERROR, 0);
                }
            }
            if (keep) {
                storage_lock();
                int err = dlog_rec_append(storage_log(), &it[1], (uint16_t)(len - 1), devtime_ms());
                storage_unlock();
                if (err == DLOG_OK) {
                    frames++;
                    bytes += len - 1;
                } else {
                    /* Speicher voll mitten in der Aufnahme: Bisheriges behalten. */
                    full = true;
                    request_end(END_KEEP);
                    notify(err == DLOG_ERR_FULL ? REC_EV_FULL : REC_EV_ERROR, rec_id);
                }
            }
        } else if (it[0] == 'E') {
            if (open) {
                storage_lock();
                dlog_rec_end(storage_log());
                if (s_end == END_DISCARD) {
                    dlog_mark_discarded(storage_log(), rec_id);
                }
                storage_unlock();
                ESP_LOGI(TAG,
                         "REC %s id=%lu frames=%lu bytes=%lu (%.1f s) drops: i2s=%lu pcm=%lu "
                         "pkt=%lu",
                         s_end == END_DISCARD ? "discarded" : "saved", (unsigned long)rec_id,
                         (unsigned long)frames, (unsigned long)bytes, (double)frames * 0.02,
                         (unsigned long)s_drop_i2s, (unsigned long)s_drop_pcm,
                         (unsigned long)s_drop_pkt);
                if (!full) {
                    notify(s_end == END_DISCARD ? REC_EV_DISCARDED : REC_EV_SAVED, rec_id);
                }
            } else {
                ESP_LOGI(TAG, "REC cancelled (nichts geschrieben)");
            }
            open = false;
            full = false;
            s_started = false;
            s_busy = false;
            power_busy_release();
            idle_since = esp_timer_get_time();
        }
        vRingbufferReturnItem(s_pkt_rb, it);
    }
}

void recorder_init(rec_event_cb cb)
{
    s_cb = cb;
    codec_init(CODEC_OPUS);
    s_pcm_q = xQueueCreate(PCM_QUEUE_FRAMES, sizeof(pcm_frame_t));
    s_pkt_rb = xRingbufferCreate(PKT_RING_BYTES, RINGBUF_TYPE_NOSPLIT);
    xTaskCreate(capture_task, "rec_cap", 4096, NULL, 10, &s_cap_task);
    xTaskCreate(encoder_task, "rec_enc", CODEC_TASK_STACK, NULL, 8, NULL);
    xTaskCreate(writer_task, "rec_wr", 6144, NULL, 7, NULL);
}

bool recorder_busy(void)
{
    return s_busy;
}

bool recorder_finalizing(void)
{
    return s_busy && s_started;
}

void recorder_arm(uint32_t press_ms)
{
    if (s_busy) {
        return;
    }
    s_busy = true;
    s_started = false;
    s_end = END_KEEP;
    s_press_ms = press_ms;
    s_drop_i2s = s_drop_pcm = s_drop_pkt = 0;
    power_busy_acquire(); /* PLL für I2S, volle CPU für Opus; bis zum Ende der Aufnahme */
    codec_reset();
    s_capture = true;
    xTaskNotifyGive(s_cap_task);
}

void recorder_start(void)
{
    if (s_busy) {
        s_started = true;
    }
}

void recorder_stop(void)
{
    if (s_busy) {
        request_end(END_KEEP);
    }
}

void recorder_cancel(void)
{
    /* Nur den Pre-Roll verwerfen; eine schon beendete Aufnahme, die noch geschrieben wird,
     * nicht abschneiden (Klick kurz nach dem Loslassen). */
    if (s_busy && !s_started) {
        request_end(END_CANCEL);
    }
}

void recorder_discard(void)
{
    if (s_busy) {
        request_end(END_DISCARD);
    }
}

bool recorder_command(const char *line)
{
    unsigned long secs = 0;
    if (sscanf(line, "REC %lu", &secs) != 1) {
        return false;
    }
    if (s_busy) {
        ESP_LOGW(TAG, "REC: Aufnahme läuft bereits");
        return true;
    }
    /* Simuliert: Druck, 1 s Haltezeit, dann secs Sekunden Aufnahme, 250 ms Nachlauf */
    recorder_arm(devtime_ms());
    vTaskDelay(pdMS_TO_TICKS(1000));
    recorder_start();
    vTaskDelay(pdMS_TO_TICKS(secs * 1000));
    vTaskDelay(pdMS_TO_TICKS(250));
    recorder_stop();
    while (s_busy) {
        vTaskDelay(pdMS_TO_TICKS(50));
    }
    return true;
}
