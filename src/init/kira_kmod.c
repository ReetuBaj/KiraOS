#include "kira_kmod.h"

#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Normalize '-' to '_' for Linux kernel module name comparisons */
static bool kmod_name_eq(const char *a, const char *b) {
    if (a == NULL || b == NULL) {
        return false;
    }
    while (*a != '\0' && *b != '\0') {
        char ca = (*a == '-') ? '_' : *a;
        char cb = (*b == '-') ? '_' : *b;
        if (ca != cb) {
            return false;
        }
        a++;
        b++;
    }
    return (*a == '\0' && *b == '\0');
}

static bool kmod_name_in_list(const char *name, const char *const *list,
                              size_t count) {
    for (size_t i = 0; i < count; i++) {
        if (kmod_name_eq(name, list[i])) {
            return true;
        }
    }
    return false;
}

void kira_kmod_init(kira_kmod_inventory_t *inv) {
    if (inv == NULL) {
        return;
    }
    memset(inv, 0, sizeof(*inv));
}

kira_kmod_class_t kira_kmod_classify(const char *module_name) {
    if (module_name == NULL || module_name[0] == '\0') {
        return KIRA_KMOD_CLASS_OTHER;
    }

    static const char *const gpu_drivers[] = {
        "nvidia",
        "nvidia_drm",
        "nvidia_modeset",
        "nvidia_uvm",
        "amdgpu",
        "i915",
        "xe",
        "radeon",
        "nouveau",
        "virtio_gpu"
    };

    static const char *const storage_drivers[] = {
        "nvme",
        "nvme_core",
        "nvme_tcp",
        "nvme_rdma",
        "nvme_fc",
        "ahci",
        "libahci",
        "sd_mod",
        "virtio_blk",
        "virtio_scsi",
        "uas",
        "usb_storage"
    };

    static const char *const wifi_drivers[] = {
        "iwlwifi",
        "iwlmvm",
        "iwldvm",
        "ath11k",
        "ath11k_pci",
        "ath11k_ahb",
        "ath10k_core",
        "ath10k_pci",
        "ath12k",
        "ath9k",
        "rtw88_core",
        "rtw89_core",
        "mt7921e",
        "brcmfmac"
    };

    if (kmod_name_in_list(module_name, gpu_drivers,
                          sizeof(gpu_drivers) / sizeof(gpu_drivers[0]))) {
        return KIRA_KMOD_CLASS_GPU;
    }
    if (kmod_name_in_list(module_name, storage_drivers,
                          sizeof(storage_drivers) / sizeof(storage_drivers[0]))) {
        return KIRA_KMOD_CLASS_STORAGE;
    }
    if (kmod_name_in_list(module_name, wifi_drivers,
                          sizeof(wifi_drivers) / sizeof(wifi_drivers[0]))) {
        return KIRA_KMOD_CLASS_WIFI;
    }

    return KIRA_KMOD_CLASS_OTHER;
}

const char *kira_kmod_state_str(kira_kmod_state_t state) {
    switch (state) {
        case KIRA_KMOD_STATE_LIVE:      return "Live";
        case KIRA_KMOD_STATE_LOADING:   return "Loading";
        case KIRA_KMOD_STATE_UNLOADING: return "Unloading";
        default:                        return "Unknown";
    }
}

const char *kira_kmod_class_str(kira_kmod_class_t cls) {
    switch (cls) {
        case KIRA_KMOD_CLASS_GPU:     return "gpu";
        case KIRA_KMOD_CLASS_STORAGE: return "storage";
        case KIRA_KMOD_CLASS_WIFI:    return "wifi";
        default:                      return "other";
    }
}

/* Extract next whitespace-delimited token; returns false if none remain */
static bool next_token(const char **cursor, const char **tok_start,
                       size_t *tok_len) {
    const char *p = *cursor;
    while (*p != '\0' && isspace((unsigned char)*p)) {
        p++;
    }
    if (*p == '\0') {
        *cursor = p;
        return false;
    }
    const char *start = p;
    while (*p != '\0' && !isspace((unsigned char)*p)) {
        p++;
    }
    *tok_start = start;
    *tok_len = (size_t)(p - start);
    *cursor = p;
    return true;
}

static bool parse_u64_base(const char *s, size_t len, int base, uint64_t *out) {
    if (s == NULL || len == 0 || len >= 64 || out == NULL) {
        return false;
    }
    /* Reject leading sign or whitespace */
    if (s[0] == '-' || s[0] == '+' || isspace((unsigned char)s[0])) {
        return false;
    }

    char tmp[64];
    memcpy(tmp, s, len);
    tmp[len] = '\0';

    errno = 0;
    char *end = NULL;
    unsigned long long val = strtoull(tmp, &end, base);
    if (errno == ERANGE || end == tmp || *end != '\0') {
        return false;
    }
    *out = (uint64_t)val;
    return true;
}

static bool parse_i32_nonneg(const char *s, size_t len, int32_t *out) {
    if (s == NULL || len == 0 || len >= 32 || out == NULL) {
        return false;
    }
    if (len == 1 && s[0] == '-') {
        *out = -1;
        return true;
    }
    uint64_t uval = 0;
    if (!parse_u64_base(s, len, 10, &uval) || uval > (uint64_t)INT32_MAX) {
        return false;
    }
    *out = (int32_t)uval;
    return true;
}

static kira_kmod_state_t parse_state_token(const char *s, size_t len) {
    if (len == 4 && memcmp(s, "Live", 4) == 0) {
        return KIRA_KMOD_STATE_LIVE;
    }
    if (len == 7 && memcmp(s, "Loading", 7) == 0) {
        return KIRA_KMOD_STATE_LOADING;
    }
    if (len == 9 && memcmp(s, "Unloading", 9) == 0) {
        return KIRA_KMOD_STATE_UNLOADING;
    }
    return KIRA_KMOD_STATE_UNKNOWN;
}

static void parse_holders(const char *s, size_t len,
                          char *dst, size_t dst_size,
                          uint32_t *out_count) {
    dst[0] = '\0';
    *out_count = 0;

    if (len == 0 || (len == 1 && s[0] == '-')) {
        return;
    }

    /* Strip trailing comma if present (standard /proc/modules formatting) */
    while (len > 0 && s[len - 1] == ',') {
        len--;
    }
    if (len == 0) {
        return;
    }

    size_t copy_len = (len < dst_size - 1) ? len : (dst_size - 1);
    memcpy(dst, s, copy_len);
    dst[copy_len] = '\0';

    /* Count non-empty comma-separated holder tokens (ignoring [permanent]/[unsafe]) */
    uint32_t count = 0;
    const char *p = s;
    const char *end = s + len;
    while (p < end) {
        const char *comma = memchr(p, ',', (size_t)(end - p));
        const char *seg_end = (comma != NULL) ? comma : end;
        size_t seg_len = (size_t)(seg_end - p);
        if (seg_len > 0 && p[0] != '[') {
            count++;
        }
        p = (comma != NULL) ? (comma + 1) : end;
    }
    *out_count = count;
}

static void parse_taint(const char *s, size_t len,
                        char *dst, size_t dst_size,
                        uint32_t *out_flags) {
    dst[0] = '\0';
    *out_flags = KIRA_KMOD_TAINT_NONE;

    if (len < 3 || s[0] != '(' || s[len - 1] != ')') {
        return;
    }

    const char *inner = s + 1;
    size_t inner_len = len - 2;
    size_t copy_len = (inner_len < dst_size - 1) ? inner_len : (dst_size - 1);
    memcpy(dst, inner, copy_len);
    dst[copy_len] = '\0';

    uint32_t flags = KIRA_KMOD_TAINT_NONE;
    for (size_t i = 0; i < inner_len; i++) {
        switch (inner[i]) {
            case 'P': flags |= KIRA_KMOD_TAINT_PROPRIETARY; break;
            case 'F': flags |= KIRA_KMOD_TAINT_FORCED;      break;
            case 'C': flags |= KIRA_KMOD_TAINT_STAGING;     break;
            case 'O': flags |= KIRA_KMOD_TAINT_OUT_OF_TREE; break;
            case 'E': flags |= KIRA_KMOD_TAINT_UNSIGNED;    break;
            case 'K': flags |= KIRA_KMOD_TAINT_LIVEPATCH;   break;
            default: break;
        }
    }
    *out_flags = flags;
}

int kira_kmod_parse_line(const char *line, uint32_t line_number,
                         kira_kmod_entry_t *out) {
    if (line == NULL || out == NULL) {
        return KIRA_KMOD_ERR_INVALID;
    }

    memset(out, 0, sizeof(*out));
    out->line_number = line_number;

    const char *cursor = line;
    const char *tok_name = NULL, *tok_size = NULL, *tok_ref = NULL;
    const char *tok_holders = NULL, *tok_state = NULL, *tok_addr = NULL;
    const char *tok_extra = NULL;
    size_t len_name = 0, len_size = 0, len_ref = 0;
    size_t len_holders = 0, len_state = 0, len_addr = 0, len_extra = 0;

    if (!next_token(&cursor, &tok_name, &len_name) ||
        !next_token(&cursor, &tok_size, &len_size) ||
        !next_token(&cursor, &tok_ref, &len_ref) ||
        !next_token(&cursor, &tok_holders, &len_holders) ||
        !next_token(&cursor, &tok_state, &len_state) ||
        !next_token(&cursor, &tok_addr, &len_addr)) {
        return KIRA_KMOD_ERR_SYNTAX;
    }

    if (len_name == 0 || len_name >= KIRA_KMOD_NAME_MAX) {
        return KIRA_KMOD_ERR_OVERFLOW;
    }

    /* Validate name characters (alphanumeric, '_', '-', '.') */
    for (size_t i = 0; i < len_name; i++) {
        unsigned char c = (unsigned char)tok_name[i];
        if (!isalnum(c) && c != '_' && c != '-' && c != '.') {
            return KIRA_KMOD_ERR_SYNTAX;
        }
    }

    uint64_t size_bytes = 0;
    if (!parse_u64_base(tok_size, len_size, 10, &size_bytes)) {
        return KIRA_KMOD_ERR_SYNTAX;
    }

    int32_t refcount = 0;
    if (!parse_i32_nonneg(tok_ref, len_ref, &refcount)) {
        return KIRA_KMOD_ERR_SYNTAX;
    }

    /* Sometimes /proc/modules has "[permanent]" or "[unsafe]" as a separate token
     * right after holders and before state (e.g. "foo 16384 0 - [permanent] Live 0x0"). */
    kira_kmod_state_t state = parse_state_token(tok_state, len_state);
    if (state == KIRA_KMOD_STATE_UNKNOWN && len_state >= 2 &&
        tok_state[0] == '[' && tok_state[len_state - 1] == ']') {
        tok_state = tok_addr;
        len_state = len_addr;
        state = parse_state_token(tok_state, len_state);
        if (!next_token(&cursor, &tok_addr, &len_addr)) {
            return KIRA_KMOD_ERR_SYNTAX;
        }
    }

    if (state == KIRA_KMOD_STATE_UNKNOWN) {
        return KIRA_KMOD_ERR_SYNTAX;
    }

    uint64_t load_addr = 0;
    if (len_addr < 3 || tok_addr[0] != '0' ||
        (tok_addr[1] != 'x' && tok_addr[1] != 'X') ||
        !parse_u64_base(tok_addr + 2, len_addr - 2, 16, &load_addr)) {
        return KIRA_KMOD_ERR_SYNTAX;
    }

    memcpy(out->name, tok_name, len_name);
    out->name[len_name] = '\0';
    out->size_bytes = size_bytes;
    out->refcount = refcount;
    parse_holders(tok_holders, len_holders, out->holders,
                  sizeof(out->holders), &out->holder_count);
    out->state = state;
    out->load_addr = load_addr;
    out->driver_class = kira_kmod_classify(out->name);

    /* Optional trailing taint flags token such as (O) or (POE) */
    if (next_token(&cursor, &tok_extra, &len_extra)) {
        parse_taint(tok_extra, len_extra, out->taint, sizeof(out->taint),
                    &out->taint_flags);
    }

    return KIRA_KMOD_OK;
}

static void record_entry_stats(kira_kmod_stats_t *st,
                               const kira_kmod_entry_t *e) {
    st->total_modules++;
    st->total_memory_bytes += e->size_bytes;

    switch (e->state) {
        case KIRA_KMOD_STATE_LIVE:      st->live_count++;      break;
        case KIRA_KMOD_STATE_LOADING:   st->loading_count++;   break;
        case KIRA_KMOD_STATE_UNLOADING: st->unloading_count++; break;
        default: break;
    }

    switch (e->driver_class) {
        case KIRA_KMOD_CLASS_GPU:
            st->gpu_count++;
            st->gpu_memory_bytes += e->size_bytes;
            break;
        case KIRA_KMOD_CLASS_STORAGE:
            st->storage_count++;
            st->storage_memory_bytes += e->size_bytes;
            break;
        case KIRA_KMOD_CLASS_WIFI:
            st->wifi_count++;
            st->wifi_memory_bytes += e->size_bytes;
            break;
        default:
            st->other_count++;
            break;
    }

    if (e->taint[0] != '\0') {
        st->tainted_count++;
    }
}

static bool is_blank_line(const char *s, size_t len) {
    for (size_t i = 0; i < len; i++) {
        if (!isspace((unsigned char)s[i])) {
            return false;
        }
    }
    return true;
}

int kira_kmod_parse_buffer(const char *buf, size_t len,
                           kira_kmod_inventory_t *inv) {
    if (inv == NULL || (buf == NULL && len > 0)) {
        return KIRA_KMOD_ERR_INVALID;
    }

    kira_kmod_init(inv);
    if (buf == NULL || len == 0) {
        return KIRA_KMOD_OK;
    }

    char line_buf[1024];
    size_t pos = 0;
    uint32_t line_no = 0;

    while (pos < len) {
        line_no++;
        size_t start = pos;
        while (pos < len && buf[pos] != '\n') {
            pos++;
        }
        size_t line_len = pos - start;
        if (pos < len && buf[pos] == '\n') {
            pos++;
        }
        if (line_len > 0 && buf[start + line_len - 1] == '\r') {
            line_len--;
        }

        if (is_blank_line(buf + start, line_len)) {
            continue;
        }

        if (line_len >= sizeof(line_buf)) {
            inv->skipped_malformed++;
            continue;
        }

        memcpy(line_buf, buf + start, line_len);
        line_buf[line_len] = '\0';

        kira_kmod_entry_t entry;
        int rc = kira_kmod_parse_line(line_buf, line_no, &entry);
        if (rc != KIRA_KMOD_OK) {
            inv->skipped_malformed++;
            continue;
        }

        if (inv->count >= KIRA_KMOD_MAX_MODULES) {
            inv->truncated = true;
            continue;
        }

        inv->entries[inv->count++] = entry;
        record_entry_stats(&inv->stats, &entry);
    }

    return KIRA_KMOD_OK;
}

int kira_kmod_load_file(const char *path, kira_kmod_inventory_t *inv) {
    if (inv == NULL) {
        return KIRA_KMOD_ERR_INVALID;
    }

    const char *target = (path != NULL && path[0] != '\0')
                             ? path
                             : KIRA_KMOD_DEFAULT_PATH;

    FILE *fp = fopen(target, "r");
    if (fp == NULL) {
        return KIRA_KMOD_ERR_IO;
    }

    kira_kmod_init(inv);

    char line[1024];
    uint32_t line_no = 0;
    while (fgets(line, (int)sizeof(line), fp) != NULL) {
        line_no++;
        size_t n = strlen(line);

        /* Discard remainder of overly long lines */
        if (n > 0 && line[n - 1] != '\n' && !feof(fp)) {
            int ch;
            while ((ch = fgetc(fp)) != EOF && ch != '\n') {
            }
            inv->skipped_malformed++;
            continue;
        }

        while (n > 0 && (line[n - 1] == '\n' || line[n - 1] == '\r')) {
            line[--n] = '\0';
        }

        if (is_blank_line(line, n)) {
            continue;
        }

        kira_kmod_entry_t entry;
        int rc = kira_kmod_parse_line(line, line_no, &entry);
        if (rc != KIRA_KMOD_OK) {
            inv->skipped_malformed++;
            continue;
        }

        if (inv->count >= KIRA_KMOD_MAX_MODULES) {
            inv->truncated = true;
            continue;
        }

        inv->entries[inv->count++] = entry;
        record_entry_stats(&inv->stats, &entry);
    }

    if (ferror(fp)) {
        fclose(fp);
        return KIRA_KMOD_ERR_IO;
    }

    fclose(fp);
    return KIRA_KMOD_OK;
}

const kira_kmod_entry_t *kira_kmod_find(const kira_kmod_inventory_t *inv,
                                        const char *name) {
    if (inv == NULL || name == NULL || name[0] == '\0') {
        return NULL;
    }
    for (size_t i = 0; i < inv->count; i++) {
        if (kmod_name_eq(inv->entries[i].name, name)) {
            return &inv->entries[i];
        }
    }
    return NULL;
}

size_t kira_kmod_filter_by_class(const kira_kmod_inventory_t *inv,
                                 kira_kmod_class_t cls,
                                 const kira_kmod_entry_t **out_ptrs,
                                 size_t max_out) {
    if (inv == NULL) {
        return 0;
    }
    size_t matched = 0;
    for (size_t i = 0; i < inv->count; i++) {
        if (inv->entries[i].driver_class == cls) {
            if (out_ptrs != NULL && matched < max_out) {
                out_ptrs[matched] = &inv->entries[i];
            }
            matched++;
        }
    }
    return (out_ptrs != NULL && matched > max_out) ? max_out : matched;
}

size_t kira_kmod_filter_by_state(const kira_kmod_inventory_t *inv,
                                 kira_kmod_state_t state,
                                 const kira_kmod_entry_t **out_ptrs,
                                 size_t max_out) {
    if (inv == NULL) {
        return 0;
    }
    size_t matched = 0;
    for (size_t i = 0; i < inv->count; i++) {
        if (inv->entries[i].state == state) {
            if (out_ptrs != NULL && matched < max_out) {
                out_ptrs[matched] = &inv->entries[i];
            }
            matched++;
        }
    }
    return (out_ptrs != NULL && matched > max_out) ? max_out : matched;
}

static int cmp_entry_mem_desc(const void *pa, const void *pb) {
    const kira_kmod_entry_t *a = (const kira_kmod_entry_t *)pa;
    const kira_kmod_entry_t *b = (const kira_kmod_entry_t *)pb;
    if (a->size_bytes > b->size_bytes) {
        return -1;
    }
    if (a->size_bytes < b->size_bytes) {
        return 1;
    }
    return strcmp(a->name, b->name);
}

int kira_kmod_sort_by_memory_desc(kira_kmod_inventory_t *inv) {
    if (inv == NULL) {
        return KIRA_KMOD_ERR_INVALID;
    }
    if (inv->count > 1) {
        qsort(inv->entries, inv->count, sizeof(inv->entries[0]),
              cmp_entry_mem_desc);
    }
    return KIRA_KMOD_OK;
}

int kira_kmod_format_summary(const kira_kmod_inventory_t *inv,
                             char *buf, size_t buf_size) {
    if (inv == NULL || buf == NULL || buf_size == 0) {
        return KIRA_KMOD_ERR_INVALID;
    }

    int written = snprintf(
        buf, buf_size,
        "modules=%zu total_bytes=%llu live=%zu loading=%zu unloading=%zu "
        "gpu=%zu storage=%zu wifi=%zu other=%zu tainted=%zu",
        inv->stats.total_modules,
        (unsigned long long)inv->stats.total_memory_bytes,
        inv->stats.live_count,
        inv->stats.loading_count,
        inv->stats.unloading_count,
        inv->stats.gpu_count,
        inv->stats.storage_count,
        inv->stats.wifi_count,
        inv->stats.other_count,
        inv->stats.tainted_count);

    if (written < 0) {
        return KIRA_KMOD_ERR_IO;
    }
    if ((size_t)written >= buf_size) {
        return KIRA_KMOD_ERR_OVERFLOW;
    }
    return written;
}
