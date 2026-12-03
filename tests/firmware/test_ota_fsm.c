/* OTA-Zustandslogik (docs/protocol.md, Firmware-Update): Reihenfolge, Größe, Fortsetzen, Prüfsumme.
 */
#include <string.h>

#include "ota_fsm.h"
#include "proto.h"
#include "unity.h"

static ota_fsm_t o;
static uint8_t sha_a[32], sha_b[32];

void setUp(void)
{
    ota_fsm_init(&o);
    memset(sha_a, 0xAA, sizeof sha_a);
    memset(sha_b, 0xBB, sizeof sha_b);
}
void tearDown(void) {}

static void test_data_without_begin_is_rejected(void)
{
    uint32_t next = 99;
    TEST_ASSERT_EQUAL_UINT8(PROTO_ST_BAD_ARG, ota_data_check(&o, 0, 16, &next));
    TEST_ASSERT_EQUAL_UINT32(0, next);
    TEST_ASSERT_EQUAL_UINT8(PROTO_ST_BAD_ARG, ota_end_check(&o, sha_a));
}

static void test_begin_validates_size(void)
{
    uint32_t off;
    bool erase;
    TEST_ASSERT_EQUAL_UINT8(PROTO_ST_BAD_ARG, ota_begin(&o, 0, sha_a, 1000, &off, &erase));
    TEST_ASSERT_EQUAL_UINT8(PROTO_ST_BAD_ARG, ota_begin(&o, 1001, sha_a, 1000, &off, &erase));
    TEST_ASSERT_EQUAL_UINT8(PROTO_ST_OK, ota_begin(&o, 1000, sha_a, 1000, &off, &erase));
    TEST_ASSERT_EQUAL_UINT32(0, off);
    TEST_ASSERT_TRUE(erase);
}

static void test_sequential_data_and_end(void)
{
    uint32_t off, next;
    bool erase;
    ota_begin(&o, 100, sha_a, 1000, &off, &erase);
    TEST_ASSERT_EQUAL_UINT8(PROTO_ST_OK, ota_data_check(&o, 0, 60, &next));
    ota_data_done(&o, 60);
    /* Lücke oder Wiederholung: abgelehnt, erwarteter Offset zurück */
    TEST_ASSERT_EQUAL_UINT8(PROTO_ST_BAD_ARG, ota_data_check(&o, 70, 10, &next));
    TEST_ASSERT_EQUAL_UINT32(60, next);
    TEST_ASSERT_EQUAL_UINT8(PROTO_ST_BAD_ARG, ota_data_check(&o, 0, 10, &next));
    /* über das Ende hinaus */
    TEST_ASSERT_EQUAL_UINT8(PROTO_ST_BAD_ARG, ota_data_check(&o, 60, 41, &next));
    /* zu früh beendet */
    TEST_ASSERT_EQUAL_UINT8(PROTO_ST_BAD_ARG, ota_end_check(&o, sha_a));
    TEST_ASSERT_EQUAL_UINT8(PROTO_ST_OK, ota_data_check(&o, 60, 40, &next));
    ota_data_done(&o, 40);
    TEST_ASSERT_EQUAL_UINT8(PROTO_ST_OK, ota_end_check(&o, sha_a));
    TEST_ASSERT_EQUAL(OTA_DONE, o.state);
}

static void test_wrong_hash_resets(void)
{
    uint32_t off, next;
    bool erase;
    ota_begin(&o, 10, sha_a, 1000, &off, &erase);
    ota_data_check(&o, 0, 10, &next);
    ota_data_done(&o, 10);
    TEST_ASSERT_EQUAL_UINT8(PROTO_ST_CRC_MISMATCH, ota_end_check(&o, sha_b));
    TEST_ASSERT_EQUAL(OTA_IDLE, o.state);
}

static void test_resume_same_image_continues(void)
{
    uint32_t off, next;
    bool erase;
    ota_begin(&o, 100, sha_a, 1000, &off, &erase);
    ota_data_check(&o, 0, 30, &next);
    ota_data_done(&o, 30);
    /* Verbindung weg, neues BEGIN mit gleicher Größe und Prüfsumme → weiter ab 30 */
    TEST_ASSERT_EQUAL_UINT8(PROTO_ST_OK, ota_begin(&o, 100, sha_a, 1000, &off, &erase));
    TEST_ASSERT_EQUAL_UINT32(30, off);
    TEST_ASSERT_FALSE(erase);
    /* anderes Image → von vorn */
    TEST_ASSERT_EQUAL_UINT8(PROTO_ST_OK, ota_begin(&o, 100, sha_b, 1000, &off, &erase));
    TEST_ASSERT_EQUAL_UINT32(0, off);
    TEST_ASSERT_TRUE(erase);
}

static void test_abort(void)
{
    uint32_t off, next;
    bool erase;
    ota_begin(&o, 100, sha_a, 1000, &off, &erase);
    ota_abort(&o);
    TEST_ASSERT_EQUAL(OTA_IDLE, o.state);
    TEST_ASSERT_EQUAL_UINT8(PROTO_ST_BAD_ARG, ota_data_check(&o, 0, 1, &next));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_data_without_begin_is_rejected);
    RUN_TEST(test_begin_validates_size);
    RUN_TEST(test_sequential_data_and_end);
    RUN_TEST(test_wrong_hash_resets);
    RUN_TEST(test_resume_same_image_continues);
    RUN_TEST(test_abort);
    return UNITY_END();
}
