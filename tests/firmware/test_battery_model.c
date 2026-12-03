#include "battery_model.h"
#include "power_policy.h"
#include "unity.h"

static battery_model_t bm;

void setUp(void)
{
    bm_init(&bm, BM_CAPACITY_UAH, BM_CAPACITY_UAH); /* voll */
}
void tearDown(void) {}

static const uint32_t HOUR = 3600u * 1000u;

static void test_full_battery_is_100_percent(void)
{
    TEST_ASSERT_EQUAL_UINT8(100, bm_percent(&bm));
    TEST_ASSERT_FALSE(bm_low(&bm));
}

static void test_standby_consumption_matches_current_table(void)
{
    /* 24 h Light Sleep: 24 h × I_sleep */
    for (int i = 0; i < 24; i++) {
        bm_account(&bm, BM_STATE_SLEEP, HOUR);
    }
    uint64_t used = (uint64_t)BM_CURRENT_UA[BM_STATE_SLEEP] * 24u;
    TEST_ASSERT_EQUAL_UINT64(BM_CAPACITY_UAH - used, bm.level_uah);
}

static void test_recording_drains_faster_than_sleep(void)
{
    battery_model_t a, b;
    bm_init(&a, BM_CAPACITY_UAH, BM_CAPACITY_UAH);
    bm_init(&b, BM_CAPACITY_UAH, BM_CAPACITY_UAH);
    bm_account(&a, BM_STATE_SLEEP, HOUR);
    bm_account(&b, BM_STATE_RECORDING, HOUR);
    TEST_ASSERT_TRUE(b.level_uah < a.level_uah);
    /* 1 h Aufnahme bei 25 mA = 25 000 µAh */
    TEST_ASSERT_EQUAL_UINT64(BM_CAPACITY_UAH - 25000u, b.level_uah);
}

static void test_small_intervals_accumulate_without_loss(void)
{
    /* 3600 × 1 s muss genauso viel verbrauchen wie 1 × 1 h (Rest wird mitgeführt) */
    battery_model_t a;
    bm_init(&a, BM_CAPACITY_UAH, BM_CAPACITY_UAH);
    for (int i = 0; i < 3600; i++) {
        bm_account(&a, BM_STATE_SLEEP, 1000);
    }
    bm_account(&bm, BM_STATE_SLEEP, HOUR);
    TEST_ASSERT_EQUAL_UINT64(bm.level_uah, a.level_uah);
}

static void test_level_never_below_zero(void)
{
    for (int i = 0; i < 100; i++) {
        bm_account(&bm, BM_STATE_RECORDING, HOUR);
    }
    TEST_ASSERT_EQUAL_UINT64(0, bm.level_uah);
    TEST_ASSERT_EQUAL_UINT8(0, bm_percent(&bm));
    TEST_ASSERT_TRUE(bm_low(&bm));
}

static void test_long_usb_contact_resets_to_full(void)
{
    bm_init(&bm, BM_CAPACITY_UAH, BM_CAPACITY_UAH / 10);
    bm_account(&bm, BM_STATE_USB, BM_USB_FULL_MS - 1);
    TEST_ASSERT_TRUE(bm_percent(&bm) < 100);
    bm_account(&bm, BM_STATE_USB, 1);
    TEST_ASSERT_EQUAL_UINT8(100, bm_percent(&bm));
}

static void test_usb_contact_must_be_continuous(void)
{
    bm_init(&bm, BM_CAPACITY_UAH, BM_CAPACITY_UAH / 10);
    bm_account(&bm, BM_STATE_USB, BM_USB_FULL_MS / 2);
    bm_account(&bm, BM_STATE_SLEEP, 1000);
    bm_account(&bm, BM_STATE_USB, BM_USB_FULL_MS / 2);
    TEST_ASSERT_TRUE(bm_percent(&bm) < 100);
}

static void test_usb_charges_linearly_meanwhile(void)
{
    bm_init(&bm, BM_CAPACITY_UAH, 0);
    bm_account(&bm, BM_STATE_USB, HOUR);
    TEST_ASSERT_EQUAL_UINT64(BM_CHARGE_UA, bm.level_uah);
}

static void test_brownout_clamps_to_low(void)
{
    bm_brownout(&bm);
    TEST_ASSERT_TRUE(bm_low(&bm));
    TEST_ASSERT_TRUE(bm_percent(&bm) <= BM_LOW_PERCENT);
}

/* „Akku ist voll“ in der App (Task_16): Schätzung auf 100 %, Brownout-Merker weg. */
static void test_set_full_after_manual_charge(void)
{
    bm_brownout(&bm);
    bm_account(&bm, BM_STATE_RECORDING, 3600u * 1000u);
    bm_set_full(&bm);
    TEST_ASSERT_EQUAL_UINT8(100, bm_percent(&bm));
    TEST_ASSERT_FALSE(bm_low(&bm));
}

static void test_serialization_roundtrip(void)
{
    bm_account(&bm, BM_STATE_RECORDING, 1234567);
    uint8_t blob[BM_BLOB_SIZE];
    bm_save(&bm, blob);
    battery_model_t b2;
    TEST_ASSERT_TRUE(bm_load(&b2, blob, sizeof blob));
    TEST_ASSERT_EQUAL_UINT64(bm.level_uah, b2.level_uah);
    blob[0] ^= 1;
    TEST_ASSERT_FALSE(bm_load(&b2, blob, sizeof blob));
}

/* ---------- Sleep-Regeln ---------- */

static void test_sleep_allowed_only_when_everything_idle(void)
{
    power_inputs_t in = {0};
    TEST_ASSERT_TRUE(power_can_sleep(&in));
    in.recording = true;
    TEST_ASSERT_FALSE(power_can_sleep(&in));
    in = (power_inputs_t){.syncing = true};
    TEST_ASSERT_FALSE(power_can_sleep(&in));
    in = (power_inputs_t){.usb_connected = true};
    TEST_ASSERT_FALSE(power_can_sleep(&in));
    in = (power_inputs_t){.button_active = true};
    TEST_ASSERT_FALSE(power_can_sleep(&in));
    in = (power_inputs_t){.led_busy = true};
    TEST_ASSERT_FALSE(power_can_sleep(&in));
    in = (power_inputs_t){.usb_connected = true, .force_sleep_test = true};
    TEST_ASSERT_TRUE(power_can_sleep(&in));
    in = (power_inputs_t){.recording = true, .force_sleep_test = true};
    TEST_ASSERT_FALSE(power_can_sleep(&in)); /* Aufnahme hat immer Vorrang */
}

static void test_power_state_for_accounting(void)
{
    power_inputs_t in = {0};
    TEST_ASSERT_EQUAL_INT(BM_STATE_SLEEP, power_state(&in, true));
    TEST_ASSERT_EQUAL_INT(BM_STATE_ACTIVE, power_state(&in, false));
    in.recording = true;
    TEST_ASSERT_EQUAL_INT(BM_STATE_RECORDING, power_state(&in, false));
    in = (power_inputs_t){.usb_connected = true, .recording = true};
    TEST_ASSERT_EQUAL_INT(BM_STATE_USB, power_state(&in, false));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_full_battery_is_100_percent);
    RUN_TEST(test_standby_consumption_matches_current_table);
    RUN_TEST(test_recording_drains_faster_than_sleep);
    RUN_TEST(test_small_intervals_accumulate_without_loss);
    RUN_TEST(test_level_never_below_zero);
    RUN_TEST(test_long_usb_contact_resets_to_full);
    RUN_TEST(test_usb_contact_must_be_continuous);
    RUN_TEST(test_usb_charges_linearly_meanwhile);
    RUN_TEST(test_brownout_clamps_to_low);
    RUN_TEST(test_serialization_roundtrip);
    RUN_TEST(test_sleep_allowed_only_when_everything_idle);
    RUN_TEST(test_power_state_for_accounting);
    RUN_TEST(test_set_full_after_manual_charge);
    return UNITY_END();
}
