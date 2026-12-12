#include "kira_rosetta_bin.h"

#include <string.h>

static uint32_t kira_read_be32(const uint8_t *p)
{
    return ((uint32_t)p[0] << 24) |
           ((uint32_t)p[1] << 16) |
           ((uint32_t)p[2] << 8)  |
           ((uint32_t)p[3]);
}

static uint32_t kira_read_le32(const uint8_t *p)
{
    return ((uint32_t)p[0])       |
           ((uint32_t)p[1] << 8)  |
           ((uint32_t)p[2] << 16) |
           ((uint32_t)p[3] << 24);
}

static uint32_t kira_read_u32(const uint8_t *p, bool is_le)
{
    return is_le ? kira_read_le32(p) : kira_read_be32(p);
}

static uint64_t kira_read_be64(const uint8_t *p)
{
    return ((uint64_t)p[0] << 56) |
           ((uint64_t)p[1] << 48) |
           ((uint64_t)p[2] << 40) |
           ((uint64_t)p[3] << 32) |
           ((uint64_t)p[4] << 24) |
           ((uint64_t)p[5] << 16) |
           ((uint64_t)p[6] << 8)  |
           ((uint64_t)p[7]);
}

static uint64_t kira_read_le64(const uint8_t *p)
{
    return ((uint64_t)p[0])       |
           ((uint64_t)p[1] << 8)  |
           ((uint64_t)p[2] << 16) |
           ((uint64_t)p[3] << 24) |
           ((uint64_t)p[4] << 32) |
           ((uint64_t)p[5] << 40) |
           ((uint64_t)p[6] << 48) |
           ((uint64_t)p[7] << 56);
}

static uint64_t kira_read_u64(const uint8_t *p, bool is_le)
{
    return is_le ? kira_read_le64(p) : kira_read_be64(p);
}

static bool kira_host_arch_valid(kira_host_arch_t arch)
{
    return (arch == KIRA_HOST_ARCH_X86_64) ||
           (arch == KIRA_HOST_ARCH_ARM64)  ||
           (arch == KIRA_HOST_ARCH_ARM64E);
}

static bool kira_is_all_zero_sha256(const uint8_t digest[KIRA_ROSETTA_CACHE_KEY_LEN])
{
    uint32_t acc = 0U;
    for (size_t i = 0U; i < KIRA_ROSETTA_CACHE_KEY_LEN; ++i) {
        acc |= (uint32_t)digest[i];
    }
    return acc == 0U;
}

static bool kira_slice_is_arm64e(const kira_fat_slice_desc_t *s)
{
    return (s->cputype == KIRA_CPU_TYPE_ARM64) &&
           ((s->cpusubtype & KIRA_CPU_SUBTYPE_MASK) == KIRA_CPU_SUBTYPE_ARM64E);
}

static bool kira_slice_is_arm64(const kira_fat_slice_desc_t *s)
{
    return (s->cputype == KIRA_CPU_TYPE_ARM64) &&
           ((s->cpusubtype & KIRA_CPU_SUBTYPE_MASK) == KIRA_CPU_SUBTYPE_ARM64_ALL);
}

static bool kira_slice_is_x86_64(const kira_fat_slice_desc_t *s)
{
    return s->cputype == KIRA_CPU_TYPE_X86_64;
}

kira_rosetta_status_t kira_rosetta_init(
    kira_rosetta_ctx_t *ctx,
    kira_host_arch_t host_arch,
    bool allow_aot_fallback)
{
    if (ctx == NULL || !kira_host_arch_valid(host_arch)) {
        return KIRA_ROSETTA_ERR_INVAL;
    }

    (void)memset(ctx, 0, sizeof(*ctx));
    ctx->host_arch = host_arch;
    ctx->allow_aot_fallback = allow_aot_fallback;
    ctx->enforce_strict_wx = true;

    return KIRA_ROSETTA_OK;
}

kira_rosetta_status_t kira_rosetta_select_fat_slice(
    kira_rosetta_ctx_t *ctx,
    const uint8_t *fat_hdr_buf,
    size_t fat_hdr_len,
    uint64_t total_file_bytes,
    kira_slice_selection_t *out_selection)
{
    if (ctx == NULL || fat_hdr_buf == NULL || out_selection == NULL) {
        return KIRA_ROSETTA_ERR_INVAL;
    }
    if (!kira_host_arch_valid(ctx->host_arch)) {
        return KIRA_ROSETTA_ERR_INVAL;
    }

    (void)memset(out_selection, 0, sizeof(*out_selection));

    if (total_file_bytes == 0ULL || total_file_bytes > KIRA_ROSETTA_MAX_IMAGE_BYTES) {
        return KIRA_ROSETTA_ERR_SLICE_BOUNDS;
    }
    if (fat_hdr_len < 4U) {
        return KIRA_ROSETTA_ERR_SLICE_BOUNDS;
    }

    const uint32_t magic = kira_read_be32(fat_hdr_buf);
    bool is_64 = false;
    bool is_le = false;

    if (magic == KIRA_FAT_MAGIC_32) {
        is_64 = false;
        is_le = false;
    } else if (magic == KIRA_FAT_CIGAM_32) {
        is_64 = false;
        is_le = true;
    } else if (magic == KIRA_FAT_MAGIC_64) {
        is_64 = true;
        is_le = false;
    } else if (magic == KIRA_FAT_CIGAM_64) {
        is_64 = true;
        is_le = true;
    } else {
        return KIRA_ROSETTA_ERR_BAD_MAGIC;
    }

    if (fat_hdr_len < 8U) {
        return KIRA_ROSETTA_ERR_SLICE_BOUNDS;
    }

    const uint32_t nfat_arch = kira_read_u32(fat_hdr_buf + 4U, is_le);
    if (nfat_arch == 0U || nfat_arch > KIRA_ROSETTA_MAX_SLICES) {
        return KIRA_ROSETTA_ERR_TOO_MANY_SLICES;
    }

    const size_t entry_size = is_64 ? 32U : 20U;
    if ((size_t)nfat_arch > (fat_hdr_len - 8U) / entry_size) {
        return KIRA_ROSETTA_ERR_SLICE_BOUNDS;
    }

    const uint64_t hdr_bytes = 8ULL + (uint64_t)nfat_arch * (uint64_t)entry_size;
    kira_fat_slice_desc_t slices[KIRA_ROSETTA_MAX_SLICES] = {0};

    for (uint32_t i = 0U; i < nfat_arch; ++i) {
        const uint8_t *p = fat_hdr_buf + 8U + (size_t)i * entry_size;
        kira_fat_slice_desc_t *s = &slices[i];

        if (!is_64) {
            s->cputype = kira_read_u32(p + 0U, is_le);
            s->cpusubtype = kira_read_u32(p + 4U, is_le);
            s->offset = (uint64_t)kira_read_u32(p + 8U, is_le);
            s->size = (uint64_t)kira_read_u32(p + 12U, is_le);
            s->align_shift = kira_read_u32(p + 16U, is_le);
            s->reserved = 0U;
        } else {
            s->cputype = kira_read_u32(p + 0U, is_le);
            s->cpusubtype = kira_read_u32(p + 4U, is_le);
            s->offset = kira_read_u64(p + 8U, is_le);
            s->size = kira_read_u64(p + 16U, is_le);
            s->align_shift = kira_read_u32(p + 24U, is_le);
            s->reserved = kira_read_u32(p + 28U, is_le);
        }

        if (s->align_shift < 12U || s->align_shift > 16U) {
            return KIRA_ROSETTA_ERR_SLICE_BOUNDS;
        }
        const uint64_t align_mask = (1ULL << s->align_shift) - 1ULL;
        if ((s->offset & align_mask) != 0ULL) {
            return KIRA_ROSETTA_ERR_SLICE_BOUNDS;
        }
        if (s->size == 0ULL || s->offset < hdr_bytes || s->offset > total_file_bytes) {
            return KIRA_ROSETTA_ERR_SLICE_BOUNDS;
        }
        if (s->size > total_file_bytes - s->offset) {
            return KIRA_ROSETTA_ERR_SLICE_BOUNDS;
        }
    }

    /* Reject overlapping slice ranges to prevent Mach-O polyglot attacks */
    for (uint32_t i = 0U; i < nfat_arch; ++i) {
        const uint64_t i_start = slices[i].offset;
        const uint64_t i_end = i_start + slices[i].size;
        for (uint32_t j = i + 1U; j < nfat_arch; ++j) {
            const uint64_t j_start = slices[j].offset;
            const uint64_t j_end = j_start + slices[j].size;
            if (i_start < j_end && j_start < i_end) {
                return KIRA_ROSETTA_ERR_SLICE_BOUNDS;
            }
        }
    }

    uint32_t best_idx = KIRA_ROSETTA_MAX_SLICES;
    int best_rank = 0;
    kira_exec_mode_t best_mode = KIRA_EXEC_MODE_NATIVE;
    bool best_pac_strip = false;

    for (uint32_t i = 0U; i < nfat_arch; ++i) {
        const kira_fat_slice_desc_t *s = &slices[i];
        int rank = 0;
        kira_exec_mode_t mode = KIRA_EXEC_MODE_NATIVE;
        bool pac_strip = false;

        if (ctx->host_arch == KIRA_HOST_ARCH_ARM64E) {
            if (kira_slice_is_arm64e(s)) {
                rank = 3;
                mode = KIRA_EXEC_MODE_NATIVE;
            } else if (kira_slice_is_arm64(s)) {
                rank = 2;
                mode = KIRA_EXEC_MODE_NATIVE;
            } else if (kira_slice_is_x86_64(s) && ctx->allow_aot_fallback) {
                rank = 1;
                mode = KIRA_EXEC_MODE_AOT_TRANSLATED;
            }
        } else if (ctx->host_arch == KIRA_HOST_ARCH_ARM64) {
            if (kira_slice_is_arm64(s)) {
                rank = 3;
                mode = KIRA_EXEC_MODE_NATIVE;
            } else if (kira_slice_is_arm64e(s)) {
                rank = 2;
                mode = KIRA_EXEC_MODE_NATIVE;
                pac_strip = true;
            } else if (kira_slice_is_x86_64(s) && ctx->allow_aot_fallback) {
                rank = 1;
                mode = KIRA_EXEC_MODE_AOT_TRANSLATED;
            }
        } else if (ctx->host_arch == KIRA_HOST_ARCH_X86_64) {
            if (kira_slice_is_x86_64(s)) {
                rank = 3;
                mode = KIRA_EXEC_MODE_NATIVE;
            } else if (kira_slice_is_arm64(s) && ctx->allow_aot_fallback) {
                rank = 2;
                mode = KIRA_EXEC_MODE_AOT_TRANSLATED;
            } else if (kira_slice_is_arm64e(s) && ctx->allow_aot_fallback) {
                rank = 1;
                mode = KIRA_EXEC_MODE_AOT_TRANSLATED;
                pac_strip = true;
            }
        }

        if (rank > best_rank) {
            best_rank = rank;
            best_idx = i;
            best_mode = mode;
            best_pac_strip = pac_strip;
        }
    }

    if (best_rank == 0 || best_idx >= nfat_arch) {
        return KIRA_ROSETTA_ERR_NO_COMPAT_SLICE;
    }

    out_selection->slice = slices[best_idx];
    out_selection->mode = best_mode;
    out_selection->slice_index = best_idx;
    out_selection->requires_pac_strip = best_pac_strip;
    ctx->slices_parsed_total += (uint64_t)nfat_arch;

    return KIRA_ROSETTA_OK;
}

kira_rosetta_status_t kira_rosetta_validate_aot_cache(
    const kira_rosetta_ctx_t *ctx,
    const kira_slice_selection_t *selection,
    const kira_aot_cache_desc_t *cache_desc)
{
    if (ctx == NULL || selection == NULL || cache_desc == NULL) {
        return KIRA_ROSETTA_ERR_INVAL;
    }
    if (selection->mode != KIRA_EXEC_MODE_AOT_TRANSLATED) {
        return KIRA_ROSETTA_ERR_AOT_CACHE_INVALID;
    }
    if (cache_desc->translator_abi_ver != KIRA_ROSETTA_AOT_ABI_V1) {
        return KIRA_ROSETTA_ERR_AOT_CACHE_INVALID;
    }
    if (cache_desc->aot_code_size == 0ULL ||
        cache_desc->aot_code_size > KIRA_ROSETTA_MAX_IMAGE_BYTES) {
        return KIRA_ROSETTA_ERR_AOT_CACHE_INVALID;
    }
    if (cache_desc->source_slice_offset != selection->slice.offset ||
        cache_desc->source_slice_size != selection->slice.size) {
        return KIRA_ROSETTA_ERR_AOT_CACHE_INVALID;
    }
    if (kira_is_all_zero_sha256(cache_desc->source_sha256) ||
        kira_is_all_zero_sha256(cache_desc->aot_sha256)) {
        return KIRA_ROSETTA_ERR_AOT_CACHE_INVALID;
    }

    return KIRA_ROSETTA_OK;
}

kira_rosetta_status_t kira_rosetta_jit_register_region(
    kira_rosetta_ctx_t *ctx,
    uint64_t base_addr,
    uint64_t length,
    uint32_t initial_prot,
    uint32_t *out_slot)
{
    if (ctx == NULL || out_slot == NULL) {
        return KIRA_ROSETTA_ERR_INVAL;
    }
    if ((initial_prot & ~0x07U) != 0U) {
        return KIRA_ROSETTA_ERR_INVAL;
    }
    if ((initial_prot & (KIRA_PROT_WRITE | KIRA_PROT_EXEC)) ==
        (KIRA_PROT_WRITE | KIRA_PROT_EXEC)) {
        ctx->wx_denials_total++;
        return KIRA_ROSETTA_ERR_WX_VIOLATION;
    }
    if (base_addr == 0ULL || length == 0ULL) {
        return KIRA_ROSETTA_ERR_UNALIGNED_JIT;
    }
    if ((base_addr % KIRA_ROSETTA_APPLE_PAGE_SIZE) != 0ULL ||
        (length % KIRA_ROSETTA_APPLE_PAGE_SIZE) != 0ULL) {
        return KIRA_ROSETTA_ERR_UNALIGNED_JIT;
    }
    if (base_addr > UINT64_MAX - length) {
        return KIRA_ROSETTA_ERR_UNALIGNED_JIT;
    }

    const uint64_t new_end = base_addr + length;
    uint32_t free_slot = KIRA_ROSETTA_MAX_JIT_REGIONS;

    for (uint32_t i = 0U; i < KIRA_ROSETTA_MAX_JIT_REGIONS; ++i) {
        if (ctx->regions[i].active) {
            const uint64_t r_start = ctx->regions[i].base_addr;
            const uint64_t r_end = r_start + ctx->regions[i].length;
            if (base_addr < r_end && r_start < new_end) {
                return KIRA_ROSETTA_ERR_REGION_OVERLAP;
            }
        } else if (free_slot == KIRA_ROSETTA_MAX_JIT_REGIONS) {
            free_slot = i;
        }
    }

    if (free_slot >= KIRA_ROSETTA_MAX_JIT_REGIONS ||
        ctx->region_count >= KIRA_ROSETTA_MAX_JIT_REGIONS) {
        return KIRA_ROSETTA_ERR_REGION_FULL;
    }

    ctx->regions[free_slot].base_addr = base_addr;
    ctx->regions[free_slot].length = length;
    ctx->regions[free_slot].current_prot = initial_prot;
    ctx->regions[free_slot].transition_count = 0U;
    ctx->regions[free_slot].active = true;
    ctx->region_count++;
    *out_slot = free_slot;

    return KIRA_ROSETTA_OK;
}

kira_rosetta_status_t kira_rosetta_jit_transition_prot(
    kira_rosetta_ctx_t *ctx,
    uint32_t slot,
    uint32_t new_prot)
{
    if (ctx == NULL || slot >= KIRA_ROSETTA_MAX_JIT_REGIONS) {
        return KIRA_ROSETTA_ERR_INVAL;
    }
    if (!ctx->regions[slot].active) {
        return KIRA_ROSETTA_ERR_INVAL;
    }
    if ((new_prot & ~0x07U) != 0U) {
        return KIRA_ROSETTA_ERR_INVAL;
    }
    if ((new_prot & (KIRA_PROT_WRITE | KIRA_PROT_EXEC)) ==
        (KIRA_PROT_WRITE | KIRA_PROT_EXEC)) {
        ctx->wx_denials_total++;
        return KIRA_ROSETTA_ERR_WX_VIOLATION;
    }

    const uint32_t cur = ctx->regions[slot].current_prot;
    const uint32_t rw = KIRA_PROT_READ | KIRA_PROT_WRITE;
    const uint32_t rx = KIRA_PROT_READ | KIRA_PROT_EXEC;

    if (!((cur == rw && new_prot == rx) || (cur == rx && new_prot == rw))) {
        ctx->wx_denials_total++;
        return KIRA_ROSETTA_ERR_WX_VIOLATION;
    }

    ctx->regions[slot].current_prot = new_prot;
    ctx->regions[slot].transition_count++;

    return KIRA_ROSETTA_OK;
}

kira_rosetta_status_t kira_rosetta_verify_runtime_abi(
    kira_rosetta_ctx_t *ctx,
    const kira_slice_selection_t *selection,
    const kira_objc_swift_abi_info_t *abi_info)
{
    if (ctx == NULL || selection == NULL || abi_info == NULL) {
        return KIRA_ROSETTA_ERR_INVAL;
    }

    if ((abi_info->bridge_flags & KIRA_ABI_BRIDGE_OBJC_V2) != 0U) {
        if (abi_info->objc_abi_version != 2U) {
            return KIRA_ROSETTA_ERR_ABI_MISMATCH;
        }
    }

    if ((abi_info->bridge_flags & KIRA_ABI_BRIDGE_SWIFT_5) != 0U) {
        if (abi_info->swift_abi_version < 5U || abi_info->swift_abi_version > 7U) {
            return KIRA_ROSETTA_ERR_ABI_MISMATCH;
        }
    }

    if ((abi_info->bridge_flags & KIRA_ABI_BRIDGE_PAC_KEYS) != 0U) {
        const bool is_arm64e = kira_slice_is_arm64e(&selection->slice);
        if (!is_arm64e && !selection->requires_pac_strip) {
            return KIRA_ROSETTA_ERR_ABI_MISMATCH;
        }
    }

    ctx->abi_checks_passed++;
    return KIRA_ROSETTA_OK;
}

static void kira_write_be32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)((v >> 24) & 0xFFU);
    p[1] = (uint8_t)((v >> 16) & 0xFFU);
    p[2] = (uint8_t)((v >> 8)  & 0xFFU);
    p[3] = (uint8_t)(v & 0xFFU);
}

int kira_rosetta_bin_selftest(void)
{
    kira_rosetta_ctx_t ctx = {0};
    if (kira_rosetta_init(&ctx, KIRA_HOST_ARCH_ARM64E, true) != KIRA_ROSETTA_OK) {
        return -1;
    }
    if (!ctx.enforce_strict_wx) {
        return -2;
    }

    /* 1. Fat Mach-O 32-bit parsing & deterministic slice priority */
    uint8_t fat32[8U + 3U * 20U] = {0};
    kira_write_be32(fat32 + 0U, KIRA_FAT_MAGIC_32);
    kira_write_be32(fat32 + 4U, 3U);

    /* Slice 0: x86_64 @ 0x4000, size 0x4000, align 14 */
    kira_write_be32(fat32 + 8U + 0U, KIRA_CPU_TYPE_X86_64);
    kira_write_be32(fat32 + 8U + 4U, 0x00000003U);
    kira_write_be32(fat32 + 8U + 8U, 0x4000U);
    kira_write_be32(fat32 + 8U + 12U, 0x4000U);
    kira_write_be32(fat32 + 8U + 16U, 14U);

    /* Slice 1: arm64 @ 0x8000, size 0x4000, align 14 */
    kira_write_be32(fat32 + 28U + 0U, KIRA_CPU_TYPE_ARM64);
    kira_write_be32(fat32 + 28U + 4U, KIRA_CPU_SUBTYPE_ARM64_ALL);
    kira_write_be32(fat32 + 28U + 8U, 0x8000U);
    kira_write_be32(fat32 + 28U + 12U, 0x4000U);
    kira_write_be32(fat32 + 28U + 16U, 14U);

    /* Slice 2: arm64e @ 0xC000, size 0x4000, align 14 */
    kira_write_be32(fat32 + 48U + 0U, KIRA_CPU_TYPE_ARM64);
    kira_write_be32(fat32 + 48U + 4U, KIRA_CPU_SUBTYPE_ARM64E);
    kira_write_be32(fat32 + 48U + 8U, 0xC000U);
    kira_write_be32(fat32 + 48U + 12U, 0x4000U);
    kira_write_be32(fat32 + 48U + 16U, 14U);

    kira_slice_selection_t sel = {0};
    if (kira_rosetta_select_fat_slice(&ctx, fat32, sizeof(fat32), 0x10000ULL, &sel) != KIRA_ROSETTA_OK) {
        return -3;
    }
    if (sel.slice_index != 2U || sel.mode != KIRA_EXEC_MODE_NATIVE || sel.requires_pac_strip) {
        return -4;
    }

    /* Fail-closed: overlapping slices rejected */
    uint8_t overlap_fat[8U + 2U * 20U] = {0};
    (void)memcpy(overlap_fat, fat32, sizeof(overlap_fat));
    kira_write_be32(overlap_fat + 4U, 2U);
    kira_write_be32(overlap_fat + 28U + 8U, 0x4000U); /* overlaps slice 0 */
    if (kira_rosetta_select_fat_slice(&ctx, overlap_fat, sizeof(overlap_fat), 0x10000ULL, &sel) != KIRA_ROSETTA_ERR_SLICE_BOUNDS) {
        return -5;
    }

    /* 2. AOT cache validation on x86_64 slice */
    uint8_t x86_only[8U + 20U] = {0};
    (void)memcpy(x86_only, fat32, sizeof(x86_only));
    kira_write_be32(x86_only + 4U, 1U);
    if (kira_rosetta_select_fat_slice(&ctx, x86_only, sizeof(x86_only), 0x10000ULL, &sel) != KIRA_ROSETTA_OK) {
        return -6;
    }
    if (sel.mode != KIRA_EXEC_MODE_AOT_TRANSLATED) {
        return -7;
    }

    kira_aot_cache_desc_t cache = {0};
    cache.source_sha256[0] = 0xAAU;
    cache.aot_sha256[0] = 0xBBU;
    cache.source_slice_offset = 0x4000ULL;
    cache.source_slice_size = 0x4000ULL;
    cache.aot_code_size = 0x8000ULL;
    cache.translator_abi_ver = KIRA_ROSETTA_AOT_ABI_V1;
    if (kira_rosetta_validate_aot_cache(&ctx, &sel, &cache) != KIRA_ROSETTA_OK) {
        return -8;
    }

    /* Fail-closed: all-zero AOT sha256 */
    (void)memset(cache.aot_sha256, 0, sizeof(cache.aot_sha256));
    if (kira_rosetta_validate_aot_cache(&ctx, &sel, &cache) != KIRA_ROSETTA_ERR_AOT_CACHE_INVALID) {
        return -9;
    }

    /* 3. Strict W^X JIT region gate */
    uint32_t slot = 0U;
    if (kira_rosetta_jit_register_region(
            &ctx, 0x10000000ULL, KIRA_ROSETTA_APPLE_PAGE_SIZE,
            KIRA_PROT_READ | KIRA_PROT_WRITE, &slot) != KIRA_ROSETTA_OK) {
        return -10;
    }
    if (kira_rosetta_jit_transition_prot(&ctx, slot, KIRA_PROT_READ | KIRA_PROT_EXEC) != KIRA_ROSETTA_OK) {
        return -11;
    }
    if (kira_rosetta_jit_transition_prot(&ctx, slot, KIRA_PROT_READ | KIRA_PROT_WRITE) != KIRA_ROSETTA_OK) {
        return -12;
    }
    if (kira_rosetta_jit_transition_prot(
            &ctx, slot, KIRA_PROT_READ | KIRA_PROT_WRITE | KIRA_PROT_EXEC) != KIRA_ROSETTA_ERR_WX_VIOLATION) {
        return -13;
    }
    if (ctx.wx_denials_total == 0ULL) {
        return -14;
    }

    /* 4. Swift / ObjC ABI bridge verification */
    kira_objc_swift_abi_info_t abi = {0};
    abi.objc_abi_version = 2U;
    abi.swift_abi_version = 6U;
    abi.platform_id = 1U;
    abi.bridge_flags = KIRA_ABI_BRIDGE_OBJC_V2 | KIRA_ABI_BRIDGE_SWIFT_5;
    if (kira_rosetta_verify_runtime_abi(&ctx, &sel, &abi) != KIRA_ROSETTA_OK) {
        return -15;
    }

    /* Fail-closed: PAC keys on x86_64 slice */
    abi.bridge_flags |= KIRA_ABI_BRIDGE_PAC_KEYS;
    if (kira_rosetta_verify_runtime_abi(&ctx, &sel, &abi) != KIRA_ROSETTA_ERR_ABI_MISMATCH) {
        return -16;
    }

    return 0;
}
