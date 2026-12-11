#ifndef KIRA_DLC_H
#define KIRA_DLC_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/*
 * KiraOS v0.1.0-alpha Z5 Signed EROFS DLC Subsystem (RFC-W26-T1)
 * + K6a .kdlc v2 dm-verity EROFS, Policy Allowlist & -EIO Fail-Safe (RFC-W27-T1)
 * Pure C11, zero external dependencies.
 *
 * Verifies signed read-only EROFS DLC images prior to mount:
 *   - Opens image with O_RDONLY | O_NOFOLLOW | O_CLOEXEC
 *   - Enforces regular file, size >= 2048 bytes, and exact desc->image_size match
 *   - Validates little-endian EROFS superblock magic (0xE0F5E1E2) at offset 1024
 *   - Computes FIPS 180-4 SHA-256 over the full image and constant-time compares
 *   - Verifies RFC 8032 Ed25519 signature over canonical domain-separated transcript
 */

#define KIRA_EROFS_MAGIC        0xE0F5E1E2u
#define KIRA_EROFS_SUPER_OFFSET 1024u
#define KIRA_DLC_MIN_IMAGE_SIZE 2048u
#define KIRA_DLC_TRANSCRIPT_MAX 144u

typedef struct {
    char     id[64];
    uint32_t version;
    uint64_t image_size;
    uint8_t  sha256[32];
    uint8_t  sig[64];
} kira_dlc_desc_t;

/*
 * Build the canonical domain-separated signing transcript for `desc`:
 *   "KIRA-DLC-EROFS-V1\0" (18 bytes)
 *   || le32(id_len)
 *   || id[0..id_len-1]
 *   || le32(desc->version)
 *   || le64(desc->image_size)
 *   || desc->sha256[0..31]
 * Returns transcript byte length (> 0) on success, or 0 on invalid input.
 */
size_t kira_dlc_build_transcript(const kira_dlc_desc_t *desc,
                                 uint8_t *out_buf, size_t out_cap);

/*
 * Verify an EROFS DLC image at `img_path` against `desc` and Ed25519 `pubkey`.
 * Returns 0 on success, or a negative -errno code on failure:
 *   -EINVAL  : invalid arguments, non-regular file, size < 2048 or mismatch
 *   -ELOOP   : img_path is a symlink (rejected by O_NOFOLLOW)
 *   -EBADMSG : EROFS magic mismatch, SHA-256 mismatch, or invalid Ed25519 sig
 *   -errno   : underlying open/fstat/read error
 */
int kira_dlc_verify_erofs(const char *img_path,
                          const kira_dlc_desc_t *desc,
                          const uint8_t pubkey[32]);

/*
 * Return hardened read-only mount flags for verified DLC EROFS images:
 *   MS_RDONLY | MS_NOSUID | MS_NODEV
 */
unsigned long kira_dlc_mount_ro_flags(void);

/*
 * Built-in self-test: creates a synthetic 4096-byte EROFS image, signs it with
 * a test Ed25519 keypair, verifies valid pass + flipped signature fail + bad
 * magic fail, and unlinks the temporary image.
 * Returns 0 on success, negative on failure.
 */
int kira_dlc_selftest(void);

/* =========================================================================
 * K6a .kdlc v2 dm-verity EROFS, Policy Allowlist & -EIO Fail-Safe (RFC-W27-T1)
 * ========================================================================= */

#define KIRA_DLC_V2_MAGIC          0x4B444C32U /* "KDL2" */
#define KIRA_DLC_V2_VERSION        2U
#define KIRA_DLC_V2_BLOCK_SIZE     4096U
#define KIRA_DLC_V2_TRANSCRIPT_MAX 128U

/* MANDATORY: Optional DLC corruption MUST return -EIO, NEVER restart_on_corruption. */
#define KIRA_DLC_CORRUPT_EIO       0U

typedef struct {
    uint32_t magic;
    uint32_t version;
    char     dlc_id[48];
    uint64_t data_blocks;
    uint64_t hash_offset;
    uint32_t block_size;
    uint32_t corruption_mode;
    uint8_t  verity_root_hash[32];
    uint8_t  sig[64];
} kira_dlc_v2_desc_t;

typedef struct {
    char     dlc_id[48];
    uint32_t refcount;
    uint64_t last_release_ns;
    bool     mounted;
} kira_dlc_mount_slot_t;

/*
 * Build the canonical domain-separated signing transcript for a .kdlc v2 descriptor:
 *   "KIRA-DLC-V2\0" (12 bytes)
 *   || le32(desc->magic)
 *   || le32(desc->version)
 *   || le32(id_len)
 *   || desc->dlc_id[0..id_len-1]
 *   || le64(desc->data_blocks)
 *   || le64(desc->hash_offset)
 *   || le32(desc->block_size)
 *   || le32(desc->corruption_mode)
 *   || desc->verity_root_hash[0..31]
 * Returns transcript byte length (> 0) on success, or 0 on invalid input.
 */
size_t kira_dlc_v2_build_transcript(const kira_dlc_v2_desc_t *desc,
                                    uint8_t *out_buf, size_t out_cap);

/*
 * Validate a .kdlc v2 dm-verity descriptor and verify its Ed25519 signature.
 * Returns 0 on success, or a negative -errno code on failure:
 *   -EINVAL  : NULL args, bad magic/version, empty/unsafe dlc_id,
 *              block_size != 4096U, or invalid data_blocks/hash_offset
 *   -EPERM   : corruption_mode != KIRA_DLC_CORRUPT_EIO (fail-closed)
 *   -EBADMSG : Ed25519 signature verification failure
 */
int kira_dlc_v2_validate_desc(const kira_dlc_v2_desc_t *desc,
                              const uint8_t pubkey[32]);

/*
 * Check whether `dlc_id` is explicitly allowlisted in `policy_toml`.
 * Supports `allow = ["id1", "id2"]` (single- or multi-line) and
 * line-based `allow_id = id` entries.
 * Returns 0 iff `dlc_id` is explicitly allowlisted, else -EACCES.
 */
int kira_dlc_policy_check(const char *policy_toml, const char *dlc_id);

/*
 * Enforce read-only root ownership before LOOP_SET_FD to block truncation DoS:
 *   st_uid == 0, (st_mode & 0222U) == 0, st_size >= 4096U
 *   (and S_ISREG(st_mode) when file-type bits are present in st_mode).
 * Returns 0 on success, -EACCES on ownership/write-bit violation, -EINVAL otherwise.
 */
int kira_dlc_check_file_perms(uint32_t st_mode, uint32_t st_uid, uint64_t st_size);

/*
 * Mount-slot reference counting and idle/PSI-pressure unmount predicate.
 */
int  kira_dlc_ref_acquire(kira_dlc_mount_slot_t *s);
int  kira_dlc_ref_release(kira_dlc_mount_slot_t *s, uint64_t now_ns);
bool kira_dlc_should_unmount(const kira_dlc_mount_slot_t *s,
                             uint64_t now_ns,
                             uint64_t idle_ttl_ns,
                             bool psi_pressure);

#endif /* KIRA_DLC_H */
