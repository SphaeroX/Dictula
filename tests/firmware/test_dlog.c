#include "crc32.h"
#include "dlog.h"
#include "nor_sim.h"
#include "unity.h"

#include <stdlib.h>
#include <string.h>

#define SECTORS 16u

static nor_sim_t sim;
static dlog_t d;
static dlog_flash_t fl;
static dlog_sector_t idx[4096];
static const dlog_meta_t META = {
    .codec = 0xEE, .time_flags = 1, .boot_id = 7, .rtc_ms = 1000, .unix_est = 1796000000u};

void setUp(void)
{
    nor_sim_init(&sim, SECTORS, 1);
    fl = nor_sim_flash(&sim);
}

void tearDown(void)
{
    nor_sim_free(&sim);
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
    TEST_ASSERT_EQUAL_INT(DLOG_OK, dlog_mount(&d, &fl, idx));
}

/* Schreibt n Frames, Rückgabe: Anzahl erfolgreich angehängter Frames (Abbruch bei Fehler). */
static uint32_t append_frames(uint32_t tag, uint32_t n, uint32_t *bytes)
{
    uint8_t buf[DLOG_MAX_FRAME];
    for (uint32_t i = 0; i < n; i++) {
        uint16_t len = gen_frame(tag, i, buf);
        if (dlog_rec_append(&d, buf, len, 2000 + i * 20) != DLOG_OK) {
            return i;
        }
        if (bytes) {
            *bytes += 2u + len;
        }
    }
    return n;
}

static uint32_t write_rec(uint32_t tag, uint32_t n)
{
    uint32_t id = 0;
    TEST_ASSERT_EQUAL_INT(DLOG_OK, dlog_rec_begin(&d, &META, &id));
    TEST_ASSERT_EQUAL_UINT32(n, append_frames(tag, n, NULL));
    TEST_ASSERT_EQUAL_INT(DLOG_OK, dlog_rec_end(&d));
    return id;
}

/* Prüft, dass die Aufnahme ein Präfix der erzeugten Frames ist; liefert Anzahl Frames. */
static uint32_t verify_prefix(uint32_t rec_id, uint32_t tag)
{
    dlog_rec_info_t info;
    TEST_ASSERT_EQUAL_INT(DLOG_OK, dlog_rec_find(&d, rec_id, &info));
    uint8_t *all = malloc(info.bytes + 1);
    uint32_t got = 0;
    TEST_ASSERT_EQUAL_INT(DLOG_OK, dlog_read(&d, rec_id, 0, all, info.bytes, &got));
    TEST_ASSERT_EQUAL_UINT32(info.bytes, got);
    uint32_t pos = 0, i = 0;
    uint8_t ref[DLOG_MAX_FRAME];
    while (pos < info.bytes) {
        TEST_ASSERT_TRUE(pos + 2 <= info.bytes);
        uint16_t len = (uint16_t)(all[pos] | (all[pos + 1] << 8));
        uint16_t rlen = gen_frame(tag, i, ref);
        TEST_ASSERT_EQUAL_UINT16(rlen, len);
        TEST_ASSERT_TRUE(pos + 2 + len <= info.bytes);
        TEST_ASSERT_EQUAL_MEMORY(ref, &all[pos + 2], len);
        pos += 2u + len;
        i++;
    }
    TEST_ASSERT_EQUAL_UINT32(info.frames, i);
    free(all);
    return i;
}

static bool listed(uint32_t rec_id)
{
    dlog_rec_info_t info;
    return dlog_rec_find(&d, rec_id, &info) == DLOG_OK;
}

/* ---------- Grundfunktionen ---------- */

static void test_fresh_chip_is_dirty_not_pool(void)
{
    mount();
    dlog_stats_t st;
    dlog_stats(&d, &st);
    TEST_ASSERT_EQUAL_UINT32(SECTORS, st.total);
    TEST_ASSERT_EQUAL_UINT32(0, st.erased); /* 0xFF ohne erase_ok ist kein Nachweis */
    TEST_ASSERT_EQUAL_UINT32(SECTORS, st.free);
    TEST_ASSERT_EQUAL_UINT32(0, dlog_rec_count(&d));
}

static void test_maintain_fills_pool_with_marker(void)
{
    mount();
    TEST_ASSERT_EQUAL_INT(4, dlog_maintain(&d, 4));
    dlog_stats_t st;
    dlog_stats(&d, &st);
    TEST_ASSERT_EQUAL_UINT32(4, st.erased);
    uint32_t marked = 0;
    for (uint32_t s = 0; s < SECTORS; s++) {
        marked += sim.mem[s * DLOG_SECTOR_SIZE + 63] == 0x00;
    }
    TEST_ASSERT_EQUAL_UINT32(4, marked);
}

static void test_roundtrip_single_chunk(void)
{
    mount();
    dlog_maintain(&d, SECTORS);
    uint32_t id = write_rec(1, 10);
    TEST_ASSERT_EQUAL_UINT32(1, dlog_rec_count(&d));
    TEST_ASSERT_EQUAL_UINT32(10, verify_prefix(id, 1));
    dlog_rec_info_t info;
    dlog_rec_get(&d, 0, &info);
    TEST_ASSERT_EQUAL_UINT16(1, info.chunks);
    TEST_ASSERT_EQUAL_UINT8(0xEE, info.meta.codec);
    TEST_ASSERT_EQUAL_UINT32(7, info.meta.boot_id);
    TEST_ASSERT_EQUAL_UINT32(1796000000u, info.meta.unix_est);
}

static void test_multi_chunk_and_remount(void)
{
    mount();
    dlog_maintain(&d, SECTORS);
    uint32_t id = write_rec(2, 300); /* ~ 15 KB -> 4+ Chunks */
    dlog_rec_info_t info;
    dlog_rec_find(&d, id, &info);
    TEST_ASSERT_TRUE(info.chunks >= 4);
    mount(); /* Reboot */
    TEST_ASSERT_EQUAL_UINT32(300, verify_prefix(id, 2));
    uint32_t id2 = write_rec(3, 5);
    TEST_ASSERT_TRUE(id2 > id);
    mount();
    TEST_ASSERT_EQUAL_UINT32(5, verify_prefix(id2, 3));
    TEST_ASSERT_EQUAL_UINT32(300, verify_prefix(id, 2));
}

static void test_sector_capacity_with_max_frames(void)
{
    mount();
    dlog_maintain(&d, SECTORS);
    uint32_t id = 0;
    uint8_t buf[DLOG_MAX_FRAME];
    memset(buf, 0x5A, sizeof buf);
    dlog_rec_begin(&d, &META, &id);
    for (int i = 0; i < 7; i++) {
        TEST_ASSERT_EQUAL_INT(DLOG_OK, dlog_rec_append(&d, buf, DLOG_MAX_FRAME, 0));
    }
    dlog_rec_end(&d);
    dlog_rec_info_t info;
    dlog_rec_find(&d, id, &info);
    /* 3904 / 1026 = 3 Frames pro Sektor, Frames überschreiten keine Sektorgrenze */
    TEST_ASSERT_EQUAL_UINT16(3, info.chunks);
    TEST_ASSERT_EQUAL_UINT32(7, info.frames);
    TEST_ASSERT_EQUAL_UINT32(7u * 1026u, info.bytes);
}

static void test_read_with_offset(void)
{
    mount();
    dlog_maintain(&d, SECTORS);
    uint32_t id = write_rec(4, 200);
    dlog_rec_info_t info;
    dlog_rec_find(&d, id, &info);
    uint8_t *all = malloc(info.bytes);
    uint32_t got;
    dlog_read(&d, id, 0, all, info.bytes, &got);
    uint8_t part[777];
    for (uint32_t off = 0; off < info.bytes; off += 777) {
        dlog_read(&d, id, off, part, sizeof part, &got);
        uint32_t expect = info.bytes - off < 777 ? info.bytes - off : 777;
        TEST_ASSERT_EQUAL_UINT32(expect, got);
        TEST_ASSERT_EQUAL_MEMORY(&all[off], part, got);
    }
    free(all);
}

static void test_zero_frame_recording_is_discarded(void)
{
    mount();
    dlog_maintain(&d, SECTORS);
    uint32_t id;
    dlog_rec_begin(&d, &META, &id);
    dlog_rec_end(&d);
    TEST_ASSERT_FALSE(listed(id));
}

/* ---------- Ring-Regeln ---------- */

static void test_synced_is_hidden_and_reusable(void)
{
    mount();
    dlog_maintain(&d, SECTORS);
    uint32_t a = write_rec(5, 100);
    uint32_t b = write_rec(6, 20);
    TEST_ASSERT_EQUAL_INT(DLOG_OK, dlog_mark_synced(&d, a));
    TEST_ASSERT_FALSE(listed(a));
    TEST_ASSERT_TRUE(listed(b));
    mount();
    TEST_ASSERT_FALSE(listed(a));
    TEST_ASSERT_EQUAL_UINT32(20, verify_prefix(b, 6));
    dlog_stats_t st;
    dlog_stats(&d, &st);
    TEST_ASSERT_TRUE(st.free >= 2);
}

static void test_full_ring_never_erases_unsynced(void)
{
    mount();
    dlog_maintain(&d, SECTORS);
    uint32_t ids[64];
    uint32_t n = 0;
    for (;;) {
        uint32_t id;
        if (dlog_rec_begin(&d, &META, &id) != DLOG_OK) {
            break;
        }
        uint32_t ok = append_frames(10 + n, 60, NULL);
        dlog_rec_end(&d);
        ids[n++] = id;
        if (ok < 60) {
            break;
        }
    }
    TEST_ASSERT_TRUE(n >= 4);
    dlog_stats_t st;
    dlog_stats(&d, &st);
    TEST_ASSERT_EQUAL_UINT32(0, st.erased);
    TEST_ASSERT_EQUAL_INT(0, dlog_maintain(&d, SECTORS)); /* nichts freigebbar */
    uint32_t id;
    TEST_ASSERT_EQUAL_INT(DLOG_ERR_FULL, dlog_rec_begin(&d, &META, &id));
    /* erste Aufnahme freigeben -> wieder Platz, Rest unversehrt */
    dlog_mark_synced(&d, ids[0]);
    TEST_ASSERT_TRUE(dlog_maintain(&d, SECTORS) > 0);
    uint32_t c = write_rec(99, 30);
    for (uint32_t i = 1; i + 1 < n; i++) {
        TEST_ASSERT_EQUAL_UINT32(60, verify_prefix(ids[i], 10 + i));
    }
    TEST_ASSERT_EQUAL_UINT32(30, verify_prefix(c, 99));
}

static void test_append_on_full_returns_full_and_keeps_data(void)
{
    mount();
    dlog_maintain(&d, SECTORS);
    uint32_t id;
    dlog_rec_begin(&d, &META, &id);
    uint32_t ok = append_frames(20, 100000, NULL);
    TEST_ASSERT_TRUE(ok > 0);
    dlog_rec_end(&d);
    mount();
    TEST_ASSERT_EQUAL_UINT32(ok, verify_prefix(id, 20));
}

/* ---------- Erkennung defekter Sektoren ---------- */

static void test_header_crc_error_is_detected(void)
{
    mount();
    dlog_maintain(&d, SECTORS);
    uint32_t id = write_rec(30, 10);
    uint32_t sec = SECTORS;
    for (uint32_t s = 0; s < SECTORS; s++) {
        if (idx[s].state == DLOG_S_CLOSED && idx[s].rec_id == id) {
            sec = s;
        }
    }
    TEST_ASSERT_TRUE(sec < SECTORS);
    sim.mem[sec * DLOG_SECTOR_SIZE + 13] ^= 0x01; /* rec_id-Bit gekippt */
    mount();
    TEST_ASSERT_EQUAL_UINT8(DLOG_S_DIRTY, idx[sec].state);
    TEST_ASSERT_FALSE(listed(id));
}

static void test_half_erased_sectors_are_not_pool(void)
{
    mount();
    dlog_maintain(&d, SECTORS);
    /* Sektor 2: liest 0xFF, aber Marker fehlt (Erase unterbrochen) */
    memset(&sim.mem[2 * DLOG_SECTOR_SIZE], 0xFF, DLOG_SECTOR_SIZE);
    /* Sektor 3: Marker gesetzt, Header-Bereich nicht leer */
    sim.mem[3 * DLOG_SECTOR_SIZE + 5] = 0x7F;
    /* Sektor 4: Marker halb programmiert */
    sim.mem[4 * DLOG_SECTOR_SIZE + 63] = 0x10;
    mount();
    TEST_ASSERT_EQUAL_UINT8(DLOG_S_DIRTY, idx[2].state);
    TEST_ASSERT_EQUAL_UINT8(DLOG_S_DIRTY, idx[3].state);
    TEST_ASSERT_EQUAL_UINT8(DLOG_S_DIRTY, idx[4].state);
    TEST_ASSERT_EQUAL_UINT8(DLOG_S_ERASED, idx[5].state);
}

static void test_flipped_page_reports_crc_error_on_read(void)
{
    mount();
    dlog_maintain(&d, SECTORS);
    uint32_t id = write_rec(31, 50);
    uint32_t sec = SECTORS;
    for (uint32_t s = 0; s < SECTORS; s++) {
        if (idx[s].state == DLOG_S_CLOSED && idx[s].rec_id == id && idx[s].chunk == 0) {
            sec = s;
        }
    }
    sim.mem[sec * DLOG_SECTOR_SIZE + 300] &= 0xFE; /* Page 1 */
    uint8_t buf[4096];
    uint32_t got;
    TEST_ASSERT_EQUAL_INT(DLOG_ERR_CRC, dlog_read(&d, id, 0, buf, sizeof buf, &got));
}

static void test_partial_sync_marking_is_completed_on_mount(void)
{
    mount();
    dlog_maintain(&d, SECTORS);
    uint32_t id = write_rec(32, 200);
    /* nur Chunk 0 als synced markieren (Ausfall mitten im Markieren simulieren) */
    for (uint32_t s = 0; s < SECTORS; s++) {
        if (idx[s].rec_id == id && idx[s].chunk == 0 && idx[s].state == DLOG_S_CLOSED) {
            sim.mem[s * DLOG_SECTOR_SIZE + 42] = 0x00;
        }
    }
    mount();
    TEST_ASSERT_FALSE(listed(id));
    for (uint32_t s = 0; s < SECTORS; s++) {
        if (idx[s].rec_id == id) {
            TEST_ASSERT_NOT_EQUAL(DLOG_S_CLOSED, idx[s].state);
        }
    }
}

/* ---------- Stromausfall-Matrix ---------- */

typedef struct {
    uint32_t id;
    bool begun;
    bool ended;
    uint32_t frames;
    uint32_t bytes;
    bool sync_requested;
} rec_track_t;

/* Szenario; bricht beim ersten Fehler ab. Rückgabe: true, wenn komplett durchgelaufen. */
static bool scenario(rec_track_t r[3])
{
    static const uint32_t tags[3] = {40, 41, 42};
    static const uint32_t counts[3] = {120, 50, 30};
    memset(r, 0, 3 * sizeof *r);
    if (dlog_maintain(&d, 12) < 12) {
        return false;
    }
    for (int k = 0; k < 3; k++) {
        if (k == 2) {
            r[0].sync_requested = true;
            if (dlog_mark_synced(&d, r[0].id) != DLOG_OK) {
                return false;
            }
            if (dlog_maintain(&d, 4) < 0) {
                return false;
            }
        }
        if (dlog_rec_begin(&d, &META, &r[k].id) != DLOG_OK) {
            return false;
        }
        r[k].begun = true;
        r[k].frames = append_frames(tags[k], counts[k], &r[k].bytes);
        if (r[k].frames < counts[k]) {
            return false;
        }
        if (dlog_rec_end(&d) != DLOG_OK) {
            return false;
        }
        r[k].ended = true;
    }
    return true;
}

static void check_after_cut(const rec_track_t r[3])
{
    static const uint32_t tags[3] = {40, 41, 42};
    const uint32_t loss_bound = 2u * DLOG_PAGE_DATA + 2u + 80u;
    for (int k = 0; k < 3; k++) {
        if (!r[k].begun) {
            continue;
        }
        if (!listed(r[k].id)) {
            /* Nicht gelistet nur erlaubt, wenn synchronisiert oder (fast) nichts geschrieben */
            TEST_ASSERT_TRUE_MESSAGE(r[k].sync_requested || r[k].bytes <= loss_bound,
                                     "recording lost");
            continue;
        }
        uint32_t n = verify_prefix(r[k].id, tags[k]);
        dlog_rec_info_t info;
        dlog_rec_find(&d, r[k].id, &info);
        TEST_ASSERT_TRUE(n <= r[k].frames + 1);
        if (r[k].ended) {
            TEST_ASSERT_EQUAL_UINT32(r[k].frames, n);
        } else {
            TEST_ASSERT_TRUE_MESSAGE(info.bytes + loss_bound >= r[k].bytes,
                                     "more than a page lost");
        }
    }
}

static void test_power_cut_at_every_operation(void)
{
    /* Gesamtzahl der Operationen ohne Ausfall ermitteln */
    rec_track_t r[3];
    mount();
    TEST_ASSERT_TRUE(scenario(r));
    uint32_t total = sim.ops;
    TEST_ASSERT_TRUE(total > 50);

    for (uint32_t run = 0; run < 4 * total; run++) {
        uint32_t cut = run / 4 + 1; /* vier Zufallsvarianten je Ausfallstelle */
        nor_sim_free(&sim);
        nor_sim_init(&sim, SECTORS, (run + 1) * 2654435761u);
        fl = nor_sim_flash(&sim);
        mount();
        nor_sim_cut_after(&sim, cut);
        bool done = scenario(r);
        TEST_ASSERT_FALSE(done && sim.dead);
        nor_sim_power_on(&sim);
        mount();
        check_after_cut(r);
        /* Weiterarbeiten nach dem Ausfall funktioniert */
        dlog_maintain(&d, SECTORS);
        uint32_t id = write_rec(77, 40);
        mount();
        TEST_ASSERT_EQUAL_UINT32(40, verify_prefix(id, 77));
        check_after_cut(r);
    }
}

static void test_power_cut_during_mount_repair(void)
{
    /* Ausfall mitten im Schreiben, dann Ausfall während der Reparatur beim Mount */
    for (uint32_t cut = 1; cut < 40; cut++) {
        nor_sim_free(&sim);
        nor_sim_init(&sim, SECTORS, cut);
        fl = nor_sim_flash(&sim);
        mount();
        dlog_maintain(&d, SECTORS);
        uint32_t id;
        dlog_rec_begin(&d, &META, &id);
        append_frames(50, 120, NULL); /* ohne end: OPEN bleibt stehen */
        nor_sim_cut_after(&sim, cut % 4 + 1);
        dlog_mount(&d, &fl, idx); /* Reparatur wird unterbrochen */
        nor_sim_power_on(&sim);
        mount();
        if (listed(id)) {
            verify_prefix(id, 50);
        }
        mount();
    }
}

/* ---------- Große Flash ---------- */

static void test_mount_full_size_flash(void)
{
    nor_sim_free(&sim);
    nor_sim_init(&sim, 4096, 3);
    fl = nor_sim_flash(&sim);
    mount();
    TEST_ASSERT_EQUAL_INT(4096, dlog_maintain(&d, 4096));
    uint32_t a = write_rec(60, 500);
    uint32_t b = write_rec(61, 10);
    mount();
    dlog_stats_t st;
    dlog_stats(&d, &st);
    TEST_ASSERT_EQUAL_UINT32(4096, st.total);
    TEST_ASSERT_EQUAL_UINT32(2, dlog_rec_count(&d));
    TEST_ASSERT_EQUAL_UINT32(500, verify_prefix(a, 60));
    TEST_ASSERT_EQUAL_UINT32(10, verify_prefix(b, 61));
    TEST_ASSERT_EQUAL_UINT32(4096 - st.used, st.erased);
}

/* ---------- Notizen aus Segmenten (Task_26, Flash-Format Version 2) ---------- */

static uint32_t write_seg(uint32_t note_id, uint32_t tag, uint32_t n)
{
    dlog_meta_t m = META;
    m.note_id = note_id;
    uint32_t id = 0;
    TEST_ASSERT_EQUAL_INT(DLOG_OK, dlog_rec_begin(&d, &m, &id));
    TEST_ASSERT_EQUAL_UINT32(n, append_frames(tag, n, NULL));
    TEST_ASSERT_EQUAL_INT(DLOG_OK, dlog_rec_end(&d));
    return id;
}

static dlog_rec_info_t info_of(uint32_t rec_id)
{
    dlog_rec_info_t info;
    TEST_ASSERT_EQUAL_INT(DLOG_OK, dlog_rec_find(&d, rec_id, &info));
    return info;
}

static void test_new_recording_starts_own_open_note(void)
{
    mount();
    dlog_maintain(&d, SECTORS);
    uint32_t id = write_rec(1, 5);
    dlog_rec_info_t info = info_of(id);
    TEST_ASSERT_EQUAL_UINT32(id, info.note_id);
    TEST_ASSERT_FALSE(info.note_end);
    TEST_ASSERT_EQUAL_UINT8(2, sim.mem[4]); /* Version 2 */
}

static void test_segments_point_to_first_recording_after_remount(void)
{
    mount();
    dlog_maintain(&d, SECTORS);
    uint32_t a = write_seg(0, 1, 5);
    uint32_t other = write_rec(9, 3); /* dazwischen ein verworfenes oder fremdes Stück */
    dlog_mark_discarded(&d, other);
    uint32_t b = write_seg(a, 2, 300); /* mehrere Chunks */
    mount();
    TEST_ASSERT_EQUAL_UINT32(a, info_of(a).note_id);
    TEST_ASSERT_EQUAL_UINT32(a, info_of(b).note_id);
    TEST_ASSERT_EQUAL_UINT32(300, verify_prefix(b, 2));
}

static void test_note_end_marker_persists(void)
{
    mount();
    dlog_maintain(&d, SECTORS);
    uint32_t a = write_seg(0, 1, 5);
    uint32_t b = write_seg(a, 2, 5);
    TEST_ASSERT_EQUAL_INT(DLOG_OK, dlog_mark_note_end(&d, b));
    TEST_ASSERT_TRUE(info_of(b).note_end);
    TEST_ASSERT_FALSE(info_of(a).note_end);
    mount();
    TEST_ASSERT_TRUE(info_of(b).note_end);
    TEST_ASSERT_FALSE(info_of(a).note_end);
    TEST_ASSERT_EQUAL_UINT32(5, verify_prefix(b, 2)); /* Commit/CRC unberührt */
}

static void test_note_end_on_unknown_recording_is_not_found(void)
{
    mount();
    dlog_maintain(&d, SECTORS);
    uint32_t a = write_rec(1, 5);
    dlog_mark_synced(&d, a);
    TEST_ASSERT_EQUAL_INT(DLOG_ERR_NOT_FOUND, dlog_mark_note_end(&d, a));
    TEST_ASSERT_EQUAL_INT(DLOG_ERR_NOT_FOUND, dlog_mark_note_end(&d, 999));
}

static void test_close_dangling_notes_marks_last_kept_segment(void)
{
    mount();
    dlog_maintain(&d, SECTORS);
    uint32_t a1 = write_seg(0, 1, 5);
    uint32_t a2 = write_seg(a1, 2, 5);
    uint32_t a3 = write_seg(a1, 3, 5);
    dlog_mark_discarded(&d, a3); /* zu kurz verworfen */
    uint32_t b1 = write_seg(0, 4, 5);
    dlog_mark_note_end(&d, b1);
    uint32_t c1 = write_seg(0, 5, 5);
    TEST_ASSERT_EQUAL_INT(2, dlog_close_dangling_notes(&d)); /* a und c */
    TEST_ASSERT_FALSE(info_of(a1).note_end);
    TEST_ASSERT_TRUE(info_of(a2).note_end);
    TEST_ASSERT_TRUE(info_of(b1).note_end);
    TEST_ASSERT_TRUE(info_of(c1).note_end);
    TEST_ASSERT_EQUAL_INT(0, dlog_close_dangling_notes(&d));
}

static void test_version1_recording_is_closed_single_note(void)
{
    mount();
    dlog_maintain(&d, SECTORS);
    uint32_t id = write_rec(1, 5);
    /* Sektor wie Firmware vor Task_26 umschreiben: Version 1, Bytes 18-19 = 0xFFFF */
    uint32_t s = 0;
    while (sim.mem[s * DLOG_SECTOR_SIZE + 4] != 2) {
        s++;
    }
    uint8_t *h = &sim.mem[s * DLOG_SECTOR_SIZE];
    h[4] = 1;
    h[18] = 0xFF;
    h[19] = 0xFF;
    uint32_t c = crc32_compute(h, 36);
    h[36] = (uint8_t)c;
    h[37] = (uint8_t)(c >> 8);
    h[38] = (uint8_t)(c >> 16);
    h[39] = (uint8_t)(c >> 24);
    mount();
    dlog_rec_info_t info = info_of(id);
    TEST_ASSERT_EQUAL_UINT32(id, info.note_id);
    TEST_ASSERT_TRUE(info.note_end);
    TEST_ASSERT_EQUAL_UINT32(5, verify_prefix(id, 1));
    TEST_ASSERT_EQUAL_INT(0, dlog_close_dangling_notes(&d));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_fresh_chip_is_dirty_not_pool);
    RUN_TEST(test_maintain_fills_pool_with_marker);
    RUN_TEST(test_roundtrip_single_chunk);
    RUN_TEST(test_multi_chunk_and_remount);
    RUN_TEST(test_sector_capacity_with_max_frames);
    RUN_TEST(test_read_with_offset);
    RUN_TEST(test_zero_frame_recording_is_discarded);
    RUN_TEST(test_synced_is_hidden_and_reusable);
    RUN_TEST(test_full_ring_never_erases_unsynced);
    RUN_TEST(test_append_on_full_returns_full_and_keeps_data);
    RUN_TEST(test_header_crc_error_is_detected);
    RUN_TEST(test_half_erased_sectors_are_not_pool);
    RUN_TEST(test_flipped_page_reports_crc_error_on_read);
    RUN_TEST(test_partial_sync_marking_is_completed_on_mount);
    RUN_TEST(test_power_cut_at_every_operation);
    RUN_TEST(test_power_cut_during_mount_repair);
    RUN_TEST(test_mount_full_size_flash);
    RUN_TEST(test_new_recording_starts_own_open_note);
    RUN_TEST(test_segments_point_to_first_recording_after_remount);
    RUN_TEST(test_note_end_marker_persists);
    RUN_TEST(test_note_end_on_unknown_recording_is_not_found);
    RUN_TEST(test_close_dangling_notes_marks_last_kept_segment);
    RUN_TEST(test_version1_recording_is_closed_single_note);
    return UNITY_END();
}
