/* Piepton an Segmentgrenzen einer Notiz (Task_26). */
#include <stdlib.h>

#include "beep.h"
#include "unity.h"

#define RATE 16000u

void setUp(void) {}

void tearDown(void) {}

static void test_length_is_150_ms(void)
{
    TEST_ASSERT_EQUAL_UINT32(2400, beep_samples(RATE));
}

static void test_tone_frequency_amplitude_and_soft_edges(void)
{
    uint32_t n = beep_samples(RATE);
    int16_t *s = calloc(n + 320u, sizeof *s); /* letzter Block ragt über das Tonende */
    /* in 20-ms-Blöcken erzeugen, wie der Rekorder */
    for (uint32_t off = 0; off < n; off += 320) {
        beep_fill(&s[off], 320, off, RATE);
    }
    int peak = 0;
    uint32_t crossings = 0;
    for (uint32_t i = 0; i < n; i++) {
        int a = abs(s[i]);
        peak = a > peak ? a : peak;
        if (i > 0 && (s[i - 1] < 0) != (s[i] < 0)) {
            crossings++;
        }
    }
    TEST_ASSERT_INT_WITHIN(400, BEEP_AMPLITUDE, peak);
    TEST_ASSERT_INT_WITHIN(6, 2 * 880 * 150 / 1000, crossings); /* 880 Hz */
    TEST_ASSERT_TRUE(abs(s[0]) < 200);                          /* Einblenden: kein Knacken */
    TEST_ASSERT_TRUE(abs(s[n - 1]) < 200);                      /* Ausblenden */
    free(s);
}

static void test_after_end_is_silence(void)
{
    int16_t s[320];
    for (int i = 0; i < 320; i++) {
        s[i] = 1234;
    }
    beep_fill(s, 320, 2300, RATE); /* 100 Samples Ton, Rest Stille */
    for (int i = 100; i < 320; i++) {
        TEST_ASSERT_EQUAL_INT16(0, s[i]);
    }
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_length_is_150_ms);
    RUN_TEST(test_tone_frequency_amplitude_and_soft_edges);
    RUN_TEST(test_after_end_is_silence);
    return UNITY_END();
}
