#ifndef KIRA_KMOD_H
#define KIRA_KMOD_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Return codes */
#define KIRA_KMOD_OK             0
#define KIRA_KMOD_ERR_INVALID   -1
#define KIRA_KMOD_ERR_IO        -2
#define KIRA_KMOD_ERR_SYNTAX    -3
#define KIRA_KMOD_ERR_OVERFLOW  -4
#define KIRA_KMOD_ERR_NOT_FOUND -5

/* Default Linux kernel modules pseudo-file path */
#define KIRA_KMOD_DEFAULT_PATH  "/proc/modules"

/* Fixed capacity limits (stack/static-friendly, zero external dependencies) */
#define KIRA_KMOD_NAME_MAX       64
#define KIRA_KMOD_HOLDERS_MAX   256
#define KIRA_KMOD_TAINT_MAX      16
#define KIRA_KMOD_MAX_MODULES   512

/* Module taint flag bitmask */
#define KIRA_KMOD_TAINT_NONE        0U
#define KIRA_KMOD_TAINT_PROPRIETARY (1U << 0) /* P */
#define KIRA_KMOD_TAINT_FORCED      (1U << 1) /* F */
#define KIRA_KMOD_TAINT_STAGING     (1U << 2) /* C */
#define KIRA_KMOD_TAINT_OUT_OF_TREE (1U << 3) /* O */
#define KIRA_KMOD_TAINT_UNSIGNED    (1U << 4) /* E */
#define KIRA_KMOD_TAINT_LIVEPATCH   (1U << 5) /* K */

/* Module lifecycle state as reported by /proc/modules */
typedef enum {
    KIRA_KMOD_STATE_UNKNOWN   = 0,
    KIRA_KMOD_STATE_LIVE      = 1,
    KIRA_KMOD_STATE_LOADING   = 2,
    KIRA_KMOD_STATE_UNLOADING = 3
} kira_kmod_state_t;

/* Hardware driver classification */
typedef enum {
    KIRA_KMOD_CLASS_OTHER   = 0,
    KIRA_KMOD_CLASS_GPU     = 1,
    KIRA_KMOD_CLASS_STORAGE = 2,
    KIRA_KMOD_CLASS_WIFI    = 3
} kira_kmod_class_t;

/* Single parsed /proc/modules entry */
typedef struct {
    char              name[KIRA_KMOD_NAME_MAX];
    uint64_t          size_bytes;
    int32_t           refcount;       /* -1 if '-' (CONFIG_MODULE_UNLOAD=n) */
    uint32_t          holder_count;
    char              holders[KIRA_KMOD_HOLDERS_MAX];
    kira_kmod_state_t state;
    uint64_t          load_addr;
    char              taint[KIRA_KMOD_TAINT_MAX];
    uint32_t          taint_flags;
    kira_kmod_class_t driver_class;
    uint32_t          line_number;
} kira_kmod_entry_t;

/* Aggregated inventory statistics */
typedef struct {
    size_t   total_modules;
    uint64_t total_memory_bytes;
    size_t   live_count;
    size_t   loading_count;
    size_t   unloading_count;
    size_t   gpu_count;
    size_t   storage_count;
    size_t   wifi_count;
    size_t   other_count;
    size_t   tainted_count;
    uint64_t gpu_memory_bytes;
    uint64_t storage_memory_bytes;
    uint64_t wifi_memory_bytes;
} kira_kmod_stats_t;

/* Complete kernel module inventory */
typedef struct {
    kira_kmod_entry_t entries[KIRA_KMOD_MAX_MODULES];
    size_t            count;
    size_t            skipped_malformed;
    bool              truncated;
    kira_kmod_stats_t stats;
} kira_kmod_inventory_t;

/* Initialize/reset an inventory structure */
void kira_kmod_init(kira_kmod_inventory_t *inv);

/* Classify a module name into GPU, Storage, Wi-Fi, or Other */
kira_kmod_class_t kira_kmod_classify(const char *module_name);

/* Human-readable string helpers */
const char *kira_kmod_state_str(kira_kmod_state_t state);
const char *kira_kmod_class_str(kira_kmod_class_t cls);

/* Parse a single /proc/modules line into an entry */
int kira_kmod_parse_line(const char *line, uint32_t line_number,
                         kira_kmod_entry_t *out);

/* Parse an in-memory /proc/modules text buffer */
int kira_kmod_parse_buffer(const char *buf, size_t len,
                           kira_kmod_inventory_t *inv);

/* Load and parse /proc/modules (or a custom file path if non-NULL) */
int kira_kmod_load_file(const char *path, kira_kmod_inventory_t *inv);

/* Look up a module by name (treats '-' and '_' as equivalent per Linux kmod) */
const kira_kmod_entry_t *kira_kmod_find(const kira_kmod_inventory_t *inv,
                                        const char *name);

/* Filter inventory entries by driver class; returns number written to out_ptrs */
size_t kira_kmod_filter_by_class(const kira_kmod_inventory_t *inv,
                                 kira_kmod_class_t cls,
                                 const kira_kmod_entry_t **out_ptrs,
                                 size_t max_out);

/* Filter inventory entries by lifecycle state; returns number written to out_ptrs */
size_t kira_kmod_filter_by_state(const kira_kmod_inventory_t *inv,
                                 kira_kmod_state_t state,
                                 const kira_kmod_entry_t **out_ptrs,
                                 size_t max_out);

/* Sort inventory entries in-place by memory footprint descending (tie-break by name) */
int kira_kmod_sort_by_memory_desc(kira_kmod_inventory_t *inv);

/* Format a human-readable inventory summary into buf; returns bytes written or <0 on error */
int kira_kmod_format_summary(const kira_kmod_inventory_t *inv,
                             char *buf, size_t buf_size);

#ifdef __cplusplus
}
#endif

#endif /* KIRA_KMOD_H */
