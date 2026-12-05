/* Pinpegel im Deep Sleep (Task_27, REVIEW.md C2/C3) und LSM6DSL-Register (C4). */
#include "lsm6dsl.h"
#include "sleep_pins.h"
#include "unity.h"

void setUp(void) {}
void tearDown(void) {}

static int level_of(uint8_t gpio)
{
    size_t n = 0;
    const sleep_pin_t *p = sleep_pins_deep(&n);
    int found = -1;
    for (size_t i = 0; i < n; i++) {
        if (p[i].gpio == gpio) {
            TEST_ASSERT_EQUAL_INT_MESSAGE(-1, found, "Pin doppelt im Plan");
            found = p[i].level;
        }
    }
    return found;
}

static void test_flash_pins(void)
{
    TEST_ASSERT_EQUAL_INT(1, level_of(21)); /* CS HIGH: Flash abgewählt */
    TEST_ASSERT_EQUAL_INT(0, level_of(0));  /* CLK LOW (SPI-Modus 0, Ruhepegel) */
    TEST_ASSERT_EQUAL_INT(0, level_of(20)); /* MOSI LOW */
}

static void test_i2s_pins_low(void)
{
    /* ICS-43434: SCK und WS im Standby auf GND */
    TEST_ASSERT_EQUAL_INT(0, level_of(2));
    TEST_ASSERT_EQUAL_INT(0, level_of(3));
}

static void test_plan_has_only_these_pins(void)
{
    size_t n = 0;
    const sleep_pin_t *p = sleep_pins_deep(&n);
    TEST_ASSERT_EQUAL_size_t(5, n);
    for (size_t i = 0; i < n; i++) {
        /* Button (9), IMU-INT1 (5, Wake-Quelle), I2C (6/7), LEDs (8/10), MISO (1) nicht */
        TEST_ASSERT_TRUE(p[i].gpio != 9 && p[i].gpio != 5 && p[i].gpio != 6 && p[i].gpio != 7 &&
                         p[i].gpio != 8 && p[i].gpio != 10 && p[i].gpio != 1);
    }
}

static void test_lsm6dsl_master_config(void)
{
    /* LSM6DSL-Datenblatt §9.13: MASTER_CONFIG 0x1A, Bit 3 PULL_UP_EN */
    TEST_ASSERT_EQUAL_HEX8(0x1A, LSM6DSL_REG_MASTER_CONFIG);
    TEST_ASSERT_EQUAL_HEX8(0x08, LSM6DSL_MASTER_PULL_UP_EN);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_flash_pins);
    RUN_TEST(test_i2s_pins_low);
    RUN_TEST(test_plan_has_only_these_pins);
    RUN_TEST(test_lsm6dsl_master_config);
    return UNITY_END();
}
