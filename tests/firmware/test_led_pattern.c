#include "led_pattern.h"
#include "unity.h"

static led_engine_t e;

void setUp(void)
{
    led_engine_init(&e);
}
void tearDown(void) {}

static uint8_t out(uint32_t t)
{
    return led_engine_output(&e, t);
}

static void test_off_by_default(void)
{
    TEST_ASSERT_EQUAL_UINT8(0, out(0));
    TEST_ASSERT_EQUAL_UINT8(0, out(123456));
}

static void test_every_pattern_has_low_duty_cycle(void)
{
    /* Dauerlicht kostet ~4 mA; Schleifenmuster dürfen höchstens 10 % an sein. */
    for (int p = LED_PAT_OFF + 1; p < LED_PAT_COUNT; p++) {
        if (!led_pattern_loops((led_pattern_id_t)p)) {
            continue;
        }
        led_engine_init(&e);
        led_engine_play(&e, (led_pattern_id_t)p, 0);
        uint32_t on = 0;
        for (uint32_t t = 0; t < 10000; t++) {
            on += out(t) ? 1u : 0u;
        }
        TEST_ASSERT_TRUE_MESSAGE(on <= 1000, "loop pattern above 10 % duty");
        TEST_ASSERT_TRUE_MESSAGE(on > 0, "loop pattern never lights");
    }
}

static void test_recording_pulses_red_once_per_second(void)
{
    led_engine_play(&e, LED_PAT_RECORDING, 1000);
    TEST_ASSERT_EQUAL_UINT8(LED_RED, out(1000));
    TEST_ASSERT_EQUAL_UINT8(LED_RED, out(1039));
    TEST_ASSERT_EQUAL_UINT8(0, out(1040));
    TEST_ASSERT_EQUAL_UINT8(0, out(1999));
    TEST_ASSERT_EQUAL_UINT8(LED_RED, out(2000));
    TEST_ASSERT_EQUAL_UINT8(LED_RED, out(61000));
}

static void test_saved_is_one_shot_green_and_returns_to_background(void)
{
    led_engine_play(&e, LED_PAT_ADVERTISING, 0); /* loop -> background */
    led_engine_play(&e, LED_PAT_SAVED, 5000);    /* one-shot over it */
    TEST_ASSERT_EQUAL_UINT8(LED_GREEN, out(5000));
    TEST_ASSERT_EQUAL_UINT8(LED_GREEN, out(5299));
    TEST_ASSERT_FALSE(led_engine_busy(&e, 5300));
    /* background restarts its phase after the one-shot ends: advertising flash at 5300 */
    TEST_ASSERT_EQUAL_UINT8(LED_GREEN, out(5300));
    TEST_ASSERT_EQUAL_UINT8(0, out(5400));
}

static void test_storage_full_blinks_red_three_times(void)
{
    led_engine_play(&e, LED_PAT_STORAGE_FULL, 0);
    int edges = 0;
    uint8_t prev = 0;
    for (uint32_t t = 0; t < 3000; t++) {
        uint8_t o = out(t);
        TEST_ASSERT_EQUAL_UINT8(0, o & LED_GREEN);
        if (o && !prev) {
            edges++;
        }
        prev = o;
    }
    TEST_ASSERT_EQUAL_INT(3, edges);
}

static void test_error_uses_both_leds(void)
{
    led_engine_play(&e, LED_PAT_ERROR, 0);
    TEST_ASSERT_EQUAL_UINT8(LED_RED | LED_GREEN, out(0));
}

static void test_stop_background(void)
{
    led_engine_play(&e, LED_PAT_RECORDING, 0);
    led_engine_play(&e, LED_PAT_OFF, 100);
    for (uint32_t t = 100; t < 3000; t++) {
        TEST_ASSERT_EQUAL_UINT8(0, out(t));
    }
}

static void test_one_shot_patterns_end(void)
{
    for (int p = LED_PAT_OFF + 1; p < LED_PAT_COUNT; p++) {
        if (led_pattern_loops((led_pattern_id_t)p)) {
            continue;
        }
        led_engine_init(&e);
        led_engine_play(&e, (led_pattern_id_t)p, 0);
        TEST_ASSERT_TRUE(led_engine_busy(&e, 0));
        TEST_ASSERT_FALSE(led_engine_busy(&e, 5000));
        TEST_ASSERT_EQUAL_UINT8(0, out(5000));
    }
}

/* Anzeige „Pairing-Fenster offen“: läuft nur, solange kein anderes Schleifenmuster aktiv ist,
 * und verdrängt weder Armed noch Recording. */
static void test_indicator_background(void)
{
    led_engine_init(&e);
    led_engine_indicate(&e, LED_PAT_ADVERTISING, true, 0);
    TEST_ASSERT_EQUAL(LED_PAT_ADVERTISING, e.bg);
    TEST_ASSERT_EQUAL_UINT8(LED_GREEN, out(0));
    led_engine_play(&e, LED_PAT_RECORDING, 100);
    led_engine_indicate(&e, LED_PAT_ADVERTISING, true, 200);
    TEST_ASSERT_EQUAL(LED_PAT_RECORDING, e.bg); /* Aufnahme hat Vorrang */
    led_engine_indicate(&e, LED_PAT_ADVERTISING, false, 300);
    TEST_ASSERT_EQUAL(LED_PAT_RECORDING, e.bg); /* fremdes Muster bleibt */
    led_engine_play(&e, LED_PAT_OFF, 400);
    led_engine_indicate(&e, LED_PAT_ADVERTISING, true, 500);
    TEST_ASSERT_EQUAL(LED_PAT_ADVERTISING, e.bg);
    uint32_t start = e.bg_start;
    led_engine_indicate(&e, LED_PAT_ADVERTISING, true, 900);
    TEST_ASSERT_EQUAL_UINT32(start, e.bg_start); /* kein Neustart bei jedem Aufruf */
    led_engine_indicate(&e, LED_PAT_ADVERTISING, false, 1000);
    TEST_ASSERT_EQUAL(LED_PAT_OFF, e.bg);
}

/* Task_26: Segment gespeichert, Notiz bleibt offen -> kurzes Grün, deutlich kürzer als SAVED. */
static void test_segment_is_short_green_one_shot(void)
{
    led_engine_t e;
    led_engine_init(&e);
    led_engine_play(&e, LED_PAT_SEGMENT, 1000);
    TEST_ASSERT_FALSE(led_pattern_loops(LED_PAT_SEGMENT));
    TEST_ASSERT_EQUAL_HEX8(LED_GREEN, led_engine_output(&e, 1010));
    TEST_ASSERT_EQUAL_HEX8(0, led_engine_output(&e, 1100));
    TEST_ASSERT_FALSE(led_engine_busy(&e, 1200));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_off_by_default);
    RUN_TEST(test_every_pattern_has_low_duty_cycle);
    RUN_TEST(test_recording_pulses_red_once_per_second);
    RUN_TEST(test_saved_is_one_shot_green_and_returns_to_background);
    RUN_TEST(test_storage_full_blinks_red_three_times);
    RUN_TEST(test_error_uses_both_leds);
    RUN_TEST(test_stop_background);
    RUN_TEST(test_one_shot_patterns_end);
    RUN_TEST(test_indicator_background);
    RUN_TEST(test_segment_is_short_green_one_shot);
    return UNITY_END();
}
