#ifndef _AES_CCM_H_
#define _AES_CCM_H_

#include <stdint.h>
#include <stddef.h>
#include "aes.h"

#ifdef __cplusplus
extern "C" {
#endif

#define BTHOME_NONCE_LEN   13
#define BTHOME_MIC_LEN     4
#define BTHOME_KEY_LEN     16

/**
 * @brief Caller-owned working memory for reentrant, stack-light AES-128-CCM encryption.
 */
struct AES_CCM_ctx {
    struct AES_ctx aes;
    uint8_t b0[AES_BLOCKLEN];
    uint8_t x[AES_BLOCKLEN];
    uint8_t a0[AES_BLOCKLEN];
    uint8_t s0[AES_BLOCKLEN];
    uint8_t ai[AES_BLOCKLEN];
    uint8_t si[AES_BLOCKLEN];
    uint8_t block[AES_BLOCKLEN];
};

/**
 * @brief  Reentrant AES-128-CCM encryption + 4-byte MIC generation (BTHome v2 standard).
 * @param  ctx      Caller-owned workspace (zero global state, zero large stack frames).
 * @param  key      16-byte AES key (Bindkey)
 * @param  nonce    13-byte Nonce (6B MAC + 2B UUID + 1B Header + 4B Counter)
 * @param  payload  Pointer to plaintext data (encrypted in-place)
 * @param  len      Length of plaintext payload
 * @param  mic_out  Pointer to 4-byte buffer for the calculated MIC tag
 */
void AES_CCM_Encrypt(struct AES_CCM_ctx *ctx,
                     const uint8_t *key,
                     const uint8_t *nonce,
                     uint8_t *payload,
                     size_t len,
                     uint8_t *mic_out);

#ifdef __cplusplus
}
#endif

#endif // _AES_CCM_H_
