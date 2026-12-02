#include "power_policy.h"

bool power_can_sleep(const power_inputs_t *in)
{
    if (in->recording) {
        return false; /* I2S braucht die PLL; Pre-Roll darf nie unterbrochen werden */
    }
    if (in->force_sleep_test) {
        return true;
    }
    return !in->syncing && !in->usb_connected && !in->button_active && !in->led_busy;
}

bm_state_t power_state(const power_inputs_t *in, bool sleeping)
{
    if (in->usb_connected) {
        return BM_STATE_USB;
    }
    if (in->recording) {
        return BM_STATE_RECORDING;
    }
    if (in->syncing) {
        return BM_STATE_RADIO;
    }
    return sleeping ? BM_STATE_SLEEP : BM_STATE_ACTIVE;
}
