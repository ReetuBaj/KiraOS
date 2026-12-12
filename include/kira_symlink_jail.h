#ifndef KIRA_SYMLINK_JAIL_H
#define KIRA_SYMLINK_JAIL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define KIRA_JAIL_MAX_PATH_LEN    512U
#define KIRA_JAIL_MAX_COMP_LEN    128U
#define KIRA_JAIL_MAX_DEPTH       32U
#define KIRA_JAIL_MAX_SYMLINK_HOP 8U
#define KIRA_JAIL_CASEFOLD_SLOTS  64U

/* Jail Policy Flags */
#define KIRA_JAIL_FLAG_RESOLVE_IN_ROOT    0x01U
#define KIRA_JAIL_FLAG_NO_MAGICLINKS      0x02U
#define KIRA_JAIL_FLAG_CASEFOLD_CHECK     0x04U /* Win32 NTFS / macOS APFS / iOS */
#define KIRA_JAIL_FLAG_NT_OBJMGR_NORM     0x08U /* Normalize '\\' and strip \??\ prefix */
#define KIRA_JAIL_FLAG_DENY_DOTDOT_ESCAPE 0x10U

typedef enum kira_jail_status {
    KIRA_JAIL_OK = 0,
    KIRA_JAIL_ERR_INVAL = -1,
    KIRA_JAIL_ERR_PATH_TOO_LONG = -2,
    KIRA_JAIL_ERR_NULL_BYTE = -3,
    KIRA_JAIL_ERR_ESCAPE_ATTEMPT = -4,
    KIRA_JAIL_ERR_SYMLINK_LOOP = -5,
    KIRA_JAIL_ERR_MAGICLINK_DENIED = -6,
    KIRA_JAIL_ERR_CASEFOLD_COLLISION = -7,
    KIRA_JAIL_ERR_TOCTOU_MISMATCH = -8,
    KIRA_JAIL_ERR_DEPTH_EXCEEDED = -9,
    KIRA_JAIL_ERR_TABLE_FULL = -10
} kira_jail_status_t;

typedef struct kira_jail_inode_pin {
    uint64_t dev_id;
    uint64_t ino_id;
    uint32_t mode;
    uint32_t generation;
} kira_jail_inode_pin_t;

typedef struct kira_jail_casefold_entry {
    uint64_t folded_fnv1a;
    uint64_t exact_fnv1a;
    uint16_t name_len;
    bool occupied;
    uint8_t pad[5];
} kira_jail_casefold_entry_t;

typedef struct kira_symlink_jail_ctx {
    char root_path[KIRA_JAIL_MAX_PATH_LEN];
    size_t root_len;
    uint32_t policy_flags;
    uint32_t max_hops; /* Clamped to [1..KIRA_JAIL_MAX_SYMLINK_HOP] */
    kira_jail_inode_pin_t root_pin;
    kira_jail_casefold_entry_t casefold_tab[KIRA_JAIL_CASEFOLD_SLOTS];
    uint32_t casefold_count;
    uint32_t reserved;
    uint64_t resolves_ok;
    uint64_t escapes_blocked;
    uint64_t casefold_collisions;
    uint64_t toctou_violations;
} kira_symlink_jail_ctx_t;

typedef struct kira_jail_resolved_path {
    char canonical[KIRA_JAIL_MAX_PATH_LEN];
    size_t canonical_len;
    uint32_t symlink_hops_used;
    uint32_t depth;
} kira_jail_resolved_path_t;

/* Callback for clean-room symlink target lookup (zero kernel coupling in selftest) */
typedef kira_jail_status_t (*kira_jail_readlink_fn)(
    void *user_opaque,
    const char *jailed_rel_path,
    char *out_target,
    size_t out_target_cap,
    bool *out_is_symlink,
    bool *out_is_magiclink);

_Static_assert(KIRA_JAIL_MAX_SYMLINK_HOP == 8U, "Max symlink hop depth must be 8");
_Static_assert(sizeof(kira_symlink_jail_ctx_t) <= 2560U, "Jail context bounded <= 2.5 KiB");

kira_jail_status_t kira_symlink_jail_init(
    kira_symlink_jail_ctx_t *ctx,
    const char *root_path,
    uint32_t policy_flags,
    uint32_t max_hops,
    const kira_jail_inode_pin_t *root_pin);

kira_jail_status_t kira_symlink_jail_resolve(
    kira_symlink_jail_ctx_t *ctx,
    const char *raw_path,
    size_t raw_path_len,
    kira_jail_readlink_fn readlink_cb,
    void *cb_opaque,
    kira_jail_resolved_path_t *out_resolved);

kira_jail_status_t kira_symlink_jail_register_name(
    kira_symlink_jail_ctx_t *ctx,
    const char *canonical_rel_path,
    size_t path_len);

kira_jail_status_t kira_symlink_jail_verify_toctou(
    kira_symlink_jail_ctx_t *ctx,
    const kira_jail_inode_pin_t *expected_pin,
    const kira_jail_inode_pin_t *observed_pin);

int kira_symlink_jail_selftest(void);

#ifdef __cplusplus
}
#endif
#endif /* KIRA_SYMLINK_JAIL_H */
