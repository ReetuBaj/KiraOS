#ifndef KIRA_IOS_SANDBOX_H
#define KIRA_IOS_SANDBOX_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/*
 * KiraOS Wave 33 Team 3C — Clean-Room Darwin/iOS App Sandbox Bridge
 * Maps iOS entitlement keys into KiraOS Landlock-V6 + UserNS + KiraPortalFD
 * capability bitmasks with strict deny-dominant intersection.
 * Pure C11, zero external libraries beyond libc, zero heap allocations.
 */

#ifdef __cplusplus
extern "C" {
#endif

/* Status / error codes */
#define KIRA_IOS_SB_OK                    0
#define KIRA_IOS_SB_ERR_ARGS             -1
#define KIRA_IOS_SB_ERR_UNKNOWN_KEY      -2
#define KIRA_IOS_SB_ERR_SANDBOX_REQUIRED -3

/* Landlock-V6 ABI baseline */
#define KIRA_IOS_LANDLOCK_ABI_V6          6U

/* Landlock-V6 Filesystem access rights (matching Linux <linux/landlock.h>) */
#define KIRA_IOS_LL_FS_EXECUTE            (1ULL << 0)
#define KIRA_IOS_LL_FS_WRITE_FILE         (1ULL << 1)
#define KIRA_IOS_LL_FS_READ_FILE          (1ULL << 2)
#define KIRA_IOS_LL_FS_READ_DIR           (1ULL << 3)
#define KIRA_IOS_LL_FS_REMOVE_DIR         (1ULL << 4)
#define KIRA_IOS_LL_FS_REMOVE_FILE        (1ULL << 5)
#define KIRA_IOS_LL_FS_MAKE_DIR           (1ULL << 7)
#define KIRA_IOS_LL_FS_MAKE_REG           (1ULL << 8)
#define KIRA_IOS_LL_FS_TRUNCATE           (1ULL << 14)

/* Landlock-V6 Network access rights (ABI v4+) */
#define KIRA_IOS_LL_NET_BIND_TCP          (1ULL << 0)
#define KIRA_IOS_LL_NET_CONNECT_TCP       (1ULL << 1)

/* Landlock-V6 IPC scope restriction bits (ABI v6; 1 = restricted/scoped) */
#define KIRA_IOS_LL_SCOPE_ABSTRACT_UNIX   (1ULL << 0)
#define KIRA_IOS_LL_SCOPE_SIGNAL          (1ULL << 1)

/* UserNS isolation flags (1 = isolated/hardened; intersection takes union) */
#define KIRA_IOS_USERNS_UNSHARE_USER      (1U << 0)
#define KIRA_IOS_USERNS_UNSHARE_MNT       (1U << 1)
#define KIRA_IOS_USERNS_UNSHARE_PID       (1U << 2)
#define KIRA_IOS_USERNS_UNSHARE_IPC       (1U << 3)
#define KIRA_IOS_USERNS_UNSHARE_NET       (1U << 4)
#define KIRA_IOS_USERNS_NO_NEW_PRIVS      (1U << 5)
#define KIRA_IOS_USERNS_DROP_ALL_CAPS     (1U << 6)

#define KIRA_IOS_USERNS_BASE_ISOLATION \
    (KIRA_IOS_USERNS_UNSHARE_USER | KIRA_IOS_USERNS_UNSHARE_MNT | \
     KIRA_IOS_USERNS_UNSHARE_PID  | KIRA_IOS_USERNS_UNSHARE_IPC | \
     KIRA_IOS_USERNS_NO_NEW_PRIVS | KIRA_IOS_USERNS_DROP_ALL_CAPS)

/* KiraPortalFD brokered capability bitmasks */
#define KIRA_IOS_PORTAL_NONE              0U
#define KIRA_IOS_PORTAL_NET_CLIENT        (1U << 0)
#define KIRA_IOS_PORTAL_NET_SERVER        (1U << 1)
#define KIRA_IOS_PORTAL_CAMERA_FD         (1U << 2)
#define KIRA_IOS_PORTAL_MIC_FD            (1U << 3)
#define KIRA_IOS_PORTAL_FILES_RO_FD       (1U << 4)
#define KIRA_IOS_PORTAL_KEYCHAIN_FD       (1U << 5)

/* Mapped iOS entitlement bitflags */
#define KIRA_IOS_ENT_APP_SANDBOX          (1U << 0)
#define KIRA_IOS_ENT_NET_CLIENT           (1U << 1)
#define KIRA_IOS_ENT_NET_SERVER           (1U << 2)
#define KIRA_IOS_ENT_DEVICE_CAMERA        (1U << 3)
#define KIRA_IOS_ENT_DEVICE_MICROPHONE    (1U << 4)
#define KIRA_IOS_ENT_FILES_USER_RO        (1U << 5)
#define KIRA_IOS_ENT_KEYCHAIN_GROUPS      (1U << 6)

typedef struct {
    const char *key;
    bool        granted;
} kira_ios_entitlement_kv_t;

typedef struct {
    uint8_t  landlock_abi_version;
    bool     sandbox_enforced;

    uint64_t landlock_fs_allow;
    uint64_t landlock_fs_deny;
    uint64_t landlock_net_allow;
    uint64_t landlock_net_deny;
    uint64_t landlock_ipc_scope;

    uint32_t userns_isolation;

    uint32_t portal_cap_allow;
    uint32_t portal_cap_deny;

    uint32_t entitlement_flags;
    uint32_t keychain_group_count;
} kira_ios_sandbox_policy_t;

/*
 * Initializes a strict fail-closed baseline iOS sandbox policy:
 * Landlock-V6 IPC-scoped, full UserNS isolation (including UNSHARE_NET),
 * container-local read/exec baseline, and zero network or device portal grants.
 */
int kira_ios_sandbox_init_default(kira_ios_sandbox_policy_t *policy);

/*
 * Maps a single iOS entitlement key into Landlock-V6 + UserNS + KiraPortalFD
 * capability bitmasks. Unknown keys fail closed (KIRA_IOS_SB_ERR_UNKNOWN_KEY).
 * Attempting to disable com.apple.security.app-sandbox fails closed
 * (KIRA_IOS_SB_ERR_SANDBOX_REQUIRED).
 */
int kira_ios_sandbox_apply_entitlement(kira_ios_sandbox_policy_t *policy,
                                       const char *key,
                                       bool granted);

/*
 * Applies a batch of iOS entitlement key-value entries to a policy.
 * Stops and returns the first error encountered.
 */
int kira_ios_sandbox_apply_entitlements(kira_ios_sandbox_policy_t *policy,
                                        const kira_ios_entitlement_kv_t *entries,
                                        size_t count);

/*
 * Computes the strict deny-dominant intersection of two sandbox policies:
 *   - deny masks union (a.deny | b.deny)
 *   - allow masks intersect and strip denies ((a.allow & b.allow) & ~out.deny)
 *   - restriction/isolation masks union (IPC scope, UserNS isolation, sandbox_enforced)
 *   - enforces KIRA_IOS_USERNS_UNSHARE_NET whenever all network rights are denied.
 */
int kira_ios_sandbox_intersect(const kira_ios_sandbox_policy_t *a,
                               const kira_ios_sandbox_policy_t *b,
                               kira_ios_sandbox_policy_t *out);

/*
 * Built-in self-test verifying entitlement mapping and deny-dominant intersection.
 * Returns 0 on pass, negative on failure.
 */
int kira_ios_sandbox_selftest(void);

#ifdef __cplusplus
}
#endif

#endif /* KIRA_IOS_SANDBOX_H */
