#include "kira_ipa.h"

#include <string.h>

/* Little-endian / big-endian integer readers */
static uint16_t rd_le16(const uint8_t *p) {
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

static uint32_t rd_le32(const uint8_t *p) {
    return (uint32_t)p[0] |
           ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) |
           ((uint32_t)p[3] << 24);
}

static uint32_t rd_be32(const uint8_t *p) {
    return ((uint32_t)p[0] << 24) |
           ((uint32_t)p[1] << 16) |
           ((uint32_t)p[2] << 8) |
           (uint32_t)p[3];
}

static uint64_t rd_be64(const uint8_t *p) {
    return ((uint64_t)rd_be32(p) << 32) | (uint64_t)rd_be32(p + 4);
}

static uint32_t rd_u32(const uint8_t *p, bool be) {
    return be ? rd_be32(p) : rd_le32(p);
}

static void copy_str(char *dst, size_t dst_cap, const char *src) {
    size_t n;
    if (!dst || dst_cap == 0) {
        return;
    }
    if (!src) {
        dst[0] = '\0';
        return;
    }
    n = strlen(src);
    if (n >= dst_cap) {
        n = dst_cap - 1U;
    }
    memcpy(dst, src, n);
    dst[n] = '\0';
}

int kira_ipa_is_safe_entry(const uint8_t *name, size_t len) {
    size_t i = 0;
    size_t comp_start = 0;

    if (!name || len == 0 || len >= KIRA_IPA_PATH_MAX) {
        return 0;
    }
    /* Reject leading slash or backslash */
    if (name[0] == '/' || name[0] == '\\') {
        return 0;
    }
    /* Reject Windows drive prefix like "C:" */
    if (len >= 2 && name[1] == ':' &&
        ((name[0] >= 'A' && name[0] <= 'Z') ||
         (name[0] >= 'a' && name[0] <= 'z'))) {
        return 0;
    }

    for (i = 0; i <= len; i++) {
        uint8_t c = (i < len) ? name[i] : (uint8_t)'/';
        if (i < len) {
            /* Reject NUL, backslash, and ASCII control chars */
            if (c == '\0' || c == '\\' || c < 0x20U || c == 0x7FU) {
                return 0;
            }
        }
        if (c == '/') {
            size_t comp_len = i - comp_start;
            if (comp_len == 2 && name[comp_start] == '.' && name[comp_start + 1] == '.') {
                return 0;
            }
            comp_start = i + 1;
        }
    }
    return 1;
}

static bool has_suffix(const char *s, size_t slen, const char *sfx) {
    size_t xlen = strlen(sfx);
    if (slen < xlen) {
        return false;
    }
    return memcmp(s + (slen - xlen), sfx, xlen) == 0;
}

/*
 * Parse "Payload/<App>.app/<rest>" from a validated entry name.
 * Returns true if under Payload/<App>.app/ and outputs app_name and rest.
 */
static bool parse_payload_entry(const uint8_t *name, size_t len,
                                char *app_out, size_t app_cap,
                                const char **rest_out, size_t *rest_len_out) {
    const char *s = (const char *)name;
    const char *p;
    const char *slash;
    size_t dir_len;
    size_t app_len;

    if (len <= 8U || memcmp(s, "Payload/", 8U) != 0) {
        return false;
    }
    p = s + 8U;
    slash = (const char *)memchr(p, '/', len - 8U);
    if (!slash) {
        return false;
    }
    dir_len = (size_t)(slash - p);
    if (dir_len <= 4U || memcmp(p + dir_len - 4U, ".app", 4U) != 0) {
        return false;
    }
    app_len = dir_len - 4U;
    if (app_len == 0 || app_len >= app_cap) {
        return false;
    }
    memcpy(app_out, p, app_len);
    app_out[app_len] = '\0';

    *rest_out = slash + 1;
    *rest_len_out = len - (size_t)((slash + 1) - s);
    return true;
}

int kira_ipa_scan_buffer(const uint8_t *buf, size_t len, kira_ipa_info_t *out) {
    size_t min_eocd_pos;
    size_t pos;
    bool found_eocd = false;
    uint16_t total_entries = 0;
    uint32_t cd_size = 0;
    uint32_t cd_offset = 0;
    size_t cd_cursor;
    size_t cd_end;
    uint16_t i;
    bool found_payload = false;

    if (!buf || !out) {
        return KIRA_IPA_ERR_ARGS;
    }
    memset(out, 0, sizeof(*out));
    if (len < 22U) {
        return KIRA_IPA_ERR_TRUNCATED;
    }

    min_eocd_pos = (len > (65535U + 22U)) ? (len - (65535U + 22U)) : 0U;
    pos = len - 22U;
    for (;;) {
        if (rd_le32(buf + pos) == KIRA_IPA_ZIP_SIG_EOCD) {
            uint16_t comment_len = rd_le16(buf + pos + 20U);
            if (pos + 22U + (size_t)comment_len == len) {
                total_entries = rd_le16(buf + pos + 10U);
                cd_size = rd_le32(buf + pos + 12U);
                cd_offset = rd_le32(buf + pos + 16U);
                found_eocd = true;
                break;
            }
        }
        if (pos == min_eocd_pos) {
            break;
        }
        pos--;
    }

    if (!found_eocd) {
        return KIRA_IPA_ERR_BAD_ZIP;
    }
    if (total_entries > KIRA_IPA_MAX_CD_ENTRIES) {
        return KIRA_IPA_ERR_BAD_ZIP;
    }
    if ((size_t)cd_offset > pos || (size_t)cd_size > (pos - (size_t)cd_offset)) {
        return KIRA_IPA_ERR_BAD_ZIP;
    }

    out->valid_zip = true;
    out->entry_count = total_entries;
    out->cd_offset = cd_offset;
    out->cd_size = cd_size;

    cd_cursor = (size_t)cd_offset;
    cd_end = (size_t)cd_offset + (size_t)cd_size;

    for (i = 0; i < total_entries; i++) {
        uint16_t method;
        uint32_t comp_sz;
        uint32_t uncomp_sz;
        uint16_t fname_len;
        uint16_t extra_len;
        uint16_t cmt_len;
        uint32_t lfh_off;
        size_t next_cursor;
        const uint8_t *fname;
        char app_name[KIRA_IPA_APP_NAME_MAX];
        const char *rest = NULL;
        size_t rest_len = 0;

        if (cd_end - cd_cursor < 46U) {
            return KIRA_IPA_ERR_BAD_ZIP;
        }
        if (rd_le32(buf + cd_cursor) != KIRA_IPA_ZIP_SIG_CDFH) {
            return KIRA_IPA_ERR_BAD_ZIP;
        }

        method    = rd_le16(buf + cd_cursor + 10U);
        comp_sz   = rd_le32(buf + cd_cursor + 20U);
        uncomp_sz = rd_le32(buf + cd_cursor + 24U);
        fname_len = rd_le16(buf + cd_cursor + 28U);
        extra_len = rd_le16(buf + cd_cursor + 30U);
        cmt_len   = rd_le16(buf + cd_cursor + 32U);
        lfh_off   = rd_le32(buf + cd_cursor + 42U);

        if (cd_end - cd_cursor - 46U < (size_t)fname_len + (size_t)extra_len + (size_t)cmt_len) {
            return KIRA_IPA_ERR_BAD_ZIP;
        }
        next_cursor = cd_cursor + 46U + (size_t)fname_len + (size_t)extra_len + (size_t)cmt_len;
        fname = buf + cd_cursor + 46U;

        /* Strict fail-closed Zip-Slip rejection on EVERY entry */
        if (!kira_ipa_is_safe_entry(fname, fname_len)) {
            return KIRA_IPA_ERR_ZIP_SLIP;
        }

        if (parse_payload_entry(fname, fname_len, app_name, sizeof(app_name), &rest, &rest_len)) {
            found_payload = true;
            if (out->app_name[0] == '\0') {
                copy_str(out->app_name, sizeof(out->app_name), app_name);
            }
            if (strcmp(out->app_name, app_name) == 0 && rest_len > 0) {
                if (rest_len == 10U && memcmp(rest, "Info.plist", 10U) == 0) {
                    out->has_info_plist = true;
                    memcpy(out->info_plist_path, fname, fname_len);
                    out->info_plist_path[fname_len] = '\0';
                    out->info_plist_lfh_offset = lfh_off;
                    out->info_plist_comp_size = comp_sz;
                    out->info_plist_uncomp_size = uncomp_sz;
                    out->info_plist_method = method;
                } else if (memchr(rest, '/', rest_len) == NULL) {
                    size_t an_len = strlen(out->app_name);
                    bool exact_match = (rest_len == an_len && memcmp(rest, out->app_name, an_len) == 0);
                    bool non_asset = !has_suffix(rest, rest_len, ".plist") &&
                                     !has_suffix(rest, rest_len, ".png") &&
                                     !has_suffix(rest, rest_len, ".car") &&
                                     !has_suffix(rest, rest_len, ".nib") &&
                                     !has_suffix(rest, rest_len, ".mobileprovision");
                    if (exact_match || (!out->has_executable && non_asset)) {
                        out->has_executable = true;
                        memcpy(out->exec_path, fname, fname_len);
                        out->exec_path[fname_len] = '\0';
                        out->exec_lfh_offset = lfh_off;
                        out->exec_comp_size = comp_sz;
                        out->exec_uncomp_size = uncomp_sz;
                        out->exec_method = method;
                    }
                }
            }
        }

        cd_cursor = next_cursor;
    }

    if (!found_payload) {
        return KIRA_IPA_ERR_NO_PAYLOAD;
    }
    if (!out->has_info_plist) {
        return KIRA_IPA_ERR_NO_INFO_PLIST;
    }
    if (!out->has_executable) {
        return KIRA_IPA_ERR_NO_EXECUTABLE;
    }
    return KIRA_IPA_OK;
}

int kira_ipa_get_stored_payload(const uint8_t *buf, size_t len,
                                uint32_t lfh_offset, uint32_t expected_size,
                                const uint8_t **out_data, size_t *out_len) {
    uint16_t method;
    uint16_t fname_len;
    uint16_t extra_len;
    size_t data_off;

    if (!buf || !out_data || !out_len) {
        return KIRA_IPA_ERR_ARGS;
    }
    if ((size_t)lfh_offset > len || len - (size_t)lfh_offset < 30U) {
        return KIRA_IPA_ERR_TRUNCATED;
    }
    if (rd_le32(buf + lfh_offset) != KIRA_IPA_ZIP_SIG_LFH) {
        return KIRA_IPA_ERR_BAD_ZIP;
    }

    method    = rd_le16(buf + lfh_offset + 8U);
    fname_len = rd_le16(buf + lfh_offset + 26U);
    extra_len = rd_le16(buf + lfh_offset + 28U);
    if (method != 0U) {
        return KIRA_IPA_ERR_COMPRESSED;
    }

    data_off = (size_t)lfh_offset + 30U;
    if ((size_t)fname_len + (size_t)extra_len > len - data_off) {
        return KIRA_IPA_ERR_TRUNCATED;
    }
    data_off += (size_t)fname_len + (size_t)extra_len;
    if ((size_t)expected_size > len - data_off) {
        return KIRA_IPA_ERR_TRUNCATED;
    }

    *out_data = buf + data_off;
    *out_len = (size_t)expected_size;
    return KIRA_IPA_OK;
}

static uint32_t cpu_to_arch_flag(uint32_t cputype) {
    switch (cputype) {
        case KIRA_IPA_CPU_TYPE_ARM64:  return KIRA_IPA_ARCH_ARM64;
        case KIRA_IPA_CPU_TYPE_X86_64: return KIRA_IPA_ARCH_X86_64;
        case KIRA_IPA_CPU_TYPE_ARM:    return KIRA_IPA_ARCH_ARM32;
        case KIRA_IPA_CPU_TYPE_X86:    return KIRA_IPA_ARCH_X86_32;
        default:                       return KIRA_IPA_ARCH_NONE;
    }
}

static int inspect_macho_slice(const uint8_t *buf, size_t len,
                               kira_ipa_macho_info_t *out) {
    uint32_t magic;
    bool is_64 = false;
    bool be = false;
    size_t hdr_size;
    uint32_t cputype;
    uint32_t ncmds;
    uint32_t sizeofcmds;
    size_t off;
    uint32_t i;
    uint32_t aflag;

    if (len < 28U) {
        return KIRA_IPA_ERR_TRUNCATED;
    }

    magic = rd_le32(buf);
    if (magic == KIRA_IPA_MACHO_MAGIC_64) {
        is_64 = true;
        be = false;
    } else if (magic == KIRA_IPA_MACHO_CIGAM_64) {
        is_64 = true;
        be = true;
    } else if (magic == KIRA_IPA_MACHO_MAGIC_32) {
        is_64 = false;
        be = false;
    } else if (magic == KIRA_IPA_MACHO_CIGAM_32) {
        is_64 = false;
        be = true;
    } else {
        return KIRA_IPA_ERR_MACHO_INVALID;
    }

    hdr_size = is_64 ? 32U : 28U;
    if (len < hdr_size) {
        return KIRA_IPA_ERR_TRUNCATED;
    }

    cputype    = rd_u32(buf + 4U, be);
    ncmds      = rd_u32(buf + 16U, be);
    sizeofcmds = rd_u32(buf + 20U, be);

    if (ncmds > KIRA_IPA_MAX_LOAD_CMDS || (size_t)sizeofcmds > len - hdr_size) {
        return KIRA_IPA_ERR_MACHO_INVALID;
    }

    aflag = cpu_to_arch_flag(cputype);
    out->arch_flags |= aflag;
    if (out->primary_arch == KIRA_IPA_ARCH_NONE) {
        out->primary_arch = aflag;
    }
    out->slice_count++;

    off = hdr_size;
    for (i = 0; i < ncmds; i++) {
        uint32_t cmd;
        uint32_t cmdsize;

        if ((hdr_size + (size_t)sizeofcmds) - off < 8U) {
            return KIRA_IPA_ERR_MACHO_INVALID;
        }
        cmd     = rd_u32(buf + off, be);
        cmdsize = rd_u32(buf + off + 4U, be);
        if (cmdsize < 8U || (size_t)cmdsize > (hdr_size + (size_t)sizeofcmds) - off) {
            return KIRA_IPA_ERR_MACHO_INVALID;
        }

        if (cmd == KIRA_IPA_LC_ENCRYPTION_INFO || cmd == KIRA_IPA_LC_ENCRYPTION_INFO_64) {
            uint32_t min_sz = (cmd == KIRA_IPA_LC_ENCRYPTION_INFO_64) ? 24U : 20U;
            uint32_t cryptoff;
            uint32_t cryptsize;
            uint32_t cryptid;

            if (cmdsize < min_sz) {
                return KIRA_IPA_ERR_MACHO_INVALID;
            }
            cryptoff  = rd_u32(buf + off + 8U, be);
            cryptsize = rd_u32(buf + off + 12U, be);
            cryptid   = rd_u32(buf + off + 16U, be);

            out->has_encryption_info = true;
            out->cryptoff  = cryptoff;
            out->cryptsize = cryptsize;
            out->cryptid   = cryptid;

            if (cryptid != 0U) {
                out->fairplay_encrypted = true;
                out->valid_macho = true;
                return KIRA_IPA_ERR_FAIRPLAY_ENCRYPTED;
            }
        }

        off += (size_t)cmdsize;
    }

    out->valid_macho = true;
    return KIRA_IPA_OK;
}

int kira_ipa_inspect_macho(const uint8_t *buf, size_t len,
                           kira_ipa_macho_info_t *out) {
    uint32_t magic_be;

    if (!buf || !out) {
        return KIRA_IPA_ERR_ARGS;
    }
    memset(out, 0, sizeof(*out));
    if (len < 8U) {
        return KIRA_IPA_ERR_TRUNCATED;
    }

    magic_be = rd_be32(buf);
    if (magic_be == KIRA_IPA_FAT_MAGIC_32 || magic_be == KIRA_IPA_FAT_MAGIC_64) {
        bool fat64 = (magic_be == KIRA_IPA_FAT_MAGIC_64);
        uint32_t nfat = rd_be32(buf + 4U);
        size_t entry_sz = fat64 ? 32U : 20U;
        uint32_t i;

        if (nfat == 0U || nfat > KIRA_IPA_MAX_FAT_ARCHS) {
            return KIRA_IPA_ERR_MACHO_INVALID;
        }
        if ((size_t)nfat * entry_sz > len - 8U) {
            return KIRA_IPA_ERR_TRUNCATED;
        }

        out->is_fat = true;
        for (i = 0; i < nfat; i++) {
            const uint8_t *e = buf + 8U + (size_t)i * entry_sz;
            uint64_t slice_off = fat64 ? rd_be64(e + 8U) : (uint64_t)rd_be32(e + 8U);
            uint64_t slice_sz  = fat64 ? rd_be64(e + 16U) : (uint64_t)rd_be32(e + 12U);
            int rc;

            if (slice_off > (uint64_t)len || slice_sz > (uint64_t)len - slice_off) {
                return KIRA_IPA_ERR_TRUNCATED;
            }
            rc = inspect_macho_slice(buf + (size_t)slice_off, (size_t)slice_sz, out);
            if (rc != KIRA_IPA_OK) {
                return rc;
            }
        }
        return KIRA_IPA_OK;
    }

    return inspect_macho_slice(buf, len, out);
}

int kira_ipa_build_translation_plan(const kira_ipa_macho_info_t *macho,
                                    kira_ipa_host_arch_t host_arch,
                                    bool prefer_fex,
                                    kira_ipa_translation_plan_t *out_plan) {
    if (!macho || !out_plan) {
        return KIRA_IPA_ERR_ARGS;
    }
    memset(out_plan, 0, sizeof(*out_plan));
    out_plan->host_arch = host_arch;
    out_plan->needs_darwin_abi_shim = true;

    if (!macho->valid_macho) {
        out_plan->translator = KIRA_IPA_TRANS_UNSUPPORTED;
        out_plan->fail_closed = true;
        copy_str(out_plan->reason, sizeof(out_plan->reason), "invalid Mach-O binary");
        return KIRA_IPA_ERR_MACHO_INVALID;
    }

    if (macho->fairplay_encrypted || macho->cryptid != 0U) {
        out_plan->translator = KIRA_IPA_TRANS_UNSUPPORTED;
        out_plan->fail_closed = true;
        copy_str(out_plan->reason, sizeof(out_plan->reason),
                 "fail-closed: FairPlay DRM encrypted binary (cryptid != 0)");
        return KIRA_IPA_ERR_FAIRPLAY_ENCRYPTED;
    }

    if (host_arch == KIRA_IPA_HOST_X86_64) {
        if ((macho->arch_flags & KIRA_IPA_ARCH_X86_64) != 0U) {
            out_plan->guest_arch = KIRA_IPA_ARCH_X86_64;
            out_plan->translator = KIRA_IPA_TRANS_NATIVE;
            out_plan->needs_translation = false;
            copy_str(out_plan->reason, sizeof(out_plan->reason),
                     "native x86_64 slice with Darwin ABI shim");
            return KIRA_IPA_OK;
        }
        if ((macho->arch_flags & KIRA_IPA_ARCH_ARM64) != 0U) {
            out_plan->guest_arch = KIRA_IPA_ARCH_ARM64;
            out_plan->translator = KIRA_IPA_TRANS_QEMU_USER;
            out_plan->needs_translation = true;
            copy_str(out_plan->interpreter, sizeof(out_plan->interpreter),
                     "qemu-aarch64-static");
            copy_str(out_plan->reason, sizeof(out_plan->reason),
                     "ARM64 guest on x86_64 host via QEMU user-mode");
            return KIRA_IPA_OK;
        }
    } else if (host_arch == KIRA_IPA_HOST_ARM64) {
        if ((macho->arch_flags & KIRA_IPA_ARCH_ARM64) != 0U) {
            out_plan->guest_arch = KIRA_IPA_ARCH_ARM64;
            out_plan->translator = KIRA_IPA_TRANS_NATIVE;
            out_plan->needs_translation = false;
            copy_str(out_plan->reason, sizeof(out_plan->reason),
                     "native ARM64 slice with Darwin ABI shim");
            return KIRA_IPA_OK;
        }
        if ((macho->arch_flags & KIRA_IPA_ARCH_X86_64) != 0U) {
            out_plan->guest_arch = KIRA_IPA_ARCH_X86_64;
            out_plan->translator = prefer_fex ? KIRA_IPA_TRANS_FEX : KIRA_IPA_TRANS_QEMU_USER;
            out_plan->needs_translation = true;
            copy_str(out_plan->interpreter, sizeof(out_plan->interpreter),
                     prefer_fex ? "FEXInterpreter" : "qemu-x86_64-static");
            copy_str(out_plan->reason, sizeof(out_plan->reason),
                     prefer_fex ? "x86_64 guest on ARM64 host via FEX-Emu"
                                : "x86_64 guest on ARM64 host via QEMU user-mode");
            return KIRA_IPA_OK;
        }
    }

    out_plan->translator = KIRA_IPA_TRANS_UNSUPPORTED;
    out_plan->fail_closed = true;
    copy_str(out_plan->reason, sizeof(out_plan->reason), "unsupported Mach-O CPU architecture");
    return KIRA_IPA_ERR_UNSUPPORTED_ARCH;
}

/* Compact helper for selftest LE writes */
static void wr_le16(uint8_t *p, uint16_t v) {
    p[0] = (uint8_t)(v & 0xFFU);
    p[1] = (uint8_t)((v >> 8) & 0xFFU);
}

static void wr_le32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v & 0xFFU);
    p[1] = (uint8_t)((v >> 8) & 0xFFU);
    p[2] = (uint8_t)((v >> 16) & 0xFFU);
    p[3] = (uint8_t)((v >> 24) & 0xFFU);
}

int kira_ipa_selftest(void) {
    /* 1. Zip-Slip checks */
    const uint8_t nul_path[12] = {'P','a','y','/','a','\0','b','.','t','x','t','x'};
    if (kira_ipa_is_safe_entry((const uint8_t *)"Payload/Demo.app/Info.plist", 27) != 1) {
        return -1;
    }
    if (kira_ipa_is_safe_entry((const uint8_t *)"../etc/passwd", 13) != 0) {
        return -2;
    }
    if (kira_ipa_is_safe_entry((const uint8_t *)"/etc/passwd", 11) != 0) {
        return -3;
    }
    if (kira_ipa_is_safe_entry(nul_path, sizeof(nul_path)) != 0) {
        return -4;
    }

    /* 2. FairPlay encrypted Mach-O 64-bit fail-closed check */
    {
        uint8_t macho[56];
        kira_ipa_macho_info_t mi;
        kira_ipa_translation_plan_t plan;

        memset(macho, 0, sizeof(macho));
        wr_le32(macho + 0,  KIRA_IPA_MACHO_MAGIC_64);
        wr_le32(macho + 4,  KIRA_IPA_CPU_TYPE_ARM64);
        wr_le32(macho + 16, 1U);  /* ncmds */
        wr_le32(macho + 20, 24U); /* sizeofcmds */
        wr_le32(macho + 32, KIRA_IPA_LC_ENCRYPTION_INFO_64);
        wr_le32(macho + 36, 24U);
        wr_le32(macho + 40, 0x4000U);
        wr_le32(macho + 44, 0x8000U);
        wr_le32(macho + 48, 1U);  /* cryptid = 1 (FairPlay) */

        if (kira_ipa_inspect_macho(macho, sizeof(macho), &mi) != KIRA_IPA_ERR_FAIRPLAY_ENCRYPTED) {
            return -5;
        }
        if (!mi.fairplay_encrypted || mi.cryptid != 1U) {
            return -6;
        }
        if (kira_ipa_build_translation_plan(&mi, KIRA_IPA_HOST_X86_64, true, &plan) != KIRA_IPA_ERR_FAIRPLAY_ENCRYPTED) {
            return -7;
        }
        if (!plan.fail_closed) {
            return -8;
        }

        /* Decrypted cryptid = 0 should succeed and route ARM64->QEMU on x86_64 */
        wr_le32(macho + 48, 0U);
        if (kira_ipa_inspect_macho(macho, sizeof(macho), &mi) != KIRA_IPA_OK) {
            return -9;
        }
        if (kira_ipa_build_translation_plan(&mi, KIRA_IPA_HOST_X86_64, true, &plan) != KIRA_IPA_OK ||
            plan.translator != KIRA_IPA_TRANS_QEMU_USER || !plan.needs_translation) {
            return -10;
        }
    }

    /* 3. Minimal EOCD + CDFH scan check */
    {
        uint8_t zip[256];
        const char *n1 = "Payload/App.app/Info.plist";
        const char *n2 = "Payload/App.app/App";
        size_t l1 = strlen(n1);
        size_t l2 = strlen(n2);
        size_t off = 0;
        kira_ipa_info_t info;

        memset(zip, 0, sizeof(zip));
        /* CDFH 1 */
        wr_le32(zip + off, KIRA_IPA_ZIP_SIG_CDFH);
        wr_le16(zip + off + 28, (uint16_t)l1);
        memcpy(zip + off + 46, n1, l1);
        off += 46U + l1;
        /* CDFH 2 */
        wr_le32(zip + off, KIRA_IPA_ZIP_SIG_CDFH);
        wr_le16(zip + off + 28, (uint16_t)l2);
        memcpy(zip + off + 46, n2, l2);
        off += 46U + l2;
        /* EOCD */
        wr_le32(zip + off, KIRA_IPA_ZIP_SIG_EOCD);
        wr_le16(zip + off + 8, 2U);
        wr_le16(zip + off + 10, 2U);
        wr_le32(zip + off + 12, (uint32_t)off);
        wr_le32(zip + off + 16, 0U);
        off += 22U;

        if (kira_ipa_scan_buffer(zip, off, &info) != KIRA_IPA_OK) {
            return -11;
        }
        if (!info.has_info_plist || !info.has_executable || strcmp(info.app_name, "App") != 0) {
            return -12;
        }
    }

    return 0;
}
