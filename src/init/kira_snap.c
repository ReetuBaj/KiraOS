#define _POSIX_C_SOURCE 200809L

#include "kira_snap.h"

#include <dirent.h>
#include <errno.h>
#include <inttypes.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>

#define KIRA_SNAP_IO_BUF_SIZE   65536U
#define KIRA_SNAP_INIT_CAP      32U
#define KIRA_SNAP_MAX_DEPTH     128U
#define KIRA_SNAP_LINE_BUF_SIZE 4096U

/* ------------------------------------------------------------------------- */
/* Internal helpers                                                          */
/* ------------------------------------------------------------------------- */

static char *snap_strdup(const char *s) {
    if (!s) {
        return NULL;
    }
    size_t len = strlen(s);
    char *copy = (char *)malloc(len + 1U);
    if (!copy) {
        return NULL;
    }
    memcpy(copy, s, len + 1U);
    return copy;
}

static int snap_entry_cmp(const void *a, const void *b) {
    const kira_snap_entry_t *ea = (const kira_snap_entry_t *)a;
    const kira_snap_entry_t *eb = (const kira_snap_entry_t *)b;
    return strcmp(ea->rel_path, eb->rel_path);
}

static int snap_manifest_push(kira_snap_manifest_t *manifest,
                              const char *rel_path,
                              uint64_t size,
                              int64_t mtime,
                              uint64_t hash) {
    if (manifest->count == manifest->capacity) {
        size_t new_cap = manifest->capacity == 0U ? KIRA_SNAP_INIT_CAP : manifest->capacity * 2U;
        if (new_cap < manifest->capacity || new_cap > SIZE_MAX / sizeof(kira_snap_entry_t)) {
            return KIRA_SNAP_ERR_NOMEM;
        }
        kira_snap_entry_t *grown = (kira_snap_entry_t *)realloc(
            manifest->entries, new_cap * sizeof(kira_snap_entry_t));
        if (!grown) {
            return KIRA_SNAP_ERR_NOMEM;
        }
        manifest->entries = grown;
        manifest->capacity = new_cap;
    }

    char *path_copy = snap_strdup(rel_path);
    if (!path_copy) {
        return KIRA_SNAP_ERR_NOMEM;
    }

    kira_snap_entry_t *slot = &manifest->entries[manifest->count++];
    slot->rel_path = path_copy;
    slot->size = size;
    slot->mtime = mtime;
    slot->hash = hash;
    manifest->total_bytes += size;
    return KIRA_SNAP_OK;
}

static int snap_diff_push(kira_snap_diff_t *diff,
                          const char *rel_path,
                          kira_snap_status_t status,
                          uint32_t change_flags,
                          uint64_t old_size,
                          uint64_t new_size,
                          int64_t old_mtime,
                          int64_t new_mtime,
                          uint64_t old_hash,
                          uint64_t new_hash) {
    if (diff->count == diff->capacity) {
        size_t new_cap = diff->capacity == 0U ? KIRA_SNAP_INIT_CAP : diff->capacity * 2U;
        if (new_cap < diff->capacity || new_cap > SIZE_MAX / sizeof(kira_snap_diff_entry_t)) {
            return KIRA_SNAP_ERR_NOMEM;
        }
        kira_snap_diff_entry_t *grown = (kira_snap_diff_entry_t *)realloc(
            diff->entries, new_cap * sizeof(kira_snap_diff_entry_t));
        if (!grown) {
            return KIRA_SNAP_ERR_NOMEM;
        }
        diff->entries = grown;
        diff->capacity = new_cap;
    }

    char *path_copy = snap_strdup(rel_path);
    if (!path_copy) {
        return KIRA_SNAP_ERR_NOMEM;
    }

    kira_snap_diff_entry_t *slot = &diff->entries[diff->count++];
    slot->rel_path = path_copy;
    slot->status = status;
    slot->change_flags = change_flags;
    slot->old_size = old_size;
    slot->new_size = new_size;
    slot->old_mtime = old_mtime;
    slot->new_mtime = new_mtime;
    slot->old_hash = old_hash;
    slot->new_hash = new_hash;

    switch (status) {
        case KIRA_SNAP_ADDED:
            diff->added_count++;
            diff->bytes_added += new_size;
            break;
        case KIRA_SNAP_MODIFIED:
            diff->modified_count++;
            diff->bytes_modified += new_size;
            break;
        case KIRA_SNAP_DELETED:
            diff->deleted_count++;
            diff->bytes_deleted += old_size;
            break;
        case KIRA_SNAP_UNCHANGED:
            diff->unchanged_count++;
            break;
    }
    return KIRA_SNAP_OK;
}

static int snap_join_path(char *dst, size_t dst_size, const char *base, const char *name) {
    if (!base || base[0] == '\0') {
        int n = snprintf(dst, dst_size, "%s", name);
        if (n < 0 || (size_t)n >= dst_size) {
            return KIRA_SNAP_ERR_PATH_LONG;
        }
        return KIRA_SNAP_OK;
    }
    size_t base_len = strlen(base);
    bool has_slash = (base_len > 0U && base[base_len - 1U] == '/');
    int n = snprintf(dst, dst_size, has_slash ? "%s%s" : "%s/%s", base, name);
    if (n < 0 || (size_t)n >= dst_size) {
        return KIRA_SNAP_ERR_PATH_LONG;
    }
    return KIRA_SNAP_OK;
}

/* Escape \, \t, \n, \r for single-line lossless manifest storage */
static int snap_write_escaped(FILE *fp, const char *s) {
    for (const unsigned char *p = (const unsigned char *)s; *p != '\0'; ++p) {
        if (*p == '\\') {
            if (fputs("\\\\", fp) == EOF) {
                return KIRA_SNAP_ERR_IO;
            }
        } else if (*p == '\t') {
            if (fputs("\\t", fp) == EOF) {
                return KIRA_SNAP_ERR_IO;
            }
        } else if (*p == '\n') {
            if (fputs("\\n", fp) == EOF) {
                return KIRA_SNAP_ERR_IO;
            }
        } else if (*p == '\r') {
            if (fputs("\\r", fp) == EOF) {
                return KIRA_SNAP_ERR_IO;
            }
        } else {
            if (fputc((int)*p, fp) == EOF) {
                return KIRA_SNAP_ERR_IO;
            }
        }
    }
    return KIRA_SNAP_OK;
}

static int snap_unescape(const char *src, char *dst, size_t dst_size) {
    size_t out = 0U;
    for (size_t i = 0U; src[i] != '\0'; ++i) {
        char ch = src[i];
        if (ch == '\\') {
            ++i;
            if (src[i] == '\0') {
                return KIRA_SNAP_ERR_PARSE;
            }
            switch (src[i]) {
                case '\\': ch = '\\'; break;
                case 't':  ch = '\t'; break;
                case 'n':  ch = '\n'; break;
                case 'r':  ch = '\r'; break;
                default:   return KIRA_SNAP_ERR_PARSE;
            }
        }
        if (out + 1U >= dst_size) {
            return KIRA_SNAP_ERR_PATH_LONG;
        }
        dst[out++] = ch;
    }
    dst[out] = '\0';
    return KIRA_SNAP_OK;
}

static int snap_parse_u64(const char *s, int base, uint64_t *out) {
    if (!s || s[0] == '\0' || s[0] == '-' || s[0] == '+') {
        return KIRA_SNAP_ERR_PARSE;
    }
    errno = 0;
    char *end = NULL;
    unsigned long long v = strtoull(s, &end, base);
    if (errno != 0 || end == s || *end != '\0') {
        return KIRA_SNAP_ERR_PARSE;
    }
    *out = (uint64_t)v;
    return KIRA_SNAP_OK;
}

static int snap_parse_i64(const char *s, int64_t *out) {
    if (!s || s[0] == '\0') {
        return KIRA_SNAP_ERR_PARSE;
    }
    errno = 0;
    char *end = NULL;
    long long v = strtoll(s, &end, 10);
    if (errno != 0 || end == s || *end != '\0') {
        return KIRA_SNAP_ERR_PARSE;
    }
    *out = (int64_t)v;
    return KIRA_SNAP_OK;
}

static void snap_strip_eol(char *line) {
    size_t len = strlen(line);
    while (len > 0U && (line[len - 1U] == '\n' || line[len - 1U] == '\r')) {
        line[--len] = '\0';
    }
}

/* ------------------------------------------------------------------------- */
/* Lifecycle                                                                 */
/* ------------------------------------------------------------------------- */

void kira_snap_manifest_init(kira_snap_manifest_t *manifest) {
    if (!manifest) {
        return;
    }
    memset(manifest, 0, sizeof(*manifest));
    manifest->format_version = KIRA_SNAP_FORMAT_VERSION;
}

void kira_snap_manifest_free(kira_snap_manifest_t *manifest) {
    if (!manifest) {
        return;
    }
    for (size_t i = 0U; i < manifest->count; ++i) {
        free(manifest->entries[i].rel_path);
    }
    free(manifest->entries);
    memset(manifest, 0, sizeof(*manifest));
}

void kira_snap_diff_init(kira_snap_diff_t *diff) {
    if (!diff) {
        return;
    }
    memset(diff, 0, sizeof(*diff));
}

void kira_snap_diff_free(kira_snap_diff_t *diff) {
    if (!diff) {
        return;
    }
    for (size_t i = 0U; i < diff->count; ++i) {
        free(diff->entries[i].rel_path);
    }
    free(diff->entries);
    memset(diff, 0, sizeof(*diff));
}

/* ------------------------------------------------------------------------- */
/* 64-bit FNV-1a hashing                                                     */
/* ------------------------------------------------------------------------- */

uint64_t kira_snap_fnv1a_init(void) {
    return KIRA_SNAP_FNV1A_OFFSET;
}

uint64_t kira_snap_fnv1a_update(uint64_t hash, const void *data, size_t len) {
    const uint8_t *bytes = (const uint8_t *)data;
    if (!bytes || len == 0U) {
        return hash;
    }
    for (size_t i = 0U; i < len; ++i) {
        hash ^= (uint64_t)bytes[i];
        hash *= KIRA_SNAP_FNV1A_PRIME;
    }
    return hash;
}

uint64_t kira_snap_fnv1a_buffer(const void *data, size_t len) {
    return kira_snap_fnv1a_update(kira_snap_fnv1a_init(), data, len);
}

int kira_snap_hash_file(const char *path, uint64_t *out_hash, uint64_t *out_size) {
    if (!path || path[0] == '\0' || !out_hash) {
        return KIRA_SNAP_ERR_ARGS;
    }

    FILE *fp = fopen(path, "rb");
    if (!fp) {
        return KIRA_SNAP_ERR_IO;
    }

    uint8_t *buf = (uint8_t *)malloc(KIRA_SNAP_IO_BUF_SIZE);
    if (!buf) {
        fclose(fp);
        return KIRA_SNAP_ERR_NOMEM;
    }

    uint64_t hash = kira_snap_fnv1a_init();
    uint64_t total = 0U;

    for (;;) {
        size_t nread = fread(buf, 1U, KIRA_SNAP_IO_BUF_SIZE, fp);
        if (nread > 0U) {
            hash = kira_snap_fnv1a_update(hash, buf, nread);
            total += (uint64_t)nread;
        }
        if (nread < KIRA_SNAP_IO_BUF_SIZE) {
            if (ferror(fp)) {
                free(buf);
                fclose(fp);
                return KIRA_SNAP_ERR_IO;
            }
            break;
        }
    }

    free(buf);
    if (fclose(fp) != 0) {
        return KIRA_SNAP_ERR_IO;
    }

    *out_hash = hash;
    if (out_size) {
        *out_size = total;
    }
    return KIRA_SNAP_OK;
}

/* ------------------------------------------------------------------------- */
/* Recursive directory scan                                                  */
/* ------------------------------------------------------------------------- */

static int snap_scan_recursive(const char *root_dir,
                               const char *rel_prefix,
                               unsigned int depth,
                               kira_snap_manifest_t *manifest) {
    if (depth > KIRA_SNAP_MAX_DEPTH) {
        return KIRA_SNAP_ERR_PATH_LONG;
    }

    char dir_path[KIRA_SNAP_PATH_MAX];
    int rc = snap_join_path(dir_path, sizeof(dir_path), root_dir, rel_prefix);
    if (rc != KIRA_SNAP_OK) {
        return rc;
    }

    DIR *dir = opendir(dir_path);
    if (!dir) {
        return KIRA_SNAP_ERR_IO;
    }

    struct dirent *ent = NULL;
    while ((ent = readdir(dir)) != NULL) {
        if (strcmp(ent->d_name, ".") == 0 || strcmp(ent->d_name, "..") == 0) {
            continue;
        }

        char child_full[KIRA_SNAP_PATH_MAX];
        char child_rel[KIRA_SNAP_PATH_MAX];

        rc = snap_join_path(child_full, sizeof(child_full), dir_path, ent->d_name);
        if (rc != KIRA_SNAP_OK) {
            closedir(dir);
            return rc;
        }
        rc = snap_join_path(child_rel, sizeof(child_rel), rel_prefix, ent->d_name);
        if (rc != KIRA_SNAP_OK) {
            closedir(dir);
            return rc;
        }

        struct stat st;
        if (lstat(child_full, &st) != 0) {
            closedir(dir);
            return KIRA_SNAP_ERR_IO;
        }

        if (S_ISDIR(st.st_mode)) {
            rc = snap_scan_recursive(root_dir, child_rel, depth + 1U, manifest);
            if (rc != KIRA_SNAP_OK) {
                closedir(dir);
                return rc;
            }
        } else if (S_ISREG(st.st_mode)) {
            uint64_t hash = 0U;
            uint64_t bytes_read = 0U;
            rc = kira_snap_hash_file(child_full, &hash, &bytes_read);
            if (rc != KIRA_SNAP_OK) {
                closedir(dir);
                return rc;
            }
            rc = snap_manifest_push(manifest,
                                    child_rel,
                                    bytes_read,
                                    (int64_t)st.st_mtime,
                                    hash);
            if (rc != KIRA_SNAP_OK) {
                closedir(dir);
                return rc;
            }
        }
        /* Non-regular entries (symlinks, FIFOs, sockets, devices) are skipped safely */
    }

    closedir(dir);
    return KIRA_SNAP_OK;
}

int kira_snap_scan(const char *root_dir, kira_snap_manifest_t *out_manifest) {
    if (!root_dir || root_dir[0] == '\0' || !out_manifest) {
        return KIRA_SNAP_ERR_ARGS;
    }

    struct stat st;
    if (stat(root_dir, &st) != 0) {
        return KIRA_SNAP_ERR_IO;
    }
    if (!S_ISDIR(st.st_mode)) {
        return KIRA_SNAP_ERR_NOT_DIR;
    }

    size_t root_len = strlen(root_dir);
    if (root_len >= KIRA_SNAP_PATH_MAX) {
        return KIRA_SNAP_ERR_PATH_LONG;
    }

    kira_snap_manifest_t tmp;
    kira_snap_manifest_init(&tmp);
    tmp.created_at = (int64_t)time(NULL);
    memcpy(tmp.root_path, root_dir, root_len + 1U);

    /* Strip trailing slashes except for "/" */
    while (root_len > 1U && tmp.root_path[root_len - 1U] == '/') {
        tmp.root_path[--root_len] = '\0';
    }

    int rc = snap_scan_recursive(tmp.root_path, "", 0U, &tmp);
    if (rc != KIRA_SNAP_OK) {
        kira_snap_manifest_free(&tmp);
        return rc;
    }

    if (tmp.count > 1U) {
        qsort(tmp.entries, tmp.count, sizeof(kira_snap_entry_t), snap_entry_cmp);
    }

    *out_manifest = tmp;
    return KIRA_SNAP_OK;
}

const kira_snap_entry_t *kira_snap_find(const kira_snap_manifest_t *manifest,
                                        const char *rel_path) {
    if (!manifest || !rel_path || manifest->count == 0U) {
        return NULL;
    }

    size_t lo = 0U;
    size_t hi = manifest->count;
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2U;
        int cmp = strcmp(manifest->entries[mid].rel_path, rel_path);
        if (cmp == 0) {
            return &manifest->entries[mid];
        }
        if (cmp < 0) {
            lo = mid + 1U;
        } else {
            hi = mid;
        }
    }
    return NULL;
}

uint64_t kira_snap_manifest_checksum(const kira_snap_manifest_t *manifest) {
    if (!manifest) {
        return 0U;
    }

    uint64_t h = kira_snap_fnv1a_init();
    char hdr[128];
    int n = snprintf(hdr, sizeof(hdr), "%u|%" PRId64 "|%zu|",
                     manifest->format_version,
                     manifest->created_at,
                     manifest->count);
    if (n > 0) {
        h = kira_snap_fnv1a_update(h, hdr, (size_t)n);
    }
    h = kira_snap_fnv1a_update(h, manifest->root_path, strlen(manifest->root_path));

    for (size_t i = 0U; i < manifest->count; ++i) {
        const kira_snap_entry_t *e = &manifest->entries[i];
        char meta[96];
        int m = snprintf(meta, sizeof(meta), "|%" PRIu64 "|%" PRId64 "|%016" PRIx64 "|",
                         e->size, e->mtime, e->hash);
        if (m > 0) {
            h = kira_snap_fnv1a_update(h, meta, (size_t)m);
        }
        h = kira_snap_fnv1a_update(h, e->rel_path, strlen(e->rel_path));
    }
    return h;
}

/* ------------------------------------------------------------------------- */
/* Snapshot comparison (O(N + M) sorted merge)                               */
/* ------------------------------------------------------------------------- */

int kira_snap_diff(const kira_snap_manifest_t *old_manifest,
                   const kira_snap_manifest_t *new_manifest,
                   kira_snap_diff_t *out_diff) {
    if (!old_manifest || !new_manifest || !out_diff) {
        return KIRA_SNAP_ERR_ARGS;
    }

    kira_snap_diff_t tmp;
    kira_snap_diff_init(&tmp);

    size_t i = 0U;
    size_t j = 0U;
    int rc = KIRA_SNAP_OK;

    while (i < old_manifest->count && j < new_manifest->count) {
        const kira_snap_entry_t *oe = &old_manifest->entries[i];
        const kira_snap_entry_t *ne = &new_manifest->entries[j];
        int cmp = strcmp(oe->rel_path, ne->rel_path);

        if (cmp < 0) {
            rc = snap_diff_push(&tmp, oe->rel_path, KIRA_SNAP_DELETED,
                                KIRA_SNAP_CHG_NONE,
                                oe->size, 0U, oe->mtime, 0, oe->hash, 0U);
            i++;
        } else if (cmp > 0) {
            rc = snap_diff_push(&tmp, ne->rel_path, KIRA_SNAP_ADDED,
                                KIRA_SNAP_CHG_NONE,
                                0U, ne->size, 0, ne->mtime, 0U, ne->hash);
            j++;
        } else {
            uint32_t flags = KIRA_SNAP_CHG_NONE;
            if (oe->size != ne->size) {
                flags |= KIRA_SNAP_CHG_SIZE;
            }
            if (oe->hash != ne->hash) {
                flags |= KIRA_SNAP_CHG_HASH;
            }
            if (oe->mtime != ne->mtime) {
                flags |= KIRA_SNAP_CHG_MTIME;
            }

            kira_snap_status_t st =
                ((flags & (KIRA_SNAP_CHG_SIZE | KIRA_SNAP_CHG_HASH)) != 0U)
                    ? KIRA_SNAP_MODIFIED
                    : KIRA_SNAP_UNCHANGED;

            rc = snap_diff_push(&tmp, ne->rel_path, st, flags,
                                oe->size, ne->size,
                                oe->mtime, ne->mtime,
                                oe->hash, ne->hash);
            i++;
            j++;
        }

        if (rc != KIRA_SNAP_OK) {
            kira_snap_diff_free(&tmp);
            return rc;
        }
    }

    while (i < old_manifest->count) {
        const kira_snap_entry_t *oe = &old_manifest->entries[i++];
        rc = snap_diff_push(&tmp, oe->rel_path, KIRA_SNAP_DELETED,
                            KIRA_SNAP_CHG_NONE,
                            oe->size, 0U, oe->mtime, 0, oe->hash, 0U);
        if (rc != KIRA_SNAP_OK) {
            kira_snap_diff_free(&tmp);
            return rc;
        }
    }

    while (j < new_manifest->count) {
        const kira_snap_entry_t *ne = &new_manifest->entries[j++];
        rc = snap_diff_push(&tmp, ne->rel_path, KIRA_SNAP_ADDED,
                            KIRA_SNAP_CHG_NONE,
                            0U, ne->size, 0, ne->mtime, 0U, ne->hash);
        if (rc != KIRA_SNAP_OK) {
            kira_snap_diff_free(&tmp);
            return rc;
        }
    }

    *out_diff = tmp;
    return KIRA_SNAP_OK;
}

/* ------------------------------------------------------------------------- */
/* Atomic manifest serialization & validated load                            */
/* ------------------------------------------------------------------------- */

int kira_snap_save(const kira_snap_manifest_t *manifest, const char *file_path) {
    if (!manifest || !file_path || file_path[0] == '\0') {
        return KIRA_SNAP_ERR_ARGS;
    }

    char tmp_path[KIRA_SNAP_PATH_MAX + 8U];
    int n = snprintf(tmp_path, sizeof(tmp_path), "%s.tmp", file_path);
    if (n < 0 || (size_t)n >= sizeof(tmp_path)) {
        return KIRA_SNAP_ERR_PATH_LONG;
    }

    FILE *fp = fopen(tmp_path, "wb");
    if (!fp) {
        return KIRA_SNAP_ERR_IO;
    }

    if (fprintf(fp, "%s\n", KIRA_SNAP_MAGIC) < 0 ||
        fprintf(fp, "VERSION %u\n", manifest->format_version) < 0 ||
        fprintf(fp, "CREATED %" PRId64 "\n", manifest->created_at) < 0 ||
        fprintf(fp, "ROOT ") < 0 ||
        snap_write_escaped(fp, manifest->root_path) != KIRA_SNAP_OK ||
        fputc('\n', fp) == EOF ||
        fprintf(fp, "COUNT %zu\n", manifest->count) < 0) {
        fclose(fp);
        (void)remove(tmp_path);
        return KIRA_SNAP_ERR_IO;
    }

    for (size_t i = 0U; i < manifest->count; ++i) {
        const kira_snap_entry_t *e = &manifest->entries[i];
        if (fprintf(fp, "ENTRY\t%" PRIu64 "\t%" PRId64 "\t%016" PRIx64 "\t",
                    e->size, e->mtime, e->hash) < 0 ||
            snap_write_escaped(fp, e->rel_path) != KIRA_SNAP_OK ||
            fputc('\n', fp) == EOF) {
            fclose(fp);
            (void)remove(tmp_path);
            return KIRA_SNAP_ERR_IO;
        }
    }

    uint64_t csum = kira_snap_manifest_checksum(manifest);
    if (fprintf(fp, "CHECKSUM %016" PRIx64 "\n", csum) < 0 || fflush(fp) != 0) {
        fclose(fp);
        (void)remove(tmp_path);
        return KIRA_SNAP_ERR_IO;
    }

    if (fclose(fp) != 0) {
        (void)remove(tmp_path);
        return KIRA_SNAP_ERR_IO;
    }

    if (rename(tmp_path, file_path) != 0) {
        (void)remove(tmp_path);
        return KIRA_SNAP_ERR_IO;
    }

    return KIRA_SNAP_OK;
}

int kira_snap_load(const char *file_path, kira_snap_manifest_t *out_manifest) {
    if (!file_path || file_path[0] == '\0' || !out_manifest) {
        return KIRA_SNAP_ERR_ARGS;
    }

    FILE *fp = fopen(file_path, "rb");
    if (!fp) {
        return KIRA_SNAP_ERR_IO;
    }

    char line[KIRA_SNAP_LINE_BUF_SIZE];
    kira_snap_manifest_t tmp;
    kira_snap_manifest_init(&tmp);

    /* Line 1: Magic */
    if (!fgets(line, sizeof(line), fp)) {
        fclose(fp);
        return KIRA_SNAP_ERR_PARSE;
    }
    snap_strip_eol(line);
    if (strcmp(line, KIRA_SNAP_MAGIC) != 0) {
        fclose(fp);
        return KIRA_SNAP_ERR_CORRUPT;
    }

    /* Line 2: VERSION */
    if (!fgets(line, sizeof(line), fp)) {
        fclose(fp);
        return KIRA_SNAP_ERR_PARSE;
    }
    snap_strip_eol(line);
    if (strncmp(line, "VERSION ", 8U) != 0) {
        fclose(fp);
        return KIRA_SNAP_ERR_PARSE;
    }
    uint64_t ver = 0U;
    if (snap_parse_u64(line + 8U, 10, &ver) != KIRA_SNAP_OK || ver != KIRA_SNAP_FORMAT_VERSION) {
        fclose(fp);
        return KIRA_SNAP_ERR_CORRUPT;
    }
    tmp.format_version = (uint32_t)ver;

    /* Line 3: CREATED */
    if (!fgets(line, sizeof(line), fp)) {
        fclose(fp);
        return KIRA_SNAP_ERR_PARSE;
    }
    snap_strip_eol(line);
    if (strncmp(line, "CREATED ", 8U) != 0 ||
        snap_parse_i64(line + 8U, &tmp.created_at) != KIRA_SNAP_OK) {
        fclose(fp);
        return KIRA_SNAP_ERR_PARSE;
    }

    /* Line 4: ROOT */
    if (!fgets(line, sizeof(line), fp)) {
        fclose(fp);
        return KIRA_SNAP_ERR_PARSE;
    }
    snap_strip_eol(line);
    if (strncmp(line, "ROOT ", 5U) != 0) {
        fclose(fp);
        return KIRA_SNAP_ERR_PARSE;
    }
    int rc = snap_unescape(line + 5U, tmp.root_path, sizeof(tmp.root_path));
    if (rc != KIRA_SNAP_OK) {
        fclose(fp);
        return rc;
    }

    /* Line 5: COUNT */
    if (!fgets(line, sizeof(line), fp)) {
        fclose(fp);
        return KIRA_SNAP_ERR_PARSE;
    }
    snap_strip_eol(line);
    if (strncmp(line, "COUNT ", 6U) != 0) {
        fclose(fp);
        return KIRA_SNAP_ERR_PARSE;
    }
    uint64_t expected_count = 0U;
    if (snap_parse_u64(line + 6U, 10, &expected_count) != KIRA_SNAP_OK) {
        fclose(fp);
        return KIRA_SNAP_ERR_PARSE;
    }

    /* Entries */
    for (uint64_t idx = 0U; idx < expected_count; ++idx) {
        if (!fgets(line, sizeof(line), fp)) {
            fclose(fp);
            kira_snap_manifest_free(&tmp);
            return KIRA_SNAP_ERR_CORRUPT;
        }
        snap_strip_eol(line);
        if (strncmp(line, "ENTRY\t", 6U) != 0) {
            fclose(fp);
            kira_snap_manifest_free(&tmp);
            return KIRA_SNAP_ERR_PARSE;
        }

        char *p_size = line + 6U;
        char *tab1 = strchr(p_size, '\t');
        if (!tab1) {
            fclose(fp);
            kira_snap_manifest_free(&tmp);
            return KIRA_SNAP_ERR_PARSE;
        }
        *tab1 = '\0';

        char *p_mtime = tab1 + 1;
        char *tab2 = strchr(p_mtime, '\t');
        if (!tab2) {
            fclose(fp);
            kira_snap_manifest_free(&tmp);
            return KIRA_SNAP_ERR_PARSE;
        }
        *tab2 = '\0';

        char *p_hash = tab2 + 1;
        char *tab3 = strchr(p_hash, '\t');
        if (!tab3) {
            fclose(fp);
            kira_snap_manifest_free(&tmp);
            return KIRA_SNAP_ERR_PARSE;
        }
        *tab3 = '\0';

        char *p_path = tab3 + 1;
        uint64_t sz = 0U;
        int64_t mt = 0;
        uint64_t hs = 0U;
        if (snap_parse_u64(p_size, 10, &sz) != KIRA_SNAP_OK ||
            snap_parse_i64(p_mtime, &mt) != KIRA_SNAP_OK ||
            snap_parse_u64(p_hash, 16, &hs) != KIRA_SNAP_OK) {
            fclose(fp);
            kira_snap_manifest_free(&tmp);
            return KIRA_SNAP_ERR_PARSE;
        }

        char unescaped[KIRA_SNAP_PATH_MAX];
        rc = snap_unescape(p_path, unescaped, sizeof(unescaped));
        if (rc != KIRA_SNAP_OK || unescaped[0] == '\0') {
            fclose(fp);
            kira_snap_manifest_free(&tmp);
            return (rc != KIRA_SNAP_OK) ? rc : KIRA_SNAP_ERR_PARSE;
        }

        rc = snap_manifest_push(&tmp, unescaped, sz, mt, hs);
        if (rc != KIRA_SNAP_OK) {
            fclose(fp);
            kira_snap_manifest_free(&tmp);
            return rc;
        }
    }

    /* Footer: CHECKSUM */
    if (!fgets(line, sizeof(line), fp)) {
        fclose(fp);
        kira_snap_manifest_free(&tmp);
        return KIRA_SNAP_ERR_CORRUPT;
    }
    snap_strip_eol(line);
    if (strncmp(line, "CHECKSUM ", 9U) != 0) {
        fclose(fp);
        kira_snap_manifest_free(&tmp);
        return KIRA_SNAP_ERR_CORRUPT;
    }

    uint64_t file_csum = 0U;
    if (snap_parse_u64(line + 9U, 16, &file_csum) != KIRA_SNAP_OK) {
        fclose(fp);
        kira_snap_manifest_free(&tmp);
        return KIRA_SNAP_ERR_PARSE;
    }

    fclose(fp);

    /* Verify integrity checksum before sorting */
    if (kira_snap_manifest_checksum(&tmp) != file_csum) {
        kira_snap_manifest_free(&tmp);
        return KIRA_SNAP_ERR_CORRUPT;
    }

    /* Guarantee sorted invariant even if externally crafted with matching checksum */
    if (tmp.count > 1U) {
        qsort(tmp.entries, tmp.count, sizeof(kira_snap_entry_t), snap_entry_cmp);
    }

    *out_manifest = tmp;
    return KIRA_SNAP_OK;
}

/* ------------------------------------------------------------------------- */
/* Human-readable helpers                                                    */
/* ------------------------------------------------------------------------- */

const char *kira_snap_status_name(kira_snap_status_t status) {
    switch (status) {
        case KIRA_SNAP_UNCHANGED: return "UNCHANGED";
        case KIRA_SNAP_ADDED:     return "ADDED";
        case KIRA_SNAP_MODIFIED:  return "MODIFIED";
        case KIRA_SNAP_DELETED:   return "DELETED";
        default:                  return "UNKNOWN";
    }
}

const char *kira_snap_strerror(int err) {
    switch (err) {
        case KIRA_SNAP_OK:            return "ok";
        case KIRA_SNAP_ERR_ARGS:      return "invalid arguments";
        case KIRA_SNAP_ERR_NOMEM:     return "out of memory";
        case KIRA_SNAP_ERR_IO:        return "I/O error";
        case KIRA_SNAP_ERR_PATH_LONG: return "path too long";
        case KIRA_SNAP_ERR_PARSE:     return "manifest parse error";
        case KIRA_SNAP_ERR_CORRUPT:   return "corrupt manifest";
        case KIRA_SNAP_ERR_NOT_DIR:   return "target is not a directory";
        default:                      return "unknown error";
    }
}
