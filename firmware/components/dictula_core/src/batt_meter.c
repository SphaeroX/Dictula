#include "batt_meter.h"

/* Ruhespannung einer LiPo-Zelle (typische Kennlinie, 0,1 C Entladung; im Bring-up
 * nachmessen). 0 % = Abschaltgrenze der Firmware, nicht Tiefentladung. */
static const struct {
    uint16_t mv;
    uint8_t pct;
} k_curve[] = {
    {BMETER_CUTOFF_MV, 0},
    {3500, 3},
    {3600, 8},
    {3650, 12},
    {3700, 20},
    {3750, 30},
    {3790, 40},
    {3830, 50},
    {3870, 60},
    {3920, 70},
    {3980, 80},
    {4060, 90},
    {4200, 100},
};
#define CURVE_N (sizeof k_curve / sizeof k_curve[0])

uint32_t bmeter_vsys_mv(uint32_t adc_mv)
{
    return 2u * adc_mv;
}

uint8_t bmeter_percent_from_mv(uint32_t mv)
{
    if (mv <= k_curve[0].mv) {
        return 0;
    }
    for (unsigned i = 1; i < CURVE_N; i++) {
        if (mv < k_curve[i].mv) {
            uint32_t x0 = k_curve[i - 1].mv, x1 = k_curve[i].mv;
            uint32_t y0 = k_curve[i - 1].pct, y1 = k_curve[i].pct;
            return (uint8_t)(y0 + (y1 - y0) * (mv - x0) / (x1 - x0));
        }
    }
    return 100;
}

void bmeter_init(batt_meter_t *m)
{
    *m = (batt_meter_t){0};
}

void bmeter_sample(batt_meter_t *m, uint32_t vsys_mv, bool usb, bool chg_low, uint32_t now_ms)
{
    if (usb) {
        if (!m->usb) {
            m->chg_level = chg_low;
            m->chg_since = now_ms;
            m->charging = false;
            m->full = false;
        } else if (chg_low != m->chg_level) {
            m->chg_level = chg_low;
            m->chg_since = now_ms;
        } else if (now_ms - m->chg_since >= BMETER_CHG_STABLE_MS) {
            m->charging = m->chg_level;
            m->full = !m->chg_level;
        }
        m->usb = true;
        return;
    }
    if (m->usb || m->avg_x16 == 0) {
        m->avg_x16 = 16u * vsys_mv; /* nach dem Laden neu ansetzen */
    } else {
        m->avg_x16 = m->avg_x16 - m->avg_x16 / 16u + vsys_mv;
    }
    m->usb = false;
    m->charging = false;
    m->full = false;
}

uint8_t bmeter_percent(const batt_meter_t *m)
{
    if (m->usb && m->full) {
        return 100;
    }
    if (m->avg_x16 == 0) {
        return BMETER_UNKNOWN;
    }
    return bmeter_percent_from_mv(m->avg_x16 / 16u);
}

bool bmeter_charging(const batt_meter_t *m)
{
    return m->usb && m->charging;
}

bool bmeter_low(const batt_meter_t *m)
{
    return !m->usb && m->avg_x16 != 0 && bmeter_percent(m) < BMETER_LOW_PERCENT;
}

bool bmeter_cutoff(const batt_meter_t *m)
{
    return !m->usb && m->avg_x16 != 0 && m->avg_x16 / 16u < BMETER_CUTOFF_MV;
}
