#include "kira_plist.h"

#include <limits.h>
#include <string.h>

/* ---------------- Common helpers ---------------- */

static void plist_store_kv(kira_plist_info_t *out, const char *key, const char *val) {
    char *dst = NULL;
    if (strcmp(key, "CFBundleIdentifier") == 0) {
        dst = out->bundle_id;
    } else if (strcmp(key, "CFBundleExecutable") == 0) {
        dst = out->executable;
    } else if (strcmp(key, "CFBundleShortVersionString") == 0) {
        dst = out->short_version;
    } else if (strcmp(key, "LSMinimumSystemVersion") == 0 ||
               strcmp(key, "MinimumOSVersion") == 0) {
        dst = out->min_os_version;
    }
    if (dst != NULL) {
        size_t n = strlen(val);
        if (n >= KIRA_PLIST_MAX_STR) {
            n = KIRA_PLIST_MAX_STR - 1u;
        }
        memcpy(dst, val, n);
        dst[n] = '\0';
    }
}

static uint64_t read_be_uint(const uint8_t *p, size_t nbytes) {
    uint64_t v = 0;
    for (size_t i = 0; i < nbytes; i++) {
        v = (v << 8) | (uint64_t)p[i];
    }
    return v;
}

/* ---------------- Binary Plist (bplist00) ---------------- */

typedef struct {
    uint8_t  offset_int_size;
    uint8_t  object_ref_size;
    uint64_t num_objects;
    uint64_t top_object;
    uint64_t offset_table_offset;
} bplist_trailer_t;

static bool valid_int_width(uint8_t w) {
    return (w == 1u || w == 2u || w == 4u || w == 8u);
}

static int bplist_get_offset(const uint8_t *buf, const bplist_trailer_t *tr,
                             uint64_t idx, uint64_t *off_out) {
    if (idx >= tr->num_objects) {
        return KIRA_PLIST_ERR_OVERFLOW;
    }
    uint64_t pos = tr->offset_table_offset + idx * (uint64_t)tr->offset_int_size;
    uint64_t off = read_be_uint(buf + pos, tr->offset_int_size);
    if (off < 8u || off >= tr->offset_table_offset) {
        return KIRA_PLIST_ERR_OVERFLOW;
    }
    *off_out = off;
    return KIRA_PLIST_OK;
}

static int bplist_read_count(const uint8_t *buf, uint64_t limit, uint64_t pos,
                             uint8_t low, uint64_t *count_out, uint64_t *next_pos) {
    if (low < 0x0Fu) {
        *count_out = (uint64_t)low;
        *next_pos = pos;
        return KIRA_PLIST_OK;
    }
    if (pos >= limit) {
        return KIRA_PLIST_ERR_TRUNCATED;
    }
    uint8_t m = buf[pos];
    if ((m & 0xF0u) != 0x10u) {
        return KIRA_PLIST_ERR_FORMAT;
    }
    uint8_t exp = (uint8_t)(m & 0x0Fu);
    if (exp > 3u) {
        return KIRA_PLIST_ERR_OVERFLOW;
    }
    size_t nbytes = (size_t)1u << exp;
    if (pos + 1u > limit || nbytes > (size_t)(limit - (pos + 1u))) {
        return KIRA_PLIST_ERR_TRUNCATED;
    }
    *count_out = read_be_uint(buf + pos + 1u, nbytes);
    *next_pos = pos + 1u + (uint64_t)nbytes;
    return KIRA_PLIST_OK;
}

static int bplist_read_str(const uint8_t *buf, const bplist_trailer_t *tr,
                           uint64_t obj_idx, char *dst, size_t dst_cap, bool *is_str) {
    uint64_t off = 0;
    int rc = bplist_get_offset(buf, tr, obj_idx, &off);
    if (rc != KIRA_PLIST_OK) {
        return rc;
    }
    uint64_t limit = tr->offset_table_offset;
    uint8_t marker = buf[off];
    uint8_t hi = (uint8_t)(marker & 0xF0u);
    uint8_t lo = (uint8_t)(marker & 0x0Fu);

    *is_str = false;
    dst[0] = '\0';

    if (hi != 0x50u && hi != 0x60u) {
        return KIRA_PLIST_OK;
    }

    uint64_t count = 0;
    uint64_t start = 0;
    rc = bplist_read_count(buf, limit, off + 1u, lo, &count, &start);
    if (rc != KIRA_PLIST_OK) {
        return rc;
    }

    if (hi == 0x50u) {
        if (count > limit - start) {
            return KIRA_PLIST_ERR_TRUNCATED;
        }
        size_t copy_n = (count < (uint64_t)(dst_cap - 1u)) ? (size_t)count : (dst_cap - 1u);
        memcpy(dst, buf + start, copy_n);
        dst[copy_n] = '\0';
        *is_str = true;
        return KIRA_PLIST_OK;
    }

    /* UTF-16BE string */
    if (count > (limit - start) / 2u) {
        return KIRA_PLIST_ERR_TRUNCATED;
    }
    size_t out_i = 0;
    for (uint64_t i = 0; i < count && out_i + 1u < dst_cap; i++) {
        uint16_t ch = (uint16_t)read_be_uint(buf + start + i * 2u, 2u);
        dst[out_i++] = (ch < 0x80u) ? (char)ch : '?';
    }
    dst[out_i] = '\0';
    *is_str = true;
    return KIRA_PLIST_OK;
}

#define KIRA_PLIST_MAX_VISITS 4096u

static int bplist_validate_obj(const uint8_t *buf, const bplist_trailer_t *tr,
                               uint64_t obj_idx, uint32_t depth, uint32_t *visits) {
    if (depth > KIRA_PLIST_MAX_DEPTH) {
        return KIRA_PLIST_ERR_DEPTH;
    }
    if (*visits >= KIRA_PLIST_MAX_VISITS) {
        return KIRA_PLIST_ERR_OVERFLOW;
    }
    (*visits)++;
    uint64_t off = 0;
    int rc = bplist_get_offset(buf, tr, obj_idx, &off);
    if (rc != KIRA_PLIST_OK) {
        return rc;
    }
    uint64_t limit = tr->offset_table_offset;
    uint8_t marker = buf[off];
    uint8_t hi = (uint8_t)(marker & 0xF0u);
    uint8_t lo = (uint8_t)(marker & 0x0Fu);
    uint64_t pos = off + 1u;

    switch (hi) {
        case 0x00u:
            if (lo != 0x00u && lo != 0x08u && lo != 0x09u && lo != 0x0Fu) {
                return KIRA_PLIST_ERR_FORMAT;
            }
            return KIRA_PLIST_OK;
        case 0x10u:
        case 0x20u: {
            if (lo > 4u) {
                return KIRA_PLIST_ERR_OVERFLOW;
            }
            uint64_t n = (uint64_t)1u << lo;
            return (n <= limit - pos) ? KIRA_PLIST_OK : KIRA_PLIST_ERR_TRUNCATED;
        }
        case 0x30u:
            if (lo != 0x03u) {
                return KIRA_PLIST_ERR_FORMAT;
            }
            return (8u <= limit - pos) ? KIRA_PLIST_OK : KIRA_PLIST_ERR_TRUNCATED;
        case 0x40u:
        case 0x50u: {
            uint64_t count = 0, start = 0;
            rc = bplist_read_count(buf, limit, pos, lo, &count, &start);
            if (rc != KIRA_PLIST_OK) return rc;
            return (count <= limit - start) ? KIRA_PLIST_OK : KIRA_PLIST_ERR_TRUNCATED;
        }
        case 0x60u: {
            uint64_t count = 0, start = 0;
            rc = bplist_read_count(buf, limit, pos, lo, &count, &start);
            if (rc != KIRA_PLIST_OK) return rc;
            return (count <= (limit - start) / 2u) ? KIRA_PLIST_OK : KIRA_PLIST_ERR_TRUNCATED;
        }
        case 0x80u: {
            uint64_t n = (uint64_t)lo + 1u;
            return (n <= limit - pos) ? KIRA_PLIST_OK : KIRA_PLIST_ERR_TRUNCATED;
        }
        case 0xA0u:
        case 0xC0u: {
            uint64_t count = 0, start = 0;
            rc = bplist_read_count(buf, limit, pos, lo, &count, &start);
            if (rc != KIRA_PLIST_OK) return rc;
            if (count > tr->num_objects || count > (limit - start) / tr->object_ref_size) {
                return KIRA_PLIST_ERR_OVERFLOW;
            }
            for (uint64_t i = 0; i < count; i++) {
                uint64_t ref = read_be_uint(buf + start + i * tr->object_ref_size, tr->object_ref_size);
                rc = bplist_validate_obj(buf, tr, ref, depth + 1u, visits);
                if (rc != KIRA_PLIST_OK) return rc;
            }
            return KIRA_PLIST_OK;
        }
        case 0xD0u: {
            uint64_t count = 0, start = 0;
            rc = bplist_read_count(buf, limit, pos, lo, &count, &start);
            if (rc != KIRA_PLIST_OK) return rc;
            if (count > tr->num_objects || count > (limit - start) / (2u * (uint64_t)tr->object_ref_size)) {
                return KIRA_PLIST_ERR_OVERFLOW;
            }
            uint64_t vals_start = start + count * (uint64_t)tr->object_ref_size;
            for (uint64_t i = 0; i < count; i++) {
                uint64_t kref = read_be_uint(buf + start + i * tr->object_ref_size, tr->object_ref_size);
                uint64_t vref = read_be_uint(buf + vals_start + i * tr->object_ref_size, tr->object_ref_size);
                rc = bplist_validate_obj(buf, tr, kref, depth + 1u, visits);
                if (rc != KIRA_PLIST_OK) return rc;
                rc = bplist_validate_obj(buf, tr, vref, depth + 1u, visits);
                if (rc != KIRA_PLIST_OK) return rc;
            }
            return KIRA_PLIST_OK;
        }
        default:
            return KIRA_PLIST_ERR_FORMAT;
    }
}

static int parse_bplist(const uint8_t *buf, size_t len, kira_plist_info_t *out) {
    if (len < 40u) {
        return KIRA_PLIST_ERR_TRUNCATED;
    }
    const uint8_t *t = buf + (len - 32u);
    bplist_trailer_t tr;
    tr.offset_int_size     = t[6];
    tr.object_ref_size     = t[7];
    tr.num_objects         = read_be_uint(t + 8, 8);
    tr.top_object          = read_be_uint(t + 16, 8);
    tr.offset_table_offset = read_be_uint(t + 24, 8);

    if (!valid_int_width(tr.offset_int_size) || !valid_int_width(tr.object_ref_size)) {
        return KIRA_PLIST_ERR_FORMAT;
    }
    if (tr.num_objects == 0u || tr.num_objects > KIRA_PLIST_MAX_OBJS) {
        return KIRA_PLIST_ERR_OVERFLOW;
    }
    if (tr.top_object >= tr.num_objects) {
        return KIRA_PLIST_ERR_OVERFLOW;
    }
    uint64_t body_end = (uint64_t)(len - 32u);
    if (tr.offset_table_offset < 8u || tr.offset_table_offset >= body_end) {
        return KIRA_PLIST_ERR_OVERFLOW;
    }
    if (tr.num_objects > (body_end - tr.offset_table_offset) / (uint64_t)tr.offset_int_size) {
        return KIRA_PLIST_ERR_OVERFLOW;
    }

    uint32_t visits = 0u;
    int rc = bplist_validate_obj(buf, &tr, tr.top_object, 1u, &visits);
    if (rc != KIRA_PLIST_OK) {
        return rc;
    }

    uint64_t top_off = 0;
    rc = bplist_get_offset(buf, &tr, tr.top_object, &top_off);
    if (rc != KIRA_PLIST_OK) {
        return rc;
    }
    uint8_t marker = buf[top_off];
    if ((marker & 0xF0u) != 0xD0u) {
        return KIRA_PLIST_ERR_FORMAT;
    }

    uint64_t count = 0, start = 0;
    rc = bplist_read_count(buf, tr.offset_table_offset, top_off + 1u, (uint8_t)(marker & 0x0Fu), &count, &start);
    if (rc != KIRA_PLIST_OK) {
        return rc;
    }

    uint64_t vals_start = start + count * (uint64_t)tr.object_ref_size;
    char key_buf[KIRA_PLIST_MAX_STR];
    char val_buf[KIRA_PLIST_MAX_STR];

    for (uint64_t i = 0; i < count; i++) {
        uint64_t kref = read_be_uint(buf + start + i * tr.object_ref_size, tr.object_ref_size);
        uint64_t vref = read_be_uint(buf + vals_start + i * tr.object_ref_size, tr.object_ref_size);
        bool k_is_str = false, v_is_str = false;
        rc = bplist_read_str(buf, &tr, kref, key_buf, sizeof(key_buf), &k_is_str);
        if (rc != KIRA_PLIST_OK) return rc;
        rc = bplist_read_str(buf, &tr, vref, val_buf, sizeof(val_buf), &v_is_str);
        if (rc != KIRA_PLIST_OK) return rc;
        if (k_is_str && v_is_str) {
            plist_store_kv(out, key_buf, val_buf);
        }
        out->entry_count++;
    }

    out->is_binary = true;
    return KIRA_PLIST_OK;
}

/* ---------------- XML Property List ---------------- */

typedef struct {
    const char *p;
    size_t      len;
    size_t      pos;
} xml_cursor_t;

static bool is_ws(char c) {
    return (c == ' ' || c == '\t' || c == '\r' || c == '\n');
}

static void xml_skip_ws(xml_cursor_t *c) {
    while (c->pos < c->len && is_ws(c->p[c->pos])) {
        c->pos++;
    }
}

static bool xml_starts_with(const xml_cursor_t *c, const char *lit) {
    size_t n = strlen(lit);
    return (c->pos + n <= c->len) && (memcmp(c->p + c->pos, lit, n) == 0);
}

static int xml_skip_ignored(xml_cursor_t *c) {
    for (;;) {
        xml_skip_ws(c);
        if (xml_starts_with(c, "<!--")) {
            c->pos += 4u;
            bool found = false;
            while (c->pos + 3u <= c->len) {
                if (memcmp(c->p + c->pos, "-->", 3u) == 0) {
                    c->pos += 3u;
                    found = true;
                    break;
                }
                c->pos++;
            }
            if (!found) return KIRA_PLIST_ERR_TRUNCATED;
        } else if (xml_starts_with(c, "<?")) {
            c->pos += 2u;
            bool found = false;
            while (c->pos + 2u <= c->len) {
                if (memcmp(c->p + c->pos, "?>", 2u) == 0) {
                    c->pos += 2u;
                    found = true;
                    break;
                }
                c->pos++;
            }
            if (!found) return KIRA_PLIST_ERR_TRUNCATED;
        } else if (xml_starts_with(c, "<!DOCTYPE")) {
            c->pos += 9u;
            bool found = false;
            while (c->pos < c->len) {
                if (c->p[c->pos++] == '>') {
                    found = true;
                    break;
                }
            }
            if (!found) return KIRA_PLIST_ERR_TRUNCATED;
        } else {
            return KIRA_PLIST_OK;
        }
    }
}

static int xml_read_tag(xml_cursor_t *c, char *name, size_t cap,
                        bool *is_close, bool *is_self_close) {
    int rc = xml_skip_ignored(c);
    if (rc != KIRA_PLIST_OK) return rc;
    if (c->pos >= c->len) return KIRA_PLIST_ERR_TRUNCATED;
    if (c->p[c->pos] != '<') return KIRA_PLIST_ERR_FORMAT;
    c->pos++;

    *is_close = false;
    *is_self_close = false;
    if (c->pos < c->len && c->p[c->pos] == '/') {
        *is_close = true;
        c->pos++;
    }

    size_t n = 0;
    while (c->pos < c->len) {
        char ch = c->p[c->pos];
        if (is_ws(ch) || ch == '>' || ch == '/') break;
        if (n + 1u < cap) name[n++] = ch;
        c->pos++;
    }
    name[n] = '\0';
    if (n == 0u) return KIRA_PLIST_ERR_FORMAT;

    /* Skip attributes until '>' */
    while (c->pos < c->len && c->p[c->pos] != '>') {
        if (c->p[c->pos] == '/' && c->pos + 1u < c->len && c->p[c->pos + 1u] == '>') {
            *is_self_close = true;
            c->pos += 2u;
            return KIRA_PLIST_OK;
        }
        c->pos++;
    }
    if (c->pos >= c->len) return KIRA_PLIST_ERR_TRUNCATED;
    c->pos++; /* consume '>' */
    return KIRA_PLIST_OK;
}

static int xml_read_text_until_close(xml_cursor_t *c, const char *tag_name,
                                     char *dst, size_t dst_cap) {
    size_t out_i = 0;
    while (c->pos < c->len && c->p[c->pos] != '<') {
        char ch = c->p[c->pos++];
        if (ch == '&') {
            if (c->pos + 4u <= c->len && memcmp(c->p + c->pos, "amp;", 4u) == 0) {
                ch = '&'; c->pos += 4u;
            } else if (c->pos + 3u <= c->len && memcmp(c->p + c->pos, "lt;", 3u) == 0) {
                ch = '<'; c->pos += 3u;
            } else if (c->pos + 3u <= c->len && memcmp(c->p + c->pos, "gt;", 3u) == 0) {
                ch = '>'; c->pos += 3u;
            } else if (c->pos + 5u <= c->len && memcmp(c->p + c->pos, "quot;", 5u) == 0) {
                ch = '"'; c->pos += 5u;
            } else if (c->pos + 5u <= c->len && memcmp(c->p + c->pos, "apos;", 5u) == 0) {
                ch = '\''; c->pos += 5u;
            }
        }
        if (dst != NULL && out_i + 1u < dst_cap) {
            dst[out_i++] = ch;
        }
    }
    if (dst != NULL && dst_cap > 0u) {
        dst[out_i] = '\0';
    }

    char close_name[32];
    bool is_close = false, is_self = false;
    int rc = xml_read_tag(c, close_name, sizeof(close_name), &is_close, &is_self);
    if (rc != KIRA_PLIST_OK) return rc;
    if (!is_close || strcmp(close_name, tag_name) != 0) {
        return KIRA_PLIST_ERR_FORMAT;
    }
    return KIRA_PLIST_OK;
}

static int xml_parse_value(xml_cursor_t *c, uint32_t depth,
                           char *str_out, size_t str_cap, bool *got_str);

static int xml_parse_dict(xml_cursor_t *c, uint32_t depth, kira_plist_info_t *top_out) {
    if (depth > KIRA_PLIST_MAX_DEPTH) {
        return KIRA_PLIST_ERR_DEPTH;
    }
    char tag[32];
    char key_buf[KIRA_PLIST_MAX_STR];
    char val_buf[KIRA_PLIST_MAX_STR];

    for (;;) {
        bool is_close = false, is_self = false;
        int rc = xml_read_tag(c, tag, sizeof(tag), &is_close, &is_self);
        if (rc != KIRA_PLIST_OK) return rc;
        if (is_close) {
            return (strcmp(tag, "dict") == 0) ? KIRA_PLIST_OK : KIRA_PLIST_ERR_FORMAT;
        }
        if (strcmp(tag, "key") != 0 || is_self) {
            return KIRA_PLIST_ERR_FORMAT;
        }
        rc = xml_read_text_until_close(c, "key", key_buf, sizeof(key_buf));
        if (rc != KIRA_PLIST_OK) return rc;

        bool got_str = false;
        val_buf[0] = '\0';
        rc = xml_parse_value(c, depth + 1u,
                             (top_out != NULL) ? val_buf : NULL,
                             (top_out != NULL) ? sizeof(val_buf) : 0u,
                             &got_str);
        if (rc != KIRA_PLIST_OK) return rc;

        if (top_out != NULL) {
            if (got_str) {
                plist_store_kv(top_out, key_buf, val_buf);
            }
            top_out->entry_count++;
        }
    }
}

static int xml_parse_array(xml_cursor_t *c, uint32_t depth) {
    if (depth > KIRA_PLIST_MAX_DEPTH) {
        return KIRA_PLIST_ERR_DEPTH;
    }
    for (;;) {
        int rc = xml_skip_ignored(c);
        if (rc != KIRA_PLIST_OK) return rc;
        if (xml_starts_with(c, "</array>")) {
            c->pos += 8u;
            return KIRA_PLIST_OK;
        }
        bool got_str = false;
        rc = xml_parse_value(c, depth + 1u, NULL, 0u, &got_str);
        if (rc != KIRA_PLIST_OK) return rc;
    }
}

static int xml_parse_value(xml_cursor_t *c, uint32_t depth,
                           char *str_out, size_t str_cap, bool *got_str) {
    if (depth > KIRA_PLIST_MAX_DEPTH) {
        return KIRA_PLIST_ERR_DEPTH;
    }
    char tag[32];
    bool is_close = false, is_self = false;
    int rc = xml_read_tag(c, tag, sizeof(tag), &is_close, &is_self);
    if (rc != KIRA_PLIST_OK) return rc;
    if (is_close) return KIRA_PLIST_ERR_FORMAT;

    *got_str = false;

    if (strcmp(tag, "string") == 0) {
        if (is_self) {
            if (str_out != NULL && str_cap > 0u) str_out[0] = '\0';
            *got_str = true;
            return KIRA_PLIST_OK;
        }
        rc = xml_read_text_until_close(c, "string", str_out, str_cap);
        if (rc == KIRA_PLIST_OK) *got_str = true;
        return rc;
    }
    if (strcmp(tag, "true") == 0 || strcmp(tag, "false") == 0) {
        if (is_self) return KIRA_PLIST_OK;
        return xml_read_text_until_close(c, tag, NULL, 0u);
    }
    if (strcmp(tag, "integer") == 0 || strcmp(tag, "real") == 0 ||
        strcmp(tag, "data") == 0 || strcmp(tag, "date") == 0) {
        if (is_self) return KIRA_PLIST_OK;
        return xml_read_text_until_close(c, tag, NULL, 0u);
    }
    if (strcmp(tag, "dict") == 0) {
        if (is_self) return KIRA_PLIST_OK;
        return xml_parse_dict(c, depth, NULL);
    }
    if (strcmp(tag, "array") == 0) {
        if (is_self) return KIRA_PLIST_OK;
        return xml_parse_array(c, depth);
    }
    return KIRA_PLIST_ERR_FORMAT;
}

static int parse_xml_plist(const uint8_t *buf, size_t len, kira_plist_info_t *out) {
    xml_cursor_t c = { (const char *)buf, len, 0u };
    char tag[32];
    bool is_close = false, is_self = false;

    int rc = xml_read_tag(&c, tag, sizeof(tag), &is_close, &is_self);
    if (rc != KIRA_PLIST_OK) return rc;
    if (is_close || is_self || strcmp(tag, "plist") != 0) {
        return KIRA_PLIST_ERR_FORMAT;
    }

    rc = xml_read_tag(&c, tag, sizeof(tag), &is_close, &is_self);
    if (rc != KIRA_PLIST_OK) return rc;
    if (is_close || strcmp(tag, "dict") != 0) {
        return KIRA_PLIST_ERR_FORMAT;
    }
    if (!is_self) {
        rc = xml_parse_dict(&c, 1u, out);
        if (rc != KIRA_PLIST_OK) return rc;
    }

    rc = xml_read_tag(&c, tag, sizeof(tag), &is_close, &is_self);
    if (rc != KIRA_PLIST_OK) return rc;
    if (!is_close || strcmp(tag, "plist") != 0) {
        return KIRA_PLIST_ERR_FORMAT;
    }

    out->is_binary = false;
    return KIRA_PLIST_OK;
}

/* ---------------- Public API ---------------- */

int kira_plist_parse_buf(const uint8_t *buf, size_t len, kira_plist_info_t *out) {
    if (buf == NULL || out == NULL) {
        return KIRA_PLIST_ERR_INVAL;
    }
    memset(out, 0, sizeof(*out));
    if (len == 0u) {
        return KIRA_PLIST_ERR_TRUNCATED;
    }
    if (len > KIRA_PLIST_MAX_BYTES) {
        return KIRA_PLIST_ERR_OVERFLOW;
    }
    if (len >= 8u && memcmp(buf, "bplist00", 8u) == 0) {
        return parse_bplist(buf, len, out);
    }
    return parse_xml_plist(buf, len, out);
}

int kira_plist_selftest(void) {
    static const char xml_sample[] =
        "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
        "<plist version=\"1.0\"><dict>"
        "<key>CFBundleIdentifier</key><string>org.kiraos.demo</string>"
        "<key>CFBundleExecutable</key><string>KiraDemo</string>"
        "<key>CFBundleShortVersionString</key><string>1.2.3</string>"
        "<key>LSMinimumSystemVersion</key><string>14.0</string>"
        "</dict></plist>";

    kira_plist_info_t info;
    if (kira_plist_parse_buf((const uint8_t *)xml_sample, sizeof(xml_sample) - 1u, &info) != KIRA_PLIST_OK) {
        return -1;
    }
    if (info.is_binary || info.entry_count != 4u ||
        strcmp(info.bundle_id, "org.kiraos.demo") != 0 ||
        strcmp(info.executable, "KiraDemo") != 0 ||
        strcmp(info.short_version, "1.2.3") != 0 ||
        strcmp(info.min_os_version, "14.0") != 0) {
        return -2;
    }

    /* Minimal valid bplist00: 1 dict with 1 key "CFBundleIdentifier" -> "org.kiraos.bin" */
    static const uint8_t bplist_sample[] = {
        'b','p','l','i','s','t','0','0',
        0xD1, 0x01, 0x02,                                           /* obj 0 @ 8: dict(1) */
        0x5F, 0x10, 0x12,                                           /* obj 1 @ 11: ascii(18) */
        'C','F','B','u','n','d','l','e','I','d','e','n','t','i','f','i','e','r',
        0x5E, 'o','r','g','.','k','i','r','a','o','s','.','b','i','n', /* obj 2 @ 32: ascii(14) */
        0x08, 0x0B, 0x20,                                           /* offset table @ 47 */
        /* 32-byte trailer */
        0,0,0,0,0,0, 1, 1,
        0,0,0,0,0,0,0,3,
        0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,47
    };
    if (kira_plist_parse_buf(bplist_sample, sizeof(bplist_sample), &info) != KIRA_PLIST_OK) {
        return -3;
    }
    if (!info.is_binary || info.entry_count != 1u ||
        strcmp(info.bundle_id, "org.kiraos.bin") != 0) {
        return -4;
    }

    /* Truncated bplist must fail */
    if (kira_plist_parse_buf(bplist_sample, 20u, &info) == KIRA_PLIST_OK) {
        return -5;
    }
    return 0;
}
