/* Aufnahme-Log auf SD-NAND, Flash-Format 3 (docs/flash-format.md). */
#include "sdlog.h"

#include <string.h>

#include "crc32.h"

/* ---------- Kodierung ---------- */

static void wr16(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
}

static void wr32(uint8_t *p, uint32_t v)
{
    wr16(p, v & 0xFFFFu);
    wr16(p + 2, v >> 16);
}

static uint16_t rd16(const uint8_t *p)
{
    return (uint16_t)(p[0] | p[1] << 8);
}

static uint32_t rd32(const uint8_t *p)
{
    return (uint32_t)rd16(p) | (uint32_t)rd16(p + 2) << 16;
}

void sdlog_put_header(uint8_t blk[SDLOG_BLOCK], const sdlog_hdr_t *h)
{
    memset(blk, 0, SDLOG_BLOCK);
    wr32(blk, SDLOG_HDR_MAGIC);
    blk[4] = SDLOG_VERSION;
    blk[5] = h->codec;
    wr16(blk + 6, 40);
    wr32(blk + 8, h->seg_seq);
    wr32(blk + 12, h->rec_id);
    wr16(blk + 16, h->chunk_idx);
    wr16(blk + 18, h->note_off);
    wr32(blk + 20, h->boot_id);
    wr32(blk + 24, h->rtc_ms);
    wr32(blk + 28, h->unix_est);
    blk[32] = h->time_flags;
    wr32(blk + 36, crc32_compute(blk, 36));
}

bool sdlog_get_header(const uint8_t blk[SDLOG_BLOCK], sdlog_hdr_t *h)
{
    if (rd32(blk) != SDLOG_HDR_MAGIC || blk[4] != SDLOG_VERSION ||
        rd32(blk + 36) != crc32_compute(blk, 36)) {
        return false;
    }
    h->codec = blk[5];
    h->seg_seq = rd32(blk + 8);
    h->rec_id = rd32(blk + 12);
    h->chunk_idx = rd16(blk + 16);
    h->note_off = rd16(blk + 18);
    h->boot_id = rd32(blk + 20);
    h->rtc_ms = rd32(blk + 24);
    h->unix_est = rd32(blk + 28);
    h->time_flags = blk[32];
    return true;
}

void sdlog_put_status(uint8_t blk[SDLOG_BLOCK], const sdlog_status_t *s)
{
    memset(blk, 0, SDLOG_BLOCK);
    wr32(blk, SDLOG_STATUS_MAGIC);
    wr32(blk + 4, s->seg_seq);
    wr32(blk + 8, s->counter);
    blk[12] = s->flags;
    wr32(blk + 16, s->payload_bytes);
    wr32(blk + 20, s->frame_count);
    wr32(blk + 24, crc32_compute(blk, 24));
}

bool sdlog_get_status(const uint8_t blk[SDLOG_BLOCK], sdlog_status_t *s)
{
    if (rd32(blk) != SDLOG_STATUS_MAGIC || rd32(blk + 24) != crc32_compute(blk, 24)) {
        return false;
    }
    s->seg_seq = rd32(blk + 4);
    s->counter = rd32(blk + 8);
    s->flags = blk[12];
    s->payload_bytes = rd32(blk + 16);
    s->frame_count = rd32(blk + 20);
    return true;
}

void sdlog_put_cp(uint8_t blk[SDLOG_BLOCK], const sdlog_cp_t *c)
{
    memset(blk, 0, SDLOG_BLOCK);
    wr32(blk, SDLOG_CP_MAGIC);
    blk[4] = SDLOG_VERSION;
    wr32(blk + 8, c->counter);
    wr32(blk + 12, c->tail_seq);
    wr32(blk + 16, c->next_seq);
    wr32(blk + 20, c->next_rec);
    wr32(blk + 24, c->nseg);
    wr32(blk + 28, crc32_compute(blk, 28));
}

bool sdlog_get_cp(const uint8_t blk[SDLOG_BLOCK], sdlog_cp_t *c)
{
    if (rd32(blk) != SDLOG_CP_MAGIC || blk[4] != SDLOG_VERSION ||
        rd32(blk + 28) != crc32_compute(blk, 28)) {
        return false;
    }
    c->counter = rd32(blk + 8);
    c->tail_seq = rd32(blk + 12);
    c->next_seq = rd32(blk + 16);
    c->next_rec = rd32(blk + 20);
    c->nseg = rd32(blk + 24);
    return true;
}

static uint32_t data_crc(const uint8_t *blk, uint32_t seq, uint16_t index, uint16_t fill)
{
    uint8_t k[8];
    wr32(k, seq);
    wr16(k + 4, index);
    wr16(k + 6, fill);
    uint32_t c = crc32_update(CRC32_INIT, k, sizeof k);
    return crc32_final(crc32_update(c, blk, fill));
}

void sdlog_seal_data(uint8_t blk[SDLOG_BLOCK], uint32_t seg_seq, uint16_t index, uint16_t fill)
{
    memset(blk + fill, 0, SDLOG_BLOCK_DATA - fill);
    wr16(blk + SDLOG_BLOCK_DATA, fill);
    wr16(blk + SDLOG_BLOCK_DATA + 2, index);
    wr32(blk + SDLOG_BLOCK_DATA + 4, data_crc(blk, seg_seq, index, fill));
}

bool sdlog_check_data(const uint8_t blk[SDLOG_BLOCK], uint32_t seg_seq, uint16_t index,
                      uint16_t *fill)
{
    uint16_t f = rd16(blk + SDLOG_BLOCK_DATA);
    if (f == 0 || f > SDLOG_BLOCK_DATA || rd16(blk + SDLOG_BLOCK_DATA + 2) != index ||
        rd32(blk + SDLOG_BLOCK_DATA + 4) != data_crc(blk, seg_seq, index, f)) {
        return false;
    }
    *fill = f;
    return true;
}

/* ---------- Gerät ---------- */

static uint32_t seg_lba(const sdlog_t *d, uint32_t seq)
{
    return SDLOG_RING_BASE + (seq % d->nseg) * SDLOG_SEG_BLOCKS;
}

static int dev_read(sdlog_t *d, uint32_t lba, void *buf, uint32_t n)
{
    return d->dev.read(d->dev.ctx, lba, buf, n) == 0 ? DLOG_OK : DLOG_ERR_IO;
}

static int dev_write(sdlog_t *d, uint32_t lba, const void *buf, uint32_t n)
{
    return d->dev.write(d->dev.ctx, lba, buf, n) == 0 ? DLOG_OK : DLOG_ERR_IO;
}

/* Kopf und Status eines Segments (ein Lesebefehl). hdr_ok: Kopf gültig und seg_seq == seq. */
static int read_seg(sdlog_t *d, uint32_t seq, sdlog_hdr_t *h, bool *hdr_ok, sdlog_status_t *st,
                    bool *st_ok)
{
    int err = dev_read(d, seg_lba(d, seq), d->blk, 3);
    if (err != DLOG_OK) {
        return err;
    }
    *hdr_ok = sdlog_get_header(d->blk, h) && h->seg_seq == seq;
    *st_ok = false;
    for (uint32_t k = 1; k <= 2; k++) {
        sdlog_status_t s;
        if (sdlog_get_status(d->blk + k * SDLOG_BLOCK, &s) && s.seg_seq == seq &&
            (!*st_ok || s.counter > st->counter)) {
            *st = s;
            *st_ok = true;
        }
    }
    return DLOG_OK;
}

static int write_status(sdlog_t *d, const sdlog_status_t *st)
{
    sdlog_put_status(d->blk, st);
    return dev_write(d, seg_lba(d, st->seg_seq) + 1u + ((st->counter - 1u) & 1u), d->blk, 1);
}

static int write_cp(sdlog_t *d)
{
    sdlog_cp_t c = {.counter = ++d->cp_counter,
                    .tail_seq = d->tail_seq,
                    .next_seq = d->next_seq,
                    .next_rec = d->next_rec,
                    .nseg = d->nseg};
    sdlog_put_cp(d->blk, &c);
    int err = dev_write(d, c.counter & 1u, d->blk, 1);
    if (err == DLOG_OK) {
        d->cp_tail = c.tail_seq;
    }
    return err;
}

/* ---------- Index ---------- */

static bool rec_done(const sdlog_rec_t *r)
{
    return (r->flags & (SDLOG_F_SYNCED | SDLOG_F_DISCARDED)) != 0 ||
           ((r->flags & SDLOG_F_CLOSED) && r->bytes == 0);
}

static bool rec_listed(const sdlog_rec_t *r)
{
    return (r->flags & SDLOG_F_CLOSED) && !rec_done(r);
}

static sdlog_rec_t *find_rec(sdlog_t *d, uint32_t rec_id)
{
    for (uint32_t i = 0; i < d->nrecs; i++) {
        if (d->recs[i].rec_id == rec_id) {
            return &d->recs[i];
        }
    }
    return NULL;
}

/* Ringende hinter erledigte Aufnahmen schieben und deren Index-Zeilen entfernen. */
static void advance_tail(sdlog_t *d)
{
    uint32_t k = 0;
    while (k < d->nrecs && rec_done(&d->recs[k])) {
        k++;
    }
    d->tail_seq = k < d->nrecs ? d->recs[k].first_seq : d->next_seq;
    if (k > 0) {
        memmove(d->recs, d->recs + k, (d->nrecs - k) * sizeof *d->recs);
        d->nrecs -= k;
    }
}

/* ---------- Start ---------- */

/* Durchlaufnummer des Segments an Position pos: 1 = gültig, 0 = ungültig, <0 = Fehler. */
static int seg_pass(sdlog_t *d, uint32_t pos, uint32_t *pass)
{
    int err = dev_read(d, SDLOG_RING_BASE + pos * SDLOG_SEG_BLOCKS, d->blk, 1);
    if (err != DLOG_OK) {
        return err;
    }
    sdlog_hdr_t h;
    if (!sdlog_get_header(d->blk, &h) || h.seg_seq % d->nseg != pos) {
        return 0;
    }
    *pass = h.seg_seq / d->nseg;
    return 1;
}

/* Ohne Checkpoint: jüngstes Segment per Binärsuche. 1 = gefunden, 0 = leer, <0 = Fehler. */
static int find_head(sdlog_t *d, uint32_t *head)
{
    uint32_t p0, pl;
    int v = seg_pass(d, 0, &p0);
    if (v < 0) {
        return v;
    }
    if (v == 0) {
        v = seg_pass(d, d->nseg - 1, &pl);
        if (v == 1) {
            *head = pl * d->nseg + d->nseg - 1;
        }
        return v;
    }
    uint32_t lo = 0, hi = d->nseg;
    while (hi - lo > 1) {
        uint32_t mid = lo + (hi - lo) / 2, pm;
        v = seg_pass(d, mid, &pm);
        if (v < 0) {
            return v;
        }
        if (v == 1 && pm == p0) {
            lo = mid;
        } else {
            hi = mid;
        }
    }
    *head = p0 * d->nseg + lo;
    return 1;
}

/* Segment ohne gültigen Status: Datenblöcke lesen, vollständige Frames zählen, Status schreiben.
 */
static int recover_seg(sdlog_t *d, uint32_t seq, sdlog_status_t *st)
{
    uint32_t pos = 0, complete = 0, frames = 0, need = 0, hdr = 0;
    uint8_t lenlo = 0;
    bool stop = false;
    for (uint32_t b0 = 0; b0 < SDLOG_DATA_BLOCKS && !stop; b0 += SDLOG_BATCH) {
        uint32_t nb = SDLOG_DATA_BLOCKS - b0 < SDLOG_BATCH ? SDLOG_DATA_BLOCKS - b0 : SDLOG_BATCH;
        int err = dev_read(d, seg_lba(d, seq) + SDLOG_DATA_BLOCK0 + b0, d->batch, nb);
        if (err != DLOG_OK) {
            return err;
        }
        for (uint32_t i = 0; i < nb && !stop; i++) {
            const uint8_t *blk = d->batch + i * SDLOG_BLOCK;
            uint16_t fill;
            if (!sdlog_check_data(blk, seq, (uint16_t)(b0 + i), &fill)) {
                stop = true;
                break;
            }
            for (uint32_t k = 0; k < fill && !stop; k++, pos++) {
                if (need > 0) {
                    if (--need == 0) {
                        frames++;
                        complete = pos + 1u;
                    }
                } else if (hdr == 0) {
                    lenlo = blk[k];
                    hdr = 1;
                } else {
                    uint32_t len = (uint32_t)lenlo | (uint32_t)blk[k] << 8;
                    hdr = 0;
                    if (len == 0 || len > DLOG_MAX_FRAME) {
                        stop = true;
                    }
                    need = len;
                }
            }
            if (fill < SDLOG_BLOCK_DATA) {
                stop = true;
            }
        }
    }
    *st = (sdlog_status_t){.seg_seq = seq,
                           .counter = 1,
                           .flags = SDLOG_F_CLOSED,
                           .payload_bytes = complete,
                           .frame_count = frames};
    return write_status(d, st);
}

static int index_seg(sdlog_t *d, uint32_t seq, const sdlog_hdr_t *h, const sdlog_status_t *st)
{
    sdlog_rec_t *r = d->nrecs ? &d->recs[d->nrecs - 1] : NULL;
    if (r == NULL || r->rec_id != h->rec_id) {
        if (d->nrecs == d->max_recs) {
            return DLOG_ERR_FULL;
        }
        r = &d->recs[d->nrecs++];
        memset(r, 0, sizeof *r);
        r->rec_id = h->rec_id;
        r->first_seq = seq;
        r->note_off = h->note_off;
    }
    r->last_seq = seq;
    r->chunks++;
    r->bytes += st->payload_bytes;
    r->frames += st->frame_count;
    r->flags |= (uint8_t)(st->flags | SDLOG_F_CLOSED);
    return DLOG_OK;
}

int sdlog_mount(sdlog_t *d, const sdlog_dev_t *dev, sdlog_rec_t *recs, uint32_t max_recs)
{
    memset(d, 0, sizeof *d);
    d->dev = *dev;
    d->recs = recs;
    d->max_recs = max_recs;
    if (dev->blocks < SDLOG_RING_BASE + 2u * SDLOG_SEG_BLOCKS || max_recs == 0) {
        return DLOG_ERR_ARG;
    }
    d->nseg = (dev->blocks - SDLOG_RING_BASE) / SDLOG_SEG_BLOCKS;
    d->next_rec = 1;

    int err = dev_read(d, 0, d->blk, 2);
    if (err != DLOG_OK) {
        return err;
    }
    sdlog_cp_t cp = {0};
    bool have_cp = false;
    for (uint32_t k = 0; k < 2; k++) {
        sdlog_cp_t c;
        if (sdlog_get_cp(d->blk + k * SDLOG_BLOCK, &c) && c.nseg == d->nseg &&
            (!have_cp || c.counter > cp.counter)) {
            cp = c;
            have_cp = true;
        }
    }
    uint32_t start = 0, known_end = 0;
    bool changed = false;
    if (have_cp) {
        start = cp.tail_seq;
        known_end = cp.next_seq;
        d->next_rec = cp.next_rec > 1u ? cp.next_rec : 1u;
        d->cp_counter = cp.counter;
        d->cp_tail = cp.tail_seq;
    } else {
        uint32_t head = 0;
        int v = find_head(d, &head);
        if (v < 0) {
            return v;
        }
        if (v == 1) {
            known_end = head + 1u;
            start = known_end > d->nseg ? known_end - d->nseg : 0u;
            changed = true;
        }
    }

    uint32_t end = known_end;
    for (uint32_t s = start; s - start < d->nseg; s++) {
        sdlog_hdr_t h;
        sdlog_status_t st;
        bool hok, sok;
        err = read_seg(d, s, &h, &hok, &st, &sok);
        if (err != DLOG_OK) {
            return err;
        }
        if (!hok) {
            if (s >= known_end) {
                break;
            }
            continue; /* beschädigtes Segment im Ring */
        }
        if (!sok) {
            err = recover_seg(d, s, &st);
            if (err != DLOG_OK) {
                return err;
            }
            changed = true;
        }
        if (index_seg(d, s, &h, &st) != DLOG_OK) {
            d->index_full = true; /* Rest beim nächsten Start; bis dahin nichts schreiben */
            break;
        }
        if (h.rec_id >= d->next_rec) {
            d->next_rec = h.rec_id + 1u;
        }
        if (s + 1u > end) {
            end = s + 1u;
        }
    }
    d->next_seq = end;
    uint32_t old_tail = d->tail_seq = start;
    advance_tail(d);
    if (d->index_full) {
        return DLOG_OK;
    }
    if (changed || (have_cp && (cp.next_seq != d->next_seq || old_tail != d->tail_seq ||
                                cp.next_rec != d->next_rec))) {
        return write_cp(d);
    }
    return DLOG_OK;
}

void sdlog_set_id_floor(sdlog_t *d, uint32_t next_rec, uint32_t next_seq)
{
    (void)next_seq;
    if (next_rec > d->next_rec) {
        d->next_rec = next_rec;
    }
}

/* ---------- Schreiben ---------- */

static bool ring_has_room(const sdlog_t *d)
{
    return d->next_seq - d->tail_seq < d->nseg;
}

static int flush_batch(sdlog_t *d)
{
    if (d->batch_n == 0) {
        return DLOG_OK;
    }
    uint32_t first = d->blk_next - d->batch_n;
    int err =
        dev_write(d, seg_lba(d, d->cur_seq) + SDLOG_DATA_BLOCK0 + first, d->batch, d->batch_n);
    d->batch_n = 0;
    return err;
}

/* Angefangenen Block versiegeln und in den Schub übernehmen. */
static int seal_block(sdlog_t *d)
{
    sdlog_seal_data(d->batch + d->batch_n * SDLOG_BLOCK, d->cur_seq, (uint16_t)d->blk_next,
                    (uint16_t)d->blk_fill);
    d->batch_n++;
    d->blk_next++;
    d->blk_fill = 0;
    return d->batch_n == SDLOG_BATCH ? flush_batch(d) : DLOG_OK;
}

static int open_seg(sdlog_t *d, uint32_t rtc_ms)
{
    if (!ring_has_room(d)) {
        advance_tail(d);
        if (!ring_has_room(d)) {
            return DLOG_ERR_FULL;
        }
    }
    if (d->cur_chunk == 0 && d->nrecs == d->max_recs) {
        advance_tail(d);
        if (d->nrecs == d->max_recs) {
            return DLOG_ERR_FULL;
        }
    }
    /* Der Start liest ab tail_seq des Checkpoints: nie ein Segment überschreiben, das er noch
     * erwartet (Checkpoint nach einer Markierung nicht geschrieben). */
    if (d->next_seq - d->cp_tail >= d->nseg) {
        int err = write_cp(d);
        if (err != DLOG_OK) {
            return err;
        }
    }
    uint32_t note_id = d->cur_meta.note_id;
    uint32_t off = note_id != 0 && note_id <= d->cur_rec ? d->cur_rec - note_id : 0u;
    sdlog_hdr_t h = {.codec = d->cur_meta.codec,
                     .seg_seq = d->next_seq,
                     .rec_id = d->cur_rec,
                     .chunk_idx = d->cur_chunk,
                     .note_off = (uint16_t)(off < 0xFFFFu ? off : 0u),
                     .boot_id = d->cur_meta.boot_id,
                     .rtc_ms = d->cur_chunk == 0 ? d->cur_meta.rtc_ms : rtc_ms,
                     .unix_est = d->cur_meta.unix_est,
                     .time_flags = d->cur_meta.time_flags};
    sdlog_put_header(d->blk, &h);
    int err = dev_write(d, seg_lba(d, d->next_seq), d->blk, 1);
    if (err != DLOG_OK) {
        return err;
    }
    d->cur_seq = d->next_seq++;
    d->seg_open = true;
    d->cur_bytes = 0;
    d->cur_frames = 0;
    d->blk_next = 0;
    d->batch_n = 0;
    d->blk_fill = 0;
    if (d->cur_chunk == 0) {
        sdlog_rec_t *r = &d->recs[d->nrecs++];
        memset(r, 0, sizeof *r);
        r->rec_id = d->cur_rec;
        r->first_seq = d->cur_seq;
        r->note_off = h.note_off;
    }
    sdlog_rec_t *r = &d->recs[d->nrecs - 1];
    r->last_seq = d->cur_seq;
    r->chunks++;
    return DLOG_OK;
}

static int close_seg(sdlog_t *d)
{
    int err = d->blk_fill > 0 ? seal_block(d) : DLOG_OK;
    if (err == DLOG_OK) {
        err = flush_batch(d);
    }
    d->seg_open = false;
    if (err != DLOG_OK) {
        return err;
    }
    sdlog_status_t st = {.seg_seq = d->cur_seq,
                         .counter = 1,
                         .flags = SDLOG_F_CLOSED,
                         .payload_bytes = d->cur_bytes,
                         .frame_count = d->cur_frames};
    err = write_status(d, &st);
    if (err != DLOG_OK) {
        return err;
    }
    sdlog_rec_t *r = &d->recs[d->nrecs - 1];
    r->bytes += d->cur_bytes;
    r->frames += d->cur_frames;
    return DLOG_OK;
}

int sdlog_rec_begin(sdlog_t *d, const dlog_meta_t *meta, uint32_t *rec_id)
{
    if (d->rec_open) {
        return DLOG_ERR_STATE;
    }
    if (d->index_full) {
        return DLOG_ERR_FULL;
    }
    advance_tail(d);
    if (!ring_has_room(d) || d->nrecs == d->max_recs) {
        return DLOG_ERR_FULL;
    }
    d->cur_meta = *meta;
    d->cur_rec = d->next_rec++;
    d->cur_chunk = 0;
    d->rec_open = true;
    d->seg_open = false;
    *rec_id = d->cur_rec;
    return DLOG_OK;
}

static int put_bytes(sdlog_t *d, const uint8_t *src, uint32_t n)
{
    while (n > 0) {
        uint32_t room = SDLOG_BLOCK_DATA - d->blk_fill;
        uint32_t k = n < room ? n : room;
        memcpy(d->batch + d->batch_n * SDLOG_BLOCK + d->blk_fill, src, k);
        d->blk_fill += k;
        src += k;
        n -= k;
        if (d->blk_fill == SDLOG_BLOCK_DATA) {
            int err = seal_block(d);
            if (err != DLOG_OK) {
                return err;
            }
        }
    }
    return DLOG_OK;
}

int sdlog_rec_append(sdlog_t *d, const uint8_t *frame, uint16_t len, uint32_t rtc_ms)
{
    if (!d->rec_open) {
        return DLOG_ERR_STATE;
    }
    if (len == 0 || len > DLOG_MAX_FRAME) {
        return DLOG_ERR_ARG;
    }
    uint32_t need = 2u + len;
    if (!d->seg_open || d->cur_bytes + need > SDLOG_SEG_DATA) {
        if (d->seg_open) {
            int err = close_seg(d);
            if (err != DLOG_OK) {
                return err;
            }
            d->cur_chunk++;
        }
        int err = open_seg(d, rtc_ms);
        if (err != DLOG_OK) {
            return err;
        }
    }
    uint8_t lb[2];
    wr16(lb, len);
    int err = put_bytes(d, lb, 2);
    if (err == DLOG_OK) {
        err = put_bytes(d, frame, len);
    }
    if (err != DLOG_OK) {
        return err;
    }
    d->cur_bytes += need;
    d->cur_frames++;
    return DLOG_OK;
}

int sdlog_rec_end(sdlog_t *d)
{
    if (!d->rec_open) {
        return DLOG_ERR_STATE;
    }
    d->rec_open = false;
    if (d->nrecs > 0 && d->recs[d->nrecs - 1].rec_id == d->cur_rec) {
        int err = d->seg_open ? close_seg(d) : DLOG_OK;
        d->recs[d->nrecs - 1].flags |= SDLOG_F_CLOSED;
        if (err != DLOG_OK) {
            return err;
        }
        return write_cp(d);
    }
    return DLOG_OK; /* leere Aufnahme: nichts geschrieben */
}

/* ---------- Lesen ---------- */

uint32_t sdlog_rec_count(const sdlog_t *d)
{
    uint32_t n = 0;
    for (uint32_t i = 0; i < d->nrecs; i++) {
        n += rec_listed(&d->recs[i]) ? 1u : 0u;
    }
    return n;
}

int sdlog_rec_find(sdlog_t *d, uint32_t rec_id, dlog_rec_info_t *info)
{
    memset(info, 0, sizeof *info);
    sdlog_rec_t *r = find_rec(d, rec_id);
    if (r == NULL || !rec_listed(r)) {
        return DLOG_ERR_NOT_FOUND;
    }
    int err = dev_read(d, seg_lba(d, r->first_seq), d->blk, 1);
    if (err != DLOG_OK) {
        return err;
    }
    sdlog_hdr_t h;
    if (!sdlog_get_header(d->blk, &h) || h.seg_seq != r->first_seq) {
        return DLOG_ERR_CRC;
    }
    info->rec_id = rec_id;
    info->bytes = r->bytes;
    info->frames = r->frames;
    info->chunks = r->chunks;
    info->meta.codec = h.codec;
    info->meta.time_flags = h.time_flags;
    info->meta.boot_id = h.boot_id;
    info->meta.rtc_ms = h.rtc_ms;
    info->meta.unix_est = h.unix_est;
    info->note_id = r->note_off <= rec_id ? rec_id - r->note_off : rec_id;
    info->note_end = (r->flags & SDLOG_F_NOTE_END) != 0;
    info->meta.note_id = info->note_id;
    return DLOG_OK;
}

int sdlog_rec_next(sdlog_t *d, uint32_t after, dlog_rec_info_t *info)
{
    for (uint32_t i = 0; i < d->nrecs; i++) {
        if (d->recs[i].rec_id > after && rec_listed(&d->recs[i])) {
            return sdlog_rec_find(d, d->recs[i].rec_id, info);
        }
    }
    return DLOG_ERR_NOT_FOUND;
}

/* Länge des Frame-Stroms im Segment seq der Aufnahme (0 = Segment fehlt). */
static int seg_len(sdlog_t *d, uint32_t seq, uint32_t rec_id, uint32_t *len)
{
    sdlog_hdr_t h;
    sdlog_status_t st;
    bool hok, sok;
    int err = read_seg(d, seq, &h, &hok, &st, &sok);
    if (err != DLOG_OK) {
        return err;
    }
    *len = hok && sok && h.rec_id == rec_id ? st.payload_bytes : 0u;
    return DLOG_OK;
}

int sdlog_read(sdlog_t *d, uint32_t rec_id, uint32_t offset, uint8_t *buf, uint32_t n,
               uint32_t *got)
{
    *got = 0;
    sdlog_rec_t *r = find_rec(d, rec_id);
    if (r == NULL || !rec_listed(r)) {
        return DLOG_ERR_NOT_FOUND;
    }
    uint32_t seq, start, len;
    if (d->rd_rec == rec_id && offset >= d->rd_start && d->rd_seq >= r->first_seq &&
        d->rd_seq <= r->last_seq) {
        seq = d->rd_seq;
        start = d->rd_start;
        len = d->rd_len;
    } else {
        seq = r->first_seq;
        start = 0;
        int err = seg_len(d, seq, rec_id, &len);
        if (err != DLOG_OK) {
            return err;
        }
    }
    while (n > 0) {
        if (offset >= start + len) {
            if (seq == r->last_seq) {
                break;
            }
            start += len;
            seq++;
            int err = seg_len(d, seq, rec_id, &len);
            if (err != DLOG_OK) {
                return err;
            }
            continue;
        }
        uint32_t o = offset - start;
        uint32_t bi = o / SDLOG_BLOCK_DATA, bo = o % SDLOG_BLOCK_DATA;
        int err = dev_read(d, seg_lba(d, seq) + SDLOG_DATA_BLOCK0 + bi, d->blk, 1);
        if (err != DLOG_OK) {
            return err;
        }
        uint16_t fill;
        if (!sdlog_check_data(d->blk, seq, (uint16_t)bi, &fill) || fill <= bo) {
            return DLOG_ERR_CRC;
        }
        uint32_t take = fill - bo;
        if (take > n) {
            take = n;
        }
        if (take > start + len - offset) {
            take = start + len - offset;
        }
        memcpy(buf, d->blk + bo, take);
        buf += take;
        offset += take;
        n -= take;
        *got += take;
        d->rd_rec = rec_id;
        d->rd_seq = seq;
        d->rd_start = start;
        d->rd_len = len;
    }
    if (*got == 0 && offset != r->bytes) {
        return DLOG_ERR_NOT_FOUND;
    }
    return DLOG_OK;
}

/* ---------- Markieren ---------- */

static int mark(sdlog_t *d, uint32_t rec_id, uint8_t flag)
{
    sdlog_rec_t *r = find_rec(d, rec_id);
    if (r == NULL || !rec_listed(r)) {
        return DLOG_ERR_NOT_FOUND;
    }
    sdlog_hdr_t h;
    sdlog_status_t st;
    bool hok, sok;
    int err = read_seg(d, r->first_seq, &h, &hok, &st, &sok);
    if (err != DLOG_OK) {
        return err;
    }
    if (!hok || !sok) {
        return DLOG_ERR_CRC;
    }
    st.flags |= flag;
    st.counter++;
    err = write_status(d, &st);
    if (err != DLOG_OK) {
        return err;
    }
    r->flags |= flag;
    if (flag & (SDLOG_F_SYNCED | SDLOG_F_DISCARDED)) {
        if (d->rd_rec == rec_id) {
            d->rd_rec = 0;
        }
        advance_tail(d);
        return write_cp(d);
    }
    return DLOG_OK;
}

int sdlog_mark_synced(sdlog_t *d, uint32_t rec_id)
{
    return mark(d, rec_id, SDLOG_F_SYNCED);
}

int sdlog_mark_discarded(sdlog_t *d, uint32_t rec_id)
{
    return mark(d, rec_id, SDLOG_F_DISCARDED);
}

int sdlog_mark_note_end(sdlog_t *d, uint32_t rec_id)
{
    return mark(d, rec_id, SDLOG_F_NOTE_END);
}

int sdlog_close_dangling_notes(sdlog_t *d)
{
    int closed = 0;
    uint32_t note = 0, last = 0, after = 0;
    bool ended = true;
    dlog_rec_info_t info;
    for (;;) {
        int err = sdlog_rec_next(d, after, &info);
        bool more = err == DLOG_OK;
        if (err != DLOG_OK && err != DLOG_ERR_NOT_FOUND) {
            return err;
        }
        if (!more || info.note_id != note) {
            if (!ended) {
                err = sdlog_mark_note_end(d, last);
                if (err != DLOG_OK) {
                    return err;
                }
                closed++;
            }
            if (!more) {
                return closed;
            }
            note = info.note_id;
            ended = false;
        }
        ended = ended || info.note_end;
        last = info.rec_id;
        after = info.rec_id;
    }
}

int sdlog_maintain(sdlog_t *d, uint32_t max_erases)
{
    (void)d;
    (void)max_erases;
    return 0;
}

void sdlog_stats(const sdlog_t *d, dlog_stats_t *st)
{
    st->total = d->nseg;
    st->used = d->next_seq - d->tail_seq;
    st->erased = d->nseg - st->used;
    st->free = 0;
    st->bad = 0;
}
