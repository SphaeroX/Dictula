/* Dictula Firmware: Boot-Selbsttest, Speicher-Mount, dann Bedienschleife
 * (Button-FSM -> Recorder, LED-Muster). */
#include <stdio.h>

#include "ble.h"
#include "button_fsm.h"
#include "devtime.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "hal_button.h"
#include "hal_haptic.h"
#include "hal_imu.h"
#include "hal_led.h"
#include "hal_mic.h"
#include "hal_nor.h"
#include "hal_pins.h"
#include "haptic.h"
#include "led_pattern.h"
#include "notes.h"
#include "ota.h"
#include "pcm_dump.h"
#include "power.h"
#include "proto.h"
#include "recorder.h"
#include "storage.h"
#include "sync.h"

static const char *TAG = "dictula";

static led_engine_t s_leds;
volatile uint32_t g_main_loop_ms; /* Lebenszeichen der Hauptschleife (BLESTAT) */
static QueueHandle_t s_led_q;     /* LED-Wünsche aus anderen Tasks */
static QueueHandle_t s_hap_q;     /* Vibrationswünsche (nur V2) */
static haptic_t s_hap;
static volatile bool s_close_note; /* Speicher voll: Notiz in der Hauptschleife schließen */
static volatile bool
    s_note_closed; /* nach dem Segment geschlossen: Advertising in der Hauptschleife */

static uint32_t now_ms(void)
{
    return devtime_ms();
}

static void led_request(led_pattern_id_t p)
{
    xQueueSend(s_led_q, &p, 0);
}

/* Vibration (V2, Task_35): nur Rückmeldungen nach der Aufnahme; solange die Mikrofone laufen
 * (auch im Pre-Roll ab dem Drücken), bleibt der Motor gesperrt. */
static void haptic_request(haptic_pattern_t p)
{
    if (hal_haptic_present()) {
        xQueueSend(s_hap_q, &p, 0);
    }
}

static void selftest(void)
{
#if HAL_HW_V2
    /* V2: keine IMU, kein NOR; Aufnahmespeicher auf SD-NAND folgt in Task_36 */
    ESP_LOGI(TAG, "SELFTEST hw=V2 akku=%u %% (SYS %lu mV)", power_battery_percent(),
             (unsigned long)power_vsys_mv());
    return;
#endif
    uint8_t who = 0;
    esp_err_t err = hal_imu_init();
    if (err == ESP_OK) {
        err = hal_imu_read(LSM6DSL_REG_WHO_AM_I, &who, 1);
    }
    /* IMU zunächst aus; power.c schaltet die Wake-Erkennung im Modus DEEP_IMU ein */
    if (who == LSM6DSL_WHO_AM_I_VALUE) {
        hal_imu_power_down();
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
        led_request(LED_PAT_ERROR);
    }
}

static void on_recorder(rec_event_t ev, uint32_t rec_id)
{
    switch (ev) {
    case REC_EV_SAVED:
        /* Task_26: Segment an die offene Notiz gehängt; abgeholt wird erst nach dem Abschluss.
         * 60 s sichtbar, damit das Handy verbunden ist und "Synchronisieren" die Notiz schließt. */
        notes_saved(rec_id, devtime_ms());
        led_request(LED_PAT_SEGMENT);
        haptic_request(HAPTIC_SEGMENT);
        ble_event(BLEP_EV_RECORD_DONE, devtime_ms());
        if (notes_segment_done()) { /* Klick kam, während das Segment noch geschrieben wurde */
            s_note_closed = true;
        }
        break;
    case REC_EV_DISCARDED:
        led_request(LED_PAT_DISCARDED);
        haptic_request(HAPTIC_DISCARDED);
        if (notes_segment_done()) {
            s_note_closed = true;
        }
        break;
    case REC_EV_FULL:
        ESP_LOGW(TAG, "Speicher voll (rec=%lu)", (unsigned long)rec_id);
        led_request(LED_PAT_STORAGE_FULL);
        haptic_request(HAPTIC_ERROR);
        s_close_note = true;
        break;
    case REC_EV_ERROR:
        led_request(LED_PAT_ERROR);
        haptic_request(HAPTIC_ERROR);
        if (notes_segment_done()) {
            s_note_closed = true;
        }
        break;
    }
}

static void on_button(void *ctx, button_event_t ev, uint32_t t, uint32_t dur)
{
    (void)ctx;
    /* Ein vom Host angeforderter PCM-Mitschnitt (Task_05) hat Vorrang vor der Aufnahme. */
    if (pcm_dump_armed() || pcm_dump_active()) {
        pcm_dump_button(ev == BUTTON_EV_ARM || ev == BUTTON_EV_RECORD_START);
        return;
    }
    switch (ev) {
    case BUTTON_EV_ARM:
        notes_activity(t); /* Zeitfenster der offenen Notiz neu starten */
        recorder_arm(t);
        led_request(LED_PAT_ARMED);
        break;
    case BUTTON_EV_SHORT_CLICK:
    case BUTTON_EV_CANCEL: {
        /* Task_26: jeder Druck kürzer als die Haltezeit schließt die offene Notiz ab. Wird das
         * letzte Segment noch geschrieben, gehört es dazu; geschlossen wird danach. */
        bool tap = button_is_tap(ev);
        bool pending = recorder_finalizing();
        ESP_LOGI(TAG, "EV %s dur=%lu pending=%d",
                 ev == BUTTON_EV_SHORT_CLICK ? "short click" : "tap", (unsigned long)dur, pending);
        recorder_cancel();
        bool closed = tap && notes_request_close(pending);
        if (ev == BUTTON_EV_SHORT_CLICK) {
            ble_event(BLEP_EV_CLICK, devtime_ms()); /* Advertising; Dreifachklick = Pairing */
        } else if (closed) {
            ble_event(BLEP_EV_RECORD_DONE, devtime_ms()); /* Notiz fertig: sichtbar fürs Handy */
        }
        led_request(LED_PAT_OFF);
        if (power_battery_low()) {
            led_request(LED_PAT_BATTERY_LOW);
            haptic_request(HAPTIC_DISCARDED);
        } else if (closed || (pending && notes_open())) {
            led_request(LED_PAT_SAVED);
            haptic_request(HAPTIC_SAVED);
        } else if (ev == BUTTON_EV_SHORT_CLICK) {
            led_request(LED_PAT_STATUS_OK);
        }
        break;
    }
    case BUTTON_EV_RECORD_START:
        ESP_LOGI(TAG, "EV record start t=%lu", (unsigned long)t);
        recorder_start();
        led_request(LED_PAT_RECORDING);
        break;
    case BUTTON_EV_RECORD_STOP:
        ESP_LOGI(TAG, "EV record stop dur=%lu ms", (unsigned long)dur);
        recorder_stop();
        led_request(LED_PAT_OFF);
        break;
    case BUTTON_EV_DISCARD:
        ESP_LOGI(TAG, "EV discard dur=%lu ms (zu kurz)", (unsigned long)dur);
        recorder_discard();
        led_request(LED_PAT_OFF);
        break;
    }
}

void app_main(void)
{
    power_early_init();
    proto_set_hardware(HAL_HW_V2 ? PROTO_HW_V2 : PROTO_HW_V1);
    s_led_q = xQueueCreate(8, sizeof(led_pattern_id_t));
    s_hap_q = xQueueCreate(4, sizeof(haptic_pattern_t));
    haptic_init(&s_hap);
    hal_led_init();
    hal_haptic_init();
    hal_button_init();
    hal_mic_park(); /* SCK/WS LOW bis zur ersten Aufnahme (REVIEW.md C2) */
    led_engine_init(&s_leds);
    selftest();
    bool storage_ok = storage_init();
    if (!storage_ok) {
        led_request(LED_PAT_ERROR);
    }
    sync_init();
    /* V2 hat keine IMU; der Deep Sleep weckt dort über den Taster */
    power_set_imu_ok(HAL_HW_V2 || hal_imu_read(LSM6DSL_REG_WHO_AM_I, (uint8_t[1]){0}, 1) == ESP_OK);
    power_init();
    power_brownout_guard(); /* nach Brownout-Reset: kein Funk, Deep Sleep bis USB */
    notes_init(sync_note_timeout_min());
    recorder_init(on_recorder);
    ble_init();
    pcm_dump_init();
#ifdef DICTULA_SELFTEST_FAIL
    storage_ok = false; /* absichtlich defektes Image für den Rollback-Test (Task_19) */
#endif
    /* Nach einem Update: Aufnahmespeicher (Ring-Recovery) muss laufen, sonst Rollback. */
    if (ota_confirm(storage_ok)) {
        /* Nach einem Update 60 s sichtbar, damit die App wieder verbindet und die Version prüft */
        ble_event(BLEP_EV_CLICK, devtime_ms());
    }

    button_fsm_t fsm;
    button_fsm_init(&fsm, sync_hold_ms(), on_button, NULL);
    ESP_LOGI(TAG, "READY hold=%lu ms", (unsigned long)button_fsm_hold_ms(&fsm));
    power_mark_ready();

    uint8_t last_out = 0xFF;
    bool last_motor = false;
    bool last_usb = power_usb_connected();
    for (;;) {
        uint32_t now = now_ms();
        g_main_loop_ms = now;
        led_pattern_id_t p;
        while (xQueueReceive(s_led_q, &p, 0) == pdTRUE) {
            led_engine_play(&s_leds, p, now);
        }
        if (button_fsm_hold_ms(&fsm) != sync_hold_ms() &&
            button_fsm_state(&fsm) == BUTTON_STATE_IDLE) {
            button_fsm_set_hold_ms(&fsm, sync_hold_ms()); /* per CONFIG_SET geändert */
        }
        button_fsm_tick(&fsm, now, hal_button_is_pressed());
        haptic_pattern_t hp;
        while (xQueueReceive(s_hap_q, &hp, 0) == pdTRUE) {
            haptic_play(&s_hap, hp, now);
        }
        storage_idle(); /* V2: SD-NAND nach Leerlauf stromlos */
        bool motor = haptic_output(&s_hap, now, hal_mic_active());
        if (motor != last_motor) {
            hal_haptic_set(motor ? haptic_duty_permille(power_vsys_mv()) : 0);
            last_motor = motor;
        }
        uint8_t out = led_engine_output(&s_leds, now);
        if (out != last_out) {
            hal_led_set(HAL_LED_RED, out & LED_RED);
            hal_led_set(HAL_LED_GREEN, out & LED_GREEN);
            last_out = out;
        }
        bool fsm_idle = button_fsm_state(&fsm) == BUTTON_STATE_IDLE;
        /* Task_26: offene Notiz automatisch schließen (Zeitfenster, USB angesteckt, Speicher
         * voll); danach 60 s sichtbar, damit das Handy sie abholt. */
        notes_set_timeout_min(sync_note_timeout_min());
        bool usb = power_usb_connected();
        if (fsm_idle && !recorder_busy()) {
            bool closed = notes_close_if_expired(now);
            if (s_note_closed) {
                s_note_closed = false;
                closed = true;
            }
            if ((usb && !last_usb) || s_close_note) {
                closed = notes_close(s_close_note ? "full" : "usb") || closed;
                s_close_note = false;
            }
            if (closed) {
                ble_event(BLEP_EV_RECORD_DONE, now);
            }
            last_usb = usb;
        }
        if (fsm_idle) {
            power_rearm_button();
        }
        ble_tick(now, power_usb_connected());
        /* Pairing-Fenster offen: grünes Blinken (docs/architecture.md, LED-Muster Advertising) */
        led_engine_indicate(&s_leds, LED_PAT_ADVERTISING, fsm_idle && ble_pairing_open(now), now);
        power_inputs_t in = {
            .recording = recorder_busy() || pcm_dump_active(),
            .syncing = ble_radio_on(),
            .button_active = !fsm_idle || hal_button_is_pressed(),
            .led_busy = out != 0 || led_engine_busy(&s_leds, now) || s_leds.bg != LED_PAT_OFF ||
                        haptic_busy(&s_hap, now),
        };
        if (power_update(&in)) {
            /* Nichts zu tun: blockieren, Light Sleep übernimmt; Button weckt per Interrupt */
            power_wait_button(power_wait_timeout_ms());
        } else {
            vTaskDelay(pdMS_TO_TICKS(5));
        }
    }
}
