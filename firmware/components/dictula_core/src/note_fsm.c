#include "note_fsm.h"

void note_init(note_fsm_t *n, uint32_t timeout_ms)
{
    *n = (note_fsm_t){.timeout_ms = timeout_ms};
}

void note_set_timeout_ms(note_fsm_t *n, uint32_t timeout_ms)
{
    n->timeout_ms = timeout_ms;
}

bool note_is_open(const note_fsm_t *n)
{
    return n->open;
}

uint32_t note_current(const note_fsm_t *n)
{
    return n->open ? n->note_id : 0u;
}

void note_saved(note_fsm_t *n, uint32_t rec_id, uint32_t now_ms)
{
    if (!n->open) {
        n->open = true;
        n->note_id = rec_id;
    }
    n->last_rec = rec_id;
    n->last_ms = now_ms;
}

void note_activity(note_fsm_t *n, uint32_t now_ms)
{
    n->last_ms = now_ms;
}

bool note_close(note_fsm_t *n, uint32_t *last_rec)
{
    bool had = n->open;
    if (had) {
        *last_rec = n->last_rec;
    }
    n->open = false;
    n->close_pending = false;
    n->note_id = 0;
    n->last_rec = 0;
    return had;
}

bool note_request_close(note_fsm_t *n, bool segment_pending, uint32_t *last_rec)
{
    if (segment_pending) {
        n->close_pending = true;
        return false;
    }
    return note_close(n, last_rec);
}

bool note_segment_done(note_fsm_t *n, uint32_t *last_rec)
{
    if (!n->close_pending) {
        return false;
    }
    return note_close(n, last_rec);
}

bool note_expired(const note_fsm_t *n, uint32_t now_ms)
{
    return n->open && n->timeout_ms != 0u && (uint32_t)(now_ms - n->last_ms) >= n->timeout_ms;
}

bool note_hides(const note_fsm_t *n, uint32_t rec_note_id)
{
    return n->open && rec_note_id == n->note_id;
}
