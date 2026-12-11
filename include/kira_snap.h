#ifndef KIRA_SNAP_H
#define KIRA_SNAP_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/*
 * KiraOS v0.8.0 Incremental Backup & Directory Snapshot Diff Engine
 * Pure C11, 100% self-contained, zero external dependencies.
 *
 * Capabilities:
 *   - Recursive directory tree scanning into a lexicographically sorted
 *     snapshot manifest (relative path, size, mtime, 64-bit FNV-1a hash)
 *   - Linear-time O(N + M) two-pointer snapshot comparison producing
 *     ADDED, MODIFIED, DELETED, and UNCHANGED diff records with byte metrics
 *   - Atomic manifest serialization and validated loading with escaping for
 *     arbitrary POSIX filenames and 64-bit FNV-1a integrity verification
 */

#define KIRA_SNAP_MAGIC          "KIRA_SNAP_V1"
#define KIRA_SNAP_FORMAT_VERSION 1U
#define KIRA_SNAP_PATH_MAX       1024U
#define KIRA_SNAP_FNV1A_OFFSET   0xcbf29ce484222325ULL
#define KIRA_SNAP_FNV1A_PRIME    0x00000100000001b3ULL

/* Status / error codes */
#define KIRA_SNAP_OK              0
#define KIRA_SNAP_ERR_ARGS       -1
#define KIRA_SNAP_ERR_NOMEM      -2
#define KIRA_SNAP_ERR_IO         -3
#define KIRA_SNAP_ERR_PATH_LONG  -4
#define KIRA_SNAP_ERR_PARSE      -5
#define KIRA_SNAP_ERR_CORRUPT    -6
#define KIRA_SNAP_ERR_NOT_DIR    -7

typedef enum {
    KIRA_SNAP_UNCHANGED = 0,
    KIRA_SNAP_ADDED     = 1,
    KIRA_SNAP_MODIFIED  = 2,
    KIRA_SNAP_DELETED   = 3
} kira_snap_status_t;

/* Bitmask describing which attributes changed between snapshots */
#define KIRA_SNAP_CHG_NONE  0x00U
#define KIRA_SNAP_CHG_SIZE  0x01U
#define KIRA_SNAP_CHG_HASH  0x02U
#define KIRA_SNAP_CHG_MTIME 0x04U

typedef struct {
    char     *rel_path; /* Normalized relative path using '/' separators */
    uint64_t  size;     /* Regular file size in bytes */
    int64_t   mtime;    /* Modification timestamp (Unix epoch seconds) */
    uint64_t  hash;     /* 64-bit FNV-1a content hash */
} kira_snap_entry_t;

typedef struct {
    uint32_t           format_version;
    int64_t            created_at;
    char               root_path[KIRA_SNAP_PATH_MAX];
    kira_snap_entry_t *entries;
    size_t             count;
    size_t             capacity;
    uint64_t           total_bytes;
} kira_snap_manifest_t;

typedef struct {
    char               *rel_path;
    kira_snap_status_t  status;
    uint32_t            change_flags;
    uint64_t            old_size;
    uint64_t            new_size;
    int64_t             old_mtime;
    int64_t             new_mtime;
    uint64_t            old_hash;
    uint64_t            new_hash;
} kira_snap_diff_entry_t;

typedef struct {
    kira_snap_diff_entry_t *entries;
    size_t                  count;
    size_t                  capacity;
    size_t                  added_count;
    size_t                  modified_count;
    size_t                  deleted_count;
    size_t                  unchanged_count;
    uint64_t                bytes_added;
    uint64_t                bytes_modified;
    uint64_t                bytes_deleted;
} kira_snap_diff_t;

/* Lifecycle management */
void kira_snap_manifest_init(kira_snap_manifest_t *manifest);
void kira_snap_manifest_free(kira_snap_manifest_t *manifest);
void kira_snap_diff_init(kira_snap_diff_t *diff);
void kira_snap_diff_free(kira_snap_diff_t *diff);

/* 64-bit FNV-1a content hashing */
uint64_t kira_snap_fnv1a_init(void);
uint64_t kira_snap_fnv1a_update(uint64_t hash, const void *data, size_t len);
uint64_t kira_snap_fnv1a_buffer(const void *data, size_t len);
int kira_snap_hash_file(const char *path, uint64_t *out_hash, uint64_t *out_size);

/* Directory scanning, lookup, and manifest integrity */
int kira_snap_scan(const char *root_dir, kira_snap_manifest_t *out_manifest);
const kira_snap_entry_t *kira_snap_find(const kira_snap_manifest_t *manifest,
                                        const char *rel_path);
uint64_t kira_snap_manifest_checksum(const kira_snap_manifest_t *manifest);

/* Snapshot comparison (produces ADDED/MODIFIED/DELETED/UNCHANGED records) */
int kira_snap_diff(const kira_snap_manifest_t *old_manifest,
                   const kira_snap_manifest_t *new_manifest,
                   kira_snap_diff_t *out_diff);

/* Atomic manifest serialization and validated loading */
int kira_snap_save(const kira_snap_manifest_t *manifest, const char *file_path);
int kira_snap_load(const char *file_path, kira_snap_manifest_t *out_manifest);

/* Human-readable string helpers */
const char *kira_snap_status_name(kira_snap_status_t status);
const char *kira_snap_strerror(int err);

#endif /* KIRA_SNAP_H */
