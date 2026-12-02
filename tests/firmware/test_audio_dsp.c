#include "audio_dsp.h"
#include "unity.h"

#include <math.h>
#include <stdlib.h>

#define FS 16000
#define PI 3.14159265358979323846

static audio_dsp_t dsp;
static int32_t in[2 * FS];
static int16_t out[FS];

void setUp(void)
{
    audio_dsp_init(&dsp, AUDIO_GAIN_UNITY_Q8);
}
void tearDown(void) {}

/* 24-Bit-Wert so in den 32-Bit-Slot legen, wie der I2S-Treiber ihn liefert. */
static int32_t slot(int32_t v24)
{
    return (int32_t)((uint32_t)v24 << 8);
}

static void fill_sine(double freq, int32_t amp24, int32_t right_amp24)
{
    for (int i = 0; i < FS; i++) {
        double s = sin(2.0 * PI * freq * i / FS);
        in[2 * i] = slot((int32_t)lround(amp24 * s));
        in[2 * i + 1] = slot((int32_t)lround(right_amp24 * s));
    }
}

/* Spitzenwert der letzten Hälfte (eingeschwungen). */
static int peak_second_half(void)
{
    int p = 0;
    for (int i = FS / 2; i < FS; i++) {
        int v = abs(out[i]);
        if (v > p) {
            p = v;
        }
    }
    return p;
}

static void test_mix_averages_left_and_right(void)
{
    /* 1 kHz passiert den Hochpass; L = 2A, R = 0 muss wie L = R = A klingen. */
    fill_sine(1000, 1 << 20, 1 << 20);
    audio_dsp_process(&dsp, in, FS, out);
    int both = peak_second_half();
    audio_dsp_init(&dsp, AUDIO_GAIN_UNITY_Q8);
    fill_sine(1000, 2 << 20, 0);
    audio_dsp_process(&dsp, in, FS, out);
    TEST_ASSERT_INT_WITHIN(8, both, peak_second_half());
}

static void test_opposite_channels_cancel(void)
{
    fill_sine(1000, 1 << 20, -(1 << 20));
    audio_dsp_process(&dsp, in, FS, out);
    TEST_ASSERT_INT_WITHIN(1, 0, peak_second_half());
}

static void test_highpass_removes_dc(void)
{
    for (int i = 0; i < FS; i++) {
        in[2 * i] = in[2 * i + 1] = slot(1 << 21);
    }
    audio_dsp_process(&dsp, in, FS, out);
    TEST_ASSERT_INT_WITHIN(2, 0, peak_second_half());
}

static void test_highpass_attenuates_50hz(void)
{
    fill_sine(50, 1 << 20, 1 << 20); /* unity gain: 2^20 / 256 = 4096 LSB */
    audio_dsp_process(&dsp, in, FS, out);
    TEST_ASSERT_LESS_THAN_INT(4096 * 30 / 100, peak_second_half()); /* mind. -10 dB */
}

static void test_highpass_passes_1khz(void)
{
    fill_sine(1000, 1 << 20, 1 << 20);
    audio_dsp_process(&dsp, in, FS, out);
    TEST_ASSERT_INT_WITHIN(4096 * 3 / 100, 4096, peak_second_half());
}

static void test_gain_scales_output(void)
{
    audio_dsp_init(&dsp, AUDIO_GAIN_UNITY_Q8 * 4);
    fill_sine(1000, 1 << 18, 1 << 18); /* 1024 LSB at unity -> 4096 at x4 */
    audio_dsp_process(&dsp, in, FS, out);
    TEST_ASSERT_INT_WITHIN(4096 * 3 / 100, 4096, peak_second_half());
}

static void test_limiter_is_identity_below_threshold(void)
{
    for (int32_t x = -AUDIO_LIMIT_THRESHOLD; x <= AUDIO_LIMIT_THRESHOLD; x += 97) {
        TEST_ASSERT_EQUAL_INT16(x, audio_soft_limit(x));
    }
}

static void test_limiter_is_monotonic_and_bounded(void)
{
    int16_t prev = audio_soft_limit(AUDIO_LIMIT_THRESHOLD);
    for (int64_t x = AUDIO_LIMIT_THRESHOLD; x <= INT32_MAX; x += 9973) {
        int16_t y = audio_soft_limit((int32_t)x);
        TEST_ASSERT_TRUE(y >= prev);
        prev = y;
    }
    TEST_ASSERT_EQUAL_INT16(32766, audio_soft_limit(INT32_MAX));
    TEST_ASSERT_EQUAL_INT16(-32766, audio_soft_limit(INT32_MIN));
    TEST_ASSERT_EQUAL_INT16(-audio_soft_limit(100000), audio_soft_limit(-100000));
}

static void test_full_scale_input_with_high_gain_does_not_wrap(void)
{
    audio_dsp_init(&dsp, AUDIO_GAIN_MAX_Q8);
    fill_sine(1000, (1 << 23) - 1, (1 << 23) - 1);
    audio_dsp_process(&dsp, in, FS, out);
    int pos = 0, neg = 0;
    for (int i = FS / 2; i < FS; i++) {
        double s = sin(2.0 * PI * 1000 * i / FS);
        if (s > 0.5 && out[i] > 0) {
            pos++;
        }
        if (s < -0.5 && out[i] < 0) {
            neg++;
        }
    }
    /* Vorzeichen bleibt erhalten (kein Überlauf), auch wenn Phase leicht verschoben ist */
    TEST_ASSERT_GREATER_THAN_INT(FS / 8, pos); /* 5 von 16 Samples je Periode */
    TEST_ASSERT_GREATER_THAN_INT(FS / 8, neg);
    TEST_ASSERT_LESS_OR_EQUAL_INT(32767, peak_second_half());
}

static void test_block_processing_equals_one_shot(void)
{
    fill_sine(440, 1 << 20, 3 << 18);
    audio_dsp_process(&dsp, in, FS, out);
    static int16_t ref[FS];
    for (int i = 0; i < FS; i++) {
        ref[i] = out[i];
    }
    audio_dsp_init(&dsp, AUDIO_GAIN_UNITY_Q8);
    for (int off = 0; off < FS; off += 320) {
        audio_dsp_process(&dsp, &in[2 * off], 320, &out[off]);
    }
    TEST_ASSERT_EQUAL_INT16_ARRAY(ref, out, FS);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_mix_averages_left_and_right);
    RUN_TEST(test_opposite_channels_cancel);
    RUN_TEST(test_highpass_removes_dc);
    RUN_TEST(test_highpass_attenuates_50hz);
    RUN_TEST(test_highpass_passes_1khz);
    RUN_TEST(test_gain_scales_output);
    RUN_TEST(test_limiter_is_identity_below_threshold);
    RUN_TEST(test_limiter_is_monotonic_and_bounded);
    RUN_TEST(test_full_scale_input_with_high_gain_does_not_wrap);
    RUN_TEST(test_block_processing_equals_one_shot);
    return UNITY_END();
}
