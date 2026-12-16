#include "hal_haptic.h"

#include "hal_pins.h"

#if HAL_HW_V2
#include "driver/ledc.h"
#include "haptic.h"

/* Eigener Timer: 25 kHz liegen über dem Hörbereich (Mikrofone, Körperschall). */
#define MOTOR_TIMER LEDC_TIMER_1
#define MOTOR_CHANNEL LEDC_CHANNEL_3
#define MOTOR_RES LEDC_TIMER_10_BIT

void hal_haptic_init(void)
{
    ledc_timer_config_t t = {
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .duty_resolution = MOTOR_RES,
        .timer_num = MOTOR_TIMER,
        .freq_hz = HAPTIC_PWM_HZ,
        .clk_cfg = LEDC_AUTO_CLK,
    };
    ledc_timer_config(&t);
    ledc_channel_config_t c = {
        .gpio_num = HAL_PIN_MOTOR,
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .channel = MOTOR_CHANNEL,
        .timer_sel = MOTOR_TIMER,
        .duty = 0,
    };
    ledc_channel_config(&c);
}

void hal_haptic_set(uint16_t duty_permille)
{
    uint32_t d = duty_permille > 1000u ? 1000u : duty_permille;
    ledc_set_duty(LEDC_LOW_SPEED_MODE, MOTOR_CHANNEL, d * 1023u / 1000u);
    ledc_update_duty(LEDC_LOW_SPEED_MODE, MOTOR_CHANNEL);
}

bool hal_haptic_present(void)
{
    return true;
}

#else

void hal_haptic_init(void) {}

void hal_haptic_set(uint16_t duty_permille)
{
    (void)duty_permille;
}

bool hal_haptic_present(void)
{
    return false;
}
#endif
