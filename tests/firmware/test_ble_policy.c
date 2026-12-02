#include "ble_policy.h"
#include "unity.h"

static ble_policy_t p;

void setUp(void)
{
    blep_init(&p);
}
void tearDown(void) {}

static void test_idle_does_not_advertise(void)
{
    TEST_ASSERT_FALSE(blep_advertise(&p, 0, false, false));
    TEST_ASSERT_FALSE(blep_radio_needed(&p, 100000, false, false));
}

static void test_window_after_record_stop(void)
{
    blep_event(&p, BLEP_EV_RECORD_DONE, 1000);
    TEST_ASSERT_TRUE(blep_advertise(&p, 1000 + BLEP_ADV_WINDOW_MS - 1, false, false));
    TEST_ASSERT_FALSE(blep_advertise(&p, 1000 + BLEP_ADV_WINDOW_MS, false, false));
}

static void test_short_click_opens_window(void)
{
    blep_event(&p, BLEP_EV_CLICK, 5000);
    TEST_ASSERT_TRUE(blep_advertise(&p, 5000 + 30000, false, false));
    TEST_ASSERT_FALSE(blep_pairing_open(&p, 5000));
}

static void test_usb_advertises_continuously(void)
{
    TEST_ASSERT_TRUE(blep_advertise(&p, 999999999u, true, false));
}

static void test_no_advertising_while_connected_but_radio_on(void)
{
    blep_event(&p, BLEP_EV_CLICK, 0);
    TEST_ASSERT_FALSE(blep_advertise(&p, 10, false, true));
    TEST_ASSERT_TRUE(blep_radio_needed(&p, 10, false, true));
    /* Verbindung hält das Radio auch nach Ablauf des Fensters an */
    TEST_ASSERT_TRUE(blep_radio_needed(&p, 10u * BLEP_ADV_WINDOW_MS, false, true));
}

static void test_triple_click_opens_pairing_window(void)
{
    blep_event(&p, BLEP_EV_CLICK, 1000);
    blep_event(&p, BLEP_EV_CLICK, 1500);
    TEST_ASSERT_FALSE(blep_pairing_open(&p, 1600));
    blep_event(&p, BLEP_EV_CLICK, 2000 + BLEP_TRIPLE_WINDOW_MS - 1001);
    TEST_ASSERT_TRUE(blep_pairing_open(&p, 2600));
    TEST_ASSERT_TRUE(blep_advertise(&p, 2600 + BLEP_PAIR_WINDOW_MS - 1000, false, false));
    TEST_ASSERT_FALSE(blep_pairing_open(&p, 1499 + BLEP_PAIR_WINDOW_MS + 2000));
}

static void test_slow_clicks_do_not_open_pairing(void)
{
    blep_event(&p, BLEP_EV_CLICK, 0);
    blep_event(&p, BLEP_EV_CLICK, 800);
    blep_event(&p, BLEP_EV_CLICK, 1600); /* 1,6 s > 1,5 s */
    TEST_ASSERT_FALSE(blep_pairing_open(&p, 1700));
    blep_event(&p, BLEP_EV_CLICK, 2000); /* 800, 1600, 2000 innerhalb 1,5 s */
    TEST_ASSERT_TRUE(blep_pairing_open(&p, 2100));
}

static void test_explicit_pairing_command(void)
{
    blep_event(&p, BLEP_EV_PAIR_REQUEST, 100);
    TEST_ASSERT_TRUE(blep_pairing_open(&p, 100 + BLEP_PAIR_WINDOW_MS - 1));
    TEST_ASSERT_FALSE(blep_pairing_open(&p, 100 + BLEP_PAIR_WINDOW_MS));
}

static void test_authorization_rules(void)
{
    /* bekannter Peer immer, neuer Peer nur im Pairing-Fenster */
    TEST_ASSERT_TRUE(blep_peer_allowed(&p, 0, true));
    TEST_ASSERT_FALSE(blep_peer_allowed(&p, 0, false));
    blep_event(&p, BLEP_EV_PAIR_REQUEST, 0);
    TEST_ASSERT_TRUE(blep_peer_allowed(&p, 1000, false));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_idle_does_not_advertise);
    RUN_TEST(test_window_after_record_stop);
    RUN_TEST(test_short_click_opens_window);
    RUN_TEST(test_usb_advertises_continuously);
    RUN_TEST(test_no_advertising_while_connected_but_radio_on);
    RUN_TEST(test_triple_click_opens_pairing_window);
    RUN_TEST(test_slow_clicks_do_not_open_pairing);
    RUN_TEST(test_explicit_pairing_command);
    RUN_TEST(test_authorization_rules);
    return UNITY_END();
}
