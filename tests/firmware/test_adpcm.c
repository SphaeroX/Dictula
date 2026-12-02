#include "adpcm.h"
#include "audio/ima_adpcm_ref.h"
#include "unity.h"

void setUp(void) {}
void tearDown(void) {}

static void test_codes_match_reference_encoder(void)
{
    adpcm_state_t st = {0, 0};
    for (int i = 0; i < ADPCM_REF_N; i++) {
        uint8_t c = adpcm_encode_sample(&st, adpcm_ref_samples[i]);
        TEST_ASSERT_EQUAL_UINT8_MESSAGE(adpcm_ref_codes[i], c, "code differs from audioop");
    }
    TEST_ASSERT_EQUAL_INT16(ADPCM_REF_FINAL_PRED, st.pred);
    TEST_ASSERT_EQUAL_UINT8(ADPCM_REF_FINAL_INDEX, st.index);
}

static void test_decoder_matches_reference(void)
{
    adpcm_state_t st = {0, 0};
    for (int i = 0; i < ADPCM_REF_N; i++) {
        TEST_ASSERT_EQUAL_INT16(adpcm_ref_decoded[i], adpcm_decode_sample(&st, adpcm_ref_codes[i]));
    }
}

static void test_frame_roundtrip_and_layout(void)
{
    adpcm_state_t enc = {0, 0};
    uint8_t buf[ADPCM_FRAME_BYTES];
    int16_t out[ADPCM_FRAME_SAMPLES];
    adpcm_state_t dec_check = {0, 0};
    for (int f = 0; f + ADPCM_FRAME_SAMPLES <= ADPCM_REF_N; f += ADPCM_FRAME_SAMPLES) {
        adpcm_state_t before = enc;
        size_t n = adpcm_encode_frame(&enc, &adpcm_ref_samples[f], buf);
        TEST_ASSERT_EQUAL_size_t(ADPCM_FRAME_BYTES, n);
        /* Header: Zustand vor dem Frame, little endian */
        TEST_ASSERT_EQUAL_INT16(before.pred, (int16_t)(buf[0] | (buf[1] << 8)));
        TEST_ASSERT_EQUAL_UINT8(before.index, buf[2]);
        /* erstes Sample im unteren Nibble */
        TEST_ASSERT_EQUAL_UINT8(adpcm_ref_codes[f], buf[4] & 0x0F);
        TEST_ASSERT_EQUAL_UINT8(adpcm_ref_codes[f + 1], buf[4] >> 4);
        TEST_ASSERT_EQUAL_INT(0, adpcm_decode_frame(buf, n, out));
        for (int i = 0; i < ADPCM_FRAME_SAMPLES; i++) {
            TEST_ASSERT_EQUAL_INT16(adpcm_ref_decoded[f + i], out[i]);
            adpcm_decode_sample(&dec_check, adpcm_ref_codes[f + i]);
        }
    }
}

static void test_decode_rejects_bad_frame(void)
{
    uint8_t buf[ADPCM_FRAME_BYTES] = {0};
    int16_t out[ADPCM_FRAME_SAMPLES];
    buf[2] = 89; /* Index außerhalb 0..88 */
    TEST_ASSERT_NOT_EQUAL(0, adpcm_decode_frame(buf, sizeof buf, out));
    buf[2] = 0;
    TEST_ASSERT_NOT_EQUAL(0, adpcm_decode_frame(buf, sizeof buf - 1, out));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_codes_match_reference_encoder);
    RUN_TEST(test_decoder_matches_reference);
    RUN_TEST(test_frame_roundtrip_and_layout);
    RUN_TEST(test_decode_rejects_bad_frame);
    return UNITY_END();
}
