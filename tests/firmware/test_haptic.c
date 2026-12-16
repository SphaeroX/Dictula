#include "haptic.h"
#include "unity.h"

static haptic_t h;

void setUp(void)
{
    haptic_init(&h);
}
void tearDown(void) {}

static void test_off_by_default(void)
{
    TEST_ASSERT_FALSE(haptic_output(&h, 0, false));
    TEST_ASSERT_FALSE(haptic_busy(&h, 0));
}

static void test_rec_start_is_one_short_pulse(void)
{
    haptic_play(&h, HAPTIC_REC_START, 1000);
    TEST_ASSERT_TRUE(haptic_output(&h, 1000, false));
    TEST_ASSERT_TRUE(haptic_busy(&h, 1000));
    uint32_t d = haptic_duration_ms(HAPTIC_REC_START);
    TEST_ASSERT_TRUE(d >= 30 && d <= 100); /* kurz: verzögert den Aufnahmestart kaum */
    TEST_ASSERT_FALSE(haptic_output(&h, 1000 + d, false));
    TEST_ASSERT_FALSE(haptic_busy(&h, 1000 + d));
}

static int pulses(haptic_pattern_t p)
{
    haptic_play(&h, p, 0);
    int n = 0;
    bool last = false;
    for (uint32_t t = 0; t < haptic_duration_ms(p) + 50; t++) {
        bool o = haptic_output(&h, t, false);
        n += o && !last;
        last = o;
    }
    return n;
}

static void test_patterns_are_distinguishable(void)
{
    TEST_ASSERT_EQUAL_INT(1, pulses(HAPTIC_REC_START));
    TEST_ASSERT_EQUAL_INT(2, pulses(HAPTIC_SAVED));
    TEST_ASSERT_EQUAL_INT(1, pulses(HAPTIC_DISCARDED));
    TEST_ASSERT_EQUAL_INT(1, pulses(HAPTIC_SEGMENT));
    TEST_ASSERT_EQUAL_INT(3, pulses(HAPTIC_ERROR));
    TEST_ASSERT_TRUE(haptic_duration_ms(HAPTIC_DISCARDED) > haptic_duration_ms(HAPTIC_SEGMENT));
}

static void test_mics_lock_the_motor(void)
{
    haptic_play(&h, HAPTIC_SAVED, 0);
    TEST_ASSERT_FALSE(haptic_output(&h, 0, true));
    TEST_ASSERT_TRUE(haptic_output(&h, 0, false));
}

static void test_new_pattern_replaces_old(void)
{
    haptic_play(&h, HAPTIC_ERROR, 0);
    haptic_play(&h, HAPTIC_SEGMENT, 10);
    TEST_ASSERT_FALSE(haptic_busy(&h, 10 + haptic_duration_ms(HAPTIC_SEGMENT)));
}

static void test_duty_targets_three_volts(void)
{
    TEST_ASSERT_EQUAL_UINT16(714, haptic_duty_permille(4200));
    TEST_ASSERT_EQUAL_UINT16(800, haptic_duty_permille(3750));
    TEST_ASSERT_EQUAL_UINT16(1000, haptic_duty_permille(2900));
    TEST_ASSERT_EQUAL_UINT16(0, haptic_duty_permille(0));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_off_by_default);
    RUN_TEST(test_rec_start_is_one_short_pulse);
    RUN_TEST(test_patterns_are_distinguishable);
    RUN_TEST(test_mics_lock_the_motor);
    RUN_TEST(test_new_pattern_replaces_old);
    RUN_TEST(test_duty_targets_three_volts);
    return UNITY_END();
}
