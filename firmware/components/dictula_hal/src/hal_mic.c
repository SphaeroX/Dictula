#include "hal_mic.h"

#include "driver/gpio.h"
#include "esp_attr.h"
#include "hal_pins.h"

#if HAL_HW_V2
/* Zwei IM73D122 an einer Datenleitung, I2S-PDM-RX roh (16 Bit je Slot, Stereo), Dezimierung
 * in Software (dictula_core/pdm_decim, docs/research/Task_35-pdm-dezimierung.md). */
#include "driver/i2s_pdm.h"
#include "pdm_decim.h"

#if CONFIG_DICTULA_PDM_CLK_1536K
#define PDM_CLK_HZ 1536000u
#define PDM_CLK_SEL PDM_CLK_1536K
#define WORDS_PER_FRAME 12u /* 16-kHz-Frame = 6 Wörter je Kanal */
#else
#define PDM_CLK_HZ 768000u
#define PDM_CLK_SEL PDM_CLK_768K
#define WORDS_PER_FRAME 6u
#endif
#define RAW_WORDS 960u

static i2s_chan_handle_t s_rx;
static volatile uint32_t s_overflows;
static pdm_decim_t s_dec;
static uint16_t s_raw[RAW_WORDS];

static bool IRAM_ATTR on_ovf(i2s_chan_handle_t h, i2s_event_data_t *ev, void *ctx)
{
    (void)h;
    (void)ev;
    (void)ctx;
    s_overflows++;
    return false;
}

uint32_t hal_mic_overflows(void)
{
    return s_overflows;
}

bool hal_mic_active(void)
{
    return s_rx != NULL;
}

esp_err_t hal_mic_start(uint32_t sample_rate_hz)
{
    if (s_rx) {
        return ESP_ERR_INVALID_STATE;
    }
    if (sample_rate_hz != PDM_OUT_RATE_HZ) {
        return ESP_ERR_NOT_SUPPORTED;
    }
    i2s_chan_config_t chan = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);
    chan.dma_desc_num = 8;
    chan.dma_frame_num = 480; /* 8 × 480 Rohframes: bei 768 kHz 80 ms */
    esp_err_t err = i2s_new_channel(&chan, NULL, &s_rx);
    if (err != ESP_OK) {
        return err;
    }
    i2s_pdm_rx_config_t cfg = {
        .clk_cfg = I2S_PDM_RX_CLK_DEFAULT_CONFIG(PDM_CLK_HZ),
        .slot_cfg =
            I2S_PDM_RX_SLOT_RAW_FMT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO),
        .gpio_cfg = {.clk = HAL_PIN_PDM_CLK, .din = HAL_PIN_PDM_DAT},
    };
    err = i2s_channel_init_pdm_rx_mode(s_rx, &cfg);
    if (err == ESP_OK) {
        i2s_event_callbacks_t cbs = {.on_recv_q_ovf = on_ovf};
        err = i2s_channel_register_event_callback(s_rx, &cbs, NULL);
    }
    if (err == ESP_OK) {
#if CONFIG_DICTULA_PDM_LSB_FIRST
        pdm_decim_init(&s_dec, PDM_CLK_SEL, true);
#else
        pdm_decim_init(&s_dec, PDM_CLK_SEL, false);
#endif
        err = i2s_channel_enable(s_rx);
    }
    if (err != ESP_OK) {
        i2s_del_channel(s_rx);
        s_rx = NULL;
    }
    return err;
}

esp_err_t hal_mic_read(int32_t *lr, size_t frames, size_t *frames_read, uint32_t timeout_ms)
{
    size_t got = 0;
    esp_err_t err = ESP_OK;
    while (got < frames) {
        size_t want = (frames - got) * WORDS_PER_FRAME;
        if (want > RAW_WORDS) {
            want = RAW_WORDS;
        }
        size_t bytes = 0;
        err = i2s_channel_read(s_rx, s_raw, want * sizeof(uint16_t), &bytes, timeout_ms);
        got +=
            pdm_decim_process(&s_dec, s_raw, bytes / sizeof(uint16_t), &lr[2 * got], frames - got);
        if (err != ESP_OK || bytes == 0) {
            break;
        }
    }
    *frames_read = got;
    return err;
}

esp_err_t hal_mic_stop(void)
{
    if (!s_rx) {
        return ESP_OK;
    }
    i2s_channel_disable(s_rx);
    esp_err_t err = i2s_del_channel(s_rx);
    s_rx = NULL;
    hal_mic_park();
    return err;
}

void hal_mic_park(void)
{
    /* Takt LOW: beide Mikrofone im Schlaf (< 1 µA); Daten mit Pulldown (kein offener Eingang) */
    gpio_config_t clk = {.pin_bit_mask = 1ULL << HAL_PIN_PDM_CLK, .mode = GPIO_MODE_OUTPUT};
    gpio_config(&clk);
    gpio_set_level(HAL_PIN_PDM_CLK, 0);
    gpio_config_t dat = {
        .pin_bit_mask = 1ULL << HAL_PIN_PDM_DAT,
        .mode = GPIO_MODE_INPUT,
        .pull_down_en = GPIO_PULLDOWN_ENABLE,
    };
    gpio_config(&dat);
    gpio_sleep_sel_dis(HAL_PIN_PDM_CLK);
    gpio_sleep_sel_dis(HAL_PIN_PDM_DAT);
}

#else
#include "driver/i2s_std.h"
static i2s_chan_handle_t s_rx;
static volatile uint32_t s_overflows;

static bool IRAM_ATTR on_ovf(i2s_chan_handle_t h, i2s_event_data_t *ev, void *ctx)
{
    (void)h;
    (void)ev;
    (void)ctx;
    s_overflows++;
    return false;
}

uint32_t hal_mic_overflows(void)
{
    return s_overflows;
}

bool hal_mic_active(void)
{
    return s_rx != NULL;
}

esp_err_t hal_mic_start(uint32_t sample_rate_hz)
{
    if (s_rx) {
        return ESP_ERR_INVALID_STATE;
    }
    i2s_chan_config_t chan = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);
    chan.dma_desc_num = 8;
    chan.dma_frame_num = 320; /* 8 × 320 Frames Puffer: bei 16 kHz 160 ms */
    esp_err_t err = i2s_new_channel(&chan, NULL, &s_rx);
    if (err != ESP_OK) {
        return err;
    }
    i2s_std_config_t cfg = {
        .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(sample_rate_hz),
        .slot_cfg =
            I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_32BIT, I2S_SLOT_MODE_STEREO),
        .gpio_cfg =
            {
                .mclk = I2S_GPIO_UNUSED,
                .bclk = HAL_PIN_I2S_SCK,
                .ws = HAL_PIN_I2S_WS,
                .dout = I2S_GPIO_UNUSED,
                .din = HAL_PIN_I2S_SD,
            },
    };
    err = i2s_channel_init_std_mode(s_rx, &cfg);
    if (err == ESP_OK) {
        i2s_event_callbacks_t cbs = {.on_recv_q_ovf = on_ovf};
        err = i2s_channel_register_event_callback(s_rx, &cbs, NULL);
    }
    if (err == ESP_OK) {
        err = i2s_channel_enable(s_rx);
    }
    if (err != ESP_OK) {
        i2s_del_channel(s_rx);
        s_rx = NULL;
    }
    return err;
}

esp_err_t hal_mic_read(int32_t *lr, size_t frames, size_t *frames_read, uint32_t timeout_ms)
{
    size_t bytes = 0;
    esp_err_t err = i2s_channel_read(s_rx, lr, frames * 2 * sizeof(int32_t), &bytes, timeout_ms);
    *frames_read = bytes / (2 * sizeof(int32_t));
    return err;
}

esp_err_t hal_mic_stop(void)
{
    if (!s_rx) {
        return ESP_OK;
    }
    i2s_channel_disable(s_rx);
    esp_err_t err = i2s_del_channel(s_rx);
    s_rx = NULL;
    hal_mic_park();
    return err;
}

void hal_mic_park(void)
{
    gpio_config_t g = {
        .pin_bit_mask = (1ULL << HAL_PIN_I2S_SCK) | (1ULL << HAL_PIN_I2S_WS),
        .mode = GPIO_MODE_OUTPUT,
    };
    gpio_config(&g);
    gpio_set_level(HAL_PIN_I2S_SCK, 0);
    gpio_set_level(HAL_PIN_I2S_WS, 0);
    /* Normal-Konfiguration (Ausgang LOW) auch im Light Sleep behalten */
    gpio_sleep_sel_dis(HAL_PIN_I2S_SCK);
    gpio_sleep_sel_dis(HAL_PIN_I2S_WS);
}
#endif
