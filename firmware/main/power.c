#include "power.h"

#include <stdio.h>
#include <string.h>

#include "batt_meter.h"
#include "battery_model.h"
#include "brownout_guard.h"
#include "dconfig.h"
#include "devtime.h"
#include "driver/gpio.h"
#include "driver/rtc_io.h"
#include "driver/usb_serial_jtag.h"
#include "esp_attr.h"
#include "esp_log.h"
#include "esp_pm.h"
#include "esp_sleep.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "hal_batt.h"
#include "hal_haptic.h"
#include "hal_imu.h"
#include "hal_nor.h"
#include "hal_pins.h"
#include "nvs.h"
#include "power_fsm.h"
#include "rtcmem.h"
#include "sleep_pins.h"
#include "soc/soc_caps.h"
#include "storage.h"
#include "sync.h"

static const char *TAG = "power";

/* Pinplan des Kerns (sleep_pins.h) muss zum Pinout der HAL passen */
#if HAL_HW_V2
_Static_assert(SLEEP_V2_SD_PWR_EN == HAL_PIN_SD_PWR_EN, "SD_PWR_EN");
#define deep_pins sleep_pins_deep_v2
#else
_Static_assert(SLEEP_PIN_NOR_CS == HAL_PIN_NOR_CS, "CS");
_Static_assert(SLEEP_PIN_NOR_CLK == HAL_PIN_NOR_CLK, "CLK");
_Static_assert(SLEEP_PIN_NOR_MOSI == HAL_PIN_NOR_MOSI, "MOSI");
_Static_assert(SLEEP_PIN_I2S_SCK == HAL_PIN_I2S_SCK, "SCK");
_Static_assert(SLEEP_PIN_I2S_WS == HAL_PIN_I2S_WS, "WS");
#define deep_pins sleep_pins_deep
#endif

/* Brownout-Wächter (Task_27): überlebt den Deep Sleep, Prüfwert gegen Müll nach Kaltstart */
static RTC_NOINIT_ATTR bog_state_t s_bog;

#define USB_GONE_MS 3000u /* so lange getrennt, bevor Schlaf erlaubt ist */
#define BATT_SAVE_MS (10u * 60u * 1000u)

static esp_pm_lock_handle_t s_nosleep; /* Hauptschleife: wach bleiben */
static esp_pm_lock_handle_t s_busy_cpu, s_busy_nosleep;
static bool s_nosleep_held;
static TaskHandle_t s_main_task;
static void go_deep(uint64_t timer_us, bool imu_wake);
static battery_model_t s_bm;
static uint32_t s_vsys_mv;
#if HAL_HW_V2
/* Hardware V2 (Task_35): gemessene Akkuspannung statt Modell */
static batt_meter_t s_meter;
static int64_t s_meter_us;
#define METER_PERIOD_MS 5000u
#endif
static int64_t s_last_us, s_usb_seen_us, s_batt_saved_us;
static int64_t s_force_until_us;
static bool s_waited;
/* DEEP_IMU (Task_10) */
static pfsm_t s_pfsm;
static uint8_t s_cfg_mode = 0xFF;
static uint16_t s_cfg_window;
static uint8_t s_cfg_thr = 0xFF;
static bool s_imu_ok;
static bool s_imu_armed;
static char s_wake_info[200];
static RTC_NOINIT_ATTR uint32_t s_wake_due_ms; /* erwarteter Timer-Wake (Gerätezeit) */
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

static void deep_wake_restore(void);
static pfsm_wake_t wake_kind(void);
static void deep_mode_update(power_inputs_t *in);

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

#if HAL_HW_V2
static void meter_sample(bool usb)
{
    uint32_t adc = 0;
    if (hal_batt_read_adc_mv(&adc) != ESP_OK) {
        return;
    }
    s_vsys_mv = bmeter_vsys_mv(adc);
    bmeter_sample(&s_meter, s_vsys_mv, usb, hal_batt_chg_low(), devtime_ms());
    s_meter_us = esp_timer_get_time();
}
#endif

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
#if !HAL_HW_V2
    gpio_sleep_sel_dis(HAL_PIN_NOR_CS); /* CS bleibt HIGH: Flash bleibt abgewählt */
    /* CLK/MOSI behalten den SPI-Ruhepegel statt zu floaten (REVIEW.md C3) */
    gpio_sleep_sel_dis(HAL_PIN_NOR_CLK);
    gpio_sleep_sel_dis(HAL_PIN_NOR_MOSI);
#endif
    gpio_wakeup_enable(HAL_PIN_BUTTON, GPIO_INTR_LOW_LEVEL);
    esp_sleep_enable_gpio_wakeup();
    gpio_install_isr_service(0);
    gpio_isr_handler_add(HAL_PIN_BUTTON, button_isr, NULL);
    gpio_intr_enable(HAL_PIN_BUTTON);

    esp_pm_sleep_cbs_register_config_t cbs = {.exit_cb = on_sleep_exit};
    esp_pm_light_sleep_register_cbs(&cbs);

    battery_load();
    deep_wake_restore();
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
#if HAL_HW_V2
    bmeter_init(&s_meter);
    if (hal_batt_init() == ESP_OK) {
        meter_sample(usb_serial_jtag_is_connected());
    }
    ESP_LOGI(TAG, "Akku gemessen %u %% (SYS %lu mV)%s", bmeter_percent(&s_meter),
             (unsigned long)s_vsys_mv, bmeter_low(&s_meter) ? " (niedrig)" : "");
#else
    ESP_LOGI(TAG, "Akku geschätzt %u %%%s", bm_percent(&s_bm), bm_low(&s_bm) ? " (niedrig)" : "");
#endif
}

bool power_usb_connected(void)
{
    /* geglättet: SOF-Erkennung schwankt kurz; 3 s Nachlauf wie in power_update */
    if (usb_serial_jtag_is_connected()) {
        s_usb_seen_us = esp_timer_get_time();
        return true;
    }
    return esp_timer_get_time() - s_usb_seen_us < (int64_t)USB_GONE_MS * 1000;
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

#if HAL_HW_V2
    if (now - s_meter_us > (int64_t)METER_PERIOD_MS * 1000) {
        meter_sample(in->usb_connected);
    }
    /* Akku am Ende: nichts mehr aufnehmen, Deep Sleep bis zum nächsten Tastendruck */
    if (bmeter_cutoff(&s_meter) && !in->usb_connected && !in->recording) {
        ESP_LOGW(TAG, "Akku leer (SYS %lu mV): Deep Sleep", (unsigned long)s_vsys_mv);
        storage_lock();
        go_deep(PFSM_SAFETY_WAKE_US, true);
    }
#endif
    deep_mode_update(in);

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

uint8_t power_battery_set_full(void)
{
#if HAL_HW_V2
    return bmeter_percent(&s_meter); /* V2 misst: nichts zu setzen */
#endif
    bm_set_full(&s_bm);
    battery_save();
    ESP_LOGI(TAG, "Akku als voll gemeldet (App)");
    return bm_percent(&s_bm);
}

uint8_t power_battery_percent(void)
{
#if HAL_HW_V2
    return bmeter_percent(&s_meter);
#else
    return bm_percent(&s_bm);
#endif
}

bool power_battery_low(void)
{
#if HAL_HW_V2
    return bmeter_low(&s_meter);
#else
    return bm_low(&s_bm);
#endif
}

bool power_charging(void)
{
#if HAL_HW_V2
    return bmeter_charging(&s_meter);
#else
    return false;
#endif
}

uint32_t power_vsys_mv(void)
{
    return s_vsys_mv;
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

/* ---------- DEEP_IMU ---------- */

void power_early_init(void)
{
    /* Flash- und I2S-Pins wurden im Deep Sleep gehalten: Pegel setzen, dann Hold lösen */
    size_t n = 0;
    const sleep_pin_t *pins = deep_pins(&n);
    for (size_t i = 0; i < n; i++) {
        gpio_set_level(pins[i].gpio, pins[i].level);
        gpio_hold_dis(pins[i].gpio);
    }
#if !SOC_GPIO_SUPPORT_HOLD_SINGLE_IO_IN_DSLP
    gpio_deep_sleep_hold_dis();
#endif
}

void power_mark_ready(void)
{
    /* Wake-to-Ready: nur bei Timer-Wake bekannt, wann genau geweckt wurde */
    if (rtcmem_deep_wake() && wake_kind() == PFSM_WAKE_TIMER) {
        size_t n = strlen(s_wake_info);
        snprintf(s_wake_info + n, sizeof s_wake_info - n, " ready_after_wake=%ld ms",
                 (long)(int32_t)(devtime_ms() - s_wake_due_ms));
    }
}

void power_set_imu_ok(bool ok)
{
    s_imu_ok = ok;
}

bool power_imu_fallback(void)
{
    return pfsm_fallback(&s_pfsm);
}

static pfsm_wake_t wake_kind(void);

static pfsm_wake_t wake_kind_impl(void)
{
    if (esp_reset_reason() != ESP_RST_DEEPSLEEP) {
        return PFSM_WAKE_COLD;
    }
    uint32_t causes = esp_sleep_get_wakeup_causes();
    /* V1: IMU-INT1 (GPIO-Wake); V2: Taster (EXT1). Beides ist ein Weckereignis von außen. */
    if (causes & (BIT(ESP_SLEEP_WAKEUP_GPIO) | BIT(ESP_SLEEP_WAKEUP_EXT1))) {
        return PFSM_WAKE_IMU;
    }
    return causes & BIT(ESP_SLEEP_WAKEUP_TIMER) ? PFSM_WAKE_TIMER : PFSM_WAKE_COLD;
}

static pfsm_wake_t wake_kind(void)
{
    return wake_kind_impl();
}

static void deep_wake_restore(void)
{
    hal_imu_selftest(false); /* falls ein Test ihn angelassen hat */
    pfsm_wake_t w = wake_kind();
    rtc_state_t *r = rtcmem();
    if (rtcmem_deep_wake()) {
        uint32_t slept_ms = devtime_ms() - r->sleep_at_ms;
        bm_init(&s_bm, BM_CAPACITY_UAH, r->battery_level_uah);
        bm_account(&s_bm, BM_STATE_DEEP, slept_ms);
        bool wu = false;
        hal_imu_wake_ack(&wu);
        snprintf(s_wake_info, sizeof s_wake_info,
                 "deep wake cause=%s boot_id=%lu slept=%lu ms cycles=%lu imu_wu=%d",
                 w == PFSM_WAKE_IMU ? "imu" : (w == PFSM_WAKE_TIMER ? "timer" : "?"),
                 (unsigned long)r->boot_id, (unsigned long)slept_ms, (unsigned long)r->deep_cycles,
                 wu);
    } else {
        snprintf(s_wake_info, sizeof s_wake_info, "cold start (reset reason %d)",
                 (int)esp_reset_reason());
        r->deep_cycles = 0;
    }
    ESP_LOGI(TAG, "WAKE %s", s_wake_info);
    const dconfig_t *c = sync_config();
    pfsm_init(&s_pfsm, c->sleep_mode, c->awake_window_s, devtime_ms(), w);
    s_cfg_mode = c->sleep_mode;
    s_cfg_window = c->awake_window_s;
}

/* IMU je nach Modus: DEEP_IMU -> Wake-up-Erkennung aktiv, sonst aus. */
static void imu_apply(const dconfig_t *c)
{
#if HAL_HW_V2
    s_imu_armed = true; /* V2: Deep Sleep weckt über den Taster, keine IMU */
    s_cfg_thr = c->imu_threshold;
    return;
#endif
    if (!s_imu_ok) {
        return;
    }
    if (c->sleep_mode == DCFG_SLEEP_DEEP_IMU) {
        s_imu_armed = hal_imu_wake_config(dcfg_imu_wk_ths(c->imu_threshold),
                                          dcfg_imu_wake_dur(c->imu_threshold)) == ESP_OK;
    } else {
        hal_imu_power_down();
        s_imu_armed = false;
    }
    s_cfg_thr = c->imu_threshold;
}

static void go_deep(uint64_t timer_us, bool imu_wake);

/* Bereitet alles vor und geht in Deep Sleep; kehrt nur zurück, wenn INT1 hängt. */
static bool enter_deep_sleep(uint64_t timer_us, bool ignore_stuck)
{
    const dconfig_t *c = sync_config();
    storage_lock(); /* kein Schreibvorgang darf laufen */
#if HAL_HW_V2
    (void)c;
    (void)ignore_stuck;
    go_deep(timer_us, true);
    return true;
#endif
    bool wu = false;
    hal_imu_wake_config(dcfg_imu_wk_ths(c->imu_threshold), dcfg_imu_wake_dur(c->imu_threshold));
    hal_imu_wake_ack(&wu);
    /* Der Latch fällt erst mit dem nächsten Sample (12,5 Hz = 80 ms), am Gerät gemessen */
    vTaskDelay(pdMS_TO_TICKS(120));
    hal_imu_wake_ack(&wu);
    if (hal_imu_int1() && !ignore_stuck) {
        storage_unlock();
        return false; /* INT1 bleibt HIGH: würde sofort wieder wecken */
    }
    go_deep(timer_us, true);
    return true;
}

/* Test: IMU bleibt wie sie ist (Latch gesetzt). */
static void enter_deep_sleep_latched(uint64_t timer_us)
{
    storage_lock();
    go_deep(timer_us, true);
}

/* Pinplan anwenden: als einfacher GPIO-Ausgang (löst SPI/I2S vom Pin), Pegel, Hold. */
static void hold_sleep_pins(void)
{
    size_t n = 0;
    const sleep_pin_t *pins = deep_pins(&n);
    for (size_t i = 0; i < n; i++) {
        gpio_set_level(pins[i].gpio, pins[i].level); /* vorab: kein Glitch beim Umschalten */
        gpio_config_t g = {.pin_bit_mask = 1ULL << pins[i].gpio, .mode = GPIO_MODE_OUTPUT};
        gpio_config(&g);
        gpio_set_level(pins[i].gpio, pins[i].level);
        gpio_hold_en(pins[i].gpio);
    }
#if !SOC_GPIO_SUPPORT_HOLD_SINGLE_IO_IN_DSLP /* C3: global; C6: gpio_hold_en je Pin genügt */
    gpio_deep_sleep_hold_en();
#endif
}

static void go_deep(uint64_t timer_us, bool imu_wake)
{
    hal_nor_power_down();
    storage_power_off(); /* V2: SD-Treiber lösen, Leitungen LOW, Versorgung aus (vor den Schlafpins)
                          */
    battery_save();
    rtc_state_t *r = rtcmem();
    r->sleep_at_ms = devtime_ms();
    rtc_state_seal(r, storage_boot_id(), (uint32_t)s_bm.level_uah);
    hold_sleep_pins();
#if HAL_HW_V2
    hal_haptic_set(0);
    if (imu_wake) { /* V2: Taster an LP-GPIO2, interner Pull-up bleibt im Deep Sleep an */
        rtc_gpio_pullup_en(HAL_PIN_BUTTON);
        rtc_gpio_pulldown_dis(HAL_PIN_BUTTON);
        esp_sleep_enable_ext1_wakeup_io(BIT64(HAL_PIN_BUTTON), ESP_EXT1_WAKEUP_ANY_LOW);
    }
#else
    if (imu_wake) {
        esp_sleep_enable_gpio_wakeup_on_hp_periph_powerdown(BIT64(HAL_PIN_IMU_INT1),
                                                            ESP_GPIO_WAKEUP_GPIO_HIGH);
    }
#endif
    esp_sleep_enable_timer_wakeup(timer_us);
    s_wake_due_ms = r->sleep_at_ms + (uint32_t)(timer_us / 1000);
    ESP_LOGI(TAG, "DEEP SLEEP (timer %llu s)", (unsigned long long)(timer_us / 1000000));
    vTaskDelay(pdMS_TO_TICKS(20));
    esp_deep_sleep_start();
}

static void deep_mode_update(power_inputs_t *in)
{
    const dconfig_t *c = sync_config();
    uint32_t now = devtime_ms();
    if (c->sleep_mode != s_cfg_mode || c->awake_window_s != s_cfg_window ||
        c->imu_threshold != s_cfg_thr) {
        pfsm_set_config(&s_pfsm, c->sleep_mode, c->awake_window_s, now);
        s_cfg_mode = c->sleep_mode;
        s_cfg_window = c->awake_window_s;
        imu_apply(c);
    }
    bool motion = false;
    if (s_imu_armed && hal_imu_int1()) {
        hal_imu_wake_ack(&motion);
    }
    pfsm_inputs_t pi = {
        .recording = in->recording || in->syncing, /* BLE-Fenster/Verbindung = Aktivität */
        .usb_connected = in->usb_connected,
        .button_active = in->button_active,
        .motion = motion,
        .imu_ok = s_imu_ok && (c->sleep_mode != DCFG_SLEEP_DEEP_IMU || s_imu_armed),
        .int1_stuck = false,
    };
    if (pfsm_decide(&s_pfsm, now, &pi) == PFSM_DEEP_SLEEP) {
        if (!enter_deep_sleep(PFSM_SAFETY_WAKE_US, false)) {
            pi.int1_stuck = true;
            pfsm_decide(&s_pfsm, now, &pi); /* setzt Fallback */
            ESP_LOGW(TAG, "INT1 hängt: Fallback auf LIGHT_BUTTON");
        }
    }
}

/* ---------- Brownout-Wächter (Task_27, REVIEW.md C5) ---------- */

void power_brownout_guard(void)
{
    esp_reset_reason_t rr = esp_reset_reason();
    if (bog_on_boot(&s_bog, rr == ESP_RST_BROWNOUT, rr == ESP_RST_DEEPSLEEP) == BOG_RUN) {
        return;
    }
    ESP_LOGW(TAG, "BROWNOUT-Wächter: Prüfung %lu/%u ohne Funk, warte %u ms auf USB",
             (unsigned long)s_bog.wakes + 1, BOG_MAX_WAKES, BOG_USB_WINDOW_MS);
    int64_t t0 = esp_timer_get_time();
    bool usb = usb_serial_jtag_is_connected();
    while (!usb && esp_timer_get_time() - t0 < (int64_t)BOG_USB_WINDOW_MS * 1000) {
        vTaskDelay(pdMS_TO_TICKS(50));
        usb = usb_serial_jtag_is_connected();
    }
    if (bog_after_check(&s_bog, usb) == BOG_RESUME) {
        ESP_LOGI(TAG, "BROWNOUT-Wächter: USB erkannt, normaler Start");
        return;
    }
    /* Kein Funk, keine IMU-Wake-Quelle: nur der Timer prüft wieder auf USB */
    if (s_imu_ok) {
        hal_imu_power_down();
    }
    storage_lock();
    go_deep((uint64_t)BOG_CHECK_INTERVAL_S * 1000000, false);
}

uint32_t power_wait_timeout_ms(void)
{
    if (s_pfsm.mode != DCFG_SLEEP_DEEP_IMU || pfsm_fallback(&s_pfsm)) {
        return 60000;
    }
    uint32_t elapsed = devtime_ms() - s_pfsm.last_activity_ms;
    uint32_t left = elapsed >= s_pfsm.window_ms ? 10 : s_pfsm.window_ms - elapsed + 10;
    return left < 60000 ? left : 60000;
}

/* Test der Wake-Kette am Tisch: Selbsttest erzeugt einen Sprung -> INT1 */
/* Erzeugt ein Wake-up-Ereignis ohne Bewegung: Der Slope-Filter meldet beim ersten Sample nach
 * dem Einschalten einen Sprung (AN5040 §5.3, sonst ein Störeffekt, hier als Testauslöser). */
static void imu_provoke_event(void)
{
    hal_imu_write(0x5E, 0x20); /* INT1_WU */
    hal_imu_write(0x10, 0x00); /* Beschleunigung aus */
    vTaskDelay(pdMS_TO_TICKS(20));
    hal_imu_write(0x10, 0x70); /* 833 Hz an -> erstes Sample = Sprung */
    vTaskDelay(pdMS_TO_TICKS(20));
    hal_imu_write(0x10, 0x10); /* zurück auf 12,5 Hz, Latch bleibt */
}

/* Test der Wake-Kette am Tisch: Konfiguration, Ruhe, Ereignis -> INT1, Quittieren -> INT1 aus. */
static void imu_test(uint8_t level)
{
    bool wu = false;
    esp_err_t e = hal_imu_wake_config(dcfg_imu_wk_ths(level), dcfg_imu_wake_dur(level));
    vTaskDelay(pdMS_TO_TICKS(500));
    hal_imu_wake_ack(&wu);
    bool int_idle = hal_imu_int1();
    imu_provoke_event();
    vTaskDelay(pdMS_TO_TICKS(200));
    bool int_ev = hal_imu_int1();
    uint8_t src = 0;
    hal_imu_read(0x1B, &src, 1); /* quittiert; INT1 fällt mit dem nächsten Sample */
    vTaskDelay(pdMS_TO_TICKS(120));
    bool int_ack = hal_imu_int1();
    vTaskDelay(pdMS_TO_TICKS(500));
    hal_imu_wake_ack(&wu);
    bool int_quiet = hal_imu_int1();
    bool ok = e == ESP_OK && !int_idle && int_ev && (src & 0x08) && !int_ack && !int_quiet;
    ESP_LOGI(TAG,
             "IMUTEST stufe=%u cfg=%s int1: ruhe=%d ereignis=%d (src=0x%02x) quittiert=%d "
             "danach=%d | %s",
             level, e == ESP_OK ? "ok" : "FAIL", int_idle, int_ev, src, int_ack, int_quiet,
             ok ? "OK" : "FAIL");
    s_cfg_thr = 0xFF; /* Konfiguration beim nächsten Update neu anwenden */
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
    if (strcmp(line, "IMUFAIL") == 0) {
        s_imu_ok = false; /* Simulation: IMU antwortet nicht mehr (bis zum Neustart) */
        ESP_LOGW(TAG, "IMUFAIL: IMU als stumm markiert");
        return true;
    }
    if (strncmp(line, "IMUTEST", 7) == 0) {
        unsigned long level = 0;
        sscanf(line, "IMUTEST %lu", &level);
        imu_test(level > 2 ? 1 : (uint8_t)level);
        return true;
    }
    if (strcmp(line, "WAKEINFO") == 0) {
        ESP_LOGI(TAG, "WAKEINFO %s mode=%u fallback=%d", s_wake_info, s_pfsm.mode,
                 pfsm_fallback(&s_pfsm));
        return true;
    }
    if (sscanf(line, "DEEPTEST %lu", &secs) == 1) {
        /* Echter Deep-Sleep-Pfad mit Timer-Wake nach secs (trotz USB) */
        enter_deep_sleep((uint64_t)secs * 1000000, false);
        ESP_LOGW(TAG, "DEEPTEST: INT1 hängt, kein Deep Sleep");
        return true;
    }
    if (strcmp(line, "DEEPTEST imu") == 0) {
        /* Latch hält INT1 HIGH -> der Wake über GPIO5 muss sofort auslösen (Timer 60 s als
         * Rückfallebene) */
        hal_imu_wake_config(dcfg_imu_wk_ths(0), dcfg_imu_wake_dur(0)); /* Auslöser nur in Stufe 0 */
        imu_provoke_event();
        ESP_LOGI(TAG, "DEEPTEST imu: int1=%d", hal_imu_int1());
        enter_deep_sleep_latched(60ull * 1000000);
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
