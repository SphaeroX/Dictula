#include "dlog.h"

#include <string.h>

#include "crc32.h"

/* Header-Offsets, siehe docs/flash-format.md */
#define O_MAGIC 0
#define O_VERSION 4
#define O_CODEC 5
#define O_HSIZE 6
#define O_SEQ 8
#define O_REC 12
#define O_CHUNK 16
#define O_NOTE_OFF 18 /* Version 2: rec_id - note_id, 0xFFFF = keine Notiz-Angabe */
#define O_BOOT 20
#define O_RTC 24
#define O_UNIX 28
#define O_TFLAGS 32
#define O_HCRC 36
#define O_CLOSED 40
#define O_NOTE_END 41
#define O_SYNCED 42
#define O_DISC 43
#define O_PBYTES 44
#define O_FRAMES 48
#define O_CCRC 52
#define O_ERASE_OK 63
#define HDR_WRITTEN 40u /* Bytes 0..39 beim Öffnen */
#define PAGES 16u

static uint32_t rd32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static uint16_t rd16(const uint8_t *p)
{
    return (uint16_t)(p[0] | (p[1] << 8));
}

static void wr32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
    p[2] = (uint8_t)(v >> 16);
    p[3] = (uint8_t)(v >> 24);
}

static void wr16(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
}

static uint32_t sec_addr(uint32_t s)
{
    return s * DLOG_SECTOR_SIZE;
}

static uint32_t page_cap(uint32_t p)
{
    return p == 0 ? DLOG_PAGE0_DATA : DLOG_PAGE_DATA;
}

static uint32_t page_data_addr(uint32_t s, uint32_t p)
{
    return sec_addr(s) + p * DLOG_PAGE_SIZE + (p == 0 ? DLOG_HDR_SIZE : 0u);
}

static int fread_(dlog_t *d, uint32_t a, void *b, size_t n)
{
    return d->flash.read(d->flash.ctx, a, b, n) == 0 ? DLOG_OK : DLOG_ERR_IO;
}

static int fprog(dlog_t *d, uint32_t a, const void *b, size_t n)
{
    return d->flash.program(d->flash.ctx, a, b, n) == 0 ? DLOG_OK : DLOG_ERR_IO;
}

static int set_marker(dlog_t *d, uint32_t s, uint32_t off)
{
    const uint8_t z = 0;
    return fprog(d, sec_addr(s) + off, &z, 1);
}

static uint32_t trailer_crc(uint32_t seq, uint32_t p, uint16_t fill, const uint8_t *data)
{
    uint8_t pre[7];
    wr32(pre, seq);
    pre[4] = (uint8_t)p;
    wr16(&pre[5], fill);
    uint32_t c = crc32_update(CRC32_INIT, pre, sizeof pre);
    return crc32_final(crc32_update(c, data, fill));
}

static uint32_t commit_crc(uint32_t seq, uint32_t bytes, uint32_t frames)
{
    uint8_t b[12];
    wr32(b, seq);
    wr32(&b[4], bytes);
    wr32(&b[8], frames);
    return crc32_compute(b, sizeof b);
}

/* Liest Page p eines Sektors, prüft den Trailer. Rückgabe fill (>0) oder 0 bei ungültig. */
static int read_page(dlog_t *d, uint32_t s, uint32_t seq, uint32_t p, uint8_t *data, uint16_t *fill)
{
    uint8_t raw[DLOG_PAGE_SIZE];
    uint32_t cap = page_cap(p);
    uint32_t a = page_data_addr(s, p);
    if (fread_(d, a, raw, cap + DLOG_TRAILER_SIZE) != DLOG_OK) {
        return DLOG_ERR_IO;
    }
    uint16_t f = rd16(&raw[cap]);
    *fill = 0;
    if (f == 0 || f > cap) {
        return DLOG_OK;
    }
    if (rd32(&raw[cap + 4]) != trailer_crc(seq, p, f, raw)) {
        return DLOG_OK;
    }
    memcpy(data, raw, f);
    *fill = f;
    return DLOG_OK;
}

/* Rekonstruiert Länge und Frames eines Chunks aus den Pages (nur vollständige Frames). */
static int scan_chunk(dlog_t *d, uint32_t s, uint32_t seq, uint32_t *bytes, uint32_t *frames)
{
    uint8_t data[DLOG_PAGE_SIZE];
    uint32_t pos = 0, good = 0, nframes = 0;
    uint32_t frame_end = 0; /* Stream-Position, an der der aktuelle Frame endet */
    uint8_t lenbuf[2];
    uint32_t lenhave = 0;
    bool in_payload = false;
    for (uint32_t p = 0; p < PAGES; p++) {
        uint16_t fill;
        int err = read_page(d, s, seq, p, data, &fill);
        if (err != DLOG_OK) {
            return err;
        }
        if (fill == 0) {
            break;
        }
        for (uint32_t i = 0; i < fill; i++, pos++) {
            if (!in_payload) {
                lenbuf[lenhave++] = data[i];
                if (lenhave == 2) {
                    uint16_t len = rd16(lenbuf);
                    lenhave = 0;
                    if (len == 0 || len > DLOG_MAX_FRAME) {
                        goto done;
                    }
                    frame_end = pos + 1 + len;
                    in_payload = true;
                }
            } else if (pos + 1 == frame_end) {
                in_payload = false;
                good = frame_end;
                nframes++;
            }
        }
        if (fill < page_cap(p)) {
            break;
        }
    }
done:
    *bytes = good;
    *frames = nframes;
    return DLOG_OK;
}

static bool all_ff(const uint8_t *b, size_t n)
{
    for (size_t i = 0; i < n; i++) {
        if (b[i] != 0xFF) {
            return false;
        }
    }
    return true;
}

static int mark_rec(dlog_t *d, uint32_t rec_id, uint32_t off, uint8_t new_state)
{
    bool found = false;
    for (uint32_t s = 0; s < d->flash.sectors; s++) {
        dlog_sector_t *e = &d->idx[s];
        if (e->state == DLOG_S_CLOSED && e->rec_id == rec_id) {
            int err = set_marker(d, s, off);
            if (err != DLOG_OK) {
                return err;
            }
            e->state = new_state & 0x7u;
            found = true;
        }
    }
    if (d->rd_rec == rec_id) {
        d->rd_rec = 0;
    }
    return found ? DLOG_OK : DLOG_ERR_NOT_FOUND;
}

int dlog_mount(dlog_t *d, const dlog_flash_t *flash, dlog_sector_t *idx)
{
    memset(d, 0, sizeof *d);
    d->flash = *flash;
    d->idx = idx;
    d->next_seq = 1;
    d->next_rec = 1;
    uint32_t max_seq = 0, max_seq_sec = 0;
    uint8_t h[DLOG_HDR_SIZE];

    for (uint32_t s = 0; s < flash->sectors; s++) {
        dlog_sector_t *e = &idx[s];
        memset(e, 0, sizeof *e);
        e->state = DLOG_S_DIRTY;
        if (fread_(d, sec_addr(s), h, sizeof h) != DLOG_OK) {
            return DLOG_ERR_IO;
        }
        if (all_ff(h, O_ERASE_OK)) {
            e->state = h[O_ERASE_OK] == 0x00 ? DLOG_S_ERASED : DLOG_S_DIRTY;
            continue;
        }
        if (rd32(&h[O_MAGIC]) != DLOG_MAGIC ||
            (h[O_VERSION] != 1u && h[O_VERSION] != DLOG_VERSION) ||
            rd32(&h[O_HCRC]) != crc32_compute(h, O_HCRC)) {
            continue; /* DIRTY: zerrissener Header oder Müll */
        }
        uint32_t seq = rd32(&h[O_SEQ]);
        e->rec_id = rd32(&h[O_REC]) & DLOG_MAX_REC_ID;
        e->chunk = rd16(&h[O_CHUNK]) & 0xFFFu;
        if (seq > max_seq) {
            max_seq = seq;
            max_seq_sec = s;
        }
        if (e->rec_id >= d->next_rec) {
            d->next_rec = e->rec_id + 1;
        }
        if (h[O_DISC] == 0x00) {
            e->state = DLOG_S_DISCARDED;
            continue;
        }
        if (h[O_SYNCED] == 0x00) {
            e->state = DLOG_S_SYNCED;
            continue;
        }
        uint32_t bytes = rd32(&h[O_PBYTES]), frames = rd32(&h[O_FRAMES]);
        bool commit_ok =
            bytes <= DLOG_SECTOR_DATA && rd32(&h[O_CCRC]) == commit_crc(seq, bytes, frames);
        if (!commit_ok) {
            int err = scan_chunk(d, s, seq, &bytes, &frames);
            if (err != DLOG_OK) {
                return err;
            }
            if (all_ff(&h[O_PBYTES], 12)) {
                uint8_t c[12];
                wr32(c, bytes);
                wr32(&c[4], frames);
                wr32(&c[8], commit_crc(seq, bytes, frames));
                if (fprog(d, sec_addr(s) + O_PBYTES, c, sizeof c) != DLOG_OK) {
                    return DLOG_ERR_IO;
                }
            }
        }
        if (frames == 0) {
            /* Leerer Chunk (z. B. Ausfall direkt nach dem Öffnen): nur wiederverwenden, nicht
             * markieren – ein discarded-Marker würde die ganze Aufnahme als erledigt gelten lassen.
             */
            e->state = DLOG_S_DIRTY;
            continue;
        }
        if (h[O_CLOSED] != 0x00 && set_marker(d, s, O_CLOSED) != DLOG_OK) {
            return DLOG_ERR_IO;
        }
        e->state = DLOG_S_CLOSED;
        e->bytes = bytes & 0xFFFu;
        e->frames = frames & 0x7FFu;
    }

    /* Teilweise markierte Aufnahmen vervollständigen: ein markierter Chunk erledigt die Aufnahme.
     */
    uint32_t last_done = 0;
    for (uint32_t s = 0; s < flash->sectors; s++) {
        dlog_sector_t *e = &idx[s];
        if ((e->state == DLOG_S_SYNCED || e->state == DLOG_S_DISCARDED) && e->rec_id != last_done) {
            last_done = e->rec_id;
            int err =
                mark_rec(d, e->rec_id, e->state == DLOG_S_SYNCED ? O_SYNCED : O_DISC, e->state);
            if (err != DLOG_OK && err != DLOG_ERR_NOT_FOUND) {
                return err;
            }
        }
    }

    d->next_seq = max_seq + 1;
    d->cursor = max_seq ? (max_seq_sec + 1) % flash->sectors : 0;
    return DLOG_OK;
}

void dlog_set_id_floor(dlog_t *d, uint32_t next_rec, uint32_t next_seq)
{
    if (next_rec > d->next_rec) {
        d->next_rec = next_rec;
    }
    if (next_seq > d->next_seq) {
        d->next_seq = next_seq;
    }
}

/* Löscht Sektor s, prüft ihn leer, setzt erase_ok. */
static int erase_sector(dlog_t *d, uint32_t s)
{
    for (int attempt = 0; attempt < 2; attempt++) {
        if (d->flash.erase(d->flash.ctx, sec_addr(s)) != 0) {
            return DLOG_ERR_IO;
        }
        bool blank = true;
        uint8_t buf[DLOG_PAGE_SIZE];
        for (uint32_t p = 0; p < PAGES && blank; p++) {
            if (fread_(d, sec_addr(s) + p * DLOG_PAGE_SIZE, buf, sizeof buf) != DLOG_OK) {
                return DLOG_ERR_IO;
            }
            blank = all_ff(buf, sizeof buf);
        }
        if (blank) {
            if (set_marker(d, s, O_ERASE_OK) != DLOG_OK) {
                return DLOG_ERR_IO;
            }
            memset(&d->idx[s], 0, sizeof d->idx[s]);
            d->idx[s].state = DLOG_S_ERASED;
            return DLOG_OK;
        }
    }
    d->idx[s].state = DLOG_S_BAD;
    return DLOG_OK;
}

static bool erasable(uint8_t st)
{
    return st == DLOG_S_DIRTY || st == DLOG_S_SYNCED || st == DLOG_S_DISCARDED;
}

int dlog_maintain(dlog_t *d, uint32_t max_erases)
{
    uint32_t n = 0;
    for (uint32_t i = 0; i < d->flash.sectors && n < max_erases; i++) {
        uint32_t s = (d->cursor + i) % d->flash.sectors;
        if (!erasable(d->idx[s].state)) {
            continue;
        }
        int err = erase_sector(d, s);
        if (err != DLOG_OK) {
            return err;
        }
        if (d->idx[s].state == DLOG_S_ERASED) {
            n++;
        }
    }
    return (int)n;
}

static int alloc_sector(dlog_t *d, uint32_t *out)
{
    uint32_t n = d->flash.sectors;
    for (uint32_t i = 0; i < n; i++) {
        uint32_t s = (d->cursor + i) % n;
        if (d->idx[s].state == DLOG_S_ERASED) {
            *out = s;
            return DLOG_OK;
        }
    }
    /* Pool leer: im Audiopfad löschen (bis 400 ms, Puffer der Pipeline muss das abdecken) */
    for (uint32_t i = 0; i < n; i++) {
        uint32_t s = (d->cursor + i) % n;
        if (erasable(d->idx[s].state)) {
            int err = erase_sector(d, s);
            if (err != DLOG_OK) {
                return err;
            }
            if (d->idx[s].state == DLOG_S_ERASED) {
                *out = s;
                return DLOG_OK;
            }
        }
    }
    return DLOG_ERR_FULL;
}

static int open_chunk(dlog_t *d, uint32_t rtc_ms)
{
    uint32_t s;
    int err = alloc_sector(d, &s);
    if (err != DLOG_OK) {
        return err;
    }
    uint8_t h[HDR_WRITTEN];
    memset(h, 0xFF, sizeof h);
    wr32(&h[O_MAGIC], DLOG_MAGIC);
    h[O_VERSION] = DLOG_VERSION;
    h[O_CODEC] = d->cur_meta.codec;
    wr16(&h[O_HSIZE], DLOG_HDR_SIZE);
    uint32_t seq = d->next_seq++;
    wr32(&h[O_SEQ], seq);
    wr32(&h[O_REC], d->cur_rec);
    wr16(&h[O_CHUNK], d->cur_chunk);
    uint32_t note = d->cur_meta.note_id;
    uint32_t off = (note == 0u || note > d->cur_rec) ? 0u : d->cur_rec - note;
    wr16(&h[O_NOTE_OFF], (uint16_t)(off >= DLOG_NOTE_OFF_NONE ? 0u : off));
    wr32(&h[O_BOOT], d->cur_meta.boot_id);
    wr32(&h[O_RTC], rtc_ms);
    wr32(&h[O_UNIX], d->cur_meta.unix_est);
    h[O_TFLAGS] = d->cur_meta.time_flags;
    wr32(&h[O_HCRC], crc32_compute(h, O_HCRC));
    d->cursor = (s + 1) % d->flash.sectors;
    d->idx[s] = (dlog_sector_t){.rec_id = d->cur_rec & DLOG_MAX_REC_ID,
                                .chunk = d->cur_chunk & 0xFFFu,
                                .state = DLOG_S_OPEN};
    d->cur_sector = s;
    d->cur_seq = seq;
    d->cur_bytes = 0;
    d->cur_frames = 0;
    d->page_idx = 0;
    d->page_fill = 0;
    d->chunk_valid = false;
    if (fprog(d, sec_addr(s), h, sizeof h) != DLOG_OK) {
        return DLOG_ERR_IO;
    }
    d->chunk_valid = true;
    return DLOG_OK;
}

static int flush_page(dlog_t *d)
{
    if (d->page_fill == 0) {
        return DLOG_OK;
    }
    uint32_t p = d->page_idx;
    uint32_t cap = page_cap(p);
    uint8_t out[DLOG_PAGE_SIZE];
    memset(out, 0xFF, sizeof out);
    memcpy(out, d->page, d->page_fill);
    wr16(&out[cap], (uint16_t)d->page_fill);
    wr32(&out[cap + 4], trailer_crc(d->cur_seq, p, (uint16_t)d->page_fill, d->page));
    int err = fprog(d, page_data_addr(d->cur_sector, p), out, cap + DLOG_TRAILER_SIZE);
    d->page_idx++;
    d->page_fill = 0;
    return err;
}

static int close_chunk(dlog_t *d)
{
    int err = flush_page(d);
    if (err != DLOG_OK) {
        return err;
    }
    uint32_t s = d->cur_sector;
    uint8_t c[12];
    wr32(c, d->cur_bytes);
    wr32(&c[4], d->cur_frames);
    wr32(&c[8], commit_crc(d->cur_seq, d->cur_bytes, d->cur_frames));
    if (fprog(d, sec_addr(s) + O_PBYTES, c, sizeof c) != DLOG_OK) {
        return DLOG_ERR_IO;
    }
    if (d->cur_frames == 0) {
        if (set_marker(d, s, O_DISC) != DLOG_OK) {
            return DLOG_ERR_IO;
        }
        d->idx[s].state = DLOG_S_DISCARDED;
    } else {
        if (set_marker(d, s, O_CLOSED) != DLOG_OK) {
            return DLOG_ERR_IO;
        }
        d->idx[s].state = DLOG_S_CLOSED;
        d->idx[s].bytes = d->cur_bytes & 0xFFFu;
        d->idx[s].frames = d->cur_frames & 0x7FFu;
    }
    d->chunk_valid = false;
    return DLOG_OK;
}

int dlog_rec_begin(dlog_t *d, const dlog_meta_t *meta, uint32_t *rec_id)
{
    if (d->rec_open) {
        return DLOG_ERR_STATE;
    }
    d->cur_meta = *meta;
    d->cur_rec = d->next_rec++ & DLOG_MAX_REC_ID;
    d->cur_chunk = 0;
    d->rec_open = true;
    *rec_id = d->cur_rec;
    int err = open_chunk(d, meta->rtc_ms);
    if (err != DLOG_OK) {
        d->rec_open = false;
    }
    return err;
}

int dlog_rec_append(dlog_t *d, const uint8_t *frame, uint16_t len, uint32_t rtc_ms)
{
    if (!d->rec_open) {
        return DLOG_ERR_STATE;
    }
    if (len == 0 || len > DLOG_MAX_FRAME) {
        return DLOG_ERR_ARG;
    }
    uint32_t need = 2u + len;
    if (!d->chunk_valid || d->cur_bytes + need > DLOG_SECTOR_DATA) {
        if (d->chunk_valid) {
            int err = close_chunk(d);
            if (err != DLOG_OK) {
                return err;
            }
            d->cur_chunk++;
        }
        int err = open_chunk(d, rtc_ms);
        if (err != DLOG_OK) {
            return err;
        }
    }
    uint8_t lb[2];
    wr16(lb, len);
    for (uint32_t i = 0; i < need; i++) {
        d->page[d->page_fill++] = i < 2 ? lb[i] : frame[i - 2];
        if (d->page_fill == page_cap(d->page_idx)) {
            int err = flush_page(d);
            if (err != DLOG_OK) {
                return err;
            }
        }
    }
    d->cur_bytes += need;
    d->cur_frames++;
    return DLOG_OK;
}

int dlog_rec_end(dlog_t *d)
{
    if (!d->rec_open) {
        return DLOG_ERR_STATE;
    }
    d->rec_open = false;
    if (!d->chunk_valid) {
        return DLOG_OK;
    }
    return close_chunk(d);
}

/* Aufnahme mit der kleinsten rec_id > after unter den nicht synchronisierten. */
int dlog_rec_next(dlog_t *d, uint32_t after, dlog_rec_info_t *info)
{
    uint32_t best = 0;
    for (uint32_t s = 0; s < d->flash.sectors; s++) {
        const dlog_sector_t *e = &d->idx[s];
        if (e->state == DLOG_S_CLOSED && e->rec_id > after && (best == 0 || e->rec_id < best)) {
            best = e->rec_id;
        }
    }
    if (best == 0) {
        return DLOG_ERR_NOT_FOUND;
    }
    return dlog_rec_find(d, best, info);
}

uint32_t dlog_rec_count(const dlog_t *d)
{
    uint32_t n = 0, after = 0;
    for (;;) {
        uint32_t best = 0;
        for (uint32_t s = 0; s < d->flash.sectors; s++) {
            const dlog_sector_t *e = &d->idx[s];
            if (e->state == DLOG_S_CLOSED && e->rec_id > after && (best == 0 || e->rec_id < best)) {
                best = e->rec_id;
            }
        }
        if (best == 0) {
            return n;
        }
        n++;
        after = best;
    }
}

int dlog_rec_get(dlog_t *d, uint32_t i, dlog_rec_info_t *info)
{
    uint32_t after = 0;
    for (uint32_t k = 0;; k++) {
        int err = dlog_rec_next(d, after, info);
        if (err != DLOG_OK || k == i) {
            return err;
        }
        after = info->rec_id;
    }
}

/* Sektor mit dem kleinsten vorhandenen chunk_idx der Aufnahme (UINT32_MAX = keine). */
static uint32_t first_sector(const dlog_t *d, uint32_t rec_id, dlog_rec_info_t *info)
{
    uint32_t first = UINT32_MAX;
    uint16_t first_chunk = 0xFFFF;
    for (uint32_t s = 0; s < d->flash.sectors; s++) {
        const dlog_sector_t *e = &d->idx[s];
        if (e->state == DLOG_S_CLOSED && e->rec_id == rec_id) {
            if (info) {
                info->chunks++;
                info->bytes += e->bytes;
                info->frames += e->frames;
            }
            if (e->chunk < first_chunk) {
                first_chunk = e->chunk;
                first = s;
            }
        }
    }
    return first;
}

int dlog_rec_find(dlog_t *d, uint32_t rec_id, dlog_rec_info_t *info)
{
    memset(info, 0, sizeof *info);
    uint32_t first = first_sector(d, rec_id, info);
    if (first == UINT32_MAX) {
        return DLOG_ERR_NOT_FOUND;
    }
    info->rec_id = rec_id;
    uint8_t h[O_NOTE_END + 1];
    if (fread_(d, sec_addr(first), h, sizeof h) != DLOG_OK) {
        return DLOG_ERR_IO;
    }
    info->meta.codec = h[O_CODEC];
    info->meta.time_flags = h[O_TFLAGS];
    info->meta.boot_id = rd32(&h[O_BOOT]);
    info->meta.rtc_ms = rd32(&h[O_RTC]);
    info->meta.unix_est = rd32(&h[O_UNIX]);
    uint16_t off = rd16(&h[O_NOTE_OFF]);
    if (h[O_VERSION] < 2u || off == DLOG_NOTE_OFF_NONE || off > rec_id) {
        info->note_id = rec_id; /* ältere Aufnahme: eigene, abgeschlossene Notiz */
        info->note_end = true;
    } else {
        info->note_id = rec_id - off;
        info->note_end = h[O_NOTE_END] == 0x00;
    }
    info->meta.note_id = info->note_id;
    return DLOG_OK;
}

int dlog_mark_note_end(dlog_t *d, uint32_t rec_id)
{
    uint32_t s = first_sector(d, rec_id, NULL);
    if (s == UINT32_MAX) {
        return DLOG_ERR_NOT_FOUND;
    }
    return set_marker(d, s, O_NOTE_END);
}

int dlog_close_dangling_notes(dlog_t *d)
{
    int closed = 0;
    uint32_t note = 0, last = 0, after = 0;
    bool ended = true;
    dlog_rec_info_t info;
    for (;;) {
        int err = dlog_rec_next(d, after, &info);
        bool more = err == DLOG_OK;
        if (err != DLOG_OK && err != DLOG_ERR_NOT_FOUND) {
            return err;
        }
        if (!more || info.note_id != note) {
            if (!ended) {
                err = dlog_mark_note_end(d, last);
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

/* Sektor des nächsten vorhandenen Chunks >= chunk der Aufnahme (Lücken werden übersprungen). */
static bool find_chunk(const dlog_t *d, uint32_t rec_id, uint32_t chunk, uint32_t *sec,
                       uint32_t *found_chunk)
{
    uint32_t best = UINT32_MAX;
    for (uint32_t s = 0; s < d->flash.sectors; s++) {
        const dlog_sector_t *e = &d->idx[s];
        if (e->state == DLOG_S_CLOSED && e->rec_id == rec_id && e->chunk >= chunk &&
            (best == UINT32_MAX || e->chunk < *found_chunk)) {
            best = s;
            *found_chunk = e->chunk;
        }
    }
    *sec = best;
    return best != UINT32_MAX;
}

int dlog_read(dlog_t *d, uint32_t rec_id, uint32_t offset, uint8_t *buf, uint32_t n, uint32_t *got)
{
    *got = 0;
    /* Lesecache: sequentielles Lesen setzt am zuletzt benutzten Chunk fort. */
    uint32_t chunk = 0, start = 0;
    if (d->rd_rec == rec_id && offset >= d->rd_start) {
        chunk = d->rd_chunk;
        start = d->rd_start;
    }
    while (n > 0) {
        uint32_t s, c;
        if (!find_chunk(d, rec_id, chunk, &s, &c)) {
            return *got || offset == start ? DLOG_OK : DLOG_ERR_NOT_FOUND;
        }
        uint32_t len = d->idx[s].bytes;
        if (offset >= start + len) {
            start += len;
            chunk = c + 1;
            continue;
        }
        d->rd_rec = rec_id;
        d->rd_chunk = c;
        d->rd_start = start;
        /* Header-Sequenz für die Trailer-CRC */
        uint8_t sb[4];
        if (fread_(d, sec_addr(s) + O_SEQ, sb, 4) != DLOG_OK) {
            return DLOG_ERR_IO;
        }
        uint32_t seq = rd32(sb);
        uint32_t o = offset - start;
        uint32_t p = 0, pstart = 0;
        while (o >= pstart + page_cap(p)) {
            pstart += page_cap(p);
            p++;
        }
        while (n > 0 && o < len) {
            uint8_t data[DLOG_PAGE_SIZE];
            uint16_t fill;
            int err = read_page(d, s, seq, p, data, &fill);
            if (err != DLOG_OK) {
                return err;
            }
            uint32_t avail = (len - pstart) < fill ? (len - pstart) : fill;
            if (fill == 0 || o - pstart >= avail) {
                return DLOG_ERR_CRC;
            }
            uint32_t k = avail - (o - pstart);
            if (k > n) {
                k = n;
            }
            memcpy(buf, &data[o - pstart], k);
            buf += k;
            n -= k;
            *got += k;
            o += k;
            offset += k;
            pstart += page_cap(p);
            p++;
        }
        if (o >= len) {
            start += len;
            chunk = c + 1;
        }
    }
    return DLOG_OK;
}

int dlog_mark_synced(dlog_t *d, uint32_t rec_id)
{
    return mark_rec(d, rec_id, O_SYNCED, DLOG_S_SYNCED);
}

int dlog_mark_discarded(dlog_t *d, uint32_t rec_id)
{
    return mark_rec(d, rec_id, O_DISC, DLOG_S_DISCARDED);
}

void dlog_stats(const dlog_t *d, dlog_stats_t *st)
{
    memset(st, 0, sizeof *st);
    st->total = d->flash.sectors;
    for (uint32_t s = 0; s < d->flash.sectors; s++) {
        switch (d->idx[s].state) {
        case DLOG_S_OPEN:
        case DLOG_S_CLOSED:
            st->used++;
            break;
        case DLOG_S_ERASED:
            st->erased++;
            break;
        case DLOG_S_BAD:
            st->bad++;
            break;
        default:
            st->free++;
            break;
        }
    }
}
