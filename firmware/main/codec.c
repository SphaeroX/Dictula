#include "codec.h"

#include <math.h>
#include <string.h>

#include "adpcm.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "opus.h"
#include "sync.h"

static const char *TAG = "codec";

static uint8_t s_codec = CODEC_OPUS;
static OpusEncoder *s_opus;
static adpcm_state_t s_adpcm;
static uint16_t s_preskip;

static bool opus_setup(void)
{
    if (s_opus) {
        return true;
    }
    int err = 0;
    s_opus = opus_encoder_create(16000, 1, OPUS_APPLICATION_VOIP, &err);
    if (!s_opus || err != OPUS_OK) {
        ESP_LOGE(TAG, "opus_encoder_create err=%d", err);
        s_opus = NULL;
        return false;
    }
    opus_encoder_ctl(s_opus, OPUS_SET_BITRATE(16000));
    opus_encoder_ctl(s_opus, OPUS_SET_COMPLEXITY(0));
    opus_encoder_ctl(s_opus, OPUS_SET_SIGNAL(OPUS_SIGNAL_VOICE));
    opus_encoder_ctl(s_opus, OPUS_SET_MAX_BANDWIDTH(OPUS_BANDWIDTH_WIDEBAND));
    opus_encoder_ctl(s_opus, OPUS_SET_VBR(1));
    opus_encoder_ctl(s_opus, OPUS_SET_INBAND_FEC(0));
    opus_encoder_ctl(s_opus, OPUS_SET_DTX(0));
    opus_int32 la = 0;
    opus_encoder_ctl(s_opus, OPUS_GET_LOOKAHEAD(&la));
    s_preskip = (uint16_t)(la * 3); /* 16 kHz -> 48-kHz-Einheiten */
    return true;
}

bool codec_init(uint8_t codec)
{
    s_codec = codec;
    if (codec == CODEC_OPUS) {
        return opus_setup();
    }
    return true;
}

uint8_t codec_active(void)
{
    return s_codec;
}

void codec_reset(void)
{
    if (s_codec == CODEC_OPUS && s_opus) {
        opus_encoder_ctl(s_opus, OPUS_RESET_STATE);
        /* CONFIG-Schlüssel 7 (Task_35): 16/24/32 kbps, gilt ab der nächsten Aufnahme */
        opus_encoder_ctl(s_opus, OPUS_SET_BITRATE((opus_int32)sync_config()->opus_kbps * 1000));
    }
    s_adpcm = (adpcm_state_t){0, 0};
}

int codec_encode(const int16_t *pcm, uint8_t *out, size_t max)
{
    if (s_codec == CODEC_ADPCM) {
        if (max < ADPCM_FRAME_BYTES) {
            return -1;
        }
        return (int)adpcm_encode_frame(&s_adpcm, pcm, out);
    }
    return opus_encode(s_opus, pcm, CODEC_FRAME_SAMPLES, out, (opus_int32)max);
}

uint16_t codec_opus_preskip_48k(void)
{
    return s_preskip;
}

uint16_t codec_preskip_48k(void)
{
    return s_codec == CODEC_OPUS ? s_preskip : 0;
}

static void bench_run(uint8_t codec, unsigned frames)
{
    static int16_t pcm[CODEC_FRAME_SAMPLES];
    static uint8_t pkt[CODEC_MAX_PACKET];
    size_t heap0 = heap_caps_get_free_size(MALLOC_CAP_8BIT);
    uint8_t prev = s_codec;
    if (!codec_init(codec)) {
        ESP_LOGE(TAG, "BENCH init fehlgeschlagen");
        return;
    }
    codec_reset();
    size_t heap1 = heap_caps_get_free_size(MALLOC_CAP_8BIT);
    uint32_t rng = 1;
    int64_t enc_us = 0, worst_us = 0;
    uint32_t bytes = 0;
    /* sprachähnliches Signal einmal vorberechnen (Soft-Float ist langsam), dann zyklisch nutzen:
     * Grundton 100..250 Hz mit Obertönen, Silben-Hüllkurve, Rauschen */
    static int16_t sig[10][CODEC_FRAME_SAMPLES];
    for (int fr = 0; fr < 10; fr++) {
        for (int i = 0; i < CODEC_FRAME_SAMPLES; i++) {
            float t = (float)(fr * CODEC_FRAME_SAMPLES + i) / 16000.0f;
            float f0 = 150.0f + 60.0f * sinf(2.0f * 3.14159f * 3.0f * t);
            float env = 0.5f + 0.5f * sinf(2.0f * 3.14159f * 4.0f * t);
            float v = 0;
            for (int h = 1; h <= 8; h++) {
                v += sinf(2.0f * 3.14159f * f0 * (float)h * t) / (float)h;
            }
            rng = rng * 1664525u + 1013904223u;
            v = env * v * 4000.0f + (float)((int32_t)(rng >> 20) - 2048);
            sig[fr][i] = (int16_t)v;
        }
        vTaskDelay(1);
    }
    for (unsigned f = 0; f < frames; f++) {
        memcpy(pcm, sig[f % 10], sizeof pcm);
        int64_t t0 = esp_timer_get_time();
        int n = codec_encode(pcm, pkt, sizeof pkt);
        int64_t dt = esp_timer_get_time() - t0;
        if (n < 0) {
            ESP_LOGE(TAG, "BENCH encode err=%d", n);
            return;
        }
        enc_us += dt;
        if (dt > worst_us) {
            worst_us = dt;
        }
        bytes += (uint32_t)n;
        vTaskDelay(1); /* IDLE/Watchdog nicht aushungern */
    }
    float audio_s = (float)frames * 0.02f;
    float rtf = audio_s / ((float)enc_us / 1e6f);
    ESP_LOGI(TAG,
             "BENCH codec=%u frames=%u rtf=%.2f avg=%lld us worst=%lld us kbps=%.1f "
             "heap_used=%u stack_free=%u preskip=%u",
             codec, frames, rtf, (long long)(enc_us / frames), (long long)worst_us,
             (float)bytes * 8.0f / audio_s / 1000.0f, (unsigned)(heap0 - heap1),
             (unsigned)uxTaskGetStackHighWaterMark(NULL), codec_preskip_48k());
    codec_init(prev);
}

typedef struct {
    uint8_t codec;
    unsigned frames;
    SemaphoreHandle_t done;
} bench_arg_t;

static void bench_task(void *p)
{
    bench_arg_t *a = p;
    bench_run(a->codec, a->frames);
    xSemaphoreGive(a->done);
    vTaskDelete(NULL);
}

void codec_bench(uint8_t codec, unsigned frames)
{
    /* Eigener Task mit dem Stack, den auch der Encoder-Task der Pipeline bekommt. */
    bench_arg_t a = {codec, frames, xSemaphoreCreateBinary()};
    if (xTaskCreate(bench_task, "bench", CODEC_TASK_STACK, &a, 5, NULL) != pdPASS) {
        ESP_LOGE(TAG, "BENCH: Task nicht erstellt");
    } else {
        xSemaphoreTake(a.done, portMAX_DELAY);
    }
    vSemaphoreDelete(a.done);
}
