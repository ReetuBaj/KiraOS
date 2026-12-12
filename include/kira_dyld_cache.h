#ifndef KIRA_DYLD_CACHE_H
#define KIRA_DYLD_CACHE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Kira-DyldCache (N113) — Clean-Room dyld Shared Cache Header & Image Index Validator
 * Pure C11, zero heap, zero static mutable state, bounded offset validation.
 */

#define KIRA_DYLD_MAGIC_LEN       16u
#define KIRA_DYLD_MAX_MAPPINGS    16u
#define KIRA_DYLD_MAX_IMAGES      4096u
#define KIRA_DYLD_MIN_HEADER_SIZE 64u

typedef enum {
    KIRA_DYLD_OK = 0,
    KIRA_DYLD_ERR_ARG = -1,
    KIRA_DYLD_ERR_TRUNCATED = -2,
    KIRA_DYLD_ERR_MAGIC = -3,
    KIRA_DYLD_ERR_BOUNDS = -4,
    KIRA_DYLD_ERR_LIMIT = -5,
    KIRA_DYLD_ERR_OVERLAP = -6
} kira_dyld_rc_t;

typedef enum {
    KIRA_DYLD_ARCH_UNKNOWN = 0,
    KIRA_DYLD_ARCH_X86_64  = 1,
    KIRA_DYLD_ARCH_X86_64H = 2,
    KIRA_DYLD_ARCH_ARM64   = 3,
    KIRA_DYLD_ARCH_ARM64E  = 4
} kira_dyld_arch_t;

typedef struct {
    uint64_t address;
    uint64_t size;
    uint64_t file_offset;
    uint32_t max_prot;
    uint32_t init_prot;
} kira_dyld_mapping_t;

typedef struct {
    char             magic[KIRA_DYLD_MAGIC_LEN + 1u];
    kira_dyld_arch_t arch;
    uint32_t         mapping_offset;
    uint32_t         mapping_count;
    uint32_t         images_offset;
    uint32_t         images_count;
    uint64_t         dyld_base_address;
    bool             has_wx_violation;
} kira_dyld_header_t;

/* Parse and validate a dyld_v1 shared cache header and mapping table from memory. */
int kira_dyld_parse_header(const uint8_t *buf, size_t len,
                           kira_dyld_header_t *out_hdr,
                           kira_dyld_mapping_t *out_maps,
                           size_t max_maps);

/* Look up an image path in a validated dyld_v1 buffer; writes vm_addr if found. */
int kira_dyld_find_image(const uint8_t *buf, size_t len,
                         const kira_dyld_header_t *hdr,
                         const char *target_path,
                         uint64_t *out_vm_addr);

/* Return human-readable arch string. */
const char *kira_dyld_arch_name(kira_dyld_arch_t arch);

/* Built-in selftest (0 on pass). */
int kira_dyld_cache_selftest(void);

#ifdef __cplusplus
}
#endif

#endif /* KIRA_DYLD_CACHE_H */
