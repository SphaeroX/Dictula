/* Flash-Format 3: Blöcke byte-genau gegen tests/vectors/flash/format3.h (Python-Generator). */
#include <string.h>

#include "flash/format3.h"
#include "sdlog.h"
#include "unity.h"

void setUp(void) {}
void tearDown(void) {}

static void test_header(void)
{
    sdlog_hdr_t h = {.codec = 0,
                     .seg_seq = 70000,
                     .rec_id = 4242,
                     .chunk_idx = 3,
                     .note_off = 2,
                     .boot_id = 17,
                     .rtc_ms = 123456,
                     .unix_est = 1765800000u,
                     .time_flags = 1};
    uint8_t b[SDLOG_BLOCK];
    memset(b, 0xAB, sizeof b);
    sdlog_put_header(b, &h);
    TEST_ASSERT_EQUAL_UINT8_ARRAY(f3_header, b, SDLOG_BLOCK);
    sdlog_hdr_t r;
    TEST_ASSERT_TRUE(sdlog_get_header(f3_header, &r));
    TEST_ASSERT_EQUAL_UINT32(70000, r.seg_seq);
    TEST_ASSERT_EQUAL_UINT32(4242, r.rec_id);
    TEST_ASSERT_EQUAL_UINT16(3, r.chunk_idx);
    TEST_ASSERT_EQUAL_UINT16(2, r.note_off);
    TEST_ASSERT_EQUAL_UINT32(123456, r.rtc_ms);
    TEST_ASSERT_EQUAL_UINT8(1, r.time_flags);
    b[12] ^= 1; /* rec_id verfälscht */
    TEST_ASSERT_FALSE(sdlog_get_header(b, &r));
}

static void test_status(void)
{
    sdlog_status_t s = {.seg_seq = 70000,
                        .counter = 2,
                        .flags = SDLOG_F_CLOSED | SDLOG_F_SYNCED | SDLOG_F_NOTE_END,
                        .payload_bytes = 62998,
                        .frame_count = 1023};
    uint8_t b[SDLOG_BLOCK];
    memset(b, 0xAB, sizeof b);
    sdlog_put_status(b, &s);
    TEST_ASSERT_EQUAL_UINT8_ARRAY(f3_status_b, b, SDLOG_BLOCK);
    sdlog_status_t r;
    TEST_ASSERT_TRUE(sdlog_get_status(f3_status_a, &r));
    TEST_ASSERT_EQUAL_UINT32(1, r.counter);
    TEST_ASSERT_EQUAL_UINT8(SDLOG_F_CLOSED, r.flags);
    TEST_ASSERT_EQUAL_UINT32(62998, r.payload_bytes);
    TEST_ASSERT_EQUAL_UINT32(1023, r.frame_count);
    memcpy(b, f3_status_a, sizeof b);
    b[25] ^= 0x10;
    TEST_ASSERT_FALSE(sdlog_get_status(b, &r));
}

static void test_checkpoint(void)
{
    sdlog_cp_t c = {
        .counter = 5, .tail_seq = 69990, .next_seq = 70001, .next_rec = 4243, .nseg = 61424};
    uint8_t b[SDLOG_BLOCK];
    memset(b, 0xAB, sizeof b);
    sdlog_put_cp(b, &c);
    TEST_ASSERT_EQUAL_UINT8_ARRAY(f3_checkpoint, b, SDLOG_BLOCK);
    sdlog_cp_t r;
    TEST_ASSERT_TRUE(sdlog_get_cp(f3_checkpoint, &r));
    TEST_ASSERT_EQUAL_UINT32(69990, r.tail_seq);
    TEST_ASSERT_EQUAL_UINT32(61424, r.nseg);
    memset(b, 0, sizeof b);
    TEST_ASSERT_FALSE(sdlog_get_cp(b, &r)); /* frische Karte */
}

static void test_data_blocks(void)
{
    uint8_t b[SDLOG_BLOCK];
    memset(b, 0xAB, sizeof b);
    memcpy(b, f3_data_full, SDLOG_BLOCK_DATA);
    sdlog_seal_data(b, 70000, 0, SDLOG_BLOCK_DATA);
    TEST_ASSERT_EQUAL_UINT8_ARRAY(f3_data_full, b, SDLOG_BLOCK);

    memset(b, 0xAB, sizeof b);
    memcpy(b, f3_data_part, 37);
    sdlog_seal_data(b, 70000, 124, 37);
    TEST_ASSERT_EQUAL_UINT8_ARRAY(f3_data_part, b, SDLOG_BLOCK);

    uint16_t fill = 0;
    TEST_ASSERT_TRUE(sdlog_check_data(f3_data_part, 70000, 124, &fill));
    TEST_ASSERT_EQUAL_UINT16(37, fill);
    /* anderer Ringdurchlauf oder andere Position: ungültig */
    TEST_ASSERT_FALSE(sdlog_check_data(f3_data_part, 70000 - 61424, 124, &fill));
    TEST_ASSERT_FALSE(sdlog_check_data(f3_data_part, 70000, 123, &fill));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_header);
    RUN_TEST(test_status);
    RUN_TEST(test_checkpoint);
    RUN_TEST(test_data_blocks);
    return UNITY_END();
}
