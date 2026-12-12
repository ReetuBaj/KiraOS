#include "kira_rosetta_bin.h"

#include <stdio.h>

static void write_be32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)((v >> 24) & 0xFFU);
    p[1] = (uint8_t)((v >> 16) & 0xFFU);
    p[2] = (uint8_t)((v >> 8)  & 0xFFU);
    p[3] = (uint8_t)(v & 0xFFU);
}

static void write_be64(uint8_t *p, uint64_t v)
{
    p[0] = (uint8_t)((v >> 56) & 0xFFU);
    p[1] = (uint8_t)((v >> 48) & 0xFFU);
    p[2] = (uint8_t)((v >> 40) & 0xFFU);
    p[3] = (uint8_t)((v >> 32) & 0xFFU);
    p[4] = (uint8_t)((v >> 24) & 0xFFU);
    p[5] = (uint8_t)((v >> 16) & 0xFFU);
    p[6] = (uint8_t)((v >> 8)  & 0xFFU);
    p[7] = (uint8_t)(v & 0xFFU);
}

int main(void)
{
    if (kira_rosetta_bin_selftest() != 0) {
        (void)fprintf(stderr, "FAIL: kira_rosetta_bin_selftest failed\n");
        return 1;
    }

    kira_rosetta_ctx_t ctx = {0};
    if (kira_rosetta_init(&ctx, KIRA_HOST_ARCH_ARM64, true) != KIRA_ROSETTA_OK) {
        (void)fprintf(stderr, "FAIL: kira_rosetta_init failed\n");
        return 1;
    }

    /* Edge Case 1: Truncated Fat header (6 bytes with valid magic) */
    uint8_t trunc_hdr[6] = {0};
    write_be32(trunc_hdr, KIRA_FAT_MAGIC_32);
    kira_slice_selection_t sel = {0};
    if (kira_rosetta_select_fat_slice(&ctx, trunc_hdr, sizeof(trunc_hdr), 0x10000ULL, &sel) !=
        KIRA_ROSETTA_ERR_SLICE_BOUNDS) {
        (void)fprintf(stderr, "FAIL: truncated Fat header not rejected\n");
        return 1;
    }

    /* Edge Case 2: nfat_arch = 0xFFFFFFFF */
    uint8_t overflow_hdr[8] = {0};
    write_be32(overflow_hdr + 0U, KIRA_FAT_MAGIC_64);
    write_be32(overflow_hdr + 4U, 0xFFFFFFFFU);
    if (kira_rosetta_select_fat_slice(&ctx, overflow_hdr, sizeof(overflow_hdr), 0x10000ULL, &sel) !=
        KIRA_ROSETTA_ERR_TOO_MANY_SLICES) {
        (void)fprintf(stderr, "FAIL: nfat_arch=0xFFFFFFFF not rejected\n");
        return 1;
    }

    /* Edge Case 3: 64-bit Fat Mach-O with arm64e on ARM64 host -> requires_pac_strip=true */
    uint8_t fat64[8U + 32U] = {0};
    write_be32(fat64 + 0U, KIRA_FAT_MAGIC_64);
    write_be32(fat64 + 4U, 1U);
    write_be32(fat64 + 8U + 0U, KIRA_CPU_TYPE_ARM64);
    write_be32(fat64 + 8U + 4U, KIRA_CPU_SUBTYPE_ARM64E);
    write_be64(fat64 + 8U + 8U, 0x4000ULL);
    write_be64(fat64 + 8U + 16U, 0x4000ULL);
    write_be32(fat64 + 8U + 24U, 14U);
    if (kira_rosetta_select_fat_slice(&ctx, fat64, sizeof(fat64), 0x10000ULL, &sel) != KIRA_ROSETTA_OK ||
        !sel.requires_pac_strip) {
        (void)fprintf(stderr, "FAIL: 64-bit arm64e slice on ARM64 host check failed\n");
        return 1;
    }

    /* Edge Case 4: RWX rejection on jit_register_region and jit_transition_prot */
    uint32_t slot = 0U;
    if (kira_rosetta_jit_register_region(
            &ctx, 0x20000000ULL, KIRA_ROSETTA_APPLE_PAGE_SIZE,
            KIRA_PROT_READ | KIRA_PROT_WRITE | KIRA_PROT_EXEC, &slot) !=
        KIRA_ROSETTA_ERR_WX_VIOLATION) {
        (void)fprintf(stderr, "FAIL: RWX registration not rejected\n");
        return 1;
    }
    if (kira_rosetta_jit_register_region(
            &ctx, 0x20000000ULL, KIRA_ROSETTA_APPLE_PAGE_SIZE,
            KIRA_PROT_READ | KIRA_PROT_WRITE, &slot) != KIRA_ROSETTA_OK) {
        (void)fprintf(stderr, "FAIL: valid RW registration failed\n");
        return 1;
    }
    if (kira_rosetta_jit_transition_prot(
            &ctx, slot, KIRA_PROT_READ | KIRA_PROT_WRITE | KIRA_PROT_EXEC) !=
        KIRA_ROSETTA_ERR_WX_VIOLATION) {
        (void)fprintf(stderr, "FAIL: RWX transition not rejected\n");
        return 1;
    }

    /* Edge Case 5: ABI mismatch (ObjC v1, Swift 4, Swift 8) */
    kira_objc_swift_abi_info_t bad_objc = {0};
    bad_objc.objc_abi_version = 1U;
    bad_objc.bridge_flags = KIRA_ABI_BRIDGE_OBJC_V2;
    if (kira_rosetta_verify_runtime_abi(&ctx, &sel, &bad_objc) != KIRA_ROSETTA_ERR_ABI_MISMATCH) {
        (void)fprintf(stderr, "FAIL: ObjC v1 mismatch not rejected\n");
        return 1;
    }

    kira_objc_swift_abi_info_t bad_swift = {0};
    bad_swift.swift_abi_version = 4U;
    bad_swift.bridge_flags = KIRA_ABI_BRIDGE_SWIFT_5;
    if (kira_rosetta_verify_runtime_abi(&ctx, &sel, &bad_swift) != KIRA_ROSETTA_ERR_ABI_MISMATCH) {
        (void)fprintf(stderr, "FAIL: Swift 4 mismatch not rejected\n");
        return 1;
    }

    bad_swift.swift_abi_version = 8U;
    if (kira_rosetta_verify_runtime_abi(&ctx, &sel, &bad_swift) != KIRA_ROSETTA_ERR_ABI_MISMATCH) {
        (void)fprintf(stderr, "FAIL: Swift 8 mismatch not rejected\n");
        return 1;
    }

    (void)printf("PASS: test_w45_t3_rosetta_bin all assertions passed\n");
    return 0;
}
