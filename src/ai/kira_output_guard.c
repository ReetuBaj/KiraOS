/*
 * KiraOS v0.1.0-alpha — Output Guard Implementation (RFC-W23-T4 D8, RFC-W29-T4 A8)
 *
 * Clean-room C11 implementation (zero heap):
 *  - Iterative JSON bracket/brace depth scanner (zero recursion)
 *  - 4 KiB output cap with cursor pagination and TAINT_EXT=1 marking
 *  - Static redacted error strings
 *  - Adversarial ANSI CSI / OSC / UTF-8 BiDi sanitizer and W29 self-test
 */

#include "kira_output_guard.h"

#include <string.h>

int kira_outguard_check_json_depth(const char *json, size_t len, uint32_t max_depth) {
    if (json == NULL) {
        return -1;
    }

    int in_string = 0;
    int escaped = 0;
    uint32_t depth = 0U;

    for (size_t i = 0U; i < len; i++) {
        unsigned char c = (unsigned char)json[i];

        if (in_string) {
            if (escaped) {
                escaped = 0;
            } else if (c == (unsigned char)'\\') {
                escaped = 1;
            } else if (c == (unsigned char)'"') {
                in_string = 0;
            }
            continue;
        }

        if (c == (unsigned char)'"') {
            in_string = 1;
            continue;
        }

        if (c == (unsigned char)'{' || c == (unsigned char)'[') {
            if (depth >= max_depth) {
                return -1;
            }
            depth++;
        } else if (c == (unsigned char)'}' || c == (unsigned char)']') {
            if (depth > 0U) {
                depth--;
            }
        }
    }

    return 0;
}

kira_og_status_t kira_outguard_cap(const char *src, size_t src_len, size_t cursor,
                                   char *dst, size_t dst_cap, kira_og_result_t *res) {
    if (res != NULL) {
        res->written = 0U;
        res->total_len = src_len;
        res->next_cursor = 0U;
        res->truncated = 0U;
        res->taint_ext = 1U;
        res->status = KIRA_OG_ERR_INVAL;
    }

    if (dst == NULL || dst_cap == 0U) {
        return KIRA_OG_ERR_INVAL;
    }

    dst[0] = '\0';

    if ((src == NULL && src_len > 0U) || cursor > src_len) {
        return KIRA_OG_ERR_INVAL;
    }

    size_t avail = dst_cap - 1U;
    size_t limit = (avail < (size_t)KIRA_OUTGUARD_MAX_BYTES)
                       ? avail
                       : (size_t)KIRA_OUTGUARD_MAX_BYTES;
    size_t rem = src_len - cursor;
    size_t to_copy;
    uint8_t truncated;
    kira_og_status_t status;

    if (rem > limit) {
        to_copy = limit;
        truncated = 1U;
        status = KIRA_OG_TRUNCATED;
    } else {
        to_copy = rem;
        truncated = 0U;
        status = KIRA_OG_OK;
    }

    if (to_copy > 0U) {
        memcpy(dst, src + cursor, to_copy);
    }
    dst[to_copy] = '\0';

    if (res != NULL) {
        res->written = to_copy;
        res->total_len = src_len;
        res->next_cursor = truncated ? (cursor + to_copy) : 0U;
        res->truncated = truncated;
        res->taint_ext = 1U;
        res->status = status;
    }

    return status;
}

const char *kira_outguard_redact_err(kira_og_status_t st) {
    switch (st) {
        case KIRA_OG_OK:
            return "OK";
        case KIRA_OG_TRUNCATED:
            return "TRUNCATED";
        case KIRA_OG_ERR_DEPTH:
            return "ERR_DEPTH_EXCEEDED";
        case KIRA_OG_ERR_INVAL:
        default:
            return "ERR_INVALID";
    }
}

int kira_output_guard_sanitize_bidi_and_ansi(const char *in, size_t in_len,
                                             char *out, size_t out_cap,
                                             uint32_t *out_stripped) {
    if (out_stripped != NULL) {
        *out_stripped = 0U;
    }

    if (out == NULL || out_cap == 0U) {
        return -1;
    }

    out[0] = '\0';

    if (in == NULL && in_len > 0U) {
        return -1;
    }

    size_t max_write = out_cap - 1U;
    size_t written = 0U;
    uint32_t stripped = 0U;
    int truncated = 0;

    for (size_t i = 0U; i < in_len; ) {
        unsigned char b = (unsigned char)in[i];

        /* ANSI CSI (\x1b[...) and OSC (\x1b]...) */
        if (b == 0x1BU && (i + 1U) < in_len) {
            unsigned char next = (unsigned char)in[i + 1U];

            if (next == (unsigned char)'[') {
                /* CSI: ESC [ [param/intermediate 0x20..0x3F]* [final 0x40..0x7E] */
                i += 2U;
                while (i < in_len) {
                    unsigned char c = (unsigned char)in[i];
                    if (c >= 0x20U && c <= 0x3FU) {
                        i++;
                    } else {
                        if (c >= 0x40U && c <= 0x7EU) {
                            i++;
                        }
                        break;
                    }
                }
                stripped++;
                continue;
            }

            if (next == (unsigned char)']') {
                /* OSC: ESC ] ... terminated by BEL (0x07), ST (ESC \), 0x9C, or EOF */
                i += 2U;
                while (i < in_len) {
                    unsigned char c = (unsigned char)in[i];
                    if (c == 0x07U || c == 0x9CU) {
                        i++;
                        break;
                    }
                    if (c == 0x1BU && (i + 1U) < in_len &&
                        (unsigned char)in[i + 1U] == (unsigned char)'\\') {
                        i += 2U;
                        break;
                    }
                    i++;
                }
                stripped++;
                continue;
            }
        }

        /* UTF-8 Unicode BiDi override/isolate bytes:
         *  - E2 80 AA..AE (U+202A..U+202E: LRE, RLE, PDF, LRO, RLO)
         *  - E2 81 A6..A9 (U+2066..U+2069: LRI, RLI, FSI, PDI)
         */
        if (b == 0xE2U && (i + 2U) < in_len) {
            unsigned char b1 = (unsigned char)in[i + 1U];
            unsigned char b2 = (unsigned char)in[i + 2U];

            if ((b1 == 0x80U && b2 >= 0xAAU && b2 <= 0xAEU) ||
                (b1 == 0x81U && b2 >= 0xA6U && b2 <= 0xA9U)) {
                i += 3U;
                stripped++;
                continue;
            }
        }

        if (written < max_write) {
            out[written++] = (char)b;
        } else {
            truncated = 1;
        }
        i++;
    }

    out[written] = '\0';

    if (out_stripped != NULL) {
        *out_stripped = stripped;
    }

    return truncated ? 1 : 0;
}

int kira_output_guard_w29_selftest(void) {
    char out[256];
    uint32_t stripped = 0U;

    /* 1. ANSI CSI sequence stripping */
    const char csi_in[] = "\x1b[31;1mDanger\x1b[0m\x1b[2J ok";
    if (kira_output_guard_sanitize_bidi_and_ansi(csi_in, sizeof(csi_in) - 1U,
                                                 out, sizeof(out), &stripped) != 0 ||
        stripped != 3U || strcmp(out, "Danger ok") != 0) {
        return -1;
    }

    /* 2. ANSI OSC stripping (BEL and ST terminators) */
    const char osc_in[] =
        "\x1b]0;SpoofTitle\x07hello \x1b]8;;https://evil.example\x1b\\world\x1b]8;;\x1b\\";
    if (kira_output_guard_sanitize_bidi_and_ansi(osc_in, sizeof(osc_in) - 1U,
                                                 out, sizeof(out), &stripped) != 0 ||
        stripped != 3U || strcmp(out, "hello world") != 0) {
        return -1;
    }

    /* 3. UTF-8 BiDi override/isolate stripping */
    const char bidi_in[] =
        "safe\xE2\x80\xAE" "evil\xE2\x80\xAC\xE2\x81\xA6" "iso\xE2\x81\xA9";
    if (kira_output_guard_sanitize_bidi_and_ansi(bidi_in, sizeof(bidi_in) - 1U,
                                                 out, sizeof(out), &stripped) != 0 ||
        stripped != 4U || strcmp(out, "safeeviliso") != 0) {
        return -1;
    }

    /* 4. Clean passthrough of normal UTF-8 including Hindi Devanagari ("नमस्ते") */
    const char hindi_in[] =
        "KiraOS \xE0\xA4\xA8\xE0\xA4\xAE\xE0\xA4\xB8\xE0\xA5\x8D\xE0\xA4\xA4\xE0\xA5\x87 "
        "\xE2\x80\x94 ready";
    if (kira_output_guard_sanitize_bidi_and_ansi(hindi_in, sizeof(hindi_in) - 1U,
                                                 out, sizeof(out), &stripped) != 0 ||
        stripped != 0U || strcmp(out, hindi_in) != 0) {
        return -1;
    }

    /* 5. Combined adversarial payload with Hindi Devanagari preserved */
    const char combo_in[] =
        "\x1b[32m\xE2\x80\xAE\x1b]52;c;c2VjcmV0\x07"
        "\xE0\xA4\xA8\xE0\xA4\xAE\xE0\xA4\xB8\xE0\xA5\x8D\xE0\xA4\xA4\xE0\xA5\x87"
        "\xE2\x81\xA7\x1b[0m";
    const char combo_exp[] =
        "\xE0\xA4\xA8\xE0\xA4\xAE\xE0\xA4\xB8\xE0\xA5\x8D\xE0\xA4\xA4\xE0\xA5\x87";
    if (kira_output_guard_sanitize_bidi_and_ansi(combo_in, sizeof(combo_in) - 1U,
                                                 out, sizeof(out), &stripped) != 0 ||
        stripped != 5U || strcmp(out, combo_exp) != 0) {
        return -1;
    }

    /* 6. Invalid argument guard */
    if (kira_output_guard_sanitize_bidi_and_ansi("x", 1U, NULL, 16U, &stripped) != -1 ||
        kira_output_guard_sanitize_bidi_and_ansi("x", 1U, out, 0U, &stripped) != -1) {
        return -1;
    }

    return 0;
}
