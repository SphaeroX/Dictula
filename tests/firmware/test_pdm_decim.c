/* PDM-Dezimierer (Task_35): Orakel ist ein Sigma-Delta-Modulator 2. Ordnung,
 * Prüfungen laut docs/research/Task_35-pdm-dezimierung.md, Abschnitt 5. */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "pdm_decim.h"
#include "unity.h"

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#define FS_OUT 16000.0
#define SKIP 160  /* Einschwingen der Filter (10 ms) */
#define NOUT 1600 /* 100 ms Auswertung */
#define FULL 2147483648.0

typedef struct {
    double i1, i2, v;
} sdm_t;

static int sdm_step(sdm_t *m, double u)
{
    m->v = m->i2 >= 0 ? 1.0 : -1.0;
    m->i1 += u - m->v;
    m->i2 += m->i1 - m->v;
    return m->v > 0;
}

typedef struct {
    double amp, freq;
} tone_t;

static double tone_at(const tone_t *t, int n_tones, double time)
{
    double u = 0;
    for (int k = 0; k < n_tones; k++) {
        u += t[k].amp * sin(2 * M_PI * t[k].freq * time);
    }
    return u;
}

/* Erzeugt `words` 16-Bit-Wörter, abwechselnd Kanal 0 und 1, MSB = ältestes Bit. */
static uint16_t *make_pdm(double bitrate, const tone_t *l, int nl, const tone_t *r, int nr,
                          size_t words)
{
    uint16_t *w = malloc(words * sizeof *w);
    sdm_t m[2] = {{0}};
    size_t bit[2] = {0, 0};
    for (size_t i = 0; i < words; i++) {
        int ch = (int)(i & 1u);
        uint16_t x = 0;
        for (int b = 0; b < 16; b++) {
            double time = (double)bit[ch]++ / bitrate;
            double u = ch == 0 ? tone_at(l, nl, time) : tone_at(r, nr, time);
            x = (uint16_t)((x << 1) | (uint16_t)sdm_step(&m[ch], u));
        }
        w[i] = x;
    }
    return w;
}

static size_t words_for(pdm_clk_t clk)
{
    double bitrate = clk == PDM_CLK_768K ? 768000.0 : 1536000.0;
    return (size_t)(2.0 * bitrate / 16.0 * (SKIP + NOUT + 40) / FS_OUT);
}

static int32_t *run(pdm_clk_t clk, const uint16_t *w, size_t words, size_t chunk, size_t *frames)
{
    static pdm_decim_t d;
    pdm_decim_init(&d, clk, false);
    int32_t *out = malloc((words / 2 + 8) * 2 * sizeof *out);
    size_t n = 0;
    for (size_t i = 0; i < words; i += chunk) {
        size_t c = words - i < chunk ? words - i : chunk;
        n += pdm_decim_process(&d, &w[i], c, &out[2 * n], words / 2 + 8 - n);
    }
    *frames = n;
    return out;
}

/* Least-Squares-Fit von a·sin + b·cos + c bei bekannter Frequenz (ganze Perioden in NOUT). */
static void fit(const int32_t *lr, int ch, double f, double *amp_dbfs, double *snr_db)
{
    double s = 0, c = 0, dc = 0, p = 0;
    for (int n = 0; n < NOUT; n++) {
        double x = lr[2 * (SKIP + n) + ch] / FULL;
        double ph = 2 * M_PI * f * n / FS_OUT;
        s += x * sin(ph);
        c += x * cos(ph);
        dc += x;
    }
    s *= 2.0 / NOUT;
    c *= 2.0 / NOUT;
    dc /= NOUT;
    for (int n = 0; n < NOUT; n++) {
        double x = lr[2 * (SKIP + n) + ch] / FULL;
        double ph = 2 * M_PI * f * n / FS_OUT;
        double e = x - s * sin(ph) - c * cos(ph) - dc;
        p += e * e;
    }
    double a = sqrt(s * s + c * c);
    *amp_dbfs = 20 * log10(a);
    *snr_db = 10 * log10((a * a / 2) / (p / NOUT));
}

static double rms_dbfs(const int32_t *lr, int ch)
{
    double p = 0, m = 0;
    for (int n = 0; n < NOUT; n++) {
        m += lr[2 * (SKIP + n) + ch] / FULL;
    }
    m /= NOUT;
    for (int n = 0; n < NOUT; n++) {
        double x = lr[2 * (SKIP + n) + ch] / FULL - m;
        p += x * x;
    }
    return 10 * log10(p / NOUT + 1e-30);
}

static void check_tone(pdm_clk_t clk, double f, double min_snr)
{
    tone_t t = {0.5, f};
    size_t words = words_for(clk);
    uint16_t *w = make_pdm(clk == PDM_CLK_768K ? 768000.0 : 1536000.0, &t, 1, &t, 1, words);
    size_t frames;
    int32_t *lr = run(clk, w, words, words, &frames);
    TEST_ASSERT_GREATER_OR_EQUAL(SKIP + NOUT, frames);
    for (int ch = 0; ch < 2; ch++) {
        double a, snr;
        fit(lr, ch, f, &a, &snr);
        TEST_ASSERT_DOUBLE_WITHIN(0.5, -6.02, a);
        TEST_ASSERT_GREATER_THAN(min_snr, snr);
    }
    free(w);
    free(lr);
}

static void test_sine_1k_768(void)
{
    check_tone(PDM_CLK_768K, 1000, 60);
}

static void test_sine_1k_1536(void)
{
    check_tone(PDM_CLK_1536K, 1000, 60);
}

static void test_passband_flat(void)
{
    check_tone(PDM_CLK_768K, 300, 55);
    check_tone(PDM_CLK_768K, 3000, 55);
    check_tone(PDM_CLK_768K, 6000, 50);
}

static void test_stopband(void)
{
    const double fs[] = {10000, 44000};
    for (int k = 0; k < 2; k++) {
        tone_t t = {0.5, fs[k]};
        size_t words = words_for(PDM_CLK_768K);
        uint16_t *w = make_pdm(768000.0, &t, 1, &t, 1, words);
        size_t frames;
        int32_t *lr = run(PDM_CLK_768K, w, words, words, &frames);
        TEST_ASSERT_LESS_THAN(-6.0 - 60.0, rms_dbfs(lr, 0) + 3.0); /* rms → Spitze */
        free(w);
        free(lr);
    }
}

static void test_channel_separation(void)
{
    tone_t t = {0.5, 1000};
    size_t words = words_for(PDM_CLK_768K);
    uint16_t *w = make_pdm(768000.0, &t, 1, NULL, 0, words);
    size_t frames;
    int32_t *lr = run(PDM_CLK_768K, w, words, words, &frames);
    double a, snr;
    fit(lr, 0, 1000, &a, &snr);
    TEST_ASSERT_LESS_THAN(a - 70.0, rms_dbfs(lr, 1) + 3.0);
    free(w);
    free(lr);
}

static void test_block_size_does_not_matter(void)
{
    tone_t t = {0.4, 1000};
    size_t words = words_for(PDM_CLK_1536K);
    uint16_t *w = make_pdm(1536000.0, &t, 1, &t, 1, words);
    size_t n1, n2;
    int32_t *a = run(PDM_CLK_1536K, w, words, words, &n1);
    int32_t *b = run(PDM_CLK_1536K, w, words, 7, &n2);
    TEST_ASSERT_EQUAL_size_t(n1, n2);
    TEST_ASSERT_EQUAL_INT32_ARRAY(a, b, 2 * n1);
    free(w);
    free(a);
    free(b);
}

static uint16_t rev16(uint16_t x)
{
    uint16_t r = 0;
    for (int i = 0; i < 16; i++) {
        r = (uint16_t)((r << 1) | ((x >> i) & 1u));
    }
    return r;
}

static void test_lsb_first(void)
{
    tone_t t = {0.4, 1000};
    size_t words = words_for(PDM_CLK_768K);
    uint16_t *w = make_pdm(768000.0, &t, 1, &t, 1, words);
    size_t n1;
    int32_t *a = run(PDM_CLK_768K, w, words, words, &n1);
    for (size_t i = 0; i < words; i++) {
        w[i] = rev16(w[i]);
    }
    static pdm_decim_t d;
    pdm_decim_init(&d, PDM_CLK_768K, true);
    int32_t *b = malloc((words / 2 + 8) * 2 * sizeof *b);
    size_t n2 = pdm_decim_process(&d, w, words, b, words / 2 + 8);
    TEST_ASSERT_EQUAL_size_t(n1, n2);
    TEST_ASSERT_EQUAL_INT32_ARRAY(a, b, 2 * n1);
    free(w);
    free(a);
    free(b);
}

static void test_output_limit_is_respected(void)
{
    static uint16_t w[600];
    memset(w, 0xAA, sizeof w);
    static pdm_decim_t d;
    pdm_decim_init(&d, PDM_CLK_768K, false);
    int32_t out[2 * 4];
    /* 600 Wörter = 300 Paare = 100 Ausgänge, Platz für 4: der Rest bleibt im Zustand */
    size_t n = pdm_decim_process(&d, w, 600, out, 4);
    TEST_ASSERT_EQUAL_size_t(4, n);
}

static void test_full_scale_saturates(void)
{
    static uint16_t w[2000];
    memset(w, 0xFF, sizeof w);
    static pdm_decim_t d;
    pdm_decim_init(&d, PDM_CLK_768K, false);
    int32_t out[2 * 400];
    size_t n = pdm_decim_process(&d, w, 2000, out, 400);
    TEST_ASSERT_GREATER_THAN(300, n);
    TEST_ASSERT_INT32_WITHIN(256, INT32_MAX, out[2 * (n - 1)]); /* Dauer-Eins = +Vollaussteuerung */
}

void setUp(void) {}
void tearDown(void) {}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_sine_1k_768);
    RUN_TEST(test_sine_1k_1536);
    RUN_TEST(test_passband_flat);
    RUN_TEST(test_stopband);
    RUN_TEST(test_channel_separation);
    RUN_TEST(test_block_size_does_not_matter);
    RUN_TEST(test_lsb_first);
    RUN_TEST(test_output_limit_is_respected);
    RUN_TEST(test_full_scale_saturates);
    return UNITY_END();
}
