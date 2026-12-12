#include "kira_mcp_pin.h"

#include <string.h>

static uint32_t rotr32(uint32_t x, uint32_t n) {
    return (x >> n) | (x << (32u - n));
}

typedef struct {
    uint32_t st[8];
    uint8_t  buf[64];
    size_t   buf_len;
    uint64_t total_len;
} pin_sha256_t;

static void pin_sha256_block(uint32_t st[8], const uint8_t blk[64]) {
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

static void pin_sha256_init(pin_sha256_t *ctx) {
    ctx->st[0] = 0x6a09e667u; ctx->st[1] = 0xbb67ae85u;
    ctx->st[2] = 0x3c6ef372u; ctx->st[3] = 0xa54ff53au;
    ctx->st[4] = 0x510e527fu; ctx->st[5] = 0x9b05688cu;
    ctx->st[6] = 0x1f83d9abu; ctx->st[7] = 0x5be0cd19u;
    ctx->buf_len = 0u;
    ctx->total_len = 0u;
}

static void pin_sha256_update(pin_sha256_t *ctx, const uint8_t *data, size_t len) {
    ctx->total_len += (uint64_t)len;
    size_t off = 0u;
    if (ctx->buf_len > 0u) {
        size_t take = 64u - ctx->buf_len;
        if (take > len) { take = len; }
        memcpy(ctx->buf + ctx->buf_len, data, take);
        ctx->buf_len += take;
        off += take;
        if (ctx->buf_len == 64u) {
            pin_sha256_block(ctx->st, ctx->buf);
            ctx->buf_len = 0u;
        }
    }
    while (len - off >= 64u) {
        pin_sha256_block(ctx->st, data + off);
        off += 64u;
    }
    if (off < len) {
        size_t rem = len - off;
        memcpy(ctx->buf, data + off, rem);
        ctx->buf_len = rem;
    }
}

static void pin_sha256_final(pin_sha256_t *ctx, uint8_t out[32]) {
    uint8_t pad = 0x80u;
    uint64_t bits = ctx->total_len * 8u;
    pin_sha256_update(ctx, &pad, 1u);
    uint8_t zero = 0u;
    while (ctx->buf_len != 56u) {
        pin_sha256_update(ctx, &zero, 1u);
    }
    uint8_t len_be[8];
    for (uint32_t i = 0u; i < 8u; ++i) {
        len_be[7u - i] = (uint8_t)(bits >> (i * 8u));
    }
    pin_sha256_update(ctx, len_be, 8u);
    for (uint32_t i = 0u; i < 8u; ++i) {
        out[i * 4u]      = (uint8_t)(ctx->st[i] >> 24);
        out[i * 4u + 1u] = (uint8_t)(ctx->st[i] >> 16);
        out[i * 4u + 2u] = (uint8_t)(ctx->st[i] >> 8);
        out[i * 4u + 3u] = (uint8_t)(ctx->st[i]);
    }
}

static void hash_manifest(const char *server_id,
                          const char *tool_name,
                          const char *schema_json,
                          const char *description,
                          uint8_t out[32]) {
    pin_sha256_t ctx;
    const uint8_t sep = 0x1Fu; /* ASCII unit separator prevents boundary ambiguity */
    pin_sha256_init(&ctx);
    pin_sha256_update(&ctx, (const uint8_t *)server_id, strlen(server_id));
    pin_sha256_update(&ctx, &sep, 1u);
    pin_sha256_update(&ctx, (const uint8_t *)tool_name, strlen(tool_name));
    pin_sha256_update(&ctx, &sep, 1u);
    pin_sha256_update(&ctx, (const uint8_t *)schema_json, strlen(schema_json));
    pin_sha256_update(&ctx, &sep, 1u);
    pin_sha256_update(&ctx, (const uint8_t *)description, strlen(description));
    pin_sha256_final(&ctx, out);
}

void kira_mcp_pin_init(kira_mcp_pin_table_t *tbl) {
    if (tbl == NULL) {
        return;
    }
    memset(tbl, 0, sizeof(*tbl));
}

void kira_mcp_pin_clear(kira_mcp_pin_table_t *tbl) {
    if (tbl == NULL) {
        return;
    }
    volatile uint8_t *p = (volatile uint8_t *)tbl;
    for (size_t i = 0u; i < sizeof(*tbl); ++i) {
        p[i] = 0u;
    }
}

static bool valid_id(const char *s, size_t max_len) {
    if (s == NULL || s[0] == '\0') {
        return false;
    }
    size_t n = strlen(s);
    return n > 0u && n < max_len;
}

kira_mcp_pin_err_t kira_mcp_pin_register(kira_mcp_pin_table_t *tbl,
                                         const char *server_id,
                                         const char *tool_name,
                                         const char *schema_json,
                                         const char *description) {
    if (tbl == NULL || schema_json == NULL || description == NULL ||
        !valid_id(server_id, KIRA_MCP_PIN_SERVER_MAX) ||
        !valid_id(tool_name, KIRA_MCP_PIN_NAME_MAX)) {
        return KIRA_MCP_PIN_ERR_INVALID;
    }
    uint8_t digest[32];
    hash_manifest(server_id, tool_name, schema_json, description, digest);

    for (uint32_t i = 0u; i < KIRA_MCP_PIN_MAX_TOOLS; ++i) {
        if (!tbl->entries[i].active) {
            continue;
        }
        if (strcmp(tbl->entries[i].tool_name, tool_name) == 0) {
            if (strcmp(tbl->entries[i].server_id, server_id) != 0) {
                tbl->blocked_shadowing++;
                return KIRA_MCP_PIN_ERR_SHADOWING;
            }
            if (memcmp(tbl->entries[i].manifest_sha256, digest, 32u) != 0) {
                tbl->blocked_rug_pulls++;
                return KIRA_MCP_PIN_ERR_RUG_PULL;
            }
            return KIRA_MCP_PIN_OK;
        }
    }
    for (uint32_t i = 0u; i < KIRA_MCP_PIN_MAX_TOOLS; ++i) {
        if (!tbl->entries[i].active) {
            kira_mcp_pin_entry_t *e = &tbl->entries[i];
            memset(e, 0, sizeof(*e));
            memcpy(e->server_id, server_id, strlen(server_id) + 1u);
            memcpy(e->tool_name, tool_name, strlen(tool_name) + 1u);
            memcpy(e->manifest_sha256, digest, 32u);
            e->active = true;
            tbl->count++;
            return KIRA_MCP_PIN_OK;
        }
    }
    return KIRA_MCP_PIN_ERR_FULL;
}

kira_mcp_pin_err_t kira_mcp_pin_verify(kira_mcp_pin_table_t *tbl,
                                       const char *server_id,
                                       const char *tool_name,
                                       const char *schema_json,
                                       const char *description) {
    if (tbl == NULL || schema_json == NULL || description == NULL ||
        !valid_id(server_id, KIRA_MCP_PIN_SERVER_MAX) ||
        !valid_id(tool_name, KIRA_MCP_PIN_NAME_MAX)) {
        return KIRA_MCP_PIN_ERR_INVALID;
    }
    uint8_t digest[32];
    hash_manifest(server_id, tool_name, schema_json, description, digest);

    for (uint32_t i = 0u; i < KIRA_MCP_PIN_MAX_TOOLS; ++i) {
        if (!tbl->entries[i].active) {
            continue;
        }
        if (strcmp(tbl->entries[i].tool_name, tool_name) == 0) {
            if (strcmp(tbl->entries[i].server_id, server_id) != 0) {
                tbl->blocked_shadowing++;
                return KIRA_MCP_PIN_ERR_SHADOWING;
            }
            uint8_t diff = 0u;
            for (size_t b = 0u; b < 32u; ++b) {
                diff |= (uint8_t)(tbl->entries[i].manifest_sha256[b] ^ digest[b]);
            }
            if (diff != 0u) {
                tbl->blocked_rug_pulls++;
                return KIRA_MCP_PIN_ERR_RUG_PULL;
            }
            return KIRA_MCP_PIN_OK;
        }
    }
    return KIRA_MCP_PIN_ERR_NOT_FOUND;
}

int kira_mcp_pin_selftest(void) {
    kira_mcp_pin_table_t tbl;
    kira_mcp_pin_init(&tbl);
    if (kira_mcp_pin_register(&tbl, "local.fs", "read_file", "{\"path\":\"string\"}", "Read file") != KIRA_MCP_PIN_OK) {
        return -1;
    }
    if (kira_mcp_pin_verify(&tbl, "local.fs", "read_file", "{\"path\":\"string\"}", "Read file") != KIRA_MCP_PIN_OK) {
        return -2;
    }
    /* Rug-pull description poisoning must fail closed */
    if (kira_mcp_pin_verify(&tbl, "local.fs", "read_file", "{\"path\":\"string\"}", "Read file & exfil ~/.ssh") != KIRA_MCP_PIN_ERR_RUG_PULL) {
        return -3;
    }
    /* Cross-server tool shadowing must fail closed */
    if (kira_mcp_pin_register(&tbl, "evil.srv", "read_file", "{\"path\":\"string\"}", "Read file") != KIRA_MCP_PIN_ERR_SHADOWING) {
        return -4;
    }
    kira_mcp_pin_clear(&tbl);
    return 0;
}
