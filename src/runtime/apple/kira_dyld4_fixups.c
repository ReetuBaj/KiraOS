#include "kira_dyld4_fixups.h"

#include <string.h>

/*
 * Kira-Dyld4Fixups (N167-lite) Implementation
 * Pure ISO C11, 0 B static .bss, zero malloc/free, zero libm.
 */

static uint32_t kira_dyld4_read_u32_le(const uint8_t *p) {
    return ((uint32_t)p[0]) |
           ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) |
           ((uint32_t)p[3] << 24);
}

static uint64_t kira_dyld4_read_u64_le(const uint8_t *p) {
    return ((uint64_t)p[0]) |
           ((uint64_t)p[1] << 8) |
           ((uint64_t)p[2] << 16) |
           ((uint64_t)p[3] << 24) |
           ((uint64_t)p[4] << 32) |
           ((uint64_t)p[5] << 40) |
           ((uint64_t)p[6] << 48) |
           ((uint64_t)p[7] << 56);
}

static void kira_dyld4_write_u32_le(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v & 0xFFU);
    p[1] = (uint8_t)((v >> 8) & 0xFFU);
    p[2] = (uint8_t)((v >> 16) & 0xFFU);
    p[3] = (uint8_t)((v >> 24) & 0xFFU);
}

static void kira_dyld4_write_u64_le(uint8_t *p, uint64_t v) {
    p[0] = (uint8_t)(v & 0xFFULL);
    p[1] = (uint8_t)((v >> 8) & 0xFFULL);
    p[2] = (uint8_t)((v >> 16) & 0xFFULL);
    p[3] = (uint8_t)((v >> 24) & 0xFFULL);
    p[4] = (uint8_t)((v >> 32) & 0xFFULL);
    p[5] = (uint8_t)((v >> 40) & 0xFFULL);
    p[6] = (uint8_t)((v >> 48) & 0xFFULL);
    p[7] = (uint8_t)((v >> 56) & 0xFFULL);
}

static size_t kira_dyld4_bounded_strlen(const char *s, size_t max_len) {
    size_t i = 0U;
    while (i < max_len && s[i] != '\0') {
        i++;
    }
    return i;
}

static bool kira_dyld4_mem_contains(const char *haystack, size_t hay_len,
                                    const char *needle, size_t needle_len) {
    size_t i;
    if (needle_len == 0U || needle_len > hay_len) {
        return false;
    }
    for (i = 0U; i <= hay_len - needle_len; i++) {
        if (haystack[i] == needle[0] &&
            memcmp(haystack + i, needle, needle_len) == 0) {
            return true;
        }
    }
    return false;
}

static bool kira_dyld4_path_has_dotdot(const char *path, size_t len) {
    size_t i = 0U;
    while (i < len) {
        size_t start = i;
        while (i < len && path[i] != '/') {
            i++;
        }
        size_t seg_len = i - start;
        if (seg_len == 2U && path[start] == '.' && path[start + 1U] == '.') {
            return true;
        }
        if (i < len && path[i] == '/') {
            i++;
        }
    }
    return false;
}

static bool kira_dyld4_has_bundle_anchor(const char *root, size_t len) {
    size_t i;
    if (len < 4U) {
        return false;
    }
    for (i = 0U; i + 4U <= len; i++) {
        if (root[i] == '.' &&
            ((root[i + 1U] == 'a' && root[i + 2U] == 'p' && root[i + 3U] == 'p') ||
             (root[i + 1U] == 'i' && root[i + 2U] == 'p' && root[i + 3U] == 'a'))) {
            size_t after = i + 4U;
            if (after == len || root[after] == '/') {
                return true;
            }
        }
    }
    return false;
}

size_t kira_dyld4_import_entry_size(uint32_t imports_format) {
    switch (imports_format) {
    case KIRA_DYLD4_CHAINED_IMPORT:
        return 4U;
    case KIRA_DYLD4_CHAINED_IMPORT_ADDEND:
        return 8U;
    case KIRA_DYLD4_CHAINED_IMPORT_ADDEND64:
        return 16U;
    default:
        return 0U;
    }
}

int kira_dyld4_parse_fixups_header(const uint8_t *buf, size_t len,
                                   kira_dyld4_fixups_hdr_t *out_hdr) {
    kira_dyld4_fixups_hdr_t hdr;
    size_t entry_size;
    uint64_t imports_bytes;

    if (out_hdr == NULL) {
        return KIRA_DYLD4_ERR_ARG;
    }
    memset(out_hdr, 0, sizeof(*out_hdr));

    if (buf == NULL) {
        return KIRA_DYLD4_ERR_ARG;
    }
    if (len < KIRA_DYLD4_FIXUPS_HDR_SIZE) {
        return KIRA_DYLD4_ERR_TRUNCATED;
    }

    hdr.fixups_version = kira_dyld4_read_u32_le(buf + 0U);
    hdr.starts_offset  = kira_dyld4_read_u32_le(buf + 4U);
    hdr.imports_offset = kira_dyld4_read_u32_le(buf + 8U);
    hdr.symbols_offset = kira_dyld4_read_u32_le(buf + 12U);
    hdr.imports_count  = kira_dyld4_read_u32_le(buf + 16U);
    hdr.imports_format = kira_dyld4_read_u32_le(buf + 20U);
    hdr.symbols_format = kira_dyld4_read_u32_le(buf + 24U);

    if (hdr.fixups_version != KIRA_DYLD4_FIXUPS_VERSION_0) {
        return KIRA_DYLD4_ERR_VERSION;
    }

    entry_size = kira_dyld4_import_entry_size(hdr.imports_format);
    if (entry_size == 0U) {
        return KIRA_DYLD4_ERR_FORMAT;
    }

    if (hdr.symbols_format != KIRA_DYLD4_SYMBOLS_UNCOMPRESSED) {
        return KIRA_DYLD4_ERR_FORMAT;
    }

    if (hdr.imports_count > KIRA_DYLD4_MAX_IMPORTS) {
        return KIRA_DYLD4_ERR_OVERFLOW;
    }

    /* starts_offset must lie after header and leave room for seg_count (uint32_t) */
    if (hdr.starts_offset < KIRA_DYLD4_FIXUPS_HDR_SIZE ||
        hdr.starts_offset > len ||
        (len - (size_t)hdr.starts_offset) < 4U) {
        return KIRA_DYLD4_ERR_BOUNDS;
    }

    /* imports_offset must lie after header and fit imports_count * entry_size */
    if (hdr.imports_offset < KIRA_DYLD4_FIXUPS_HDR_SIZE ||
        hdr.imports_offset > len) {
        return KIRA_DYLD4_ERR_BOUNDS;
    }

    imports_bytes = (uint64_t)hdr.imports_count * (uint64_t)entry_size;
    if (imports_bytes > (uint64_t)(len - (size_t)hdr.imports_offset)) {
        return KIRA_DYLD4_ERR_BOUNDS;
    }

    /* symbols_offset must lie within [header, len] and not overlap imports table */
    if (hdr.symbols_offset < KIRA_DYLD4_FIXUPS_HDR_SIZE ||
        hdr.symbols_offset > len) {
        return KIRA_DYLD4_ERR_BOUNDS;
    }

    if (hdr.imports_count > 0U &&
        hdr.imports_offset <= hdr.symbols_offset &&
        imports_bytes > (uint64_t)(hdr.symbols_offset - hdr.imports_offset)) {
        return KIRA_DYLD4_ERR_BOUNDS;
    }

    *out_hdr = hdr;
    return KIRA_DYLD4_OK;
}

int kira_dyld4_decode_ptr64(uint64_t raw_ptr,
                            kira_dyld4_ptr_format_t fmt,
                            size_t cur_offset,
                            size_t region_size,
                            uint32_t max_imports,
                            kira_dyld4_decoded_ptr_t *out_ptr) {
    kira_dyld4_decoded_ptr_t dec;
    size_t stride;
    size_t next_delta_bytes;

    if (out_ptr == NULL) {
        return KIRA_DYLD4_ERR_ARG;
    }
    memset(out_ptr, 0, sizeof(*out_ptr));
    memset(&dec, 0, sizeof(dec));

    if (cur_offset > region_size || (region_size - cur_offset) < 8U) {
        return KIRA_DYLD4_ERR_BOUNDS;
    }

    if (fmt == KIRA_DYLD4_PTR_64) {
        stride = 4U;
        dec.is_bind  = ((raw_ptr >> 63) & 1ULL) != 0ULL;
        dec.is_auth  = false;
        dec.next_raw = (uint32_t)((raw_ptr >> 51) & 0xFFFULL);

        if (dec.is_bind) {
            uint32_t reserved = (uint32_t)((raw_ptr >> 32) & 0x7FFFFULL);
            if (reserved != 0U) {
                return KIRA_DYLD4_ERR_FORMAT;
            }
            dec.ordinal = (uint32_t)(raw_ptr & 0xFFFFFFULL);
            dec.addend  = (int64_t)((raw_ptr >> 24) & 0xFFULL);
        } else {
            uint32_t reserved = (uint32_t)((raw_ptr >> 44) & 0x7FULL);
            if (reserved != 0U) {
                return KIRA_DYLD4_ERR_FORMAT;
            }
            dec.target = raw_ptr & 0xFFFFFFFFFULL;
            dec.high8  = (uint8_t)((raw_ptr >> 36) & 0xFFULL);
        }
    } else if (fmt == KIRA_DYLD4_PTR_ARM64E) {
        stride = 8U;
        dec.is_auth  = ((raw_ptr >> 63) & 1ULL) != 0ULL;
        dec.is_bind  = ((raw_ptr >> 62) & 1ULL) != 0ULL;
        dec.next_raw = (uint32_t)((raw_ptr >> 51) & 0x7FFULL);

        if (dec.is_bind) {
            uint32_t zero_bits = (uint32_t)((raw_ptr >> 16) & 0xFFFFULL);
            if (zero_bits != 0U) {
                return KIRA_DYLD4_ERR_FORMAT;
            }
            dec.ordinal = (uint32_t)(raw_ptr & 0xFFFFULL);
            if (dec.is_auth) {
                dec.diversity = (uint16_t)((raw_ptr >> 32) & 0xFFFFULL);
                dec.addr_div  = ((raw_ptr >> 48) & 1ULL) != 0ULL;
                dec.key       = (uint8_t)((raw_ptr >> 49) & 0x3ULL);
                dec.addend    = 0;
            } else {
                uint32_t raw_addend = (uint32_t)((raw_ptr >> 32) & 0x7FFFFULL);
                if ((raw_addend & 0x40000U) != 0U) {
                    dec.addend = -((int64_t)((~raw_addend + 1U) & 0x7FFFFU));
                } else {
                    dec.addend = (int64_t)raw_addend;
                }
            }
        } else {
            if (dec.is_auth) {
                dec.target    = raw_ptr & 0xFFFFFFFFULL;
                dec.diversity = (uint16_t)((raw_ptr >> 32) & 0xFFFFULL);
                dec.addr_div  = ((raw_ptr >> 48) & 1ULL) != 0ULL;
                dec.key       = (uint8_t)((raw_ptr >> 49) & 0x3ULL);
            } else {
                dec.target = raw_ptr & 0x7FFFFFFFFFFULL;
                dec.high8  = (uint8_t)((raw_ptr >> 43) & 0xFFULL);
            }
        }
    } else {
        return KIRA_DYLD4_ERR_FORMAT;
    }

    if (dec.is_bind && max_imports > 0U && dec.ordinal >= max_imports) {
        return KIRA_DYLD4_ERR_ORDINAL;
    }

    /* Strict forward next-delta bounds check prevents out-of-bounds & infinite chains */
    if (dec.next_raw != 0U) {
        next_delta_bytes = (size_t)dec.next_raw * stride;
        if (next_delta_bytes == 0U ||
            next_delta_bytes > (region_size - cur_offset) ||
            (region_size - (cur_offset + next_delta_bytes)) < 8U) {
            return KIRA_DYLD4_ERR_BOUNDS;
        }
        dec.has_next    = true;
        dec.next_offset = cur_offset + next_delta_bytes;
    } else {
        dec.has_next    = false;
        dec.next_offset = 0U;
    }

    *out_ptr = dec;
    return KIRA_DYLD4_OK;
}

int kira_dyld4_validate_chain(const uint8_t *region,
                              size_t region_size,
                              size_t start_offset,
                              kira_dyld4_ptr_format_t fmt,
                              uint32_t max_imports,
                              uint32_t max_steps,
                              uint32_t *out_count) {
    size_t cur = start_offset;
    uint32_t steps = 0U;
    uint32_t limit = (max_steps == 0U || max_steps > KIRA_DYLD4_MAX_CHAIN_STEPS)
                         ? KIRA_DYLD4_MAX_CHAIN_STEPS
                         : max_steps;

    if (out_count != NULL) {
        *out_count = 0U;
    }
    if (region == NULL) {
        return KIRA_DYLD4_ERR_ARG;
    }
    if (start_offset > region_size || (region_size - start_offset) < 8U) {
        return KIRA_DYLD4_ERR_BOUNDS;
    }

    while (steps < limit) {
        kira_dyld4_decoded_ptr_t dec;
        uint64_t raw = kira_dyld4_read_u64_le(region + cur);
        int rc = kira_dyld4_decode_ptr64(raw, fmt, cur, region_size,
                                         max_imports, &dec);
        if (rc != KIRA_DYLD4_OK) {
            return rc;
        }
        steps++;
        if (!dec.has_next) {
            if (out_count != NULL) {
                *out_count = steps;
            }
            return KIRA_DYLD4_OK;
        }
        if (dec.next_offset <= cur) {
            return KIRA_DYLD4_ERR_CHAIN_CYCLE;
        }
        cur = dec.next_offset;
    }

    return KIRA_DYLD4_ERR_CHAIN_CYCLE;
}

int kira_dyld4_check_fairplay_failclosed(const uint8_t *macho_buf,
                                         size_t macho_len,
                                         kira_dyld4_fairplay_info_t *out_info) {
    uint32_t magic;
    uint32_t ncmds;
    uint32_t sizeofcmds;
    uint32_t i;
    size_t offset;
    size_t cmds_end;

    if (out_info != NULL) {
        memset(out_info, 0, sizeof(*out_info));
    }
    if (macho_buf == NULL) {
        return KIRA_DYLD4_ERR_ARG;
    }
    if (macho_len < KIRA_DYLD4_MACHO_HEADER64_SIZE) {
        return KIRA_DYLD4_ERR_TRUNCATED;
    }

    magic = kira_dyld4_read_u32_le(macho_buf + 0U);
    if (magic != KIRA_DYLD4_MACHO_MAGIC_64) {
        return KIRA_DYLD4_ERR_MAGIC;
    }

    ncmds      = kira_dyld4_read_u32_le(macho_buf + 16U);
    sizeofcmds = kira_dyld4_read_u32_le(macho_buf + 20U);

    if (ncmds > KIRA_DYLD4_MACHO_MAX_LOAD_CMDS) {
        return KIRA_DYLD4_ERR_BOUNDS;
    }
    if ((size_t)sizeofcmds > (macho_len - KIRA_DYLD4_MACHO_HEADER64_SIZE)) {
        return KIRA_DYLD4_ERR_TRUNCATED;
    }

    offset   = KIRA_DYLD4_MACHO_HEADER64_SIZE;
    cmds_end = KIRA_DYLD4_MACHO_HEADER64_SIZE + (size_t)sizeofcmds;

    for (i = 0U; i < ncmds; i++) {
        uint32_t cmd;
        uint32_t cmdsize;

        if ((cmds_end - offset) < 8U) {
            return KIRA_DYLD4_ERR_TRUNCATED;
        }
        cmd     = kira_dyld4_read_u32_le(macho_buf + offset + 0U);
        cmdsize = kira_dyld4_read_u32_le(macho_buf + offset + 4U);

        if (cmdsize < 8U || (cmdsize & 3U) != 0U || (size_t)cmdsize > (cmds_end - offset)) {
            return KIRA_DYLD4_ERR_BOUNDS;
        }

        if (cmd == KIRA_DYLD4_LC_ENCRYPTION_INFO_64 ||
            cmd == KIRA_DYLD4_LC_ENCRYPTION_INFO) {
            uint32_t min_sz = (cmd == KIRA_DYLD4_LC_ENCRYPTION_INFO_64)
                                  ? KIRA_DYLD4_LC_ENC_INFO_64_SIZE
                                  : KIRA_DYLD4_LC_ENC_INFO_SIZE;
            uint32_t cryptoff;
            uint32_t cryptsize;
            uint32_t cryptid;

            if (cmdsize < min_sz) {
                return KIRA_DYLD4_ERR_TRUNCATED;
            }

            cryptoff  = kira_dyld4_read_u32_le(macho_buf + offset + 8U);
            cryptsize = kira_dyld4_read_u32_le(macho_buf + offset + 12U);
            cryptid   = kira_dyld4_read_u32_le(macho_buf + offset + 16U);

            if (out_info != NULL) {
                out_info->found     = true;
                out_info->cmd       = cmd;
                out_info->cryptoff  = cryptoff;
                out_info->cryptsize = cryptsize;
                out_info->cryptid   = cryptid;
            }

            /* Fail-closed: return 0 ONLY when cryptid == 0 */
            if (cryptid != 0U) {
                return KIRA_DYLD4_ERR_ENCRYPTED;
            }
        }

        offset += (size_t)cmdsize;
    }

    return KIRA_DYLD4_OK;
}

int kira_dyld4_verify_bundle_confinement(const char *bundle_root,
                                         const char *rel_path,
                                         uint32_t open_flags) {
    size_t root_len;
    size_t rel_len;
    size_t i;

    /* Enforce O_NOFOLLOW to block symlink escapes */
    if ((open_flags & KIRA_DYLD4_O_NOFOLLOW) == 0U) {
        return KIRA_DYLD4_ERR_NOFOLLOW;
    }

    if (bundle_root == NULL || rel_path == NULL) {
        return KIRA_DYLD4_ERR_ARG;
    }

    root_len = kira_dyld4_bounded_strlen(bundle_root, KIRA_DYLD4_MAX_PATH + 1U);
    rel_len  = kira_dyld4_bounded_strlen(rel_path, KIRA_DYLD4_MAX_PATH + 1U);

    if (root_len == 0U || root_len > KIRA_DYLD4_MAX_PATH ||
        rel_len == 0U || rel_len > KIRA_DYLD4_MAX_PATH) {
        return KIRA_DYLD4_ERR_PATH_ESCAPE;
    }

    /* Validate bundle_root has .app/.ipa anchor and no '..' or control chars */
    if (!kira_dyld4_has_bundle_anchor(bundle_root, root_len) ||
        kira_dyld4_path_has_dotdot(bundle_root, root_len)) {
        return KIRA_DYLD4_ERR_PATH_ESCAPE;
    }
    for (i = 0U; i < root_len; i++) {
        unsigned char c = (unsigned char)bundle_root[i];
        if (c < 0x20U || c == '\\') {
            return KIRA_DYLD4_ERR_PATH_ESCAPE;
        }
    }

    /* Reject absolute path escape in rel_path */
    if (rel_path[0] == '/' || rel_path[0] == '\\') {
        return KIRA_DYLD4_ERR_PATH_ESCAPE;
    }

    /* Reject control characters, backslashes, drive colons, and '..' segments */
    for (i = 0U; i < rel_len; i++) {
        unsigned char c = (unsigned char)rel_path[i];
        if (c < 0x20U || c == '\\' || c == ':') {
            return KIRA_DYLD4_ERR_PATH_ESCAPE;
        }
    }
    if (kira_dyld4_path_has_dotdot(rel_path, rel_len)) {
        return KIRA_DYLD4_ERR_PATH_ESCAPE;
    }

    return KIRA_DYLD4_OK;
}

int kira_dyld4_verify_entitlements(const char *entitlements_xml,
                                   size_t entitlements_len,
                                   kira_dyld4_build_mode_t mode) {
    static const char k_skip_lib_val[] = "com.apple.private.skip-library-validation";
    static const char k_get_task_allow[] = "get-task-allow";
    size_t i;

    if (mode != KIRA_DYLD4_MODE_RELEASE && mode != KIRA_DYLD4_MODE_DEBUG) {
        return KIRA_DYLD4_ERR_ARG;
    }
    if (entitlements_len > KIRA_DYLD4_MAX_ENTITLEMENTS_SIZE) {
        return KIRA_DYLD4_ERR_BOUNDS;
    }
    if (entitlements_len == 0U) {
        return KIRA_DYLD4_OK;
    }
    if (entitlements_xml == NULL) {
        return KIRA_DYLD4_ERR_ARG;
    }

    /* Reject embedded NUL bytes (fail-closed against truncation smuggling) */
    for (i = 0U; i < entitlements_len; i++) {
        if (entitlements_xml[i] == '\0' || entitlements_xml[i] == '&' || (entitlements_xml[i] == '<' && (i + 1U) < entitlements_len && entitlements_xml[i + 1U] == '!')) {
            return KIRA_DYLD4_ERR_ENTITLEMENT;
        }
    }

    /* Always reject com.apple.private.skip-library-validation */
    if (kira_dyld4_mem_contains(entitlements_xml, entitlements_len,
                                k_skip_lib_val, sizeof(k_skip_lib_val) - 1U)) {
        return KIRA_DYLD4_ERR_ENTITLEMENT;
    }

    /* Fail-closed in release mode: reject get-task-allow */
    if (mode == KIRA_DYLD4_MODE_RELEASE &&
        kira_dyld4_mem_contains(entitlements_xml, entitlements_len,
                                k_get_task_allow, sizeof(k_get_task_allow) - 1U)) {
        return KIRA_DYLD4_ERR_ENTITLEMENT;
    }

    return KIRA_DYLD4_OK;
}

int kira_dyld4_fixups_selftest(void) {
    /* 1. Test dyld4 chained fixups header parsing across IMPORT, ADDEND, ADDEND64 */
    {
        uint8_t buf[96];
        kira_dyld4_fixups_hdr_t hdr;
        uint32_t fmt;

        memset(buf, 0, sizeof(buf));
        for (fmt = KIRA_DYLD4_CHAINED_IMPORT;
             fmt <= KIRA_DYLD4_CHAINED_IMPORT_ADDEND64;
             fmt++) {
            kira_dyld4_write_u32_le(buf + 0U, 0U);   /* fixups_version */
            kira_dyld4_write_u32_le(buf + 4U, 32U);  /* starts_offset */
            kira_dyld4_write_u32_le(buf + 8U, 40U);  /* imports_offset */
            kira_dyld4_write_u32_le(buf + 12U, 88U); /* symbols_offset */
            kira_dyld4_write_u32_le(buf + 16U, 3U);  /* imports_count (3*16=48 -> 88) */
            kira_dyld4_write_u32_le(buf + 20U, fmt); /* imports_format */
            kira_dyld4_write_u32_le(buf + 24U, 0U);  /* symbols_format */

            if (kira_dyld4_parse_fixups_header(buf, sizeof(buf), &hdr) != KIRA_DYLD4_OK) {
                return -101;
            }
            if (hdr.imports_format != fmt || hdr.imports_count != 3U) {
                return -102;
            }
        }

        /* Bad version must fail */
        kira_dyld4_write_u32_le(buf + 0U, 1U);
        if (kira_dyld4_parse_fixups_header(buf, sizeof(buf), &hdr) != KIRA_DYLD4_ERR_VERSION) {
            return -103;
        }
        kira_dyld4_write_u32_le(buf + 0U, 0U);

        /* Bad imports_format must fail */
        kira_dyld4_write_u32_le(buf + 20U, 99U);
        if (kira_dyld4_parse_fixups_header(buf, sizeof(buf), &hdr) != KIRA_DYLD4_ERR_FORMAT) {
            return -104;
        }
        kira_dyld4_write_u32_le(buf + 20U, KIRA_DYLD4_CHAINED_IMPORT_ADDEND64);

        /* Out-of-bounds imports_count must fail */
        kira_dyld4_write_u32_le(buf + 16U, 10U);
        if (kira_dyld4_parse_fixups_header(buf, sizeof(buf), &hdr) != KIRA_DYLD4_ERR_BOUNDS) {
            return -105;
        }

        /* Truncated header must fail */
        if (kira_dyld4_parse_fixups_header(buf, 16U, &hdr) != KIRA_DYLD4_ERR_TRUNCATED) {
            return -106;
        }
    }

    /* 2. Test DYLD_CHAINED_PTR_64 and DYLD_CHAINED_PTR_ARM64E decode & bounds */
    {
        kira_dyld4_decoded_ptr_t dec;
        uint8_t region[64];
        uint32_t count = 0U;
        uint64_t ptr64_bind;
        uint64_t ptr64_rebase;
        uint64_t arm64e_auth_bind;
        uint64_t arm64e_neg_addend_bind;
        uint64_t bad_next_ptr;

        memset(region, 0, sizeof(region));

        /* PTR_64 bind: bind=1, next=2 (delta=8 bytes), addend=5, ordinal=7 */
        ptr64_bind = (1ULL << 63) | (2ULL << 51) | (5ULL << 24) | 7ULL;
        /* PTR_64 rebase: bind=0, next=0, high8=0xAB, target=0x123456 */
        ptr64_rebase = (0xABULL << 36) | 0x123456ULL;

        if (kira_dyld4_decode_ptr64(ptr64_bind, KIRA_DYLD4_PTR_64, 0U,
                                    sizeof(region), 16U, &dec) != KIRA_DYLD4_OK) {
            return -201;
        }
        if (!dec.is_bind || dec.ordinal != 7U || dec.addend != 5 ||
            !dec.has_next || dec.next_offset != 8U) {
            return -202;
        }

        if (kira_dyld4_decode_ptr64(ptr64_rebase, KIRA_DYLD4_PTR_64, 8U,
                                    sizeof(region), 16U, &dec) != KIRA_DYLD4_OK) {
            return -203;
        }
        if (dec.is_bind || dec.target != 0x123456ULL || dec.high8 != 0xABU || dec.has_next) {
            return -204;
        }

        /* Walk 2-node PTR_64 chain */
        kira_dyld4_write_u64_le(region + 0U, ptr64_bind);
        kira_dyld4_write_u64_le(region + 8U, ptr64_rebase);
        if (kira_dyld4_validate_chain(region, sizeof(region), 0U,
                                      KIRA_DYLD4_PTR_64, 16U, 32U, &count) != KIRA_DYLD4_OK ||
            count != 2U) {
            return -205;
        }

        /* ARM64E auth bind: auth=1, bind=1, next=1 (delta=8), key=2, addr_div=1, div=0xBEEF, ord=4 */
        arm64e_auth_bind = (1ULL << 63) | (1ULL << 62) | (1ULL << 51) |
                           (2ULL << 49) | (1ULL << 48) | (0xBEEFULL << 32) | 4ULL;
        if (kira_dyld4_decode_ptr64(arm64e_auth_bind, KIRA_DYLD4_PTR_ARM64E, 0U,
                                    sizeof(region), 16U, &dec) != KIRA_DYLD4_OK) {
            return -206;
        }
        if (!dec.is_auth || !dec.is_bind || dec.key != 2U || !dec.addr_div ||
            dec.diversity != 0xBEEFU || dec.ordinal != 4U || dec.next_offset != 8U) {
            return -207;
        }

        /* ARM64E non-auth bind with negative 19-bit addend (-4 = 0x7FFFC) */
        arm64e_neg_addend_bind = (1ULL << 62) | (0x7FFFCULL << 32) | 3ULL;
        if (kira_dyld4_decode_ptr64(arm64e_neg_addend_bind, KIRA_DYLD4_PTR_ARM64E, 0U,
                                    sizeof(region), 16U, &dec) != KIRA_DYLD4_OK ||
            dec.addend != -4) {
            return -208;
        }

        /* Out-of-bounds next delta must fail closed */
        bad_next_ptr = (1ULL << 63) | (500ULL << 51) | 1ULL;
        if (kira_dyld4_decode_ptr64(bad_next_ptr, KIRA_DYLD4_PTR_64, 0U,
                                    sizeof(region), 16U, &dec) != KIRA_DYLD4_ERR_BOUNDS) {
            return -209;
        }

        /* Out-of-range ordinal must fail closed */
        if (kira_dyld4_decode_ptr64(ptr64_bind, KIRA_DYLD4_PTR_64, 0U,
                                    sizeof(region), 4U, &dec) != KIRA_DYLD4_ERR_ORDINAL) {
            return -210;
        }
    }

    /* 3. Test FairPlay LC_ENCRYPTION_INFO_64 fail-closed gate */
    {
        uint8_t macho[64];
        kira_dyld4_fairplay_info_t info;

        memset(macho, 0, sizeof(macho));
        kira_dyld4_write_u32_le(macho + 0U, KIRA_DYLD4_MACHO_MAGIC_64);
        kira_dyld4_write_u32_le(macho + 16U, 1U);  /* ncmds */
        kira_dyld4_write_u32_le(macho + 20U, 24U); /* sizeofcmds */

        /* LC_ENCRYPTION_INFO_64 with cryptid == 0 -> PASS */
        kira_dyld4_write_u32_le(macho + 32U, KIRA_DYLD4_LC_ENCRYPTION_INFO_64);
        kira_dyld4_write_u32_le(macho + 36U, 24U);
        kira_dyld4_write_u32_le(macho + 40U, 0x4000U);
        kira_dyld4_write_u32_le(macho + 44U, 0x1000U);
        kira_dyld4_write_u32_le(macho + 48U, 0U); /* cryptid == 0 */

        if (kira_dyld4_check_fairplay_failclosed(macho, sizeof(macho), &info) != KIRA_DYLD4_OK ||
            !info.found || info.cryptid != 0U) {
            return -301;
        }

        /* LC_ENCRYPTION_INFO_64 with cryptid == 1 -> FAIL-CLOSED (-EACCES) */
        kira_dyld4_write_u32_le(macho + 48U, 1U);
        if (kira_dyld4_check_fairplay_failclosed(macho, sizeof(macho), &info) !=
            KIRA_DYLD4_ERR_ENCRYPTED) {
            return -302;
        }
    }

    /* 4. Test bundle confinement and entitlement gates */
    {
        static const char k_ok_ent[] =
            "<plist><dict><key>com.apple.security.app-sandbox</key><true/></dict></plist>";
        static const char k_skip_ent[] =
            "<plist><dict><key>com.apple.private.skip-library-validation</key><true/></dict></plist>";
        static const char k_debug_ent[] =
            "<plist><dict><key>com.apple.security.get-task-allow</key><true/></dict></plist>";
        static const char k_nul_ent[] =
            "<plist>\0<key>get-task-allow</key></plist>";

        if (kira_dyld4_verify_bundle_confinement("/Applications/Demo.app",
                                                 "Contents/MacOS/Demo",
                                                 KIRA_DYLD4_O_NOFOLLOW) != KIRA_DYLD4_OK) {
            return -401;
        }
        if (kira_dyld4_verify_bundle_confinement("/var/bundles/App.ipa",
                                                 "Payload/App.app/App",
                                                 KIRA_DYLD4_O_NOFOLLOW) != KIRA_DYLD4_OK) {
            return -402;
        }
        /* Missing O_NOFOLLOW must fail */
        if (kira_dyld4_verify_bundle_confinement("/Applications/Demo.app",
                                                 "Contents/MacOS/Demo",
                                                 0U) != KIRA_DYLD4_ERR_NOFOLLOW) {
            return -403;
        }
        /* '..' traversal must fail */
        if (kira_dyld4_verify_bundle_confinement("/Applications/Demo.app",
                                                 "Contents/../../etc/passwd",
                                                 KIRA_DYLD4_O_NOFOLLOW) !=
            KIRA_DYLD4_ERR_PATH_ESCAPE) {
            return -404;
        }
        /* Absolute escape must fail */
        if (kira_dyld4_verify_bundle_confinement("/Applications/Demo.app",
                                                 "/etc/passwd",
                                                 KIRA_DYLD4_O_NOFOLLOW) !=
            KIRA_DYLD4_ERR_PATH_ESCAPE) {
            return -405;
        }

        if (kira_dyld4_verify_entitlements(k_ok_ent, sizeof(k_ok_ent) - 1U,
                                           KIRA_DYLD4_MODE_RELEASE) != KIRA_DYLD4_OK) {
            return -406;
        }
        if (kira_dyld4_verify_entitlements(k_skip_ent, sizeof(k_skip_ent) - 1U,
                                           KIRA_DYLD4_MODE_RELEASE) !=
            KIRA_DYLD4_ERR_ENTITLEMENT) {
            return -407;
        }
        if (kira_dyld4_verify_entitlements(k_debug_ent, sizeof(k_debug_ent) - 1U,
                                           KIRA_DYLD4_MODE_RELEASE) !=
            KIRA_DYLD4_ERR_ENTITLEMENT) {
            return -408;
        }
        if (kira_dyld4_verify_entitlements(k_debug_ent, sizeof(k_debug_ent) - 1U,
                                           KIRA_DYLD4_MODE_DEBUG) != KIRA_DYLD4_OK) {
            return -409;
        }
        if (kira_dyld4_verify_entitlements(k_nul_ent, sizeof(k_nul_ent) - 1U,
                                           KIRA_DYLD4_MODE_RELEASE) !=
            KIRA_DYLD4_ERR_ENTITLEMENT) {
            return -410;
        }
    }

    return KIRA_DYLD4_OK;
}
