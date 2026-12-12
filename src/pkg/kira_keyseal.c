#include "kira_keyseal.h"

#include <string.h>

static uint32_t rotr32(uint32_t x, uint32_t n) {
    return (x >> n) | (x << (32u - n));
}

static void sha256_transform(uint32_t st[8], const uint8_t blk[64]) {
    static const uint32_t k[64] = {
        0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u, 0x3956c25bu, 0x59f111f1u, 0x923f82a4u, 0xab1c5ed5u,
        0xd807aa98u, 0x12835b01u, 0x243185beu, 0x550c7dc3u, 0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u, 0xc19bf174u,
        0xe49b69c1u, 0xefbe4786u, 0x0fc19dc6u, 0x240ca1ccu, 0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau,
        0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u, 0xc6e00bf3u, 0xd5a79147u, 0x06ca6351u, 0x14292967u,
        0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu, 0x53380d13u, 0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u,
        0xa2bfe8a1u, 0xa81a664bu, 0xc24b8b70u, 0xc76c51a3u, 0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u,
        0x19a4c116u, 0x1e376c08u, 0x2748774cu, 0x34b0bcb5u, 0x391c0cb3u, 0x4ed8aa4au, 0x5b9cca4fu, 0x682e6ff3u,
        0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u, 0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u
    };
    uint32_t w[64];
    for (uint32_t i = 0u; i < 16u; ++i) {
        w[i] = ((uint32_t)blk[i * 4u] << 24) | ((uint32_t)blk[i * 4u + 1u] << 16) |
               ((uint32_t)blk[i * 4u + 2u] << 8) | (uint32_t)blk[i * 4u + 3u];
    }
    for (uint32_t i = 16u; i < 64u; ++i) {
        uint32_t s0 = rotr32(w[i - 15u], 7u) ^ rotr32(w[i - 15u], 18u) ^ (w[i - 15u] >> 3);
        uint32_t s1 = rotr32(w[i - 2u], 17u) ^ rotr32(w[i - 2u], 19u) ^ (w[i - 2u] >> 10);
        w[i] = w[i - 16u] + s0 + w[i - 7u] + s1;
    }
    uint32_t a = st[0], b = st[1], c = st[2], d = st[3];
    uint32_t e = st[4], f = st[5], g = st[6], h = st[7];
    for (uint32_t i = 0u; i < 64u; ++i) {
        uint32_t S1 = rotr32(e, 6u) ^ rotr32(e, 11u) ^ rotr32(e, 25u);
        uint32_t ch = (e & f) ^ ((~e) & g);
        uint32_t t1 = h + S1 + ch + k[i] + w[i];
        uint32_t S0 = rotr32(a, 2u) ^ rotr32(a, 13u) ^ rotr32(a, 22u);
        uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
        uint32_t t2 = S0 + maj;
        h = g; g = f; f = e; e = d + t1;
        d = c; c = b; b = a; a = t1 + t2;
    }
    st[0] += a; st[1] += b; st[2] += c; st[3] += d;
    st[4] += e; st[5] += f; st[6] += g; st[7] += h;
}

static void ks_sha256(const uint8_t *msg, size_t len, uint8_t out[32]) {
    uint32_t st[8] = {
        0x6a09e667u, 0xbb67ae85u, 0x3c6ef372u, 0xa54ff53au,
        0x510e527fu, 0x9b05688cu, 0x1f83d9abu, 0x5be0cd19u
    };
    uint8_t blk[64];
    size_t off = 0u;
    while (len - off >= 64u) {
        sha256_transform(st, msg + off);
        off += 64u;
    }
    size_t rem = len - off;
    memset(blk, 0, sizeof(blk));
    if (rem > 0u) {
        memcpy(blk, msg + off, rem);
    }
    blk[rem] = 0x80u;
    if (rem >= 56u) {
        sha256_transform(st, blk);
        memset(blk, 0, sizeof(blk));
    }
    uint64_t bits = (uint64_t)len * 8u;
    for (uint32_t i = 0u; i < 8u; ++i) {
        blk[63u - i] = (uint8_t)(bits >> (i * 8u));
    }
    sha256_transform(st, blk);
    for (uint32_t i = 0u; i < 8u; ++i) {
        out[i * 4u]      = (uint8_t)(st[i] >> 24);
        out[i * 4u + 1u] = (uint8_t)(st[i] >> 16);
        out[i * 4u + 2u] = (uint8_t)(st[i] >> 8);
        out[i * 4u + 3u] = (uint8_t)(st[i]);
    }
}

void kira_keyseal_memzero(void *ptr, size_t len) {
    if (ptr == NULL) {
        return;
    }
    volatile uint8_t *p = (volatile uint8_t *)ptr;
    for (size_t i = 0u; i < len; ++i) {
        p[i] = 0u;
    }
}

uint32_t kira_keyseal_hash_app_id(const char *app_id) {
    if (app_id == NULL) {
        return 0u;
    }
    uint32_t h = 2166136261u;
    for (size_t i = 0u; app_id[i] != '\0'; ++i) {
        h ^= (uint8_t)app_id[i];
        h *= 16777619u;
    }
    return h;
}

static void derive_subkey(const uint8_t master[32],
                          uint32_t uid,
                          uint32_t app_hash,
                          const uint8_t salt[KIRA_KEYSEAL_SALT_LEN],
                          uint8_t domain,
                          uint8_t out[32]) {
    uint8_t buf[32 + 4 + 4 + KIRA_KEYSEAL_SALT_LEN + 1];
    memcpy(buf, master, 32u);
    buf[32] = (uint8_t)(uid >> 24); buf[33] = (uint8_t)(uid >> 16);
    buf[34] = (uint8_t)(uid >> 8);  buf[35] = (uint8_t)(uid);
    buf[36] = (uint8_t)(app_hash >> 24); buf[37] = (uint8_t)(app_hash >> 16);
    buf[38] = (uint8_t)(app_hash >> 8);  buf[39] = (uint8_t)(app_hash);
    memcpy(buf + 40, salt, KIRA_KEYSEAL_SALT_LEN);
    buf[56] = domain;
    ks_sha256(buf, sizeof(buf), out);
    kira_keyseal_memzero(buf, sizeof(buf));
}

static void compute_tag(const uint8_t mac_key[32],
                        const kira_keyseal_blob_t *blob,
                        uint8_t out_tag[32]) {
    uint8_t buf[32 + 16 + KIRA_KEYSEAL_SALT_LEN + KIRA_KEYSEAL_MAX_SECRET];
    size_t pos = 0u;
    memcpy(buf + pos, mac_key, 32u); pos += 32u;
    buf[pos++] = (uint8_t)(blob->magic >> 24);
    buf[pos++] = (uint8_t)(blob->magic >> 16);
    buf[pos++] = (uint8_t)(blob->magic >> 8);
    buf[pos++] = (uint8_t)(blob->magic);
    buf[pos++] = (uint8_t)(blob->uid >> 24);
    buf[pos++] = (uint8_t)(blob->uid >> 16);
    buf[pos++] = (uint8_t)(blob->uid >> 8);
    buf[pos++] = (uint8_t)(blob->uid);
    buf[pos++] = (uint8_t)(blob->app_hash >> 24);
    buf[pos++] = (uint8_t)(blob->app_hash >> 16);
    buf[pos++] = (uint8_t)(blob->app_hash >> 8);
    buf[pos++] = (uint8_t)(blob->app_hash);
    buf[pos++] = (uint8_t)(blob->secret_len >> 8);
    buf[pos++] = (uint8_t)(blob->secret_len);
    buf[pos++] = (uint8_t)(blob->flags >> 8);
    buf[pos++] = (uint8_t)(blob->flags);
    memcpy(buf + pos, blob->salt, KIRA_KEYSEAL_SALT_LEN); pos += KIRA_KEYSEAL_SALT_LEN;
    memcpy(buf + pos, blob->ciphertext, blob->secret_len); pos += blob->secret_len;
    ks_sha256(buf, pos, out_tag);
    kira_keyseal_memzero(buf, sizeof(buf));
}

static void xor_keystream(const uint8_t enc_key[32],
                          const uint8_t *in,
                          uint8_t *out,
                          size_t len) {
    uint8_t ctr_in[33];
    uint8_t ks[32];
    memcpy(ctr_in, enc_key, 32u);
    size_t off = 0u;
    uint8_t blk_idx = 0u;
    while (off < len) {
        ctr_in[32] = blk_idx++;
        ks_sha256(ctr_in, sizeof(ctr_in), ks);
        size_t chunk = len - off;
        if (chunk > 32u) {
            chunk = 32u;
        }
        for (size_t i = 0u; i < chunk; ++i) {
            out[off + i] = in[off + i] ^ ks[i];
        }
        off += chunk;
    }
    kira_keyseal_memzero(ctr_in, sizeof(ctr_in));
    kira_keyseal_memzero(ks, sizeof(ks));
}

kira_keyseal_err_t kira_keyseal_seal(const uint8_t master_key[32],
                                     uint32_t uid,
                                     const char *app_id,
                                     const uint8_t salt[KIRA_KEYSEAL_SALT_LEN],
                                     const uint8_t *plaintext,
                                     size_t plaintext_len,
                                     kira_keyseal_blob_t *out_blob) {
    if (master_key == NULL || app_id == NULL || app_id[0] == '\0' ||
        salt == NULL || plaintext == NULL || out_blob == NULL ||
        plaintext_len == 0u || plaintext_len > KIRA_KEYSEAL_MAX_SECRET) {
        return KIRA_KEYSEAL_ERR_INVALID;
    }
    memset(out_blob, 0, sizeof(*out_blob));
    out_blob->magic = KIRA_KEYSEAL_MAGIC;
    out_blob->uid = uid;
    out_blob->app_hash = kira_keyseal_hash_app_id(app_id);
    out_blob->secret_len = (uint16_t)plaintext_len;
    memcpy(out_blob->salt, salt, KIRA_KEYSEAL_SALT_LEN);

    uint8_t enc_key[32];
    uint8_t mac_key[32];
    derive_subkey(master_key, uid, out_blob->app_hash, salt, 0x01u, enc_key);
    derive_subkey(master_key, uid, out_blob->app_hash, salt, 0x02u, mac_key);
    xor_keystream(enc_key, plaintext, out_blob->ciphertext, plaintext_len);
    compute_tag(mac_key, out_blob, out_blob->mac_tag);
    kira_keyseal_memzero(enc_key, sizeof(enc_key));
    kira_keyseal_memzero(mac_key, sizeof(mac_key));
    return KIRA_KEYSEAL_OK;
}

kira_keyseal_err_t kira_keyseal_unseal(const uint8_t master_key[32],
                                       uint32_t caller_uid,
                                       const char *caller_app_id,
                                       const kira_keyseal_blob_t *blob,
                                       uint8_t *out_plain,
                                       size_t out_cap,
                                       size_t *out_len) {
    if (master_key == NULL || caller_app_id == NULL || blob == NULL ||
        out_plain == NULL || out_len == NULL) {
        return KIRA_KEYSEAL_ERR_INVALID;
    }
    if (blob->magic != KIRA_KEYSEAL_MAGIC ||
        blob->secret_len == 0u || blob->secret_len > KIRA_KEYSEAL_MAX_SECRET ||
        out_cap < blob->secret_len) {
        return KIRA_KEYSEAL_ERR_BAD_MAGIC;
    }
    uint32_t caller_hash = kira_keyseal_hash_app_id(caller_app_id);
    if (blob->uid != caller_uid || blob->app_hash != caller_hash) {
        return KIRA_KEYSEAL_ERR_SCOPE_DENY;
    }
    uint8_t enc_key[32];
    uint8_t mac_key[32];
    uint8_t expect_tag[32];
    derive_subkey(master_key, caller_uid, caller_hash, blob->salt, 0x01u, enc_key);
    derive_subkey(master_key, caller_uid, caller_hash, blob->salt, 0x02u, mac_key);
    compute_tag(mac_key, blob, expect_tag);
    uint8_t diff = 0u;
    for (size_t i = 0u; i < 32u; ++i) {
        diff |= (uint8_t)(expect_tag[i] ^ blob->mac_tag[i]);
    }
    kira_keyseal_memzero(mac_key, sizeof(mac_key));
    kira_keyseal_memzero(expect_tag, sizeof(expect_tag));
    if (diff != 0u) {
        kira_keyseal_memzero(enc_key, sizeof(enc_key));
        return KIRA_KEYSEAL_ERR_AUTH_FAIL;
    }
    xor_keystream(enc_key, blob->ciphertext, out_plain, blob->secret_len);
    kira_keyseal_memzero(enc_key, sizeof(enc_key));
    *out_len = blob->secret_len;
    return KIRA_KEYSEAL_OK;
}

int kira_keyseal_selftest(void) {
    uint8_t master[32];
    uint8_t salt[KIRA_KEYSEAL_SALT_LEN];
    for (size_t i = 0u; i < 32u; ++i) { master[i] = (uint8_t)(0xA5u ^ i); }
    for (size_t i = 0u; i < KIRA_KEYSEAL_SALT_LEN; ++i) { salt[i] = (uint8_t)(0x3Cu + i); }
    const char *secret = "kira-enclave-token-v1";
    kira_keyseal_blob_t blob;
    if (kira_keyseal_seal(master, 1000u, "org.kiraos.shell", salt,
                          (const uint8_t *)secret, strlen(secret), &blob) != KIRA_KEYSEAL_OK) {
        return -1;
    }
    uint8_t out[64];
    size_t out_len = 0u;
    if (kira_keyseal_unseal(master, 1001u, "org.kiraos.shell", &blob, out, sizeof(out), &out_len) != KIRA_KEYSEAL_ERR_SCOPE_DENY) {
        return -2;
    }
    if (kira_keyseal_unseal(master, 1000u, "org.evil.app", &blob, out, sizeof(out), &out_len) != KIRA_KEYSEAL_ERR_SCOPE_DENY) {
        return -3;
    }
    if (kira_keyseal_unseal(master, 1000u, "org.kiraos.shell", &blob, out, sizeof(out), &out_len) != KIRA_KEYSEAL_OK ||
        out_len != strlen(secret) || memcmp(out, secret, out_len) != 0) {
        return -4;
    }
    blob.ciphertext[0] ^= 0x01u;
    if (kira_keyseal_unseal(master, 1000u, "org.kiraos.shell", &blob, out, sizeof(out), &out_len) != KIRA_KEYSEAL_ERR_AUTH_FAIL) {
        return -5;
    }
    kira_keyseal_memzero(out, sizeof(out));
    return 0;
}
