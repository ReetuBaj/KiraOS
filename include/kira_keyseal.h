#ifndef KIRA_KEYSEAL_H
#define KIRA_KEYSEAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * N128 Kira-KeySeal: Unified per-user + per-app secret sealing envelope
 * (inspired by NT LSA/DPAPI, macOS Keychain access groups, and Linux keyctl).
 * Domain-separated SHA-256 key derivation + MAC-then-verify + volatile wipe.
 * Pure ISO C11, zero static BSS, zero heap allocations.
 */

#define KIRA_KEYSEAL_MAGIC       0x4B534C31u /* "KSL1" */
#define KIRA_KEYSEAL_MAX_SECRET  128u
#define KIRA_KEYSEAL_SALT_LEN    16u
#define KIRA_KEYSEAL_TAG_LEN     32u

typedef enum {
    KIRA_KEYSEAL_OK = 0,
    KIRA_KEYSEAL_ERR_INVALID = -1,
    KIRA_KEYSEAL_ERR_BAD_MAGIC = -2,
    KIRA_KEYSEAL_ERR_AUTH_FAIL = -3,
    KIRA_KEYSEAL_ERR_SCOPE_DENY = -4
} kira_keyseal_err_t;

typedef struct {
    uint32_t magic;
    uint32_t uid;
    uint32_t app_hash;
    uint16_t secret_len;
    uint16_t flags;
    uint8_t  salt[KIRA_KEYSEAL_SALT_LEN];
    uint8_t  ciphertext[KIRA_KEYSEAL_MAX_SECRET];
    uint8_t  mac_tag[KIRA_KEYSEAL_TAG_LEN];
} kira_keyseal_blob_t;

void kira_keyseal_memzero(void *ptr, size_t len);
uint32_t kira_keyseal_hash_app_id(const char *app_id);

kira_keyseal_err_t kira_keyseal_seal(const uint8_t master_key[32],
                                     uint32_t uid,
                                     const char *app_id,
                                     const uint8_t salt[KIRA_KEYSEAL_SALT_LEN],
                                     const uint8_t *plaintext,
                                     size_t plaintext_len,
                                     kira_keyseal_blob_t *out_blob);

kira_keyseal_err_t kira_keyseal_unseal(const uint8_t master_key[32],
                                       uint32_t caller_uid,
                                       const char *caller_app_id,
                                       const kira_keyseal_blob_t *blob,
                                       uint8_t *out_plain,
                                       size_t out_cap,
                                       size_t *out_len);

int kira_keyseal_selftest(void);

#ifdef __cplusplus
}
#endif

#endif /* KIRA_KEYSEAL_H */
