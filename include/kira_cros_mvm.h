#ifndef KIRA_CROS_MVM_H
#define KIRA_CROS_MVM_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * N171 Kira-CrOSMicroVM: Verified MicroVM Policy, Cap Gate, vBoot & Balloon
 *
 * Pure ISO C11, 0 B static .bss (all state caller-owned in kira_mvm_ctx_t),
 * zero heap allocation, zero libm:
 *   - Max 2 concurrent microVM guests per host context
 *   - Capability gate enforcing O_NOFOLLOW rootfs confinement, rejecting '..'
 *     traversal, capping guest RAM at 512 MiB on <= 2 GiB hosts / 1024 MiB on
 *     4 GiB+ hosts, and setting must_freeze_android=1 on <= 2048 MiB hosts
 *   - Verified boot (vBoot) with TPM 2.0 NV monotonic anti-rollback floors
 *     (floor_key_ver, floor_kern_ver), dm-verity root digest verification
 *     (fail-closed), and A/B slot fallback when tries reach 0
 *   - Host PSI (basis points) + 4-bin working-set balloon reclaim controller
 */

#define KIRA_MVM_MAX_GUESTS          2u
#define KIRA_MVM_WS_BINS             4u
#define KIRA_MVM_DIGEST_LEN          32u
#define KIRA_MVM_PATH_MAX            256u
#define KIRA_MVM_CTX_MAGIC           0x4B4D564Du /* 'KMVM' */

#define KIRA_MVM_MIB                 (1024ULL * 1024ULL)
#define KIRA_MVM_PAGE_SIZE           4096ULL
#define KIRA_MVM_MIN_HOST_RAM_MIB    512u
#define KIRA_MVM_HOST_LOW_RAM_MIB    2048u
#define KIRA_MVM_CAP_2G_RAM_MIB      512u
#define KIRA_MVM_CAP_4G_RAM_MIB      1024u
#define KIRA_MVM_MIN_GUEST_RAM_BYTES (128ULL * KIRA_MVM_MIB)

#define KIRA_MVM_DEFAULT_TRIES       3u
#define KIRA_MVM_MAX_TRIES           15u
#define KIRA_MVM_PSI_MAX_BPS         10000u

/* Portable open confinement flags (bit 0 mandates O_NOFOLLOW semantics) */
#define KIRA_MVM_OPEN_NOFOLLOW       (1u << 0)
#define KIRA_MVM_OPEN_CLOEXEC        (1u << 1)
#define KIRA_MVM_OPEN_RDONLY         (1u << 2)
#define KIRA_MVM_OPEN_VALID_MASK     0x07u

typedef enum {
    KIRA_MVM_PSI_NONE     = 0u,
    KIRA_MVM_PSI_ELEVATED = 1u,
    KIRA_MVM_PSI_CRITICAL = 2u
} kira_mvm_psi_level_t;

typedef enum {
    KIRA_MVM_OK                 =  0,
    KIRA_MVM_ERR_INVALID        = -1,
    KIRA_MVM_ERR_MAX_GUESTS     = -2,
    KIRA_MVM_ERR_NOFOLLOW       = -3,
    KIRA_MVM_ERR_PATH_TRAVERSAL = -4,
    KIRA_MVM_ERR_INVALID_PATH   = -5,
    KIRA_MVM_ERR_RAM_CAP        = -6,
    KIRA_MVM_ERR_ROLLBACK       = -7,
    KIRA_MVM_ERR_BAD_DIGEST     = -8,
    KIRA_MVM_ERR_VERITY         = -9
} kira_mvm_err_t;

/*
 * Verified boot (vBoot) A/B slot & TPM 2.0 NV monotonic rollback state.
 */
typedef struct {
    uint32_t slot_index;       /* 0 = Slot A, 1 = Slot B */
    uint32_t tries_remaining;  /* Remaining boot attempts before A/B switch */
    uint32_t floor_key_ver;    /* TPM 2.0 NV monotonic key version floor */
    uint32_t floor_kern_ver;   /* TPM 2.0 NV monotonic kernel version floor */
    uint32_t dm_verity_ok;     /* 1 = dm-verity root verified, 0 = failed */
    uint32_t verified_key_ver; /* Last verified key version */
    uint32_t verified_kern_ver;/* Last verified kernel version */
    uint32_t rollback_blocks;  /* Count of blocked rollback attempts */
    uint32_t slot_switches;    /* Count of A/B slot fallbacks */
    uint8_t  verified;         /* 1 = currently verified, 0 = fail-closed */
} kira_mvm_vboot_t;

/*
 * 4-bin guest working-set & host PSI balloon controller state.
 * Working-set bin ordering (crosvm/MGLRU convention):
 *   ws_bin_bytes[0]: hot  (most recently active)
 *   ws_bin_bytes[1]: warm
 *   ws_bin_bytes[2]: cool
 *   ws_bin_bytes[3]: cold (oldest idle, highest reclaim priority)
 */
typedef struct {
    uint64_t ws_bin_bytes[KIRA_MVM_WS_BINS];
    uint32_t some_avg10_bps;       /* Host PSI memory some avg10 in bps [0..10000] */
    uint32_t full_avg10_bps;       /* Host PSI memory full avg10 in bps [0..10000] */
    uint64_t guest_ram_bytes;      /* Guest assigned RAM cap in bytes */
    uint64_t min_guest_ram_bytes;  /* Minimum protected guest RAM floor in bytes */
    uint64_t current_balloon_bytes;/* Current balloon inflation in bytes */
    uint64_t target_balloon_bytes; /* Last computed target balloon in bytes */
    uint32_t pressure_level;       /* kira_mvm_psi_level_t */
} kira_mvm_balloon_t;

/* Capability gate input request */
typedef struct {
    const char *rootfs_path;
    uint32_t    open_flags;        /* Must include KIRA_MVM_OPEN_NOFOLLOW */
    uint32_t    requested_ram_mib; /* Requested guest RAM in MiB */
} kira_mvm_cap_req_t;

/* Capability gate output decision */
typedef struct {
    uint32_t granted_ram_mib;
    uint32_t max_allowed_ram_mib;
    uint8_t  must_freeze_android;
    uint8_t  nofollow_enforced;
    uint8_t  allowed;
} kira_mvm_cap_decision_t;

/* Per-guest state slot */
typedef struct {
    uint32_t           guest_id;
    uint32_t           ram_mib;
    uint32_t           open_flags;
    uint8_t            active;
    uint8_t            cap_gated;
    uint8_t            must_freeze_android;
    char               rootfs_path[KIRA_MVM_PATH_MAX];
    kira_mvm_vboot_t   vboot;
    kira_mvm_balloon_t balloon;
} kira_mvm_guest_t;

/* Caller-owned top-level Kira-CrOSMicroVM context (0 B static .bss) */
typedef struct {
    uint32_t         magic;
    uint32_t         host_ram_mib;
    uint32_t         max_guest_ram_mib;
    uint32_t         active_guests;
    uint8_t          must_freeze_android;
    uint32_t         cap_rejects;
    uint32_t         vboot_rejects;
    uint32_t         balloon_steps;
    kira_mvm_guest_t guests[KIRA_MVM_MAX_GUESTS];
} kira_mvm_ctx_t;

/*
 * Initialize caller-owned microVM context for a host with host_ram_mib MiB.
 * Sets 512 MiB cap + must_freeze_android=1 on <= 2048 MiB hosts,
 * and 1024 MiB cap + must_freeze_android=0 on > 2048 MiB hosts.
 */
kira_mvm_err_t kira_mvm_init(kira_mvm_ctx_t *ctx, uint32_t host_ram_mib);

/*
 * Enforce capability gate for guest slot (0..KIRA_MVM_MAX_GUESTS-1):
 *   - Requires KIRA_MVM_OPEN_NOFOLLOW in req->open_flags
 *   - Validates absolute rootfs_path and rejects any '..' traversal segment
 *   - Enforces host-tier guest RAM cap (512 MiB on 2 GiB / 1024 MiB on 4 GiB)
 *   - Sets must_freeze_android=1 on <= 2048 MiB hosts
 */
kira_mvm_err_t kira_mvm_cap_gate(kira_mvm_ctx_t *ctx,
                                 uint32_t slot,
                                 const kira_mvm_cap_req_t *req,
                                 kira_mvm_cap_decision_t *out_decision);

/*
 * Verify vBoot state against TPM 2.0 NV monotonic floors and dm-verity digest.
 * Fail-closed: clears verified & dm_verity_ok on rollback, bad/zero digest,
 * or unverified dm-verity state.
 */
kira_mvm_err_t kira_mvm_vboot_verify(kira_mvm_vboot_t *vboot,
                                     uint32_t key_ver,
                                     uint32_t kern_ver,
                                     const uint8_t expected_digest[KIRA_MVM_DIGEST_LEN],
                                     const uint8_t observed_digest[KIRA_MVM_DIGEST_LEN]);

/*
 * Consume a boot try on the active slot and switch A/B slot (0 <-> 1)
 * when tries_remaining reaches 0, resetting tries to reset_tries.
 */
kira_mvm_err_t kira_mvm_vboot_fallback_slot(kira_mvm_vboot_t *vboot,
                                            uint32_t reset_tries);

/*
 * Compute target balloon size (in 4 KiB-aligned bytes) from host PSI
 * (some_avg10_bps, full_avg10_bps) and the 4-bin guest working set.
 */
uint64_t kira_mvm_balloon_step(kira_mvm_balloon_t *balloon);

/* Self-contained unit test suite; returns 0 on PASS, negative on FAIL. */
int kira_mvm_selftest(void);

#ifdef __cplusplus
}
#endif

#endif /* KIRA_CROS_MVM_H */
