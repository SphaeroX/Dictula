#include "dconfig.h"
#include "power_fsm.h"
#include "protocol/frames.h"
#include "rtc_state.h"
#include "unity.h"

#include <string.h>

void setUp(void) {}
void tearDown(void) {}

/* ---------- Konfiguration gegen gemeinsame Vektoren ---------- */

static void test_config_vectors(void)
{
    for (size_t i = 0; i < PV_CONFIG_COUNT; i++) {
        dconfig_t c;
        dcfg_defaults(&c);
        int32_t v = pv_config[i].value;
        uint8_t st = dcfg_set(&c, pv_config[i].key, &v);
        TEST_ASSERT_EQUAL_UINT8(pv_config[i].status, st);
        if (st == 0) {
            TEST_ASSERT_EQUAL_INT32(pv_config[i].stored, v);
            int32_t g = -1;
            TEST_ASSERT_EQUAL_UINT8(0, dcfg_get(&c, pv_config[i].key, &g));
            TEST_ASSERT_EQUAL_INT32(pv_config[i].stored, g);
        }
    }
}

static void test_config_defaults(void)
{
    dconfig_t c;
    dcfg_defaults(&c);
    TEST_ASSERT_EQUAL_UINT32(1000, c.hold_ms);
    TEST_ASSERT_EQUAL_UINT8(DCFG_SLEEP_LIGHT_BUTTON, c.sleep_mode);
    TEST_ASSERT_EQUAL_UINT8(1, c.imu_threshold);
    TEST_ASSERT_EQUAL_UINT16(60, c.awake_window_s);
}

static void test_imu_threshold_table(void)
{
    /* Research Task_10: 2/5/10 LSB à 31,25 mg, WAKE_DUR 0/1/2 */
    TEST_ASSERT_EQUAL_UINT8(2, dcfg_imu_wk_ths(0));
    TEST_ASSERT_EQUAL_UINT8(5, dcfg_imu_wk_ths(1));
    TEST_ASSERT_EQUAL_UINT8(10, dcfg_imu_wk_ths(2));
    TEST_ASSERT_EQUAL_UINT8(0x00, dcfg_imu_wake_dur(0));
    TEST_ASSERT_EQUAL_UINT8(0x20, dcfg_imu_wake_dur(1));
    TEST_ASSERT_EQUAL_UINT8(0x40, dcfg_imu_wake_dur(2));
}

/* ---------- Power-State-Machine ---------- */

static pfsm_t f;
static const pfsm_inputs_t IDLE = {.imu_ok = true};

static void test_light_mode_never_deep_sleeps(void)
{
    pfsm_init(&f, DCFG_SLEEP_LIGHT_BUTTON, 60, 0, PFSM_WAKE_COLD);
    TEST_ASSERT_EQUAL_INT(PFSM_STAY, pfsm_decide(&f, 10u * 3600u * 1000u, &IDLE));
}

static void test_deep_mode_sleeps_after_window(void)
{
    pfsm_init(&f, DCFG_SLEEP_DEEP_IMU, 60, 1000, PFSM_WAKE_IMU);
    TEST_ASSERT_EQUAL_INT(PFSM_STAY, pfsm_decide(&f, 1000 + 59999, &IDLE));
    TEST_ASSERT_EQUAL_INT(PFSM_DEEP_SLEEP, pfsm_decide(&f, 1000 + 60000, &IDLE));
}

static void test_activity_extends_window(void)
{
    pfsm_init(&f, DCFG_SLEEP_DEEP_IMU, 60, 0, PFSM_WAKE_IMU);
    pfsm_inputs_t busy = IDLE;
    busy.button_active = true;
    TEST_ASSERT_EQUAL_INT(PFSM_STAY, pfsm_decide(&f, 50000, &busy));
    TEST_ASSERT_EQUAL_INT(PFSM_STAY, pfsm_decide(&f, 109999, &IDLE));
    TEST_ASSERT_EQUAL_INT(PFSM_DEEP_SLEEP, pfsm_decide(&f, 110000, &IDLE));
    pfsm_inputs_t motion = IDLE;
    motion.motion = true;
    TEST_ASSERT_EQUAL_INT(PFSM_STAY, pfsm_decide(&f, 200000, &motion));
    TEST_ASSERT_EQUAL_INT(PFSM_STAY, pfsm_decide(&f, 259999, &IDLE));
}

static void test_recording_and_usb_block_deep_sleep(void)
{
    pfsm_init(&f, DCFG_SLEEP_DEEP_IMU, 15, 0, PFSM_WAKE_COLD);
    pfsm_inputs_t r = IDLE;
    r.recording = true;
    TEST_ASSERT_EQUAL_INT(PFSM_STAY, pfsm_decide(&f, 1000000, &r));
    pfsm_inputs_t u = IDLE;
    u.usb_connected = true;
    TEST_ASSERT_EQUAL_INT(PFSM_STAY, pfsm_decide(&f, 2000000, &u));
    TEST_ASSERT_EQUAL_INT(PFSM_DEEP_SLEEP, pfsm_decide(&f, 2015000, &IDLE));
}

static void test_fallback_when_imu_silent_or_int1_stuck(void)
{
    pfsm_init(&f, DCFG_SLEEP_DEEP_IMU, 15, 0, PFSM_WAKE_COLD);
    pfsm_inputs_t bad = IDLE;
    bad.imu_ok = false;
    TEST_ASSERT_EQUAL_INT(PFSM_STAY, pfsm_decide(&f, 20000, &bad));
    TEST_ASSERT_TRUE(pfsm_fallback(&f));
    pfsm_init(&f, DCFG_SLEEP_DEEP_IMU, 15, 0, PFSM_WAKE_COLD);
    pfsm_inputs_t stuck = IDLE;
    stuck.int1_stuck = true;
    TEST_ASSERT_EQUAL_INT(PFSM_STAY, pfsm_decide(&f, 20000, &stuck));
    TEST_ASSERT_TRUE(pfsm_fallback(&f));
    /* Fallback bleibt, auch wenn die IMU später wieder antwortet (bis zum nächsten Kaltstart) */
    TEST_ASSERT_EQUAL_INT(PFSM_STAY, pfsm_decide(&f, 90000, &IDLE));
}

static void test_fallback_is_flagged_even_while_usb_connected(void)
{
    pfsm_init(&f, DCFG_SLEEP_DEEP_IMU, 60, 0, PFSM_WAKE_COLD);
    pfsm_inputs_t in = {.usb_connected = true, .imu_ok = false};
    TEST_ASSERT_EQUAL_INT(PFSM_STAY, pfsm_decide(&f, 1000, &in));
    TEST_ASSERT_TRUE(pfsm_fallback(&f));
}

static void test_mode_change_applies_at_next_decision(void)
{
    pfsm_init(&f, DCFG_SLEEP_LIGHT_BUTTON, 60, 0, PFSM_WAKE_COLD);
    TEST_ASSERT_EQUAL_INT(PFSM_STAY, pfsm_decide(&f, 100000, &IDLE));
    pfsm_set_config(&f, DCFG_SLEEP_DEEP_IMU, 60, 100000);
    TEST_ASSERT_EQUAL_INT(PFSM_STAY, pfsm_decide(&f, 159999, &IDLE));
    TEST_ASSERT_EQUAL_INT(PFSM_DEEP_SLEEP, pfsm_decide(&f, 160000, &IDLE));
}

static void test_timer_wake_goes_back_quickly(void)
{
    pfsm_init(&f, DCFG_SLEEP_DEEP_IMU, 60, 0, PFSM_WAKE_TIMER);
    TEST_ASSERT_EQUAL_INT(PFSM_STAY, pfsm_decide(&f, PFSM_TIMER_WAKE_WINDOW_MS - 1, &IDLE));
    TEST_ASSERT_EQUAL_INT(PFSM_DEEP_SLEEP, pfsm_decide(&f, PFSM_TIMER_WAKE_WINDOW_MS, &IDLE));
    TEST_ASSERT_EQUAL_UINT64(24ull * 3600u * 1000000u, PFSM_SAFETY_WAKE_US);
}

/* ---------- RTC-Zustand über Deep Sleep ---------- */

static void test_rtc_state_roundtrip_and_invalid(void)
{
    rtc_state_t s, r;
    memset(&s, 0, sizeof s);
    rtc_state_seal(&s, 42, 1234567);
    TEST_ASSERT_TRUE(rtc_state_valid(&s));
    r = s;
    TEST_ASSERT_TRUE(rtc_state_valid(&r));
    TEST_ASSERT_EQUAL_UINT32(42, r.boot_id);
    TEST_ASSERT_EQUAL_UINT32(1234567, r.battery_level_uah);
    r.boot_id = 43; /* manipuliert/zerfallen -> ungültig -> Kaltstart */
    TEST_ASSERT_FALSE(rtc_state_valid(&r));
    memset(&r, 0xA5, sizeof r); /* Müll nach Power-on */
    TEST_ASSERT_FALSE(rtc_state_valid(&r));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_config_vectors);
    RUN_TEST(test_config_defaults);
    RUN_TEST(test_imu_threshold_table);
    RUN_TEST(test_light_mode_never_deep_sleeps);
    RUN_TEST(test_deep_mode_sleeps_after_window);
    RUN_TEST(test_activity_extends_window);
    RUN_TEST(test_recording_and_usb_block_deep_sleep);
    RUN_TEST(test_fallback_when_imu_silent_or_int1_stuck);
    RUN_TEST(test_fallback_is_flagged_even_while_usb_connected);
    RUN_TEST(test_mode_change_applies_at_next_decision);
    RUN_TEST(test_timer_wake_goes_back_quickly);
    RUN_TEST(test_rtc_state_roundtrip_and_invalid);
    return UNITY_END();
}
