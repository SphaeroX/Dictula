#include "brownout_guard.h"

static void arm(bog_state_t *s, uint32_t wakes)
{
    s->magic = BOG_MAGIC;
    s->wakes = wakes;
    s->check = ~(BOG_MAGIC ^ wakes);
}

static void clear(bog_state_t *s)
{
    s->magic = 0;
    s->wakes = 0;
    s->check = 0;
}

bool bog_active(const bog_state_t *s)
{
    return s->magic == BOG_MAGIC && s->check == ~(BOG_MAGIC ^ s->wakes) && s->wakes < BOG_MAX_WAKES;
}

bog_boot_t bog_on_boot(bog_state_t *s, bool brownout_reset, bool deep_sleep_wake)
{
    if (brownout_reset) {
        arm(s, 0);
        return BOG_CHECK_USB;
    }
    if (deep_sleep_wake && bog_active(s) && s->wakes + 1u < BOG_MAX_WAKES) {
        arm(s, s->wakes + 1u);
        return BOG_CHECK_USB;
    }
    clear(s);
    return BOG_RUN;
}

bog_check_t bog_after_check(bog_state_t *s, bool usb)
{
    if (usb) {
        clear(s);
        return BOG_RESUME;
    }
    return BOG_SLEEP;
}
