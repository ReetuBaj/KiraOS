#ifndef KIRA_METAL_VK_H
#define KIRA_METAL_VK_H

#include "kira_shader.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/*
 * KiraOS Wave 33 Team 3B - Clean-Room Metal-to-Vulkan (KIRA_SHADER_API_METAL_VK)
 * Pipeline Demuxer, AIR-to-SPIR-V Descriptor Mapper, Sync2 Barrier Translator,
 * and Deterministic L1/L2 Shader Cache Key Derivation Module.
 *
 * Pure C11, zero external libraries beyond libc, 0 B BSS.
 */

#ifdef __cplusplus
extern "C" {
#endif

/* Status / error codes */
#define KIRA_METAL_OK                   0
#define KIRA_METAL_ERR_ARGS            -1
#define KIRA_METAL_ERR_TRUNCATED       -2
#define KIRA_METAL_ERR_MAGIC           -3
#define KIRA_METAL_ERR_BOUNDS          -4
#define KIRA_METAL_ERR_OVERFLOW        -5
#define KIRA_METAL_ERR_BAD_RECORD      -6
#define KIRA_METAL_ERR_TOO_MANY        -7
#define KIRA_METAL_ERR_BAD_BINDING     -8
#define KIRA_METAL_ERR_DUP_BINDING     -9
#define KIRA_METAL_ERR_BAD_BARRIER    -10

/* .metallib container constants */
#define KIRA_METAL_MTLB_MAGIC          0x424C544DU /* "MTLB" little-endian */
#define KIRA_METAL_MTLB_HEADER_SIZE    88U
#define KIRA_METAL_MAX_FUNCTIONS       32U
#define KIRA_METAL_FN_NAME_MAX         64U

/* Metal function types (MTLB TYPE tag) */
typedef enum {
    KIRA_METAL_FN_VERTEX       = 0,
    KIRA_METAL_FN_FRAGMENT     = 1,
    KIRA_METAL_FN_KERNEL       = 2,
    KIRA_METAL_FN_VISIBLE      = 3,
    KIRA_METAL_FN_INTERSECTION = 4,
    KIRA_METAL_FN_MESH         = 5,
    KIRA_METAL_FN_OBJECT       = 6
} kira_metal_fn_type_t;

/* Parsed .metallib header */
typedef struct {
    uint16_t ver_major;
    uint16_t ver_minor;
    uint16_t flags;
    uint8_t  os_type;
    uint8_t  os_ver_major;
    uint64_t file_size;
    uint64_t fn_list_offset;
    uint64_t fn_list_size;
    uint64_t public_md_offset;
    uint64_t public_md_size;
    uint64_t private_md_offset;
    uint64_t private_md_size;
    uint64_t bitcode_offset;
    uint64_t bitcode_size;
} kira_metal_mtlb_header_t;

/* Parsed .metallib function entry */
typedef struct {
    char                 name[KIRA_METAL_FN_NAME_MAX];
    kira_metal_fn_type_t type;
    uint64_t             public_md_off;
    uint64_t             private_md_off;
    uint64_t             bitcode_off;
    uint64_t             bitcode_size;
    uint8_t              air_hash[32];
    bool                 has_hash;
} kira_metal_fn_entry_t;

/* Demuxed .metallib container summary */
typedef struct {
    kira_metal_mtlb_header_t header;
    uint32_t                 fn_count;
    kira_metal_fn_entry_t    functions[KIRA_METAL_MAX_FUNCTIONS];
} kira_metal_mtlb_t;

/* AIR-to-SPIR-V fixed Vulkan descriptor set assignments */
#define KIRA_METAL_VK_SET_BUFFERS      0U
#define KIRA_METAL_VK_SET_TEXTURES     1U
#define KIRA_METAL_VK_SET_SAMPLERS     2U
#define KIRA_METAL_VK_SET_ARG_BUFFERS  3U
#define KIRA_METAL_VK_SET_COUNT        4U

/* Metal per-stage resource index limits */
#define KIRA_METAL_MAX_BUFFERS         31U
#define KIRA_METAL_MAX_TEXTURES        128U
#define KIRA_METAL_MAX_SAMPLERS        16U
#define KIRA_METAL_MAX_ARG_BUFFERS     8U
#define KIRA_METAL_MAX_LAYOUT_BINDINGS 64U

/* AIR resource kinds */
typedef enum {
    KIRA_METAL_RES_BUFFER       = 0,
    KIRA_METAL_RES_TEXTURE      = 1,
    KIRA_METAL_RES_SAMPLER      = 2,
    KIRA_METAL_RES_ARG_BUFFER   = 3
} kira_metal_res_kind_t;

/* Vulkan descriptor type codes (clean-room numeric values) */
typedef enum {
    KIRA_METAL_VK_DESC_SAMPLER        = 0,
    KIRA_METAL_VK_DESC_SAMPLED_IMAGE  = 2,
    KIRA_METAL_VK_DESC_STORAGE_IMAGE  = 3,
    KIRA_METAL_VK_DESC_UNIFORM_BUFFER = 6,
    KIRA_METAL_VK_DESC_STORAGE_BUFFER = 7
} kira_metal_vk_desc_type_t;

/* Input AIR binding declaration */
typedef struct {
    kira_metal_res_kind_t kind;
    uint32_t              metal_index;
    uint32_t              stage_mask;  /* kira_shader_stage_t bitmask */
    uint32_t              array_count; /* >= 1 */
    bool                  read_write;
} kira_metal_binding_t;

/* Output SPIR-V / Vulkan descriptor binding */
typedef struct {
    uint32_t                  vk_set;
    uint32_t                  vk_binding;
    kira_metal_vk_desc_type_t vk_desc_type;
    uint32_t                  stage_mask;
    uint32_t                  descriptor_count;
} kira_metal_vk_binding_t;

/* Mapped SPIR-V / Vulkan pipeline descriptor layout */
typedef struct {
    kira_shader_api_t       api; /* Always KIRA_SHADER_API_METAL_VK */
    uint32_t                binding_count;
    uint32_t                set_counts[KIRA_METAL_VK_SET_COUNT];
    kira_metal_vk_binding_t bindings[KIRA_METAL_MAX_LAYOUT_BINDINGS];
} kira_metal_vk_layout_t;

/* Metal render/compute/blit stage bitmask for barrier translation */
#define KIRA_METAL_STAGE_VERTEX        (1U << 0)
#define KIRA_METAL_STAGE_FRAGMENT      (1U << 1)
#define KIRA_METAL_STAGE_COMPUTE       (1U << 2)
#define KIRA_METAL_STAGE_BLIT          (1U << 3)
#define KIRA_METAL_STAGE_ACCEL_STRUCT  (1U << 4)
#define KIRA_METAL_STAGE_ALL_MASK      0x1FU

/* Metal resource access bitmask */
#define KIRA_METAL_ACCESS_READ         (1U << 0)
#define KIRA_METAL_ACCESS_WRITE        (1U << 1)
#define KIRA_METAL_ACCESS_SAMPLED      (1U << 2)
#define KIRA_METAL_ACCESS_RENDER_TGT   (1U << 3)
#define KIRA_METAL_ACCESS_TRANSFER_RD  (1U << 4)
#define KIRA_METAL_ACCESS_TRANSFER_WR  (1U << 5)
#define KIRA_METAL_ACCESS_ALL_MASK     0x3FU

/* Vulkan VK_PIPELINE_STAGE_2_* bitmasks */
#define KIRA_VK_STAGE2_NONE            0ULL
#define KIRA_VK_STAGE2_VERTEX_SHADER   (1ULL << 3)
#define KIRA_VK_STAGE2_FRAGMENT_SHADER (1ULL << 7)
#define KIRA_VK_STAGE2_COLOR_ATTACH    (1ULL << 10)
#define KIRA_VK_STAGE2_COMPUTE_SHADER  (1ULL << 11)
#define KIRA_VK_STAGE2_COPY            (1ULL << 32)
#define KIRA_VK_STAGE2_ACCEL_BUILD     (1ULL << 25)

/* Vulkan VK_ACCESS_2_* bitmasks */
#define KIRA_VK_ACCESS2_NONE           0ULL
#define KIRA_VK_ACCESS2_SHADER_READ    (1ULL << 5)
#define KIRA_VK_ACCESS2_SHADER_WRITE   (1ULL << 6)
#define KIRA_VK_ACCESS2_COLOR_WRITE    (1ULL << 8)
#define KIRA_VK_ACCESS2_TRANSFER_READ  (1ULL << 11)
#define KIRA_VK_ACCESS2_TRANSFER_WRITE (1ULL << 12)
#define KIRA_VK_ACCESS2_SAMPLED_READ   (1ULL << 32)

/* Translated Vulkan sync2 memory barrier */
typedef struct {
    uint64_t src_stage_mask;
    uint64_t src_access_mask;
    uint64_t dst_stage_mask;
    uint64_t dst_access_mask;
} kira_metal_vk_barrier_t;

/* Mesa llvmpipe virtual PCI vendor ID */
#define KIRA_GPU_VENDOR_LLVMPIPE       0x10005U

/* Deterministic L1 (FNV-1a) / L2 (256-bit SHA-like) shader cache key */
typedef struct {
    kira_shader_api_t api;                  /* KIRA_SHADER_API_METAL_VK */
    uint64_t          l1_fnv1a;             /* Fast 64-bit FNV-1a L1 lookup key */
    uint64_t          l2_digest[4];         /* 256-bit deterministic L2 key */
    bool              llvmpipe_gl_fallback; /* True on software renderer (llvmpipe/lavapipe) */
} kira_metal_vk_cache_key_t;

/* .metallib header & function-list demuxer */
int kira_metal_mtlb_parse(const uint8_t *buf,
                          size_t buf_len,
                          kira_metal_mtlb_t *out_lib);

/* AIR-to-SPIR-V descriptor layout mapper (Sets 0..3) */
int kira_metal_vk_map_descriptors(const kira_metal_binding_t *in_bindings,
                                  size_t count,
                                  kira_metal_vk_layout_t *out_layout);

/* Metal stage/access -> Vulkan sync2 barrier translator */
int kira_metal_vk_translate_barrier(uint32_t src_metal_stages,
                                    uint32_t src_metal_access,
                                    uint32_t dst_metal_stages,
                                    uint32_t dst_metal_access,
                                    kira_metal_vk_barrier_t *out_barrier);

/* Software renderer detection (llvmpipe / lavapipe / softpipe / swiftshader) */
bool kira_metal_vk_is_software_renderer(uint32_t vendor_id, const char *driver_name);

/* Deterministic FNV-1a (L1) + SHA-like 256-bit (L2) shader cache key derivation */
int kira_metal_vk_derive_cache_key(const kira_metal_fn_entry_t *fn,
                                   const kira_metal_vk_layout_t *layout,
                                   uint32_t vendor_id,
                                   uint32_t driver_version,
                                   const char *driver_name,
                                   kira_metal_vk_cache_key_t *out_key);

/* Module self-test: returns 0 on pass, non-zero on failure */
int kira_metal_vk_selftest(void);

#ifdef __cplusplus
}
#endif

#endif /* KIRA_METAL_VK_H */
