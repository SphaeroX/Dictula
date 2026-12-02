#include "timebase.h"
#include "unity.h"

static timebase_t tb;
static const uint64_t T0 = 1796241600000ull; /* 2026-12-02 12:00 UTC in ms */

void setUp(void)
{
    tb_init(&tb);
}
void tearDown(void) {}

static void test_unknown_without_anchor(void)
{
    uint64_t u = 123;
    TEST_ASSERT_EQUAL_UINT8(TB_UNKNOWN, tb_estimate(&tb, 1, 5000, &u));
    TEST_ASSERT_EQUAL_UINT64(0, u);
    TEST_ASSERT_EQUAL_UINT8(TB_UNKNOWN, tb_state(&tb, 1));
}

static void test_single_anchor_offset(void)
{
    tb_add_anchor(&tb, 3, 60000, T0);
    uint64_t u;
    TEST_ASSERT_EQUAL_UINT8(TB_SYNCED, tb_estimate(&tb, 3, 10000, &u)); /* 50 s vorher */
    TEST_ASSERT_EQUAL_UINT64(T0 - 50000, u);
    TEST_ASSERT_EQUAL_UINT8(TB_SYNCED, tb_state(&tb, 3));
}

static void test_single_anchor_far_away_is_estimated(void)
{
    tb_add_anchor(&tb, 3, 100u * 3600000u, T0);
    uint64_t u;
    TEST_ASSERT_EQUAL_UINT8(TB_ESTIMATED, tb_estimate(&tb, 3, 1000, &u)); /* 100 h zurück */
    TEST_ASSERT_EQUAL_UINT64(T0 - (100ull * 3600000 - 1000), u);
}

static void test_other_boot_is_unknown(void)
{
    tb_add_anchor(&tb, 3, 60000, T0);
    uint64_t u;
    /* Reset ohne neuen Sync: Aufnahmen des neuen Boots haben keine bekannte Zeit */
    TEST_ASSERT_EQUAL_UINT8(TB_UNKNOWN, tb_estimate(&tb, 4, 1000, &u));
    TEST_ASSERT_EQUAL_UINT8(TB_UNKNOWN, tb_state(&tb, 4));
}

static void test_drift_is_corrected_between_anchors(void)
{
    /* Geräteuhr läuft 2 % zu langsam: 980 s Gerät = 1000 s echt */
    tb_add_anchor(&tb, 5, 0, T0);
    tb_add_anchor(&tb, 5, 980000, T0 + 1000000);
    uint64_t u;
    TEST_ASSERT_EQUAL_UINT8(TB_SYNCED, tb_estimate(&tb, 5, 490000, &u));
    TEST_ASSERT_EQUAL_UINT64(T0 + 500000, u);
    /* Extrapolation hinter den letzten Anker nutzt dieselbe Steigung */
    TEST_ASSERT_EQUAL_UINT8(TB_SYNCED, tb_estimate(&tb, 5, 1960000, &u));
    TEST_ASSERT_EQUAL_UINT64(T0 + 2000000, u);
}

static void test_bracketing_anchors_are_used(void)
{
    tb_add_anchor(&tb, 6, 0, T0);
    tb_add_anchor(&tb, 6, 100000, T0 + 100000); /* exakt */
    tb_add_anchor(&tb, 6, 200000, T0 + 210000); /* danach 10 % schneller */
    uint64_t u;
    tb_estimate(&tb, 6, 50000, &u);
    TEST_ASSERT_EQUAL_UINT64(T0 + 50000, u);
    tb_estimate(&tb, 6, 150000, &u);
    TEST_ASSERT_EQUAL_UINT64(T0 + 155000, u);
}

static void test_capacity_drops_oldest(void)
{
    for (uint32_t b = 1; b <= TB_MAX_ANCHORS + 1; b++) {
        tb_add_anchor(&tb, b, 1000, T0 + b);
    }
    uint64_t u;
    TEST_ASSERT_EQUAL_UINT8(TB_UNKNOWN, tb_estimate(&tb, 1, 1000, &u));
    TEST_ASSERT_EQUAL_UINT8(TB_SYNCED, tb_estimate(&tb, TB_MAX_ANCHORS + 1, 1000, &u));
    TEST_ASSERT_EQUAL_UINT64(T0 + TB_MAX_ANCHORS + 1, u);
}

static void test_serialization_roundtrip(void)
{
    tb_add_anchor(&tb, 9, 123, T0);
    tb_add_anchor(&tb, 9, 456, T0 + 333);
    uint8_t buf[TB_BLOB_SIZE];
    tb_save(&tb, buf);
    timebase_t b2;
    TEST_ASSERT_TRUE(tb_load(&b2, buf, sizeof buf));
    uint64_t u1, u2;
    tb_estimate(&tb, 9, 300, &u1);
    tb_estimate(&b2, 9, 300, &u2);
    TEST_ASSERT_EQUAL_UINT64(u1, u2);
    buf[3] ^= 0xFF;
    TEST_ASSERT_FALSE(tb_load(&b2, buf, sizeof buf));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_unknown_without_anchor);
    RUN_TEST(test_single_anchor_offset);
    RUN_TEST(test_single_anchor_far_away_is_estimated);
    RUN_TEST(test_other_boot_is_unknown);
    RUN_TEST(test_drift_is_corrected_between_anchors);
    RUN_TEST(test_bracketing_anchors_are_used);
    RUN_TEST(test_capacity_drops_oldest);
    RUN_TEST(test_serialization_roundtrip);
    return UNITY_END();
}
