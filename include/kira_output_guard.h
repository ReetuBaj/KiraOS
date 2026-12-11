/*
 * KiraOS v0.1.0-alpha — Output Guard (RFC-W23-T4 D8, RFC-W29-T4 A8)
 *
 * Clean-room C11 output guard enforcing a 4 KiB per-page cap with cursor
 * pagination, mandatory TAINT_EXT tagging, iterative JSON nesting depth<=8
 * validation, static redacted error strings, and zero-heap ANSI/OSC/BiDi
 * adversarial output sanitization.
 */

#ifndef KIRA_OUTPUT_GUARD_H
#define KIRA_OUTPUT_GUARD_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define KIRA_OUTGUARD_MAX_BYTES 4096U
#define KIRA_OUTGUARD_MAX_DEPTH 8U

typedef enum {
    KIRA_OG_OK        =  0,
    KIRA_OG_TRUNCATED =  1,
    KIRA_OG_ERR_DEPTH = -1,
    KIRA_OG_ERR_INVAL = -2
} kira_og_status_t;

typedef struct {
    size_t           written;
    size_t           total_len;
    size_t           next_cursor;
    uint8_t          truncated;
    uint8_t          taint_ext;
    kira_og_status_t status;
} kira_og_result_t;

/*
 * Iterative (zero-recursion) JSON bracket/brace depth scanner.
 * Ignores '{', '}', '[', ']' inside double-quoted strings, properly handling
 * backslash escape sequences (e.g. '\"', '\\').
 * Returns 0 if nesting depth stays <= max_depth, or -1 if exceeded or json is NULL.
 */
int kira_outguard_check_json_depth(const char *json, size_t len, uint32_t max_depth);

/*
 * Copies a paginated slice of src[cursor..src_len) into dst (capacity dst_cap),
 * enforcing KIRA_OUTGUARD_MAX_BYTES and NUL-terminating dst.
 * Always marks res->taint_ext = 1 when res != NULL. Sets res->truncated = 1 and
 * res->next_cursor = cursor + written when src_len > cursor + limit.
 */
kira_og_status_t kira_outguard_cap(const char *src, size_t src_len, size_t cursor,
                                   char *dst, size_t dst_cap, kira_og_result_t *res);

/*
 * Returns a static redacted status string with zero raw path or secret leakage:
 * "OK", "TRUNCATED", "ERR_DEPTH_EXCEEDED", or "ERR_INVALID".
 */
const char *kira_outguard_redact_err(kira_og_status_t st);

/*
 * Zero-heap sanitizer stripping adversarial ANSI CSI (\x1b[...), ANSI OSC
 * (\x1b]... terminated by BEL, ESC \, 0x9C, or EOF), and UTF-8 Unicode BiDi
 * override/isolate sequences (E2 80 AA..AE, E2 81 A6..A9) while preserving
 * normal UTF-8 text (including Devanagari and punctuation).
 * NUL-terminates out. If out_stripped != NULL, stores the number of stripped
 * sequences. Returns 0 on full fit, 1 if sanitized output was truncated to
 * out_cap - 1, or -1 on invalid arguments.
 */
int kira_output_guard_sanitize_bidi_and_ansi(const char *in, size_t in_len,
                                             char *out, size_t out_cap,
                                             uint32_t *out_stripped);

/*
 * Built-in RFC-W29-T4 zero-heap self-test verifying ANSI CSI, OSC, and UTF-8
 * BiDi stripping alongside clean passthrough of normal UTF-8 (including Hindi
 * Devanagari). Returns 0 on success, -1 on failure.
 */
int kira_output_guard_w29_selftest(void);

#ifdef __cplusplus
}
#endif

#endif /* KIRA_OUTPUT_GUARD_H */
