/* SHA-256 gegen die Beispiele aus FIPS 180-4 (NIST CSRC "SHA256.pdf") und die Million-'a'-Probe. */
#include <string.h>

#include "sha256.h"
#include "unity.h"

void setUp(void) {}
void tearDown(void) {}

static void hex(const uint8_t *d, char *out)
{
    static const char k[] = "0123456789abcdef";
    for (int i = 0; i < 32; i++) {
        out[2 * i] = k[d[i] >> 4];
        out[2 * i + 1] = k[d[i] & 15];
    }
    out[64] = 0;
}

static void check(const char *msg, const char *want)
{
    uint8_t d[32];
    char h[65];
    sha256((const uint8_t *)msg, strlen(msg), d);
    hex(d, h);
    TEST_ASSERT_EQUAL_STRING(want, h);
}

static void test_fips_examples(void)
{
    check("abc", "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    check("", "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
    check("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq",
          "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1");
}

static void test_million_a_in_odd_chunks(void)
{
    sha256_ctx_t c;
    sha256_init(&c);
    uint8_t buf[997];
    memset(buf, 'a', sizeof buf);
    size_t left = 1000000;
    while (left) {
        size_t n = left < sizeof buf ? left : sizeof buf;
        sha256_update(&c, buf, n);
        left -= n;
    }
    uint8_t d[32];
    char h[65];
    sha256_final(&c, d);
    hex(d, h);
    TEST_ASSERT_EQUAL_STRING("cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0", h);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_fips_examples);
    RUN_TEST(test_million_a_in_odd_chunks);
    return UNITY_END();
}
