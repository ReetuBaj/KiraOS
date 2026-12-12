#ifndef KIRA_LINUX7_LANDLOCK_H
#define KIRA_LINUX7_LANDLOCK_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Landlock ABI v6 bounds and capacity limits */
#define KIRA_LL7_ABI_MIN        1U
#define KIRA_LL7_ABI_MAX        6U
#define KIRA_LL7_MAX_RULES      16U
#define KIRA_LL7_MAX_PATH_LEN   256U

/* Landlock ABI v6 scoped IPC / FS / TCP policy flags */
#define KIRA_LL_SCOPE_ABSTRACT_UNIX (1U << 0)
#define KIRA_LL_SCOPE_SIGNAL        (1U << 1)
#define KIRA_LL_FS_READ             (1U << 2)
#define KIRA_LL_FS_WRITE            (1U << 3)
#define KIRA_LL_NET_BIND_TCP        (1U << 4)
#define KIRA_LL_NET_CONNECT_TCP     (1U << 5)

#define KIRA_LL_ALL_FLAGS_MASK \
    (KIRA_LL_SCOPE_ABSTRACT_UNIX | KIRA_LL_SCOPE_SIGNAL | \
     KIRA_LL_FS_READ | KIRA_LL_FS_WRITE | \
     KIRA_LL_NET_BIND_TCP | KIRA_LL_NET_CONNECT_TCP)

/* mseal W^X VMA protection and seal flags */
#define KIRA_VMA_R      (1U << 0)
#define KIRA_VMA_W      (1U << 1)
#define KIRA_VMA_X      (1U << 2)
#define KIRA_VMA_SEALED (1U << 3)

#define KIRA_VMA_ALL_FLAGS_MASK \
    (KIRA_VMA_R | KIRA_VMA_W | KIRA_VMA_X | KIRA_VMA_SEALED)

/* sched_ext watchdog slice clamp bounds (microseconds) */
#define KIRA_SCX_SLICE_MIN_US   500U
#define KIRA_SCX_SLICE_MAX_US   20000U

typedef struct kira_ll7_path_rule {
    char path[KIRA_LL7_MAX_PATH_LEN];
    uint32_t access_mask;
} kira_ll7_path_rule_t;

typedef struct kira_ll7_ruleset {
    uint32_t abi_version;
    uint32_t scope_mask;
    uint32_t rule_count;
    kira_ll7_path_rule_t rules[KIRA_LL7_MAX_RULES];
} kira_ll7_ruleset_t;

/*
 * Initialize a Landlock ABI v1-v6 ruleset.
 * Fails closed (< 0) if rs is NULL, abi_version < 1 || abi_version > 6,
 * or scope_mask contains unrecognized bits.
 */
int kira_ll7_ruleset_init(kira_ll7_ruleset_t *rs, uint32_t abi_version, uint32_t scope_mask);

/*
 * Append a normalized absolute path rule to the ruleset.
 * Rejects NULL inputs, uninitialized rulesets, relative paths, ".." traversal
 * segments, overlong paths, invalid access masks, or overflow beyond
 * KIRA_LL7_MAX_RULES (16).
 */
int kira_ll7_add_path_rule(kira_ll7_ruleset_t *rs, const char *path, uint32_t access_mask);

/*
 * Verify W^X and mseal VMA policy flags.
 * Fails closed (< 0) if both KIRA_VMA_W and KIRA_VMA_X are set,
 * if require_sealed is non-zero and KIRA_VMA_SEALED is absent,
 * or if unknown flag bits are set.
 */
int kira_ll7_check_wx_mseal(uint32_t prot_flags, int require_sealed);

/*
 * Clamp a sched_ext watchdog time slice strictly to [500, 20000] us.
 * Rejects NULL out_clamped_us or requested_us == 0.
 */
int kira_ll7_clamp_scx_slice_us(uint32_t requested_us, uint32_t *out_clamped_us);

/*
 * Verify a race-free pidfd target identity (PID + start-time ticks) to prevent
 * PID-reuse TOCTOU hazards in kira-init.
 */
int kira_ll7_pidfd_guard_verify(int pidfd,
                                int32_t expected_pid,
                                uint64_t expected_start_ticks,
                                int32_t observed_pid,
                                uint64_t observed_start_ticks);

/*
 * Run built-in self-test suite for N189 Kira-Linux7Landlock.
 * Returns 0 on PASS, negative error code on FAIL.
 */
int kira_linux7_landlock_selftest(void);

#ifdef __cplusplus
}
#endif

#endif /* KIRA_LINUX7_LANDLOCK_H */
