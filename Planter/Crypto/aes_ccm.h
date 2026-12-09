#ifndef _AES_CCM_H_
#define _AES_CCM_H_

#include <stdint.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

#define BTHOME_NONCE_LEN   13
#define BTHOME_MIC_LEN     4
#define BTHOME_KEY_LEN     16

/**
 * @brief  Encrypts payload and generates a 4-byte MIC using AES-128-CCM (BTHome v2 standard)
 * @param  key      16-byte AES key (Bindkey)
 * @param  nonce    13-byte Nonce (6B MAC + 2B UUID + 1B Header + 4B Counter)
 * @param  payload  Pointer to plaintext data (encrypted in-place)
 * @param  len      Length of plaintext payload
 * @param  mic_out  Pointer to 4-byte buffer for the calculated MIC tag
 */
void AES_CCM_Encrypt(const uint8_t *key, const uint8_t *nonce, uint8_t *payload, size_t len, uint8_t *mic_out);

#ifdef __cplusplus
}
#endif

#endif // _AES_CCM_H_
