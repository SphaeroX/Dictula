#include "power_fsm.h"

#include "dconfig.h"

static uint32_t window_of(uint16_t s)
{
    return (uint32_t)s * 1000u;
}

void pfsm_init(pfsm_t *f, uint8_t mode, uint16_t window_s, uint32_t now_ms, pfsm_wake_t wake)
{
    f->mode = mode;
    f->fallback = false;
    f->last_activity_ms = now_ms;
    f->cfg_window_ms = window_of(window_s);
    f->window_ms = wake == PFSM_WAKE_TIMER ? PFSM_TIMER_WAKE_WINDOW_MS : window_of(window_s);
}

void pfsm_set_config(pfsm_t *f, uint8_t mode, uint16_t window_s, uint32_t now_ms)
{
    f->mode = mode;
    f->cfg_window_ms = window_of(window_s);
    f->window_ms = f->cfg_window_ms;
    f->last_activity_ms = now_ms;
}

pfsm_action_t pfsm_decide(pfsm_t *f, uint32_t now_ms, const pfsm_inputs_t *in)
{
    if (f->mode != DCFG_SLEEP_DEEP_IMU) {
        return PFSM_STAY;
    }
    if (f->fallback || !in->imu_ok || in->int1_stuck) {
        /* Ohne funktionierende IMU käme das Gerät aus dem Deep Sleep nur per Timer zurück:
         * im Light Sleep (Button-Wake) bleiben, bis zum nächsten Kaltstart. Sofort
         * prüfen, damit der Fallback auch bei USB-Verbindung in STATUS sichtbar ist. */
        f->fallback = true;
        return PFSM_STAY;
    }
    if (in->recording || in->usb_connected || in->button_active || in->motion) {
        f->last_activity_ms = now_ms;
        f->window_ms = f->cfg_window_ms; /* nach Timer-Wake: echtes Fenster */
        return PFSM_STAY;
    }
    if (now_ms - f->last_activity_ms >= f->window_ms) {
        return PFSM_DEEP_SLEEP;
    }
    return PFSM_STAY;
}

bool pfsm_fallback(const pfsm_t *f)
{
    return f->fallback;
}
