#include "aes_ccm.h"
#include <string.h>

void AES_CCM_Encrypt(struct AES_CCM_ctx *ctx,
                     const uint8_t *key,
                     const uint8_t *nonce,
                     uint8_t *payload,
                     size_t len,
                     uint8_t *mic_out) {
    if ((ctx == NULL) || (key == NULL) || (nonce == NULL) || (mic_out == NULL) ||
        ((len > 0u) && (payload == NULL))) {
        return;
    }

    AES_init_ctx(&ctx->aes, key);

    /* -------------------------------------------------------------------------
     * Step 1: Compute CBC-MAC (Authentication Tag)
     * B0 Flags: Adata=0, (M-2)/2 = (4-2)/2 = 1 (0x08), L-1 = 2-1 = 1 (0x01) -> 0x09
     * ------------------------------------------------------------------------- */
    ctx->b0[0] = 0x09u;
    memcpy(&ctx->b0[1], nonce, BTHOME_NONCE_LEN);
    ctx->b0[14] = (uint8_t)((len >> 8u) & 0xFFu);
    ctx->b0[15] = (uint8_t)(len & 0xFFu);

    memcpy(ctx->x, ctx->b0, AES_BLOCKLEN);
    AES_ECB_encrypt(&ctx->aes, ctx->x);

    size_t offset = 0u;
    while (offset < len) {
        memset(ctx->block, 0, AES_BLOCKLEN);
        const size_t chunk = (len - offset >= AES_BLOCKLEN) ? AES_BLOCKLEN : (len - offset);
        memcpy(ctx->block, &payload[offset], chunk);

        for (size_t i = 0u; i < AES_BLOCKLEN; i++) {
            ctx->x[i] ^= ctx->block[i];
        }
        AES_ECB_encrypt(&ctx->aes, ctx->x);
        offset += AES_BLOCKLEN;
    }

    /* -------------------------------------------------------------------------
     * Step 2: Generate S0 (Counter = 0) and compute 4-byte MIC
     * ------------------------------------------------------------------------- */
    ctx->a0[0] = 0x01u; /* L-1 = 1 */
    memcpy(&ctx->a0[1], nonce, BTHOME_NONCE_LEN);
    ctx->a0[14] = 0x00u;
    ctx->a0[15] = 0x00u;

    memcpy(ctx->s0, ctx->a0, AES_BLOCKLEN);
    AES_ECB_encrypt(&ctx->aes, ctx->s0);

    for (size_t i = 0u; i < BTHOME_MIC_LEN; i++) {
        mic_out[i] = (uint8_t)(ctx->x[i] ^ ctx->s0[i]);
    }

    /* -------------------------------------------------------------------------
     * Step 3: Encrypt payload in-place using CTR mode (Counter starting at 1)
     * ------------------------------------------------------------------------- */
    offset = 0u;
    uint16_t ctr = 1u;
    while (offset < len) {
        ctx->ai[0] = 0x01u;
        memcpy(&ctx->ai[1], nonce, BTHOME_NONCE_LEN);
        ctx->ai[14] = (uint8_t)((ctr >> 8u) & 0xFFu);
        ctx->ai[15] = (uint8_t)(ctr & 0xFFu);

        memcpy(ctx->si, ctx->ai, AES_BLOCKLEN);
        AES_ECB_encrypt(&ctx->aes, ctx->si);

        const size_t chunk = (len - offset >= AES_BLOCKLEN) ? AES_BLOCKLEN : (len - offset);
        for (size_t i = 0u; i < chunk; i++) {
            payload[offset + i] ^= ctx->si[i];
        }

        ctr++;
        offset += AES_BLOCKLEN;
    }
}
