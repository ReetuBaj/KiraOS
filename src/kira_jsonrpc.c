/*
 * KiraOS v1.3.0 JSON-RPC 2.0 & KiraMCP v2 Wire Codec
 * Pure C11, 100% self-contained, zero external libraries.
 */

#include "kira_jsonrpc.h"

#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>

/* ------------------------------------------------------------------------- */
/* Internal Bounded String Builder                                           */
/* ------------------------------------------------------------------------- */

typedef struct {
    char  *buf;
    size_t cap;
    size_t len;
    bool   overflow;
} sb_t;

static void sb_init(sb_t *sb, char *buf, size_t cap) {
    sb->buf = buf;
    sb->cap = cap;
    sb->len = 0;
    sb->overflow = (buf == NULL || cap == 0);
    if (!sb->overflow) {
        sb->buf[0] = '\0';
    }
}

static void sb_putc(sb_t *sb, char c) {
    if (sb->overflow) return;
    if (sb->len + 1 >= sb->cap) {
        sb->overflow = true;
        return;
    }
    sb->buf[sb->len++] = c;
    sb->buf[sb->len] = '\0';
}

static void sb_append_mem(sb_t *sb, const char *s, size_t n) {
    if (sb->overflow || n == 0) return;
    if (n >= sb->cap - sb->len) {
        sb->overflow = true;
        return;
    }
    memcpy(sb->buf + sb->len, s, n);
    sb->len += n;
    sb->buf[sb->len] = '\0';
}

static void sb_append_str(sb_t *sb, const char *s) {
    if (!s) return;
    sb_append_mem(sb, s, strlen(s));
}

static void sb_append_i64(sb_t *sb, int64_t val) {
    char tmp[32];
    int n = snprintf(tmp, sizeof(tmp), "%lld", (long long)val);
    if (n < 0 || (size_t)n >= sizeof(tmp)) {
        sb->overflow = true;
        return;
    }
    sb_append_mem(sb, tmp, (size_t)n);
}

static void sb_append_json_string(sb_t *sb, const char *s) {
    sb_putc(sb, '"');
    if (sb->overflow) return;
    size_t rem = sb->cap - sb->len;
    size_t esc_len = 0;
    int rc = kira_json_escape_str(s ? s : "", sb->buf + sb->len, rem, &esc_len);
    if (rc != KIRA_RPC_OK) {
        sb->overflow = true;
        return;
    }
    sb->len += esc_len;
    sb_putc(sb, '"');
}

/* ------------------------------------------------------------------------- */
/* Internal ASCII / Hex / UTF-8 Helpers                                      */
/* ------------------------------------------------------------------------- */

static bool is_json_ws(char c) {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

static char ascii_tolower(char c) {
    if (c >= 'A' && c <= 'Z') return (char)(c - 'A' + 'a');
    return c;
}

static bool ascii_ieq_n(const char *a, const char *b, size_t n) {
    for (size_t i = 0; i < n; i++) {
        if (ascii_tolower(a[i]) != ascii_tolower(b[i])) return false;
    }
    return true;
}

static int hex_val(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return 10 + (c - 'a');
    if (c >= 'A' && c <= 'F') return 10 + (c - 'A');
    return -1;
}

static bool parse_hex4(const char *p, uint32_t *out) {
    uint32_t v = 0;
    for (int i = 0; i < 4; i++) {
        int d = hex_val(p[i]);
        if (d < 0) return false;
        v = (v << 4) | (uint32_t)d;
    }
    *out = v;
    return true;
}

static int append_utf8(sb_t *sb, uint32_t cp) {
    if (cp == 0 || cp > 0x10FFFFU) {
        return KIRA_RPC_STATUS_ESCAPE;
    }
    if (cp >= 0xD800U && cp <= 0xDFFFU) {
        return KIRA_RPC_STATUS_ESCAPE;
    }
    if (cp <= 0x7FU) {
        sb_putc(sb, (char)cp);
    } else if (cp <= 0x7FFU) {
        sb_putc(sb, (char)(0xC0U | (cp >> 6)));
        sb_putc(sb, (char)(0x80U | (cp & 0x3FU)));
    } else if (cp <= 0xFFFFU) {
        sb_putc(sb, (char)(0xE0U | (cp >> 12)));
        sb_putc(sb, (char)(0x80U | ((cp >> 6) & 0x3FU)));
        sb_putc(sb, (char)(0x80U | (cp & 0x3FU)));
    } else {
        sb_putc(sb, (char)(0xF0U | (cp >> 18)));
        sb_putc(sb, (char)(0x80U | ((cp >> 12) & 0x3FU)));
        sb_putc(sb, (char)(0x80U | ((cp >> 6) & 0x3FU)));
        sb_putc(sb, (char)(0x80U | (cp & 0x3FU)));
    }
    return sb->overflow ? KIRA_RPC_STATUS_OVERFLOW : KIRA_RPC_OK;
}

/* ------------------------------------------------------------------------- */
/* ID Construction Helpers                                                   */
/* ------------------------------------------------------------------------- */

kira_rpc_id_t kira_rpc_id_none(void) {
    kira_rpc_id_t id;
    memset(&id, 0, sizeof(id));
    id.type = KIRA_RPC_ID_NONE;
    return id;
}

kira_rpc_id_t kira_rpc_id_null(void) {
    kira_rpc_id_t id;
    memset(&id, 0, sizeof(id));
    id.type = KIRA_RPC_ID_NULL;
    return id;
}

kira_rpc_id_t kira_rpc_id_int(int64_t value) {
    kira_rpc_id_t id;
    memset(&id, 0, sizeof(id));
    id.type = KIRA_RPC_ID_INT;
    id.num = value;
    return id;
}

kira_rpc_id_t kira_rpc_id_str(const char *value) {
    kira_rpc_id_t id;
    memset(&id, 0, sizeof(id));
    if (!value) {
        id.type = KIRA_RPC_ID_NULL;
        return id;
    }
    id.type = KIRA_RPC_ID_STRING;
    size_t n = strlen(value);
    if (n >= sizeof(id.str)) {
        n = sizeof(id.str) - 1;
    }
    memcpy(id.str, value, n);
    id.str[n] = '\0';
    return id;
}

bool kira_rpc_id_equals(const kira_rpc_id_t *a, const kira_rpc_id_t *b) {
    if (!a || !b) return false;
    if (a->type != b->type) return false;
    switch (a->type) {
        case KIRA_RPC_ID_NONE:
        case KIRA_RPC_ID_NULL:
            return true;
        case KIRA_RPC_ID_INT:
            return a->num == b->num;
        case KIRA_RPC_ID_STRING:
            return strcmp(a->str, b->str) == 0;
        default:
            return false;
    }
}

/* ------------------------------------------------------------------------- */
/* RFC 8259 JSON String Escaping & Unescaping                                */
/* ------------------------------------------------------------------------- */

int kira_json_escape_str(const char *src, char *dst, size_t dst_cap,
                         size_t *out_len) {
    if (!src || !dst || dst_cap == 0) {
        return KIRA_RPC_STATUS_ARGS;
    }

    static const char hex_digits[] = "0123456789abcdef";
    sb_t sb;
    sb_init(&sb, dst, dst_cap);

    for (const unsigned char *p = (const unsigned char *)src; *p != '\0'; p++) {
        unsigned char c = *p;
        switch (c) {
            case '"':  sb_append_mem(&sb, "\\\"", 2); break;
            case '\\': sb_append_mem(&sb, "\\\\", 2); break;
            case '\b': sb_append_mem(&sb, "\\b", 2);  break;
            case '\f': sb_append_mem(&sb, "\\f", 2);  break;
            case '\n': sb_append_mem(&sb, "\\n", 2);  break;
            case '\r': sb_append_mem(&sb, "\\r", 2);  break;
            case '\t': sb_append_mem(&sb, "\\t", 2);  break;
            default:
                if (c < 0x20U) {
                    char esc[6];
                    esc[0] = '\\';
                    esc[1] = 'u';
                    esc[2] = '0';
                    esc[3] = '0';
                    esc[4] = hex_digits[(c >> 4) & 0x0FU];
                    esc[5] = hex_digits[c & 0x0FU];
                    sb_append_mem(&sb, esc, 6);
                } else {
                    sb_putc(&sb, (char)c);
                }
                break;
        }
        if (sb.overflow) {
            return KIRA_RPC_STATUS_OVERFLOW;
        }
    }

    if (out_len) *out_len = sb.len;
    return KIRA_RPC_OK;
}

int kira_json_unescape_str(const char *src, size_t src_len, char *dst,
                           size_t dst_cap, size_t *out_len) {
    if (!src || !dst || dst_cap == 0) {
        return KIRA_RPC_STATUS_ARGS;
    }

    sb_t sb;
    sb_init(&sb, dst, dst_cap);

    size_t i = 0;
    while (i < src_len) {
        unsigned char c = (unsigned char)src[i];
        if (c < 0x20U || c == '"') {
            return KIRA_RPC_STATUS_ESCAPE;
        }
        if (c != '\\') {
            sb_putc(&sb, (char)c);
            i++;
        } else {
            i++;
            if (i >= src_len) {
                return KIRA_RPC_STATUS_ESCAPE;
            }
            char esc = src[i++];
            switch (esc) {
                case '"':  sb_putc(&sb, '"');  break;
                case '\\': sb_putc(&sb, '\\'); break;
                case '/':  sb_putc(&sb, '/');  break;
                case 'b':  sb_putc(&sb, '\b'); break;
                case 'f':  sb_putc(&sb, '\f'); break;
                case 'n':  sb_putc(&sb, '\n'); break;
                case 'r':  sb_putc(&sb, '\r'); break;
                case 't':  sb_putc(&sb, '\t'); break;
                case 'u': {
                    if (src_len - i < 4) {
                        return KIRA_RPC_STATUS_ESCAPE;
                    }
                    uint32_t cp = 0;
                    if (!parse_hex4(src + i, &cp)) {
                        return KIRA_RPC_STATUS_ESCAPE;
                    }
                    i += 4;
                    if (cp >= 0xD800U && cp <= 0xDBFFU) {
                        /* High surrogate: must be followed by \uXXXX low surrogate */
                        if (src_len - i < 6 || src[i] != '\\' || src[i + 1] != 'u') {
                            return KIRA_RPC_STATUS_ESCAPE;
                        }
                        uint32_t lo = 0;
                        if (!parse_hex4(src + i + 2, &lo)) {
                            return KIRA_RPC_STATUS_ESCAPE;
                        }
                        if (lo < 0xDC00U || lo > 0xDFFFU) {
                            return KIRA_RPC_STATUS_ESCAPE;
                        }
                        i += 6;
                        cp = 0x10000U + (((cp - 0xD800U) << 10) | (lo - 0xDC00U));
                    } else if (cp >= 0xDC00U && cp <= 0xDFFFU) {
                        /* Lone low surrogate is invalid */
                        return KIRA_RPC_STATUS_ESCAPE;
                    }
                    int rc = append_utf8(&sb, cp);
                    if (rc != KIRA_RPC_OK) {
                        return rc;
                    }
                    break;
                }
                default:
                    return KIRA_RPC_STATUS_ESCAPE;
            }
        }
        if (sb.overflow) {
            return KIRA_RPC_STATUS_OVERFLOW;
        }
    }

    if (out_len) *out_len = sb.len;
    return KIRA_RPC_OK;
}

/* ------------------------------------------------------------------------- */
/* Recursive-Descent RFC 8259 JSON Scanner / Validator                       */
/* ------------------------------------------------------------------------- */

typedef struct {
    const char *src;
    size_t      len;
    size_t      pos;
} jcur_t;

static void jcur_skip_ws(jcur_t *cur) {
    while (cur->pos < cur->len && is_json_ws(cur->src[cur->pos])) {
        cur->pos++;
    }
}

static int jcur_skip_value(jcur_t *cur, unsigned depth);

/*
 * Scans a JSON string token starting at '"'.
 * If body_start/body_len are non-NULL, sets them to the raw inner span
 * (excluding the surrounding quotes).
 */
static size_t utf8_valid_seq_len(const unsigned char *s, size_t rem) {
    if (rem == 0) return 0;
    unsigned char c = s[0];
    if (c < 0x80U) {
        return 1;
    }
    if (c >= 0xC2U && c <= 0xDFU) {
        if (rem < 2 || (s[1] & 0xC0U) != 0x80U) return 0;
        return 2;
    }
    if (c >= 0xE0U && c <= 0xEFU) {
        if (rem < 3 || (s[1] & 0xC0U) != 0x80U || (s[2] & 0xC0U) != 0x80U) {
            return 0;
        }
        if (c == 0xE0U && s[1] < 0xA0U) return 0;
        if (c == 0xEDU && s[1] >= 0xA0U) return 0;
        return 3;
    }
    if (c >= 0xF0U && c <= 0xF4U) {
        if (rem < 4 || (s[1] & 0xC0U) != 0x80U ||
            (s[2] & 0xC0U) != 0x80U || (s[3] & 0xC0U) != 0x80U) {
            return 0;
        }
        if (c == 0xF0U && s[1] < 0x90U) return 0;
        if (c == 0xF4U && s[1] >= 0x90U) return 0;
        return 4;
    }
    return 0;
}

static int jcur_scan_string(jcur_t *cur, const char **body_start,
                            size_t *body_len) {
    if (cur->pos >= cur->len || cur->src[cur->pos] != '"') {
        return KIRA_RPC_STATUS_SYNTAX;
    }
    cur->pos++; /* consume opening '"' */
    size_t start = cur->pos;

    while (cur->pos < cur->len) {
        unsigned char c = (unsigned char)cur->src[cur->pos];
        if (c == '"') {
            size_t end = cur->pos;
            cur->pos++; /* consume closing '"' */
            if (body_start) *body_start = cur->src + start;
            if (body_len)   *body_len = end - start;
            return KIRA_RPC_OK;
        }
        if (c < 0x20U) {
            return KIRA_RPC_STATUS_SYNTAX;
        }
        if (c == '\\') {
            cur->pos++;
            if (cur->pos >= cur->len) {
                return KIRA_RPC_STATUS_SYNTAX;
            }
            char esc = cur->src[cur->pos++];
            switch (esc) {
                case '"': case '\\': case '/':
                case 'b': case 'f':  case 'n':
                case 'r': case 't':
                    break;
                case 'u': {
                    if (cur->len - cur->pos < 4) {
                        return KIRA_RPC_STATUS_SYNTAX;
                    }
                    uint32_t cp = 0;
                    if (!parse_hex4(cur->src + cur->pos, &cp)) {
                        return KIRA_RPC_STATUS_SYNTAX;
                    }
                    cur->pos += 4;
                    if (cp == 0U) {
                        return KIRA_RPC_STATUS_SYNTAX;
                    }
                    if (cp >= 0xD800U && cp <= 0xDBFFU) {
                        /* High surrogate must be followed by \uDC00-\uDFFF */
                        if (cur->len - cur->pos < 6 ||
                            cur->src[cur->pos] != '\\' ||
                            cur->src[cur->pos + 1] != 'u') {
                            return KIRA_RPC_STATUS_SYNTAX;
                        }
                        uint32_t lo = 0;
                        if (!parse_hex4(cur->src + cur->pos + 2, &lo) ||
                            lo < 0xDC00U || lo > 0xDFFFU) {
                            return KIRA_RPC_STATUS_SYNTAX;
                        }
                        cur->pos += 6;
                    } else if (cp >= 0xDC00U && cp <= 0xDFFFU) {
                        /* Lone low surrogate is invalid */
                        return KIRA_RPC_STATUS_SYNTAX;
                    }
                    break;
                }
                default:
                    return KIRA_RPC_STATUS_SYNTAX;
            }
        } else {
            size_t step = utf8_valid_seq_len(
                (const unsigned char *)(cur->src + cur->pos),
                cur->len - cur->pos);
            if (step == 0) {
                return KIRA_RPC_STATUS_SYNTAX;
            }
            cur->pos += step;
        }
    }

    return KIRA_RPC_STATUS_SYNTAX; /* unterminated string */
}

static int jcur_scan_number(jcur_t *cur, bool *is_integer) {
    bool integer = true;
    if (cur->pos >= cur->len) return KIRA_RPC_STATUS_SYNTAX;

    if (cur->src[cur->pos] == '-') {
        cur->pos++;
        if (cur->pos >= cur->len) return KIRA_RPC_STATUS_SYNTAX;
    }

    if (cur->src[cur->pos] == '0') {
        cur->pos++;
        /* Leading zero must not be followed by another digit */
        if (cur->pos < cur->len &&
            cur->src[cur->pos] >= '0' && cur->src[cur->pos] <= '9') {
            return KIRA_RPC_STATUS_SYNTAX;
        }
    } else if (cur->src[cur->pos] >= '1' && cur->src[cur->pos] <= '9') {
        cur->pos++;
        while (cur->pos < cur->len &&
               cur->src[cur->pos] >= '0' && cur->src[cur->pos] <= '9') {
            cur->pos++;
        }
    } else {
        return KIRA_RPC_STATUS_SYNTAX;
    }

    if (cur->pos < cur->len && cur->src[cur->pos] == '.') {
        integer = false;
        cur->pos++;
        if (cur->pos >= cur->len ||
            cur->src[cur->pos] < '0' || cur->src[cur->pos] > '9') {
            return KIRA_RPC_STATUS_SYNTAX;
        }
        while (cur->pos < cur->len &&
               cur->src[cur->pos] >= '0' && cur->src[cur->pos] <= '9') {
            cur->pos++;
        }
    }

    if (cur->pos < cur->len &&
        (cur->src[cur->pos] == 'e' || cur->src[cur->pos] == 'E')) {
        integer = false;
        cur->pos++;
        if (cur->pos < cur->len &&
            (cur->src[cur->pos] == '+' || cur->src[cur->pos] == '-')) {
            cur->pos++;
        }
        if (cur->pos >= cur->len ||
            cur->src[cur->pos] < '0' || cur->src[cur->pos] > '9') {
            return KIRA_RPC_STATUS_SYNTAX;
        }
        while (cur->pos < cur->len &&
               cur->src[cur->pos] >= '0' && cur->src[cur->pos] <= '9') {
            cur->pos++;
        }
    }

    if (is_integer) *is_integer = integer;
    return KIRA_RPC_OK;
}

static int jcur_skip_array(jcur_t *cur, unsigned depth) {
    if (depth >= KIRA_RPC_MAX_DEPTH) return KIRA_RPC_STATUS_SYNTAX;
    cur->pos++; /* '[' */
    jcur_skip_ws(cur);
    if (cur->pos < cur->len && cur->src[cur->pos] == ']') {
        cur->pos++;
        return KIRA_RPC_OK;
    }

    for (;;) {
        jcur_skip_ws(cur);
        int rc = jcur_skip_value(cur, depth + 1);
        if (rc != KIRA_RPC_OK) return rc;
        jcur_skip_ws(cur);
        if (cur->pos >= cur->len) return KIRA_RPC_STATUS_SYNTAX;
        if (cur->src[cur->pos] == ']') {
            cur->pos++;
            return KIRA_RPC_OK;
        }
        if (cur->src[cur->pos] != ',') {
            return KIRA_RPC_STATUS_SYNTAX;
        }
        cur->pos++;
    }
}

static int jcur_skip_object(jcur_t *cur, unsigned depth) {
    if (depth >= KIRA_RPC_MAX_DEPTH) return KIRA_RPC_STATUS_SYNTAX;
    cur->pos++; /* '{' */
    jcur_skip_ws(cur);
    if (cur->pos < cur->len && cur->src[cur->pos] == '}') {
        cur->pos++;
        return KIRA_RPC_OK;
    }

    for (;;) {
        jcur_skip_ws(cur);
        int rc = jcur_scan_string(cur, NULL, NULL);
        if (rc != KIRA_RPC_OK) return rc;
        jcur_skip_ws(cur);
        if (cur->pos >= cur->len || cur->src[cur->pos] != ':') {
            return KIRA_RPC_STATUS_SYNTAX;
        }
        cur->pos++;
        jcur_skip_ws(cur);
        rc = jcur_skip_value(cur, depth + 1);
        if (rc != KIRA_RPC_OK) return rc;
        jcur_skip_ws(cur);
        if (cur->pos >= cur->len) return KIRA_RPC_STATUS_SYNTAX;
        if (cur->src[cur->pos] == '}') {
            cur->pos++;
            return KIRA_RPC_OK;
        }
        if (cur->src[cur->pos] != ',') {
            return KIRA_RPC_STATUS_SYNTAX;
        }
        cur->pos++;
    }
}

static int jcur_skip_value(jcur_t *cur, unsigned depth) {
    if (depth > KIRA_RPC_MAX_DEPTH) return KIRA_RPC_STATUS_SYNTAX;
    jcur_skip_ws(cur);
    if (cur->pos >= cur->len) return KIRA_RPC_STATUS_SYNTAX;

    char c = cur->src[cur->pos];
    if (c == '"') {
        return jcur_scan_string(cur, NULL, NULL);
    }
    if (c == '{') {
        return jcur_skip_object(cur, depth);
    }
    if (c == '[') {
        return jcur_skip_array(cur, depth);
    }
    if (c == '-' || (c >= '0' && c <= '9')) {
        return jcur_scan_number(cur, NULL);
    }
    if (c == 't' && cur->len - cur->pos >= 4 &&
        memcmp(cur->src + cur->pos, "true", 4) == 0) {
        cur->pos += 4;
        return KIRA_RPC_OK;
    }
    if (c == 'f' && cur->len - cur->pos >= 5 &&
        memcmp(cur->src + cur->pos, "false", 5) == 0) {
        cur->pos += 5;
        return KIRA_RPC_OK;
    }
    if (c == 'n' && cur->len - cur->pos >= 4 &&
        memcmp(cur->src + cur->pos, "null", 4) == 0) {
        cur->pos += 4;
        return KIRA_RPC_OK;
    }
    return KIRA_RPC_STATUS_SYNTAX;
}

static int parse_i64_span(const char *s, size_t len, int64_t *out) {
    if (!s || len == 0 || !out) return KIRA_RPC_STATUS_SYNTAX;

    size_t i = 0;
    bool neg = false;
    if (s[i] == '-') {
        neg = true;
        i++;
        if (i >= len) return KIRA_RPC_STATUS_SYNTAX;
    }

    uint64_t acc = 0;
    uint64_t limit = neg ? ((uint64_t)INT64_MAX + 1ULL) : (uint64_t)INT64_MAX;
    for (; i < len; i++) {
        if (s[i] < '0' || s[i] > '9') return KIRA_RPC_STATUS_SYNTAX;
        uint64_t d = (uint64_t)(s[i] - '0');
        if (acc > (limit - d) / 10ULL) {
            return KIRA_RPC_STATUS_OVERFLOW;
        }
        acc = acc * 10ULL + d;
    }

    if (neg) {
        if (acc == (uint64_t)INT64_MAX + 1ULL) {
            *out = INT64_MIN;
        } else {
            *out = -(int64_t)acc;
        }
    } else {
        *out = (int64_t)acc;
    }
    return KIRA_RPC_OK;
}

int kira_json_validate_value(const char *json, size_t len) {
    if (!json || len == 0) return KIRA_RPC_STATUS_ARGS;
    if (len > KIRA_JSONRPC_MAX_PAYLOAD_BYTES) return KIRA_RPC_STATUS_OVERFLOW;
    jcur_t cur = { json, len, 0 };
    int rc = jcur_skip_value(&cur, 0);
    if (rc != KIRA_RPC_OK) return rc;
    jcur_skip_ws(&cur);
    if (cur.pos != cur.len) return KIRA_RPC_STATUS_SYNTAX;
    return KIRA_RPC_OK;
}

/* ------------------------------------------------------------------------- */
/* Top-Level JSON Object Field Extractors                                    */
/* ------------------------------------------------------------------------- */

static int find_object_field_span(const char *obj_json, size_t obj_len,
                                  const char *key,
                                  const char **val_start, size_t *val_len) {
    if (!obj_json || !key || !val_start || !val_len) {
        return KIRA_RPC_STATUS_ARGS;
    }

    jcur_t cur = { obj_json, obj_len, 0 };
    jcur_skip_ws(&cur);
    if (cur.pos >= cur.len || cur.src[cur.pos] != '{') {
        return KIRA_RPC_STATUS_TYPE;
    }
    cur.pos++;
    jcur_skip_ws(&cur);
    if (cur.pos < cur.len && cur.src[cur.pos] == '}') {
        cur.pos++;
        jcur_skip_ws(&cur);
        if (cur.pos != cur.len) return KIRA_RPC_STATUS_SYNTAX;
        return KIRA_RPC_STATUS_NOT_FOUND;
    }

    char unesc_key[256];
    bool found = false;
    const char *f_start = NULL;
    size_t f_len = 0;

    for (;;) {
        jcur_skip_ws(&cur);
        const char *k_raw = NULL;
        size_t k_raw_len = 0;
        int rc = jcur_scan_string(&cur, &k_raw, &k_raw_len);
        if (rc != KIRA_RPC_OK) return rc;

        jcur_skip_ws(&cur);
        if (cur.pos >= cur.len || cur.src[cur.pos] != ':') {
            return KIRA_RPC_STATUS_SYNTAX;
        }
        cur.pos++;
        jcur_skip_ws(&cur);

        size_t v_begin = cur.pos;
        rc = jcur_skip_value(&cur, 1);
        if (rc != KIRA_RPC_OK) return rc;
        size_t v_end = cur.pos;

        size_t k_out = 0;
        int urc = kira_json_unescape_str(k_raw, k_raw_len, unesc_key,
                                         sizeof(unesc_key), &k_out);
        if (urc == KIRA_RPC_STATUS_ESCAPE) {
            return urc;
        }
        if (urc == KIRA_RPC_OK && strcmp(unesc_key, key) == 0) {
            if (found) {
                return KIRA_RPC_STATUS_SCHEMA;
            }
            found = true;
            f_start = cur.src + v_begin;
            f_len = v_end - v_begin;
        }

        jcur_skip_ws(&cur);
        if (cur.pos >= cur.len) return KIRA_RPC_STATUS_SYNTAX;
        if (cur.src[cur.pos] == '}') {
            cur.pos++;
            break;
        }
        if (cur.src[cur.pos] != ',') {
            return KIRA_RPC_STATUS_SYNTAX;
        }
        cur.pos++;
    }

    jcur_skip_ws(&cur);
    if (cur.pos != cur.len) return KIRA_RPC_STATUS_SYNTAX;

    if (!found) return KIRA_RPC_STATUS_NOT_FOUND;
    *val_start = f_start;
    *val_len = f_len;
    return KIRA_RPC_OK;
}

int kira_json_get_raw_field(const char *obj_json, const char *key,
                            char *out, size_t out_cap) {
    if (!obj_json || !key || !out || out_cap == 0) {
        return KIRA_RPC_STATUS_ARGS;
    }
    const char *vs = NULL;
    size_t vl = 0;
    int rc = find_object_field_span(obj_json, strlen(obj_json), key, &vs, &vl);
    if (rc != KIRA_RPC_OK) return rc;
    if (vl >= out_cap) return KIRA_RPC_STATUS_OVERFLOW;
    memcpy(out, vs, vl);
    out[vl] = '\0';
    return KIRA_RPC_OK;
}

int kira_json_get_string_field(const char *obj_json, const char *key,
                               char *out, size_t out_cap) {
    if (!obj_json || !key || !out || out_cap == 0) {
        return KIRA_RPC_STATUS_ARGS;
    }
    const char *vs = NULL;
    size_t vl = 0;
    int rc = find_object_field_span(obj_json, strlen(obj_json), key, &vs, &vl);
    if (rc != KIRA_RPC_OK) return rc;
    if (vl < 2 || vs[0] != '"' || vs[vl - 1] != '"') {
        return KIRA_RPC_STATUS_TYPE;
    }
    return kira_json_unescape_str(vs + 1, vl - 2, out, out_cap, NULL);
}

int kira_json_get_int_field(const char *obj_json, const char *key,
                            int64_t *out_val) {
    if (!obj_json || !key || !out_val) {
        return KIRA_RPC_STATUS_ARGS;
    }
    const char *vs = NULL;
    size_t vl = 0;
    int rc = find_object_field_span(obj_json, strlen(obj_json), key, &vs, &vl);
    if (rc != KIRA_RPC_OK) return rc;

    jcur_t ncur = { vs, vl, 0 };
    bool is_int = false;
    rc = jcur_scan_number(&ncur, &is_int);
    if (rc != KIRA_RPC_OK || !is_int || ncur.pos != vl) {
        return KIRA_RPC_STATUS_TYPE;
    }
    return parse_i64_span(vs, vl, out_val);
}

int kira_json_get_bool_field(const char *obj_json, const char *key,
                             bool *out_val) {
    if (!obj_json || !key || !out_val) {
        return KIRA_RPC_STATUS_ARGS;
    }
    const char *vs = NULL;
    size_t vl = 0;
    int rc = find_object_field_span(obj_json, strlen(obj_json), key, &vs, &vl);
    if (rc != KIRA_RPC_OK) return rc;
    if (vl == 4 && memcmp(vs, "true", 4) == 0) {
        *out_val = true;
        return KIRA_RPC_OK;
    }
    if (vl == 5 && memcmp(vs, "false", 5) == 0) {
        *out_val = false;
        return KIRA_RPC_OK;
    }
    return KIRA_RPC_STATUS_TYPE;
}

/* ------------------------------------------------------------------------- */
/* JSON-RPC 2.0 Error Messages & Serialization                               */
/* ------------------------------------------------------------------------- */

const char *kira_rpc_error_default_message(int32_t code) {
    switch (code) {
        case KIRA_RPC_ERR_PARSE:            return "Parse error";
        case KIRA_RPC_ERR_INVALID_REQUEST:  return "Invalid Request";
        case KIRA_RPC_ERR_METHOD_NOT_FOUND: return "Method not found";
        case KIRA_RPC_ERR_INVALID_PARAMS:   return "Invalid params";
        case KIRA_RPC_ERR_INTERNAL:         return "Internal error";
        case KIRA_MCP_ERR_TOOL_FAILED:      return "KiraMCP tool execution failed";
        case KIRA_MCP_ERR_UNAUTHORIZED:     return "KiraMCP unauthorized request";
        case KIRA_MCP_ERR_TIMEOUT:          return "KiraMCP request timed out";
        case KIRA_MCP_ERR_SANDBOX_DENIED:   return "KiraMCP sandbox policy denied";
        default:                            return "Server error";
    }
}

static int validate_trimmed_json(const char *json, bool require_structured,
                                 const char **trim_start, size_t *trim_len) {
    if (!json) return KIRA_RPC_STATUS_ARGS;
    size_t len = strlen(json);
    size_t s = 0;
    while (s < len && is_json_ws(json[s])) s++;
    size_t e = len;
    while (e > s && is_json_ws(json[e - 1])) e--;
    if (e <= s) return KIRA_RPC_STATUS_SYNTAX;

    int rc = kira_json_validate_value(json + s, e - s);
    if (rc != KIRA_RPC_OK) return rc;

    if (require_structured && json[s] != '{' && json[s] != '[') {
        return KIRA_RPC_STATUS_SCHEMA;
    }
    *trim_start = json + s;
    *trim_len = e - s;
    return KIRA_RPC_OK;
}

static int append_id_member(sb_t *sb, const kira_rpc_id_t *id) {
    switch (id->type) {
        case KIRA_RPC_ID_INT:
            sb_append_str(sb, ",\"id\":");
            sb_append_i64(sb, id->num);
            return KIRA_RPC_OK;
        case KIRA_RPC_ID_STRING:
            sb_append_str(sb, ",\"id\":");
            sb_append_json_string(sb, id->str);
            return KIRA_RPC_OK;
        case KIRA_RPC_ID_NULL:
            sb_append_str(sb, ",\"id\":null");
            return KIRA_RPC_OK;
        case KIRA_RPC_ID_NONE:
        default:
            return KIRA_RPC_STATUS_SCHEMA;
    }
}

int kira_rpc_serialize(const kira_rpc_msg_t *msg, char *out, size_t out_cap,
                       size_t *out_len) {
    if (!msg || !out || out_cap == 0) {
        return KIRA_RPC_STATUS_ARGS;
    }

    sb_t sb;
    sb_init(&sb, out, out_cap);
    sb_append_str(&sb, "{\"jsonrpc\":\"2.0\"");

    switch (msg->type) {
        case KIRA_RPC_MSG_REQUEST: {
            if (msg->id.type == KIRA_RPC_ID_NONE || msg->method[0] == '\0') {
                return KIRA_RPC_STATUS_SCHEMA;
            }
            int rc = append_id_member(&sb, &msg->id);
            if (rc != KIRA_RPC_OK) return rc;
            sb_append_str(&sb, ",\"method\":");
            sb_append_json_string(&sb, msg->method);
            if (msg->has_params) {
                const char *ps = NULL;
                size_t pl = 0;
                rc = validate_trimmed_json(msg->params_json, true, &ps, &pl);
                if (rc != KIRA_RPC_OK) return rc;
                sb_append_str(&sb, ",\"params\":");
                sb_append_mem(&sb, ps, pl);
            }
            sb_putc(&sb, '}');
            break;
        }

        case KIRA_RPC_MSG_NOTIFICATION: {
            if (msg->id.type != KIRA_RPC_ID_NONE || msg->method[0] == '\0') {
                return KIRA_RPC_STATUS_SCHEMA;
            }
            sb_append_str(&sb, ",\"method\":");
            sb_append_json_string(&sb, msg->method);
            if (msg->has_params) {
                const char *ps = NULL;
                size_t pl = 0;
                int rc = validate_trimmed_json(msg->params_json, true, &ps, &pl);
                if (rc != KIRA_RPC_OK) return rc;
                sb_append_str(&sb, ",\"params\":");
                sb_append_mem(&sb, ps, pl);
            }
            sb_putc(&sb, '}');
            break;
        }

        case KIRA_RPC_MSG_RESPONSE_RESULT: {
            if (msg->id.type == KIRA_RPC_ID_NONE) {
                return KIRA_RPC_STATUS_SCHEMA;
            }
            const char *rs = NULL;
            size_t rl = 0;
            int rc = validate_trimmed_json(msg->result_json, false, &rs, &rl);
            if (rc != KIRA_RPC_OK) return rc;
            rc = append_id_member(&sb, &msg->id);
            if (rc != KIRA_RPC_OK) return rc;
            sb_append_str(&sb, ",\"result\":");
            sb_append_mem(&sb, rs, rl);
            sb_putc(&sb, '}');
            break;
        }

        case KIRA_RPC_MSG_RESPONSE_ERROR: {
            if (msg->id.type == KIRA_RPC_ID_NONE) {
                return KIRA_RPC_STATUS_SCHEMA;
            }
            int rc = append_id_member(&sb, &msg->id);
            if (rc != KIRA_RPC_OK) return rc;
            const char *err_msg = msg->error.message[0] != '\0'
                                      ? msg->error.message
                                      : kira_rpc_error_default_message(msg->error.code);
            sb_append_str(&sb, ",\"error\":{\"code\":");
            sb_append_i64(&sb, (int64_t)msg->error.code);
            sb_append_str(&sb, ",\"message\":");
            sb_append_json_string(&sb, err_msg);
            if (msg->error.has_data) {
                const char *ds = NULL;
                size_t dl = 0;
                rc = validate_trimmed_json(msg->error.data_json, false, &ds, &dl);
                if (rc != KIRA_RPC_OK) return rc;
                sb_append_str(&sb, ",\"data\":");
                sb_append_mem(&sb, ds, dl);
            }
            sb_append_str(&sb, "}}");
            break;
        }

        default:
            return KIRA_RPC_STATUS_SCHEMA;
    }

    if (sb.overflow) {
        return KIRA_RPC_STATUS_OVERFLOW;
    }
    if (out_len) *out_len = sb.len;
    return KIRA_RPC_OK;
}

int kira_rpc_format_request(kira_rpc_id_t id, const char *method,
                            const char *params_json, char *out, size_t out_cap,
                            size_t *out_len) {
    if (!method || method[0] == '\0' || !out || out_cap == 0) {
        return KIRA_RPC_STATUS_ARGS;
    }
    if (id.type == KIRA_RPC_ID_NONE) {
        return KIRA_RPC_STATUS_SCHEMA;
    }
    size_t mlen = strlen(method);
    if (mlen >= KIRA_RPC_METHOD_MAX) {
        return KIRA_RPC_STATUS_OVERFLOW;
    }

    kira_rpc_msg_t msg;
    memset(&msg, 0, sizeof(msg));
    msg.type = KIRA_RPC_MSG_REQUEST;
    msg.id = id;
    memcpy(msg.method, method, mlen + 1);

    if (params_json != NULL) {
        size_t plen = strlen(params_json);
        if (plen >= sizeof(msg.params_json)) {
            return KIRA_RPC_STATUS_OVERFLOW;
        }
        msg.has_params = true;
        memcpy(msg.params_json, params_json, plen + 1);
    }

    return kira_rpc_serialize(&msg, out, out_cap, out_len);
}

int kira_rpc_format_notification(const char *method, const char *params_json,
                                 char *out, size_t out_cap, size_t *out_len) {
    if (!method || method[0] == '\0' || !out || out_cap == 0) {
        return KIRA_RPC_STATUS_ARGS;
    }
    size_t mlen = strlen(method);
    if (mlen >= KIRA_RPC_METHOD_MAX) {
        return KIRA_RPC_STATUS_OVERFLOW;
    }

    kira_rpc_msg_t msg;
    memset(&msg, 0, sizeof(msg));
    msg.type = KIRA_RPC_MSG_NOTIFICATION;
    msg.id = kira_rpc_id_none();
    memcpy(msg.method, method, mlen + 1);

    if (params_json != NULL) {
        size_t plen = strlen(params_json);
        if (plen >= sizeof(msg.params_json)) {
            return KIRA_RPC_STATUS_OVERFLOW;
        }
        msg.has_params = true;
        memcpy(msg.params_json, params_json, plen + 1);
    }

    return kira_rpc_serialize(&msg, out, out_cap, out_len);
}

int kira_rpc_format_result(kira_rpc_id_t id, const char *result_json,
                           char *out, size_t out_cap, size_t *out_len) {
    if (!result_json || !out || out_cap == 0) {
        return KIRA_RPC_STATUS_ARGS;
    }
    if (id.type == KIRA_RPC_ID_NONE) {
        return KIRA_RPC_STATUS_SCHEMA;
    }
    size_t rlen = strlen(result_json);
    if (rlen >= KIRA_RPC_PAYLOAD_MAX) {
        return KIRA_RPC_STATUS_OVERFLOW;
    }

    kira_rpc_msg_t msg;
    memset(&msg, 0, sizeof(msg));
    msg.type = KIRA_RPC_MSG_RESPONSE_RESULT;
    msg.id = id;
    memcpy(msg.result_json, result_json, rlen + 1);

    return kira_rpc_serialize(&msg, out, out_cap, out_len);
}

int kira_rpc_format_error(kira_rpc_id_t id, int32_t code, const char *message,
                          const char *data_json, char *out, size_t out_cap,
                          size_t *out_len) {
    if (!out || out_cap == 0) {
        return KIRA_RPC_STATUS_ARGS;
    }
    if (id.type == KIRA_RPC_ID_NONE) {
        id = kira_rpc_id_null();
    }

    const char *effective_msg = (message && message[0] != '\0')
                                    ? message
                                    : kira_rpc_error_default_message(code);
    size_t mlen = strlen(effective_msg);
    if (mlen >= KIRA_RPC_ERR_MSG_MAX) {
        return KIRA_RPC_STATUS_OVERFLOW;
    }

    kira_rpc_msg_t msg;
    memset(&msg, 0, sizeof(msg));
    msg.type = KIRA_RPC_MSG_RESPONSE_ERROR;
    msg.id = id;
    msg.error.code = code;
    memcpy(msg.error.message, effective_msg, mlen + 1);

    if (data_json != NULL) {
        size_t dlen = strlen(data_json);
        if (dlen >= sizeof(msg.error.data_json)) {
            return KIRA_RPC_STATUS_OVERFLOW;
        }
        msg.error.has_data = true;
        memcpy(msg.error.data_json, data_json, dlen + 1);
    }

    return kira_rpc_serialize(&msg, out, out_cap, out_len);
}

/* ------------------------------------------------------------------------- */
/* JSON-RPC 2.0 Parser                                                       */
/* ------------------------------------------------------------------------- */

static int parse_error_object(const char *err_json, size_t err_len,
                              kira_rpc_error_t *out_err) {
    jcur_t cur = { err_json, err_len, 0 };
    jcur_skip_ws(&cur);
    if (cur.pos >= cur.len || cur.src[cur.pos] != '{') {
        return KIRA_RPC_STATUS_SCHEMA;
    }
    cur.pos++;
    jcur_skip_ws(&cur);
    if (cur.pos < cur.len && cur.src[cur.pos] == '}') {
        return KIRA_RPC_STATUS_SCHEMA; /* missing required code & message */
    }

    bool seen_code = false;
    bool seen_message = false;
    bool seen_data = false;
    char key_buf[64];

    for (;;) {
        jcur_skip_ws(&cur);
        const char *k_raw = NULL;
        size_t k_raw_len = 0;
        int rc = jcur_scan_string(&cur, &k_raw, &k_raw_len);
        if (rc != KIRA_RPC_OK) return rc;

        jcur_skip_ws(&cur);
        if (cur.pos >= cur.len || cur.src[cur.pos] != ':') {
            return KIRA_RPC_STATUS_SYNTAX;
        }
        cur.pos++;
        jcur_skip_ws(&cur);

        size_t v_begin = cur.pos;
        rc = jcur_skip_value(&cur, 2);
        if (rc != KIRA_RPC_OK) return rc;
        size_t v_end = cur.pos;
        const char *vs = cur.src + v_begin;
        size_t vl = v_end - v_begin;

        size_t klen = 0;
        rc = kira_json_unescape_str(k_raw, k_raw_len, key_buf, sizeof(key_buf), &klen);
        if (rc == KIRA_RPC_OK) {
            if (strcmp(key_buf, "code") == 0) {
                if (seen_code) return KIRA_RPC_STATUS_SCHEMA;
                jcur_t ncur = { vs, vl, 0 };
                bool is_int = false;
                if (jcur_scan_number(&ncur, &is_int) != KIRA_RPC_OK ||
                    !is_int || ncur.pos != vl) {
                    return KIRA_RPC_STATUS_TYPE;
                }
                int64_t code64 = 0;
                rc = parse_i64_span(vs, vl, &code64);
                if (rc != KIRA_RPC_OK || code64 < INT32_MIN || code64 > INT32_MAX) {
                    return KIRA_RPC_STATUS_OVERFLOW;
                }
                out_err->code = (int32_t)code64;
                seen_code = true;
            } else if (strcmp(key_buf, "message") == 0) {
                if (seen_message) return KIRA_RPC_STATUS_SCHEMA;
                if (vl < 2 || vs[0] != '"' || vs[vl - 1] != '"') {
                    return KIRA_RPC_STATUS_TYPE;
                }
                rc = kira_json_unescape_str(vs + 1, vl - 2, out_err->message,
                                            sizeof(out_err->message), NULL);
                if (rc != KIRA_RPC_OK) return rc;
                seen_message = true;
            } else if (strcmp(key_buf, "data") == 0) {
                if (seen_data) return KIRA_RPC_STATUS_SCHEMA;
                if (vl >= sizeof(out_err->data_json)) {
                    return KIRA_RPC_STATUS_OVERFLOW;
                }
                memcpy(out_err->data_json, vs, vl);
                out_err->data_json[vl] = '\0';
                out_err->has_data = true;
                seen_data = true;
            }
        } else if (rc == KIRA_RPC_STATUS_ESCAPE) {
            return rc;
        }

        jcur_skip_ws(&cur);
        if (cur.pos >= cur.len) return KIRA_RPC_STATUS_SYNTAX;
        if (cur.src[cur.pos] == '}') {
            cur.pos++;
            break;
        }
        if (cur.src[cur.pos] != ',') {
            return KIRA_RPC_STATUS_SYNTAX;
        }
        cur.pos++;
    }

    if (!seen_code || !seen_message) {
        return KIRA_RPC_STATUS_SCHEMA;
    }
    return KIRA_RPC_OK;
}

static int parse_id_value(const char *vs, size_t vl, kira_rpc_id_t *out_id) {
    if (vl == 4 && memcmp(vs, "null", 4) == 0) {
        *out_id = kira_rpc_id_null();
        return KIRA_RPC_OK;
    }
    if (vl >= 2 && vs[0] == '"' && vs[vl - 1] == '"') {
        memset(out_id, 0, sizeof(*out_id));
        out_id->type = KIRA_RPC_ID_STRING;
        return kira_json_unescape_str(vs + 1, vl - 2, out_id->str,
                                      sizeof(out_id->str), NULL);
    }
    if (vl > 0 && (vs[0] == '-' || (vs[0] >= '0' && vs[0] <= '9'))) {
        jcur_t ncur = { vs, vl, 0 };
        bool is_int = false;
        if (jcur_scan_number(&ncur, &is_int) != KIRA_RPC_OK ||
            !is_int || ncur.pos != vl) {
            return KIRA_RPC_STATUS_TYPE;
        }
        int64_t val = 0;
        int rc = parse_i64_span(vs, vl, &val);
        if (rc != KIRA_RPC_OK) return rc;
        *out_id = kira_rpc_id_int(val);
        return KIRA_RPC_OK;
    }
    return KIRA_RPC_STATUS_TYPE;
}

int kira_rpc_parse(const char *json, size_t json_len, kira_rpc_msg_t *out_msg,
                   int32_t *out_rpc_err) {
    if (out_rpc_err) *out_rpc_err = 0;
    if (!json || !out_msg) {
        if (out_rpc_err) *out_rpc_err = KIRA_RPC_ERR_INVALID_REQUEST;
        return KIRA_RPC_STATUS_ARGS;
    }

    memset(out_msg, 0, sizeof(*out_msg));

    if (json_len == 0) {
        if (out_rpc_err) *out_rpc_err = KIRA_RPC_ERR_PARSE;
        return KIRA_RPC_STATUS_SYNTAX;
    }
    if (json_len > KIRA_JSONRPC_MAX_PAYLOAD_BYTES) {
        if (out_rpc_err) *out_rpc_err = KIRA_RPC_ERR_INVALID_REQUEST;
        return KIRA_RPC_STATUS_OVERFLOW;
    }

    /* Full RFC 8259 syntax check first so parse errors always report -32700 */
    int vrc = kira_json_validate_value(json, json_len);
    if (vrc != KIRA_RPC_OK) {
        if (out_rpc_err) *out_rpc_err = KIRA_RPC_ERR_PARSE;
        return vrc;
    }

    jcur_t cur = { json, json_len, 0 };
    jcur_skip_ws(&cur);
    if (cur.pos >= cur.len || cur.src[cur.pos] != '{') {
        if (out_rpc_err) *out_rpc_err = KIRA_RPC_ERR_INVALID_REQUEST;
        return KIRA_RPC_STATUS_SCHEMA;
    }
    cur.pos++;
    jcur_skip_ws(&cur);
    if (cur.pos < cur.len && cur.src[cur.pos] == '}') {
        if (out_rpc_err) *out_rpc_err = KIRA_RPC_ERR_INVALID_REQUEST;
        return KIRA_RPC_STATUS_SCHEMA;
    }

    bool seen_jsonrpc = false;
    bool seen_id = false;
    bool seen_method = false;
    bool seen_params = false;
    bool seen_result = false;
    bool seen_error = false;
    char key_buf[64];

    for (;;) {
        jcur_skip_ws(&cur);
        const char *k_raw = NULL;
        size_t k_raw_len = 0;
        int rc = jcur_scan_string(&cur, &k_raw, &k_raw_len);
        if (rc != KIRA_RPC_OK) {
            if (out_rpc_err) *out_rpc_err = KIRA_RPC_ERR_PARSE;
            return rc;
        }

        jcur_skip_ws(&cur);
        cur.pos++; /* ':' guaranteed by validator */
        jcur_skip_ws(&cur);

        size_t v_begin = cur.pos;
        rc = jcur_skip_value(&cur, 1);
        if (rc != KIRA_RPC_OK) {
            if (out_rpc_err) *out_rpc_err = KIRA_RPC_ERR_PARSE;
            return rc;
        }
        size_t v_end = cur.pos;
        const char *vs = cur.src + v_begin;
        size_t vl = v_end - v_begin;

        size_t klen = 0;
        rc = kira_json_unescape_str(k_raw, k_raw_len, key_buf, sizeof(key_buf), &klen);
        if (rc == KIRA_RPC_STATUS_ESCAPE) {
            if (out_rpc_err) *out_rpc_err = KIRA_RPC_ERR_PARSE;
            return rc;
        }
        if (rc == KIRA_RPC_OK) {
            if (strcmp(key_buf, "jsonrpc") == 0) {
                if (seen_jsonrpc) {
                    if (out_rpc_err) *out_rpc_err = KIRA_RPC_ERR_INVALID_REQUEST;
                    return KIRA_RPC_STATUS_SCHEMA;
                }
                if (vl < 2 || vs[0] != '"' || vs[vl - 1] != '"') {
                    if (out_rpc_err) *out_rpc_err = KIRA_RPC_ERR_INVALID_REQUEST;
                    return KIRA_RPC_STATUS_VERSION;
                }
                char ver[16];
                rc = kira_json_unescape_str(vs + 1, vl - 2, ver, sizeof(ver), NULL);
                if (rc != KIRA_RPC_OK || strcmp(ver, KIRA_RPC_VERSION) != 0) {
                    if (out_rpc_err) *out_rpc_err = KIRA_RPC_ERR_INVALID_REQUEST;
                    return KIRA_RPC_STATUS_VERSION;
                }
                seen_jsonrpc = true;
            } else if (strcmp(key_buf, "id") == 0) {
                if (seen_id) {
                    if (out_rpc_err) *out_rpc_err = KIRA_RPC_ERR_INVALID_REQUEST;
                    return KIRA_RPC_STATUS_SCHEMA;
                }
                rc = parse_id_value(vs, vl, &out_msg->id);
                if (rc != KIRA_RPC_OK) {
                    if (out_rpc_err) *out_rpc_err = KIRA_RPC_ERR_INVALID_REQUEST;
                    return rc;
                }
                seen_id = true;
            } else if (strcmp(key_buf, "method") == 0) {
                if (seen_method) {
                    if (out_rpc_err) *out_rpc_err = KIRA_RPC_ERR_INVALID_REQUEST;
                    return KIRA_RPC_STATUS_SCHEMA;
                }
                if (vl < 2 || vs[0] != '"' || vs[vl - 1] != '"') {
                    if (out_rpc_err) *out_rpc_err = KIRA_RPC_ERR_INVALID_REQUEST;
                    return KIRA_RPC_STATUS_TYPE;
                }
                rc = kira_json_unescape_str(vs + 1, vl - 2, out_msg->method,
                                            sizeof(out_msg->method), NULL);
                if (rc != KIRA_RPC_OK) {
                    if (out_rpc_err) *out_rpc_err = KIRA_RPC_ERR_INVALID_REQUEST;
                    return rc;
                }
                if (out_msg->method[0] == '\0') {
                    if (out_rpc_err) *out_rpc_err = KIRA_RPC_ERR_INVALID_REQUEST;
                    return KIRA_RPC_STATUS_SCHEMA;
                }
                seen_method = true;
            } else if (strcmp(key_buf, "params") == 0) {
                if (seen_params) {
                    if (out_rpc_err) *out_rpc_err = KIRA_RPC_ERR_INVALID_REQUEST;
                    return KIRA_RPC_STATUS_SCHEMA;
                }
                /* JSON-RPC 2.0: params MUST be a structured value (object or array) */
                if (vl == 0 || (vs[0] != '{' && vs[0] != '[')) {
                    if (out_rpc_err) *out_rpc_err = KIRA_RPC_ERR_INVALID_PARAMS;
                    return KIRA_RPC_STATUS_SCHEMA;
                }
                if (vl >= sizeof(out_msg->params_json)) {
                    if (out_rpc_err) *out_rpc_err = KIRA_RPC_ERR_INVALID_REQUEST;
                    return KIRA_RPC_STATUS_OVERFLOW;
                }
                memcpy(out_msg->params_json, vs, vl);
                out_msg->params_json[vl] = '\0';
                out_msg->has_params = true;
                seen_params = true;
            } else if (strcmp(key_buf, "result") == 0) {
                if (seen_result) {
                    if (out_rpc_err) *out_rpc_err = KIRA_RPC_ERR_INVALID_REQUEST;
                    return KIRA_RPC_STATUS_SCHEMA;
                }
                if (vl >= sizeof(out_msg->result_json)) {
                    if (out_rpc_err) *out_rpc_err = KIRA_RPC_ERR_INTERNAL;
                    return KIRA_RPC_STATUS_OVERFLOW;
                }
                memcpy(out_msg->result_json, vs, vl);
                out_msg->result_json[vl] = '\0';
                seen_result = true;
            } else if (strcmp(key_buf, "error") == 0) {
                if (seen_error) {
                    if (out_rpc_err) *out_rpc_err = KIRA_RPC_ERR_INVALID_REQUEST;
                    return KIRA_RPC_STATUS_SCHEMA;
                }
                rc = parse_error_object(vs, vl, &out_msg->error);
                if (rc != KIRA_RPC_OK) {
                    if (out_rpc_err) *out_rpc_err = KIRA_RPC_ERR_INVALID_REQUEST;
                    return rc;
                }
                seen_error = true;
            }
        }

        jcur_skip_ws(&cur);
        if (cur.src[cur.pos] == '}') {
            cur.pos++;
            break;
        }
        cur.pos++; /* ',' */
    }

    if (!seen_jsonrpc) {
        if (out_rpc_err) *out_rpc_err = KIRA_RPC_ERR_INVALID_REQUEST;
        return KIRA_RPC_STATUS_VERSION;
    }

    if (seen_method) {
        if (seen_result || seen_error) {
            if (out_rpc_err) *out_rpc_err = KIRA_RPC_ERR_INVALID_REQUEST;
            return KIRA_RPC_STATUS_SCHEMA;
        }
        out_msg->type = seen_id ? KIRA_RPC_MSG_REQUEST
                                : KIRA_RPC_MSG_NOTIFICATION;
        return KIRA_RPC_OK;
    }

    /* Response object: must have id, no params, and XOR(result, error) */
    if (!seen_id || seen_params || (seen_result == seen_error)) {
        if (out_rpc_err) *out_rpc_err = KIRA_RPC_ERR_INVALID_REQUEST;
        return KIRA_RPC_STATUS_SCHEMA;
    }

    out_msg->type = seen_result ? KIRA_RPC_MSG_RESPONSE_RESULT
                                : KIRA_RPC_MSG_RESPONSE_ERROR;
    return KIRA_RPC_OK;
}

/* ------------------------------------------------------------------------- */
/* KiraMCP v2 Wire Framing & Tool Call Helpers                               */
/* ------------------------------------------------------------------------- */

int kira_mcp_frame_encode(const char *json_payload, size_t payload_len,
                          char *out, size_t out_cap, size_t *out_len) {
    if (!json_payload || payload_len == 0 || !out || out_cap == 0) {
        return KIRA_RPC_STATUS_ARGS;
    }
    char hdr[64];
    int hlen = snprintf(hdr, sizeof(hdr), "Content-Length: %zu\r\n\r\n",
                        payload_len);
    if (hlen < 0 || (size_t)hlen >= sizeof(hdr)) {
        return KIRA_RPC_STATUS_OVERFLOW;
    }
    if (payload_len > SIZE_MAX - (size_t)hlen) {
        return KIRA_RPC_STATUS_OVERFLOW;
    }
    size_t total = (size_t)hlen + payload_len;
    if (total >= out_cap) {
        return KIRA_RPC_STATUS_OVERFLOW;
    }
    memcpy(out, hdr, (size_t)hlen);
    memcpy(out + hlen, json_payload, payload_len);
    out[total] = '\0';
    if (out_len) *out_len = total;
    return KIRA_RPC_OK;
}

int kira_mcp_frame_decode(const char *wire, size_t wire_len,
                          const char **out_payload, size_t *out_payload_len,
                          size_t *out_consumed) {
    if (!wire || !out_payload || !out_payload_len || !out_consumed) {
        return KIRA_RPC_STATUS_ARGS;
    }

    /* Locate "\r\n\r\n" header terminator within KIRA_MCP_MAX_HEADER_BYTES */
    size_t hdr_end = 0;
    bool found_end = false;
    size_t scan_limit = wire_len < KIRA_MCP_MAX_HEADER_BYTES
                            ? wire_len
                            : KIRA_MCP_MAX_HEADER_BYTES;
    for (size_t i = 0; i + 3 < scan_limit; i++) {
        if (wire[i] == '\r' && wire[i + 1] == '\n' &&
            wire[i + 2] == '\r' && wire[i + 3] == '\n') {
            hdr_end = i;
            found_end = true;
            break;
        }
    }
    if (!found_end) {
        if (wire_len >= KIRA_MCP_MAX_HEADER_BYTES) {
            return KIRA_RPC_STATUS_OVERFLOW;
        }
        return KIRA_RPC_STATUS_INCOMPLETE;
    }

    /* Parse header lines looking for Content-Length */
    bool found_cl = false;
    size_t content_len = 0;
    size_t pos = 0;
    while (pos < hdr_end) {
        size_t line_end = pos;
        while (line_end < hdr_end &&
               !(wire[line_end] == '\r' && line_end + 1 < hdr_end &&
                 wire[line_end + 1] == '\n')) {
            line_end++;
        }
        size_t line_len = line_end - pos;
        const char *line = wire + pos;

        const char *colon = NULL;
        for (size_t k = 0; k < line_len; k++) {
            unsigned char ch = (unsigned char)line[k];
            if (ch == '\r' || ch == '\n' || ch == '\0') {
                return KIRA_RPC_STATUS_SYNTAX;
            }
            if (!colon && line[k] == ':') {
                colon = line + k;
            }
        }
        if (!colon) {
            return KIRA_RPC_STATUS_SYNTAX;
        }

        size_t name_len = (size_t)(colon - line);
        if (name_len == 14 && ascii_ieq_n(line, "Content-Length", 14)) {
            if (found_cl) {
                return KIRA_RPC_STATUS_SCHEMA;
            }
            const char *val = colon + 1;
            const char *vend = line + line_len;
            while (val < vend && (*val == ' ' || *val == '\t')) val++;
            while (vend > val && (vend[-1] == ' ' || vend[-1] == '\t')) vend--;
            if (val >= vend) return KIRA_RPC_STATUS_SYNTAX;

            size_t acc = 0;
            for (const char *p = val; p < vend; p++) {
                if (*p < '0' || *p > '9') return KIRA_RPC_STATUS_SYNTAX;
                size_t d = (size_t)(*p - '0');
                if (acc > (KIRA_RPC_PAYLOAD_MAX * 4U - d) / 10U) {
                    return KIRA_RPC_STATUS_OVERFLOW;
                }
                acc = acc * 10U + d;
            }
            if (acc == 0) return KIRA_RPC_STATUS_SYNTAX;
            content_len = acc;
            found_cl = true;
        }

        pos = line_end + 2;
    }

    if (!found_cl) {
        return KIRA_RPC_STATUS_SCHEMA;
    }

    size_t body_offset = hdr_end + 4;
    if (wire_len - body_offset < content_len) {
        return KIRA_RPC_STATUS_INCOMPLETE;
    }

    *out_payload = wire + body_offset;
    *out_payload_len = content_len;
    *out_consumed = body_offset + content_len;
    return KIRA_RPC_OK;
}

int kira_mcp_build_tool_call(kira_rpc_id_t id, const char *tool_name,
                             const char *args_json, char *out, size_t out_cap,
                             size_t *out_len) {
    if (!tool_name || tool_name[0] == '\0' || !out || out_cap == 0) {
        return KIRA_RPC_STATUS_ARGS;
    }
    if (kira_jsonrpc_validate_tool_name(tool_name) != 0) {
        return KIRA_RPC_STATUS_SCHEMA;
    }

    const char *args_src = args_json ? args_json : "{}";
    const char *as = NULL;
    size_t al = 0;
    int rc = validate_trimmed_json(args_src, false, &as, &al);
    if (rc != KIRA_RPC_OK) return rc;
    if (as[0] != '{') return KIRA_RPC_STATUS_SCHEMA;

    char params_buf[KIRA_RPC_PAYLOAD_MAX];
    sb_t psb;
    sb_init(&psb, params_buf, sizeof(params_buf));
    sb_append_str(&psb, "{\"name\":");
    sb_append_json_string(&psb, tool_name);
    sb_append_str(&psb, ",\"arguments\":");
    sb_append_mem(&psb, as, al);
    sb_putc(&psb, '}');
    if (psb.overflow) {
        return KIRA_RPC_STATUS_OVERFLOW;
    }

    return kira_rpc_format_request(id, KIRA_MCP_METHOD_TOOLS_CALL,
                                   params_buf, out, out_cap, out_len);
}

int kira_mcp_parse_tool_call(const kira_rpc_msg_t *msg,
                             char *tool_name_out, size_t tool_name_cap,
                             char *args_json_out, size_t args_json_cap) {
    if (!msg || !tool_name_out || tool_name_cap == 0 ||
        !args_json_out || args_json_cap == 0) {
        return KIRA_RPC_STATUS_ARGS;
    }
    if ((msg->type != KIRA_RPC_MSG_REQUEST &&
         msg->type != KIRA_RPC_MSG_NOTIFICATION) ||
        strcmp(msg->method, KIRA_MCP_METHOD_TOOLS_CALL) != 0 ||
        !msg->has_params) {
        return KIRA_RPC_STATUS_SCHEMA;
    }

    size_t params_len = strlen(msg->params_json);
    jcur_t cur = { msg->params_json, params_len, 0 };
    jcur_skip_ws(&cur);
    if (cur.pos >= cur.len || cur.src[cur.pos] != '{') {
        return KIRA_RPC_STATUS_TYPE;
    }
    cur.pos++;
    jcur_skip_ws(&cur);
    if (cur.pos < cur.len && cur.src[cur.pos] == '}') {
        cur.pos++;
        jcur_skip_ws(&cur);
        if (cur.pos != cur.len) return KIRA_RPC_STATUS_SYNTAX;
        return KIRA_RPC_STATUS_NOT_FOUND;
    }

    bool seen_name = false;
    bool seen_args = false;
    const char *name_vs = NULL;
    size_t name_vl = 0;
    const char *args_vs = NULL;
    size_t args_vl = 0;
    char key_buf[64];

    for (;;) {
        jcur_skip_ws(&cur);
        const char *k_raw = NULL;
        size_t k_raw_len = 0;
        int rc = jcur_scan_string(&cur, &k_raw, &k_raw_len);
        if (rc != KIRA_RPC_OK) return rc;

        jcur_skip_ws(&cur);
        if (cur.pos >= cur.len || cur.src[cur.pos] != ':') {
            return KIRA_RPC_STATUS_SYNTAX;
        }
        cur.pos++;
        jcur_skip_ws(&cur);

        size_t v_begin = cur.pos;
        rc = jcur_skip_value(&cur, 1);
        if (rc != KIRA_RPC_OK) return rc;
        size_t v_end = cur.pos;

        int urc = kira_json_unescape_str(k_raw, k_raw_len, key_buf,
                                         sizeof(key_buf), NULL);
        if (urc == KIRA_RPC_STATUS_ESCAPE) {
            return urc;
        }
        if (urc == KIRA_RPC_STATUS_OVERFLOW) {
            return KIRA_RPC_STATUS_SCHEMA;
        }
        if (urc != KIRA_RPC_OK) {
            return urc;
        }

        if (strcmp(key_buf, "name") == 0) {
            if (seen_name) return KIRA_RPC_STATUS_SCHEMA;
            seen_name = true;
            name_vs = cur.src + v_begin;
            name_vl = v_end - v_begin;
        } else if (strcmp(key_buf, "arguments") == 0) {
            if (seen_args) return KIRA_RPC_STATUS_SCHEMA;
            seen_args = true;
            args_vs = cur.src + v_begin;
            args_vl = v_end - v_begin;
        } else {
            return KIRA_RPC_STATUS_SCHEMA;
        }

        jcur_skip_ws(&cur);
        if (cur.pos >= cur.len) return KIRA_RPC_STATUS_SYNTAX;
        if (cur.src[cur.pos] == '}') {
            cur.pos++;
            break;
        }
        if (cur.src[cur.pos] != ',') {
            return KIRA_RPC_STATUS_SYNTAX;
        }
        cur.pos++;
    }

    jcur_skip_ws(&cur);
    if (cur.pos != cur.len) return KIRA_RPC_STATUS_SYNTAX;

    if (!seen_name) return KIRA_RPC_STATUS_NOT_FOUND;
    if (name_vl < 2 || name_vs[0] != '"' || name_vs[name_vl - 1] != '"') {
        return KIRA_RPC_STATUS_TYPE;
    }
    int rc = kira_json_unescape_str(name_vs + 1, name_vl - 2,
                                    tool_name_out, tool_name_cap, NULL);
    if (rc != KIRA_RPC_OK) return rc;
    if (kira_jsonrpc_validate_tool_name(tool_name_out) != 0) {
        return KIRA_RPC_STATUS_SCHEMA;
    }

    if (!seen_args) {
        if (args_json_cap < 3) return KIRA_RPC_STATUS_OVERFLOW;
        memcpy(args_json_out, "{}", 3);
        return KIRA_RPC_OK;
    }
    if (args_vl == 0 || args_vs[0] != '{') return KIRA_RPC_STATUS_TYPE;
    if (args_vl >= args_json_cap) return KIRA_RPC_STATUS_OVERFLOW;
    memcpy(args_json_out, args_vs, args_vl);
    args_json_out[args_vl] = '\0';
    return KIRA_RPC_OK;
}

int kira_mcp_build_tool_result(kira_rpc_id_t id, const char *text_content,
                               bool is_error, char *out, size_t out_cap,
                               size_t *out_len) {
    if (!text_content || !out || out_cap == 0) {
        return KIRA_RPC_STATUS_ARGS;
    }

    char result_buf[KIRA_RPC_PAYLOAD_MAX];
    sb_t rsb;
    sb_init(&rsb, result_buf, sizeof(result_buf));
    sb_append_str(&rsb, "{\"content\":[{\"type\":\"text\",\"text\":");
    sb_append_json_string(&rsb, text_content);
    sb_append_str(&rsb, "}],\"isError\":");
    sb_append_str(&rsb, is_error ? "true}" : "false}");
    if (rsb.overflow) {
        return KIRA_RPC_STATUS_OVERFLOW;
    }

    return kira_rpc_format_result(id, result_buf, out, out_cap, out_len);
}

/* ------------------------------------------------------------------------- */
/* KiraMCP v2 Nesting Depth, Payload Cap & Tool-Name Hardening               */
/* ------------------------------------------------------------------------- */

int kira_jsonrpc_check_depth(const char *json, size_t len, size_t max_depth) {
    char stack[256];
    if (!json || len == 0 || len > KIRA_JSONRPC_MAX_PAYLOAD_BYTES ||
        max_depth > sizeof(stack)) {
        return -1;
    }
    size_t depth = 0;
    bool in_string = false;
    bool escaped = false;

    for (size_t i = 0; i < len; i++) {
        unsigned char uc = (unsigned char)json[i];
        char c = (char)uc;

        if (in_string) {
            if (uc < 0x20U) {
                return -1;
            }
            if (escaped) {
                escaped = false;
            } else if (c == '\\') {
                escaped = true;
            } else if (c == '"') {
                in_string = false;
            }
            continue;
        }

        if (c == '"') {
            in_string = true;
            escaped = false;
        } else if (c == '{' || c == '[') {
            if (depth >= max_depth) {
                return -1;
            }
            if (depth < sizeof(stack)) {
                stack[depth] = (c == '{') ? '}' : ']';
            }
            depth++;
        } else if (c == '}' || c == ']') {
            if (depth == 0) {
                return -1;
            }
            depth--;
            if (depth < sizeof(stack) && stack[depth] != c) {
                return -1;
            }
        }
    }

    if (in_string || depth != 0) {
        return -1;
    }
    return 0;
}

int kira_jsonrpc_validate_tool_name(const char *name) {
    if (!name) {
        return -1;
    }

    unsigned char first = (unsigned char)name[0];
    if (first < 'a' || first > 'z') {
        return -1;
    }

    size_t len = 1;
    while (name[len] != '\0') {
        if (len >= 64U) {
            return -1;
        }
        unsigned char c = (unsigned char)name[len];
        bool ok = (c >= 'a' && c <= 'z') ||
                  (c >= '0' && c <= '9') ||
                  c == '_' || c == '.' || c == '-';
        if (!ok) {
            return -1;
        }
        if (c == '.' && name[len - 1] == '.') {
            return -1;
        }
        len++;
    }
    return 0;
}

/* ------------------------------------------------------------------------- */
/* RFC-W31-T4 Strict JSON-RPC 2.0 Envelope Validator                         */
/* ------------------------------------------------------------------------- */

int kira_jsonrpc_validate_request_strict(const char *json, size_t len) {
    if (!json || len == 0U) {
        return -EINVAL;
    }
    if (len > KIRA_JSONRPC_MAX_BYTES_STRICT) {
        return -EMSGSIZE;
    }

    char stack[KIRA_JSONRPC_MAX_DEPTH_STRICT];
    size_t depth = 0U;
    bool in_string = false;
    bool escaped = false;
    bool saw_root_obj = false;
    bool has_jsonrpc = false;
    bool has_method = false;
    size_t str_start = 0U;

    for (size_t i = 0U; i < len; i++) {
        unsigned char uc = (unsigned char)json[i];
        char c = (char)uc;

        if (uc == 0U) {
            return -EINVAL;
        }

        if (in_string) {
            if (escaped) {
                escaped = false;
            } else if (c == '\\') {
                escaped = true;
            } else if (c == '"') {
                in_string = false;
                if (depth == 1U && stack[0] == '}') {
                    size_t j = i + 1U;
                    while (j < len && is_json_ws(json[j])) {
                        j++;
                    }
                    if (j < len && json[j] == ':') {
                        size_t key_len = i - str_start;
                        if (key_len == 7U &&
                            memcmp(json + str_start, "jsonrpc", 7U) == 0) {
                            size_t v = j + 1U;
                            while (v < len && is_json_ws(json[v])) {
                                v++;
                            }
                            if (v + 5U > len || memcmp(json + v, "\"2.0\"", 5U) != 0) {
                                return -EINVAL;
                            }
                            has_jsonrpc = true;
                        } else if (key_len == 6U &&
                                   memcmp(json + str_start, "method", 6U) == 0) {
                            size_t v = j + 1U;
                            while (v < len && is_json_ws(json[v])) {
                                v++;
                            }
                            if (v + 1U >= len || json[v] != '"' ||
                                json[v + 1U] == '"') {
                                return -EINVAL;
                            }
                            has_method = true;
                        }
                    }
                }
            }
            continue;
        }

        if (depth == 0U && saw_root_obj) {
            if (!is_json_ws(c)) {
                return -EINVAL;
            }
            continue;
        }
        if (c == '"') {
            if (depth == 0U) {
                return -EINVAL;
            }
            in_string = true;
            escaped = false;
            str_start = i + 1U;
        } else if (c == '{' || c == '[') {
            if (depth == 0U) {
                if (c != '{') {
                    return -EINVAL;
                }
                saw_root_obj = true;
            }
            if (depth >= KIRA_JSONRPC_MAX_DEPTH_STRICT) {
                return -E2BIG;
            }
            stack[depth] = (c == '{') ? '}' : ']';
            depth++;
        } else if (c == '}' || c == ']') {
            if (depth == 0U) {
                return -EINVAL;
            }
            depth--;
            if (stack[depth] != c) {
                return -EINVAL;
            }
        } else if (depth == 0U && !is_json_ws(c)) {
            return -EINVAL;
        }
    }

    if (in_string || depth != 0U || !saw_root_obj) {
        return -EINVAL;
    }
    if (!has_jsonrpc || !has_method) {
        return -EINVAL;
    }
    return 0;
}

int kira_jsonrpc_w31_selftest(void) {
    /* 1. Valid MCP tool-call JSON passes */
    const char *valid_mcp =
        "{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"tools/call\","
        "\"params\":{\"name\":\"kira.echo\","
        "\"arguments\":{\"msg\":\"hello \\\"world\\\" [nested] {ok}\"}}}";
    if (kira_jsonrpc_validate_request_strict(valid_mcp, strlen(valid_mcp)) != 0) {
        return -1;
    }

    /* 2. Nesting depth 20 rejected with -E2BIG */
    char deep[160];
    size_t pos = 0U;
    const char *prefix = "{\"jsonrpc\":\"2.0\",\"method\":\"tools/call\",\"params\":";
    size_t plen = strlen(prefix);
    memcpy(deep + pos, prefix, plen);
    pos += plen;
    for (size_t i = 0U; i < 19U; i++) {
        deep[pos++] = '[';
    }
    deep[pos++] = '0';
    for (size_t i = 0U; i < 19U; i++) {
        deep[pos++] = ']';
    }
    deep[pos++] = '}';
    deep[pos] = '\0';
    if (kira_jsonrpc_validate_request_strict(deep, pos) != -E2BIG) {
        return -2;
    }

    /* 3. Oversized payload (len > 65536) rejected with -EMSGSIZE */
    if (kira_jsonrpc_validate_request_strict(
            valid_mcp, KIRA_JSONRPC_MAX_BYTES_STRICT + 1U) != -EMSGSIZE) {
        return -3;
    }

    /* 4. Unbalanced / mismatched braces and unclosed string rejected */
    const char *unbal_extra = "{\"jsonrpc\":\"2.0\",\"method\":\"tools/list\"}}";
    if (kira_jsonrpc_validate_request_strict(unbal_extra, strlen(unbal_extra)) != -EINVAL) {
        return -4;
    }
    const char *unbal_open = "{\"jsonrpc\":\"2.0\",\"method\":\"tools/list\"";
    if (kira_jsonrpc_validate_request_strict(unbal_open, strlen(unbal_open)) != -EINVAL) {
        return -5;
    }
    const char *unbal_mismatch = "{\"jsonrpc\":\"2.0\",\"method\":\"tools/list\"]";
    if (kira_jsonrpc_validate_request_strict(unbal_mismatch, strlen(unbal_mismatch)) != -EINVAL) {
        return -6;
    }

    /* 5. Missing "method" rejected */
    const char *no_method = "{\"jsonrpc\":\"2.0\",\"id\":1,\"params\":{}}";
    if (kira_jsonrpc_validate_request_strict(no_method, strlen(no_method)) != -EINVAL) {
        return -7;
    }

    /* 6. NULL, empty, and embedded NUL rejected */
    if (kira_jsonrpc_validate_request_strict(NULL, 10U) != -EINVAL) {
        return -8;
    }
    if (kira_jsonrpc_validate_request_strict(valid_mcp, 0U) != -EINVAL) {
        return -9;
    }
    const char nul_payload[] = "{\"jsonrpc\":\"2.0\",\0\"method\":\"tools/list\"}";
    if (kira_jsonrpc_validate_request_strict(nul_payload, sizeof(nul_payload) - 1U) != -EINVAL) {
        return -10;
    }

    return 0;
}
