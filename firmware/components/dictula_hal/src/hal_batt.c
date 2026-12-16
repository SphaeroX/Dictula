#include "hal_batt.h"

#include "hal_pins.h"

#if HAL_HW_V2
#include "driver/gpio.h"
#include "esp_adc/adc_cali.h"
#include "esp_adc/adc_cali_scheme.h"
#include "esp_adc/adc_oneshot.h"

#define SAMPLES 8

static adc_oneshot_unit_handle_t s_adc;
static adc_cali_handle_t s_cali;

esp_err_t hal_batt_init(void)
{
    if (s_adc) {
        return ESP_OK;
    }
    gpio_config_t in = {
        .pin_bit_mask = (1ULL << HAL_PIN_CHG_STAT) | (1ULL << HAL_PIN_CHG_FAULT),
        .mode = GPIO_MODE_INPUT, /* 10 k Pull-ups auf der Platine */
    };
    gpio_config(&in);
    adc_oneshot_unit_init_cfg_t u = {.unit_id = ADC_UNIT_1};
    esp_err_t err = adc_oneshot_new_unit(&u, &s_adc);
    if (err != ESP_OK) {
        return err;
    }
    /* 1 M / 1 M: am Pin höchstens 2,25 V (SYS 4,5 V mit USB) -> 12 dB Dämpfung */
    adc_oneshot_chan_cfg_t c = {.atten = ADC_ATTEN_DB_12, .bitwidth = ADC_BITWIDTH_DEFAULT};
    err = adc_oneshot_config_channel(s_adc, (adc_channel_t)HAL_ADC_CHANNEL_VSYS, &c);
    if (err != ESP_OK) {
        return err;
    }
    adc_cali_curve_fitting_config_t cc = {
        .unit_id = ADC_UNIT_1,
        .chan = (adc_channel_t)HAL_ADC_CHANNEL_VSYS,
        .atten = ADC_ATTEN_DB_12,
        .bitwidth = ADC_BITWIDTH_DEFAULT,
    };
    if (adc_cali_create_scheme_curve_fitting(&cc, &s_cali) != ESP_OK) {
        s_cali = NULL; /* ohne eFuse-Kalibrierung: Rohwert linear (ungenauer) */
    }
    return ESP_OK;
}

esp_err_t hal_batt_read_adc_mv(uint32_t *mv)
{
    if (!s_adc) {
        return ESP_ERR_INVALID_STATE;
    }
    int sum = 0;
    for (int i = 0; i < SAMPLES; i++) {
        int raw = 0;
        esp_err_t err = adc_oneshot_read(s_adc, (adc_channel_t)HAL_ADC_CHANNEL_VSYS, &raw);
        if (err != ESP_OK) {
            return err;
        }
        int v = 0;
        if (s_cali) {
            adc_cali_raw_to_voltage(s_cali, raw, &v);
        } else {
            v = raw * 3300 / 4095;
        }
        sum += v;
    }
    *mv = (uint32_t)(sum / SAMPLES);
    return ESP_OK;
}

bool hal_batt_chg_low(void)
{
    return gpio_get_level(HAL_PIN_CHG_STAT) == 0;
}

bool hal_batt_fault(void)
{
    return gpio_get_level(HAL_PIN_CHG_FAULT) == 0;
}

#else

esp_err_t hal_batt_init(void)
{
    return ESP_ERR_NOT_SUPPORTED;
}

esp_err_t hal_batt_read_adc_mv(uint32_t *mv)
{
    *mv = 0;
    return ESP_ERR_NOT_SUPPORTED;
}

bool hal_batt_chg_low(void)
{
    return false;
}

bool hal_batt_fault(void)
{
    return false;
}
#endif
