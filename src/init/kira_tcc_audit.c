#include "kira_tcc_audit.h"

#include <string.h>

#define KIRA_TCC_FNV1A_OFFSET 0xcbf29ce484222325ULL
#define KIRA_TCC_FNV1A_PRIME  0x100000001b3ULL
#define KIRA_TCC_GENESIS_HASH 0x4b49524154434331ULL /* "KIRATCC1" */

static uint64_t kira_tcc_fnv1a_bytes(uint64_t h, const uint8_t *data, size_t len) {
    size_t i;
    for (i = 0u; i < len; ++i) {
        h ^= (uint64_t)data[i];
        h *= KIRA_TCC_FNV1A_PRIME;
    }
    return h;
}

static uint64_t kira_tcc_fnv1a_u32(uint64_t h, uint32_t v) {
    uint8_t buf[4];
    buf[0] = (uint8_t)(v & 0xffu);
    buf[1] = (uint8_t)((v >> 8) & 0xffu);
    buf[2] = (uint8_t)((v >> 16) & 0xffu);
    buf[3] = (uint8_t)((v >> 24) & 0xffu);
    return kira_tcc_fnv1a_bytes(h, buf, sizeof(buf));
}

static uint64_t kira_tcc_fnv1a_u64(uint64_t h, uint64_t v) {
    uint8_t buf[8];
    buf[0] = (uint8_t)(v & 0xffu);
    buf[1] = (uint8_t)((v >> 8) & 0xffu);
    buf[2] = (uint8_t)((v >> 16) & 0xffu);
    buf[3] = (uint8_t)((v >> 24) & 0xffu);
    buf[4] = (uint8_t)((v >> 32) & 0xffu);
    buf[5] = (uint8_t)((v >> 40) & 0xffu);
    buf[6] = (uint8_t)((v >> 48) & 0xffu);
    buf[7] = (uint8_t)((v >> 56) & 0xffu);
    return kira_tcc_fnv1a_bytes(h, buf, sizeof(buf));
}

static uint64_t kira_tcc_mix64(uint64_t h) {
    h ^= h >> 30;
    h *= 0xbf58476d1ce4e5b9ULL;
    h ^= h >> 27;
    h *= 0x94d049bb133111ebULL;
    h ^= h >> 31;
    return h;
}

static uint64_t kira_tcc_hash_record(const kira_tcc_audit_rec_t *rec) {
    uint64_t h = KIRA_TCC_FNV1A_OFFSET;
    h = kira_tcc_fnv1a_u64(h, rec->seq);
    h = kira_tcc_fnv1a_u64(h, rec->prev_hash);
    h = kira_tcc_fnv1a_u64(h, rec->rev_gen);
    h = kira_tcc_fnv1a_u64(h, rec->expires_ms);
    h = kira_tcc_fnv1a_u32(h, rec->uid);
    h = kira_tcc_fnv1a_u32(h, rec->perm_mask);
    h = kira_tcc_fnv1a_u32(h, rec->event_type);
    h = kira_tcc_fnv1a_bytes(h, (const uint8_t *)rec->app_id, KIRA_TCC_APP_ID_MAX);
    return kira_tcc_mix64(h);
}

static int kira_tcc_valid_app_id(const char *app_id, size_t *out_len) {
    size_t i;
    if (app_id == NULL || app_id[0] == '\0') {
        return 0;
    }
    for (i = 0u; i < KIRA_TCC_APP_ID_MAX; ++i) {
        if (app_id[i] == '\0') {
            if (out_len != NULL) {
                *out_len = i;
            }
            return 1;
        }
    }
    return 0;
}

static int kira_tcc_find_grant(const kira_tcc_broker_t *b, uint32_t uid,
                               const char *app_id, size_t app_len) {
    uint32_t i;
    for (i = 0u; i < KIRA_TCC_MAX_GRANTS; ++i) {
        if (b->grants[i].in_use != 0u &&
            b->grants[i].uid == uid &&
            b->grants[i].app_id[app_len] == '\0' &&
            memcmp(b->grants[i].app_id, app_id, app_len) == 0) {
            return (int)i;
        }
    }
    return -1;
}

static void kira_tcc_append_audit(kira_tcc_broker_t *b, uint32_t event_type,
                                  uint32_t uid, const char *app_id, size_t app_len,
                                  uint32_t perm_mask, uint64_t rev_gen,
                                  uint64_t expires_ms) {
    uint64_t next_seq = b->audit_seq + 1u;
    uint32_t slot = (uint32_t)((next_seq - 1u) % KIRA_TCC_AUDIT_RING);
    kira_tcc_audit_rec_t *rec = &b->audit[slot];

    if (b->audit_count == KIRA_TCC_AUDIT_RING) {
        /* Overwriting oldest record; advance chain base to its hash */
        b->chain_base_hash = rec->hash;
    } else {
        b->audit_count += 1u;
    }

    memset(rec, 0, sizeof(*rec));
    rec->seq = next_seq;
    rec->prev_hash = b->chain_head_hash;
    rec->rev_gen = rev_gen;
    rec->expires_ms = expires_ms;
    rec->uid = uid;
    rec->perm_mask = perm_mask;
    rec->event_type = event_type;
    memcpy(rec->app_id, app_id, app_len);
    rec->app_id[app_len] = '\0';
    rec->hash = kira_tcc_hash_record(rec);

    b->audit_seq = next_seq;
    b->chain_head_hash = rec->hash;
}

int kira_tcc_init(kira_tcc_broker_t *b) {
    if (b == NULL) {
        return KIRA_TCC_ERR_INVAL;
    }
    memset(b, 0, sizeof(*b));
    b->global_rev_gen = 1u;
    b->chain_head_hash = KIRA_TCC_GENESIS_HASH;
    b->chain_base_hash = KIRA_TCC_GENESIS_HASH;
    b->initialized = 1u;
    return KIRA_TCC_OK;
}

int kira_tcc_grant(kira_tcc_broker_t *b, uint32_t uid, const char *app_id,
                   uint32_t perm_mask, uint64_t expires_ms, uint64_t *out_rev_gen) {
    size_t app_len = 0u;
    int idx;
    kira_tcc_grant_t *entry = NULL;

    if (b == NULL || b->initialized != 1u) {
        return KIRA_TCC_ERR_INVAL;
    }
    if (!kira_tcc_valid_app_id(app_id, &app_len)) {
        return KIRA_TCC_ERR_INVAL;
    }
    if (perm_mask == 0u || (perm_mask & ~KIRA_TCC_PERM_ALL) != 0u) {
        return KIRA_TCC_ERR_INVAL;
    }

    idx = kira_tcc_find_grant(b, uid, app_id, app_len);
    if (idx >= 0) {
        entry = &b->grants[idx];
        entry->perm_mask |= perm_mask;
        entry->expires_ms = expires_ms;
    } else {
        uint32_t i;
        for (i = 0u; i < KIRA_TCC_MAX_GRANTS; ++i) {
            if (b->grants[i].in_use == 0u) {
                entry = &b->grants[i];
                break;
            }
        }
        if (entry == NULL) {
            return KIRA_TCC_ERR_FULL;
        }
        memset(entry, 0, sizeof(*entry));
        entry->in_use = 1u;
        entry->uid = uid;
        entry->perm_mask = perm_mask;
        entry->expires_ms = expires_ms;
        memcpy(entry->app_id, app_id, app_len);
        entry->app_id[app_len] = '\0';
    }

    b->global_rev_gen += 1u;
    entry->rev_gen = b->global_rev_gen;

    kira_tcc_append_audit(b, KIRA_TCC_EVT_GRANT, uid, app_id, app_len,
                          perm_mask, entry->rev_gen, expires_ms);

    if (out_rev_gen != NULL) {
        *out_rev_gen = entry->rev_gen;
    }
    return KIRA_TCC_OK;
}

int kira_tcc_check(const kira_tcc_broker_t *b, uint32_t uid, const char *app_id,
                   uint32_t perm_bit, uint64_t now_ms, uint64_t client_rev_gen) {
    size_t app_len = 0u;
    int idx;
    const kira_tcc_grant_t *entry;

    if (b == NULL || b->initialized != 1u) {
        return KIRA_TCC_ERR_INVAL;
    }
    if (!kira_tcc_valid_app_id(app_id, &app_len)) {
        return KIRA_TCC_ERR_INVAL;
    }
    /* Must be a single valid permission bit */
    if (perm_bit == 0u ||
        (perm_bit & ~KIRA_TCC_PERM_ALL) != 0u ||
        (perm_bit & (perm_bit - 1u)) != 0u) {
        return KIRA_TCC_ERR_INVAL;
    }

    idx = kira_tcc_find_grant(b, uid, app_id, app_len);
    if (idx < 0) {
        return 0;
    }

    entry = &b->grants[idx];
    if ((entry->perm_mask & perm_bit) == 0u) {
        return 0;
    }
    if (entry->expires_ms != 0u && now_ms >= entry->expires_ms) {
        return 0;
    }
    if (client_rev_gen != entry->rev_gen) {
        return 0;
    }
    return 1;
}

int kira_tcc_revoke(kira_tcc_broker_t *b, uint32_t uid, const char *app_id,
                    uint32_t perm_mask) {
    size_t app_len = 0u;
    int idx;
    kira_tcc_grant_t *entry;
    uint64_t new_rev_gen;
    uint64_t saved_expires;

    if (b == NULL || b->initialized != 1u) {
        return KIRA_TCC_ERR_INVAL;
    }
    if (!kira_tcc_valid_app_id(app_id, &app_len)) {
        return KIRA_TCC_ERR_INVAL;
    }
    if (perm_mask == 0u || (perm_mask & ~KIRA_TCC_PERM_ALL) != 0u) {
        return KIRA_TCC_ERR_INVAL;
    }

    idx = kira_tcc_find_grant(b, uid, app_id, app_len);
    if (idx < 0) {
        return KIRA_TCC_ERR_NOENT;
    }

    entry = &b->grants[idx];
    entry->perm_mask &= ~perm_mask;

    b->global_rev_gen += 1u;
    new_rev_gen = b->global_rev_gen;
    entry->rev_gen = new_rev_gen;
    saved_expires = entry->expires_ms;

    if (entry->perm_mask == 0u) {
        memset(entry, 0, sizeof(*entry));
    }

    kira_tcc_append_audit(b, KIRA_TCC_EVT_REVOKE, uid, app_id, app_len,
                          perm_mask, new_rev_gen, saved_expires);
    return KIRA_TCC_OK;
}

int kira_tcc_verify_audit_chain(const kira_tcc_broker_t *b) {
    uint64_t first_seq;
    uint64_t expected_prev;
    uint32_t i;

    if (b == NULL || b->initialized != 1u) {
        return KIRA_TCC_ERR_INVAL;
    }
    if (b->audit_count > KIRA_TCC_AUDIT_RING) {
        return KIRA_TCC_ERR_TAMPER;
    }

    if (b->audit_seq == 0u) {
        if (b->audit_count != 0u ||
            b->chain_head_hash != KIRA_TCC_GENESIS_HASH ||
            b->chain_base_hash != KIRA_TCC_GENESIS_HASH) {
            return KIRA_TCC_ERR_TAMPER;
        }
        return KIRA_TCC_OK;
    }

    if (b->audit_seq < KIRA_TCC_AUDIT_RING) {
        if (b->audit_count != (uint32_t)b->audit_seq) {
            return KIRA_TCC_ERR_TAMPER;
        }
        if (b->chain_base_hash != KIRA_TCC_GENESIS_HASH) {
            return KIRA_TCC_ERR_TAMPER;
        }
    } else {
        if (b->audit_count != KIRA_TCC_AUDIT_RING) {
            return KIRA_TCC_ERR_TAMPER;
        }
    }

    first_seq = b->audit_seq - (uint64_t)b->audit_count + 1u;
    expected_prev = (first_seq == 1u) ? KIRA_TCC_GENESIS_HASH : b->chain_base_hash;

    for (i = 0u; i < b->audit_count; ++i) {
        uint64_t expected_seq = first_seq + (uint64_t)i;
        uint32_t slot = (uint32_t)((expected_seq - 1u) % KIRA_TCC_AUDIT_RING);
        const kira_tcc_audit_rec_t *rec = &b->audit[slot];
        uint64_t calc;

        if (rec->seq != expected_seq || rec->prev_hash != expected_prev) {
            return KIRA_TCC_ERR_TAMPER;
        }
        calc = kira_tcc_hash_record(rec);
        if (calc != rec->hash) {
            return KIRA_TCC_ERR_TAMPER;
        }
        expected_prev = rec->hash;
    }

    if (expected_prev != b->chain_head_hash) {
        return KIRA_TCC_ERR_TAMPER;
    }
    return KIRA_TCC_OK;
}

int kira_tcc_audit_selftest(void) {
    kira_tcc_broker_t broker;
    uint64_t gen1 = 0u;
    uint64_t gen2 = 0u;
    uint32_t i;

    if (kira_tcc_init(&broker) != KIRA_TCC_OK) {
        return -1;
    }
    if (kira_tcc_verify_audit_chain(&broker) != KIRA_TCC_OK) {
        return -2;
    }

    /* Grant Camera + Mic with TTL = 5000 ms */
    if (kira_tcc_grant(&broker, 1000u, "org.kira.recorder",
                       KIRA_TCC_CAMERA | KIRA_TCC_MIC, 5000u, &gen1) != KIRA_TCC_OK) {
        return -3;
    }
    if (gen1 == 0u) {
        return -4;
    }

    /* Active, unexpired, matching rev_gen -> allow (1) */
    if (kira_tcc_check(&broker, 1000u, "org.kira.recorder",
                       KIRA_TCC_CAMERA, 1000u, gen1) != 1) {
        return -5;
    }
    if (kira_tcc_check(&broker, 1000u, "org.kira.recorder",
                       KIRA_TCC_MIC, 4999u, gen1) != 1) {
        return -6;
    }

    /* Ungranted permission -> fail-closed (0) */
    if (kira_tcc_check(&broker, 1000u, "org.kira.recorder",
                       KIRA_TCC_SCREEN, 1000u, gen1) != 0) {
        return -7;
    }

    /* Wrong rev_gen -> fail-closed (0) */
    if (kira_tcc_check(&broker, 1000u, "org.kira.recorder",
                       KIRA_TCC_CAMERA, 1000u, gen1 - 1u) != 0) {
        return -8;
    }

    /* TTL expiry -> fail-closed (0) */
    if (kira_tcc_check(&broker, 1000u, "org.kira.recorder",
                       KIRA_TCC_CAMERA, 5000u, gen1) != 0) {
        return -9;
    }
    if (kira_tcc_check(&broker, 1000u, "org.kira.recorder",
                       KIRA_TCC_MIC, 9000u, gen1) != 0) {
        return -10;
    }

    /* Invalid arguments -> negative error */
    if (kira_tcc_check(NULL, 1000u, "org.kira.recorder",
                       KIRA_TCC_CAMERA, 1000u, gen1) >= 0) {
        return -11;
    }
    if (kira_tcc_check(&broker, 1000u, "org.kira.recorder",
                       KIRA_TCC_CAMERA | KIRA_TCC_MIC, 1000u, gen1) >= 0) {
        return -12;
    }

    /* Mid-stream revoke invalidates stale client_rev_gen immediately */
    if (kira_tcc_revoke(&broker, 1000u, "org.kira.recorder",
                        KIRA_TCC_CAMERA) != KIRA_TCC_OK) {
        return -13;
    }
    if (kira_tcc_check(&broker, 1000u, "org.kira.recorder",
                       KIRA_TCC_CAMERA, 1000u, gen1) != 0) {
        return -14;
    }
    if (kira_tcc_check(&broker, 1000u, "org.kira.recorder",
                       KIRA_TCC_MIC, 1000u, gen1) != 0) {
        return -15;
    }

    /* Verify intact audit chain */
    if (kira_tcc_verify_audit_chain(&broker) != KIRA_TCC_OK) {
        return -16;
    }

    /* Tamper detection on audit ring */
    broker.audit[0].perm_mask ^= KIRA_TCC_FULL_DISK;
    if (kira_tcc_verify_audit_chain(&broker) != KIRA_TCC_ERR_TAMPER) {
        return -17;
    }
    broker.audit[0].perm_mask ^= KIRA_TCC_FULL_DISK;
    if (kira_tcc_verify_audit_chain(&broker) != KIRA_TCC_OK) {
        return -18;
    }

    /* Ring wrap-around verification (> KIRA_TCC_AUDIT_RING records) */
    for (i = 0u; i < KIRA_TCC_AUDIT_RING + 4u; ++i) {
        if (kira_tcc_grant(&broker, 2000u, "org.kira.wrap",
                           KIRA_TCC_KEYCHAIN, 0u, &gen2) != KIRA_TCC_OK) {
            return -19;
        }
    }
    if (kira_tcc_check(&broker, 2000u, "org.kira.wrap",
                       KIRA_TCC_KEYCHAIN, 999999u, gen2) != 1) {
        return -20;
    }
    if (kira_tcc_verify_audit_chain(&broker) != KIRA_TCC_OK) {
        return -21;
    }

    /* Tamper detection after wrap-around */
    broker.audit[3].app_id[0] ^= 0x01;
    if (kira_tcc_verify_audit_chain(&broker) != KIRA_TCC_ERR_TAMPER) {
        return -22;
    }
    broker.audit[3].app_id[0] ^= 0x01;
    if (kira_tcc_verify_audit_chain(&broker) != KIRA_TCC_OK) {
        return -23;
    }

    return KIRA_TCC_OK;
}
