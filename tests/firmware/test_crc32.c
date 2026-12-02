#include "crc32.h"
#include "unity.h"

#include <string.h>

void setUp(void) {}
void tearDown(void) {}

static void test_crc32_check_value(void)
{
    /* CRC-32/ISO-HDLC check value from the CRC catalogue. */
    const char *s = "123456789";
    TEST_ASSERT_EQUAL_HEX32(0xCBF43926u, crc32_compute((const uint8_t *)s, strlen(s)));
}

static void test_crc32_empty_is_zero(void)
{
    TEST_ASSERT_EQUAL_HEX32(0x00000000u, crc32_compute(NULL, 0));
}

static void test_crc32_incremental_equals_oneshot(void)
{
    const char *s = "The quick brown fox jumps over the lazy dog";
    size_t n = strlen(s);
    uint32_t c = crc32_update(CRC32_INIT, (const uint8_t *)s, 10);
    c = crc32_update(c, (const uint8_t *)s + 10, n - 10);
    TEST_ASSERT_EQUAL_HEX32(0x414FA339u, crc32_final(c));
    TEST_ASSERT_EQUAL_HEX32(0x414FA339u, crc32_compute((const uint8_t *)s, n));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_crc32_check_value);
    RUN_TEST(test_crc32_empty_is_zero);
    RUN_TEST(test_crc32_incremental_equals_oneshot);
    return UNITY_END();
}
