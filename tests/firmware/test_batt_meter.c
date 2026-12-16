#include "batt_meter.h"
#include "unity.h"

static batt_meter_t m;

void setUp(void)
{
    bmeter_init(&m);
}
void tearDown(void) {}

static void test_divider_doubles(void)
{
    TEST_ASSERT_EQUAL_UINT32(3800, bmeter_vsys_mv(1900));
}

static void test_curve_endpoints_and_monotonic(void)
{
    TEST_ASSERT_EQUAL_UINT8(100, bmeter_percent_from_mv(4200));
    TEST_ASSERT_EQUAL_UINT8(100, bmeter_percent_from_mv(4350));
    TEST_ASSERT_EQUAL_UINT8(0, bmeter_percent_from_mv(BMETER_CUTOFF_MV));
    TEST_ASSERT_EQUAL_UINT8(0, bmeter_percent_from_mv(3000));
    uint8_t last = 0;
    for (uint32_t mv = 3300; mv <= 4300; mv += 5) {
        uint8_t p = bmeter_percent_from_mv(mv);
        TEST_ASSERT_TRUE(p >= last);
        last = p;
    }
    /* Plateau der LiPo-Kennlinie: 3,8 V ist etwa die Hälfte */
    uint8_t mid = bmeter_percent_from_mv(3800);
    TEST_ASSERT_TRUE(mid >= 40 && mid <= 65);
}

static void test_unknown_until_first_sample(void)
{
    TEST_ASSERT_EQUAL_UINT8(BMETER_UNKNOWN, bmeter_percent(&m));
    TEST_ASSERT_FALSE(bmeter_low(&m));
    TEST_ASSERT_FALSE(bmeter_cutoff(&m));
    bmeter_sample(&m, 4200, false, false, 0);
    TEST_ASSERT_EQUAL_UINT8(100, bmeter_percent(&m));
}

static void test_short_dips_are_smoothed(void)
{
    for (uint32_t t = 0; t < 10; t++) {
        bmeter_sample(&m, 3900, false, false, t * 1000);
    }
    uint8_t before = bmeter_percent(&m);
    bmeter_sample(&m, 3500, false, false, 11000); /* Lastspitze, z. B. Motor */
    TEST_ASSERT_TRUE(before - bmeter_percent(&m) < 10);
    TEST_ASSERT_FALSE(bmeter_cutoff(&m));
}

static void test_low_and_cutoff(void)
{
    for (uint32_t t = 0; t < 40; t++) {
        bmeter_sample(&m, 3480, false, false, t * 1000);
    }
    TEST_ASSERT_TRUE(bmeter_low(&m));
    TEST_ASSERT_FALSE(bmeter_cutoff(&m));
    for (uint32_t t = 40; t < 80; t++) {
        bmeter_sample(&m, 3400, false, false, t * 1000);
    }
    TEST_ASSERT_TRUE(bmeter_cutoff(&m));
}

static void test_usb_freezes_value_and_reports_charging(void)
{
    bmeter_sample(&m, 3700, false, false, 0);
    uint8_t p = bmeter_percent(&m);
    bmeter_sample(&m, 4500, true, true, 1000); /* SYS = Ladespannung */
    TEST_ASSERT_EQUAL_UINT8(p, bmeter_percent(&m));
    TEST_ASSERT_FALSE(bmeter_charging(&m)); /* noch nicht entprellt */
    bmeter_sample(&m, 4500, true, true, 1000 + BMETER_CHG_STABLE_MS);
    TEST_ASSERT_TRUE(bmeter_charging(&m));
    TEST_ASSERT_FALSE(bmeter_cutoff(&m));
}

static void test_charge_done_means_full(void)
{
    bmeter_sample(&m, 3700, false, false, 0);
    bmeter_sample(&m, 4500, true, true, 1000);
    bmeter_sample(&m, 4500, true, true, 4000);
    bmeter_sample(&m, 4500, true, false, 5000);
    bmeter_sample(&m, 4500, true, false, 5000 + BMETER_CHG_STABLE_MS);
    TEST_ASSERT_FALSE(bmeter_charging(&m));
    TEST_ASSERT_EQUAL_UINT8(100, bmeter_percent(&m));
}

static void test_toggling_stat_without_battery_is_not_charging(void)
{
    for (uint32_t t = 0; t < 20000; t += 500) {
        bmeter_sample(&m, 4500, true, (t / 500) % 2 == 0, t);
        TEST_ASSERT_FALSE(bmeter_charging(&m));
    }
}

static void test_unplug_measures_again(void)
{
    bmeter_sample(&m, 3700, false, false, 0);
    bmeter_sample(&m, 4500, true, false, 1000);
    bmeter_sample(&m, 4100, false, false, 2000);
    TEST_ASSERT_EQUAL_UINT8(bmeter_percent_from_mv(4100), bmeter_percent(&m));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_divider_doubles);
    RUN_TEST(test_curve_endpoints_and_monotonic);
    RUN_TEST(test_unknown_until_first_sample);
    RUN_TEST(test_short_dips_are_smoothed);
    RUN_TEST(test_low_and_cutoff);
    RUN_TEST(test_usb_freezes_value_and_reports_charging);
    RUN_TEST(test_charge_done_means_full);
    RUN_TEST(test_toggling_stat_without_battery_is_not_charging);
    RUN_TEST(test_unplug_measures_again);
    return UNITY_END();
}
