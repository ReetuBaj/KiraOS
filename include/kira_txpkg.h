#ifndef KIRA_TXPKG_H
#define KIRA_TXPKG_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define KIRA_TXPKG_HASH_HEX_LEN 64U

#define KIRA_TRAIN_STATE_MAGIC 0x4B54524EU

typedef enum {
    KIRA_TRAIN_IDLE = 0,
    KIRA_TRAIN_PENDING_HEALTH = 1,
    KIRA_TRAIN_COMMITTED = 2,
    KIRA_TRAIN_ROLLED_BACK = 3
} kira_train_phase_t;

typedef struct {
    uint32_t magic;
    uint32_t version;
    uint64_t active_gen;
    uint64_t prev_gen;
    uint64_t security_epoch_floor;
    uint32_t phase;
    uint32_t boot_attempts;
    uint32_t denylist_count;
    uint32_t reserved;
    uint64_t denylist[16];
    uint8_t  pad[76];
    uint32_t crc32c;
} kira_train_state_t;

_Static_assert(sizeof(kira_train_state_t) == 256U, "kira_train_state_t must be 256B");

typedef struct {
    char     root_dir[256];
    uint64_t current_gen;
    uint64_t previous_gen;
    uint32_t cas_objects;
    uint32_t gc_reclaimed;
    bool     fsverity_supported;
} kira_txpkg_store_t;

int kira_txpkg_init(kira_txpkg_store_t *s, const char *root_dir);
int kira_txpkg_cas_put(kira_txpkg_store_t *s, const void *data, size_t len, char out_sha256_hex[65]);
int kira_txpkg_stage_gen(kira_txpkg_store_t *s, uint64_t gen_id, const char *rel_name, const char *sha256_hex);
int kira_txpkg_commit_swap(kira_txpkg_store_t *s, uint64_t gen_id); /* fsync files->dir->renameat2(RENAME_EXCHANGE)->parent fsync */
int kira_txpkg_rollback(kira_txpkg_store_t *s); /* atomic swap current <-> previous */
int kira_txpkg_gc_sweep(kira_txpkg_store_t *s, uint32_t *out_removed); /* mark-and-sweep reachable from current+previous */
int kira_txpkg_probe_fsverity(const char *file_path, bool *out_enabled);
int kira_txpkg_selftest(void);

/* K5a KiraTrainGuard Journal & Denylist */
uint32_t kira_txpkg_crc32c(const void *data, size_t len);
int kira_txpkg_train_save(const char *path, kira_train_state_t *st);
int kira_txpkg_train_load(const char *path, kira_train_state_t *out);
int kira_txpkg_denylist_add(kira_train_state_t *st, uint64_t gen_id);
bool kira_txpkg_denylist_contains(const kira_train_state_t *st, uint64_t gen_id);
int kira_txpkg_check_epoch_floor(const kira_train_state_t *st, uint64_t candidate_epoch, uint64_t candidate_gen);
#endif
