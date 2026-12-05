/* Notiz aus mehreren Segmenten (Task_26): Anhängen, Abschluss per Kurzklick, Zeitfenster. */
#include "note_fsm.h"
#include "unity.h"

static note_fsm_t n;

void setUp(void)
{
    note_init(&n, 10u * 60u * 1000u);
}

void tearDown(void) {}

static void test_first_segment_opens_note_with_its_rec_id(void)
{
    TEST_ASSERT_FALSE(note_is_open(&n));
    TEST_ASSERT_EQUAL_UINT32(0, note_current(&n)); /* 0 = neue Notiz */
    note_saved(&n, 7, 1000);
    TEST_ASSERT_TRUE(note_is_open(&n));
    TEST_ASSERT_EQUAL_UINT32(7, note_current(&n));
}

static void test_further_segments_keep_note_id(void)
{
    note_saved(&n, 7, 1000);
    note_saved(&n, 8, 2000);
    note_saved(&n, 10, 3000);
    TEST_ASSERT_EQUAL_UINT32(7, note_current(&n));
}

static void test_close_returns_last_segment_and_resets(void)
{
    note_saved(&n, 7, 1000);
    note_saved(&n, 9, 2000);
    uint32_t last = 0;
    TEST_ASSERT_TRUE(note_close(&n, &last));
    TEST_ASSERT_EQUAL_UINT32(9, last);
    TEST_ASSERT_FALSE(note_is_open(&n));
    TEST_ASSERT_EQUAL_UINT32(0, note_current(&n));
    TEST_ASSERT_FALSE(note_close(&n, &last)); /* nichts mehr offen */
}

static void test_close_without_segment_does_nothing(void)
{
    uint32_t last = 123;
    TEST_ASSERT_FALSE(note_close(&n, &last));
    TEST_ASSERT_EQUAL_UINT32(123, last);
}

static void test_expires_after_timeout_since_last_activity(void)
{
    note_saved(&n, 7, 1000);
    TEST_ASSERT_FALSE(note_expired(&n, 1000 + 600000 - 1));
    TEST_ASSERT_TRUE(note_expired(&n, 1000 + 600000));
    note_activity(&n, 500000); /* Taster gedrückt: Zeitfenster neu */
    TEST_ASSERT_FALSE(note_expired(&n, 1000 + 600000));
    TEST_ASSERT_TRUE(note_expired(&n, 500000 + 600000));
}

static void test_closed_note_never_expires(void)
{
    TEST_ASSERT_FALSE(note_expired(&n, 0xFFFFFFF0u));
}

static void test_expiry_survives_timer_wrap(void)
{
    note_saved(&n, 7, 0xFFFFFF00u);
    TEST_ASSERT_FALSE(note_expired(&n, 0x100u));
    TEST_ASSERT_TRUE(note_expired(&n, 0xFFFFFF00u + 600000u));
}

static void test_timeout_change_applies(void)
{
    note_saved(&n, 7, 0);
    note_set_timeout_ms(&n, 60000);
    TEST_ASSERT_TRUE(note_expired(&n, 60000));
}

static void test_timeout_zero_never_expires(void)
{
    note_set_timeout_ms(&n, 0); /* automatischer Abschluss aus: nur Tipp, Sync, USB, voll */
    note_saved(&n, 7, 0);
    TEST_ASSERT_FALSE(note_expired(&n, 0));
    TEST_ASSERT_FALSE(note_expired(&n, 0xFFFFFFF0u));
    TEST_ASSERT_TRUE(note_is_open(&n));
}

static void test_hides_only_segments_of_open_note(void)
{
    TEST_ASSERT_FALSE(note_hides(&n, 7));
    note_saved(&n, 7, 0);
    TEST_ASSERT_TRUE(note_hides(&n, 7));
    TEST_ASSERT_FALSE(note_hides(&n, 6));
    uint32_t last;
    note_close(&n, &last);
    TEST_ASSERT_FALSE(note_hides(&n, 7));
}

/* Klick kurz nach dem Loslassen: Segment wird noch gespeichert, Abschluss erst danach. */
static void test_close_request_while_segment_pending_waits_for_segment(void)
{
    note_saved(&n, 7, 1000);
    uint32_t last = 0;
    TEST_ASSERT_FALSE(note_request_close(&n, true, &last));
    TEST_ASSERT_TRUE(note_is_open(&n)); /* noch offen, nächstes Segment gehört dazu */
    note_saved(&n, 8, 2000);
    TEST_ASSERT_TRUE(note_segment_done(&n, &last));
    TEST_ASSERT_EQUAL_UINT32(8, last);
    TEST_ASSERT_FALSE(note_is_open(&n));
}

static void test_close_request_without_pending_segment_closes_now(void)
{
    note_saved(&n, 7, 1000);
    uint32_t last = 0;
    TEST_ASSERT_TRUE(note_request_close(&n, false, &last));
    TEST_ASSERT_EQUAL_UINT32(7, last);
    TEST_ASSERT_FALSE(note_segment_done(&n, &last)); /* nichts vorgemerkt */
}

static void test_pending_close_of_first_segment_closes_single_segment_note(void)
{
    uint32_t last = 0;
    TEST_ASSERT_FALSE(note_request_close(&n, true, &last)); /* erstes Segment noch nicht da */
    note_saved(&n, 7, 1000);
    TEST_ASSERT_TRUE(note_segment_done(&n, &last));
    TEST_ASSERT_EQUAL_UINT32(7, last);
}

static void test_pending_close_after_discarded_segment_closes_open_note(void)
{
    note_saved(&n, 7, 1000);
    uint32_t last = 0;
    note_request_close(&n, true, &last);
    TEST_ASSERT_TRUE(note_segment_done(&n, &last)); /* Segment verworfen: trotzdem schließen */
    TEST_ASSERT_EQUAL_UINT32(7, last);
}

static void test_segment_done_without_request_keeps_note_open(void)
{
    note_saved(&n, 7, 1000);
    uint32_t last = 0;
    TEST_ASSERT_FALSE(note_segment_done(&n, &last));
    TEST_ASSERT_TRUE(note_is_open(&n));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_first_segment_opens_note_with_its_rec_id);
    RUN_TEST(test_further_segments_keep_note_id);
    RUN_TEST(test_close_returns_last_segment_and_resets);
    RUN_TEST(test_close_without_segment_does_nothing);
    RUN_TEST(test_expires_after_timeout_since_last_activity);
    RUN_TEST(test_closed_note_never_expires);
    RUN_TEST(test_expiry_survives_timer_wrap);
    RUN_TEST(test_timeout_change_applies);
    RUN_TEST(test_timeout_zero_never_expires);
    RUN_TEST(test_hides_only_segments_of_open_note);
    RUN_TEST(test_close_request_while_segment_pending_waits_for_segment);
    RUN_TEST(test_close_request_without_pending_segment_closes_now);
    RUN_TEST(test_pending_close_of_first_segment_closes_single_segment_note);
    RUN_TEST(test_pending_close_after_discarded_segment_closes_open_note);
    RUN_TEST(test_segment_done_without_request_keeps_note_open);
    return UNITY_END();
}
