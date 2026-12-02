#include "power.h"

#include <stdio.h>
#include <string.h>

#include "battery_model.h"
#include "driver/gpio.h"
#include "driver/usb_serial_jtag.h"
#include "esp_attr.h"
#include "esp_log.h"
#include "esp_pm.h"
#include "esp_sleep.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "hal_pins.h"
#include "nvs.h"
#include "storage.h"

static const char *TAG = "power";

#define USB_GONE_MS 3000u /* so lange getrennt, bevor Schlaf erlaubt ist */
#define BATT_SAVE_MS (10u * 60u * 1000u)

static esp_pm_lock_handle_t s_nosleep; /* Hauptschleife: wach bleiben */
static esp_pm_lock_handle_t s_busy_cpu, s_busy_nosleep;
static bool s_nosleep_held;
static TaskHandle_t s_main_task;
static battery_model_t s_bm;
static int64_t s_last_us, s_usb_seen_us, s_batt_saved_us;
static int64_t s_force_until_us;
static bool s_waited;
/* Automatischer Light Sleep: Summe und Anzahl (Callback der PM-Schicht) */
static volatile int64_t s_auto_sleep_us;
static volatile uint32_t s_auto_sleeps;
static int64_t s_accounted_sleep_us;

static esp_err_t IRAM_ATTR on_sleep_exit(int64_t slept_us, void *arg)
{
    (void)arg;
    s_auto_sleep_us += slept_us;
    s_auto_sleeps++;
    return ESP_OK;
}

/* Ergebnis des SLEEPTEST über den Neustart retten */
static RTC_NOINIT_ATTR uint32_t s_test_magic;
static RTC_NOINIT_ATTR int64_t s_test_sleep_us, s_test_total_us;
static RTC_NOINIT_ATTR uint32_t s_test_wakes;
#define TEST_MAGIC 0x5EE9C0DEu
static char s_test_result[128];

static volatile int64_t s_isr_us;

int64_t power_button_isr_us(void)
{
    return s_isr_us;
}

static void IRAM_ATTR button_isr(void *arg)
{
    (void)arg;
    s_isr_us = esp_timer_get_time();
    /* Level-Interrupt (wie die Wake-Quelle): einmal melden, dann bis zum Loslassen aus */
    gpio_intr_disable(HAL_PIN_BUTTON);
    BaseType_t hp = pdFALSE;
    if (s_main_task) {
        vTaskNotifyGiveFromISR(s_main_task, &hp);
    }
    portYIELD_FROM_ISR(hp);
}

static void battery_load(void)
{
    bm_init(&s_bm, BM_CAPACITY_UAH, BM_CAPACITY_UAH); /* ohne Historie: voll annehmen */
    nvs_handle_t h = storage_nvs();
    uint8_t blob[BM_BLOB_SIZE];
    size_t len = sizeof blob;
    if (h && nvs_get_blob(h, "battery", blob, &len) == ESP_OK) {
        bm_load(&s_bm, blob, len);
    }
    if (esp_reset_reason() == ESP_RST_BROWNOUT) {
        bm_brownout(&s_bm);
        ESP_LOGW(TAG, "Reset durch Unterspannung: Akku fast leer");
    }
}

static void battery_save(void)
{
    nvs_handle_t h = storage_nvs();
    if (!h) {
        return;
    }
    uint8_t blob[BM_BLOB_SIZE];
    bm_save(&s_bm, blob);
    nvs_set_blob(h, "battery", blob, sizeof blob);
    nvs_commit(h);
}

void power_init(void)
{
    s_main_task = xTaskGetCurrentTaskHandle();
    esp_pm_config_t pm = {.max_freq_mhz = 160, .min_freq_mhz = 40, .light_sleep_enable = true};
    ESP_ERROR_CHECK(esp_pm_configure(&pm));
    esp_pm_lock_create(ESP_PM_NO_LIGHT_SLEEP, 0, "main", &s_nosleep);
    esp_pm_lock_create(ESP_PM_NO_LIGHT_SLEEP, 0, "busy", &s_busy_nosleep);
    esp_pm_lock_create(ESP_PM_CPU_FREQ_MAX, 0, "busy_cpu", &s_busy_cpu);
    esp_pm_lock_acquire(s_nosleep);
    s_nosleep_held = true;

    /* Button weckt aus dem Light Sleep (Level LOW) und meldet sich per Interrupt */
    gpio_sleep_sel_dis(HAL_PIN_BUTTON); /* Pull-up im Schlaf behalten */
    gpio_sleep_sel_dis(HAL_PIN_NOR_CS); /* CS bleibt HIGH: Flash bleibt abgewählt */
    gpio_wakeup_enable(HAL_PIN_BUTTON, GPIO_INTR_LOW_LEVEL);
    esp_sleep_enable_gpio_wakeup();
    gpio_install_isr_service(0);
    gpio_isr_handler_add(HAL_PIN_BUTTON, button_isr, NULL);
    gpio_intr_enable(HAL_PIN_BUTTON);

    esp_pm_sleep_cbs_register_config_t cbs = {.exit_cb = on_sleep_exit};
    esp_pm_light_sleep_register_cbs(&cbs);

    battery_load();
    s_last_us = s_usb_seen_us = s_batt_saved_us = esp_timer_get_time();

    if (s_test_magic == TEST_MAGIC) {
        snprintf(s_test_result, sizeof s_test_result,
                 "total=%lld ms sleep=%lld ms (%.1f %%) wakes=%lu",
                 (long long)(s_test_total_us / 1000), (long long)(s_test_sleep_us / 1000),
                 s_test_total_us ? 100.0 * (double)s_test_sleep_us / (double)s_test_total_us : 0.0,
                 (unsigned long)s_test_wakes);
        ESP_LOGI(TAG, "SLEEPTEST result: %s", s_test_result);
    }
    s_test_magic = 0;
    ESP_LOGI(TAG, "Akku geschätzt %u %%%s", bm_percent(&s_bm), bm_low(&s_bm) ? " (niedrig)" : "");
}

bool power_usb_connected(void)
{
    return usb_serial_jtag_is_connected();
}

bool power_update(power_inputs_t *in)
{
    int64_t now = esp_timer_get_time();
    bool usb = usb_serial_jtag_is_connected();
    if (usb) {
        s_usb_seen_us = now;
    }
    /* Gerade erst getrennt (oder SOF kurz ausgeblieben): noch nicht schlafen */
    in->usb_connected = usb || (now - s_usb_seen_us) < (int64_t)USB_GONE_MS * 1000;
    in->force_sleep_test = now < s_force_until_us;

    /* Geschlafene Zeit als SLEEP buchen, den Rest im aktuellen Zustand */
    int64_t slept = s_auto_sleep_us - s_accounted_sleep_us;
    s_accounted_sleep_us += slept;
    int64_t dt = now - s_last_us;
    if (slept > dt) {
        slept = dt;
    }
    bm_account(&s_bm, power_state(in, true), (uint32_t)(slept / 1000));
    bm_account(&s_bm, power_state(in, false), (uint32_t)((dt - slept) / 1000));
    s_last_us = now;
    s_waited = false;
    if (now - s_batt_saved_us > (int64_t)BATT_SAVE_MS * 1000) {
        battery_save();
        s_batt_saved_us = now;
    }

    bool can = power_can_sleep(in);
    if (can && s_nosleep_held) {
        esp_pm_lock_release(s_nosleep);
        s_nosleep_held = false;
    } else if (!can && !s_nosleep_held) {
        esp_pm_lock_acquire(s_nosleep);
        s_nosleep_held = true;
    }
    return can;
}

void power_wait_button(uint32_t timeout_ms)
{
    s_waited = true;
    ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(timeout_ms));
}

void power_rearm_button(void)
{
    if (gpio_get_level(HAL_PIN_BUTTON) == 1) {
        gpio_intr_enable(HAL_PIN_BUTTON);
    }
}

uint8_t power_battery_percent(void)
{
    return bm_percent(&s_bm);
}

bool power_battery_low(void)
{
    return bm_low(&s_bm);
}

void power_busy_acquire(void)
{
    esp_pm_lock_acquire(s_busy_cpu);
    esp_pm_lock_acquire(s_busy_nosleep);
}

void power_busy_release(void)
{
    esp_pm_lock_release(s_busy_nosleep);
    esp_pm_lock_release(s_busy_cpu);
}

/* Schläft trotz USB für s Sekunden (Hauptschleife blockiert), misst die Schlafzeit über die
 * Sleep-Statistik und startet dann neu, weil USB-Serial-JTAG nach dem Light Sleep nicht
 * zuverlässig weiterläuft. Das Ergebnis erscheint im Boot-Log. */
static void sleep_test(uint32_t secs)
{
    ESP_LOGI(TAG, "SLEEPTEST %lu s: USB fällt aus, Neustart danach", (unsigned long)secs);
    vTaskDelay(pdMS_TO_TICKS(200));
    battery_save();
    int64_t t0 = esp_timer_get_time();
    int64_t sleep_us = 0;
    uint32_t wakes = 0;
    s_force_until_us = t0 + (int64_t)secs * 1000000;
    /* Eigene, deterministische Messung: manueller Light Sleep in 1-s-Schritten, wie ihn der
     * automatische Modus bei blockierter Hauptschleife auch durchführt. */
    while (esp_timer_get_time() < s_force_until_us) {
        esp_sleep_enable_timer_wakeup(1000000);
        int64_t a = esp_timer_get_time();
        esp_light_sleep_start();
        sleep_us += esp_timer_get_time() - a;
        wakes++;
    }
    s_test_total_us = esp_timer_get_time() - t0;
    s_test_sleep_us = sleep_us;
    s_test_wakes = wakes;
    s_test_magic = TEST_MAGIC;
    esp_restart();
}

static void autosleep_done(void *arg)
{
    (void)arg;
    s_test_total_us = esp_timer_get_time() - s_test_total_us;
    s_test_sleep_us = s_auto_sleep_us - s_test_sleep_us;
    s_test_wakes = s_auto_sleeps - s_test_wakes;
    s_test_magic = TEST_MAGIC;
    esp_restart();
}

/* Wie im echten Standby: Policy erlaubt Schlaf (trotz USB), Hauptschleife blockiert, die
 * PM-Schicht schläft automatisch; nach s Sekunden Neustart mit Statistik. */
static void autosleep_test(uint32_t secs)
{
    ESP_LOGI(TAG, "AUTOSLEEP %lu s: USB fällt aus, Neustart danach", (unsigned long)secs);
    vTaskDelay(pdMS_TO_TICKS(200));
    battery_save();
    s_test_total_us = esp_timer_get_time();
    s_test_sleep_us = s_auto_sleep_us;
    s_test_wakes = s_auto_sleeps;
    static esp_timer_handle_t t;
    const esp_timer_create_args_t a = {.callback = autosleep_done, .name = "autosleep"};
    esp_timer_create(&a, &t);
    esp_timer_start_once(t, (uint64_t)secs * 1000000);
    s_force_until_us = esp_timer_get_time() + (int64_t)secs * 1000000 + 1000000;
    xTaskNotifyGive(s_main_task); /* Hauptschleife neu bewerten lassen */
}

bool power_command(const char *line)
{
    unsigned long secs = 0;
    if (sscanf(line, "AUTOSLEEP %lu", &secs) == 1) {
        autosleep_test((uint32_t)secs);
        return true;
    }
    if (sscanf(line, "SLEEPTEST %lu", &secs) == 1) {
        sleep_test((uint32_t)secs);
        return true;
    }
    if (strcmp(line, "SLEEPSTAT") == 0) {
        ESP_LOGI(TAG, "SLEEPSTAT %s", s_test_result[0] ? s_test_result : "kein Test seit Boot");
        return true;
    }
    if (strcmp(line, "BATT") == 0) {
        int64_t up = esp_timer_get_time();
        ESP_LOGI(TAG,
                 "BATT %u %% level=%llu uAh low=%d usb=%d auto_sleep=%lld ms (%.1f %% von %lld s) "
                 "sleeps=%lu",
                 bm_percent(&s_bm), (unsigned long long)s_bm.level_uah, bm_low(&s_bm),
                 usb_serial_jtag_is_connected(), (long long)(s_auto_sleep_us / 1000),
                 up ? 100.0 * (double)s_auto_sleep_us / (double)up : 0.0, (long long)(up / 1000000),
                 (unsigned long)s_auto_sleeps);
        return true;
    }
    return false;
}
