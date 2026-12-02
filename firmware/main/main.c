/* Task_03 Bring-up: Selbsttest aller Peripherie, danach Button-Echo auf der grünen LED. */
#include <stdio.h>

#include "crc32.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "hal_button.h"
#include "hal_imu.h"
#include "hal_led.h"
#include "hal_nor.h"

static const char *TAG = "dictula";

static void led_selftest(void)
{
    ESP_LOGI(TAG, "LED: rot an");
    hal_led_set(HAL_LED_RED, true);
    vTaskDelay(pdMS_TO_TICKS(700));
    ESP_LOGI(TAG, "LED: rot aus, gruen an");
    hal_led_set(HAL_LED_RED, false);
    hal_led_set(HAL_LED_GREEN, true);
    vTaskDelay(pdMS_TO_TICKS(700));
    ESP_LOGI(TAG, "LED: beide an");
    hal_led_set(HAL_LED_RED, true);
    vTaskDelay(pdMS_TO_TICKS(700));
    hal_led_set(HAL_LED_RED, false);
    hal_led_set(HAL_LED_GREEN, false);
    ESP_LOGI(TAG, "LED: beide aus");
}

void app_main(void)
{
    hal_led_init();
    hal_button_init();

    ESP_LOGI(TAG, "Bring-up, crc32(\"123456789\")=%08lx",
             (unsigned long)crc32_compute((const uint8_t *)"123456789", 9));

    uint8_t who = 0;
    esp_err_t err = hal_imu_init();
    if (err == ESP_OK) {
        err = hal_imu_read(LSM6DSL_REG_WHO_AM_I, &who, 1);
    }
    ESP_LOGI(TAG, "SELFTEST imu who_am_i=0x%02x (erwartet 0x%02x) %s err=%s", who,
             LSM6DSL_WHO_AM_I_VALUE, who == LSM6DSL_WHO_AM_I_VALUE ? "OK" : "FAIL",
             esp_err_to_name(err));

    uint8_t id[3] = {0};
    err = hal_nor_init();
    if (err == ESP_OK) {
        err = hal_nor_read_jedec(id);
    }
    ESP_LOGI(TAG, "SELFTEST nor jedec=%02x %02x %02x %s err=%s", id[0], id[1], id[2],
             (id[0] == HAL_NOR_JEDEC_WINBOND && id[2] == HAL_NOR_JEDEC_CAP_128MBIT) ? "OK" : "FAIL",
             esp_err_to_name(err));

    led_selftest();

    bool last = hal_button_is_pressed();
    ESP_LOGI(TAG, "BUTTON start=%s", last ? "gedrueckt" : "losgelassen");
    for (;;) {
        bool now = hal_button_is_pressed();
        if (now != last) {
            ESP_LOGI(TAG, "BUTTON %s", now ? "gedrueckt" : "losgelassen");
            hal_led_set(HAL_LED_GREEN, now);
            last = now;
        }
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}
