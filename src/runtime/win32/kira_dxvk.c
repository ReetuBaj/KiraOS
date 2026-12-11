#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif

#include "kira_dxvk.h"

#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

/* ========================================================================== */
/* Internal Little-Endian & Bit Helpers                                       */
/* ========================================================================== */

static uint16_t read_u16_le(const uint8_t *p) {
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

static uint32_t read_u32_le(const uint8_t *p) {
    return ((uint32_t)p[0]) |
           ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) |
           ((uint32_t)p[3] << 24);
}

static void write_u16_le(uint8_t *p, uint16_t v) {
    p[0] = (uint8_t)(v & 0xFFU);
    p[1] = (uint8_t)((v >> 8) & 0xFFU);
}

static void write_u32_le(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v & 0xFFU);
    p[1] = (uint8_t)((v >> 8) & 0xFFU);
    p[2] = (uint8_t)((v >> 16) & 0xFFU);
    p[3] = (uint8_t)((v >> 24) & 0xFFU);
}

static uint32_t read_u32_be(const uint8_t *p) {
    return ((uint32_t)p[0] << 24) |
           ((uint32_t)p[1] << 16) |
           ((uint32_t)p[2] << 8) |
           ((uint32_t)p[3]);
}

static void write_u32_be(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)((v >> 24) & 0xFFU);
    p[1] = (uint8_t)((v >> 16) & 0xFFU);
    p[2] = (uint8_t)((v >> 8) & 0xFFU);
    p[3] = (uint8_t)(v & 0xFFU);
}

static uint32_t rotl32(uint32_t x, unsigned int n) {
    return (x << n) | (x >> (32U - n));
}

static bool ct_equal_20(const uint8_t a[20], const uint8_t b[20]) {
    uint8_t diff = 0U;
    for (size_t i = 0U; i < 20U; ++i) {
        diff |= (uint8_t)(a[i] ^ b[i]);
    }
    return diff == 0U;
}

static bool is_shell_metachar(unsigned char c) {
    return c == ';' || c == '|' || c == '&' || c == '$' || c == '`';
}

kira_dxvk_status_t kira_dxvk_validate_env_str(const char *s) {
    if (s == NULL || s[0] == '\0') {
        return KIRA_DXVK_ERR_INVALID_ARG;
    }
    for (size_t i = 0U; s[i] != '\0'; ++i) {
        unsigned char c = (unsigned char)s[i];
        if (c < 0x20U || c == 0x7FU || is_shell_metachar(c)) {
            return KIRA_DXVK_ERR_INVALID_VALUE;
        }
    }
    return KIRA_DXVK_OK;
}

kira_dxvk_status_t kira_dxvk_validate_cache_budget(uint64_t budget_bytes) {
    if (budget_bytes > KIRA_DXVK_MAX_CACHE_BYTES) {
        return KIRA_DXVK_ERR_INVALID_VALUE;
    }
    return KIRA_DXVK_OK;
}

int kira_dxvk_build_launch_env(const char *cache_dir,
                               int enable_dxr11,
                               int enable_ntsync,
                               char *out_buf,
                               size_t out_cap) {
    if (out_buf == NULL || out_cap == 0U) {
        return -1;
    }
    out_buf[0] = '\0';

    if (kira_dxvk_validate_env_str(cache_dir) != KIRA_DXVK_OK) {
        return -1;
    }
    if (strstr(cache_dir, "..") != NULL) {
        return -1;
    }

    int n = snprintf(out_buf, out_cap,
                     "DXVK_STATE_CACHE_PATH=%s\n"
                     "MESA_SHADER_CACHE_MAX_SIZE=4G\n"
                     "%s%s",
                     cache_dir,
                     (enable_dxr11 != 0) ? "VKD3D_CONFIG=dxr11\n" : "",
                     (enable_ntsync != 0) ? "PROTON_USE_NTSYNC=1\n" : "");
    if (n < 0 || (size_t)n >= out_cap) {
        out_buf[0] = '\0';
        return -1;
    }
    return 0;
}

/* ========================================================================== */
/* RFC 3174 / FIPS 180-4 SHA-1 Implementation                                 */
/* ========================================================================== */

static void sha1_process_block(uint32_t state[5], const uint8_t block[64]) {
    uint32_t w[80];
    for (size_t i = 0U; i < 16U; ++i) {
        w[i] = read_u32_be(block + (i * 4U));
    }
    for (size_t i = 16U; i < 80U; ++i) {
        w[i] = rotl32(w[i - 3U] ^ w[i - 8U] ^ w[i - 14U] ^ w[i - 16U], 1U);
    }

    uint32_t a = state[0];
    uint32_t b = state[1];
    uint32_t c = state[2];
    uint32_t d = state[3];
    uint32_t e = state[4];

    for (size_t i = 0U; i < 80U; ++i) {
        uint32_t f = 0U;
        uint32_t k = 0U;
        if (i < 20U) {
            f = (b & c) | ((~b) & d);
            k = 0x5A827999U;
        } else if (i < 40U) {
            f = b ^ c ^ d;
            k = 0x6ED9EBA1U;
        } else if (i < 60U) {
            f = (b & c) | (b & d) | (c & d);
            k = 0x8F1BBCDCU;
        } else {
            f = b ^ c ^ d;
            k = 0xCA62C1D6U;
        }
        uint32_t temp = rotl32(a, 5U) + f + e + k + w[i];
        e = d;
        d = c;
        c = rotl32(b, 30U);
        b = a;
        a = temp;
    }

    state[0] += a;
    state[1] += b;
    state[2] += c;
    state[3] += d;
    state[4] += e;
}

kira_dxvk_status_t kira_dxvk_sha1(const uint8_t *data,
                                  size_t len,
                                  uint8_t out_hash[KIRA_DXVK_SHA1_DIGEST_SIZE]) {
    if (out_hash == NULL) {
        return KIRA_DXVK_ERR_INVALID_ARG;
    }
    if (data == NULL && len > 0U) {
        return KIRA_DXVK_ERR_INVALID_ARG;
    }

    uint32_t state[5] = {
        0x67452301U,
        0xEFCDAB89U,
        0x98BADCFEU,
        0x10325476U,
        0xC3D2E1F0U
    };

    size_t offset = 0U;
    while (len - offset >= 64U) {
        sha1_process_block(state, data + offset);
        offset += 64U;
    }

    uint8_t tail[128];
    memset(tail, 0, sizeof(tail));
    size_t rem = len - offset;
    if (rem > 0U) {
        memcpy(tail, data + offset, rem);
    }
    tail[rem] = 0x80U;

    size_t pad_blocks = (rem + 1U + 8U <= 64U) ? 1U : 2U;
    size_t total_tail = pad_blocks * 64U;
    uint64_t bit_len = (uint64_t)len * 8ULL;
    write_u32_be(tail + total_tail - 8U, (uint32_t)(bit_len >> 32));
    write_u32_be(tail + total_tail - 4U, (uint32_t)(bit_len & 0xFFFFFFFFULL));

    sha1_process_block(state, tail);
    if (pad_blocks == 2U) {
        sha1_process_block(state, tail + 64U);
    }

    for (size_t i = 0U; i < 5U; ++i) {
        write_u32_be(out_hash + (i * 4U), state[i]);
    }
    return KIRA_DXVK_OK;
}

kira_dxvk_status_t kira_dxvk_sha1_to_hex(const uint8_t hash[KIRA_DXVK_SHA1_DIGEST_SIZE],
                                         char out_hex[KIRA_DXVK_SHA1_HEX_SIZE]) {
    static const char hex_digits[] = "0123456789abcdef";
    if (hash == NULL || out_hex == NULL) {
        return KIRA_DXVK_ERR_INVALID_ARG;
    }
    for (size_t i = 0U; i < KIRA_DXVK_SHA1_DIGEST_SIZE; ++i) {
        out_hex[i * 2U] = hex_digits[(hash[i] >> 4) & 0x0FU];
        out_hex[i * 2U + 1U] = hex_digits[hash[i] & 0x0FU];
    }
    out_hex[KIRA_DXVK_SHA1_HEX_SIZE - 1U] = '\0';
    return KIRA_DXVK_OK;
}

/* ========================================================================== */
/* DXVK / VKD3D-Proton State-Cache Header & Stream Implementation             */
/* ========================================================================== */

static bool header_values_valid(uint32_t version, uint32_t entry_size) {
    if (version == 0U) {
        return false;
    }
    if (entry_size < KIRA_DXVK_ENTRY_HEADER_SIZE ||
        entry_size > KIRA_DXVK_CACHE_MAX_ENTRY_HDR_SIZE) {
        return false;
    }
    return true;
}

kira_dxvk_status_t kira_dxvk_cache_header_parse(const uint8_t *buf,
                                                size_t len,
                                                kira_dxvk_cache_header_t *out_hdr) {
    if (buf == NULL || out_hdr == NULL) {
        return KIRA_DXVK_ERR_INVALID_ARG;
    }
    if (len < KIRA_DXVK_CACHE_HEADER_SIZE) {
        return KIRA_DXVK_ERR_TRUNCATED;
    }

    if (buf[0] != (uint8_t)KIRA_DXVK_CACHE_MAGIC_0 ||
        buf[1] != (uint8_t)KIRA_DXVK_CACHE_MAGIC_1 ||
        buf[2] != (uint8_t)KIRA_DXVK_CACHE_MAGIC_2 ||
        buf[3] != (uint8_t)KIRA_DXVK_CACHE_MAGIC_3) {
        return KIRA_DXVK_ERR_BAD_MAGIC;
    }

    uint32_t version = read_u32_le(buf + 4U);
    uint32_t entry_size = read_u32_le(buf + 8U);
    if (!header_values_valid(version, entry_size)) {
        return KIRA_DXVK_ERR_INVALID_HEADER;
    }

    out_hdr->magic[0] = (char)buf[0];
    out_hdr->magic[1] = (char)buf[1];
    out_hdr->magic[2] = (char)buf[2];
    out_hdr->magic[3] = (char)buf[3];
    out_hdr->version = version;
    out_hdr->entry_size = entry_size;
    return KIRA_DXVK_OK;
}

kira_dxvk_status_t kira_dxvk_cache_header_build(const kira_dxvk_cache_header_t *hdr,
                                                uint8_t *out_buf,
                                                size_t out_cap,
                                                size_t *out_written) {
    if (hdr == NULL || out_buf == NULL) {
        return KIRA_DXVK_ERR_INVALID_ARG;
    }
    if (!header_values_valid(hdr->version, hdr->entry_size)) {
        return KIRA_DXVK_ERR_INVALID_HEADER;
    }
    if (out_cap < KIRA_DXVK_CACHE_HEADER_SIZE) {
        return KIRA_DXVK_ERR_BUFFER_TOO_SMALL;
    }

    out_buf[0] = (uint8_t)KIRA_DXVK_CACHE_MAGIC_0;
    out_buf[1] = (uint8_t)KIRA_DXVK_CACHE_MAGIC_1;
    out_buf[2] = (uint8_t)KIRA_DXVK_CACHE_MAGIC_2;
    out_buf[3] = (uint8_t)KIRA_DXVK_CACHE_MAGIC_3;
    write_u32_le(out_buf + 4U, hdr->version);
    write_u32_le(out_buf + 8U, hdr->entry_size);

    if (out_written != NULL) {
        *out_written = KIRA_DXVK_CACHE_HEADER_SIZE;
    }
    return KIRA_DXVK_OK;
}

kira_dxvk_status_t kira_dxvk_cache_inspect(const uint8_t *buf,
                                           size_t len,
                                           bool verify_hashes,
                                           kira_dxvk_cache_report_t *out_report) {
    if (buf == NULL || out_report == NULL) {
        return KIRA_DXVK_ERR_INVALID_ARG;
    }
    if ((uint64_t)len > KIRA_DXVK_MAX_CACHE_BYTES) {
        return KIRA_DXVK_ERR_INVALID_VALUE;
    }

    memset(out_report, 0, sizeof(*out_report));

    kira_dxvk_status_t st = kira_dxvk_cache_header_parse(buf, len, &out_report->header);
    if (st != KIRA_DXVK_OK) {
        return st;
    }

    out_report->total_file_bytes = len;
    out_report->hashes_verified = verify_hashes;

    const uint32_t entry_hdr_size = out_report->header.entry_size;
    size_t offset = KIRA_DXVK_CACHE_HEADER_SIZE;
    uint32_t entry_idx = 0U;

    while (offset < len) {
        if ((len - offset) < (size_t)entry_hdr_size) {
            out_report->failed_entry_index = entry_idx;
            return KIRA_DXVK_ERR_TRUNCATED;
        }

        const uint8_t *eh = buf + offset;
        kira_dxvk_cache_entry_header_t entry;
        entry.stage_mask = eh[0];
        entry.flags = eh[1];
        entry.reserved = read_u16_le(eh + 2U);
        entry.data_size = read_u32_le(eh + 4U);
        memcpy(entry.sha1, eh + 8U, KIRA_DXVK_SHA1_DIGEST_SIZE);
        (void)entry.flags;
        (void)entry.reserved;

        offset += (size_t)entry_hdr_size;

        if ((len - offset) < (size_t)entry.data_size) {
            out_report->failed_entry_index = entry_idx;
            return KIRA_DXVK_ERR_TRUNCATED;
        }

        const uint8_t *payload = buf + offset;
        if (verify_hashes) {
            uint8_t computed[KIRA_DXVK_SHA1_DIGEST_SIZE];
            st = kira_dxvk_sha1(payload, (size_t)entry.data_size, computed);
            if (st != KIRA_DXVK_OK) {
                return st;
            }
            if (!ct_equal_20(computed, entry.sha1)) {
                out_report->failed_entry_index = entry_idx;
                out_report->hashes_verified = false;
                return KIRA_DXVK_ERR_HASH_MISMATCH;
            }
            out_report->verified_entry_count++;
        }

        if (entry_idx == 0U) {
            memcpy(out_report->first_entry_sha1, entry.sha1, KIRA_DXVK_SHA1_DIGEST_SIZE);
        }

        if ((entry.stage_mask & KIRA_DXVK_STAGE_CS) != 0U) {
            out_report->compute_pipeline_count++;
        } else {
            out_report->graphics_pipeline_count++;
        }

        out_report->pipeline_entry_count++;
        out_report->total_payload_bytes += (size_t)entry.data_size;
        offset += (size_t)entry.data_size;
        entry_idx++;
    }

    return KIRA_DXVK_OK;
}

static bool cache_same_regular_inode(const char *path, const struct stat *expected) {
    struct stat cur;
    if (lstat(path, &cur) != 0) {
        return false;
    }
    if (!S_ISREG(cur.st_mode)) {
        return false;
    }
    return cur.st_dev == expected->st_dev && cur.st_ino == expected->st_ino;
}

kira_dxvk_status_t kira_dxvk_cache_preflight_file(const char *cache_path,
                                                  bool verify_hashes,
                                                  bool quarantine_on_error,
                                                  kira_dxvk_preflight_t *out) {
    if (out != NULL) {
        memset(out, 0, sizeof(*out));
    }
    kira_dxvk_status_t path_st = kira_dxvk_validate_env_str(cache_path);
    if (path_st != KIRA_DXVK_OK) {
        if (out != NULL) {
            out->status = path_st;
        }
        return path_st;
    }

    int fd = open(cache_path, O_RDONLY | O_NOFOLLOW | O_CLOEXEC | O_NONBLOCK);
    if (fd < 0) {
        /* Reject missing files, symlinks (ELOOP), or unreadable paths cleanly
         * without renaming/quarantining. */
        if (out != NULL) {
            out->status = KIRA_DXVK_ERR_IO;
        }
        return KIRA_DXVK_ERR_IO;
    }

    struct stat sb;
    if (fstat(fd, &sb) != 0 || !S_ISREG(sb.st_mode)) {
        close(fd);
        if (out != NULL) {
            out->status = KIRA_DXVK_ERR_IO;
        }
        return KIRA_DXVK_ERR_IO;
    }

    if (sb.st_size < 0) {
        close(fd);
        if (out != NULL) {
            out->status = KIRA_DXVK_ERR_IO;
        }
        return KIRA_DXVK_ERR_IO;
    }

    if ((uint64_t)sb.st_size > (uint64_t)KIRA_DXVK_CACHE_MAX_FILE_BYTES) {
        close(fd);
        if (out != NULL) {
            out->status = KIRA_DXVK_ERR_BUFFER_TOO_SMALL;
        }
        return KIRA_DXVK_ERR_BUFFER_TOO_SMALL;
    }

    size_t file_len = (size_t)sb.st_size;
    uint8_t *buf = NULL;
    if (file_len > 0U) {
        buf = (uint8_t *)malloc(file_len);
        if (buf == NULL) {
            close(fd);
            if (out != NULL) {
                out->status = KIRA_DXVK_ERR_IO;
            }
            return KIRA_DXVK_ERR_IO;
        }
        size_t total_read = 0U;
        while (total_read < file_len) {
            ssize_t r = read(fd, buf + total_read, file_len - total_read);
            if (r < 0) {
                if (errno == EINTR) {
                    continue;
                }
                free(buf);
                close(fd);
                if (out != NULL) {
                    out->status = KIRA_DXVK_ERR_IO;
                }
                return KIRA_DXVK_ERR_IO;
            }
            if (r == 0) {
                free(buf);
                close(fd);
                if (out != NULL) {
                    out->status = KIRA_DXVK_ERR_IO;
                }
                return KIRA_DXVK_ERR_IO;
            }
            total_read += (size_t)r;
        }
    }
    close(fd);

    kira_dxvk_status_t st = KIRA_DXVK_OK;
    uint32_t entries_checked = 0U;
    size_t corrupt_offset = 0U;

    if (file_len < KIRA_DXVK_CACHE_HEADER_SIZE) {
        st = KIRA_DXVK_ERR_TRUNCATED;
        corrupt_offset = file_len;
    } else {
        kira_dxvk_cache_header_t hdr;
        st = kira_dxvk_cache_header_parse(buf, file_len, &hdr);
        if (st == KIRA_DXVK_ERR_BAD_MAGIC) {
            corrupt_offset = 0U;
        } else if (st == KIRA_DXVK_ERR_INVALID_HEADER) {
            corrupt_offset = 4U;
        } else if (st == KIRA_DXVK_OK) {
            const uint32_t entry_hdr_size = hdr.entry_size;
            size_t offset = KIRA_DXVK_CACHE_HEADER_SIZE;

            while (offset < file_len) {
                size_t entry_start = offset;
                if ((file_len - offset) < (size_t)entry_hdr_size) {
                    st = KIRA_DXVK_ERR_TRUNCATED;
                    corrupt_offset = entry_start;
                    break;
                }

                const uint8_t *eh = buf + offset;
                uint32_t data_size = read_u32_le(eh + 4U);
                const uint8_t *expected_sha1 = eh + 8U;
                offset += (size_t)entry_hdr_size;

                if ((file_len - offset) < (size_t)data_size) {
                    st = KIRA_DXVK_ERR_TRUNCATED;
                    corrupt_offset = offset;
                    break;
                }

                if (verify_hashes) {
                    uint8_t computed[KIRA_DXVK_SHA1_DIGEST_SIZE];
                    st = kira_dxvk_sha1(buf + offset, (size_t)data_size, computed);
                    if (st != KIRA_DXVK_OK) {
                        corrupt_offset = offset;
                        break;
                    }
                    if (!ct_equal_20(computed, expected_sha1)) {
                        st = KIRA_DXVK_ERR_HASH_MISMATCH;
                        corrupt_offset = offset;
                        break;
                    }
                }

                entries_checked++;
                offset += (size_t)data_size;
            }
        }
    }

    free(buf);

    if (st == KIRA_DXVK_OK) {
        if (out != NULL) {
            out->valid = true;
            out->quarantined = false;
            out->entries_checked = entries_checked;
            out->corrupt_offset = 0U;
            out->status = KIRA_DXVK_OK;
            out->quarantine_path[0] = '\0';
        }
        return KIRA_DXVK_OK;
    }

    if (out != NULL) {
        out->valid = false;
        out->quarantined = false;
        out->entries_checked = entries_checked;
        out->corrupt_offset = corrupt_offset;
        out->status = st;
        out->quarantine_path[0] = '\0';
    }

    if (quarantine_on_error) {
        /* Verify (st_dev, st_ino) still matches the inspected regular file
         * before quarantining, and pick a unique collision-free target path
         * without ever overwriting an existing file. */
        if (!cache_same_regular_inode(cache_path, &sb)) {
            return st;
        }

        char qpath[KIRA_DXVK_QUARANTINE_PATH_MAX];
        long long ts = (long long)time(NULL);
        if (ts < 0) {
            ts = 0;
        }
        long pid = (long)getpid();

        for (unsigned int attempt = 0U; attempt < 64U; ++attempt) {
            int n;
            if (attempt == 0U) {
                n = snprintf(qpath, sizeof(qpath), "%s.corrupt.%lld", cache_path, ts);
            } else {
                n = snprintf(qpath, sizeof(qpath), "%s.corrupt.%lld.%ld.%u",
                             cache_path, ts, pid, attempt);
            }
            if (n < 0 || (size_t)n >= sizeof(qpath)) {
                return KIRA_DXVK_ERR_BUFFER_TOO_SMALL;
            }

            if (!cache_same_regular_inode(cache_path, &sb)) {
                return st;
            }

            /* Prefer atomic non-overwriting hard-link + verified unlink */
            if (link(cache_path, qpath) == 0) {
                if (cache_same_regular_inode(cache_path, &sb) && unlink(cache_path) == 0) {
                    if (out != NULL) {
                        out->quarantined = true;
                        memcpy(out->quarantine_path, qpath, (size_t)n + 1U);
                    }
                    break;
                }
                (void)unlink(qpath);
                break;
            }

            if (errno == EEXIST) {
                continue;
            }

            /* Fallback for filesystems without hard-link support */
            if (errno == EPERM || errno == EXDEV || errno == EOPNOTSUPP || errno == ENOTSUP) {
                struct stat qst;
                if (lstat(qpath, &qst) == 0) {
                    continue;
                }
                if (errno != ENOENT) {
                    break;
                }
                if (!cache_same_regular_inode(cache_path, &sb)) {
                    return st;
                }
                if (rename(cache_path, qpath) == 0) {
                    if (out != NULL) {
                        out->quarantined = true;
                        memcpy(out->quarantine_path, qpath, (size_t)n + 1U);
                    }
                }
            }
            break;
        }
    }

    return st;
}

kira_dxvk_status_t kira_dxvk_cache_builder_init(kira_dxvk_cache_builder_t *builder,
                                                uint8_t *buf,
                                                size_t cap,
                                                uint32_t version,
                                                uint32_t entry_size) {
    if (builder == NULL || buf == NULL) {
        return KIRA_DXVK_ERR_INVALID_ARG;
    }

    uint32_t eff_version = (version == 0U) ? KIRA_DXVK_CACHE_VERSION_DEFAULT : version;
    uint32_t eff_entry_size = (entry_size == 0U) ? KIRA_DXVK_ENTRY_HEADER_SIZE : entry_size;

    kira_dxvk_cache_header_t hdr;
    hdr.magic[0] = KIRA_DXVK_CACHE_MAGIC_0;
    hdr.magic[1] = KIRA_DXVK_CACHE_MAGIC_1;
    hdr.magic[2] = KIRA_DXVK_CACHE_MAGIC_2;
    hdr.magic[3] = KIRA_DXVK_CACHE_MAGIC_3;
    hdr.version = eff_version;
    hdr.entry_size = eff_entry_size;

    size_t written = 0U;
    kira_dxvk_status_t st = kira_dxvk_cache_header_build(&hdr, buf, cap, &written);
    if (st != KIRA_DXVK_OK) {
        return st;
    }

    builder->buf = buf;
    builder->cap = cap;
    builder->len = written;
    builder->version = eff_version;
    builder->entry_size = eff_entry_size;
    builder->entry_count = 0U;
    return KIRA_DXVK_OK;
}

kira_dxvk_status_t kira_dxvk_cache_builder_add_entry(kira_dxvk_cache_builder_t *builder,
                                                     uint8_t stage_mask,
                                                     uint8_t flags,
                                                     const uint8_t *payload,
                                                     size_t payload_len,
                                                     uint8_t out_sha1[KIRA_DXVK_SHA1_DIGEST_SIZE]) {
    if (builder == NULL || builder->buf == NULL) {
        return KIRA_DXVK_ERR_INVALID_ARG;
    }
    if (payload == NULL && payload_len > 0U) {
        return KIRA_DXVK_ERR_INVALID_ARG;
    }
    if (payload_len > (size_t)UINT32_MAX) {
        return KIRA_DXVK_ERR_INVALID_ARG;
    }
    if (builder->entry_size < KIRA_DXVK_ENTRY_HEADER_SIZE) {
        return KIRA_DXVK_ERR_INVALID_HEADER;
    }

    size_t needed = (size_t)builder->entry_size;
    if (payload_len > SIZE_MAX - needed) {
        return KIRA_DXVK_ERR_BUFFER_TOO_SMALL;
    }
    needed += payload_len;

    if (builder->len > builder->cap || (builder->cap - builder->len) < needed) {
        return KIRA_DXVK_ERR_BUFFER_TOO_SMALL;
    }

    uint8_t digest[KIRA_DXVK_SHA1_DIGEST_SIZE];
    kira_dxvk_status_t st = kira_dxvk_sha1(payload, payload_len, digest);
    if (st != KIRA_DXVK_OK) {
        return st;
    }

    uint8_t *dst = builder->buf + builder->len;
    memset(dst, 0, (size_t)builder->entry_size);
    dst[0] = stage_mask;
    dst[1] = flags;
    write_u16_le(dst + 2U, 0U);
    write_u32_le(dst + 4U, (uint32_t)payload_len);
    memcpy(dst + 8U, digest, KIRA_DXVK_SHA1_DIGEST_SIZE);

    if (payload_len > 0U) {
        memcpy(dst + builder->entry_size, payload, payload_len);
    }

    builder->len += needed;
    builder->entry_count++;

    if (out_sha1 != NULL) {
        memcpy(out_sha1, digest, KIRA_DXVK_SHA1_DIGEST_SIZE);
    }
    return KIRA_DXVK_OK;
}

/* ========================================================================== */
/* dxvk.conf Helpers                                                          */
/* ========================================================================== */

static bool conf_token_safe(const char *s, size_t len) {
    if (s == NULL || len == 0U) {
        return false;
    }
    for (size_t i = 0U; i < len; ++i) {
        unsigned char c = (unsigned char)s[i];
        if (c < 0x20U || c == 0x7FU || c == '=' || c == '#' || is_shell_metachar(c)) {
            return false;
        }
    }
    return true;
}

static bool parse_uint64_strict(const char *s, uint64_t *out_val) {
    if (s == NULL || *s == '\0' || out_val == NULL) {
        return false;
    }
    if (isspace((unsigned char)*s) || *s == '-' || *s == '+') {
        return false;
    }
    errno = 0;
    char *end = NULL;
    unsigned long long v = strtoull(s, &end, 10);
    if (errno != 0 || end == s || *end != '\0') {
        return false;
    }
    *out_val = (uint64_t)v;
    return true;
}

static bool parse_int32_strict(const char *s, int32_t *out_val) {
    if (s == NULL || *s == '\0' || out_val == NULL) {
        return false;
    }
    if (isspace((unsigned char)*s)) {
        return false;
    }
    errno = 0;
    char *end = NULL;
    long v = strtol(s, &end, 10);
    if (errno != 0 || end == s || *end != '\0') {
        return false;
    }
    if (v < (long)INT32_MIN || v > (long)INT32_MAX) {
        return false;
    }
    *out_val = (int32_t)v;
    return true;
}

static bool equals_ignore_case(const char *a, const char *b) {
    while (*a != '\0' && *b != '\0') {
        if (tolower((unsigned char)*a) != tolower((unsigned char)*b)) {
            return false;
        }
        ++a;
        ++b;
    }
    return *a == '\0' && *b == '\0';
}

static bool parse_bool_strict(const char *s, bool *out_val) {
    if (s == NULL || out_val == NULL) {
        return false;
    }
    if (equals_ignore_case(s, "true") || strcmp(s, "1") == 0) {
        *out_val = true;
        return true;
    }
    if (equals_ignore_case(s, "false") || strcmp(s, "0") == 0) {
        *out_val = false;
        return true;
    }
    return false;
}

static bool parse_tristate_strict(const char *s, kira_dxvk_tristate_t *out_val) {
    if (s == NULL || out_val == NULL) {
        return false;
    }
    if (equals_ignore_case(s, "auto")) {
        *out_val = KIRA_DXVK_TRISTATE_AUTO;
        return true;
    }
    if (equals_ignore_case(s, "true") || strcmp(s, "1") == 0) {
        *out_val = KIRA_DXVK_TRISTATE_TRUE;
        return true;
    }
    if (equals_ignore_case(s, "false") || strcmp(s, "0") == 0) {
        *out_val = KIRA_DXVK_TRISTATE_FALSE;
        return true;
    }
    return false;
}

static bool validate_feature_level(const char *s) {
    if (s == NULL || *s == '\0') {
        return false;
    }
    size_t len = strlen(s);
    if (len >= KIRA_DXVK_FEATURE_LEVEL_MAX || len < 3U) {
        return false;
    }
    const char *underscore = strchr(s, '_');
    if (underscore == NULL || underscore == s || *(underscore + 1) == '\0') {
        return false;
    }
    for (const char *p = s; p < underscore; ++p) {
        if (!isdigit((unsigned char)*p)) {
            return false;
        }
    }
    for (const char *p = underscore + 1; *p != '\0'; ++p) {
        if (!isdigit((unsigned char)*p)) {
            return false;
        }
    }
    return true;
}

static kira_dxvk_status_t apply_typed_field(kira_dxvk_conf_t *conf,
                                            const char *key,
                                            const char *value) {
    if (strcmp(key, "dxgi.maxFrameRate") == 0) {
        int32_t v = 0;
        if (!parse_int32_strict(value, &v) || v < 0) {
            return KIRA_DXVK_ERR_INVALID_VALUE;
        }
        conf->has_max_frame_rate = true;
        conf->max_frame_rate = v;
    } else if (strcmp(key, "dxgi.syncInterval") == 0) {
        int32_t v = 0;
        if (!parse_int32_strict(value, &v) || v < -1) {
            return KIRA_DXVK_ERR_INVALID_VALUE;
        }
        conf->has_sync_interval = true;
        conf->sync_interval = v;
    } else if (strcmp(key, "dxvk.enableAsync") == 0) {
        bool b = false;
        if (!parse_bool_strict(value, &b)) {
            return KIRA_DXVK_ERR_INVALID_VALUE;
        }
        conf->has_enable_async = true;
        conf->enable_async = b;
    } else if (strcmp(key, "d3d11.maxFeatureLevel") == 0) {
        if (!validate_feature_level(value)) {
            return KIRA_DXVK_ERR_INVALID_VALUE;
        }
        conf->has_max_feature_level = true;
        snprintf(conf->max_feature_level, sizeof(conf->max_feature_level), "%s", value);
    } else if (strcmp(key, "dxvk.numCompilerThreads") == 0) {
        int32_t v = 0;
        if (!parse_int32_strict(value, &v) || v < 0) {
            return KIRA_DXVK_ERR_INVALID_VALUE;
        }
        conf->has_num_compiler_threads = true;
        conf->num_compiler_threads = v;
    } else if (strcmp(key, "dxvk.enableGraphicsPipelineLibrary") == 0) {
        kira_dxvk_tristate_t mode = KIRA_DXVK_TRISTATE_AUTO;
        if (!parse_tristate_strict(value, &mode)) {
            return KIRA_DXVK_ERR_INVALID_VALUE;
        }
        conf->has_enable_graphics_pipeline_library = true;
        conf->enable_graphics_pipeline_library = mode;
    } else if (strcmp(key, "dxgi.tearFree") == 0) {
        kira_dxvk_tristate_t mode = KIRA_DXVK_TRISTATE_AUTO;
        if (!parse_tristate_strict(value, &mode)) {
            return KIRA_DXVK_ERR_INVALID_VALUE;
        }
        conf->has_tear_free = true;
        conf->tear_free = mode;
    } else if (strcmp(key, "dxgi.enableHDR") == 0) {
        bool b = false;
        if (!parse_bool_strict(value, &b)) {
            return KIRA_DXVK_ERR_INVALID_VALUE;
        }
        conf->has_enable_hdr = true;
        conf->enable_hdr = b;
    } else if (strcmp(key, "dxvk.maxCacheBytes") == 0 ||
               strcmp(key, "vkd3d.maxCacheBytes") == 0 ||
               strcmp(key, "dxvk.shaderCacheMaxBytes") == 0 ||
               strcmp(key, "vkd3d.shaderCacheMaxBytes") == 0) {
        uint64_t bytes = 0ULL;
        if (!parse_uint64_strict(value, &bytes) ||
            kira_dxvk_validate_cache_budget(bytes) != KIRA_DXVK_OK) {
            return KIRA_DXVK_ERR_INVALID_VALUE;
        }
        conf->has_max_cache_bytes = true;
        conf->max_cache_bytes = bytes;
    }
    return KIRA_DXVK_OK;
}

/* ========================================================================== */
/* dxvk.conf Public API Implementation                                        */
/* ========================================================================== */

void kira_dxvk_conf_init(kira_dxvk_conf_t *conf) {
    if (conf == NULL) {
        return;
    }
    memset(conf, 0, sizeof(*conf));
}

kira_dxvk_status_t kira_dxvk_conf_set(kira_dxvk_conf_t *conf,
                                      const char *key,
                                      const char *value) {
    if (conf == NULL || key == NULL || value == NULL) {
        return KIRA_DXVK_ERR_INVALID_ARG;
    }

    size_t klen = strlen(key);
    size_t vlen = strlen(value);
    if (klen == 0U || klen >= KIRA_DXVK_CONF_KEY_MAX ||
        vlen == 0U || vlen >= KIRA_DXVK_CONF_VAL_MAX) {
        return KIRA_DXVK_ERR_INVALID_ARG;
    }

    if (!conf_token_safe(key, klen)) {
        return KIRA_DXVK_ERR_INVALID_ARG;
    }
    if (!conf_token_safe(value, vlen)) {
        return KIRA_DXVK_ERR_INVALID_VALUE;
    }

    kira_dxvk_status_t st = apply_typed_field(conf, key, value);
    if (st != KIRA_DXVK_OK) {
        return st;
    }

    for (size_t i = 0U; i < conf->entry_count; ++i) {
        if (strcmp(conf->entries[i].key, key) == 0) {
            memcpy(conf->entries[i].value, value, vlen + 1U);
            return KIRA_DXVK_OK;
        }
    }

    if (conf->entry_count >= KIRA_DXVK_CONF_MAX_ENTRIES) {
        return KIRA_DXVK_ERR_TABLE_FULL;
    }

    memcpy(conf->entries[conf->entry_count].key, key, klen + 1U);
    memcpy(conf->entries[conf->entry_count].value, value, vlen + 1U);
    conf->entry_count++;
    return KIRA_DXVK_OK;
}

const char *kira_dxvk_conf_get(const kira_dxvk_conf_t *conf, const char *key) {
    if (conf == NULL || key == NULL || conf->entry_count > KIRA_DXVK_CONF_MAX_ENTRIES) {
        return NULL;
    }
    for (size_t i = 0U; i < conf->entry_count; ++i) {
        if (strcmp(conf->entries[i].key, key) == 0) {
            return conf->entries[i].value;
        }
    }
    return NULL;
}

kira_dxvk_status_t kira_dxvk_conf_parse(const char *text,
                                        size_t text_len,
                                        kira_dxvk_conf_t *out_conf) {
    if (out_conf == NULL) {
        return KIRA_DXVK_ERR_INVALID_ARG;
    }
    if (text == NULL && text_len > 0U) {
        return KIRA_DXVK_ERR_INVALID_ARG;
    }

    kira_dxvk_conf_init(out_conf);
    if (text_len == 0U) {
        return KIRA_DXVK_OK;
    }

    size_t pos = 0U;
    size_t line_no = 0U;

    while (pos < text_len) {
        line_no++;
        size_t line_start = pos;
        while (pos < text_len && text[pos] != '\n') {
            pos++;
        }
        size_t line_end = pos;
        if (pos < text_len && text[pos] == '\n') {
            pos++;
        }
        if (line_end > line_start && text[line_end - 1U] == '\r') {
            line_end--;
        }

        /* Strip '#' comments */
        for (size_t i = line_start; i < line_end; ++i) {
            if (text[i] == '#') {
                line_end = i;
                break;
            }
        }

        /* Trim leading and trailing whitespace */
        while (line_start < line_end && isspace((unsigned char)text[line_start])) {
            line_start++;
        }
        while (line_end > line_start && isspace((unsigned char)text[line_end - 1U])) {
            line_end--;
        }

        if (line_start == line_end) {
            continue; /* Blank or comment-only line */
        }

        /* Find '=' separator */
        size_t eq_pos = line_end;
        for (size_t i = line_start; i < line_end; ++i) {
            if (text[i] == '=') {
                eq_pos = i;
                break;
            }
        }
        if (eq_pos == line_end) {
            out_conf->error_line = line_no;
            return KIRA_DXVK_ERR_PARSE;
        }

        /* Trim key */
        size_t k_start = line_start;
        size_t k_end = eq_pos;
        while (k_end > k_start && isspace((unsigned char)text[k_end - 1U])) {
            k_end--;
        }

        /* Trim value */
        size_t v_start = eq_pos + 1U;
        size_t v_end = line_end;
        while (v_start < v_end && isspace((unsigned char)text[v_start])) {
            v_start++;
        }
        while (v_end > v_start && isspace((unsigned char)text[v_end - 1U])) {
            v_end--;
        }

        size_t klen = k_end - k_start;
        size_t vlen = v_end - v_start;
        if (klen == 0U || vlen == 0U ||
            klen >= KIRA_DXVK_CONF_KEY_MAX ||
            vlen >= KIRA_DXVK_CONF_VAL_MAX) {
            out_conf->error_line = line_no;
            return KIRA_DXVK_ERR_PARSE;
        }

        char key_buf[KIRA_DXVK_CONF_KEY_MAX];
        char val_buf[KIRA_DXVK_CONF_VAL_MAX];
        memcpy(key_buf, text + k_start, klen);
        key_buf[klen] = '\0';
        memcpy(val_buf, text + v_start, vlen);
        val_buf[vlen] = '\0';

        kira_dxvk_status_t st = kira_dxvk_conf_set(out_conf, key_buf, val_buf);
        if (st != KIRA_DXVK_OK) {
            out_conf->error_line = line_no;
            return st;
        }
    }

    return KIRA_DXVK_OK;
}

kira_dxvk_status_t kira_dxvk_conf_merge(const kira_dxvk_conf_t *base,
                                        const kira_dxvk_conf_t *override_profile,
                                        kira_dxvk_conf_t *out_merged) {
    if (base == NULL || override_profile == NULL || out_merged == NULL ||
        base->entry_count > KIRA_DXVK_CONF_MAX_ENTRIES ||
        override_profile->entry_count > KIRA_DXVK_CONF_MAX_ENTRIES) {
        return KIRA_DXVK_ERR_INVALID_ARG;
    }

    kira_dxvk_conf_t merged;
    kira_dxvk_conf_init(&merged);

    for (size_t i = 0U; i < base->entry_count; ++i) {
        kira_dxvk_status_t st = kira_dxvk_conf_set(&merged,
                                                   base->entries[i].key,
                                                   base->entries[i].value);
        if (st != KIRA_DXVK_OK) {
            return st;
        }
    }

    for (size_t i = 0U; i < override_profile->entry_count; ++i) {
        kira_dxvk_status_t st = kira_dxvk_conf_set(&merged,
                                                   override_profile->entries[i].key,
                                                   override_profile->entries[i].value);
        if (st != KIRA_DXVK_OK) {
            return st;
        }
    }

    *out_merged = merged;
    return KIRA_DXVK_OK;
}

kira_dxvk_status_t kira_dxvk_conf_serialize(const kira_dxvk_conf_t *conf,
                                            char *out_buf,
                                            size_t out_cap,
                                            size_t *out_len) {
    if (conf == NULL || out_buf == NULL || out_cap == 0U ||
        conf->entry_count > KIRA_DXVK_CONF_MAX_ENTRIES) {
        return KIRA_DXVK_ERR_INVALID_ARG;
    }

    size_t pos = 0U;
    out_buf[0] = '\0';

    for (size_t i = 0U; i < conf->entry_count; ++i) {
        size_t klen = strlen(conf->entries[i].key);
        size_t vlen = strlen(conf->entries[i].value);
        if (!conf_token_safe(conf->entries[i].key, klen) ||
            !conf_token_safe(conf->entries[i].value, vlen)) {
            return KIRA_DXVK_ERR_INVALID_VALUE;
        }
        /* "key = value\n" -> klen + 3 + vlen + 1 */
        size_t line_len = klen + 3U + vlen + 1U;
        if (line_len >= (out_cap - pos)) {
            return KIRA_DXVK_ERR_BUFFER_TOO_SMALL;
        }

        int n = snprintf(out_buf + pos, out_cap - pos, "%s = %s\n",
                         conf->entries[i].key, conf->entries[i].value);
        if (n < 0 || (size_t)n != line_len) {
            return KIRA_DXVK_ERR_BUFFER_TOO_SMALL;
        }
        pos += (size_t)n;
    }

    if (out_len != NULL) {
        *out_len = pos;
    }
    return KIRA_DXVK_OK;
}

/* ========================================================================== */
/* Linux 6.12+ Gaming Sync Mode & Shader-Cache Hardening (RFC-W25-T3)         */
/* ========================================================================== */

kira_dxvk_sync_mode_t kira_dxvk_detect_sync_mode(bool has_ntsync_dev,
                                                 bool has_futex_waitv,
                                                 uint32_t nofile_limit) {
    if (has_ntsync_dev) {
        return KIRA_DXVK_SYNC_NTSYNC;
    }
    if (has_futex_waitv) {
        return KIRA_DXVK_SYNC_FSYNC;
    }
    if (nofile_limit >= KIRA_DXVK_ESYNC_MIN_NOFILE) {
        return KIRA_DXVK_SYNC_ESYNC;
    }
    return KIRA_DXVK_SYNC_NONE;
}

int kira_dxvk_validate_cache_dir(const char *dir) {
    if (dir == NULL || dir[0] == '\0') {
        return -1;
    }
    if (dir[0] != '/') {
        return -1;
    }
    if (kira_dxvk_validate_env_str(dir) != KIRA_DXVK_OK) {
        return -1;
    }
    if (strstr(dir, "..") != NULL) {
        return -1;
    }

    const char *p = dir;
    while (*p == '/') {
        ++p;
    }
    if (strncmp(p, "tmp", 3U) == 0 && (p[3] == '\0' || p[3] == '/')) {
        return -1;
    }
    return 0;
}

const char *kira_dxvk_sync_mode_name(kira_dxvk_sync_mode_t m) {
    switch (m) {
        case KIRA_DXVK_SYNC_NONE:   return "none";
        case KIRA_DXVK_SYNC_ESYNC:  return "esync";
        case KIRA_DXVK_SYNC_FSYNC:  return "fsync";
        case KIRA_DXVK_SYNC_NTSYNC: return "ntsync";
        default:                    return "unknown";
    }
}

const char *kira_dxvk_status_str(kira_dxvk_status_t status) {
    switch (status) {
        case KIRA_DXVK_OK:                   return "OK";
        case KIRA_DXVK_ERR_INVALID_ARG:      return "INVALID_ARG";
        case KIRA_DXVK_ERR_TRUNCATED:        return "TRUNCATED";
        case KIRA_DXVK_ERR_BAD_MAGIC:        return "BAD_MAGIC";
        case KIRA_DXVK_ERR_INVALID_HEADER:   return "INVALID_HEADER";
        case KIRA_DXVK_ERR_HASH_MISMATCH:    return "HASH_MISMATCH";
        case KIRA_DXVK_ERR_BUFFER_TOO_SMALL: return "BUFFER_TOO_SMALL";
        case KIRA_DXVK_ERR_PARSE:            return "PARSE_ERROR";
        case KIRA_DXVK_ERR_TABLE_FULL:       return "TABLE_FULL";
        case KIRA_DXVK_ERR_INVALID_VALUE:    return "INVALID_VALUE";
        case KIRA_DXVK_ERR_IO:               return "IO_ERROR";
        default:                             return "UNKNOWN";
    }
}
