/* Task_35: Pinpegel der Hardware V2 im Deep Sleep (docs/hardware/v2/README.md, Firmware-Regeln). */
#include "sleep_pins.h"
#include "unity.h"

void setUp(void) {}
void tearDown(void) {}

static int level_of(uint8_t gpio)
{
    size_t n = 0;
    const sleep_pin_t *p = sleep_pins_deep_v2(&n);
    for (size_t i = 0; i < n; i++) {
        if (p[i].gpio == gpio) {
            return p[i].level;
        }
    }
    return -1;
}

static void test_sd_nand_unpowered_and_lines_low(void)
{
    TEST_ASSERT_EQUAL_INT(1, level_of(SLEEP_V2_SD_PWR_EN)); /* P-FET aus */
    TEST_ASSERT_EQUAL_INT(0, level_of(18));                 /* CS: keine Rückspeisung */
    TEST_ASSERT_EQUAL_INT(0, level_of(19));
    TEST_ASSERT_EQUAL_INT(0, level_of(20));
    TEST_ASSERT_EQUAL_INT(0, level_of(21));
}

static void test_mics_motor_led_off(void)
{
    TEST_ASSERT_EQUAL_INT(0, level_of(6));  /* PDM-Takt LOW: Mikrofone im Schlaf */
    TEST_ASSERT_EQUAL_INT(0, level_of(5));  /* Motor aus */
    TEST_ASSERT_EQUAL_INT(1, level_of(22)); /* LED aktiv LOW */
    TEST_ASSERT_EQUAL_INT(1, level_of(23));
    TEST_ASSERT_EQUAL_INT(1, level_of(17));
}

static void test_wake_usb_and_inputs_untouched(void)
{
    TEST_ASSERT_EQUAL_INT(-1, level_of(2));  /* Taster: Weckquelle */
    TEST_ASSERT_EQUAL_INT(-1, level_of(12)); /* USB */
    TEST_ASSERT_EQUAL_INT(-1, level_of(13));
    TEST_ASSERT_EQUAL_INT(-1, level_of(3)); /* Messteiler (ADC) */
    TEST_ASSERT_EQUAL_INT(-1, level_of(7)); /* PDM-Daten: Eingang mit Pulldown */
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_sd_nand_unpowered_and_lines_low);
    RUN_TEST(test_mics_motor_led_off);
    RUN_TEST(test_wake_usb_and_inputs_untouched);
    return UNITY_END();
}
