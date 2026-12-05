#include "button_fsm.h"

static uint32_t clamp_hold(uint32_t ms)
{
    if (ms < BUTTON_HOLD_MIN_MS) {
        return BUTTON_HOLD_MIN_MS;
    }
    if (ms > BUTTON_HOLD_MAX_MS) {
        return BUTTON_HOLD_MAX_MS;
    }
    return ms;
}

static void emit(button_fsm_t *f, button_event_t ev, uint32_t t, uint32_t dur)
{
    if (f->cb) {
        f->cb(f->ctx, ev, t, dur);
    }
}

void button_fsm_init(button_fsm_t *f, uint32_t hold_ms, button_event_cb cb, void *ctx)
{
    *f = (button_fsm_t){0};
    f->state = BUTTON_STATE_IDLE;
    f->hold_ms = clamp_hold(hold_ms);
    f->cb = cb;
    f->ctx = ctx;
}

void button_fsm_set_hold_ms(button_fsm_t *f, uint32_t hold_ms)
{
    f->hold_ms = clamp_hold(hold_ms);
}

uint32_t button_fsm_hold_ms(const button_fsm_t *f)
{
    return f->hold_ms;
}

button_state_t button_fsm_state(const button_fsm_t *f)
{
    return f->state;
}

bool button_is_tap(button_event_t ev)
{
    return ev == BUTTON_EV_SHORT_CLICK || ev == BUTTON_EV_CANCEL;
}

static void on_edge(button_fsm_t *f, bool pressed, uint32_t edge_t)
{
    switch (f->state) {
    case BUTTON_STATE_IDLE:
        if (!pressed) {
            f->wait_release = false;
        } else if (!f->wait_release) {
            f->press_t = edge_t;
            f->state = BUTTON_STATE_ARMED;
            emit(f, BUTTON_EV_ARM, edge_t, 0);
        }
        break;
    case BUTTON_STATE_ARMED:
        if (!pressed) {
            uint32_t dur = edge_t - f->press_t;
            f->state = BUTTON_STATE_IDLE;
            emit(f, dur < BUTTON_SHORT_CLICK_MAX_MS ? BUTTON_EV_SHORT_CLICK : BUTTON_EV_CANCEL,
                 edge_t, dur);
        }
        break;
    case BUTTON_STATE_RECORDING:
        if (!pressed) {
            f->release_t = edge_t;
            f->state = BUTTON_STATE_FINALIZE;
        }
        break;
    case BUTTON_STATE_FINALIZE:
        f->wait_release = pressed;
        break;
    }
}

void button_fsm_tick(button_fsm_t *f, uint32_t now, bool pressed)
{
    if (pressed != f->raw) {
        f->raw = pressed;
        f->raw_change_t = now;
    }
    if (f->raw != f->deb && now - f->raw_change_t >= BUTTON_DEBOUNCE_MS) {
        f->deb = f->raw;
        on_edge(f, f->deb, f->raw_change_t);
    }

    if (f->state == BUTTON_STATE_ARMED && now - f->press_t >= f->hold_ms) {
        /* Eine noch nicht entprellte Loslass-Flanke vor der Schwelle entscheidet erst nach dem
         * Entprellen; ein kurzer Glitch darf die Aufnahme nicht verhindern. */
        bool release_pending = !f->raw && (f->raw_change_t - f->press_t) < f->hold_ms;
        if (!release_pending) {
            f->state = BUTTON_STATE_RECORDING;
            emit(f, BUTTON_EV_RECORD_START, f->press_t + f->hold_ms, f->hold_ms);
        }
    }

    if (f->state == BUTTON_STATE_FINALIZE && now - f->release_t >= BUTTON_TAIL_MS) {
        uint32_t dur = f->release_t - f->press_t;
        f->state = BUTTON_STATE_IDLE;
        emit(f, dur < BUTTON_MIN_RECORD_MS ? BUTTON_EV_DISCARD : BUTTON_EV_RECORD_STOP, now, dur);
    }
}
