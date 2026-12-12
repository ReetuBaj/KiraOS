#ifndef KIRA_ROSETTA_BIN_H
#define KIRA_ROSETTA_BIN_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Clean-room Mach-O & Fat Binary Constants */
#define KIRA_FAT_MAGIC_32          0xCAFEBABEU
#define KIRA_FAT_CIGAM_32          0xBEBAFECAU
#define KIRA_FAT_MAGIC_64          0xCAFEBABFU
#define KIRA_FAT_CIGAM_64          0xBFBAFECAU

#define KIRA_CPU_TYPE_X86_64       0x01000007U
#define KIRA_CPU_TYPE_ARM64        0x0100000CU
#define KIRA_CPU_SUBTYPE_ARM64_ALL 0x00000000U
#define KIRA_CPU_SUBTYPE_ARM64E    0x00000002U
#define KIRA_CPU_SUBTYPE_MASK      0x00FFFFFFU

/* Bounded Capacities (Zero Heap / Zero VLA) */
#define KIRA_ROSETTA_MAX_SLICES      8U
#define KIRA_ROSETTA_MAX_JIT_REGIONS 16U
#define KIRA_ROSETTA_CACHE_KEY_LEN   32U /* SHA-256 digest */
#define KIRA_ROSETTA_PAGE_SIZE       4096ULL
#define KIRA_ROSETTA_APPLE_PAGE_SIZE 16384ULL
#define KIRA_ROSETTA_MAX_IMAGE_BYTES (512ULL * 1024ULL * 1024ULL)

/* Protection Bits for W^X Policy Gate */
#define KIRA_PROT_NONE  0x00U
#define KIRA_PROT_READ  0x01U
#define KIRA_PROT_WRITE 0x02U
#define KIRA_PROT_EXEC  0x04U

/* Swift / ObjC ABI Bridge Flags */
#define KIRA_ABI_BRIDGE_OBJC_V2      0x01U
#define KIRA_ABI_BRIDGE_SWIFT_5      0x02U
#define KIRA_ABI_BRIDGE_PAC_KEYS     0x04U
#define KIRA_ABI_BRIDGE_DYLD_CHAINED 0x08U

typedef enum kira_rosetta_status {
    KIRA_ROSETTA_OK = 0,
    KIRA_ROSETTA_ERR_INVAL = -1,
    KIRA_ROSETTA_ERR_BAD_MAGIC = -2,
    KIRA_ROSETTA_ERR_TOO_MANY_SLICES = -3,
    KIRA_ROSETTA_ERR_SLICE_BOUNDS = -4,
    KIRA_ROSETTA_ERR_NO_COMPAT_SLICE = -5,
    KIRA_ROSETTA_ERR_WX_VIOLATION = -6,
    KIRA_ROSETTA_ERR_UNALIGNED_JIT = -7,
    KIRA_ROSETTA_ERR_REGION_OVERLAP = -8,
    KIRA_ROSETTA_ERR_REGION_FULL = -9,
    KIRA_ROSETTA_ERR_AOT_CACHE_INVALID = -10,
    KIRA_ROSETTA_ERR_ABI_MISMATCH = -11
} kira_rosetta_status_t;

typedef enum kira_host_arch {
    KIRA_HOST_ARCH_UNKNOWN = 0,
    KIRA_HOST_ARCH_X86_64 = 1,
    KIRA_HOST_ARCH_ARM64 = 2,
    KIRA_HOST_ARCH_ARM64E = 3
} kira_host_arch_t;

typedef enum kira_exec_mode {
    KIRA_EXEC_MODE_NATIVE = 1,
    KIRA_EXEC_MODE_AOT_TRANSLATED = 2
} kira_exec_mode_t;

typedef struct kira_fat_slice_desc {
    uint32_t cputype;
    uint32_t cpusubtype;
    uint64_t offset;
    uint64_t size;
    uint32_t align_shift; /* power-of-two shift, clamped [12..16] */
    uint32_t reserved;
} kira_fat_slice_desc_t;

typedef struct kira_slice_selection {
    kira_fat_slice_desc_t slice;
    kira_exec_mode_t mode;
    uint32_t slice_index;
    bool requires_pac_strip;
    uint8_t pad[7];
} kira_slice_selection_t;

typedef struct kira_aot_cache_desc {
    uint8_t source_sha256[KIRA_ROSETTA_CACHE_KEY_LEN];
    uint8_t aot_sha256[KIRA_ROSETTA_CACHE_KEY_LEN];
    uint64_t source_slice_offset;
    uint64_t source_slice_size;
    uint64_t aot_code_size;
    uint32_t translator_abi_ver; /* Must equal KIRA_ROSETTA_AOT_ABI_V1 (1U) */
    uint32_t flags;
} kira_aot_cache_desc_t;

#define KIRA_ROSETTA_AOT_ABI_V1 1U

typedef struct kira_jit_region {
    uint64_t base_addr;
    uint64_t length;
    uint32_t current_prot;
    uint32_t transition_count;
    bool active;
    uint8_t pad[7];
} kira_jit_region_t;

typedef struct kira_objc_swift_abi_info {
    uint32_t objc_abi_version;   /* Required: 2 */
    uint32_t swift_abi_version;  /* Required: 5..7 (0 if pure ObjC/C) */
    uint32_t platform_id;        /* 1=macOS, 2=iOS, 7=iOSSim */
    uint32_t min_os_packed;      /* (major<<16)|(minor<<8)|patch */
    uint32_t bridge_flags;
    uint32_t reserved;
} kira_objc_swift_abi_info_t;

typedef struct kira_rosetta_ctx {
    kira_host_arch_t host_arch;
    bool allow_aot_fallback;
    bool enforce_strict_wx;
    uint8_t pad[2];
    uint32_t region_count;
    kira_jit_region_t regions[KIRA_ROSETTA_MAX_JIT_REGIONS];
    uint64_t slices_parsed_total;
    uint64_t wx_denials_total;
    uint64_t abi_checks_passed;
} kira_rosetta_ctx_t;

_Static_assert(sizeof(kira_rosetta_ctx_t) <= 1024U, "kira_rosetta_ctx_t must stay <= 1 KiB");
_Static_assert(KIRA_ROSETTA_MAX_SLICES == 8U, "Slice table must remain bounded to 8");

kira_rosetta_status_t kira_rosetta_init(
    kira_rosetta_ctx_t *ctx,
    kira_host_arch_t host_arch,
    bool allow_aot_fallback);

kira_rosetta_status_t kira_rosetta_select_fat_slice(
    kira_rosetta_ctx_t *ctx,
    const uint8_t *fat_hdr_buf,
    size_t fat_hdr_len,
    uint64_t total_file_bytes,
    kira_slice_selection_t *out_selection);

kira_rosetta_status_t kira_rosetta_validate_aot_cache(
    const kira_rosetta_ctx_t *ctx,
    const kira_slice_selection_t *selection,
    const kira_aot_cache_desc_t *cache_desc);

kira_rosetta_status_t kira_rosetta_jit_register_region(
    kira_rosetta_ctx_t *ctx,
    uint64_t base_addr,
    uint64_t length,
    uint32_t initial_prot,
    uint32_t *out_slot);

kira_rosetta_status_t kira_rosetta_jit_transition_prot(
    kira_rosetta_ctx_t *ctx,
    uint32_t slot,
    uint32_t new_prot);

kira_rosetta_status_t kira_rosetta_verify_runtime_abi(
    kira_rosetta_ctx_t *ctx,
    const kira_slice_selection_t *selection,
    const kira_objc_swift_abi_info_t *abi_info);

int kira_rosetta_bin_selftest(void);

#ifdef __cplusplus
}
#endif
#endif /* KIRA_ROSETTA_BIN_H */
