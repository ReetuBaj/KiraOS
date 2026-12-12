#include "kira_cros_mvm.h"

#include <string.h>

static uint64_t sat_add_u64(uint64_t a, uint64_t b) {
    if (a > UINT64_MAX - b) {
        return UINT64_MAX;
    }
    return a + b;
}

static kira_mvm_err_t validate_rootfs_path(const char *path, size_t *out_len) {
    if (path == NULL || path[0] != '/') {
        return KIRA_MVM_ERR_INVALID_PATH;
    }

    size_t len = 0u;
    size_t seg_start = 1u;

    while (path[len] != '\0') {
        unsigned char c = (unsigned char)path[len];
        if (len + 1u >= KIRA_MVM_PATH_MAX) {
            return KIRA_MVM_ERR_INVALID_PATH;
        }
        if (c < 0x20u || c == 0x7Fu || c == (unsigned char)'\\') {
            return KIRA_MVM_ERR_INVALID_PATH;
        }

        if (c == (unsigned char)'/' && len > 0u) {
            size_t seg_len = len - seg_start;
            if (seg_len == 2u && path[seg_start] == '.' && path[seg_start + 1u] == '.') {
                return KIRA_MVM_ERR_PATH_TRAVERSAL;
            }
            seg_start = len + 1u;
        }
        len++;
    }

    /* Reject bare root "/" */
    if (len <= 1u) {
        return KIRA_MVM_ERR_INVALID_PATH;
    }

    /* Check final path component for ".." traversal */
    if (len >= seg_start) {
        size_t seg_len = len - seg_start;
        if (seg_len == 2u && path[seg_start] == '.' && path[seg_start + 1u] == '.') {
            return KIRA_MVM_ERR_PATH_TRAVERSAL;
        }
    }

    *out_len = len;
    return KIRA_MVM_OK;
}

static bool digest_is_all_zero(const uint8_t digest[KIRA_MVM_DIGEST_LEN]) {
    uint8_t acc = 0u;
    for (size_t i = 0u; i < KIRA_MVM_DIGEST_LEN; ++i) {
        acc |= digest[i];
    }
    return acc == 0u;
}

static bool digest_ct_equal(const uint8_t a[KIRA_MVM_DIGEST_LEN],
                            const uint8_t b[KIRA_MVM_DIGEST_LEN]) {
    uint8_t diff = 0u;
    for (size_t i = 0u; i < KIRA_MVM_DIGEST_LEN; ++i) {
        diff |= (uint8_t)(a[i] ^ b[i]);
    }
    return diff == 0u;
}

kira_mvm_err_t kira_mvm_init(kira_mvm_ctx_t *ctx, uint32_t host_ram_mib) {
    if (ctx == NULL || host_ram_mib < KIRA_MVM_MIN_HOST_RAM_MIB) {
        return KIRA_MVM_ERR_INVALID;
    }

    memset(ctx, 0, sizeof(*ctx));
    ctx->magic        = KIRA_MVM_CTX_MAGIC;
    ctx->host_ram_mib = host_ram_mib;

    if (host_ram_mib <= KIRA_MVM_HOST_LOW_RAM_MIB) {
        ctx->max_guest_ram_mib   = KIRA_MVM_CAP_2G_RAM_MIB;
        ctx->must_freeze_android = 1u;
    } else {
        ctx->max_guest_ram_mib   = KIRA_MVM_CAP_4G_RAM_MIB;
        ctx->must_freeze_android = 0u;
    }

    for (uint32_t i = 0u; i < KIRA_MVM_MAX_GUESTS; ++i) {
        ctx->guests[i].guest_id                  = i;
        ctx->guests[i].vboot.slot_index          = 0u;
        ctx->guests[i].vboot.tries_remaining     = KIRA_MVM_DEFAULT_TRIES;
        ctx->guests[i].balloon.min_guest_ram_bytes = KIRA_MVM_MIN_GUEST_RAM_BYTES;
    }

    return KIRA_MVM_OK;
}

kira_mvm_err_t kira_mvm_cap_gate(kira_mvm_ctx_t *ctx,
                                 uint32_t slot,
                                 const kira_mvm_cap_req_t *req,
                                 kira_mvm_cap_decision_t *out_decision) {
    if (out_decision != NULL) {
        memset(out_decision, 0, sizeof(*out_decision));
    }

    if (ctx == NULL || ctx->magic != KIRA_MVM_CTX_MAGIC ||
        req == NULL || out_decision == NULL) {
        return KIRA_MVM_ERR_INVALID;
    }

    if (slot >= KIRA_MVM_MAX_GUESTS) {
        ctx->cap_rejects++;
        return KIRA_MVM_ERR_MAX_GUESTS;
    }

    const uint32_t cap_mib = (ctx->host_ram_mib <= KIRA_MVM_HOST_LOW_RAM_MIB)
                                 ? KIRA_MVM_CAP_2G_RAM_MIB
                                 : KIRA_MVM_CAP_4G_RAM_MIB;
    const uint8_t freeze_android =
        (ctx->host_ram_mib <= KIRA_MVM_HOST_LOW_RAM_MIB) ? 1u : 0u;

    ctx->max_guest_ram_mib           = cap_mib;
    ctx->must_freeze_android         = freeze_android;
    out_decision->max_allowed_ram_mib = cap_mib;
    out_decision->must_freeze_android = freeze_android;

    /* Reject unknown open flags or missing O_NOFOLLOW rootfs confinement */
    if ((req->open_flags & ~KIRA_MVM_OPEN_VALID_MASK) != 0u) {
        ctx->cap_rejects++;
        return KIRA_MVM_ERR_INVALID;
    }
    if ((req->open_flags & KIRA_MVM_OPEN_NOFOLLOW) == 0u) {
        ctx->cap_rejects++;
        return KIRA_MVM_ERR_NOFOLLOW;
    }

    /* Validate rootfs path confinement and reject '..' traversal */
    size_t path_len = 0u;
    kira_mvm_err_t path_rc = validate_rootfs_path(req->rootfs_path, &path_len);
    if (path_rc != KIRA_MVM_OK) {
        ctx->cap_rejects++;
        return path_rc;
    }

    /* Enforce per-host-tier guest RAM cap */
    if (req->requested_ram_mib == 0u || req->requested_ram_mib > cap_mib) {
        ctx->cap_rejects++;
        return KIRA_MVM_ERR_RAM_CAP;
    }

    kira_mvm_guest_t *guest = &ctx->guests[slot];
    if (guest->active == 0u) {
        if (ctx->active_guests >= KIRA_MVM_MAX_GUESTS) {
            ctx->cap_rejects++;
            return KIRA_MVM_ERR_MAX_GUESTS;
        }
        guest->active = 1u;
    guest->vboot.verified = 0u;
    guest->vboot.dm_verity_ok = 0u;
        ctx->active_guests++;
    }

    memcpy(guest->rootfs_path, req->rootfs_path, path_len);
    guest->rootfs_path[path_len] = '\0';
    guest->ram_mib               = req->requested_ram_mib;
    guest->open_flags            = req->open_flags;
    guest->cap_gated             = 1u;
    guest->must_freeze_android   = freeze_android;
    guest->balloon.guest_ram_bytes = (uint64_t)req->requested_ram_mib * KIRA_MVM_MIB;

    out_decision->granted_ram_mib   = req->requested_ram_mib;
    out_decision->nofollow_enforced = 1u;
    out_decision->allowed           = 1u;
    return KIRA_MVM_OK;
}

kira_mvm_err_t kira_mvm_vboot_verify(kira_mvm_vboot_t *vboot,
                                     uint32_t key_ver,
                                     uint32_t kern_ver,
                                     const uint8_t expected_digest[KIRA_MVM_DIGEST_LEN],
                                     const uint8_t observed_digest[KIRA_MVM_DIGEST_LEN]) {
    if (vboot == NULL) {
        return KIRA_MVM_ERR_INVALID;
    }

    /* Fail-closed default until every check passes */
    vboot->verified = 0u;

    if (vboot->slot_index > 1u) {
        vboot->dm_verity_ok = 0u;
        return KIRA_MVM_ERR_INVALID;
    }

    /* Enforce dm-verity root verification flag */
    if (vboot->dm_verity_ok != 1u) {
        vboot->dm_verity_ok = 0u;
        return KIRA_MVM_ERR_VERITY;
    }

    /* Reject NULL, all-zero, or mismatched dm-verity root digests */
    if (expected_digest == NULL || observed_digest == NULL ||
        digest_is_all_zero(expected_digest) ||
        !digest_ct_equal(expected_digest, observed_digest)) {
        vboot->dm_verity_ok = 0u;
        return KIRA_MVM_ERR_BAD_DIGEST;
    }

    /* Enforce TPM 2.0 NV monotonic anti-rollback floors */
    if (key_ver < vboot->floor_key_ver || kern_ver < vboot->floor_kern_ver) {
        vboot->rollback_blocks++;
        vboot->dm_verity_ok = 0u;
        return KIRA_MVM_ERR_ROLLBACK;
    }

    vboot->verified_key_ver  = key_ver;
    vboot->verified_kern_ver = kern_ver;
    vboot->verified          = 1u;
    return KIRA_MVM_OK;
}

kira_mvm_err_t kira_mvm_vboot_fallback_slot(kira_mvm_vboot_t *vboot,
                                            uint32_t reset_tries) {
    if (vboot == NULL || vboot->slot_index > 1u ||
        reset_tries == 0u || reset_tries > KIRA_MVM_MAX_TRIES) {
        return KIRA_MVM_ERR_INVALID;
    }

    /* Invalidate verification on failed boot attempt */
    vboot->verified = 0u;

    if (vboot->tries_remaining > 0u) {
        vboot->tries_remaining--;
    }

    if (vboot->tries_remaining == 0u) {
        vboot->slot_index ^= 1u;
        vboot->tries_remaining = reset_tries;
        vboot->slot_switches++;
    }

    return KIRA_MVM_OK;
}

uint64_t kira_mvm_balloon_step(kira_mvm_balloon_t *balloon) {
    if (balloon == NULL || balloon->guest_ram_bytes == 0u) {
        return 0u;
    }

    uint32_t some_bps = balloon->some_avg10_bps;
    uint32_t full_bps = balloon->full_avg10_bps;
    if (some_bps > KIRA_MVM_PSI_MAX_BPS) {
        some_bps = KIRA_MVM_PSI_MAX_BPS;
    }
    if (full_bps > KIRA_MVM_PSI_MAX_BPS) {
        full_bps = KIRA_MVM_PSI_MAX_BPS;
    }

    kira_mvm_psi_level_t level = KIRA_MVM_PSI_NONE;
    if (full_bps >= 1000u || some_bps >= 5000u) {
        level = KIRA_MVM_PSI_CRITICAL;
    } else if (some_bps >= 1500u || full_bps >= 200u) {
        level = KIRA_MVM_PSI_ELEVATED;
    }

    uint64_t target = 0u;
    if (level == KIRA_MVM_PSI_CRITICAL) {
        /* Reclaim cold (bin 3) + cool (bin 2) + 50% of warm (bin 1); preserve hot (bin 0) */
        target = sat_add_u64(balloon->ws_bin_bytes[3], balloon->ws_bin_bytes[2]);
        target = sat_add_u64(target, balloon->ws_bin_bytes[1] / 2u);
    } else if (level == KIRA_MVM_PSI_ELEVATED) {
        /* Reclaim cold (bin 3) + 50% of cool (bin 2) */
        target = sat_add_u64(balloon->ws_bin_bytes[3], balloon->ws_bin_bytes[2] / 2u);
    } else {
        /* Host idle: gentle 25% cold trim only under mild pressure, else deflate to 0 */
        if (some_bps >= 500u) {
            target = balloon->ws_bin_bytes[3] / 4u;
        } else {
            target = 0u;
        }
    }

    uint64_t min_ram = (balloon->min_guest_ram_bytes > 0u)
                           ? balloon->min_guest_ram_bytes
                           : KIRA_MVM_MIN_GUEST_RAM_BYTES;
    if (min_ram > balloon->guest_ram_bytes) {
        min_ram = balloon->guest_ram_bytes;
    }
    uint64_t max_balloon = balloon->guest_ram_bytes - min_ram;
    if (target > max_balloon) {
        target = max_balloon;
    }

    /* Align down to 4 KiB virtio-balloon page granularity */
    target &= ~(KIRA_MVM_PAGE_SIZE - 1u);

    balloon->pressure_level        = (uint32_t)level;
    balloon->target_balloon_bytes  = target;
    balloon->current_balloon_bytes = target;
    return target;
}

int kira_mvm_selftest(void) {
    kira_mvm_ctx_t ctx;
    kira_mvm_cap_decision_t dec;

    /* 1. Init validation and host RAM tier policy */
    if (kira_mvm_init(NULL, 2048u) != KIRA_MVM_ERR_INVALID) {
        return -1;
    }
    if (kira_mvm_init(&ctx, 256u) != KIRA_MVM_ERR_INVALID) {
        return -2;
    }
    if (kira_mvm_init(&ctx, 2048u) != KIRA_MVM_OK) {
        return -3;
    }
    if (ctx.max_guest_ram_mib != 512u || ctx.must_freeze_android != 1u) {
        return -4;
    }

    /* 2. Cap gate: O_NOFOLLOW, '..' traversal, RAM cap, and max 2 guests */
    kira_mvm_cap_req_t req_no_nofollow = {
        "/var/lib/kira/mvm/cros-a/rootfs.img",
        KIRA_MVM_OPEN_RDONLY,
        256u
    };
    if (kira_mvm_cap_gate(&ctx, 0u, &req_no_nofollow, &dec) != KIRA_MVM_ERR_NOFOLLOW ||
        dec.allowed != 0u) {
        return -5;
    }

    kira_mvm_cap_req_t req_traversal_mid = {
        "/var/lib/kira/mvm/../etc/shadow",
        KIRA_MVM_OPEN_NOFOLLOW | KIRA_MVM_OPEN_RDONLY,
        256u
    };
    if (kira_mvm_cap_gate(&ctx, 0u, &req_traversal_mid, &dec) != KIRA_MVM_ERR_PATH_TRAVERSAL) {
        return -6;
    }

    kira_mvm_cap_req_t req_traversal_end = {
        "/var/lib/kira/mvm/slot0/..",
        KIRA_MVM_OPEN_NOFOLLOW | KIRA_MVM_OPEN_RDONLY,
        256u
    };
    if (kira_mvm_cap_gate(&ctx, 0u, &req_traversal_end, &dec) != KIRA_MVM_ERR_PATH_TRAVERSAL) {
        return -7;
    }

    kira_mvm_cap_req_t req_over_2g_cap = {
        "/var/lib/kira/mvm/cros-a/rootfs.img",
        KIRA_MVM_OPEN_NOFOLLOW | KIRA_MVM_OPEN_RDONLY,
        513u
    };
    if (kira_mvm_cap_gate(&ctx, 0u, &req_over_2g_cap, &dec) != KIRA_MVM_ERR_RAM_CAP ||
        dec.must_freeze_android != 1u) {
        return -8;
    }

    kira_mvm_cap_req_t req_ok_2g = {
        "/var/lib/kira/mvm/cros-a/rootfs.img",
        KIRA_MVM_OPEN_NOFOLLOW | KIRA_MVM_OPEN_CLOEXEC | KIRA_MVM_OPEN_RDONLY,
        512u
    };
    if (kira_mvm_cap_gate(&ctx, 0u, &req_ok_2g, &dec) != KIRA_MVM_OK ||
        dec.allowed != 1u || dec.granted_ram_mib != 512u ||
        dec.nofollow_enforced != 1u || dec.must_freeze_android != 1u) {
        return -9;
    }

    /* Second concurrent guest succeeds; 3rd guest (slot 2) is rejected */
    if (kira_mvm_cap_gate(&ctx, 1u, &req_ok_2g, &dec) != KIRA_MVM_OK ||
        ctx.active_guests != 2u) {
        return -10;
    }
    if (kira_mvm_cap_gate(&ctx, 2u, &req_ok_2g, &dec) != KIRA_MVM_ERR_MAX_GUESTS) {
        return -11;
    }

    /* 4 GiB host tier: 1024 MiB cap and must_freeze_android == 0 */
    if (kira_mvm_init(&ctx, 4096u) != KIRA_MVM_OK ||
        ctx.max_guest_ram_mib != 1024u || ctx.must_freeze_android != 0u) {
        return -12;
    }
    kira_mvm_cap_req_t req_ok_4g = {
        "/var/lib/kira/mvm/cros-b/rootfs.img",
        KIRA_MVM_OPEN_NOFOLLOW | KIRA_MVM_OPEN_RDONLY,
        1024u
    };
    if (kira_mvm_cap_gate(&ctx, 0u, &req_ok_4g, &dec) != KIRA_MVM_OK ||
        dec.granted_ram_mib != 1024u || dec.must_freeze_android != 0u) {
        return -13;
    }
    kira_mvm_cap_req_t req_over_4g = {
        "/var/lib/kira/mvm/cros-b/rootfs.img",
        KIRA_MVM_OPEN_NOFOLLOW | KIRA_MVM_OPEN_RDONLY,
        1025u
    };
    if (kira_mvm_cap_gate(&ctx, 0u, &req_over_4g, &dec) != KIRA_MVM_ERR_RAM_CAP) {
        return -14;
    }

    /* 3. vBoot TPM 2.0 monotonic anti-rollback + dm-verity digest checks */
    uint8_t good_digest[KIRA_MVM_DIGEST_LEN];
    uint8_t bad_digest[KIRA_MVM_DIGEST_LEN];
    uint8_t zero_digest[KIRA_MVM_DIGEST_LEN];
    for (size_t i = 0u; i < KIRA_MVM_DIGEST_LEN; ++i) {
        good_digest[i] = (uint8_t)(0xA5u ^ (uint8_t)i);
        bad_digest[i]  = good_digest[i];
        zero_digest[i] = 0u;
    }
    bad_digest[KIRA_MVM_DIGEST_LEN - 1u] ^= 0x01u;

    kira_mvm_vboot_t *vb = &ctx.guests[0].vboot;
    vb->floor_key_ver  = 4u;
    vb->floor_kern_ver = 7u;
    vb->dm_verity_ok   = 1u;

    if (kira_mvm_vboot_verify(vb, 4u, 8u, good_digest, good_digest) != KIRA_MVM_OK ||
        vb->verified != 1u) {
        return -15;
    }

    /* Key rollback must fail-closed */
    vb->dm_verity_ok = 1u;
    if (kira_mvm_vboot_verify(vb, 3u, 8u, good_digest, good_digest) != KIRA_MVM_ERR_ROLLBACK ||
        vb->verified != 0u || vb->dm_verity_ok != 0u || vb->rollback_blocks != 1u) {
        return -16;
    }

    /* Kernel rollback must fail-closed */
    vb->dm_verity_ok = 1u;
    if (kira_mvm_vboot_verify(vb, 4u, 6u, good_digest, good_digest) != KIRA_MVM_ERR_ROLLBACK ||
        vb->verified != 0u || vb->dm_verity_ok != 0u || vb->rollback_blocks != 2u) {
        return -17;
    }

    /* Bad digest and all-zero digest must fail-closed */
    vb->dm_verity_ok = 1u;
    if (kira_mvm_vboot_verify(vb, 5u, 9u, good_digest, bad_digest) != KIRA_MVM_ERR_BAD_DIGEST ||
        vb->verified != 0u || vb->dm_verity_ok != 0u) {
        return -18;
    }
    vb->dm_verity_ok = 1u;
    if (kira_mvm_vboot_verify(vb, 5u, 9u, zero_digest, zero_digest) != KIRA_MVM_ERR_BAD_DIGEST ||
        vb->verified != 0u) {
        return -19;
    }

    /* dm_verity_ok == 0 must fail-closed */
    vb->dm_verity_ok = 0u;
    if (kira_mvm_vboot_verify(vb, 5u, 9u, good_digest, good_digest) != KIRA_MVM_ERR_VERITY ||
        vb->verified != 0u) {
        return -20;
    }

    /* 4. A/B slot fallback when tries reach 0 */
    vb->slot_index      = 0u;
    vb->tries_remaining = 2u;
    vb->slot_switches   = 0u;
    if (kira_mvm_vboot_fallback_slot(vb, 3u) != KIRA_MVM_OK ||
        vb->slot_index != 0u || vb->tries_remaining != 1u || vb->slot_switches != 0u) {
        return -21;
    }
    if (kira_mvm_vboot_fallback_slot(vb, 3u) != KIRA_MVM_OK ||
        vb->slot_index != 1u || vb->tries_remaining != 3u || vb->slot_switches != 1u) {
        return -22;
    }
    vb->tries_remaining = 1u;
    if (kira_mvm_vboot_fallback_slot(vb, 3u) != KIRA_MVM_OK ||
        vb->slot_index != 0u || vb->tries_remaining != 3u || vb->slot_switches != 2u) {
        return -23;
    }

    /* 5. PSI + 4-bin working-set balloon reclaim */
    kira_mvm_balloon_t *bl = &ctx.guests[0].balloon;
    bl->guest_ram_bytes     = 512ULL * KIRA_MVM_MIB;
    bl->min_guest_ram_bytes = 128ULL * KIRA_MVM_MIB;
    bl->ws_bin_bytes[0]     = 128ULL * KIRA_MVM_MIB; /* hot */
    bl->ws_bin_bytes[1]     =  80ULL * KIRA_MVM_MIB; /* warm */
    bl->ws_bin_bytes[2]     =  64ULL * KIRA_MVM_MIB; /* cool */
    bl->ws_bin_bytes[3]     =  96ULL * KIRA_MVM_MIB; /* cold */

    bl->some_avg10_bps = 0u;
    bl->full_avg10_bps = 0u;
    uint64_t b_idle = kira_mvm_balloon_step(bl);
    if (b_idle != 0u || bl->pressure_level != (uint32_t)KIRA_MVM_PSI_NONE) {
        return -24;
    }

    bl->some_avg10_bps = 2000u;
    bl->full_avg10_bps = 0u;
    uint64_t b_elev = kira_mvm_balloon_step(bl);
    /* Expect cold (96 MiB) + 50% cool (32 MiB) = 128 MiB */
    if (b_elev != 128ULL * KIRA_MVM_MIB ||
        bl->pressure_level != (uint32_t)KIRA_MVM_PSI_ELEVATED) {
        return -25;
    }

    bl->some_avg10_bps = 6000u;
    bl->full_avg10_bps = 1500u;
    uint64_t b_crit = kira_mvm_balloon_step(bl);
    /* Expect cold (96) + cool (64) + 50% warm (40) = 200 MiB, 4 KiB aligned */
    if (b_crit != 200ULL * KIRA_MVM_MIB ||
        (b_crit & (KIRA_MVM_PAGE_SIZE - 1u)) != 0u ||
        bl->pressure_level != (uint32_t)KIRA_MVM_PSI_CRITICAL) {
        return -26;
    }

    /* Clamping check: never starve guest below min_guest_ram_bytes */
    bl->ws_bin_bytes[3] = 500ULL * KIRA_MVM_MIB;
    uint64_t b_clamped = kira_mvm_balloon_step(bl);
    if (b_clamped != (512ULL - 128ULL) * KIRA_MVM_MIB) {
        return -27;
    }

    return 0;
}
