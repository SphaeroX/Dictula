#include "hal_mic.h"

#include "driver/gpio.h"
#include "driver/i2s_std.h"
#include "esp_attr.h"
#include "hal_pins.h"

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
