#include "aes_ccm.h"
#include "aes.h"
#include <string.h>

// Static structures to prevent massive FreeRTOS task stack consumption
static struct AES_ctx s_aes_ctx;
static uint8_t s_b0[AES_BLOCKLEN];
static uint8_t s_x[AES_BLOCKLEN];
static uint8_t s_a0[AES_BLOCKLEN];
static uint8_t s_s0[AES_BLOCKLEN];
static uint8_t s_ai[AES_BLOCKLEN];
static uint8_t s_si[AES_BLOCKLEN];
static uint8_t s_block[AES_BLOCKLEN];

void AES_CCM_Encrypt(const uint8_t *key, const uint8_t *nonce, uint8_t *payload, size_t len, uint8_t *mic_out) {
    AES_init_ctx(&s_aes_ctx, key);

    // -------------------------------------------------------------------------------------------------
    // Step 1: Compute CBC-MAC (Authentication Tag)
    // -------------------------------------------------------------------------------------------------
    // B0 Flags: Adata=0, (M-2)/2 = (4-2)/2 = 1 (bits 5..3: 0x08), L-1 = 2-1 = 1 (bits 2..0: 0x01) -> 0x09
    s_b0[0] = 0x09;
    memcpy(&s_b0[1], nonce, BTHOME_NONCE_LEN);
    s_b0[14] = (uint8_t)((len >> 8) & 0xFF);
    s_b0[15] = (uint8_t)(len & 0xFF);

    memcpy(s_x, s_b0, AES_BLOCKLEN);
    AES_ECB_encrypt(&s_aes_ctx, s_x);

    // Process payload blocks through CBC-MAC
    size_t offset = 0;
    while (offset < len) {
        memset(s_block, 0, AES_BLOCKLEN);
        size_t chunk = (len - offset >= AES_BLOCKLEN) ? AES_BLOCKLEN : (len - offset);
        memcpy(s_block, &payload[offset], chunk);

        for (size_t i = 0; i < AES_BLOCKLEN; i++) {
            s_x[i] ^= s_block[i];
        }
        AES_ECB_encrypt(&s_aes_ctx, s_x);
        offset += AES_BLOCKLEN;
    }

    // -------------------------------------------------------------------------------------------------
    // Step 2: Generate S0 (Keystream block 0 for tag masking) and compute MIC
    // -------------------------------------------------------------------------------------------------
    s_a0[0] = 0x01; // Flags: L-1 = 1 (bits 2..0: 0x01)
    memcpy(&s_a0[1], nonce, BTHOME_NONCE_LEN);
    s_a0[14] = 0x00;
    s_a0[15] = 0x00; // Counter = 0

    memcpy(s_s0, s_a0, AES_BLOCKLEN);
    AES_ECB_encrypt(&s_aes_ctx, s_s0);

    // MIC is first 4 bytes of X XOR S0
    for (size_t i = 0; i < BTHOME_MIC_LEN; i++) {
        mic_out[i] = s_x[i] ^ s_s0[i];
    }

    // -------------------------------------------------------------------------------------------------
    // Step 3: Encrypt payload in-place using CTR mode (Counter starting at 1)
    // -------------------------------------------------------------------------------------------------
    offset = 0;
    uint16_t ctr = 1;
    while (offset < len) {
        s_ai[0] = 0x01;
        memcpy(&s_ai[1], nonce, BTHOME_NONCE_LEN);
        s_ai[14] = (uint8_t)((ctr >> 8) & 0xFF);
        s_ai[15] = (uint8_t)(ctr & 0xFF);

        memcpy(s_si, s_ai, AES_BLOCKLEN);
        AES_ECB_encrypt(&s_aes_ctx, s_si);

        size_t chunk = (len - offset >= AES_BLOCKLEN) ? AES_BLOCKLEN : (len - offset);
        for (size_t i = 0; i < chunk; i++) {
            payload[offset + i] ^= s_si[i];
        }

        ctr++;
        offset += AES_BLOCKLEN;
    }
}
