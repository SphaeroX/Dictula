/* Brownout-Wächter (Task_27, REVIEW.md C5): nach einem Brownout-Reset ohne Funk in den Deep
 * Sleep, bis USB erkannt wird. */
#include "brownout_guard.h"
#include "unity.h"

#include <string.h>

void setUp(void) {}
void tearDown(void) {}

static bog_state_t armed(void)
{
    bog_state_t s;
    memset(&s, 0, sizeof s);
    TEST_ASSERT_EQUAL(BOG_CHECK_USB, bog_on_boot(&s, true, false));
    return s;
}

static void test_brownout_reset_checks_usb(void)
{
    bog_state_t s = armed();
    TEST_ASSERT_TRUE(bog_active(&s));
}

static void test_no_usb_means_sleep(void)
{
    bog_state_t s = armed();
    TEST_ASSERT_EQUAL(BOG_SLEEP, bog_after_check(&s, false));
    TEST_ASSERT_TRUE(bog_active(&s));
}

static void test_usb_resumes_and_clears(void)
{
    bog_state_t s = armed();
    TEST_ASSERT_EQUAL(BOG_RESUME, bog_after_check(&s, true));
    TEST_ASSERT_FALSE(bog_active(&s));
    /* der nächste Deep-Wake (z. B. DEEP_IMU) startet normal */
    TEST_ASSERT_EQUAL(BOG_RUN, bog_on_boot(&s, false, true));
}

static void test_deep_wake_keeps_checking_until_limit(void)
{
    bog_state_t s = armed();
    TEST_ASSERT_EQUAL(BOG_SLEEP, bog_after_check(&s, false));
    for (uint32_t i = 1; i < BOG_MAX_WAKES; i++) {
        TEST_ASSERT_EQUAL_MESSAGE(BOG_CHECK_USB, bog_on_boot(&s, false, true), "wake");
        TEST_ASSERT_EQUAL(BOG_SLEEP, bog_after_check(&s, false));
    }
    /* nach BOG_MAX_WAKES ein normaler Startversuch (Laden am Netzteil ohne Host, C9) */
    TEST_ASSERT_EQUAL(BOG_RUN, bog_on_boot(&s, false, true));
    TEST_ASSERT_FALSE(bog_active(&s));
}

static void test_limit_is_six_hours(void)
{
    TEST_ASSERT_EQUAL_UINT32(6u * 3600u, BOG_MAX_WAKES * BOG_CHECK_INTERVAL_S);
    TEST_ASSERT_TRUE(BOG_USB_WINDOW_MS >= 1000u && BOG_USB_WINDOW_MS <= 3000u);
}

static void test_cold_start_clears(void)
{
    bog_state_t s = armed();
    TEST_ASSERT_EQUAL(BOG_RUN, bog_on_boot(&s, false, false));
    TEST_ASSERT_FALSE(bog_active(&s));
}

static void test_garbage_is_inactive(void)
{
    bog_state_t s;
    memset(&s, 0xA5, sizeof s);
    TEST_ASSERT_FALSE(bog_active(&s));
    TEST_ASSERT_EQUAL(BOG_RUN, bog_on_boot(&s, false, true));
    s = armed();
    s.wakes ^= 1u; /* Prüfwert passt nicht mehr */
    TEST_ASSERT_FALSE(bog_active(&s));
    TEST_ASSERT_EQUAL(BOG_RUN, bog_on_boot(&s, false, true));
}

static void test_brownout_during_guard_rearms(void)
{
    bog_state_t s = armed();
    bog_after_check(&s, false);
    bog_on_boot(&s, false, true);
    bog_after_check(&s, false);
    TEST_ASSERT_EQUAL(BOG_CHECK_USB, bog_on_boot(&s, true, false));
    TEST_ASSERT_EQUAL_UINT32(0, s.wakes);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_brownout_reset_checks_usb);
    RUN_TEST(test_no_usb_means_sleep);
    RUN_TEST(test_usb_resumes_and_clears);
    RUN_TEST(test_deep_wake_keeps_checking_until_limit);
    RUN_TEST(test_limit_is_six_hours);
    RUN_TEST(test_cold_start_clears);
    RUN_TEST(test_garbage_is_inactive);
    RUN_TEST(test_brownout_during_guard_rearms);
    return UNITY_END();
}
