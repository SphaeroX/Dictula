#include "proto.h"

#include <string.h>

#include "crc32.h"

static void put16(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
}

static void put32(uint8_t *p, uint32_t v)
{
    put16(p, (uint16_t)v);
    put16(p + 2, (uint16_t)(v >> 16));
}

static uint16_t get16(const uint8_t *p)
{
    return (uint16_t)(p[0] | (p[1] << 8));
}

static uint32_t get32(const uint8_t *p)
{
    return (uint32_t)get16(p) | ((uint32_t)get16(p + 2) << 16);
}

/* ---------- Rahmen ---------- */

void proto_parser_init(proto_parser_t *p, proto_frame_cb cb, void *ctx)
{
    p->n = 0;
    p->rejected = 0;
    p->cb = cb;
    p->ctx = ctx;
}

/* Verwirft das erste Byte und springt zum nächsten möglichen Rahmenanfang. */
static void drop_one(proto_parser_t *p)
{
    size_t k = 1;
    while (k < p->n && p->buf[k] != PROTO_MAGIC0) {
        k++;
    }
    memmove(p->buf, p->buf + k, p->n - k);
    p->n -= k;
}

static void process(proto_parser_t *p)
{
    for (;;) {
        if (p->n == 0) {
            return;
        }
        if (p->buf[0] != PROTO_MAGIC0 || (p->n >= 2 && p->buf[1] != PROTO_MAGIC1)) {
            drop_one(p);
            continue;
        }
        if (p->n < 8) {
            return;
        }
        uint16_t len = get16(&p->buf[6]);
        if (p->buf[2] != PROTO_VERSION || len > PROTO_MAX_PAYLOAD) {
            p->rejected++;
            drop_one(p);
            continue;
        }
        size_t total = PROTO_OVERHEAD + len;
        if (p->n < total) {
            return;
        }
        if (get32(&p->buf[8 + len]) != crc32_compute(&p->buf[2], 6u + len)) {
            p->rejected++;
            drop_one(p);
            continue;
        }
        proto_frame_t f = {p->buf[3], get16(&p->buf[4]), len, &p->buf[8]};
        if (p->cb) {
            p->cb(p->ctx, &f);
        }
        memmove(p->buf, p->buf + total, p->n - total);
        p->n -= total;
    }
}

bool proto_parser_feed(proto_parser_t *p, uint8_t b)
{
    if (p->n == 0 && b != PROTO_MAGIC0) {
        return false;
    }
    p->buf[p->n++] = b;
    process(p);
    return true;
}

size_t proto_encode(uint8_t *out, size_t cap, uint8_t type, uint16_t seq, const uint8_t *payload,
                    uint16_t len)
{
    size_t total = PROTO_OVERHEAD + (size_t)len;
    if (len > PROTO_MAX_PAYLOAD || total > cap) {
        return 0;
    }
    out[0] = PROTO_MAGIC0;
    out[1] = PROTO_MAGIC1;
    out[2] = PROTO_VERSION;
    out[3] = type;
    put16(&out[4], seq);
    put16(&out[6], len);
    if (len && payload != &out[8]) {
        memmove(&out[8], payload, len);
    }
    put32(&out[8 + len], crc32_compute(&out[2], 6u + len));
    return total;
}

/* ---------- Payloads ---------- */

void proto_put_list_entry(uint8_t *o, const proto_list_entry_t *e)
{
    put32(o, e->rec_id);
    put32(o + 4, e->bytes);
    put32(o + 8, e->frames);
    put32(o + 12, e->boot_id);
    put32(o + 16, e->rtc_ms);
    put32(o + 20, e->unix_s);
    o[24] = e->codec;
    o[25] = e->time_flags;
    put16(o + 26, e->preskip);
    put16(o + 28, e->chunks);
    put16(o + 30, e->note_off);
}

void proto_get_list_entry(const uint8_t *i, proto_list_entry_t *e)
{
    memset(e, 0, sizeof *e);
    e->rec_id = get32(i);
    e->bytes = get32(i + 4);
    e->frames = get32(i + 8);
    e->boot_id = get32(i + 12);
    e->rtc_ms = get32(i + 16);
    e->unix_s = get32(i + 20);
    e->codec = i[24];
    e->time_flags = i[25];
    e->preskip = get16(i + 26);
    e->chunks = get16(i + 28);
    e->note_off = get16(i + 30);
}

static uint8_t s_hw = PROTO_HW_V1;

void proto_set_hardware(uint8_t hw)
{
    s_hw = hw;
}

size_t proto_put_hello(uint8_t *o, const proto_hello_t *h)
{
    o[0] = h->proto;
    put32(o + 1, h->fw);
    put32(o + 5, h->boot_id);
    put32(o + 9, h->rtc_ms);
    o[13] = h->time_state;
    o[14] = h->codec;
    put16(o + 15, h->max_payload);
    o[17] = s_hw;
    return 18;
}

size_t proto_put_status(uint8_t *o, const proto_status_t *s)
{
    put16(o, s->sectors_total);
    put16(o + 2, s->sectors_used);
    put16(o + 4, s->sectors_free);
    put16(o + 6, s->recs);
    o[8] = s->recording;
    o[9] = s->battery_pct;
    put32(o + 10, s->uptime_s);
    o[14] = s->flags;
    o[15] = s->sleep_mode;
    return 16;
}

/* ---------- Dispatcher ---------- */

size_t proto_dispatch(const proto_backend_t *be, const proto_frame_t *req, uint8_t *out, size_t cap,
                      proto_list_entry_t *scratch, uint8_t scratch_n)
{
    /* Antwort-Nutzdaten direkt im Ausgabepuffer hinter dem Header aufbauen. */
    uint8_t *pl = &out[8];
    const uint8_t *in = req->payload;
    uint16_t n = 1;
    uint8_t st = PROTO_ST_OK;
    void *c = be->ctx;

    switch (req->type) {
    case PROTO_HELLO: {
        proto_hello_t h;
        st = be->hello(c, &h);
        if (st == PROTO_ST_OK) {
            n = (uint16_t)(1 + proto_put_hello(&pl[1], &h));
        }
        break;
    }
    case PROTO_SET_TIME: {
        if (req->len < 8) {
            st = PROTO_ST_BAD_ARG;
            break;
        }
        uint64_t t = (uint64_t)get32(in) | ((uint64_t)get32(in + 4) << 32);
        uint8_t ts = 0;
        st = be->set_time(c, t, &ts);
        pl[1] = ts;
        n = 2;
        break;
    }
    case PROTO_STATUS: {
        proto_status_t s;
        st = be->status(c, &s);
        if (st == PROTO_ST_OK) {
            n = (uint16_t)(1 + proto_put_status(&pl[1], &s));
        }
        break;
    }
    case PROTO_LIST: {
        if (req->len < 5) {
            st = PROTO_ST_BAD_ARG;
            break;
        }
        uint8_t max = in[4];
        uint8_t limit = (uint8_t)((PROTO_MAX_PAYLOAD - 2) / PROTO_LIST_ENTRY_SIZE);
        if (max > limit) {
            max = limit;
        }
        if (max > scratch_n) {
            max = scratch_n;
        }
        uint8_t count = 0;
        st = be->list(c, get32(in), max, scratch, &count);
        if (st == PROTO_ST_OK) {
            pl[1] = count;
            for (uint8_t i = 0; i < count; i++) {
                proto_put_list_entry(&pl[2 + i * PROTO_LIST_ENTRY_SIZE], &scratch[i]);
            }
            n = (uint16_t)(2 + count * PROTO_LIST_ENTRY_SIZE);
        }
        break;
    }
    case PROTO_READ: {
        if (req->len < 10) {
            st = PROTO_ST_BAD_ARG;
            break;
        }
        uint32_t rec = get32(in), off = get32(in + 4);
        uint16_t len = get16(in + 8);
        if (len > PROTO_READ_MAX) {
            len = PROTO_READ_MAX;
        }
        uint16_t got = 0;
        st = be->read(c, rec, off, &pl[9], len, &got);
        if (st == PROTO_ST_OK) {
            put32(&pl[1], rec);
            put32(&pl[5], off);
            n = (uint16_t)(9 + got);
        }
        break;
    }
    case PROTO_COMMIT:
        st = req->len < 8 ? PROTO_ST_BAD_ARG : be->commit(c, get32(in), get32(in + 4));
        break;
    case PROTO_DISCARD:
        st = req->len < 4 ? PROTO_ST_BAD_ARG : be->discard(c, get32(in));
        break;
    case PROTO_CONFIG_GET:
    case PROTO_CONFIG_SET: {
        bool set = req->type == PROTO_CONFIG_SET;
        if (req->len < (set ? 6 : 2)) {
            st = PROTO_ST_BAD_ARG;
            break;
        }
        uint16_t key = get16(in);
        int32_t v = set ? (int32_t)get32(in + 2) : 0;
        st = set ? be->config_set(c, key, &v) : be->config_get(c, key, &v);
        if (st == PROTO_ST_OK) {
            put16(&pl[1], key);
            put32(&pl[3], (uint32_t)v);
            n = 7;
        }
        break;
    }
    case PROTO_BATTERY_FULL: {
        uint8_t pct = 0;
        st = be->battery_full ? be->battery_full(c, &pct) : PROTO_ST_UNSUPPORTED;
        if (st == PROTO_ST_OK) {
            pl[1] = pct;
            n = 2;
        }
        break;
    }
    case PROTO_UNPAIR:
        st = be->unpair ? be->unpair(c) : PROTO_ST_UNSUPPORTED;
        break;
    case PROTO_NOTE_CLOSE:
        st = be->note_close ? be->note_close(c) : PROTO_ST_UNSUPPORTED;
        break;
    case PROTO_OTA_BEGIN: {
        uint32_t off = 0;
        if (!be->ota_begin) {
            st = PROTO_ST_UNSUPPORTED;
        } else if (req->len < 36) {
            st = PROTO_ST_BAD_ARG;
        } else {
            st = be->ota_begin(c, get32(in), in + 4, &off);
        }
        if (st == PROTO_ST_OK) {
            put32(&pl[1], off);
            n = 5;
        }
        break;
    }
    case PROTO_OTA_DATA: {
        uint32_t next = 0;
        if (!be->ota_data) {
            st = PROTO_ST_UNSUPPORTED;
            break;
        }
        if (req->len < 5) {
            st = PROTO_ST_BAD_ARG;
            break;
        }
        st = be->ota_data(c, get32(in), in + 4, (uint16_t)(req->len - 4), &next);
        put32(&pl[1], next); /* auch bei Fehler: erwarteter Offset */
        n = 5;
        break;
    }
    case PROTO_OTA_END:
        st = be->ota_end ? be->ota_end(c) : PROTO_ST_UNSUPPORTED;
        break;
    case PROTO_OTA_ABORT:
        st = be->ota_abort ? be->ota_abort(c) : PROTO_ST_UNSUPPORTED;
        break;
    default:
        st = (req->type >= PROTO_OTA_FIRST && req->type <= PROTO_OTA_LAST) ? PROTO_ST_UNSUPPORTED
                                                                           : PROTO_ST_UNKNOWN_CMD;
        break;
    }
    if (st != PROTO_ST_OK && !(req->type == PROTO_OTA_DATA && n == 5)) {
        n = req->type == PROTO_SET_TIME ? n : 1;
    }
    pl[0] = st;
    return proto_encode(out, cap, (uint8_t)(req->type | PROTO_RESP), req->seq, pl, n);
}
