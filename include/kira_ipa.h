#ifndef KIRA_IPA_H
#define KIRA_IPA_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/*
 * KiraOS Wave 33 Team 3C — Clean-Room iOS .ipa & Mach-O FairPlay/ABI Bridge
 * Pure C11, zero external libraries beyond libc, zero heap allocations.
 */

#ifdef __cplusplus
extern "C" {
#endif

/* Status / error codes */
#define KIRA_IPA_OK                       0
#define KIRA_IPA_ERR_ARGS                -1
#define KIRA_IPA_ERR_TRUNCATED           -2
#define KIRA_IPA_ERR_BAD_ZIP             -3
#define KIRA_IPA_ERR_ZIP_SLIP            -4
#define KIRA_IPA_ERR_NO_PAYLOAD          -5
#define KIRA_IPA_ERR_NO_INFO_PLIST       -6
#define KIRA_IPA_ERR_NO_EXECUTABLE       -7
#define KIRA_IPA_ERR_MACHO_INVALID       -8
#define KIRA_IPA_ERR_FAIRPLAY_ENCRYPTED  -9
#define KIRA_IPA_ERR_UNSUPPORTED_ARCH   -10
#define KIRA_IPA_ERR_COMPRESSED         -11

/* ZIP signatures (little-endian) */
#define KIRA_IPA_ZIP_SIG_LFH       0x04034B50U
#define KIRA_IPA_ZIP_SIG_CDFH      0x02014B50U
#define KIRA_IPA_ZIP_SIG_EOCD      0x06054B50U

/* Mach-O magics */
#define KIRA_IPA_MACHO_MAGIC_32    0xFEEDFACEU
#define KIRA_IPA_MACHO_CIGAM_32    0xCEFAEDFEU
#define KIRA_IPA_MACHO_MAGIC_64    0xFEEDFACFU
#define KIRA_IPA_MACHO_CIGAM_64    0xCFFAEDFEU
#define KIRA_IPA_FAT_MAGIC_32      0xCAFEBABEU
#define KIRA_IPA_FAT_CIGAM_32      0xBEBAFECAU
#define KIRA_IPA_FAT_MAGIC_64      0xCAFEBABFU
#define KIRA_IPA_FAT_CIGAM_64      0xBFBAFECAU

/* Mach-O FairPlay encryption load commands */
#define KIRA_IPA_LC_ENCRYPTION_INFO    0x00000021U
#define KIRA_IPA_LC_ENCRYPTION_INFO_64 0x0000002CU

/* Mach-O CPU types */
#define KIRA_IPA_CPU_TYPE_X86      0x00000007U
#define KIRA_IPA_CPU_TYPE_X86_64   0x01000007U
#define KIRA_IPA_CPU_TYPE_ARM      0x0000000CU
#define KIRA_IPA_CPU_TYPE_ARM64    0x0100000CU

/* Architecture bitflags */
#define KIRA_IPA_ARCH_NONE         0U
#define KIRA_IPA_ARCH_ARM64        (1U << 0)
#define KIRA_IPA_ARCH_X86_64       (1U << 1)
#define KIRA_IPA_ARCH_ARM32        (1U << 2)
#define KIRA_IPA_ARCH_X86_32       (1U << 3)

/* Limits */
#define KIRA_IPA_PATH_MAX          256U
#define KIRA_IPA_APP_NAME_MAX      128U
#define KIRA_IPA_MAX_CD_ENTRIES    4096U
#define KIRA_IPA_MAX_LOAD_CMDS     4096U
#define KIRA_IPA_MAX_FAT_ARCHS     8U

typedef enum {
    KIRA_IPA_HOST_X86_64 = 0,
    KIRA_IPA_HOST_ARM64  = 1
} kira_ipa_host_arch_t;

typedef enum {
    KIRA_IPA_TRANS_NONE        = 0,
    KIRA_IPA_TRANS_NATIVE      = 1,
    KIRA_IPA_TRANS_FEX         = 2,
    KIRA_IPA_TRANS_QEMU_USER   = 3,
    KIRA_IPA_TRANS_UNSUPPORTED = 4
} kira_ipa_translator_t;

typedef struct {
    bool     valid_zip;
    bool     has_info_plist;
    bool     has_executable;
    uint16_t entry_count;
    uint32_t cd_offset;
    uint32_t cd_size;

    char     app_name[KIRA_IPA_APP_NAME_MAX];
    char     info_plist_path[KIRA_IPA_PATH_MAX];
    uint32_t info_plist_lfh_offset;
    uint32_t info_plist_comp_size;
    uint32_t info_plist_uncomp_size;
    uint16_t info_plist_method;

    char     exec_path[KIRA_IPA_PATH_MAX];
    uint32_t exec_lfh_offset;
    uint32_t exec_comp_size;
    uint32_t exec_uncomp_size;
    uint16_t exec_method;
} kira_ipa_info_t;

typedef struct {
    bool     valid_macho;
    bool     is_fat;
    bool     has_encryption_info;
    bool     fairplay_encrypted;
    uint32_t cryptid;
    uint32_t cryptoff;
    uint32_t cryptsize;
    uint32_t arch_flags;
    uint32_t primary_arch;
    uint32_t slice_count;
} kira_ipa_macho_info_t;

typedef struct {
    kira_ipa_host_arch_t  host_arch;
    uint32_t              guest_arch;
    kira_ipa_translator_t translator;
    bool                  needs_translation;
    bool                  needs_darwin_abi_shim;
    bool                  fail_closed;
    char                  interpreter[48];
    char                  reason[96];
} kira_ipa_translation_plan_t;

/*
 * Strict Zip-Slip validator for raw ZIP entry names (not necessarily NUL-terminated).
 * Rejects empty/oversized names, embedded NUL, leading '/' or '\', backslashes,
 * control characters, Windows drive prefixes, and any '..' path component.
 * Returns 1 if safe, 0 if unsafe.
 */
int kira_ipa_is_safe_entry(const uint8_t *name, size_t len);

/*
 * Scans an in-memory .ipa ZIP buffer via EOCD (0x06054b50) and CDFH (0x02014b50).
 * Rejects any archive containing a Zip-Slip path (KIRA_IPA_ERR_ZIP_SLIP).
 * Locates Payload/<App>.app/Info.plist and the bundle main executable.
 * Returns KIRA_IPA_OK on success or a negative KIRA_IPA_ERR_* code.
 */
int kira_ipa_scan_buffer(const uint8_t *buf, size_t len, kira_ipa_info_t *out);

/*
 * Extracts a pointer and length to a stored (uncompressed, method 0) entry's
 * payload inside an .ipa ZIP buffer using its Local File Header offset.
 * Returns KIRA_IPA_OK on success or a negative KIRA_IPA_ERR_* code.
 */
int kira_ipa_get_stored_payload(const uint8_t *buf, size_t len,
                                uint32_t lfh_offset, uint32_t expected_size,
                                const uint8_t **out_data, size_t *out_len);

/*
 * Inspects a Mach-O (32-bit, 64-bit, or Universal Fat) binary buffer.
 * Detects ARM64 / x86_64 architectures and fails closed with
 * KIRA_IPA_ERR_FAIRPLAY_ENCRYPTED if LC_ENCRYPTION_INFO (0x21) or
 * LC_ENCRYPTION_INFO_64 (0x2C) reports cryptid != 0 in any slice.
 */
int kira_ipa_inspect_macho(const uint8_t *buf, size_t len,
                           kira_ipa_macho_info_t *out);

/*
 * Builds an execution & user-mode translation plan (Native, FEX, or QEMU-user)
 * for the inspected Mach-O binary on the given host architecture.
 * Fails closed with KIRA_IPA_ERR_FAIRPLAY_ENCRYPTED if FairPlay DRM is active.
 */
int kira_ipa_build_translation_plan(const kira_ipa_macho_info_t *macho,
                                    kira_ipa_host_arch_t host_arch,
                                    bool prefer_fex,
                                    kira_ipa_translation_plan_t *out_plan);

/*
 * Built-in self-test covering EOCD/CDFH scanning, Zip-Slip rejection,
 * FairPlay fail-closed detection, and ARM64/x86_64 translation planning.
 * Returns 0 on pass, negative on failure.
 */
int kira_ipa_selftest(void);

#ifdef __cplusplus
}
#endif

#endif /* KIRA_IPA_H */
