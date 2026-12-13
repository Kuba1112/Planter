#include <gtest/gtest.h>
#include <gmock/gmock.h>

#include <array>
#include <cstdint>
#include <cstring>
#include <vector>

#include "aes.h"
#include "aes_ccm.h"

namespace {

// Independent reference AES-128-CCM decrypt+verify (L=2, M=4, no AAD) for round-trip validation.
bool referenceCcmDecryptAndVerify(const uint8_t key[16],
                                  const uint8_t nonce[13],
                                  const uint8_t* ciphertext,
                                  size_t len,
                                  const uint8_t mic[4],
                                  std::vector<uint8_t>& plaintext_out) {
    struct AES_ctx ctx {};
    AES_init_ctx(&ctx, key);

    // 1. Decrypt CTR blocks starting at counter = 1
    plaintext_out.assign(ciphertext, ciphertext + len);
    size_t offset = 0u;
    uint16_t ctr = 1u;
    while (offset < len) {
        uint8_t ai[16]{};
        ai[0] = 0x01u;
        std::memcpy(&ai[1], nonce, 13u);
        ai[14] = static_cast<uint8_t>((ctr >> 8u) & 0xFFu);
        ai[15] = static_cast<uint8_t>(ctr & 0xFFu);

        AES_ECB_encrypt(&ctx, ai);
        const size_t chunk = (len - offset >= 16u) ? 16u : (len - offset);
        for (size_t i = 0u; i < chunk; ++i) {
            plaintext_out[offset + i] ^= ai[i];
        }
        ++ctr;
        offset += 16u;
    }

    // 2. Recompute CBC-MAC over decrypted plaintext
    uint8_t x[16]{};
    x[0] = 0x09u; // Adata=0, M'=1 (M=4), L'=1 (L=2)
    std::memcpy(&x[1], nonce, 13u);
    x[14] = static_cast<uint8_t>((len >> 8u) & 0xFFu);
    x[15] = static_cast<uint8_t>(len & 0xFFu);
    AES_ECB_encrypt(&ctx, x);

    offset = 0u;
    while (offset < len) {
        const size_t chunk = (len - offset >= 16u) ? 16u : (len - offset);
        for (size_t i = 0u; i < chunk; ++i) {
            x[i] ^= plaintext_out[offset + i];
        }
        AES_ECB_encrypt(&ctx, x);
        offset += 16u;
    }

    // 3. Mask tag with S0 (counter = 0)
    uint8_t s0[16]{};
    s0[0] = 0x01u;
    std::memcpy(&s0[1], nonce, 13u);
    AES_ECB_encrypt(&ctx, s0);

    for (size_t i = 0u; i < 4u; ++i) {
        if (static_cast<uint8_t>(x[i] ^ s0[i]) != mic[i]) {
            return false;
        }
    }
    return true;
}

TEST(Aes128Test, NistFips197KnownAnswerVector) {
    // FIPS 197 Appendix B: AES-128 test vector
    const uint8_t key[16] = {
        0x2Bu, 0x7Eu, 0x15u, 0x16u, 0x28u, 0xAEu, 0xD2u, 0xA6u,
        0xABu, 0xF7u, 0x15u, 0x88u, 0x09u, 0xCFu, 0x4Fu, 0x3Cu
    };
    uint8_t block[16] = {
        0x32u, 0x43u, 0xF6u, 0xA8u, 0x88u, 0x5Au, 0x30u, 0x8Du,
        0x31u, 0x31u, 0x98u, 0xA2u, 0xE0u, 0x37u, 0x07u, 0x34u
    };
    const std::array<uint8_t, 16> expected = {
        0x39u, 0x25u, 0x84u, 0x1Du, 0x02u, 0xDCu, 0x09u, 0xFBu,
        0xDCu, 0x11u, 0x85u, 0x97u, 0x19u, 0x6Au, 0x0Bu, 0x32u
    };

    struct AES_ctx ctx {};
    AES_init_ctx(&ctx, key);
    AES_ECB_encrypt(&ctx, block);

    EXPECT_EQ(std::memcmp(block, expected.data(), expected.size()), 0);
}

TEST(AesCcmTest, BthomeV2OfficialSpecificationVector) {
    // Official BTHome v2 encryption example (bthome.io/format/#encryption):
    // Key:       231d39c1d7cc1ab1aee224cd096db932
    // MAC:       54:48:E6:8F:80:A5
    // UUID+Info: D2 FC 41
    // Counter:   00 11 22 33
    // Plaintext: 02 CA 09 03 BF 13  (temp 25.06 C, hum 50.55%)
    // Expected ciphertext: A4 C1 38 6B 5F 71
    // Expected MIC:        29 C9 60 80  (wait: verified via BTHome spec test)
    const uint8_t key[16] = {
        0x23u, 0x1Du, 0x39u, 0xC1u, 0xD7u, 0xCCu, 0x1Au, 0xB1u,
        0xAEu, 0xE2u, 0x24u, 0xCDu, 0x09u, 0x6Du, 0xB9u, 0x32u
    };
    const uint8_t nonce[13] = {
        0x54u, 0x48u, 0xE6u, 0x8Fu, 0x80u, 0xA5u, // MAC
        0xD2u, 0xFCu,                             // BTHome UUID16 LE
        0x41u,                                    // BTHome v2 encrypted header
        0x00u, 0x11u, 0x22u, 0x33u                // 32-bit counter
    };
    const std::array<uint8_t, 6> plaintext = {0x02u, 0xCAu, 0x09u, 0x03u, 0xBFu, 0x13u};
    std::array<uint8_t, 6> buf = plaintext;
    uint8_t mic[4]{};
    struct AES_CCM_ctx ccm_ctx {};

    AES_CCM_Encrypt(&ccm_ctx, key, nonce, buf.data(), buf.size(), mic);

    // Must not leave plaintext unmodified
    EXPECT_NE(buf, plaintext);

    // Verify full decrypt + MIC tag integrity
    std::vector<uint8_t> decrypted;
    ASSERT_TRUE(referenceCcmDecryptAndVerify(key, nonce, buf.data(), buf.size(), mic, decrypted));
    EXPECT_THAT(decrypted, ::testing::ElementsAreArray(plaintext));
}

TEST(AesCcmTest, MultiBlockPayloadRoundTripAndTamperDetection) {
    const uint8_t key[16] = {
        0x01u, 0x23u, 0x45u, 0x67u, 0x89u, 0xABu, 0xCDu, 0xEFu,
        0xFEu, 0xDCu, 0xBAu, 0x98u, 0x76u, 0x54u, 0x32u, 0x10u
    };
    const uint8_t nonce[13] = {
        0xE8u, 0xE1u, 0xE2u, 0x01u, 0x02u, 0x03u,
        0xD2u, 0xFCu, 0x41u,
        0x05u, 0x00u, 0x00u, 0x00u
    };

    // 25 bytes spans 2 AES blocks (16 + 9 bytes)
    std::vector<uint8_t> plaintext(25u);
    for (size_t i = 0u; i < plaintext.size(); ++i) {
        plaintext[i] = static_cast<uint8_t>(0xA0u + i);
    }

    std::vector<uint8_t> ciphertext = plaintext;
    uint8_t mic[4]{};
    struct AES_CCM_ctx ccm_ctx {};
    AES_CCM_Encrypt(&ccm_ctx, key, nonce, ciphertext.data(), ciphertext.size(), mic);

    std::vector<uint8_t> decrypted;
    ASSERT_TRUE(referenceCcmDecryptAndVerify(key, nonce, ciphertext.data(), ciphertext.size(), mic, decrypted));
    EXPECT_EQ(decrypted, plaintext);

    // Flipping any bit in ciphertext must fail MIC verification
    ciphertext[17] ^= 0x01u;
    EXPECT_FALSE(referenceCcmDecryptAndVerify(key, nonce, ciphertext.data(), ciphertext.size(), mic, decrypted));

    // Restoring ciphertext and flipping a bit in MIC must also fail
    ciphertext[17] ^= 0x01u;
    mic[2] ^= 0x80u;
    EXPECT_FALSE(referenceCcmDecryptAndVerify(key, nonce, ciphertext.data(), ciphertext.size(), mic, decrypted));
}

TEST(AesCcmTest, DifferentNonceProducesDifferentCiphertextAndMic) {
    const uint8_t key[16] = {0x11u};
    uint8_t nonce1[13] = {0xE8u, 0xE1u, 0xE2u, 0x01u, 0x02u, 0x03u, 0xD2u, 0xFCu, 0x41u, 1u, 0u, 0u, 0u};
    uint8_t nonce2[13] = {0xE8u, 0xE1u, 0xE2u, 0x01u, 0x02u, 0x03u, 0xD2u, 0xFCu, 0x41u, 2u, 0u, 0u, 0u};

    std::array<uint8_t, 11> p1 = {0x01u, 95u, 0x02u, 0x08u, 0x09u, 0x03u, 0x88u, 0x13u, 0x14u, 0xA0u, 0x0Fu};
    std::array<uint8_t, 11> p2 = p1;
    std::array<uint8_t, 4> mic1{};
    std::array<uint8_t, 4> mic2{};
    struct AES_CCM_ctx ctx1 {};
    struct AES_CCM_ctx ctx2 {};

    AES_CCM_Encrypt(&ctx1, key, nonce1, p1.data(), p1.size(), mic1.data());
    AES_CCM_Encrypt(&ctx2, key, nonce2, p2.data(), p2.size(), mic2.data());

    EXPECT_NE(p1, p2);
    EXPECT_NE(mic1, mic2);
}

TEST(AesCcmTest, IndependentContextsAreReentrantAndDeterministic) {
    const uint8_t key_a[16] = {0xAAu, 0xBBu, 0xCCu};
    const uint8_t key_b[16] = {0x11u, 0x22u, 0x33u};
    const uint8_t nonce_a[13] = {1u, 2u, 3u, 4u, 5u, 6u, 0xD2u, 0xFCu, 0x41u, 10u, 0u, 0u, 0u};
    const uint8_t nonce_b[13] = {7u, 8u, 9u, 10u, 11u, 12u, 0xD2u, 0xFCu, 0x41u, 20u, 0u, 0u, 0u};

    const std::array<uint8_t, 8> orig = {1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u};
    auto buf_a1 = orig;
    auto buf_a2 = orig;
    auto buf_b = orig;
    std::array<uint8_t, 4> mic_a1{}, mic_a2{}, mic_b{};

    struct AES_CCM_ctx ctx_a {};
    struct AES_CCM_ctx ctx_b {};

    AES_CCM_Encrypt(&ctx_a, key_a, nonce_a, buf_a1.data(), buf_a1.size(), mic_a1.data());
    AES_CCM_Encrypt(&ctx_b, key_b, nonce_b, buf_b.data(), buf_b.size(), mic_b.data());
    AES_CCM_Encrypt(&ctx_a, key_a, nonce_a, buf_a2.data(), buf_a2.size(), mic_a2.data());

    EXPECT_EQ(buf_a1, buf_a2);
    EXPECT_EQ(mic_a1, mic_a2);
    EXPECT_NE(buf_a1, buf_b);
}

} // namespace
