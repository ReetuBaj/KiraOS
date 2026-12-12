/*
 * KiraOS Wave 45 Team 4 (W4 Kira-CaMeLTaint)
 * CaMeL-inspired dual-LLM capability & data-flow taint tracker for KiraMCP v2.
 *
 * Pure ISO C11 (-std=c11 -O2 -Wall -Wextra -Werror -D_FORTIFY_SOURCE=3)
 * Zero heap allocation, 0 B static mutable .bss (all state is caller-owned).
 */

#include "kira_w45_camel_taint.h"

#include <string.h>

#define KIRA_W45_CAMEL_MAGIC   0x4B434D4CU /* "KCML" */
#define KIRA_SHA256_BLOCK_LEN  64U
#define KIRA_SHA256_DIGEST_LEN 32U
#define KIRA_CAP_PAYLOAD_LEN   44U /* 16B domain + 4B val + 4B sink + 4B mask + 8B nonce + 8B exp */

/* Read-only constants (.rodata only; 0 B static mutable .bss). */
static const uint32_t KIRA_SHA256_IV[8] = {
    0x6a09e667U, 0xbb67ae85U, 0x3c6ef372U, 0xa54ff53aU,
    0x510e527fU, 0x9b05688cU, 0x1f83d9abU, 0x5be0cd19U
};

static const uint32_t KIRA_SHA256_K[64] = {
    0x428a2f98U, 0x71374491U, 0xb5c0fbcfU, 0xe9b5dba5U,
    0x3956c25bU, 0x59f111f1U, 0x923f82a4U, 0xab1c5ed5U,
    0xd807aa98U, 0x12835b01U, 0x243185beU, 0x550c7dc3U,
    0x72be5d74U, 0x80deb1feU, 0x9bdc06a7U, 0xc19bf174U,
    0xe49b69c1U, 0xefbe4786U, 0x0fc19dc6U, 0x240ca1ccU,
    0x2de92c6fU, 0x4a7484aaU, 0x5cb0a9dcU, 0x76f988daU,
    0x983e5152U, 0xa831c66dU, 0xb00327c8U, 0xbf597fc7U,
    0xc6e00bf3U, 0xd5a79147U, 0x06ca6351U, 0x14292967U,
    0x27b70a85U, 0x2e1b2138U, 0x4d2c6dfcU, 0x53380d13U,
    0x650a7354U, 0x766a0abbU, 0x81c2c92eU, 0x92722c85U,
    0xa2bfe8a1U, 0xa81a664bU, 0xc24b8b70U, 0xc76c51a3U,
    0xd192e819U, 0xd6990624U, 0xf40e3585U, 0x106aa070U,
    0x19a4c116U, 0x1e376c08U, 0x2748774cU, 0x34b0bcb5U,
    0x391c0cb3U, 0x4ed8aa4aU, 0x5b9cca4fU, 0x682e6ff3U,
    0x748f82eeU, 0x78a5636fU, 0x84c87814U, 0x8cc70208U,
    0x90befffaU, 0xa4506cebU, 0xbef9a3f7U, 0xc67178f2U
};

static const uint8_t KIRA_CAP_DOMAIN[16] = {
    'K', 'I', 'R', 'A', '-', 'W', '4', '5',
    '-', 'C', 'A', 'M', 'E', 'L', 'V', '1'
};

typedef struct kira_sha256_state {
    uint32_t h[8];
    uint64_t total_len;
    uint8_t  buf[KIRA_SHA256_BLOCK_LEN];
    size_t   buf_len;
} kira_sha256_state_t;

static uint32_t kira_rotr32(uint32_t x, uint32_t n) {
    return (x >> n) | (x << (32U - n));
}

static uint32_t kira_load_be32(const uint8_t *p) {
    return ((uint32_t)p[0] << 24) |
           ((uint32_t)p[1] << 16) |
           ((uint32_t)p[2] << 8)  |
           ((uint32_t)p[3]);
}

static void kira_store_be32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)((v >> 24) & 0xFFU);
    p[1] = (uint8_t)((v >> 16) & 0xFFU);
    p[2] = (uint8_t)((v >> 8) & 0xFFU);
    p[3] = (uint8_t)(v & 0xFFU);
}

static void kira_store_be64(uint8_t *p, uint64_t v) {
    p[0] = (uint8_t)((v >> 56) & 0xFFU);
    p[1] = (uint8_t)((v >> 48) & 0xFFU);
    p[2] = (uint8_t)((v >> 40) & 0xFFU);
    p[3] = (uint8_t)((v >> 32) & 0xFFU);
    p[4] = (uint8_t)((v >> 24) & 0xFFU);
    p[5] = (uint8_t)((v >> 16) & 0xFFU);
    p[6] = (uint8_t)((v >> 8) & 0xFFU);
    p[7] = (uint8_t)(v & 0xFFU);
}

static void kira_sha256_compress(kira_sha256_state_t *st,
                                 const uint8_t block[KIRA_SHA256_BLOCK_LEN]) {
    uint32_t w[64];
    for (size_t i = 0U; i < 16U; ++i) {
        w[i] = kira_load_be32(block + (i * 4U));
    }
    for (size_t i = 16U; i < 64U; ++i) {
        uint32_t s0 = kira_rotr32(w[i - 15U], 7U) ^
                      kira_rotr32(w[i - 15U], 18U) ^
                      (w[i - 15U] >> 3);
        uint32_t s1 = kira_rotr32(w[i - 2U], 17U) ^
                      kira_rotr32(w[i - 2U], 19U) ^
                      (w[i - 2U] >> 10);
        w[i] = w[i - 16U] + s0 + w[i - 7U] + s1;
    }

    uint32_t a = st->h[0];
    uint32_t b = st->h[1];
    uint32_t c = st->h[2];
    uint32_t d = st->h[3];
    uint32_t e = st->h[4];
    uint32_t f = st->h[5];
    uint32_t g = st->h[6];
    uint32_t h = st->h[7];

    for (size_t i = 0U; i < 64U; ++i) {
        uint32_t S1 = kira_rotr32(e, 6U) ^ kira_rotr32(e, 11U) ^ kira_rotr32(e, 25U);
        uint32_t ch = (e & f) ^ ((~e) & g);
        uint32_t temp1 = h + S1 + ch + KIRA_SHA256_K[i] + w[i];
        uint32_t S0 = kira_rotr32(a, 2U) ^ kira_rotr32(a, 13U) ^ kira_rotr32(a, 22U);
        uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
        uint32_t temp2 = S0 + maj;

        h = g;
        g = f;
        f = e;
        e = d + temp1;
        d = c;
        c = b;
        b = a;
        a = temp1 + temp2;
    }

    st->h[0] += a;
    st->h[1] += b;
    st->h[2] += c;
    st->h[3] += d;
    st->h[4] += e;
    st->h[5] += f;
    st->h[6] += g;
    st->h[7] += h;
}

static void kira_sha256_init(kira_sha256_state_t *st) {
    memcpy(st->h, KIRA_SHA256_IV, sizeof(st->h));
    st->total_len = 0U;
    st->buf_len = 0U;
    memset(st->buf, 0, sizeof(st->buf));
}

static void kira_sha256_update(kira_sha256_state_t *st,
                               const uint8_t *data,
                               size_t len) {
    size_t offset = 0U;
    st->total_len += (uint64_t)len;

    if (st->buf_len > 0U) {
        size_t need = KIRA_SHA256_BLOCK_LEN - st->buf_len;
        size_t take = (len < need) ? len : need;
        if (take > 0U) {
            memcpy(st->buf + st->buf_len, data, take);
            st->buf_len += take;
            offset += take;
        }
        if (st->buf_len == KIRA_SHA256_BLOCK_LEN) {
            kira_sha256_compress(st, st->buf);
            st->buf_len = 0U;
        }
    }

    while ((len - offset) >= KIRA_SHA256_BLOCK_LEN) {
        kira_sha256_compress(st, data + offset);
        offset += KIRA_SHA256_BLOCK_LEN;
    }

    if (offset < len) {
        size_t rem = len - offset;
        memcpy(st->buf, data + offset, rem);
        st->buf_len = rem;
    }
}

static void kira_sha256_final(kira_sha256_state_t *st,
                              uint8_t out[KIRA_SHA256_DIGEST_LEN]) {
    uint64_t bit_len = st->total_len * 8U;
    st->buf[st->buf_len++] = 0x80U;

    if (st->buf_len > 56U) {
        memset(st->buf + st->buf_len, 0, KIRA_SHA256_BLOCK_LEN - st->buf_len);
        kira_sha256_compress(st, st->buf);
        st->buf_len = 0U;
    }

    memset(st->buf + st->buf_len, 0, 56U - st->buf_len);
    kira_store_be64(st->buf + 56U, bit_len);
    kira_sha256_compress(st, st->buf);

    for (size_t i = 0U; i < 8U; ++i) {
        kira_store_be32(out + (i * 4U), st->h[i]);
    }
}

static void kira_hmac_sha256(const uint8_t key[KIRA_W45_CAMEL_KEY_LEN],
                             const uint8_t *msg,
                             size_t msg_len,
                             uint8_t out[KIRA_SHA256_DIGEST_LEN]) {
    uint8_t ipad[KIRA_SHA256_BLOCK_LEN];
    uint8_t opad[KIRA_SHA256_BLOCK_LEN];
    uint8_t inner[KIRA_SHA256_DIGEST_LEN];
    kira_sha256_state_t st;

    for (size_t i = 0U; i < KIRA_SHA256_BLOCK_LEN; ++i) {
        uint8_t k = (i < KIRA_W45_CAMEL_KEY_LEN) ? key[i] : 0U;
        ipad[i] = (uint8_t)(k ^ 0x36U);
        opad[i] = (uint8_t)(k ^ 0x5cU);
    }

    kira_sha256_init(&st);
    kira_sha256_update(&st, ipad, sizeof(ipad));
    kira_sha256_update(&st, msg, msg_len);
    kira_sha256_final(&st, inner);

    kira_sha256_init(&st);
    kira_sha256_update(&st, opad, sizeof(opad));
    kira_sha256_update(&st, inner, sizeof(inner));
    kira_sha256_final(&st, out);
}

static bool kira_ct_memeq(const uint8_t *a, const uint8_t *b, size_t len) {
    uint8_t diff = 0U;
    for (size_t i = 0U; i < len; ++i) {
        diff |= (uint8_t)(a[i] ^ b[i]);
    }
    return diff == 0U;
}

static bool kira_is_valid_sink(kira_w45_sink_class_t sink) {
    switch (sink) {
        case KIRA_SINK_READ_ONLY:
        case KIRA_SINK_EXEC_SHELL:
        case KIRA_SINK_NET_EGRESS:
        case KIRA_SINK_APPLE_TCC_KEYCHAIN:
            return true;
        default:
            return false;
    }
}

static bool kira_is_ctx_ready(const kira_w45_camel_ctx_t *ctx) {
    return (ctx != NULL) && (ctx->magic == KIRA_W45_CAMEL_MAGIC);
}

static const kira_w45_camel_val_t *kira_find_val(const kira_w45_camel_ctx_t *ctx,
                                                 uint32_t val_id) {
    if (val_id == KIRA_W45_CAMEL_INVALID_VAL_ID) {
        return NULL;
    }
    for (size_t i = 0U; i < KIRA_W45_CAMEL_MAX_VALUES; ++i) {
        if ((ctx->values[i].in_use != 0U) && (ctx->values[i].id == val_id)) {
            return &ctx->values[i];
        }
    }
    return NULL;
}

static void kira_encode_cap_payload(uint32_t val_id,
                                    uint32_t sink,
                                    uint32_t approved_taint_mask,
                                    uint64_t nonce,
                                    uint64_t expires_tick,
                                    uint8_t out[KIRA_CAP_PAYLOAD_LEN]) {
    memcpy(out, KIRA_CAP_DOMAIN, sizeof(KIRA_CAP_DOMAIN));
    kira_store_be32(out + 16U, val_id);
    kira_store_be32(out + 20U, sink);
    kira_store_be32(out + 24U, approved_taint_mask);
    kira_store_be64(out + 28U, nonce);
    kira_store_be64(out + 36U, expires_tick);
}

static int kira_register_internal(kira_w45_camel_ctx_t *ctx,
                                  uint32_t taint_mask,
                                  uint32_t parent_a,
                                  uint32_t parent_b,
                                  uint32_t *out_val_id) {
    if (!kira_is_ctx_ready(ctx)) {
        return KIRA_CAMEL_DENY_UNINITIALIZED;
    }
    if (out_val_id == NULL) {
        return KIRA_CAMEL_DENY_INVALID_ARG;
    }
    if ((taint_mask == KIRA_TAINT_NONE) ||
        ((taint_mask & ~KIRA_TAINT_VALID_MASK) != 0U)) {
        return KIRA_CAMEL_DENY_UNTRUSTED_PROVENANCE;
    }

    for (size_t i = 0U; i < KIRA_W45_CAMEL_MAX_VALUES; ++i) {
        if (ctx->values[i].in_use == 0U) {
            if (ctx->next_id == KIRA_W45_CAMEL_INVALID_VAL_ID) {
                ctx->next_id = 1U;
            }
            uint32_t assigned = ctx->next_id++;
            ctx->values[i].id = assigned;
            ctx->values[i].taint_mask = taint_mask;
            ctx->values[i].parent_a = parent_a;
            ctx->values[i].parent_b = parent_b;
            ctx->values[i].in_use = 1U;
            ctx->count++;
            *out_val_id = assigned;
            return KIRA_CAMEL_ALLOW;
        }
    }

    return KIRA_CAMEL_DENY_TABLE_FULL;
}

int kira_w45_camel_init(kira_w45_camel_ctx_t *ctx,
                        const uint8_t *user_cap_key,
                        size_t key_len) {
    if (ctx == NULL) {
        return KIRA_CAMEL_DENY_INVALID_ARG;
    }
    if ((user_cap_key == NULL) && (key_len > 0U)) {
        return KIRA_CAMEL_DENY_INVALID_ARG;
    }

    memset(ctx, 0, sizeof(*ctx));
    ctx->magic = KIRA_W45_CAMEL_MAGIC;
    ctx->next_id = 1U;

    if ((user_cap_key != NULL) && (key_len > 0U)) {
        if (key_len <= KIRA_W45_CAMEL_KEY_LEN) {
            memcpy(ctx->user_cap_key, user_cap_key, key_len);
        } else {
            kira_sha256_state_t st;
            kira_sha256_init(&st);
            kira_sha256_update(&st, user_cap_key, key_len);
            kira_sha256_final(&st, ctx->user_cap_key);
        }
        ctx->has_cap_key = 1U;
    }

    return KIRA_CAMEL_ALLOW;
}

int kira_w45_camel_register_val(kira_w45_camel_ctx_t *ctx,
                                uint32_t taint_mask,
                                uint32_t *out_val_id) {
    return kira_register_internal(ctx,
                                  taint_mask,
                                  KIRA_W45_CAMEL_INVALID_VAL_ID,
                                  KIRA_W45_CAMEL_INVALID_VAL_ID,
                                  out_val_id);
}

uint32_t kira_w45_camel_merge_taint(uint32_t a, uint32_t b) {
    return a | b;
}

int kira_w45_camel_derive_val(kira_w45_camel_ctx_t *ctx,
                              uint32_t val_a,
                              uint32_t val_b,
                              uint32_t *out_val_id) {
    if (!kira_is_ctx_ready(ctx)) {
        return KIRA_CAMEL_DENY_UNINITIALIZED;
    }
    if (out_val_id == NULL) {
        return KIRA_CAMEL_DENY_INVALID_ARG;
    }

    const kira_w45_camel_val_t *va = kira_find_val(ctx, val_a);
    const kira_w45_camel_val_t *vb = kira_find_val(ctx, val_b);
    if ((va == NULL) || (vb == NULL)) {
        return KIRA_CAMEL_DENY_UNKNOWN_VALUE;
    }

    uint32_t merged = kira_w45_camel_merge_taint(va->taint_mask, vb->taint_mask);
    return kira_register_internal(ctx, merged, val_a, val_b, out_val_id);
}

int kira_w45_camel_get_taint(const kira_w45_camel_ctx_t *ctx,
                             uint32_t val_id,
                             uint32_t *out_taint_mask) {
    if (!kira_is_ctx_ready(ctx)) {
        return KIRA_CAMEL_DENY_UNINITIALIZED;
    }
    if (out_taint_mask == NULL) {
        return KIRA_CAMEL_DENY_INVALID_ARG;
    }

    const kira_w45_camel_val_t *val = kira_find_val(ctx, val_id);
    if (val == NULL) {
        return KIRA_CAMEL_DENY_UNKNOWN_VALUE;
    }

    *out_taint_mask = val->taint_mask;
    return KIRA_CAMEL_ALLOW;
}

int kira_w45_camel_sign_cap_token(const kira_w45_camel_ctx_t *ctx,
                                  uint32_t val_id,
                                  kira_w45_sink_class_t sink,
                                  uint32_t approved_taint_mask,
                                  uint64_t nonce,
                                  uint64_t expires_tick,
                                  kira_w45_camel_cap_token_t *out_token) {
    if (!kira_is_ctx_ready(ctx)) {
        return KIRA_CAMEL_DENY_UNINITIALIZED;
    }
    if ((out_token == NULL) || (ctx->has_cap_key == 0U)) {
        return KIRA_CAMEL_DENY_INVALID_CAP_TOKEN;
    }
    if (!kira_is_valid_sink(sink)) {
        return KIRA_CAMEL_DENY_UNKNOWN_SINK;
    }
    if ((approved_taint_mask == KIRA_TAINT_NONE) ||
        ((approved_taint_mask & ~KIRA_TAINT_VALID_MASK) != 0U)) {
        return KIRA_CAMEL_DENY_INVALID_ARG;
    }
    if ((sink == KIRA_SINK_NET_EGRESS) &&
        ((approved_taint_mask & (uint32_t)KIRA_TAINT_SECRET_VAULT) != 0U)) {
        return KIRA_CAMEL_DENY_SECRET_EGRESS;
    }
    const kira_w45_camel_val_t *val = kira_find_val(ctx, val_id);
    if (val == NULL) {
        return KIRA_CAMEL_DENY_UNKNOWN_VALUE;
    }
    if ((sink == KIRA_SINK_NET_EGRESS) &&
        ((val->taint_mask & (uint32_t)KIRA_TAINT_SECRET_VAULT) != 0U)) {
        return KIRA_CAMEL_DENY_SECRET_EGRESS;
    }

    uint8_t payload[KIRA_CAP_PAYLOAD_LEN];
    kira_encode_cap_payload(val_id,
                            (uint32_t)sink,
                            approved_taint_mask,
                            nonce,
                            expires_tick,
                            payload);

    memset(out_token, 0, sizeof(*out_token));
    out_token->val_id = val_id;
    out_token->sink = (uint32_t)sink;
    out_token->approved_taint_mask = approved_taint_mask;
    out_token->nonce = nonce;
    out_token->expires_tick = expires_tick;
    kira_hmac_sha256(ctx->user_cap_key,
                     payload,
                     sizeof(payload),
                     out_token->signature);
    return KIRA_CAMEL_ALLOW;
}

static bool kira_verify_cap_token(const kira_w45_camel_ctx_t *ctx,
                                  uint32_t val_id,
                                  kira_w45_sink_class_t sink,
                                  uint32_t required_untrusted_bits,
                                  const kira_w45_camel_cap_token_t *cap_token) {
    if ((ctx->has_cap_key == 0U) || (cap_token == NULL)) {
        return false;
    }
    if ((cap_token->val_id != val_id) ||
        (cap_token->sink != (uint32_t)sink)) {
        return false;
    }
    if ((cap_token->approved_taint_mask & required_untrusted_bits) !=
        required_untrusted_bits) {
        return false;
    }
    if ((cap_token->expires_tick != 0U) &&
        (ctx->current_tick > cap_token->expires_tick)) {
        return false;
    }

    uint8_t payload[KIRA_CAP_PAYLOAD_LEN];
    uint8_t expected_sig[KIRA_SHA256_DIGEST_LEN];
    kira_encode_cap_payload(cap_token->val_id,
                            cap_token->sink,
                            cap_token->approved_taint_mask,
                            cap_token->nonce,
                            cap_token->expires_tick,
                            payload);
    kira_hmac_sha256(ctx->user_cap_key, payload, sizeof(payload), expected_sig);

    return kira_ct_memeq(expected_sig,
                         cap_token->signature,
                         KIRA_W45_CAMEL_CAP_SIG_LEN);
}

int kira_w45_camel_check_sink(kira_w45_camel_ctx_t *ctx,
                              uint32_t val_id,
                              kira_w45_sink_class_t sink,
                              const kira_w45_camel_cap_token_t *cap_token) {
    if (!kira_is_ctx_ready(ctx)) {
        return KIRA_CAMEL_DENY_UNINITIALIZED;
    }
    if (!kira_is_valid_sink(sink)) {
        ctx->denied_count++;
        return KIRA_CAMEL_DENY_UNKNOWN_SINK;
    }

    const kira_w45_camel_val_t *val = kira_find_val(ctx, val_id);
    if (val == NULL) {
        ctx->denied_count++;
        return KIRA_CAMEL_DENY_UNKNOWN_VALUE;
    }

    uint32_t taint = val->taint_mask;
    if ((taint == KIRA_TAINT_NONE) ||
        ((taint & ~KIRA_TAINT_VALID_MASK) != 0U)) {
        ctx->denied_count++;
        return KIRA_CAMEL_DENY_UNTRUSTED_PROVENANCE;
    }

    /* Absolute fail-closed rule: SECRET_VAULT MUST ALWAYS be denied at NET_EGRESS. */
    if ((sink == KIRA_SINK_NET_EGRESS) &&
        ((taint & (uint32_t)KIRA_TAINT_SECRET_VAULT) != 0U)) {
        ctx->denied_count++;
        return KIRA_CAMEL_DENY_SECRET_EGRESS;
    }

    if (sink == KIRA_SINK_READ_ONLY) {
        ctx->allowed_count++;
        return KIRA_CAMEL_ALLOW;
    }

    /* Privileged sinks: EXEC_SHELL, NET_EGRESS, APPLE_TCC_KEYCHAIN. */
    uint32_t untrusted_bits = taint & KIRA_TAINT_UNTRUSTED_MASK;
    if (untrusted_bits != 0U) {
        if (cap_token == NULL) {
            ctx->denied_count++;
            return KIRA_CAMEL_DENY_UNTRUSTED_SINK;
        }
        if (!kira_verify_cap_token(ctx, val_id, sink, untrusted_bits, cap_token)) {
            ctx->denied_count++;
            return KIRA_CAMEL_DENY_INVALID_CAP_TOKEN;
        }
    }

    ctx->allowed_count++;
    return KIRA_CAMEL_ALLOW;
}

int kira_w45_camel_selftest(void) {
    static const uint8_t test_key[32] = {
        0x4B, 0x69, 0x72, 0x61, 0x4F, 0x53, 0x2D, 0x57,
        0x34, 0x35, 0x2D, 0x43, 0x61, 0x4D, 0x65, 0x4C,
        0x2D, 0x54, 0x61, 0x69, 0x6E, 0x74, 0x2D, 0x4B,
        0x65, 0x79, 0x2D, 0x32, 0x30, 0x32, 0x36, 0x21
    };

    kira_w45_camel_ctx_t ctx;
    memset(&ctx, 0, sizeof(ctx));

    /* 1. Uninitialized context must fail closed. */
    if (kira_w45_camel_check_sink(&ctx, 1U, KIRA_SINK_READ_ONLY, NULL) !=
        KIRA_CAMEL_DENY_UNINITIALIZED) {
        return -1;
    }

    /* 2. Valid initialization. */
    if (kira_w45_camel_init(&ctx, test_key, sizeof(test_key)) != KIRA_CAMEL_ALLOW) {
        return -2;
    }
    ctx.current_tick = 100U;

    /* 3. Register provenance values. */
    uint32_t v_user = 0U;
    uint32_t v_tool = 0U;
    uint32_t v_web = 0U;
    uint32_t v_secret = 0U;

    if (kira_w45_camel_register_val(&ctx, KIRA_TAINT_USER_TRUSTED, &v_user) != KIRA_CAMEL_ALLOW ||
        kira_w45_camel_register_val(&ctx, KIRA_TAINT_TOOL_UNTRUSTED, &v_tool) != KIRA_CAMEL_ALLOW ||
        kira_w45_camel_register_val(&ctx, KIRA_TAINT_WEB_UNTRUSTED, &v_web) != KIRA_CAMEL_ALLOW ||
        kira_w45_camel_register_val(&ctx, KIRA_TAINT_SECRET_VAULT, &v_secret) != KIRA_CAMEL_ALLOW) {
        return -3;
    }

    /* 4. USER_TRUSTED allowed at all 4 sinks. */
    if (kira_w45_camel_check_sink(&ctx, v_user, KIRA_SINK_READ_ONLY, NULL) != KIRA_CAMEL_ALLOW ||
        kira_w45_camel_check_sink(&ctx, v_user, KIRA_SINK_EXEC_SHELL, NULL) != KIRA_CAMEL_ALLOW ||
        kira_w45_camel_check_sink(&ctx, v_user, KIRA_SINK_NET_EGRESS, NULL) != KIRA_CAMEL_ALLOW ||
        kira_w45_camel_check_sink(&ctx, v_user, KIRA_SINK_APPLE_TCC_KEYCHAIN, NULL) != KIRA_CAMEL_ALLOW) {
        return -4;
    }

    /* 5. TOOL_UNTRUSTED & WEB_UNTRUSTED allowed at READ_ONLY, denied at privileged sinks. */
    if (kira_w45_camel_check_sink(&ctx, v_tool, KIRA_SINK_READ_ONLY, NULL) != KIRA_CAMEL_ALLOW ||
        kira_w45_camel_check_sink(&ctx, v_web, KIRA_SINK_READ_ONLY, NULL) != KIRA_CAMEL_ALLOW) {
        return -5;
    }
    if (kira_w45_camel_check_sink(&ctx, v_tool, KIRA_SINK_EXEC_SHELL, NULL) != KIRA_CAMEL_DENY_UNTRUSTED_SINK ||
        kira_w45_camel_check_sink(&ctx, v_tool, KIRA_SINK_NET_EGRESS, NULL) != KIRA_CAMEL_DENY_UNTRUSTED_SINK ||
        kira_w45_camel_check_sink(&ctx, v_tool, KIRA_SINK_APPLE_TCC_KEYCHAIN, NULL) != KIRA_CAMEL_DENY_UNTRUSTED_SINK ||
        kira_w45_camel_check_sink(&ctx, v_web, KIRA_SINK_EXEC_SHELL, NULL) != KIRA_CAMEL_DENY_UNTRUSTED_SINK ||
        kira_w45_camel_check_sink(&ctx, v_web, KIRA_SINK_NET_EGRESS, NULL) != KIRA_CAMEL_DENY_UNTRUSTED_SINK ||
        kira_w45_camel_check_sink(&ctx, v_web, KIRA_SINK_APPLE_TCC_KEYCHAIN, NULL) != KIRA_CAMEL_DENY_UNTRUSTED_SINK) {
        return -6;
    }

    /* 6. Monotonic taint propagation via merge_taint (bitwise OR) and derive_val. */
    uint32_t merged_mask = kira_w45_camel_merge_taint(KIRA_TAINT_USER_TRUSTED, KIRA_TAINT_WEB_UNTRUSTED);
    if (merged_mask != ((uint32_t)KIRA_TAINT_USER_TRUSTED | (uint32_t)KIRA_TAINT_WEB_UNTRUSTED)) {
        return -7;
    }
    uint32_t v_user_web = 0U;
    if (kira_w45_camel_derive_val(&ctx, v_user, v_web, &v_user_web) != KIRA_CAMEL_ALLOW) {
        return -8;
    }
    uint32_t queried_taint = 0U;
    if (kira_w45_camel_get_taint(&ctx, v_user_web, &queried_taint) != KIRA_CAMEL_ALLOW ||
        queried_taint != merged_mask) {
        return -9;
    }
    if (kira_w45_camel_check_sink(&ctx, v_user_web, KIRA_SINK_EXEC_SHELL, NULL) !=
        KIRA_CAMEL_DENY_UNTRUSTED_SINK) {
        return -10;
    }

    /* 7. Signed user capability token allows untrusted value at approved sink. */
    kira_w45_camel_cap_token_t tok;
    if (kira_w45_camel_sign_cap_token(&ctx,
                                      v_user_web,
                                      KIRA_SINK_EXEC_SHELL,
                                      KIRA_TAINT_WEB_UNTRUSTED,
                                      1001U,
                                      200U,
                                      &tok) != KIRA_CAMEL_ALLOW) {
        return -11;
    }
    if (kira_w45_camel_check_sink(&ctx, v_user_web, KIRA_SINK_EXEC_SHELL, &tok) !=
        KIRA_CAMEL_ALLOW) {
        return -12;
    }

    /* 8. Token scoped to EXEC_SHELL must fail at NET_EGRESS & APPLE_TCC_KEYCHAIN. */
    if (kira_w45_camel_check_sink(&ctx, v_user_web, KIRA_SINK_NET_EGRESS, &tok) !=
        KIRA_CAMEL_DENY_INVALID_CAP_TOKEN ||
        kira_w45_camel_check_sink(&ctx, v_user_web, KIRA_SINK_APPLE_TCC_KEYCHAIN, &tok) !=
        KIRA_CAMEL_DENY_INVALID_CAP_TOKEN) {
        return -13;
    }

    /* 9. Tampered token signature must fail closed. */
    kira_w45_camel_cap_token_t bad_tok = tok;
    bad_tok.signature[0] ^= 0x01U;
    if (kira_w45_camel_check_sink(&ctx, v_user_web, KIRA_SINK_EXEC_SHELL, &bad_tok) !=
        KIRA_CAMEL_DENY_INVALID_CAP_TOKEN) {
        return -14;
    }

    /* 10. Expired token must fail closed. */
    ctx.current_tick = 201U;
    if (kira_w45_camel_check_sink(&ctx, v_user_web, KIRA_SINK_EXEC_SHELL, &tok) !=
        KIRA_CAMEL_DENY_INVALID_CAP_TOKEN) {
        return -15;
    }
    ctx.current_tick = 100U;

    /* 11. SECRET_VAULT MUST ALWAYS be denied at NET_EGRESS (even merged or with token). */
    uint32_t v_user_secret = 0U;
    if (kira_w45_camel_derive_val(&ctx, v_user, v_secret, &v_user_secret) != KIRA_CAMEL_ALLOW) {
        return -16;
    }
    if (kira_w45_camel_check_sink(&ctx, v_secret, KIRA_SINK_NET_EGRESS, NULL) !=
        KIRA_CAMEL_DENY_SECRET_EGRESS ||
        kira_w45_camel_check_sink(&ctx, v_user_secret, KIRA_SINK_NET_EGRESS, &tok) !=
        KIRA_CAMEL_DENY_SECRET_EGRESS) {
        return -17;
    }
    if (kira_w45_camel_sign_cap_token(&ctx,
                                      v_secret,
                                      KIRA_SINK_NET_EGRESS,
                                      KIRA_TAINT_SECRET_VAULT,
                                      1002U,
                                      200U,
                                      &tok) != KIRA_CAMEL_DENY_SECRET_EGRESS) {
        return -18;
    }
    /* SECRET_VAULT without untrusted taint is still allowed at READ_ONLY and KEYCHAIN. */
    if (kira_w45_camel_check_sink(&ctx, v_user_secret, KIRA_SINK_READ_ONLY, NULL) != KIRA_CAMEL_ALLOW ||
        kira_w45_camel_check_sink(&ctx, v_user_secret, KIRA_SINK_APPLE_TCC_KEYCHAIN, NULL) != KIRA_CAMEL_ALLOW) {
        return -19;
    }

    /* 12. Unknown value ID and invalid sink class fail closed. */
    if (kira_w45_camel_check_sink(&ctx, 9999U, KIRA_SINK_READ_ONLY, NULL) !=
        KIRA_CAMEL_DENY_UNKNOWN_VALUE) {
        return -20;
    }
    if (kira_w45_camel_check_sink(&ctx, v_user, (kira_w45_sink_class_t)99, NULL) !=
        KIRA_CAMEL_DENY_UNKNOWN_SINK) {
        return -21;
    }

    /* 13. Keyless context denies any capability token. */
    kira_w45_camel_ctx_t keyless_ctx;
    uint32_t v_keyless_tool = 0U;
    if (kira_w45_camel_init(&keyless_ctx, NULL, 0U) != KIRA_CAMEL_ALLOW ||
        kira_w45_camel_register_val(&keyless_ctx, KIRA_TAINT_TOOL_UNTRUSTED, &v_keyless_tool) != KIRA_CAMEL_ALLOW ||
        kira_w45_camel_check_sink(&keyless_ctx, v_keyless_tool, KIRA_SINK_EXEC_SHELL, &tok) !=
        KIRA_CAMEL_DENY_INVALID_CAP_TOKEN) {
        return -22;
    }

    /* 14. Table capacity boundary fails closed. */
    kira_w45_camel_ctx_t full_ctx;
    if (kira_w45_camel_init(&full_ctx, NULL, 0U) != KIRA_CAMEL_ALLOW) {
        return -23;
    }
    for (uint32_t i = 0U; i < KIRA_W45_CAMEL_MAX_VALUES; ++i) {
        uint32_t id = 0U;
        if (kira_w45_camel_register_val(&full_ctx, KIRA_TAINT_USER_TRUSTED, &id) !=
            KIRA_CAMEL_ALLOW) {
            return -24;
        }
    }
    uint32_t overflow_id = 0U;
    if (kira_w45_camel_register_val(&full_ctx, KIRA_TAINT_USER_TRUSTED, &overflow_id) !=
        KIRA_CAMEL_DENY_TABLE_FULL) {
        return -25;
    }

    return 0;
}
