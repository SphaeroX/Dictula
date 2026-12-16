/* Task_35: Hardware-Version in HELLO und Opus-Bitrate (CONFIG-Schlüssel 7). */
#include "dconfig.h"
#include "proto.h"
#include "protocol/frames.h"
#include "unity.h"

void setUp(void) {}
void tearDown(void) {}

static void test_hello_v2_matches_vector(void)
{
    uint8_t out[64];
    proto_hello_t h = {.proto = 1,
                       .fw = 20,
                       .boot_id = 4,
                       .rtc_ms = 123456,
                       .time_state = 2,
                       .codec = 0,
                       .max_payload = 4096};
    out[0] = 0;
    proto_set_hardware(PROTO_HW_V2);
    size_t n = 1 + proto_put_hello(&out[1], &h);
    proto_set_hardware(PROTO_HW_V1);
    TEST_ASSERT_EQUAL_size_t(sizeof pv_hello_v2, n);
    TEST_ASSERT_EQUAL_MEMORY(pv_hello_v2, out, n);
}

static void test_hw_constants(void)
{
    TEST_ASSERT_EQUAL_UINT8(0, PROTO_HW_V1);
    TEST_ASSERT_EQUAL_UINT8(1, PROTO_HW_V2);
    TEST_ASSERT_EQUAL_HEX8(0x10, PROTO_STATUS_F_CHARGING);
}

static void test_opus_bitrate_defaults_per_board(void)
{
    dconfig_t c;
    int32_t v;
    dcfg_defaults(&c);
    TEST_ASSERT_EQUAL_UINT8(0, dcfg_get(&c, DCFG_KEY_OPUS_KBPS, &v));
    TEST_ASSERT_EQUAL_INT32(16, v); /* V1: 16 MB Speicher */
    dcfg_defaults_hw(&c, PROTO_HW_V2);
    dcfg_get(&c, DCFG_KEY_OPUS_KBPS, &v);
    TEST_ASSERT_EQUAL_INT32(24, v);            /* V2: Entscheidung E7 */
    TEST_ASSERT_EQUAL_UINT32(1000, c.hold_ms); /* Rest wie dcfg_defaults */
    /* V2 schläft standardmäßig tief und wacht über den Taster (lange Liegezeit) */
    TEST_ASSERT_EQUAL_UINT8(DCFG_SLEEP_DEEP_IMU, c.sleep_mode);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_hello_v2_matches_vector);
    RUN_TEST(test_hw_constants);
    RUN_TEST(test_opus_bitrate_defaults_per_board);
    return UNITY_END();
}
