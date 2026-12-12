#ifndef KIRA_DYLD4_FIXUPS_H
#define KIRA_DYLD4_FIXUPS_H

#include <errno.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Kira-Dyld4Fixups (N167-lite) — Clean-Room macOS/iOS Mach-O dyld4 Chained Fixups,
 * FairPlay Fail-Closed Gate, Bundle Confinement, and Entitlement Verifier.
 *
 * Pure ISO C11, 0 B static .bss (caller-owned structs only), zero heap, zero libm.
 * Strictly uses kira_dyld4_* / KIRA_DYLD4_* prefix to avoid collisions with
 * kira_dyld_cache.h and kira_macho.h.
 */

/* Return codes */
#define KIRA_DYLD4_OK                  0
#define KIRA_DYLD4_ERR_ARG            -1
#define KIRA_DYLD4_ERR_TRUNCATED      -2
#define KIRA_DYLD4_ERR_VERSION        -3
#define KIRA_DYLD4_ERR_FORMAT         -4
#define KIRA_DYLD4_ERR_BOUNDS         -5
#define KIRA_DYLD4_ERR_OVERFLOW       -6
#define KIRA_DYLD4_ERR_ORDINAL        -7
#define KIRA_DYLD4_ERR_CHAIN_CYCLE    -8
#define KIRA_DYLD4_ERR_NOFOLLOW       -9
#define KIRA_DYLD4_ERR_PATH_ESCAPE   -10
#define KIRA_DYLD4_ERR_ENTITLEMENT   -11
#define KIRA_DYLD4_ERR_MAGIC         -12

#ifdef EACCES
#define KIRA_DYLD4_ERR_ENCRYPTED     (-EACCES)
#else
#define KIRA_DYLD4_ERR_ENCRYPTED     (-13)
#endif

/* dyld4 chained fixups header constants */
#define KIRA_DYLD4_FIXUPS_HDR_SIZE        28U
#define KIRA_DYLD4_FIXUPS_VERSION_0        0U
#define KIRA_DYLD4_SYMBOLS_UNCOMPRESSED    0U
#define KIRA_DYLD4_MAX_IMPORTS         65536U
#define KIRA_DYLD4_MAX_CHAIN_STEPS     65536U

/* dyld4 import table formats (matching Apple DYLD_CHAINED_IMPORT*) */
#define KIRA_DYLD4_CHAINED_IMPORT          1U
#define KIRA_DYLD4_CHAINED_IMPORT_ADDEND   2U
#define KIRA_DYLD4_CHAINED_IMPORT_ADDEND64 3U

/* Mach-O FairPlay encryption load command constants */
#define KIRA_DYLD4_MACHO_MAGIC_64          0xFEEDFACFU
#define KIRA_DYLD4_MACHO_HEADER64_SIZE     32U
#define KIRA_DYLD4_MACHO_MAX_LOAD_CMDS   4096U
#define KIRA_DYLD4_LC_ENCRYPTION_INFO      0x00000021U
#define KIRA_DYLD4_LC_ENCRYPTION_INFO_64   0x0000002CU
#define KIRA_DYLD4_LC_ENC_INFO_SIZE        20U
#define KIRA_DYLD4_LC_ENC_INFO_64_SIZE     24U

/* Bundle confinement and entitlement limits */
#define KIRA_DYLD4_MAX_PATH              1024U
#define KIRA_DYLD4_MAX_ENTITLEMENTS_SIZE 65536U

/* Portable O_NOFOLLOW bit matching host ABI even under strict -std=c11 */
#ifdef O_NOFOLLOW
#define KIRA_DYLD4_O_NOFOLLOW ((uint32_t)O_NOFOLLOW)
#elif defined(__APPLE__)
#define KIRA_DYLD4_O_NOFOLLOW 0x00000100U
#elif defined(__aarch64__)
#define KIRA_DYLD4_O_NOFOLLOW 0x00010000U
#else
#define KIRA_DYLD4_O_NOFOLLOW 0x00020000U
#endif

/* Supported dyld4 chained pointer formats */
typedef enum {
    KIRA_DYLD4_PTR_ARM64E = 1, /* DYLD_CHAINED_PTR_ARM64E (stride = 8 bytes) */
    KIRA_DYLD4_PTR_64     = 2  /* DYLD_CHAINED_PTR_64     (stride = 4 bytes) */
} kira_dyld4_ptr_format_t;

/* Entitlement verification mode */
typedef enum {
    KIRA_DYLD4_MODE_RELEASE = 0,
    KIRA_DYLD4_MODE_DEBUG   = 1
} kira_dyld4_build_mode_t;

/* Parsed dyld_chained_fixups_header (28 bytes on disk, little-endian) */
typedef struct {
    uint32_t fixups_version;
    uint32_t starts_offset;
    uint32_t imports_offset;
    uint32_t symbols_offset;
    uint32_t imports_count;
    uint32_t imports_format;
    uint32_t symbols_format;
} kira_dyld4_fixups_hdr_t;

/* Decoded 64-bit chained fixup pointer */
typedef struct {
    bool     is_bind;
    bool     is_auth;
    bool     has_next;
    uint32_t next_raw;
    size_t   next_offset;
    uint32_t ordinal;
    int64_t  addend;
    uint64_t target;
    uint8_t  high8;
    uint16_t diversity;
    uint8_t  key;
    bool     addr_div;
} kira_dyld4_decoded_ptr_t;

/* FairPlay LC_ENCRYPTION_INFO(_64) inspection output */
typedef struct {
    bool     found;
    uint32_t cmd;
    uint32_t cryptoff;
    uint32_t cryptsize;
    uint32_t cryptid;
} kira_dyld4_fairplay_info_t;

/* Return byte size of one import entry (4, 8, or 16), or 0 if invalid format. */
size_t kira_dyld4_import_entry_size(uint32_t imports_format);

/*
 * Parse and bounds-check a dyld4 chained fixups header from buf[0..len).
 * Enforces fixups_version == 0, valid imports_format (1..3), symbols_format == 0,
 * and overflow-checked bounds for starts_offset, imports_offset, and symbols_offset.
 */
int kira_dyld4_parse_fixups_header(const uint8_t *buf, size_t len,
                                   kira_dyld4_fixups_hdr_t *out_hdr);

/*
 * Decode a single 64-bit chained fixup pointer in DYLD_CHAINED_PTR_64 or
 * DYLD_CHAINED_PTR_ARM64E format. Validates reserved bits, optional ordinal
 * upper bound (when max_imports > 0), and strict forward next-delta bounds
 * within [cur_offset, region_size) to prevent infinite pointer chains.
 */
int kira_dyld4_decode_ptr64(uint64_t raw_ptr,
                            kira_dyld4_ptr_format_t fmt,
                            size_t cur_offset,
                            size_t region_size,
                            uint32_t max_imports,
                            kira_dyld4_decoded_ptr_t *out_ptr);

/*
 * Walk and validate a full chained pointer list starting at start_offset within
 * region[0..region_size), enforcing strict forward progression and max_steps.
 * Writes decoded node count to out_count if non-NULL.
 */
int kira_dyld4_validate_chain(const uint8_t *region,
                              size_t region_size,
                              size_t start_offset,
                              kira_dyld4_ptr_format_t fmt,
                              uint32_t max_imports,
                              uint32_t max_steps,
                              uint32_t *out_count);

/*
 * Inspect a Mach-O 64-bit binary for LC_ENCRYPTION_INFO_64 (and 32-bit
 * LC_ENCRYPTION_INFO). Returns 0 ONLY when cryptid == 0 (unencrypted) across
 * all encryption load commands; returns KIRA_DYLD4_ERR_ENCRYPTED (-EACCES)
 * fail-closed whenever cryptid != 0, or a negative error code on malformed input.
 */
int kira_dyld4_check_fairplay_failclosed(const uint8_t *macho_buf,
                                         size_t macho_len,
                                         kira_dyld4_fairplay_info_t *out_info);

/*
 * Verify .app/.ipa bundle path confinement: requires KIRA_DYLD4_O_NOFOLLOW in
 * open_flags, validates bundle_root has a .app or .ipa bundle anchor without
 * traversal, and rejects absolute paths, drive prefixes, backslashes, or '..'
 * components in rel_path.
 */
int kira_dyld4_verify_bundle_confinement(const char *bundle_root,
                                         const char *rel_path,
                                         uint32_t open_flags);

/*
 * Fail-closed entitlement XML gate: rejects embedded NUL bytes, rejects
 * com.apple.private.skip-library-validation in all modes, and rejects
 * get-task-allow in KIRA_DYLD4_MODE_RELEASE.
 */
int kira_dyld4_verify_entitlements(const char *entitlements_xml,
                                   size_t entitlements_len,
                                   kira_dyld4_build_mode_t mode);

/* Built-in selftest suite; returns 0 on PASS. */
int kira_dyld4_fixups_selftest(void);

#ifdef __cplusplus
}
#endif

#endif /* KIRA_DYLD4_FIXUPS_H */
