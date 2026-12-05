#include "proto.h"
#include "protocol/frames.h"
#include "unity.h"

#include <string.h>

static proto_parser_t parser;
static proto_frame_t got[8];
static uint8_t got_pl[8][PROTO_MAX_PAYLOAD];
static int ngot;

static void on_frame(void *ctx, const proto_frame_t *f)
{
    (void)ctx;
    TEST_ASSERT_TRUE(ngot < 8);
    memcpy(got_pl[ngot], f->payload, f->len);
    got[ngot] = *f;
    got[ngot].payload = got_pl[ngot];
    ngot++;
}

void setUp(void)
{
    ngot = 0;
    proto_parser_init(&parser, on_frame, NULL);
}
void tearDown(void) {}

static void feed(const uint8_t *b, size_t n)
{
    for (size_t i = 0; i < n; i++) {
        proto_parser_feed(&parser, b[i]);
    }
}

/* ---------- Rahmen gegen gemeinsame Vektoren ---------- */

static void test_vectors_decode(void)
{
    for (size_t i = 0; i < PROTO_VECTOR_COUNT; i++) {
        const proto_vec_t *v = &proto_vectors[i];
        setUp();
        feed(v->bytes, v->len);
        if (v->valid) {
            TEST_ASSERT_EQUAL_INT_MESSAGE(1, ngot, v->name);
            TEST_ASSERT_EQUAL_UINT8_MESSAGE(v->type, got[0].type, v->name);
            TEST_ASSERT_EQUAL_UINT16_MESSAGE(v->seq, got[0].seq, v->name);
            TEST_ASSERT_EQUAL_UINT16_MESSAGE(v->plen, got[0].len, v->name);
            if (v->plen) {
                TEST_ASSERT_EQUAL_MEMORY_MESSAGE(v->payload, got[0].payload, v->plen, v->name);
            }
        } else {
            TEST_ASSERT_EQUAL_INT_MESSAGE(0, ngot, v->name);
        }
    }
}

static void test_vectors_encode(void)
{
    uint8_t out[PROTO_MAX_FRAME];
    for (size_t i = 0; i < PROTO_VECTOR_COUNT; i++) {
        const proto_vec_t *v = &proto_vectors[i];
        if (!v->valid) {
            continue;
        }
        size_t n = proto_encode(out, sizeof out, v->type, v->seq, v->payload, (uint16_t)v->plen);
        TEST_ASSERT_EQUAL_size_t_MESSAGE(v->len, n, v->name);
        TEST_ASSERT_EQUAL_MEMORY_MESSAGE(v->bytes, out, n, v->name);
    }
}

static void test_stream_with_text_and_garbage(void)
{
    feed(pv_stream, sizeof pv_stream);
    TEST_ASSERT_EQUAL_INT(1, ngot);
    TEST_ASSERT_EQUAL_UINT16(PV_STREAM_FRAME_SEQ, got[0].seq);
    TEST_ASSERT_TRUE(parser.rejected >= 1);
}

static void test_text_bytes_are_reported_as_text(void)
{
    const char *t = "DLOGSTAT\n";
    for (size_t i = 0; t[i]; i++) {
        TEST_ASSERT_FALSE(proto_parser_feed(&parser, (uint8_t)t[i]));
    }
    TEST_ASSERT_TRUE(proto_parser_feed(&parser, PROTO_MAGIC0));
}

static void test_encode_rejects_oversize(void)
{
    uint8_t out[16];
    TEST_ASSERT_EQUAL_size_t(0, proto_encode(out, sizeof out, 1, 1, NULL, 100));
}

/* ---------- Payloads ---------- */

static void test_list_entry_layout(void)
{
    proto_list_entry_t a = PV_ENTRY0_INIT, b = PV_ENTRY1_INIT, back;
    uint8_t out[PROTO_LIST_ENTRY_SIZE];
    proto_put_list_entry(out, &a);
    TEST_ASSERT_EQUAL_MEMORY(pv_entry0, out, sizeof out);
    proto_put_list_entry(out, &b);
    TEST_ASSERT_EQUAL_MEMORY(pv_entry1, out, sizeof out);
    proto_get_list_entry(pv_entry0, &back);
    TEST_ASSERT_EQUAL_MEMORY(&a, &back, sizeof a);
}

/* Task_26: das frühere Reservefeld trägt note_off (Notiz = rec_id - note_off). */
static void test_list_entry_note_off(void)
{
    proto_list_entry_t c = PV_ENTRY2_INIT, back;
    uint8_t out[PROTO_LIST_ENTRY_SIZE];
    proto_put_list_entry(out, &c);
    TEST_ASSERT_EQUAL_MEMORY(pv_entry2, out, sizeof out);
    proto_get_list_entry(pv_entry2, &back);
    TEST_ASSERT_EQUAL_UINT16(3, back.note_off);
    TEST_ASSERT_EQUAL_MEMORY(&c, &back, sizeof c);
}

static void test_status_flag_note_open(void)
{
    TEST_ASSERT_EQUAL_HEX8(0x08, PROTO_STATUS_F_NOTE_OPEN);
}

static void test_hello_and_status_layout(void)
{
    uint8_t out[64];
    proto_hello_t h = {.proto = 1,
                       .fw = 8,
                       .boot_id = 4,
                       .rtc_ms = 123456,
                       .time_state = 2,
                       .codec = 0,
                       .max_payload = 4096};
    out[0] = 0;
    size_t n = 1 + proto_put_hello(&out[1], &h);
    TEST_ASSERT_EQUAL_size_t(sizeof pv_hello, n);
    TEST_ASSERT_EQUAL_MEMORY(pv_hello, out, n);
    proto_status_t s = {.sectors_total = 4096,
                        .sectors_used = 171,
                        .sectors_free = 3925,
                        .recs = 15,
                        .recording = 0,
                        .battery_pct = 255,
                        .uptime_s = 3600,
                        .flags = 0x05,
                        .sleep_mode = 1};
    n = 1 + proto_put_status(&out[1], &s);
    TEST_ASSERT_EQUAL_size_t(sizeof pv_status, n);
    TEST_ASSERT_EQUAL_MEMORY(pv_status, out, n);
}

/* ---------- Dispatcher mit Fake-Backend ---------- */

static uint8_t fake_data[5000];
static uint32_t fake_committed, fake_discarded;
static int32_t fake_hold = 1000;
static uint64_t fake_time;

static uint8_t f_hello(void *c, proto_hello_t *h)
{
    (void)c;
    *h = (proto_hello_t){1, 8, 4, 123456, 2, 0, 4096};
    return PROTO_ST_OK;
}
static uint8_t f_set_time(void *c, uint64_t t, uint8_t *ts)
{
    (void)c;
    fake_time = t;
    *ts = 2;
    return PROTO_ST_OK;
}
static uint8_t f_status(void *c, proto_status_t *s)
{
    (void)c;
    *s = (proto_status_t){4096, 171, 3925, 15, 0, 255, 3600, 0x05, 1};
    return PROTO_ST_OK;
}
static uint8_t f_list(void *c, uint32_t after, uint8_t max, proto_list_entry_t *out, uint8_t *n)
{
    (void)c;
    *n = 0;
    for (uint32_t id = after + 1; id <= 300 && *n < max; id++) {
        out[*n] = (proto_list_entry_t){.rec_id = id, .bytes = id * 10};
        (*n)++;
    }
    return PROTO_ST_OK;
}
static uint8_t f_read(void *c, uint32_t rec, uint32_t off, uint8_t *buf, uint16_t len, uint16_t *g)
{
    (void)c;
    if (rec != 7) {
        return PROTO_ST_NOT_FOUND;
    }
    uint32_t avail = off < sizeof fake_data ? (uint32_t)sizeof fake_data - off : 0;
    *g = (uint16_t)(len < avail ? len : avail);
    memcpy(buf, &fake_data[off], *g);
    return PROTO_ST_OK;
}
static uint8_t f_commit(void *c, uint32_t rec, uint32_t crc)
{
    (void)c;
    if (crc != 0x12345678u) {
        return PROTO_ST_CRC_MISMATCH;
    }
    fake_committed = rec;
    return PROTO_ST_OK;
}
static uint8_t f_discard(void *c, uint32_t rec)
{
    (void)c;
    fake_discarded = rec;
    return PROTO_ST_OK;
}
static uint8_t f_cfg_get(void *c, uint16_t key, int32_t *v)
{
    (void)c;
    if (key != 1) {
        return PROTO_ST_BAD_ARG;
    }
    *v = fake_hold;
    return PROTO_ST_OK;
}
static uint8_t f_cfg_set(void *c, uint16_t key, int32_t *v)
{
    (void)c;
    if (key != 1) {
        return PROTO_ST_BAD_ARG;
    }
    fake_hold = *v < 500 ? 500 : (*v > 2000 ? 2000 : *v);
    *v = fake_hold;
    return PROTO_ST_OK;
}

static const proto_backend_t be = {NULL,     f_hello,   f_set_time, f_status,  f_list, f_read,
                                   f_commit, f_discard, f_cfg_get,  f_cfg_set, NULL,   NULL,
                                   NULL,     NULL,      NULL,       NULL,      NULL}; /* ohne OTA */

static uint8_t resp[PROTO_MAX_FRAME];
static proto_list_entry_t scratch[127];

/* Anfrage dispatchen, Antwort wieder parsen. */
static const proto_frame_t *call(uint8_t type, uint16_t seq, const uint8_t *pl, uint16_t len)
{
    proto_frame_t req = {type, seq, len, pl};
    size_t n = proto_dispatch(&be, &req, resp, sizeof resp, scratch, 127);
    TEST_ASSERT_TRUE(n >= PROTO_OVERHEAD + 1);
    setUp();
    feed(resp, n);
    TEST_ASSERT_EQUAL_INT(1, ngot);
    TEST_ASSERT_EQUAL_UINT8(type | PROTO_RESP, got[0].type);
    TEST_ASSERT_EQUAL_UINT16(seq, got[0].seq);
    return &got[0];
}

static void test_dispatch_hello_matches_vector(void)
{
    const proto_frame_t *r = call(PROTO_HELLO, 1, NULL, 0);
    TEST_ASSERT_EQUAL_UINT16(sizeof pv_hello, r->len);
    TEST_ASSERT_EQUAL_MEMORY(pv_hello, r->payload, r->len);
}

static void test_dispatch_set_time(void)
{
    uint8_t pl[8] = {0x7B, 0x59, 0x51, 0x37, 0xA2, 0x01, 0, 0};
    const proto_frame_t *r = call(PROTO_SET_TIME, 2, pl, 8);
    TEST_ASSERT_EQUAL_UINT8(PROTO_ST_OK, r->payload[0]);
    TEST_ASSERT_EQUAL_UINT8(2, r->payload[1]);
    TEST_ASSERT_EQUAL_UINT64(0x01A23751597Bull, fake_time);
}

static void test_dispatch_list_pages_and_clamps(void)
{
    uint8_t pl[5] = {0, 0, 0, 0, 255}; /* max 255 -> auf 127 begrenzt */
    const proto_frame_t *r = call(PROTO_LIST, 3, pl, 5);
    TEST_ASSERT_EQUAL_UINT8(PROTO_ST_OK, r->payload[0]);
    TEST_ASSERT_EQUAL_UINT8(127, r->payload[1]);
    TEST_ASSERT_EQUAL_UINT16(2 + 127 * PROTO_LIST_ENTRY_SIZE, r->len);
    proto_list_entry_t e;
    proto_get_list_entry(&r->payload[2 + 126 * PROTO_LIST_ENTRY_SIZE], &e);
    TEST_ASSERT_EQUAL_UINT32(127, e.rec_id);
    TEST_ASSERT_EQUAL_UINT32(1270, e.bytes);
    uint8_t pl2[5] = {44, 1, 0, 0, 10}; /* after 300 -> leer */
    r = call(PROTO_LIST, 4, pl2, 5);
    TEST_ASSERT_EQUAL_UINT8(0, r->payload[1]);
}

static void test_dispatch_read_resume_and_end(void)
{
    for (size_t i = 0; i < sizeof fake_data; i++) {
        fake_data[i] = (uint8_t)(i * 13);
    }
    uint8_t pl[10] = {7, 0, 0, 0, 0xE8, 0x03, 0, 0, 0x00, 0x10}; /* off 1000, len 4096 */
    const proto_frame_t *r = call(PROTO_READ, 5, pl, 10);
    TEST_ASSERT_EQUAL_UINT8(PROTO_ST_OK, r->payload[0]);
    /* len wird auf PROTO_READ_MAX begrenzt */
    TEST_ASSERT_EQUAL_UINT16(9 + PROTO_READ_MAX, r->len);
    TEST_ASSERT_EQUAL_MEMORY(&fake_data[1000], &r->payload[9], PROTO_READ_MAX);
    uint8_t pl_end[10] = {7, 0, 0, 0, 0x88, 0x13, 0, 0, 0, 1}; /* off 5000 -> 0 B */
    r = call(PROTO_READ, 6, pl_end, 10);
    TEST_ASSERT_EQUAL_UINT16(9, r->len);
    uint8_t pl_nf[10] = {8, 0, 0, 0, 0, 0, 0, 0, 16, 0};
    r = call(PROTO_READ, 7, pl_nf, 10);
    TEST_ASSERT_EQUAL_UINT8(PROTO_ST_NOT_FOUND, r->payload[0]);
    TEST_ASSERT_EQUAL_UINT16(1, r->len);
}

static void test_dispatch_commit_discard_config(void)
{
    uint8_t bad[8] = {7, 0, 0, 0, 0x26, 0x39, 0xF4, 0xCB};
    TEST_ASSERT_EQUAL_UINT8(PROTO_ST_CRC_MISMATCH, call(PROTO_COMMIT, 8, bad, 8)->payload[0]);
    uint8_t ok[8] = {7, 0, 0, 0, 0x78, 0x56, 0x34, 0x12};
    TEST_ASSERT_EQUAL_UINT8(PROTO_ST_OK, call(PROTO_COMMIT, 9, ok, 8)->payload[0]);
    TEST_ASSERT_EQUAL_UINT32(7, fake_committed);
    uint8_t d[4] = {12, 0, 0, 0};
    TEST_ASSERT_EQUAL_UINT8(PROTO_ST_OK, call(PROTO_DISCARD, 10, d, 4)->payload[0]);
    TEST_ASSERT_EQUAL_UINT32(12, fake_discarded);
    uint8_t set[6] = {1, 0, 0x10, 0x27, 0, 0}; /* 10000 -> 2000 */
    const proto_frame_t *r = call(PROTO_CONFIG_SET, 11, set, 6);
    TEST_ASSERT_EQUAL_UINT8(PROTO_ST_OK, r->payload[0]);
    TEST_ASSERT_EQUAL_UINT8(0xD0, r->payload[3]);
    TEST_ASSERT_EQUAL_UINT8(0x07, r->payload[4]);
    uint8_t get[2] = {1, 0};
    r = call(PROTO_CONFIG_GET, 12, get, 2);
    TEST_ASSERT_EQUAL_UINT16(7, r->len);
}

static void test_dispatch_errors(void)
{
    TEST_ASSERT_EQUAL_UINT8(PROTO_ST_UNKNOWN_CMD, call(0x55, 13, NULL, 0)->payload[0]);
    TEST_ASSERT_EQUAL_UINT8(PROTO_ST_UNSUPPORTED, call(0x12, 14, NULL, 0)->payload[0]);
    uint8_t short_pl[3] = {7, 0, 0};
    TEST_ASSERT_EQUAL_UINT8(PROTO_ST_BAD_ARG, call(PROTO_READ, 15, short_pl, 3)->payload[0]);
    TEST_ASSERT_EQUAL_UINT8(PROTO_ST_BAD_ARG, call(PROTO_COMMIT, 16, short_pl, 3)->payload[0]);
    TEST_ASSERT_EQUAL_UINT8(PROTO_ST_BAD_ARG, call(PROTO_SET_TIME, 17, short_pl, 3)->payload[0]);
}

/* ---------- Firmware-Update (Task_19) ---------- */

static uint32_t ota_size_seen, ota_data_len_seen;
static uint8_t ota_sha_seen[32];
static uint8_t o_begin(void *c, uint32_t size, const uint8_t *sha, uint32_t *offset)
{
    (void)c;
    ota_size_seen = size;
    memcpy(ota_sha_seen, sha, 32);
    *offset = 8192;
    return PROTO_ST_OK;
}
static uint8_t o_data(void *c, uint32_t offset, const uint8_t *d, uint16_t len, uint32_t *next)
{
    (void)c;
    (void)d;
    ota_data_len_seen = len;
    *next = offset + len;
    return offset == 8192 ? PROTO_ST_OK : PROTO_ST_BAD_ARG;
}
static uint8_t o_end(void *c)
{
    (void)c;
    return PROTO_ST_CRC_MISMATCH;
}
static uint8_t o_abort(void *c)
{
    (void)c;
    return PROTO_ST_OK;
}
static const proto_backend_t be_ota = {NULL,     f_hello,   f_set_time, f_status,  f_list,  f_read,
                                       f_commit, f_discard, f_cfg_get,  f_cfg_set, o_begin, o_data,
                                       o_end,    o_abort,   NULL,       NULL,      NULL};

static const proto_vec_t *vec(const char *name)
{
    for (size_t i = 0; i < PROTO_VECTOR_COUNT; i++) {
        if (strcmp(proto_vectors[i].name, name) == 0) {
            return &proto_vectors[i];
        }
    }
    TEST_FAIL_MESSAGE(name);
    return NULL;
}

static void dispatch_vec(const char *req, const char *want)
{
    const proto_vec_t *q = vec(req), *w = vec(want);
    proto_frame_t f = {q->type, q->seq, (uint16_t)q->plen, q->payload};
    size_t n = proto_dispatch(&be_ota, &f, resp, sizeof resp, scratch, 127);
    TEST_ASSERT_EQUAL_size_t(w->len, n);
    TEST_ASSERT_EQUAL_UINT8_ARRAY(w->bytes, resp, n);
}

static void test_dispatch_ota_matches_vectors(void)
{
    dispatch_vec("ota_begin_req", "ota_begin_resume_resp");
    TEST_ASSERT_EQUAL_UINT32(1000000, ota_size_seen);
    TEST_ASSERT_EQUAL_UINT8(0x40, ota_sha_seen[0]); /* sha256("dictula") = 40… (Generator) */
    dispatch_vec("ota_data_req", "ota_data_resp");
    TEST_ASSERT_EQUAL_UINT32(16, ota_data_len_seen);
    dispatch_vec("ota_end_req", "ota_end_crc_mismatch_resp");
}

static void test_dispatch_ota_errors(void)
{
    uint8_t short_pl[3] = {1, 2, 3};
    proto_frame_t f = {PROTO_OTA_BEGIN, 30, 3, short_pl};
    size_t n = proto_dispatch(&be_ota, &f, resp, sizeof resp, scratch, 127);
    setUp();
    feed(resp, n);
    TEST_ASSERT_EQUAL_UINT8(PROTO_ST_BAD_ARG, got[0].payload[0]);
    uint8_t data_pl[5] = {0, 0, 0, 0, 9}; /* Offset 0 statt 8192 → BAD_ARG mit next */
    f = (proto_frame_t){PROTO_OTA_DATA, 31, 5, data_pl};
    n = proto_dispatch(&be_ota, &f, resp, sizeof resp, scratch, 127);
    setUp();
    feed(resp, n);
    TEST_ASSERT_EQUAL_UINT8(PROTO_ST_BAD_ARG, got[0].payload[0]);
    TEST_ASSERT_EQUAL_UINT16(5, got[0].len);
    f = (proto_frame_t){0x14, 32, 0, NULL}; /* reserviert */
    n = proto_dispatch(&be_ota, &f, resp, sizeof resp, scratch, 127);
    setUp();
    feed(resp, n);
    TEST_ASSERT_EQUAL_UINT8(PROTO_ST_UNSUPPORTED, got[0].payload[0]);
}

/* ---------- Akku voll / Kopplung löschen (Task_16) ---------- */

static int unpair_calls;
static uint8_t m_full(void *c, uint8_t *pct)
{
    (void)c;
    *pct = 100;
    return PROTO_ST_OK;
}
static uint8_t m_unpair(void *c)
{
    (void)c;
    unpair_calls++;
    return PROTO_ST_OK;
}

static void test_dispatch_maintenance_matches_vectors(void)
{
    proto_backend_t b = be;
    b.battery_full = m_full;
    b.unpair = m_unpair;
    const char *pairs[2][2] = {{"battery_full_req", "battery_full_resp"},
                               {"unpair_req", "unpair_resp"}};
    for (int i = 0; i < 2; i++) {
        const proto_vec_t *q = vec(pairs[i][0]), *w = vec(pairs[i][1]);
        proto_frame_t f = {q->type, q->seq, (uint16_t)q->plen, q->payload};
        size_t n = proto_dispatch(&b, &f, resp, sizeof resp, scratch, 127);
        TEST_ASSERT_EQUAL_size_t(w->len, n);
        TEST_ASSERT_EQUAL_UINT8_ARRAY(w->bytes, resp, n);
    }
    TEST_ASSERT_EQUAL_INT(1, unpair_calls);
    /* ohne Backend-Funktion: UNKNOWN_CMD bleibt UNSUPPORTED-frei wie bisher */
    TEST_ASSERT_EQUAL_UINT8(PROTO_ST_UNSUPPORTED,
                            call(PROTO_BATTERY_FULL, 40, NULL, 0)->payload[0]);
}

/* ---------- Notiz abschließen (Task_26, manueller Sync) ---------- */

static uint8_t note_close_st;
static int note_close_calls;
static uint8_t m_note_close(void *c)
{
    (void)c;
    note_close_calls++;
    return note_close_st;
}

static void test_dispatch_note_close_matches_vectors(void)
{
    proto_backend_t b = be;
    b.note_close = m_note_close;
    const char *pairs[2][2] = {{"note_close_req", "note_close_resp"},
                               {"note_close_req", "note_close_busy_resp"}};
    const uint8_t sts[2] = {PROTO_ST_OK, PROTO_ST_BUSY};
    for (int i = 0; i < 2; i++) {
        note_close_st = sts[i];
        const proto_vec_t *q = vec(pairs[i][0]), *w = vec(pairs[i][1]);
        proto_frame_t f = {q->type, q->seq, (uint16_t)q->plen, q->payload};
        size_t n = proto_dispatch(&b, &f, resp, sizeof resp, scratch, 127);
        TEST_ASSERT_EQUAL_size_t(w->len, n);
        TEST_ASSERT_EQUAL_UINT8_ARRAY(w->bytes, resp, n);
    }
    TEST_ASSERT_EQUAL_INT(2, note_close_calls);
    TEST_ASSERT_EQUAL_UINT8(PROTO_ST_UNSUPPORTED, call(PROTO_NOTE_CLOSE, 41, NULL, 0)->payload[0]);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_vectors_decode);
    RUN_TEST(test_vectors_encode);
    RUN_TEST(test_stream_with_text_and_garbage);
    RUN_TEST(test_text_bytes_are_reported_as_text);
    RUN_TEST(test_encode_rejects_oversize);
    RUN_TEST(test_list_entry_layout);
    RUN_TEST(test_list_entry_note_off);
    RUN_TEST(test_status_flag_note_open);
    RUN_TEST(test_hello_and_status_layout);
    RUN_TEST(test_dispatch_hello_matches_vector);
    RUN_TEST(test_dispatch_set_time);
    RUN_TEST(test_dispatch_list_pages_and_clamps);
    RUN_TEST(test_dispatch_read_resume_and_end);
    RUN_TEST(test_dispatch_commit_discard_config);
    RUN_TEST(test_dispatch_errors);
    RUN_TEST(test_dispatch_ota_matches_vectors);
    RUN_TEST(test_dispatch_ota_errors);
    RUN_TEST(test_dispatch_maintenance_matches_vectors);
    RUN_TEST(test_dispatch_note_close_matches_vectors);
    return UNITY_END();
}
