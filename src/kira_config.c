#include "kira_config.h"

#include <ctype.h>
#include <errno.h>
#include <inttypes.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* -------------------------------------------------------------------------- */
/* Internal helpers                                                           */
/* -------------------------------------------------------------------------- */

static char *kira_strdup(const char *s) {
    size_t len = strlen(s);
    char *copy = (char *)malloc(len + 1U);
    if (!copy) {
        return NULL;
    }
    memcpy(copy, s, len + 1U);
    return copy;
}

static bool is_valid_key(const char *key) {
    if (!key || key[0] == '\0') {
        return false;
    }
    size_t len = strlen(key);
    if (len >= KIRA_CONFIG_KEY_MAX) {
        return false;
    }
    if (key[0] == '.' || key[len - 1U] == '.') {
        return false;
    }
    for (size_t i = 0; i < len; ++i) {
        unsigned char c = (unsigned char)key[i];
        if (c <= 0x20U || c >= 0x7FU) {
            return false;
        }
        if (c == '=' || c == '#' || c == ';' || c == '[' || c == ']') {
            return false;
        }
        if (c == '.' && i + 1U < len && key[i + 1U] == '.') {
            return false;
        }
    }
    return true;
}

static bool is_valid_section(const char *sec) {
    if (!sec || sec[0] == '\0') {
        return false;
    }
    size_t len = strlen(sec);
    if (len >= KIRA_CONFIG_KEY_MAX) {
        return false;
    }
    for (size_t i = 0; i < len; ++i) {
        unsigned char c = (unsigned char)sec[i];
        if (c <= 0x20U || c >= 0x7FU) {
            return false;
        }
        if (c == '=' || c == '#' || c == ';' || c == '[' || c == ']' || c == '.') {
            return false;
        }
    }
    return true;
}

static int find_entry_index(const kira_config_t *cfg, const char *key) {
    if (!cfg || !key) {
        return -1;
    }
    for (size_t i = 0; i < cfg->count; ++i) {
        if (strcmp(cfg->entries[i].key, key) == 0) {
            return (int)i;
        }
    }
    return -1;
}

static int ensure_capacity(kira_config_t *cfg, size_t needed) {
    if (cfg->capacity >= needed) {
        return KIRA_CONFIG_OK;
    }
    size_t new_cap = (cfg->capacity == 0U) ? 16U : cfg->capacity * 2U;
    while (new_cap < needed) {
        if (new_cap > SIZE_MAX / 2U) {
            return KIRA_CONFIG_ERR_NOMEM;
        }
        new_cap *= 2U;
    }
    kira_config_entry_t *next = (kira_config_entry_t *)realloc(
        cfg->entries, new_cap * sizeof(kira_config_entry_t));
    if (!next) {
        return KIRA_CONFIG_ERR_NOMEM;
    }
    cfg->entries  = next;
    cfg->capacity = new_cap;
    return KIRA_CONFIG_OK;
}

static bool ascii_iequals(const char *a, const char *b) {
    while (*a && *b) {
        if (tolower((unsigned char)*a) != tolower((unsigned char)*b)) {
            return false;
        }
        ++a;
        ++b;
    }
    return (*a == '\0' && *b == '\0');
}

static const char *skip_ws(const char *p) {
    while (*p == ' ' || *p == '\t' || *p == '\r') {
        ++p;
    }
    return p;
}

/* -------------------------------------------------------------------------- */
/* Lifecycle                                                                  */
/* -------------------------------------------------------------------------- */

void kira_config_init(kira_config_t *cfg) {
    if (!cfg) {
        return;
    }
    cfg->entries  = NULL;
    cfg->count    = 0U;
    cfg->capacity = 0U;
}

void kira_config_clear(kira_config_t *cfg) {
    if (!cfg) {
        return;
    }
    for (size_t i = 0; i < cfg->count; ++i) {
        free(cfg->entries[i].key);
        free(cfg->entries[i].value);
    }
    cfg->count = 0U;
}

void kira_config_free(kira_config_t *cfg) {
    if (!cfg) {
        return;
    }
    kira_config_clear(cfg);
    free(cfg->entries);
    cfg->entries  = NULL;
    cfg->capacity = 0U;
}

size_t kira_config_count(const kira_config_t *cfg) {
    return cfg ? cfg->count : 0U;
}

bool kira_config_has_key(const kira_config_t *cfg, const char *key) {
    return find_entry_index(cfg, key) >= 0;
}

/* -------------------------------------------------------------------------- */
/* String API                                                                 */
/* -------------------------------------------------------------------------- */

int kira_config_set_str(kira_config_t *cfg, const char *key, const char *value) {
    if (!cfg || !value || !is_valid_key(key)) {
        return KIRA_CONFIG_ERR_ARGS;
    }
    if (strlen(value) >= KIRA_CONFIG_VAL_MAX) {
        return KIRA_CONFIG_ERR_OVERFLOW;
    }

    int idx = find_entry_index(cfg, key);
    if (idx >= 0) {
        char *val_copy = kira_strdup(value);
        if (!val_copy) {
            return KIRA_CONFIG_ERR_NOMEM;
        }
        free(cfg->entries[idx].value);
        cfg->entries[idx].value = val_copy;
        return KIRA_CONFIG_OK;
    }

    int rc = ensure_capacity(cfg, cfg->count + 1U);
    if (rc != KIRA_CONFIG_OK) {
        return rc;
    }

    char *key_copy = kira_strdup(key);
    char *val_copy = kira_strdup(value);
    if (!key_copy || !val_copy) {
        free(key_copy);
        free(val_copy);
        return KIRA_CONFIG_ERR_NOMEM;
    }

    cfg->entries[cfg->count].key   = key_copy;
    cfg->entries[cfg->count].value = val_copy;
    cfg->count++;
    return KIRA_CONFIG_OK;
}

int kira_config_get_str(const kira_config_t *cfg, const char *key,
                        char *out_buf, size_t out_size) {
    if (!cfg || !key || !out_buf || out_size == 0U) {
        return KIRA_CONFIG_ERR_ARGS;
    }
    int idx = find_entry_index(cfg, key);
    if (idx < 0) {
        return KIRA_CONFIG_ERR_NOT_FOUND;
    }
    size_t len = strlen(cfg->entries[idx].value);
    if (len + 1U > out_size) {
        return KIRA_CONFIG_ERR_OVERFLOW;
    }
    memcpy(out_buf, cfg->entries[idx].value, len + 1U);
    return KIRA_CONFIG_OK;
}

const char *kira_config_get_str_or(const kira_config_t *cfg, const char *key,
                                   const char *default_val) {
    if (!cfg || !key) {
        return default_val;
    }
    int idx = find_entry_index(cfg, key);
    if (idx < 0) {
        return default_val;
    }
    return cfg->entries[idx].value;
}

/* -------------------------------------------------------------------------- */
/* Integer API                                                                */
/* -------------------------------------------------------------------------- */

int kira_config_set_int(kira_config_t *cfg, const char *key, int64_t value) {
    char buf[32];
    int n = snprintf(buf, sizeof(buf), "%" PRId64, value);
    if (n < 0 || (size_t)n >= sizeof(buf)) {
        return KIRA_CONFIG_ERR_OVERFLOW;
    }
    return kira_config_set_str(cfg, key, buf);
}

int kira_config_get_int(const kira_config_t *cfg, const char *key, int64_t *out_value) {
    if (!cfg || !key || !out_value) {
        return KIRA_CONFIG_ERR_ARGS;
    }
    int idx = find_entry_index(cfg, key);
    if (idx < 0) {
        return KIRA_CONFIG_ERR_NOT_FOUND;
    }

    const char *s = skip_ws(cfg->entries[idx].value);
    if (*s == '\0') {
        return KIRA_CONFIG_ERR_TYPE;
    }

    errno = 0;
    char *end = NULL;
    long long parsed = strtoll(s, &end, 10);
    if (errno == ERANGE || end == s) {
        return KIRA_CONFIG_ERR_TYPE;
    }
    end = (char *)skip_ws(end);
    if (*end != '\0') {
        return KIRA_CONFIG_ERR_TYPE;
    }

    *out_value = (int64_t)parsed;
    return KIRA_CONFIG_OK;
}

int64_t kira_config_get_int_or(const kira_config_t *cfg, const char *key, int64_t default_val) {
    int64_t v = default_val;
    if (kira_config_get_int(cfg, key, &v) == KIRA_CONFIG_OK) {
        return v;
    }
    return default_val;
}

/* -------------------------------------------------------------------------- */
/* Boolean API                                                                */
/* -------------------------------------------------------------------------- */

int kira_config_set_bool(kira_config_t *cfg, const char *key, bool value) {
    return kira_config_set_str(cfg, key, value ? "true" : "false");
}

int kira_config_get_bool(const kira_config_t *cfg, const char *key, bool *out_value) {
    if (!cfg || !key || !out_value) {
        return KIRA_CONFIG_ERR_ARGS;
    }
    int idx = find_entry_index(cfg, key);
    if (idx < 0) {
        return KIRA_CONFIG_ERR_NOT_FOUND;
    }

    const char *s = cfg->entries[idx].value;
    if (ascii_iequals(s, "true") || ascii_iequals(s, "1") ||
        ascii_iequals(s, "yes")  || ascii_iequals(s, "on")) {
        *out_value = true;
        return KIRA_CONFIG_OK;
    }
    if (ascii_iequals(s, "false") || ascii_iequals(s, "0") ||
        ascii_iequals(s, "no")    || ascii_iequals(s, "off")) {
        *out_value = false;
        return KIRA_CONFIG_OK;
    }
    return KIRA_CONFIG_ERR_TYPE;
}

bool kira_config_get_bool_or(const kira_config_t *cfg, const char *key, bool default_val) {
    bool v = default_val;
    if (kira_config_get_bool(cfg, key, &v) == KIRA_CONFIG_OK) {
        return v;
    }
    return default_val;
}

/* -------------------------------------------------------------------------- */
/* Deletion                                                                   */
/* -------------------------------------------------------------------------- */

int kira_config_delete_key(kira_config_t *cfg, const char *key) {
    if (!cfg || !key) {
        return KIRA_CONFIG_ERR_ARGS;
    }
    int idx = find_entry_index(cfg, key);
    if (idx < 0) {
        return KIRA_CONFIG_ERR_NOT_FOUND;
    }
    free(cfg->entries[idx].key);
    free(cfg->entries[idx].value);

    size_t u = (size_t)idx;
    if (u + 1U < cfg->count) {
        memmove(&cfg->entries[u],
                &cfg->entries[u + 1U],
                (cfg->count - u - 1U) * sizeof(kira_config_entry_t));
    }
    cfg->count--;
    return KIRA_CONFIG_OK;
}

/* -------------------------------------------------------------------------- */
/* INI Parser (comment, whitespace, section & quoted-value tolerant)          */
/* -------------------------------------------------------------------------- */

static int parse_quoted_value(const char *p, char quote, char *out_val, size_t out_size) {
    size_t out_len = 0U;
    ++p; /* skip opening quote */
    bool closed = false;

    while (*p != '\0') {
        if (*p == '\\' && quote == '"') {
            ++p;
            if (*p == '\0') {
                return KIRA_CONFIG_ERR_PARSE;
            }
            char decoded = *p;
            switch (*p) {
                case 'n':  decoded = '\n'; break;
                case 'r':  decoded = '\r'; break;
                case 't':  decoded = '\t'; break;
                case '\\': decoded = '\\'; break;
                case '"':  decoded = '"';  break;
                default:   decoded = *p;   break;
            }
            if (out_len + 1U >= out_size) {
                return KIRA_CONFIG_ERR_OVERFLOW;
            }
            out_val[out_len++] = decoded;
            ++p;
        } else if (*p == quote) {
            closed = true;
            ++p;
            break;
        } else {
            if (out_len + 1U >= out_size) {
                return KIRA_CONFIG_ERR_OVERFLOW;
            }
            out_val[out_len++] = *p++;
        }
    }

    if (!closed) {
        return KIRA_CONFIG_ERR_PARSE;
    }

    p = skip_ws(p);
    if (*p != '\0' && *p != '#' && *p != ';') {
        return KIRA_CONFIG_ERR_PARSE;
    }

    out_val[out_len] = '\0';
    return KIRA_CONFIG_OK;
}

static int parse_unquoted_value(const char *p, char *out_val, size_t out_size) {
    const char *end = p;
    while (*end != '\0' && *end != '#' && *end != ';') {
        ++end;
    }
    while (end > p && (end[-1] == ' ' || end[-1] == '\t' || end[-1] == '\r')) {
        --end;
    }
    size_t len = (size_t)(end - p);
    if (len >= out_size) {
        return KIRA_CONFIG_ERR_OVERFLOW;
    }
    memcpy(out_val, p, len);
    out_val[len] = '\0';
    return KIRA_CONFIG_OK;
}

static int parse_line(kira_config_t *cfg, const char *line, char *cur_section, size_t sec_size) {
    const char *p = skip_ws(line);
    if (*p == '\0' || *p == '#' || *p == ';') {
        return KIRA_CONFIG_OK;
    }

    /* Section header: [section] */
    if (*p == '[') {
        ++p;
        p = skip_ws(p);
        const char *close = strchr(p, ']');
        if (!close) {
            return KIRA_CONFIG_ERR_PARSE;
        }
        const char *sec_end = close;
        while (sec_end > p && (sec_end[-1] == ' ' || sec_end[-1] == '\t')) {
            --sec_end;
        }
        size_t sec_len = (size_t)(sec_end - p);
        if (sec_len == 0U || sec_len >= sec_size) {
            return KIRA_CONFIG_ERR_PARSE;
        }
        char tmp_sec[KIRA_CONFIG_KEY_MAX];
        memcpy(tmp_sec, p, sec_len);
        tmp_sec[sec_len] = '\0';
        if (!is_valid_section(tmp_sec)) {
            return KIRA_CONFIG_ERR_PARSE;
        }
        const char *after = skip_ws(close + 1);
        if (*after != '\0' && *after != '#' && *after != ';') {
            return KIRA_CONFIG_ERR_PARSE;
        }
        memcpy(cur_section, tmp_sec, sec_len + 1U);
        return KIRA_CONFIG_OK;
    }

    /* Key = Value */
    const char *eq = strchr(p, '=');
    if (!eq) {
        return KIRA_CONFIG_ERR_PARSE;
    }

    const char *key_end = eq;
    while (key_end > p && (key_end[-1] == ' ' || key_end[-1] == '\t')) {
        --key_end;
    }
    size_t key_len = (size_t)(key_end - p);
    if (key_len == 0U || key_len >= KIRA_CONFIG_KEY_MAX) {
        return KIRA_CONFIG_ERR_PARSE;
    }

    char raw_key[KIRA_CONFIG_KEY_MAX];
    memcpy(raw_key, p, key_len);
    raw_key[key_len] = '\0';

    char full_key[KIRA_CONFIG_KEY_MAX];
    if (cur_section[0] != '\0') {
        int n = snprintf(full_key, sizeof(full_key), "%s.%s", cur_section, raw_key);
        if (n < 0 || (size_t)n >= sizeof(full_key)) {
            return KIRA_CONFIG_ERR_OVERFLOW;
        }
    } else {
        memcpy(full_key, raw_key, key_len + 1U);
    }

    if (!is_valid_key(full_key)) {
        return KIRA_CONFIG_ERR_PARSE;
    }

    const char *val_p = skip_ws(eq + 1);
    char val_buf[KIRA_CONFIG_VAL_MAX];
    int rc;
    if (*val_p == '"' || *val_p == '\'') {
        rc = parse_quoted_value(val_p, *val_p, val_buf, sizeof(val_buf));
    } else {
        rc = parse_unquoted_value(val_p, val_buf, sizeof(val_buf));
    }
    if (rc != KIRA_CONFIG_OK) {
        return rc;
    }

    return kira_config_set_str(cfg, full_key, val_buf);
}

int kira_config_parse_string(kira_config_t *cfg, const char *text) {
    if (!cfg || !text) {
        return KIRA_CONFIG_ERR_ARGS;
    }

    /* Skip UTF-8 BOM if present */
    const unsigned char *u = (const unsigned char *)text;
    if (u[0] == 0xEFU && u[1] == 0xBBU && u[2] == 0xBFU) {
        text += 3;
    }

    char cur_section[KIRA_CONFIG_KEY_MAX];
    cur_section[0] = '\0';

    const char *p = text;
    while (*p != '\0') {
        const char *nl = strchr(p, '\n');
        size_t line_len = nl ? (size_t)(nl - p) : strlen(p);
        if (line_len > 0U && p[line_len - 1U] == '\r') {
            --line_len;
        }

        char *line_buf = (char *)malloc(line_len + 1U);
        if (!line_buf) {
            return KIRA_CONFIG_ERR_NOMEM;
        }
        memcpy(line_buf, p, line_len);
        line_buf[line_len] = '\0';

        int rc = parse_line(cfg, line_buf, cur_section, sizeof(cur_section));
        free(line_buf);
        if (rc != KIRA_CONFIG_OK) {
            return rc;
        }

        if (!nl) {
            break;
        }
        p = nl + 1;
    }

    return KIRA_CONFIG_OK;
}

int kira_config_load(kira_config_t *cfg, const char *path) {
    if (!cfg || !path || path[0] == '\0') {
        return KIRA_CONFIG_ERR_ARGS;
    }

    FILE *fp = fopen(path, "rb");
    if (!fp) {
        return KIRA_CONFIG_ERR_IO;
    }

    if (fseek(fp, 0L, SEEK_END) != 0) {
        fclose(fp);
        return KIRA_CONFIG_ERR_IO;
    }
    long fsize = ftell(fp);
    if (fsize < 0L) {
        fclose(fp);
        return KIRA_CONFIG_ERR_IO;
    }
    if (fseek(fp, 0L, SEEK_SET) != 0) {
        fclose(fp);
        return KIRA_CONFIG_ERR_IO;
    }

    size_t sz = (size_t)fsize;
    char *buf = (char *)malloc(sz + 1U);
    if (!buf) {
        fclose(fp);
        return KIRA_CONFIG_ERR_NOMEM;
    }

    size_t nread = (sz > 0U) ? fread(buf, 1U, sz, fp) : 0U;
    int read_err = ferror(fp);
    fclose(fp);

    if (read_err || nread != sz) {
        free(buf);
        return KIRA_CONFIG_ERR_IO;
    }
    buf[sz] = '\0';

    /* Parse into a temporary store first so a parse error leaves cfg intact */
    kira_config_t tmp;
    kira_config_init(&tmp);
    int rc = kira_config_parse_string(&tmp, buf);
    free(buf);

    if (rc != KIRA_CONFIG_OK) {
        kira_config_free(&tmp);
        return rc;
    }

    kira_config_free(cfg);
    *cfg = tmp;
    return KIRA_CONFIG_OK;
}

/* -------------------------------------------------------------------------- */
/* Atomic File Save (write to <path>.tmp + fflush + rename)                   */
/* -------------------------------------------------------------------------- */

static bool value_needs_quotes(const char *val) {
    size_t len = strlen(val);
    if (len == 0U) {
        return false;
    }
    if (val[0] == ' ' || val[0] == '\t' || val[0] == '"' || val[0] == '\'' ||
        val[len - 1U] == ' ' || val[len - 1U] == '\t') {
        return true;
    }
    for (size_t i = 0; i < len; ++i) {
        char c = val[i];
        if (c == '#' || c == ';' || c == '\n' || c == '\r' || c == '\t' ||
            c == '\\' || c == '"') {
            return true;
        }
    }
    return false;
}

static int write_entry_line(FILE *fp, const char *key, const char *val) {
    if (fprintf(fp, "%s = ", key) < 0) {
        return KIRA_CONFIG_ERR_IO;
    }
    if (!value_needs_quotes(val)) {
        if (fprintf(fp, "%s\n", val) < 0) {
            return KIRA_CONFIG_ERR_IO;
        }
        return KIRA_CONFIG_OK;
    }

    if (fputc('"', fp) == EOF) {
        return KIRA_CONFIG_ERR_IO;
    }
    for (const char *p = val; *p != '\0'; ++p) {
        int rc = 0;
        switch (*p) {
            case '\\': rc = fputs("\\\\", fp); break;
            case '"':  rc = fputs("\\\"", fp); break;
            case '\n': rc = fputs("\\n", fp);  break;
            case '\r': rc = fputs("\\r", fp);  break;
            case '\t': rc = fputs("\\t", fp);  break;
            default:   rc = (fputc((unsigned char)*p, fp) == EOF) ? EOF : 0; break;
        }
        if (rc == EOF) {
            return KIRA_CONFIG_ERR_IO;
        }
    }
    if (fputs("\"\n", fp) == EOF) {
        return KIRA_CONFIG_ERR_IO;
    }
    return KIRA_CONFIG_OK;
}

int kira_config_save(const kira_config_t *cfg, const char *path) {
    if (!cfg || !path || path[0] == '\0') {
        return KIRA_CONFIG_ERR_ARGS;
    }

    char tmp_path[KIRA_CONFIG_PATH_MAX];
    int n = snprintf(tmp_path, sizeof(tmp_path), "%s.tmp", path);
    if (n < 0 || (size_t)n >= sizeof(tmp_path)) {
        return KIRA_CONFIG_ERR_OVERFLOW;
    }

    FILE *fp = fopen(tmp_path, "wb");
    if (!fp) {
        return KIRA_CONFIG_ERR_IO;
    }

    int rc = KIRA_CONFIG_OK;
    if (fputs("# KiraOS Config Store v0.6.0\n", fp) == EOF) {
        rc = KIRA_CONFIG_ERR_IO;
    }

    /* 1. Write global (unsectioned) keys first */
    bool wrote_any_global = false;
    for (size_t i = 0; rc == KIRA_CONFIG_OK && i < cfg->count; ++i) {
        if (strchr(cfg->entries[i].key, '.') == NULL) {
            rc = write_entry_line(fp, cfg->entries[i].key, cfg->entries[i].value);
            wrote_any_global = true;
        }
    }

    /* 2. Write sectioned keys grouped by first dot prefix */
    bool *written = NULL;
    if (rc == KIRA_CONFIG_OK && cfg->count > 0U) {
        written = (bool *)calloc(cfg->count, sizeof(bool));
        if (!written) {
            rc = KIRA_CONFIG_ERR_NOMEM;
        }
    }

    for (size_t i = 0; rc == KIRA_CONFIG_OK && i < cfg->count; ++i) {
        if (written[i]) {
            continue;
        }
        const char *dot = strchr(cfg->entries[i].key, '.');
        if (!dot) {
            continue;
        }

        size_t sec_len = (size_t)(dot - cfg->entries[i].key);
        if (wrote_any_global || i > 0U) {
            if (fputc('\n', fp) == EOF) {
                rc = KIRA_CONFIG_ERR_IO;
                break;
            }
        }
        wrote_any_global = true;

        if (fprintf(fp, "[%.*s]\n", (int)sec_len, cfg->entries[i].key) < 0) {
            rc = KIRA_CONFIG_ERR_IO;
            break;
        }

        for (size_t j = i; rc == KIRA_CONFIG_OK && j < cfg->count; ++j) {
            if (written[j]) {
                continue;
            }
            const char *jdot = strchr(cfg->entries[j].key, '.');
            if (!jdot) {
                continue;
            }
            size_t jsec_len = (size_t)(jdot - cfg->entries[j].key);
            if (jsec_len == sec_len &&
                strncmp(cfg->entries[i].key, cfg->entries[j].key, sec_len) == 0) {
                rc = write_entry_line(fp, jdot + 1, cfg->entries[j].value);
                written[j] = true;
            }
        }
    }

    free(written);

    if (rc == KIRA_CONFIG_OK) {
        if (fflush(fp) != 0 || ferror(fp)) {
            rc = KIRA_CONFIG_ERR_IO;
        }
    }

    if (fclose(fp) != 0 && rc == KIRA_CONFIG_OK) {
        rc = KIRA_CONFIG_ERR_IO;
    }

    if (rc != KIRA_CONFIG_OK) {
        remove(tmp_path);
        return rc;
    }

    if (rename(tmp_path, path) != 0) {
        remove(tmp_path);
        return KIRA_CONFIG_ERR_IO;
    }

    return KIRA_CONFIG_OK;
}
