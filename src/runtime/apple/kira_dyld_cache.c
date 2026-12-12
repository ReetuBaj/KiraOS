#include "kira_dyld_cache.h"

#include <string.h>

/* Clean-room dyld_v1 shared cache binary layout offsets (little-endian). */
#define DYLD_OFF_MAGIC          0u
#define DYLD_OFF_MAP_OFFSET     16u
#define DYLD_OFF_MAP_COUNT      20u
#define DYLD_OFF_IMG_OFFSET     24u
#define DYLD_OFF_IMG_COUNT      28u
#define DYLD_OFF_BASE_ADDR      32u
#define DYLD_MAPPING_ENTRY_SIZE 32u
#define DYLD_IMAGE_ENTRY_SIZE   32u

#define VM_PROT_WRITE 0x02u
#define VM_PROT_EXEC  0x04u

static uint32_t read_le32(const uint8_t *p) {
    return (uint32_t)p[0]
         | ((uint32_t)p[1] << 8)
         | ((uint32_t)p[2] << 16)
         | ((uint32_t)p[3] << 24);
}

static uint64_t read_le64(const uint8_t *p) {
    return (uint64_t)read_le32(p) | ((uint64_t)read_le32(p + 4u) << 32);
}

static kira_dyld_arch_t classify_magic(const uint8_t *magic) {
    if (memcmp(magic, "dyld_v1  x86_64", 15u) == 0 && magic[15] == '\0') {
        return KIRA_DYLD_ARCH_X86_64;
    }
    if (memcmp(magic, "dyld_v1 x86_64h", 15u) == 0 && magic[15] == '\0') {
        return KIRA_DYLD_ARCH_X86_64H;
    }
    if (memcmp(magic, "dyld_v1   arm64", 15u) == 0 && magic[15] == '\0') {
        return KIRA_DYLD_ARCH_ARM64;
    }
    if (memcmp(magic, "dyld_v1  arm64e", 15u) == 0 && magic[15] == '\0') {
        return KIRA_DYLD_ARCH_ARM64E;
    }
    return KIRA_DYLD_ARCH_UNKNOWN;
}

const char *kira_dyld_arch_name(kira_dyld_arch_t arch) {
    switch (arch) {
        case KIRA_DYLD_ARCH_X86_64:  return "x86_64";
        case KIRA_DYLD_ARCH_X86_64H: return "x86_64h";
        case KIRA_DYLD_ARCH_ARM64:   return "arm64";
        case KIRA_DYLD_ARCH_ARM64E:  return "arm64e";
        default:                     return "unknown";
    }
}

int kira_dyld_parse_header(const uint8_t *buf, size_t len,
                           kira_dyld_header_t *out_hdr,
                           kira_dyld_mapping_t *out_maps,
                           size_t max_maps) {
    if (!buf || !out_hdr) {
        return KIRA_DYLD_ERR_ARG;
    }
    memset(out_hdr, 0, sizeof(*out_hdr));
    if (len < KIRA_DYLD_MIN_HEADER_SIZE) {
        return KIRA_DYLD_ERR_TRUNCATED;
    }

    kira_dyld_arch_t arch = classify_magic(buf + DYLD_OFF_MAGIC);
    if (arch == KIRA_DYLD_ARCH_UNKNOWN) {
        return KIRA_DYLD_ERR_MAGIC;
    }

    memcpy(out_hdr->magic, buf, KIRA_DYLD_MAGIC_LEN);
    out_hdr->magic[KIRA_DYLD_MAGIC_LEN] = '\0';
    out_hdr->arch = arch;
    out_hdr->mapping_offset = read_le32(buf + DYLD_OFF_MAP_OFFSET);
    out_hdr->mapping_count  = read_le32(buf + DYLD_OFF_MAP_COUNT);
    out_hdr->images_offset  = read_le32(buf + DYLD_OFF_IMG_OFFSET);
    out_hdr->images_count   = read_le32(buf + DYLD_OFF_IMG_COUNT);
    out_hdr->dyld_base_address = read_le64(buf + DYLD_OFF_BASE_ADDR);

    if (out_hdr->mapping_count == 0u || out_hdr->mapping_count > KIRA_DYLD_MAX_MAPPINGS) {
        return KIRA_DYLD_ERR_LIMIT;
    }
    if (out_hdr->images_count > KIRA_DYLD_MAX_IMAGES) {
        return KIRA_DYLD_ERR_LIMIT;
    }

    uint64_t map_bytes = (uint64_t)out_hdr->mapping_count * DYLD_MAPPING_ENTRY_SIZE;
    if ((uint64_t)out_hdr->mapping_offset > (uint64_t)len ||
        map_bytes > (uint64_t)len - (uint64_t)out_hdr->mapping_offset) {
        return KIRA_DYLD_ERR_BOUNDS;
    }

    uint64_t img_bytes = (uint64_t)out_hdr->images_count * DYLD_IMAGE_ENTRY_SIZE;
    if (out_hdr->images_count > 0u) {
        if ((uint64_t)out_hdr->images_offset > (uint64_t)len ||
            img_bytes > (uint64_t)len - (uint64_t)out_hdr->images_offset) {
            return KIRA_DYLD_ERR_BOUNDS;
        }
    }

    kira_dyld_mapping_t local_maps[KIRA_DYLD_MAX_MAPPINGS];
    for (uint32_t i = 0; i < out_hdr->mapping_count; i++) {
        const uint8_t *p = buf + out_hdr->mapping_offset + (size_t)i * DYLD_MAPPING_ENTRY_SIZE;
        kira_dyld_mapping_t m;
        m.address     = read_le64(p + 0u);
        m.size        = read_le64(p + 8u);
        m.file_offset = read_le64(p + 16u);
        m.max_prot    = read_le32(p + 24u);
        m.init_prot   = read_le32(p + 28u);

        if (m.size == 0u || m.address > UINT64_MAX - m.size) {
            return KIRA_DYLD_ERR_BOUNDS;
        }
        if ((m.init_prot & (VM_PROT_WRITE | VM_PROT_EXEC)) == (VM_PROT_WRITE | VM_PROT_EXEC)) {
            out_hdr->has_wx_violation = true;
        }
        /* Reject overlapping virtual address ranges. */
        for (uint32_t j = 0; j < i; j++) {
            uint64_t a0 = local_maps[j].address;
            uint64_t a1 = a0 + local_maps[j].size;
            uint64_t b0 = m.address;
            uint64_t b1 = b0 + m.size;
            if (a0 < b1 && b0 < a1) {
                return KIRA_DYLD_ERR_OVERLAP;
            }
        }
        local_maps[i] = m;
        if (out_maps && i < max_maps) {
            out_maps[i] = m;
        }
    }

    return KIRA_DYLD_OK;
}

int kira_dyld_find_image(const uint8_t *buf, size_t len,
                         const kira_dyld_header_t *hdr,
                         const char *target_path,
                         uint64_t *out_vm_addr) {
    if (!buf || !hdr || !target_path || !target_path[0] || !out_vm_addr) {
        return KIRA_DYLD_ERR_ARG;
    }
    *out_vm_addr = 0u;
    size_t target_len = strlen(target_path);

    for (uint32_t i = 0; i < hdr->images_count; i++) {
        size_t entry_off = (size_t)hdr->images_offset + (size_t)i * DYLD_IMAGE_ENTRY_SIZE;
        if (entry_off + DYLD_IMAGE_ENTRY_SIZE > len) {
            return KIRA_DYLD_ERR_BOUNDS;
        }
        const uint8_t *e = buf + entry_off;
        uint64_t vm_addr = read_le64(e + 0u);
        uint32_t path_off = read_le32(e + 24u);
        if (path_off >= len) {
            return KIRA_DYLD_ERR_BOUNDS;
        }
        size_t max_rem = len - (size_t)path_off;
        const char *s = (const char *)(buf + path_off);
        if (target_len < max_rem && memcmp(s, target_path, target_len) == 0 && s[target_len] == '\0') {
            *out_vm_addr = vm_addr;
            return KIRA_DYLD_OK;
        }
    }
    return KIRA_DYLD_ERR_BOUNDS;
}

static void put_le32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8) & 0xFFu);
    p[2] = (uint8_t)((v >> 16) & 0xFFu);
    p[3] = (uint8_t)((v >> 24) & 0xFFu);
}

static void put_le64(uint8_t *p, uint64_t v) {
    put_le32(p, (uint32_t)(v & 0xFFFFFFFFu));
    put_le32(p + 4u, (uint32_t)(v >> 32));
}

int kira_dyld_cache_selftest(void) {
    uint8_t img[256];
    memset(img, 0, sizeof(img));

    memcpy(img, "dyld_v1  arm64e", 15u);
    put_le32(img + DYLD_OFF_MAP_OFFSET, 64u);
    put_le32(img + DYLD_OFF_MAP_COUNT, 1u);
    put_le32(img + DYLD_OFF_IMG_OFFSET, 96u);
    put_le32(img + DYLD_OFF_IMG_COUNT, 1u);
    put_le64(img + DYLD_OFF_BASE_ADDR, 0x180000000ULL);

    /* Mapping 0: RX text segment */
    put_le64(img + 64u + 0u, 0x180000000ULL);
    put_le64(img + 64u + 8u, 0x100000ULL);
    put_le64(img + 64u + 16u, 0ULL);
    put_le32(img + 64u + 24u, 5u);
    put_le32(img + 64u + 28u, 5u);

    /* Image 0: /usr/lib/libSystem.B.dylib */
    put_le64(img + 96u + 0u, 0x180010000ULL);
    put_le32(img + 96u + 24u, 160u);
    const char *lib = "/usr/lib/libSystem.B.dylib";
    memcpy(img + 160u, lib, strlen(lib) + 1u);

    kira_dyld_header_t hdr;
    kira_dyld_mapping_t maps[4];
    if (kira_dyld_parse_header(img, sizeof(img), &hdr, maps, 4u) != KIRA_DYLD_OK) {
        return -1;
    }
    if (hdr.arch != KIRA_DYLD_ARCH_ARM64E || hdr.has_wx_violation) {
        return -2;
    }

    uint64_t vm_addr = 0u;
    if (kira_dyld_find_image(img, sizeof(img), &hdr, lib, &vm_addr) != KIRA_DYLD_OK) {
        return -3;
    }
    if (vm_addr != 0x180010000ULL) {
        return -4;
    }

    /* Bad magic must fail closed */
    img[0] = 'X';
    if (kira_dyld_parse_header(img, sizeof(img), &hdr, maps, 4u) != KIRA_DYLD_ERR_MAGIC) {
        return -5;
    }
    return 0;
}
