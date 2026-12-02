#include "timebase.h"

#include <string.h>

#include "crc32.h"

void tb_init(timebase_t *tb)
{
    memset(tb, 0, sizeof *tb);
}

void tb_add_anchor(timebase_t *tb, uint32_t boot_id, uint32_t rtc_ms, uint64_t unix_ms)
{
    if (tb->n == TB_MAX_ANCHORS) {
        memmove(&tb->a[0], &tb->a[1], (TB_MAX_ANCHORS - 1) * sizeof tb->a[0]);
        tb->n--;
    }
    tb->a[tb->n++] = (tb_anchor_t){boot_id, rtc_ms, unix_ms};
}

static int64_t at(const tb_anchor_t *a, uint32_t rtc_ms)
{
    return (int64_t)a->unix_ms + (int32_t)(rtc_ms - a->rtc_ms);
}

uint8_t tb_estimate(const timebase_t *tb, uint32_t boot_id, uint32_t rtc_ms, uint64_t *unix_ms)
{
    /* Anker dieser Boot-Sitzung, nach rtc_ms sortiert (meist schon in Reihenfolge) */
    const tb_anchor_t *s[TB_MAX_ANCHORS];
    uint8_t k = 0;
    for (uint8_t i = 0; i < tb->n; i++) {
        if (tb->a[i].boot_id != boot_id) {
            continue;
        }
        uint8_t j = k++;
        while (j > 0 && s[j - 1]->rtc_ms > tb->a[i].rtc_ms) {
            s[j] = s[j - 1];
            j--;
        }
        s[j] = &tb->a[i];
    }
    *unix_ms = 0;
    if (k == 0) {
        return TB_UNKNOWN;
    }
    if (k == 1 || s[0]->rtc_ms == s[k - 1]->rtc_ms) {
        const tb_anchor_t *a = s[k - 1];
        int32_t d = (int32_t)(rtc_ms - a->rtc_ms);
        *unix_ms = (uint64_t)at(a, rtc_ms);
        uint32_t dist = d < 0 ? (uint32_t)-d : (uint32_t)d;
        return dist < TB_SYNC_WINDOW_MS ? TB_SYNCED : TB_ESTIMATED;
    }
    /* Paar wählen: umschließend, sonst die beiden ersten bzw. letzten (Extrapolation) */
    uint8_t lo = 0;
    while (lo + 2 < k && s[lo + 1]->rtc_ms <= rtc_ms) {
        lo++;
    }
    const tb_anchor_t *a = s[lo], *b = s[lo + 1];
    if (a->rtc_ms == b->rtc_ms) {
        *unix_ms = (uint64_t)at(a, rtc_ms);
        return TB_SYNCED;
    }
    int64_t dr = (int64_t)b->rtc_ms - a->rtc_ms;
    int64_t du = (int64_t)(b->unix_ms - a->unix_ms);
    int64_t x = (int64_t)rtc_ms - a->rtc_ms;
    *unix_ms = (uint64_t)((int64_t)a->unix_ms + x * du / dr);
    return TB_SYNCED;
}

uint8_t tb_state(const timebase_t *tb, uint32_t boot_id)
{
    for (uint8_t i = 0; i < tb->n; i++) {
        if (tb->a[i].boot_id == boot_id) {
            return TB_SYNCED;
        }
    }
    return TB_UNKNOWN;
}

static void put32(uint8_t *p, uint32_t v)
{
    for (int i = 0; i < 4; i++) {
        p[i] = (uint8_t)(v >> (8 * i));
    }
}

static uint32_t get32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

void tb_save(const timebase_t *tb, uint8_t out[TB_BLOB_SIZE])
{
    memset(out, 0, TB_BLOB_SIZE);
    out[0] = 'T';
    out[1] = 'B';
    out[2] = '1';
    out[3] = tb->n;
    for (uint8_t i = 0; i < tb->n; i++) {
        uint8_t *p = &out[4 + i * 16];
        put32(p, tb->a[i].boot_id);
        put32(p + 4, tb->a[i].rtc_ms);
        put32(p + 8, (uint32_t)tb->a[i].unix_ms);
        put32(p + 12, (uint32_t)(tb->a[i].unix_ms >> 32));
    }
    put32(&out[TB_BLOB_SIZE - 4], crc32_compute(out, TB_BLOB_SIZE - 4));
}

bool tb_load(timebase_t *tb, const uint8_t *in, size_t len)
{
    tb_init(tb);
    if (len != TB_BLOB_SIZE || in[0] != 'T' || in[1] != 'B' || in[2] != '1' ||
        in[3] > TB_MAX_ANCHORS ||
        get32(&in[TB_BLOB_SIZE - 4]) != crc32_compute(in, TB_BLOB_SIZE - 4)) {
        return false;
    }
    tb->n = in[3];
    for (uint8_t i = 0; i < tb->n; i++) {
        const uint8_t *p = &in[4 + i * 16];
        tb->a[i].boot_id = get32(p);
        tb->a[i].rtc_ms = get32(p + 4);
        tb->a[i].unix_ms = (uint64_t)get32(p + 8) | ((uint64_t)get32(p + 12) << 32);
    }
    return true;
}
