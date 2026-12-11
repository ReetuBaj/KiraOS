#define _POSIX_C_SOURCE 200809L

#include "kira_apk.h"

#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

/* ZIP structure signatures (little-endian) */
#define ZIP_SIG_LFH  0x04034b50u
#define ZIP_SIG_CDFH 0x02014b50u
#define ZIP_SIG_EOCD 0x06054b50u

#define ZIP_LFH_FIXED_LEN  30u
#define ZIP_CDFH_FIXED_LEN 46u
#define ZIP_EOCD_FIXED_LEN 22u
#define ZIP_MAX_COMMENT    65535u
#define ZIP_MAX_ENTRY_NAME 4096u

static uint16_t read_u16_le(const uint8_t *p) {
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

static uint32_t read_u32_le(const uint8_t *p) {
    return ((uint32_t)p[0]) |
           ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) |
           ((uint32_t)p[3] << 24);
}

static bool has_prefix(const char *str, size_t len, const char *prefix) {
    size_t plen = strlen(prefix);
    return len >= plen && memcmp(str, prefix, plen) == 0;
}

static bool has_suffix(const char *str, size_t len, const char *suffix) {
    size_t slen = strlen(suffix);
    return len >= slen && memcmp(str + (len - slen), suffix, slen) == 0;
}

static bool has_control_chars(const char *str) {
    if (!str) {
        return true;
    }
    for (const char *p = str; *p != '\0'; ++p) {
        unsigned char c = (unsigned char)*p;
        if (c < 0x20 || c == 0x7f) {
            return true;
        }
    }
    return false;
}

static bool is_safe_entry_name(const char *name, size_t len) {
    if (!name || len == 0 || len > ZIP_MAX_ENTRY_NAME) {
        return false;
    }
    if (name[0] == '/' || name[0] == '\\') {
        return false;
    }
    for (size_t i = 0; i < len; ++i) {
        unsigned char c = (unsigned char)name[i];
        if (c < 0x20 || c == 0x7f || c == '\\') {
            return false;
        }
        if (c == '.' && i + 1 < len && name[i + 1] == '.') {
            return false;
        }
    }
    return true;
}

int kira_apk_is_safe_zip_entry(const char *entry_name) {
    if (!entry_name) {
        return 0;
    }
    size_t len = 0;
    while (entry_name[len] != '\0') {
        len++;
        if (len > ZIP_MAX_ENTRY_NAME) {
            return 0;
        }
    }
    return is_safe_entry_name(entry_name, len) ? 1 : 0;
}

int kira_apk_validate_package_id(const char *pkg_id) {
    if (!pkg_id || pkg_id[0] == '\0') {
        return KIRA_APK_ERR_ARGS;
    }

    size_t len = 0;
    size_t segments = 0;
    bool at_seg_start = true;

    for (const char *p = pkg_id; *p != '\0'; ++p) {
        len++;
        if (len > KIRA_APK_PKG_ID_MAX) {
            return KIRA_APK_ERR_ARGS;
        }

        unsigned char c = (unsigned char)*p;
        if (c == '.') {
            if (at_seg_start) {
                return KIRA_APK_ERR_ARGS;
            }
            at_seg_start = true;
        } else if (at_seg_start) {
            if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'))) {
                return KIRA_APK_ERR_ARGS;
            }
            segments++;
            at_seg_start = false;
        } else {
            if (!((c >= 'a' && c <= 'z') ||
                  (c >= 'A' && c <= 'Z') ||
                  (c >= '0' && c <= '9') ||
                  c == '_')) {
                return KIRA_APK_ERR_ARGS;
            }
        }
    }

    if (at_seg_start || segments < 2) {
        return KIRA_APK_ERR_ARGS;
    }
    return KIRA_APK_OK;
}

static bool is_dex_entry(const char *name, size_t len) {
    /* Matches root-level classes.dex, classes2.dex, classes10.dex, etc. */
    if (!has_prefix(name, len, "classes") || !has_suffix(name, len, ".dex")) {
        return false;
    }
    size_t mid_start = 7; /* strlen("classes") */
    size_t mid_end = len - 4; /* strlen(".dex") */
    if (mid_end < mid_start) {
        return false;
    }
    for (size_t i = mid_start; i < mid_end; ++i) {
        if (name[i] < '0' || name[i] > '9') {
            return false;
        }
    }
    return true;
}

static int record_apk_entry(kira_apk_info_t *info,
                            const char *name,
                            size_t name_len,
                            uint32_t comp_size,
                            uint32_t uncomp_size) {
    if (info->entry_count == UINT32_MAX ||
        UINT64_MAX - info->total_compressed_bytes < (uint64_t)comp_size ||
        UINT64_MAX - info->total_uncompressed_bytes < (uint64_t)uncomp_size) {
        return KIRA_APK_ERR_OVERFLOW;
    }

    info->entry_count++;
    info->total_compressed_bytes += (uint64_t)comp_size;
    info->total_uncompressed_bytes += (uint64_t)uncomp_size;

    if (name_len == 19 && memcmp(name, "AndroidManifest.xml", 19) == 0) {
        info->has_manifest = true;
    } else if (is_dex_entry(name, name_len)) {
        info->has_dex = true;
        info->dex_count++;
    } else if (name_len == 14 && memcmp(name, "resources.arsc", 14) == 0) {
        info->has_resources = true;
    } else if (has_prefix(name, name_len, "META-INF/") &&
               (has_suffix(name, name_len, ".RSA") ||
                has_suffix(name, name_len, ".DSA") ||
                has_suffix(name, name_len, ".EC") ||
                has_suffix(name, name_len, ".SF"))) {
        info->has_signature = true;
    }

    if (has_prefix(name, name_len, "lib/x86_64/") && name_len > 11) {
        info->has_abi_x86_64 = true;
        info->abi_flags |= KIRA_ABI_X86_64;
        if (has_suffix(name, name_len, ".so")) {
            info->native_lib_count++;
        }
    } else if (has_prefix(name, name_len, "lib/arm64-v8a/") && name_len > 14) {
        info->has_abi_arm64_v8a = true;
        info->abi_flags |= KIRA_ABI_ARM64_V8A;
        if (has_suffix(name, name_len, ".so")) {
            info->native_lib_count++;
        }
    } else if (has_prefix(name, name_len, "lib/armeabi-v7a/") && name_len > 16) {
        info->has_abi_armeabi_v7a = true;
        info->abi_flags |= KIRA_ABI_ARMEABI_V7A;
        if (has_suffix(name, name_len, ".so")) {
            info->native_lib_count++;
        }
    } else if (has_prefix(name, name_len, "lib/x86/") && name_len > 8) {
        info->has_abi_x86 = true;
        info->abi_flags |= KIRA_ABI_X86;
        if (has_suffix(name, name_len, ".so")) {
            info->native_lib_count++;
        }
    }

    return KIRA_APK_OK;
}

static bool find_eocd(FILE *fp,
                      uint64_t file_size,
                      uint32_t *out_cd_offset,
                      uint32_t *out_cd_size,
                      uint16_t *out_cd_entries,
                      uint64_t *out_eocd_offset) {
    if (file_size < ZIP_EOCD_FIXED_LEN) {
        return false;
    }

    uint64_t max_window = (uint64_t)ZIP_EOCD_FIXED_LEN + (uint64_t)ZIP_MAX_COMMENT;
    uint64_t window = file_size < max_window ? file_size : max_window;
    uint64_t start_off = file_size - window;

    if (start_off > (uint64_t)LONG_MAX) {
        return false;
    }

    uint8_t *buf = (uint8_t *)malloc((size_t)window);
    if (!buf) {
        return false;
    }

    bool found = false;
    if (fseek(fp, (long)start_off, SEEK_SET) == 0 &&
        fread(buf, 1, (size_t)window, fp) == (size_t)window) {
        for (size_t pos = (size_t)(window - ZIP_EOCD_FIXED_LEN); ; --pos) {
            if (read_u32_le(buf + pos) == ZIP_SIG_EOCD) {
                uint16_t comment_len = read_u16_le(buf + pos + 20);
                uint64_t eocd_off = start_off + (uint64_t)pos;
                uint64_t tail = (uint64_t)ZIP_EOCD_FIXED_LEN + (uint64_t)comment_len;
                if (eocd_off <= file_size && file_size - eocd_off == tail) {
                    *out_cd_entries  = read_u16_le(buf + pos + 10);
                    *out_cd_size     = read_u32_le(buf + pos + 12);
                    *out_cd_offset   = read_u32_le(buf + pos + 16);
                    *out_eocd_offset = eocd_off;
                    found = true;
                    break;
                }
            }
            if (pos == 0) {
                break;
            }
        }
    }

    free(buf);
    return found;
}

static int scan_central_directory(FILE *fp,
                                  uint64_t file_size,
                                  uint64_t eocd_offset,
                                  uint32_t cd_offset,
                                  uint32_t cd_size,
                                  uint16_t cd_entries,
                                  kira_apk_info_t *info) {
    /* Overflow-safe check that Central Directory lies completely before EOCD */
    if (eocd_offset > file_size ||
        (uint64_t)cd_offset > eocd_offset ||
        (uint64_t)cd_size > eocd_offset - (uint64_t)cd_offset) {
        return KIRA_APK_ERR_FORMAT;
    }
    if (cd_entries == 0 && cd_size != 0) {
        return KIRA_APK_ERR_FORMAT;
    }
    if (fseek(fp, (long)cd_offset, SEEK_SET) != 0) {
        return KIRA_APK_ERR_IO;
    }

    uint64_t consumed = 0;
    uint32_t parsed = 0;
    char name_buf[ZIP_MAX_ENTRY_NAME];

    while (consumed < (uint64_t)cd_size && parsed < (uint32_t)cd_entries) {
        if ((uint64_t)cd_size - consumed < ZIP_CDFH_FIXED_LEN) {
            return KIRA_APK_ERR_FORMAT;
        }
        uint8_t hdr[ZIP_CDFH_FIXED_LEN];
        if (fread(hdr, 1, ZIP_CDFH_FIXED_LEN, fp) != ZIP_CDFH_FIXED_LEN) {
            return KIRA_APK_ERR_FORMAT;
        }
        if (read_u32_le(hdr) != ZIP_SIG_CDFH) {
            return KIRA_APK_ERR_FORMAT;
        }

        uint32_t comp_size   = read_u32_le(hdr + 20);
        uint32_t uncomp_size = read_u32_le(hdr + 24);
        uint16_t name_len    = read_u16_le(hdr + 28);
        uint16_t extra_len   = read_u16_le(hdr + 30);
        uint16_t comment_len = read_u16_le(hdr + 32);
        uint32_t lfh_offset  = read_u32_le(hdr + 42);

        uint64_t entry_total = (uint64_t)ZIP_CDFH_FIXED_LEN +
                               (uint64_t)name_len +
                               (uint64_t)extra_len +
                               (uint64_t)comment_len;
        if (entry_total > (uint64_t)cd_size - consumed) {
            return KIRA_APK_ERR_FORMAT;
        }
        if ((uint64_t)lfh_offset >= (uint64_t)cd_offset ||
            (uint64_t)cd_offset - (uint64_t)lfh_offset < ZIP_LFH_FIXED_LEN) {
            return KIRA_APK_ERR_FORMAT;
        }
        if (name_len == 0 || name_len > ZIP_MAX_ENTRY_NAME) {
            return KIRA_APK_ERR_FORMAT;
        }

        if (fread(name_buf, 1, (size_t)name_len, fp) != (size_t)name_len) {
            return KIRA_APK_ERR_IO;
        }
        if (!is_safe_entry_name(name_buf, (size_t)name_len)) {
            return KIRA_APK_ERR_FORMAT;
        }

        if (extra_len > 0 || comment_len > 0) {
            uint64_t skip_tail = (uint64_t)extra_len + (uint64_t)comment_len;
            if (fseek(fp, (long)skip_tail, SEEK_CUR) != 0) {
                return KIRA_APK_ERR_IO;
            }
        }

        /* Verify the first entry's local file header signature for structural integrity */
        if (parsed == 0) {
            long saved_pos = ftell(fp);
            if (saved_pos < 0) {
                return KIRA_APK_ERR_IO;
            }
            uint8_t lfh_sig[4];
            if (fseek(fp, (long)lfh_offset, SEEK_SET) != 0 ||
                fread(lfh_sig, 1, 4, fp) != 4 ||
                read_u32_le(lfh_sig) != ZIP_SIG_LFH) {
                return KIRA_APK_ERR_FORMAT;
            }
            if (fseek(fp, saved_pos, SEEK_SET) != 0) {
                return KIRA_APK_ERR_IO;
            }
        }

        int rc = record_apk_entry(info, name_buf, (size_t)name_len, comp_size, uncomp_size);
        if (rc != KIRA_APK_OK) {
            return rc;
        }
        consumed += entry_total;
        parsed++;
    }

    if (parsed != (uint32_t)cd_entries || consumed != (uint64_t)cd_size) {
        return KIRA_APK_ERR_FORMAT;
    }

    info->valid_zip = true;
    info->used_central_dir = true;
    return KIRA_APK_OK;
}

static int scan_local_headers(FILE *fp, uint64_t file_size, kira_apk_info_t *info) {
    if (fseek(fp, 0, SEEK_SET) != 0) {
        return KIRA_APK_ERR_IO;
    }

    uint64_t offset = 0;
    char name_buf[ZIP_MAX_ENTRY_NAME];

    while (offset <= file_size && file_size - offset >= ZIP_LFH_FIXED_LEN) {
        uint8_t hdr[ZIP_LFH_FIXED_LEN];
        if (fread(hdr, 1, ZIP_LFH_FIXED_LEN, fp) != ZIP_LFH_FIXED_LEN) {
            return KIRA_APK_ERR_IO;
        }

        uint32_t sig = read_u32_le(hdr);
        if (sig != ZIP_SIG_LFH) {
            break;
        }

        uint16_t flags       = read_u16_le(hdr + 6);
        uint32_t comp_size   = read_u32_le(hdr + 18);
        uint32_t uncomp_size = read_u32_le(hdr + 22);
        uint16_t name_len    = read_u16_le(hdr + 26);
        uint16_t extra_len   = read_u16_le(hdr + 28);

        uint64_t step = (uint64_t)ZIP_LFH_FIXED_LEN +
                        (uint64_t)name_len +
                        (uint64_t)extra_len +
                        (uint64_t)comp_size;
        if (step > file_size - offset) {
            return KIRA_APK_ERR_FORMAT;
        }
        if (name_len == 0 || name_len > ZIP_MAX_ENTRY_NAME) {
            return KIRA_APK_ERR_FORMAT;
        }

        if (fread(name_buf, 1, (size_t)name_len, fp) != (size_t)name_len) {
            return KIRA_APK_ERR_IO;
        }
        if (!is_safe_entry_name(name_buf, (size_t)name_len)) {
            return KIRA_APK_ERR_FORMAT;
        }

        int rc = record_apk_entry(info, name_buf, (size_t)name_len, comp_size, uncomp_size);
        if (rc != KIRA_APK_OK) {
            return rc;
        }

        /* Cannot safely advance past unknown-length streaming data descriptor without CD */
        if ((flags & 0x0008u) != 0 && comp_size == 0) {
            break;
        }

        uint64_t skip = (uint64_t)extra_len + (uint64_t)comp_size;
        if (skip > (uint64_t)LONG_MAX) {
            return KIRA_APK_ERR_OVERFLOW;
        }
        if (skip > 0 && fseek(fp, (long)skip, SEEK_CUR) != 0) {
            return KIRA_APK_ERR_IO;
        }
        offset += step;
    }

    if (info->entry_count == 0) {
        return KIRA_APK_ERR_FORMAT;
    }

    info->valid_zip = true;
    info->used_central_dir = false;
    return KIRA_APK_OK;
}

int kira_apk_inspect(const char *apk_path, kira_apk_info_t *out_info) {
    if (!apk_path || apk_path[0] == '\0' || !out_info || has_control_chars(apk_path)) {
        return KIRA_APK_ERR_ARGS;
    }
    if (strlen(apk_path) >= sizeof(out_info->apk_path)) {
        return KIRA_APK_ERR_ARGS;
    }

    memset(out_info, 0, sizeof(*out_info));
    if (snprintf(out_info->apk_path, sizeof(out_info->apk_path), "%s", apk_path) < 0) {
        return KIRA_APK_ERR_ARGS;
    }

    int fd = open(apk_path, O_RDONLY | O_NOFOLLOW | O_CLOEXEC);
    if (fd < 0) {
        return KIRA_APK_ERR_IO;
    }

    struct stat st;
    if (fstat(fd, &st) != 0 || !S_ISREG(st.st_mode) || st.st_size < 0) {
        close(fd);
        return KIRA_APK_ERR_IO;
    }
    if ((uint64_t)st.st_size > (uint64_t)LONG_MAX) {
        close(fd);
        return KIRA_APK_ERR_OVERFLOW;
    }

    FILE *fp = fdopen(fd, "rb");
    if (!fp) {
        close(fd);
        return KIRA_APK_ERR_IO;
    }

    out_info->file_size = (uint64_t)st.st_size;

    uint32_t cd_offset = 0;
    uint32_t cd_size = 0;
    uint16_t cd_entries = 0;
    uint64_t eocd_offset = 0;
    int rc;

    if (find_eocd(fp, out_info->file_size, &cd_offset, &cd_size, &cd_entries, &eocd_offset)) {
        rc = scan_central_directory(fp, out_info->file_size, eocd_offset,
                                    cd_offset, cd_size, cd_entries, out_info);
    } else {
        rc = scan_local_headers(fp, out_info->file_size, out_info);
    }

    fclose(fp);

    if (rc != KIRA_APK_OK) {
        return rc;
    }

    out_info->valid_apk = out_info->valid_zip && out_info->has_manifest && out_info->has_dex;
    return KIRA_APK_OK;
}

bool kira_apk_needs_houdini(const kira_apk_info_t *info) {
    if (!info) {
        return false;
    }
    bool has_arm = info->has_abi_arm64_v8a || info->has_abi_armeabi_v7a;
    return has_arm && !info->has_abi_x86_64;
}

int kira_apk_abi_summary(const kira_apk_info_t *info, char *out_buf, size_t out_cap) {
    if (!info || !out_buf || out_cap == 0) {
        return KIRA_APK_ERR_ARGS;
    }

    const char *names[4];
    size_t count = 0;
    if (info->has_abi_x86_64)      names[count++] = "x86_64";
    if (info->has_abi_arm64_v8a)   names[count++] = "arm64-v8a";
    if (info->has_abi_armeabi_v7a) names[count++] = "armeabi-v7a";
    if (info->has_abi_x86)         names[count++] = "x86";

    if (count == 0) {
        int n = snprintf(out_buf, out_cap, "none");
        return (n >= 0 && (size_t)n < out_cap) ? KIRA_APK_OK : KIRA_APK_ERR_OVERFLOW;
    }

    size_t pos = 0;
    out_buf[0] = '\0';
    for (size_t i = 0; i < count; ++i) {
        int n = snprintf(out_buf + pos, out_cap - pos, "%s%s", i > 0 ? ", " : "", names[i]);
        if (n < 0 || (size_t)n >= out_cap - pos) {
            return KIRA_APK_ERR_OVERFLOW;
        }
        pos += (size_t)n;
    }
    return KIRA_APK_OK;
}

int kira_waydroid_install_cmd(const char *apk_path, char *out_buf, size_t out_cap) {
    if (!apk_path || apk_path[0] == '\0' || !out_buf || out_cap == 0) {
        return KIRA_APK_ERR_ARGS;
    }

    /* Reject control characters in file path */
    if (has_control_chars(apk_path)) {
        return KIRA_APK_ERR_ARGS;
    }

    const char *prefix = "waydroid app install '";
    size_t pos = 0;
    size_t plen = strlen(prefix);
    if (plen >= out_cap) {
        return KIRA_APK_ERR_OVERFLOW;
    }
    memcpy(out_buf, prefix, plen);
    pos = plen;

    for (const char *p = apk_path; *p != '\0'; ++p) {
        if (*p == '\'') {
            /* POSIX single-quote escape: '\'' */
            if (pos + 4 >= out_cap) {
                return KIRA_APK_ERR_OVERFLOW;
            }
            memcpy(out_buf + pos, "'\\''", 4);
            pos += 4;
        } else {
            if (pos + 1 >= out_cap) {
                return KIRA_APK_ERR_OVERFLOW;
            }
            out_buf[pos++] = *p;
        }
    }

    if (pos + 2 > out_cap) {
        return KIRA_APK_ERR_OVERFLOW;
    }
    out_buf[pos++] = '\'';
    out_buf[pos] = '\0';
    return KIRA_APK_OK;
}

int kira_waydroid_launch_cmd(const char *package_name, char *out_buf, size_t out_cap) {
    if (kira_apk_validate_package_id(package_name) != KIRA_APK_OK || !out_buf || out_cap == 0) {
        return KIRA_APK_ERR_ARGS;
    }
    int n = snprintf(out_buf, out_cap, "waydroid app launch %s", package_name);
    if (n < 0 || (size_t)n >= out_cap) {
        return KIRA_APK_ERR_OVERFLOW;
    }
    return KIRA_APK_OK;
}

int kira_waydroid_session_cmd(const char *action, char *out_buf, size_t out_cap) {
    if (!action || !out_buf || out_cap == 0) {
        return KIRA_APK_ERR_ARGS;
    }
    if (strcmp(action, "start") != 0 &&
        strcmp(action, "stop") != 0 &&
        strcmp(action, "status") != 0) {
        return KIRA_APK_ERR_ARGS;
    }
    int n = snprintf(out_buf, out_cap, "waydroid session %s", action);
    if (n < 0 || (size_t)n >= out_cap) {
        return KIRA_APK_ERR_OVERFLOW;
    }
    return KIRA_APK_OK;
}
