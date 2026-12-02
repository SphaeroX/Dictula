/* Dictula Firmware: Boot-Selbsttest, dann Bedienschleife (Button-FSM + LED-Muster).
 * Der Recorder ist bis Task_07 nur simuliert (Log); der PCM-Debugmitschnitt (Task_05) hängt am
 * Button. */
#include <stdio.h>

#include "button_fsm.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "hal_button.h"
#include "hal_imu.h"
#include "hal_led.h"
#include "hal_nor.h"
#include "led_pattern.h"
#include "pcm_dump.h"
#include "storage.h"

static const char *TAG = "dictula";

static led_engine_t s_leds;

static uint32_t now_ms(void)
{
    return (uint32_t)(esp_timer_get_time() / 1000);
}

static void selftest(void)
{
    uint8_t who = 0;
    esp_err_t err = hal_imu_init();
    if (err == ESP_OK) {
        err = hal_imu_read(LSM6DSL_REG_WHO_AM_I, &who, 1);
    }
    ESP_LOGI(TAG, "SELFTEST imu who_am_i=0x%02x %s", who,
             who == LSM6DSL_WHO_AM_I_VALUE ? "OK" : "FAIL");

    uint8_t id[3] = {0};
    err = hal_nor_init();
    if (err == ESP_OK) {
        err = hal_nor_read_jedec(id);
    }
    bool nor_ok = id[0] == HAL_NOR_JEDEC_WINBOND && id[2] == HAL_NOR_JEDEC_CAP_128MBIT;
    ESP_LOGI(TAG, "SELFTEST nor jedec=%02x %02x %02x %s", id[0], id[1], id[2],
             nor_ok ? "OK" : "FAIL");
    if (who != LSM6DSL_WHO_AM_I_VALUE || !nor_ok) {
        led_engine_play(&s_leds, LED_PAT_ERROR, now_ms());
    }
}

static void on_button(void *ctx, button_event_t ev, uint32_t t, uint32_t dur)
{
    (void)ctx;
    uint32_t now = now_ms();
    if (ev != BUTTON_EV_ARM && ev != BUTTON_EV_RECORD_START) {
        pcm_dump_button(false);
    }
    switch (ev) {
    case BUTTON_EV_ARM:
        ESP_LOGI(TAG, "EV arm t=%lu (pre-roll ab hier)", (unsigned long)t);
        led_engine_play(&s_leds, LED_PAT_ARMED, now);
        pcm_dump_button(true);
        break;
    case BUTTON_EV_SHORT_CLICK:
        ESP_LOGI(TAG, "EV short click dur=%lu -> status", (unsigned long)dur);
        led_engine_play(&s_leds, LED_PAT_OFF, now);
        led_engine_play(&s_leds, LED_PAT_STATUS_OK, now);
        break;
    case BUTTON_EV_CANCEL:
        ESP_LOGI(TAG, "EV cancel dur=%lu", (unsigned long)dur);
        led_engine_play(&s_leds, LED_PAT_OFF, now);
        break;
    case BUTTON_EV_RECORD_START:
        ESP_LOGI(TAG, "EV record start t=%lu", (unsigned long)t);
        led_engine_play(&s_leds, LED_PAT_RECORDING, now);
        break;
    case BUTTON_EV_RECORD_STOP:
        ESP_LOGI(TAG, "EV record stop dur=%lu ms (simuliert gespeichert)", (unsigned long)dur);
        led_engine_play(&s_leds, LED_PAT_OFF, now);
        led_engine_play(&s_leds, LED_PAT_SAVED, now);
        break;
    case BUTTON_EV_DISCARD:
        ESP_LOGI(TAG, "EV discard dur=%lu ms (zu kurz)", (unsigned long)dur);
        led_engine_play(&s_leds, LED_PAT_OFF, now);
        led_engine_play(&s_leds, LED_PAT_DISCARDED, now);
        break;
    }
}

void app_main(void)
{
    hal_led_init();
    hal_button_init();
    led_engine_init(&s_leds);
    selftest();
    if (!storage_init()) {
        led_engine_play(&s_leds, LED_PAT_ERROR, now_ms());
    }
    pcm_dump_init();

    button_fsm_t fsm;
    button_fsm_init(&fsm, BUTTON_HOLD_DEFAULT_MS, on_button, NULL);
    ESP_LOGI(TAG, "READY hold=%lu ms", (unsigned long)button_fsm_hold_ms(&fsm));

    uint8_t last_out = 0xFF;
    for (;;) {
        uint32_t now = now_ms();
        button_fsm_tick(&fsm, now, hal_button_is_pressed());
        uint8_t out = led_engine_output(&s_leds, now);
        if (out != last_out) {
            hal_led_set(HAL_LED_RED, out & LED_RED);
            hal_led_set(HAL_LED_GREEN, out & LED_GREEN);
            last_out = out;
        }
        vTaskDelay(pdMS_TO_TICKS(5));
    }
}
