#include "button_fsm.h"
#include "unity.h"

#include <string.h>

/* Event recorder */
typedef struct {
    button_event_t type;
    uint32_t t;
    uint32_t dur;
} ev_t;

static ev_t g_ev[32];
static int g_n;

static void on_event(void *ctx, button_event_t type, uint32_t t_ms, uint32_t duration_ms)
{
    (void)ctx;
    TEST_ASSERT_TRUE(g_n < 32);
    g_ev[g_n].type = type;
    g_ev[g_n].t = t_ms;
    g_ev[g_n].dur = duration_ms;
    g_n++;
}

static button_fsm_t fsm;
static uint32_t now;
static bool level;

void setUp(void)
{
    memset(g_ev, 0, sizeof g_ev);
    g_n = 0;
    now = 0;
    level = false;
    button_fsm_init(&fsm, BUTTON_HOLD_DEFAULT_MS, on_event, NULL);
}

void tearDown(void) {}

/* Drive the FSM with 1 ms ticks until absolute time `until`. */
static void run_to(uint32_t until)
{
    while ((int32_t)(until - now) > 0) {
        now++;
        button_fsm_tick(&fsm, now, level);
    }
}

static void press_at(uint32_t t)
{
    run_to(t - 1);
    level = true;
    run_to(t);
}

static void release_at(uint32_t t)
{
    run_to(t - 1);
    level = false;
    run_to(t);
}

static void test_idle_without_input_emits_nothing(void)
{
    run_to(5000);
    TEST_ASSERT_EQUAL_INT(0, g_n);
    TEST_ASSERT_EQUAL_INT(BUTTON_STATE_IDLE, button_fsm_state(&fsm));
}

static void test_bounce_shorter_than_debounce_is_ignored(void)
{
    for (uint32_t t = 100; t < 200; t += 10) {
        press_at(t);
        release_at(t + 5); /* 5 ms pulses, never stable for 25 ms */
    }
    run_to(3000);
    TEST_ASSERT_EQUAL_INT(0, g_n);
}

static void test_press_is_reported_after_debounce_with_edge_time(void)
{
    press_at(100);
    run_to(100 + BUTTON_DEBOUNCE_MS - 1);
    TEST_ASSERT_EQUAL_INT(0, g_n);
    run_to(100 + BUTTON_DEBOUNCE_MS);
    TEST_ASSERT_EQUAL_INT(1, g_n);
    TEST_ASSERT_EQUAL_INT(BUTTON_EV_ARM, g_ev[0].type);
    TEST_ASSERT_EQUAL_UINT32(100, g_ev[0].t);
    TEST_ASSERT_EQUAL_INT(BUTTON_STATE_ARMED, button_fsm_state(&fsm));
}

static void test_short_click(void)
{
    press_at(100);
    release_at(100 + BUTTON_SHORT_CLICK_MAX_MS - 1);
    run_to(1000);
    TEST_ASSERT_EQUAL_INT(2, g_n);
    TEST_ASSERT_EQUAL_INT(BUTTON_EV_ARM, g_ev[0].type);
    TEST_ASSERT_EQUAL_INT(BUTTON_EV_SHORT_CLICK, g_ev[1].type);
    TEST_ASSERT_EQUAL_UINT32(BUTTON_SHORT_CLICK_MAX_MS - 1, g_ev[1].dur);
    TEST_ASSERT_EQUAL_INT(BUTTON_STATE_IDLE, button_fsm_state(&fsm));
}

static void test_press_between_click_and_hold_cancels(void)
{
    press_at(100);
    release_at(100 + BUTTON_SHORT_CLICK_MAX_MS); /* exactly 300 ms: not a click anymore */
    run_to(2000);
    TEST_ASSERT_EQUAL_INT(2, g_n);
    TEST_ASSERT_EQUAL_INT(BUTTON_EV_CANCEL, g_ev[1].type);
}

static void test_hold_just_below_threshold_does_not_record(void)
{
    press_at(100);
    release_at(100 + BUTTON_HOLD_DEFAULT_MS - 1);
    run_to(3000);
    TEST_ASSERT_EQUAL_INT(2, g_n);
    TEST_ASSERT_EQUAL_INT(BUTTON_EV_CANCEL, g_ev[1].type);
}

static void test_hold_exactly_threshold_starts_recording(void)
{
    press_at(100);
    run_to(100 + BUTTON_HOLD_DEFAULT_MS - 1);
    TEST_ASSERT_EQUAL_INT(1, g_n);
    run_to(100 + BUTTON_HOLD_DEFAULT_MS);
    TEST_ASSERT_EQUAL_INT(2, g_n);
    TEST_ASSERT_EQUAL_INT(BUTTON_EV_RECORD_START, g_ev[1].type);
    TEST_ASSERT_EQUAL_UINT32(100 + BUTTON_HOLD_DEFAULT_MS, g_ev[1].t);
    TEST_ASSERT_EQUAL_INT(BUTTON_STATE_RECORDING, button_fsm_state(&fsm));
}

static void test_release_finalizes_after_tail(void)
{
    press_at(100);
    release_at(5100); /* 5 s press incl. pre-roll */
    run_to(5100 + BUTTON_DEBOUNCE_MS);
    TEST_ASSERT_EQUAL_INT(BUTTON_STATE_FINALIZE, button_fsm_state(&fsm));
    TEST_ASSERT_EQUAL_INT(2, g_n);
    run_to(5100 + BUTTON_TAIL_MS - 1);
    TEST_ASSERT_EQUAL_INT(2, g_n);
    run_to(5100 + BUTTON_TAIL_MS);
    TEST_ASSERT_EQUAL_INT(3, g_n);
    TEST_ASSERT_EQUAL_INT(BUTTON_EV_RECORD_STOP, g_ev[2].type);
    TEST_ASSERT_EQUAL_UINT32(5000, g_ev[2].dur);
    TEST_ASSERT_EQUAL_INT(BUTTON_STATE_IDLE, button_fsm_state(&fsm));
}

static void test_short_recording_is_discarded(void)
{
    button_fsm_set_hold_ms(&fsm, 500);
    press_at(100);
    release_at(100 + BUTTON_MIN_RECORD_MS - 1); /* recording started at 600, too short */
    run_to(3000);
    TEST_ASSERT_EQUAL_INT(3, g_n);
    TEST_ASSERT_EQUAL_INT(BUTTON_EV_RECORD_START, g_ev[1].type);
    TEST_ASSERT_EQUAL_INT(BUTTON_EV_DISCARD, g_ev[2].type);
}

static void test_recording_of_exactly_min_length_is_kept(void)
{
    button_fsm_set_hold_ms(&fsm, 500);
    press_at(100);
    release_at(100 + BUTTON_MIN_RECORD_MS);
    run_to(3000);
    TEST_ASSERT_EQUAL_INT(BUTTON_EV_RECORD_STOP, g_ev[2].type);
}

static void test_bounce_during_recording_does_not_stop(void)
{
    press_at(100);
    run_to(2000);
    release_at(2000);
    press_at(2010); /* 10 ms glitch */
    run_to(4000);
    TEST_ASSERT_EQUAL_INT(2, g_n);
    TEST_ASSERT_EQUAL_INT(BUTTON_STATE_RECORDING, button_fsm_state(&fsm));
}

static void test_hold_ms_is_clamped(void)
{
    button_fsm_set_hold_ms(&fsm, 100);
    TEST_ASSERT_EQUAL_UINT32(BUTTON_HOLD_MIN_MS, button_fsm_hold_ms(&fsm));
    button_fsm_set_hold_ms(&fsm, 9000);
    TEST_ASSERT_EQUAL_UINT32(BUTTON_HOLD_MAX_MS, button_fsm_hold_ms(&fsm));
    button_fsm_set_hold_ms(&fsm, 1500);
    TEST_ASSERT_EQUAL_UINT32(1500, button_fsm_hold_ms(&fsm));
}

static void test_press_during_finalize_is_ignored_until_idle(void)
{
    press_at(100);
    release_at(3000);
    press_at(3100); /* inside tail */
    run_to(3000 + BUTTON_TAIL_MS);
    TEST_ASSERT_EQUAL_INT(BUTTON_EV_RECORD_STOP, g_ev[2].type);
    /* still held after finalize: must be released first, no new arm */
    run_to(6000);
    TEST_ASSERT_EQUAL_INT(3, g_n);
    release_at(6100);
    press_at(6200);
    run_to(6300);
    TEST_ASSERT_EQUAL_INT(BUTTON_EV_ARM, g_ev[3].type);
}

static void test_timestamps_survive_wraparound(void)
{
    now = 0xFFFFFF00u;
    button_fsm_init(&fsm, BUTTON_HOLD_DEFAULT_MS, on_event, NULL);
    press_at(0xFFFFFF10u);
    release_at(0xFFFFFF10u + 3000u);
    run_to(0xFFFFFF10u + 4000u);
    TEST_ASSERT_EQUAL_INT(BUTTON_EV_RECORD_STOP, g_ev[2].type);
    TEST_ASSERT_EQUAL_UINT32(3000, g_ev[2].dur);
}

/* Task_26: jeder Druck, der vor der Haltezeit endet, zählt als Tipp (Notiz abschließen). */
static void test_tap_covers_short_click_and_cancel(void)
{
    TEST_ASSERT_TRUE(button_is_tap(BUTTON_EV_SHORT_CLICK));
    TEST_ASSERT_TRUE(button_is_tap(BUTTON_EV_CANCEL));
    TEST_ASSERT_FALSE(button_is_tap(BUTTON_EV_ARM));
    TEST_ASSERT_FALSE(button_is_tap(BUTTON_EV_RECORD_START));
    TEST_ASSERT_FALSE(button_is_tap(BUTTON_EV_RECORD_STOP));
    TEST_ASSERT_FALSE(button_is_tap(BUTTON_EV_DISCARD));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_idle_without_input_emits_nothing);
    RUN_TEST(test_bounce_shorter_than_debounce_is_ignored);
    RUN_TEST(test_press_is_reported_after_debounce_with_edge_time);
    RUN_TEST(test_short_click);
    RUN_TEST(test_press_between_click_and_hold_cancels);
    RUN_TEST(test_hold_just_below_threshold_does_not_record);
    RUN_TEST(test_hold_exactly_threshold_starts_recording);
    RUN_TEST(test_release_finalizes_after_tail);
    RUN_TEST(test_short_recording_is_discarded);
    RUN_TEST(test_recording_of_exactly_min_length_is_kept);
    RUN_TEST(test_bounce_during_recording_does_not_stop);
    RUN_TEST(test_hold_ms_is_clamped);
    RUN_TEST(test_press_during_finalize_is_ignored_until_idle);
    RUN_TEST(test_timestamps_survive_wraparound);
    RUN_TEST(test_tap_covers_short_click_and_cancel);
    return UNITY_END();
}
