/* sdlog (Flash-Format 3, SD-NAND): Schreiben, Lesen, Markieren, Notizen, Ringumlauf, voller
 * Speicher, Start ohne Checkpoint und Stromausfall an jedem geschriebenen Block. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "blk_sim.h"
#include "sdlog.h"
#include "unity.h"

#define MAX_RECS 64u

static blk_sim_t sim;
static sdlog_dev_t dev;
static sdlog_t d;
static sdlog_rec_t recs[MAX_RECS];
static const dlog_meta_t META = {
    .codec = 0xEE, .time_flags = 1, .boot_id = 7, .rtc_ms = 1000, .unix_est = 1796000000u};

static void card(uint32_t nseg)
{
    blk_sim_free(&sim);
    blk_sim_init(&sim, SDLOG_RING_BASE + nseg * SDLOG_SEG_BLOCKS);
    dev = blk_sim_dev(&sim);
}

void setUp(void)
{
    memset(&sim, 0, sizeof sim);
    card(8);
}

void tearDown(void)
{
    blk_sim_free(&sim);
}

/* ---------- Hilfen ---------- */

static uint16_t gen_frame(uint32_t tag, uint32_t i, uint8_t *buf)
{
    uint16_t len = (uint16_t)(20u + (i * 37u + tag * 11u) % 61u);
    for (uint16_t k = 0; k < len; k++) {
        buf[k] = (uint8_t)(tag * 31u + i * 7u + k);
    }
    return len;
}

static void mount(void)
{
    TEST_ASSERT_EQUAL_INT(DLOG_OK, sdlog_mount(&d, &dev, recs, MAX_RECS));
}

/* n Frames anhängen; Rückgabe: Anzahl erfolgreich angehängter Frames. */
static uint32_t append_frames(uint32_t tag, uint32_t n)
{
    uint8_t buf[DLOG_MAX_FRAME];
    for (uint32_t i = 0; i < n; i++) {
        uint16_t len = gen_frame(tag, i, buf);
        if (sdlog_rec_append(&d, buf, len, 2000 + i * 20) != DLOG_OK) {
            return i;
        }
    }
    return n;
}

static uint32_t record(uint32_t tag, uint32_t frames, uint32_t note_id)
{
    dlog_meta_t m = META;
    m.note_id = note_id;
    uint32_t id = 0;
    TEST_ASSERT_EQUAL_INT(DLOG_OK, sdlog_rec_begin(&d, &m, &id));
    TEST_ASSERT_EQUAL_UINT32(frames, append_frames(tag, frames));
    TEST_ASSERT_EQUAL_INT(DLOG_OK, sdlog_rec_end(&d));
    return id;
}

/* Liest den Frame-Strom ganz (in ungeraden Stücken) und prüft die Frames gegen gen_frame.
 * Rückgabe: Anzahl gültiger Frames, -1 bei Lesefehler oder falschem Inhalt. */
static int check_stream(uint32_t rec_id, uint32_t tag)
{
    dlog_rec_info_t info;
    if (sdlog_rec_find(&d, rec_id, &info) != DLOG_OK) {
        return -1;
    }
    uint8_t *all = malloc(info.bytes + 1);
    uint32_t off = 0;
    while (off < info.bytes) {
        uint32_t got = 0, want = info.bytes - off < 777u ? info.bytes - off : 777u;
        if (sdlog_read(&d, rec_id, off, all + off, want, &got) != DLOG_OK || got == 0) {
            free(all);
            return -1;
        }
        off += got;
    }
    uint32_t pos = 0, i = 0;
    uint8_t ref[DLOG_MAX_FRAME];
    while (pos < info.bytes) {
        uint16_t len = (uint16_t)(all[pos] | all[pos + 1] << 8);
        uint16_t rl = gen_frame(tag, i, ref);
        if (len != rl || pos + 2u + len > info.bytes || memcmp(all + pos + 2, ref, len) != 0) {
            free(all);
            return -1;
        }
        pos += 2u + len;
        i++;
    }
    free(all);
    return i == info.frames ? (int)i : -1;
}

/* ---------- Grundfunktionen ---------- */

static void test_fresh_card_is_empty(void)
{
    mount();
    TEST_ASSERT_EQUAL_UINT32(0, sdlog_rec_count(&d));
    dlog_stats_t st;
    sdlog_stats(&d, &st);
    TEST_ASSERT_EQUAL_UINT32(8, st.total);
    TEST_ASSERT_EQUAL_UINT32(0, st.used);
    TEST_ASSERT_EQUAL_UINT32(8, st.erased);
}

static void test_write_read_meta(void)
{
    mount();
    uint32_t id = record(1, 300, 0);
    TEST_ASSERT_EQUAL_UINT32(1, sdlog_rec_count(&d));
    dlog_rec_info_t info;
    TEST_ASSERT_EQUAL_INT(DLOG_OK, sdlog_rec_next(&d, 0, &info));
    TEST_ASSERT_EQUAL_UINT32(id, info.rec_id);
    TEST_ASSERT_EQUAL_UINT32(300, info.frames);
    TEST_ASSERT_EQUAL_UINT16(1, info.chunks);
    TEST_ASSERT_EQUAL_UINT8(0xEE, info.meta.codec);
    TEST_ASSERT_EQUAL_UINT32(7, info.meta.boot_id);
    TEST_ASSERT_EQUAL_UINT32(1000, info.meta.rtc_ms);
    TEST_ASSERT_EQUAL_UINT32(1796000000u, info.meta.unix_est);
    TEST_ASSERT_EQUAL_UINT8(1, info.meta.time_flags);
    TEST_ASSERT_EQUAL_UINT32(id, info.note_id);
    TEST_ASSERT_EQUAL_INT(300, check_stream(id, 1));
    TEST_ASSERT_EQUAL_INT(DLOG_ERR_NOT_FOUND, sdlog_rec_next(&d, id, &info));
}

static void test_multi_segment_and_remount(void)
{
    mount();
    uint32_t a = record(1, 2600, 0); /* > 2 Segmente */
    uint32_t b = record(2, 40, 0);
    dlog_rec_info_t info;
    TEST_ASSERT_EQUAL_INT(DLOG_OK, sdlog_rec_find(&d, a, &info));
    TEST_ASSERT_EQUAL_UINT16(3, info.chunks);
    uint32_t bytes = info.bytes;
    mount();
    TEST_ASSERT_EQUAL_UINT32(2, sdlog_rec_count(&d));
    TEST_ASSERT_EQUAL_INT(DLOG_OK, sdlog_rec_find(&d, a, &info));
    TEST_ASSERT_EQUAL_UINT32(bytes, info.bytes);
    TEST_ASSERT_EQUAL_INT(2600, check_stream(a, 1));
    TEST_ASSERT_EQUAL_INT(40, check_stream(b, 2));
    uint32_t c = record(3, 10, 0);
    TEST_ASSERT_TRUE(c > b);
    dlog_stats_t st;
    sdlog_stats(&d, &st);
    TEST_ASSERT_EQUAL_UINT32(5, st.used);
}

static void test_empty_recording_uses_nothing(void)
{
    mount();
    uint32_t id;
    TEST_ASSERT_EQUAL_INT(DLOG_OK, sdlog_rec_begin(&d, &META, &id));
    TEST_ASSERT_EQUAL_INT(DLOG_OK, sdlog_rec_end(&d));
    TEST_ASSERT_EQUAL_UINT32(0, sdlog_rec_count(&d));
    dlog_stats_t st;
    sdlog_stats(&d, &st);
    TEST_ASSERT_EQUAL_UINT32(0, st.used);
    uint32_t next = record(1, 5, 0);
    TEST_ASSERT_EQUAL_UINT32(id + 1, next);
}

static void test_state_errors(void)
{
    mount();
    uint8_t f[4] = {1, 2, 3, 4};
    uint32_t id;
    TEST_ASSERT_EQUAL_INT(DLOG_ERR_STATE, sdlog_rec_append(&d, f, 4, 0));
    TEST_ASSERT_EQUAL_INT(DLOG_ERR_STATE, sdlog_rec_end(&d));
    TEST_ASSERT_EQUAL_INT(DLOG_OK, sdlog_rec_begin(&d, &META, &id));
    TEST_ASSERT_EQUAL_INT(DLOG_ERR_STATE, sdlog_rec_begin(&d, &META, &id));
    TEST_ASSERT_EQUAL_INT(DLOG_ERR_ARG, sdlog_rec_append(&d, f, 0, 0));
    TEST_ASSERT_EQUAL_INT(DLOG_ERR_ARG, sdlog_rec_append(&d, f, DLOG_MAX_FRAME + 1, 0));
    TEST_ASSERT_EQUAL_INT(DLOG_ERR_NOT_FOUND, sdlog_mark_synced(&d, 999));
}

/* ---------- Markierungen und Notizen ---------- */

static void test_synced_and_discarded_persist(void)
{
    mount();
    uint32_t a = record(1, 50, 0);
    uint32_t b = record(2, 50, 0);
    uint32_t c = record(3, 50, 0);
    TEST_ASSERT_EQUAL_INT(DLOG_OK, sdlog_mark_synced(&d, a));
    TEST_ASSERT_EQUAL_INT(DLOG_OK, sdlog_mark_discarded(&d, c));
    TEST_ASSERT_EQUAL_UINT32(1, sdlog_rec_count(&d));
    dlog_stats_t st;
    sdlog_stats(&d, &st);
    TEST_ASSERT_EQUAL_UINT32(2, st.used); /* Ringende auf b geschoben */
    mount();
    TEST_ASSERT_EQUAL_UINT32(1, sdlog_rec_count(&d));
    dlog_rec_info_t info;
    TEST_ASSERT_EQUAL_INT(DLOG_OK, sdlog_rec_next(&d, 0, &info));
    TEST_ASSERT_EQUAL_UINT32(b, info.rec_id);
    TEST_ASSERT_EQUAL_INT(DLOG_OK, sdlog_mark_synced(&d, b));
    sdlog_stats(&d, &st);
    TEST_ASSERT_EQUAL_UINT32(0, st.used);
    mount();
    TEST_ASSERT_EQUAL_UINT32(0, sdlog_rec_count(&d));
}

static void test_notes(void)
{
    mount();
    uint32_t a = record(1, 20, 0);
    uint32_t b = record(2, 20, a);
    uint32_t c = record(3, 20, 0); /* neue Notiz, a/b bleibt offen */
    dlog_rec_info_t info;
    TEST_ASSERT_EQUAL_INT(DLOG_OK, sdlog_rec_find(&d, b, &info));
    TEST_ASSERT_EQUAL_UINT32(a, info.note_id);
    TEST_ASSERT_FALSE(info.note_end);
    TEST_ASSERT_EQUAL_INT(DLOG_OK, sdlog_mark_note_end(&d, c));
    mount();
    TEST_ASSERT_EQUAL_INT(1, sdlog_close_dangling_notes(&d)); /* nur Notiz a */
    TEST_ASSERT_EQUAL_INT(DLOG_OK, sdlog_rec_find(&d, b, &info));
    TEST_ASSERT_TRUE(info.note_end);
    TEST_ASSERT_EQUAL_INT(DLOG_OK, sdlog_rec_find(&d, a, &info));
    TEST_ASSERT_FALSE(info.note_end);
    TEST_ASSERT_EQUAL_INT(DLOG_OK, sdlog_rec_find(&d, c, &info));
    TEST_ASSERT_TRUE(info.note_end);
    mount();
    TEST_ASSERT_EQUAL_INT(0, sdlog_close_dangling_notes(&d));
}

/* ---------- Ring, voll, Start ohne Checkpoint ---------- */

static void test_ring_wraps_without_stale_data(void)
{
    card(6);
    mount();
    for (uint32_t k = 0; k < 20; k++) {
        uint32_t id = record(k, 900 + k * 10, 0);
        TEST_ASSERT_EQUAL_INT((int)(900 + k * 10), check_stream(id, k));
        TEST_ASSERT_EQUAL_INT(DLOG_OK, sdlog_mark_synced(&d, id));
        if (k % 3 == 0) {
            mount();
            TEST_ASSERT_EQUAL_UINT32(0, sdlog_rec_count(&d));
        }
    }
    uint32_t last = record(99, 1500, 0);
    mount();
    TEST_ASSERT_EQUAL_UINT32(1, sdlog_rec_count(&d));
    TEST_ASSERT_EQUAL_INT(1500, check_stream(last, 99));
}

static void test_full_and_freed(void)
{
    card(4);
    mount();
    uint32_t id;
    TEST_ASSERT_EQUAL_INT(DLOG_OK, sdlog_rec_begin(&d, &META, &id));
    uint32_t n = append_frames(1, 10000);
    TEST_ASSERT_TRUE(n > 4000 && n < 10000);
    uint8_t f[30];
    TEST_ASSERT_EQUAL_INT(DLOG_ERR_FULL, sdlog_rec_append(&d, f, 30, 0));
    TEST_ASSERT_EQUAL_INT(DLOG_OK, sdlog_rec_end(&d));
    TEST_ASSERT_EQUAL_INT((int)n, check_stream(id, 1));
    uint32_t id2;
    TEST_ASSERT_EQUAL_INT(DLOG_ERR_FULL, sdlog_rec_begin(&d, &META, &id2));
    TEST_ASSERT_EQUAL_INT(DLOG_OK, sdlog_mark_synced(&d, id));
    uint32_t c = record(2, 100, 0);
    TEST_ASSERT_EQUAL_INT(100, check_stream(c, 2));
}

static void test_index_full_refuses_new_recordings(void)
{
    TEST_ASSERT_EQUAL_INT(DLOG_OK, sdlog_mount(&d, &dev, recs, 3));
    uint32_t a = record(1, 5, 0);
    record(2, 5, 0);
    record(3, 5, 0);
    uint32_t id;
    TEST_ASSERT_EQUAL_INT(DLOG_ERR_FULL, sdlog_rec_begin(&d, &META, &id));
    TEST_ASSERT_EQUAL_INT(DLOG_OK, sdlog_mark_synced(&d, a));
    record(4, 5, 0);
    TEST_ASSERT_EQUAL_UINT32(3, sdlog_rec_count(&d));
}

static void test_mount_without_checkpoint(void)
{
    card(6);
    mount();
    for (uint32_t k = 0; k < 7; k++) {
        TEST_ASSERT_EQUAL_INT(DLOG_OK, sdlog_mark_synced(&d, record(k, 900, 0)));
    }
    uint32_t a = record(50, 1500, 0); /* 2 Segmente, über das Ringende hinweg */
    uint32_t b = record(51, 60, 0);
    memset(sim.mem, 0, 2u * SDLOG_BLOCK); /* beide Checkpoints weg */
    mount();
    TEST_ASSERT_EQUAL_INT(1500, check_stream(a, 50));
    TEST_ASSERT_EQUAL_INT(60, check_stream(b, 51));
    uint32_t c = record(52, 10, 0);
    TEST_ASSERT_TRUE(c > b);
    mount();
    TEST_ASSERT_EQUAL_INT(10, check_stream(c, 52));
}

static void test_read_detects_corruption(void)
{
    mount();
    uint32_t id = record(1, 100, 0);
    sim.mem[(SDLOG_RING_BASE + SDLOG_DATA_BLOCK0 + 1u) * SDLOG_BLOCK + 10u] ^= 0x01;
    uint8_t buf[4096];
    uint32_t got = 0;
    int err = DLOG_OK;
    for (uint32_t off = 0; err == DLOG_OK && off < 4096; off += got) {
        err = sdlog_read(&d, id, off, buf, 512, &got);
        if (got == 0) {
            break;
        }
    }
    TEST_ASSERT_EQUAL_INT(DLOG_ERR_CRC, err);
}

/* ---------- Stromausfall an jedem geschriebenen Block ---------- */

#define SC_RECS 5u

typedef struct {
    uint32_t id;
    uint32_t tag;
    uint32_t appended; /* erfolgreich angehängte Frames */
    bool ended;        /* rec_end lieferte OK */
    bool done;         /* synced/discarded lieferte OK */
    bool mark_tried;   /* Markierung begonnen (Abriss darin: beide Ausgänge erlaubt) */
    bool started;
} sc_rec_t;

static sc_rec_t sc[SC_RECS];
static uint32_t nvs_next_rec; /* wie storage_note_next_rec: Untergrenze nach jedem Beginn */

static bool sc_record(uint32_t k, uint32_t frames, uint32_t note_id)
{
    dlog_meta_t m = META;
    m.note_id = note_id;
    sc[k].tag = 10 + k;
    if (sdlog_rec_begin(&d, &m, &sc[k].id) != DLOG_OK) {
        return false;
    }
    sc[k].started = true;
    nvs_next_rec = d.next_rec;
    sc[k].appended = append_frames(sc[k].tag, frames);
    if (sc[k].appended != frames) {
        return false;
    }
    sc[k].ended = sdlog_rec_end(&d) == DLOG_OK;
    return sc[k].ended;
}

/* Rückgabe: true = vollständig durchgelaufen. */
static bool scenario(void)
{
    memset(sc, 0, sizeof sc);
    nvs_next_rec = 0;
    if (sdlog_mount(&d, &dev, recs, MAX_RECS) != DLOG_OK) {
        return false;
    }
    if (!sc_record(0, 1700, 0)) {
        return false;
    }
    sc[0].mark_tried = true;
    if (sdlog_mark_synced(&d, sc[0].id) != DLOG_OK) {
        return false;
    }
    sc[0].done = true;
    if (!sc_record(1, 120, 0) || !sc_record(2, 60, sc[1].id)) {
        return false;
    }
    if (sdlog_mark_note_end(&d, sc[2].id) != DLOG_OK) {
        return false;
    }
    sc[1].mark_tried = true;
    if (sdlog_mark_discarded(&d, sc[1].id) != DLOG_OK) {
        return false;
    }
    sc[1].done = true;
    if (!sc_record(3, 2500, 0)) {
        return false;
    }
    return sc_record(4, 30, 0);
}

static void check_after_cut(uint32_t cut, blk_torn_t torn)
{
    blk_sim_power_on(&sim);
    TEST_ASSERT_EQUAL_INT_MESSAGE(DLOG_OK, sdlog_mount(&d, &dev, recs, MAX_RECS), "mount");
    sdlog_set_id_floor(&d, nvs_next_rec, 0);
    uint32_t max_id = 0;
    for (uint32_t k = 0; k < SC_RECS; k++) {
        if (!sc[k].started) {
            continue;
        }
        max_id = sc[k].id > max_id ? sc[k].id : max_id;
        dlog_rec_info_t info;
        bool listed = sdlog_rec_find(&d, sc[k].id, &info) == DLOG_OK;
        char msg[96];
        snprintf(msg, sizeof msg, "cut %u torn %d rec %u", (unsigned)cut, (int)torn, (unsigned)k);
        if (listed) {
            int n = check_stream(sc[k].id, sc[k].tag);
            TEST_ASSERT_TRUE_MESSAGE(n >= 0, msg);
            TEST_ASSERT_TRUE_MESSAGE((uint32_t)n <= sc[k].appended, msg);
            if (sc[k].ended && !sc[k].done) {
                TEST_ASSERT_EQUAL_UINT32_MESSAGE(sc[k].appended, (uint32_t)n, msg);
            }
        }
        if (sc[k].done) {
            TEST_ASSERT_FALSE_MESSAGE(listed, msg);
        } else if (sc[k].ended && !sc[k].mark_tried) {
            TEST_ASSERT_TRUE_MESSAGE(listed, msg);
        }
    }
    TEST_ASSERT_TRUE(sdlog_close_dangling_notes(&d) >= 0);
    /* weiter benutzbar: neue Aufnahme mit neuer rec_id, auch nach erneutem Start */
    uint32_t id = record(77, 200, 0);
    TEST_ASSERT_TRUE(id > max_id);
    mount();
    TEST_ASSERT_EQUAL_INT(200, check_stream(id, 77));
}

static void power_cut_all(blk_torn_t torn)
{
    card(8);
    TEST_ASSERT_TRUE(scenario());
    uint32_t total = sim.writes;
    TEST_ASSERT_TRUE(total > 100);
    for (uint32_t cut = 1; cut <= total; cut++) {
        card(8);
        blk_sim_cut_after(&sim, cut, torn);
        TEST_ASSERT_FALSE(scenario());
        check_after_cut(cut, torn);
    }
}

static void test_power_cut_torn_old(void)
{
    power_cut_all(BLK_TORN_OLD);
}

static void test_power_cut_torn_new(void)
{
    power_cut_all(BLK_TORN_NEW);
}

static void test_power_cut_torn_garbage(void)
{
    power_cut_all(BLK_TORN_GARBAGE);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_fresh_card_is_empty);
    RUN_TEST(test_write_read_meta);
    RUN_TEST(test_multi_segment_and_remount);
    RUN_TEST(test_empty_recording_uses_nothing);
    RUN_TEST(test_state_errors);
    RUN_TEST(test_synced_and_discarded_persist);
    RUN_TEST(test_notes);
    RUN_TEST(test_ring_wraps_without_stale_data);
    RUN_TEST(test_full_and_freed);
    RUN_TEST(test_index_full_refuses_new_recordings);
    RUN_TEST(test_mount_without_checkpoint);
    RUN_TEST(test_read_detects_corruption);
    RUN_TEST(test_power_cut_torn_old);
    RUN_TEST(test_power_cut_torn_new);
    RUN_TEST(test_power_cut_torn_garbage);
    return UNITY_END();
}
