#define _GNU_SOURCE

#include "kira_txpkg.h"

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <inttypes.h>
#include <linux/fs.h>
#include <linux/fsverity.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <sys/types.h>
#include <unistd.h>

#ifndef RENAME_EXCHANGE
#define RENAME_EXCHANGE (1U << 1)
#endif

#ifndef FICLONE
#define FICLONE _IOW(0x94, 9, int)
#endif

#ifndef FS_VERITY_FL
#define FS_VERITY_FL 0x00100000
#endif

#define TXPKG_DIR_FLAGS  (O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC)
#define TXPKG_MAX_REL    512U
#define TXPKG_IO_BUF_LEN 16384U

/* =========================================================================
 * Self-contained pure C11 FIPS 180-4 SHA-256 (for CAS & fs-verity compat)
 * ========================================================================= */

typedef struct {
    uint32_t state[8];
    uint64_t bitcount;
    uint8_t  buf[64];
    size_t   buflen;
} tx_sha256_ctx_t;

static const uint32_t k_sha256[64] = {
    0x428a2f98U, 0x71374491U, 0xb5c0fbcfU, 0xe9b5dba5U,
    0x3956c25bU, 0x59f111f1U, 0x923f82a4U, 0xab1c5ed5U,
    0xd807aa98U, 0x12835b01U, 0x243185beU, 0x550c7dc3U,
    0x72be5d74U, 0x80deb1feU, 0x9bdc06a7U, 0xc19bf174U,
    0xe49b69c1U, 0xefbe4786U, 0x0fc19dc6U, 0x240ca1ccU,
    0x2de92c6fU, 0x4a7484aaU, 0x5cb0a9dcU, 0x76f988daU,
    0x983e5152U, 0xa831c66dU, 0xb00327c8U, 0xbf597fc7U,
    0xc6e00bf3U, 0xd5a79147U, 0x06ca6351U, 0x14292967U,
    0x27b70a85U, 0x2e1b2138U, 0x4d2c6dfcU, 0x53380d13U,
    0x650a7354U, 0x766a0abbU, 0x81c2c92eU, 0x92722c85U,
    0xa2bfe8a1U, 0xa81a664bU, 0xc24b8b70U, 0xc76c51a3U,
    0xd192e819U, 0xd6990624U, 0xf40e3585U, 0x106aa070U,
    0x19a4c116U, 0x1e376c08U, 0x2748774cU, 0x34b0bcb5U,
    0x391c0cb3U, 0x4ed8aa4aU, 0x5b9cca4fU, 0x682e6ff3U,
    0x748f82eeU, 0x78a5636fU, 0x84c87814U, 0x8cc70208U,
    0x90befffaU, 0xa4506cebU, 0xbef9a3f7U, 0xc67178f2U
};

static inline uint32_t tx_rotr32(uint32_t x, uint32_t n) {
    return (x >> n) | (x << (32U - n));
}

static void tx_sha256_transform(tx_sha256_ctx_t *ctx, const uint8_t block[64]) {
    uint32_t w[64];
    for (size_t i = 0; i < 16U; i++) {
        w[i] = ((uint32_t)block[i * 4U] << 24) |
               ((uint32_t)block[i * 4U + 1U] << 16) |
               ((uint32_t)block[i * 4U + 2U] << 8) |
               ((uint32_t)block[i * 4U + 3U]);
    }
    for (size_t i = 16U; i < 64U; i++) {
        uint32_t s0 = tx_rotr32(w[i - 15U], 7U) ^ tx_rotr32(w[i - 15U], 18U) ^ (w[i - 15U] >> 3);
        uint32_t s1 = tx_rotr32(w[i - 2U], 17U) ^ tx_rotr32(w[i - 2U], 19U) ^ (w[i - 2U] >> 10);
        w[i] = w[i - 16U] + s0 + w[i - 7U] + s1;
    }

    uint32_t a = ctx->state[0];
    uint32_t b = ctx->state[1];
    uint32_t c = ctx->state[2];
    uint32_t d = ctx->state[3];
    uint32_t e = ctx->state[4];
    uint32_t f = ctx->state[5];
    uint32_t g = ctx->state[6];
    uint32_t h = ctx->state[7];

    for (size_t i = 0; i < 64U; i++) {
        uint32_t S1 = tx_rotr32(e, 6U) ^ tx_rotr32(e, 11U) ^ tx_rotr32(e, 25U);
        uint32_t ch = (e & f) ^ ((~e) & g);
        uint32_t t1 = h + S1 + ch + k_sha256[i] + w[i];
        uint32_t S0 = tx_rotr32(a, 2U) ^ tx_rotr32(a, 13U) ^ tx_rotr32(a, 22U);
        uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
        uint32_t t2 = S0 + maj;

        h = g;
        g = f;
        f = e;
        e = d + t1;
        d = c;
        c = b;
        b = a;
        a = t1 + t2;
    }

    ctx->state[0] += a;
    ctx->state[1] += b;
    ctx->state[2] += c;
    ctx->state[3] += d;
    ctx->state[4] += e;
    ctx->state[5] += f;
    ctx->state[6] += g;
    ctx->state[7] += h;
}

static void tx_sha256_init(tx_sha256_ctx_t *ctx) {
    ctx->state[0] = 0x6a09e667U;
    ctx->state[1] = 0xbb67ae85U;
    ctx->state[2] = 0x3c6ef372U;
    ctx->state[3] = 0xa54ff53aU;
    ctx->state[4] = 0x510e527fU;
    ctx->state[5] = 0x9b05688cU;
    ctx->state[6] = 0x1f83d9abU;
    ctx->state[7] = 0x5be0cd19U;
    ctx->bitcount = 0U;
    ctx->buflen = 0U;
}

static void tx_sha256_update(tx_sha256_ctx_t *ctx, const void *data, size_t len) {
    const uint8_t *p = (const uint8_t *)data;
    while (len > 0U) {
        size_t take = 64U - ctx->buflen;
        if (take > len) {
            take = len;
        }
        memcpy(ctx->buf + ctx->buflen, p, take);
        ctx->buflen += take;
        ctx->bitcount += (uint64_t)take * 8U;
        p += take;
        len -= take;
        if (ctx->buflen == 64U) {
            tx_sha256_transform(ctx, ctx->buf);
            ctx->buflen = 0U;
        }
    }
}

static void tx_sha256_final_hex(tx_sha256_ctx_t *ctx, char out_hex[65]) {
    static const char hex_chars[16] = "0123456789abcdef";
    uint64_t total_bits = ctx->bitcount;

    ctx->buf[ctx->buflen++] = 0x80U;
    if (ctx->buflen > 56U) {
        while (ctx->buflen < 64U) {
            ctx->buf[ctx->buflen++] = 0x00U;
        }
        tx_sha256_transform(ctx, ctx->buf);
        ctx->buflen = 0U;
    }
    while (ctx->buflen < 56U) {
        ctx->buf[ctx->buflen++] = 0x00U;
    }
    for (int i = 7; i >= 0; i--) {
        ctx->buf[56U + (size_t)(7 - i)] = (uint8_t)((total_bits >> (i * 8)) & 0xffU);
    }
    tx_sha256_transform(ctx, ctx->buf);

    for (size_t i = 0; i < 8U; i++) {
        uint32_t v = ctx->state[i];
        for (size_t j = 0; j < 8U; j++) {
            uint32_t nib = (v >> (28U - (uint32_t)j * 4U)) & 0x0fU;
            out_hex[i * 8U + j] = hex_chars[nib];
        }
    }
    out_hex[64] = '\0';
}

static void tx_sha256_buf_hex(const void *data, size_t len, char out_hex[65]) {
    tx_sha256_ctx_t ctx;
    tx_sha256_init(&ctx);
    if (len > 0U && data != NULL) {
        tx_sha256_update(&ctx, data, len);
    }
    tx_sha256_final_hex(&ctx, out_hex);
}

static int tx_sha256_fd_hex(int fd, char out_hex[65]) {
    tx_sha256_ctx_t ctx;
    uint8_t buf[TXPKG_IO_BUF_LEN];
    tx_sha256_init(&ctx);
    for (;;) {
        ssize_t n = read(fd, buf, sizeof(buf));
        if (n < 0) {
            if (errno == EINTR) {
                continue;
            }
            return -errno;
        }
        if (n == 0) {
            break;
        }
        tx_sha256_update(&ctx, buf, (size_t)n);
    }
    tx_sha256_final_hex(&ctx, out_hex);
    return 0;
}

/* =========================================================================
 * Validation & Low-Level Syscall Helpers
 * ========================================================================= */

static bool tx_is_valid_sha256_hex(const char *hex) {
    if (hex == NULL) {
        return false;
    }
    for (size_t i = 0; i < KIRA_TXPKG_HASH_HEX_LEN; i++) {
        char c = hex[i];
        bool ok = (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f');
        if (!ok) {
            return false;
        }
    }
    return hex[KIRA_TXPKG_HASH_HEX_LEN] == '\0';
}

static bool tx_is_valid_rel_name(const char *rel_name) {
    if (rel_name == NULL || rel_name[0] == '\0' || rel_name[0] == '/') {
        return false;
    }
    size_t total = strlen(rel_name);
    if (total == 0U || total > TXPKG_MAX_REL || rel_name[total - 1U] == '/') {
        return false;
    }

    const char *p = rel_name;
    while (*p != '\0') {
        const char *slash = strchr(p, '/');
        size_t comp_len = (slash != NULL) ? (size_t)(slash - p) : strlen(p);
        if (comp_len == 0U || comp_len > 255U) {
            return false;
        }
        if ((comp_len == 1U && p[0] == '.') ||
            (comp_len == 2U && p[0] == '.' && p[1] == '.')) {
            return false;
        }
        if (slash == NULL) {
            break;
        }
        p = slash + 1;
    }
    return true;
}

static int tx_write_all(int fd, const void *buf, size_t len) {
    const uint8_t *p = (const uint8_t *)buf;
    size_t rem = len;
    while (rem > 0U) {
        ssize_t n = write(fd, p, rem);
        if (n < 0) {
            if (errno == EINTR) {
                continue;
            }
            return -errno;
        }
        p += (size_t)n;
        rem -= (size_t)n;
    }
    return 0;
}

static int tx_renameat2_exchange(int olddirfd, const char *oldpath,
                                 int newdirfd, const char *newpath) {
    long rc = syscall(SYS_renameat2, olddirfd, oldpath, newdirfd, newpath,
                      (unsigned int)RENAME_EXCHANGE);
    if (rc != 0) {
        return -errno;
    }
    return 0;
}

static int tx_open_root_fd(const kira_txpkg_store_t *s) {
    if (s == NULL || s->root_dir[0] == '\0') {
        return -EINVAL;
    }
    int fd = open(s->root_dir, TXPKG_DIR_FLAGS);
    if (fd < 0) {
        return -errno;
    }
    return fd;
}

static int tx_ensure_subdir(int parent_fd, const char *name) {
    if (mkdirat(parent_fd, name, 0755) < 0 && errno != EEXIST) {
        return -errno;
    }
    int sub_fd = openat(parent_fd, name, TXPKG_DIR_FLAGS);
    if (sub_fd < 0) {
        return -errno;
    }
    close(sub_fd);
    return 0;
}

static int tx_fsync_tree_fd(int dir_fd) {
    int dup_fd = fcntl(dir_fd, F_DUPFD_CLOEXEC, 0);
    if (dup_fd < 0) {
        return -errno;
    }
    DIR *d = fdopendir(dup_fd);
    if (d == NULL) {
        int err = errno;
        close(dup_fd);
        return -err;
    }
    rewinddir(d);

    int rc = 0;
    struct dirent *de;
    while ((de = readdir(d)) != NULL) {
        if (strcmp(de->d_name, ".") == 0 || strcmp(de->d_name, "..") == 0) {
            continue;
        }
        struct stat st;
        if (fstatat(dir_fd, de->d_name, &st, AT_SYMLINK_NOFOLLOW) < 0) {
            rc = -errno;
            break;
        }
        if (S_ISDIR(st.st_mode)) {
            int sub_fd = openat(dir_fd, de->d_name, TXPKG_DIR_FLAGS);
            if (sub_fd < 0) {
                rc = -errno;
                break;
            }
            rc = tx_fsync_tree_fd(sub_fd);
            close(sub_fd);
            if (rc < 0) {
                break;
            }
        } else if (S_ISREG(st.st_mode)) {
            int f_fd = openat(dir_fd, de->d_name, O_RDONLY | O_NOFOLLOW | O_CLOEXEC);
            if (f_fd < 0) {
                rc = -errno;
                break;
            }
            if (fsync(f_fd) < 0) {
                rc = -errno;
            }
            close(f_fd);
            if (rc < 0) {
                break;
            }
        }
    }

    closedir(d);
    if (rc == 0 && fsync(dir_fd) < 0) {
        rc = -errno;
    }
    return rc;
}

static int tx_rm_rf_at(int parent_fd, const char *name) {
    struct stat st;
    if (fstatat(parent_fd, name, &st, AT_SYMLINK_NOFOLLOW) < 0) {
        return (errno == ENOENT) ? 0 : -errno;
    }
    if (!S_ISDIR(st.st_mode)) {
        if (unlinkat(parent_fd, name, 0) < 0) {
            return -errno;
        }
        return 0;
    }

    int sub_fd = openat(parent_fd, name, TXPKG_DIR_FLAGS);
    if (sub_fd < 0) {
        return -errno;
    }
    int dup_fd = fcntl(sub_fd, F_DUPFD_CLOEXEC, 0);
    if (dup_fd < 0) {
        int err = errno;
        close(sub_fd);
        return -err;
    }
    DIR *d = fdopendir(dup_fd);
    if (d == NULL) {
        int err = errno;
        close(dup_fd);
        close(sub_fd);
        return -err;
    }

    int rc = 0;
    struct dirent *de;
    while ((de = readdir(d)) != NULL) {
        if (strcmp(de->d_name, ".") == 0 || strcmp(de->d_name, "..") == 0) {
            continue;
        }
        rc = tx_rm_rf_at(sub_fd, de->d_name);
        if (rc < 0) {
            break;
        }
    }

    closedir(d);
    close(sub_fd);
    if (rc == 0) {
        if (unlinkat(parent_fd, name, AT_REMOVEDIR) < 0) {
            return -errno;
        }
    }
    return rc;
}

/* =========================================================================
 * Persistent Generation State (.kira_state)
 * ========================================================================= */

static int tx_save_state(int root_fd, uint64_t current_gen, uint64_t previous_gen) {
    char payload[96];
    int n = snprintf(payload, sizeof(payload), "%" PRIu64 " %" PRIu64 "\n",
                     current_gen, previous_gen);
    if (n <= 0 || (size_t)n >= sizeof(payload)) {
        return -EIO;
    }

    (void)unlinkat(root_fd, ".kira_state.tmp", 0);
    int fd = openat(root_fd, ".kira_state.tmp",
                    O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, 0644);
    if (fd < 0) {
        return -errno;
    }
    int rc = tx_write_all(fd, payload, (size_t)n);
    if (rc == 0 && fsync(fd) < 0) {
        rc = -errno;
    }
    close(fd);
    if (rc < 0) {
        (void)unlinkat(root_fd, ".kira_state.tmp", 0);
        return rc;
    }
    if (renameat(root_fd, ".kira_state.tmp", root_fd, ".kira_state") < 0) {
        int err = errno;
        (void)unlinkat(root_fd, ".kira_state.tmp", 0);
        return -err;
    }
    if (fsync(root_fd) < 0) {
        return -errno;
    }
    return 0;
}

static void tx_load_state(int root_fd, uint64_t *current_gen, uint64_t *previous_gen) {
    *current_gen = 0U;
    *previous_gen = 0U;
    int fd = openat(root_fd, ".kira_state", O_RDONLY | O_NOFOLLOW | O_CLOEXEC);
    if (fd < 0) {
        return;
    }
    char buf[96];
    ssize_t n = read(fd, buf, sizeof(buf) - 1U);
    close(fd);
    if (n <= 0) {
        return;
    }
    buf[n] = '\0';
    uint64_t c = 0U;
    uint64_t p = 0U;
    if (sscanf(buf, "%" SCNu64 " %" SCNu64, &c, &p) == 2) {
        *current_gen = c;
        *previous_gen = p;
    }
}

static int tx_count_cas_objects(int cas_fd, uint32_t *out_count) {
    int dup_fd = fcntl(cas_fd, F_DUPFD_CLOEXEC, 0);
    if (dup_fd < 0) {
        return -errno;
    }
    DIR *d = fdopendir(dup_fd);
    if (d == NULL) {
        int err = errno;
        close(dup_fd);
        return -err;
    }
    uint32_t count = 0U;
    struct dirent *de;
    while ((de = readdir(d)) != NULL) {
        if (!tx_is_valid_sha256_hex(de->d_name)) {
            continue;
        }
        struct stat st;
        if (fstatat(cas_fd, de->d_name, &st, AT_SYMLINK_NOFOLLOW) == 0 && S_ISREG(st.st_mode)) {
            count++;
        }
    }
    closedir(d);
    *out_count = count;
    return 0;
}

static bool tx_probe_fsverity_support_dir(int root_fd) {
    const char *probe_name = ".kira_verity_probe";
    (void)unlinkat(root_fd, probe_name, 0);
    int fd = openat(root_fd, probe_name,
                    O_RDWR | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, 0600);
    if (fd < 0) {
        return false;
    }
    uint8_t byte = 0x5AU;
    (void)tx_write_all(fd, &byte, 1U);
    close(fd);

    bool supported = false;
    int rfd = openat(root_fd, probe_name, O_RDONLY | O_NOFOLLOW | O_CLOEXEC);
    if (rfd >= 0) {
        struct {
            struct fsverity_digest hdr;
            uint8_t digest[64];
        } meas;
        memset(&meas, 0, sizeof(meas));
        meas.hdr.digest_size = sizeof(meas.digest);
        if (ioctl(rfd, FS_IOC_MEASURE_VERITY, &meas) == 0) {
            supported = true;
        } else if (errno == ENODATA) {
            /* ENODATA means filesystem supports fs-verity; file just isn't enabled. */
            supported = true;
        }
        close(rfd);
    }
    (void)unlinkat(root_fd, probe_name, 0);
    return supported;
}

/* =========================================================================
 * Reachable Digest Set (for Mark-and-Sweep GC)
 * ========================================================================= */

typedef struct {
    char (*hashes)[65];
    size_t count;
    size_t cap;
} tx_hash_set_t;

static void tx_hash_set_free(tx_hash_set_t *set) {
    free(set->hashes);
    set->hashes = NULL;
    set->count = 0U;
    set->cap = 0U;
}

static bool tx_hash_set_contains(const tx_hash_set_t *set, const char *hex) {
    for (size_t i = 0; i < set->count; i++) {
        if (memcmp(set->hashes[i], hex, KIRA_TXPKG_HASH_HEX_LEN) == 0) {
            return true;
        }
    }
    return false;
}

static int tx_hash_set_add(tx_hash_set_t *set, const char hex[65]) {
    if (tx_hash_set_contains(set, hex)) {
        return 0;
    }
    if (set->count == set->cap) {
        size_t new_cap = (set->cap == 0U) ? 32U : (set->cap * 2U);
        char (*next)[65] = realloc(set->hashes, new_cap * sizeof(*next));
        if (next == NULL) {
            return -ENOMEM;
        }
        set->hashes = next;
        set->cap = new_cap;
    }
    memcpy(set->hashes[set->count], hex, 65U);
    set->count++;
    return 0;
}

static int tx_mark_tree_fd(int dir_fd, tx_hash_set_t *set) {
    int dup_fd = fcntl(dir_fd, F_DUPFD_CLOEXEC, 0);
    if (dup_fd < 0) {
        return -errno;
    }
    DIR *d = fdopendir(dup_fd);
    if (d == NULL) {
        int err = errno;
        close(dup_fd);
        return -err;
    }
    rewinddir(d);

    int rc = 0;
    struct dirent *de;
    while ((de = readdir(d)) != NULL) {
        if (strcmp(de->d_name, ".") == 0 || strcmp(de->d_name, "..") == 0) {
            continue;
        }
        struct stat st;
        if (fstatat(dir_fd, de->d_name, &st, AT_SYMLINK_NOFOLLOW) < 0) {
            rc = -errno;
            break;
        }
        if (S_ISDIR(st.st_mode)) {
            int sub_fd = openat(dir_fd, de->d_name, TXPKG_DIR_FLAGS);
            if (sub_fd < 0) {
                rc = -errno;
                break;
            }
            rc = tx_mark_tree_fd(sub_fd, set);
            close(sub_fd);
            if (rc < 0) {
                break;
            }
        } else if (S_ISREG(st.st_mode)) {
            int f_fd = openat(dir_fd, de->d_name, O_RDONLY | O_NOFOLLOW | O_CLOEXEC);
            if (f_fd < 0) {
                rc = -errno;
                break;
            }
            char hex[65];
            rc = tx_sha256_fd_hex(f_fd, hex);
            close(f_fd);
            if (rc < 0) {
                break;
            }
            rc = tx_hash_set_add(set, hex);
            if (rc < 0) {
                break;
            }
        }
    }

    closedir(d);
    return rc;
}

/* =========================================================================
 * Public API Implementation
 * ========================================================================= */

int kira_txpkg_init(kira_txpkg_store_t *s, const char *root_dir) {
    if (s == NULL || root_dir == NULL || root_dir[0] == '\0') {
        return -EINVAL;
    }
    size_t rlen = strlen(root_dir);
    if (rlen >= sizeof(s->root_dir)) {
        return -ENAMETOOLONG;
    }

    memset(s, 0, sizeof(*s));
    memcpy(s->root_dir, root_dir, rlen + 1U);

    if (mkdir(root_dir, 0755) < 0 && errno != EEXIST) {
        return -errno;
    }

    int root_fd = open(root_dir, TXPKG_DIR_FLAGS);
    if (root_fd < 0) {
        return -errno;
    }

    int rc = tx_ensure_subdir(root_fd, "cas");
    if (rc == 0) {
        rc = tx_ensure_subdir(root_fd, "staging");
    }
    if (rc == 0) {
        rc = tx_ensure_subdir(root_fd, "current");
    }
    if (rc == 0) {
        rc = tx_ensure_subdir(root_fd, "previous");
    }
    if (rc < 0) {
        close(root_fd);
        return rc;
    }

    int cas_fd = openat(root_fd, "cas", TXPKG_DIR_FLAGS);
    if (cas_fd < 0) {
        int err = errno;
        close(root_fd);
        return -err;
    }
    rc = tx_count_cas_objects(cas_fd, &s->cas_objects);
    close(cas_fd);
    if (rc < 0) {
        close(root_fd);
        return rc;
    }

    tx_load_state(root_fd, &s->current_gen, &s->previous_gen);
    s->fsverity_supported = tx_probe_fsverity_support_dir(root_fd);

    if (fsync(root_fd) < 0) {
        int err = errno;
        close(root_fd);
        return -err;
    }
    close(root_fd);
    return 0;
}

int kira_txpkg_cas_put(kira_txpkg_store_t *s, const void *data, size_t len,
                       char out_sha256_hex[65]) {
    if (s == NULL || out_sha256_hex == NULL || s->root_dir[0] == '\0') {
        return -EINVAL;
    }
    if (len > 0U && data == NULL) {
        return -EINVAL;
    }

    char hex[65];
    tx_sha256_buf_hex(data, len, hex);

    int root_fd = tx_open_root_fd(s);
    if (root_fd < 0) {
        return root_fd;
    }
    int cas_fd = openat(root_fd, "cas", TXPKG_DIR_FLAGS);
    close(root_fd);
    if (cas_fd < 0) {
        return -errno;
    }

    bool existed = false;
    struct stat st;
    if (fstatat(cas_fd, hex, &st, AT_SYMLINK_NOFOLLOW) == 0) {
        if (!S_ISREG(st.st_mode)) {
            close(cas_fd);
            return -EINVAL;
        }
        if (st.st_size >= 0 && (size_t)st.st_size == len) {
            memcpy(out_sha256_hex, hex, 65U);
            close(cas_fd);
            return 0;
        }
        existed = true;
    }

    char tmp_name[96];
    int tn = snprintf(tmp_name, sizeof(tmp_name), ".tmp.%ld.%.16s",
                      (long)getpid(), hex);
    if (tn <= 0 || (size_t)tn >= sizeof(tmp_name)) {
        close(cas_fd);
        return -EIO;
    }

    (void)unlinkat(cas_fd, tmp_name, 0);
    int tmp_fd = openat(cas_fd, tmp_name,
                        O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, 0644);
    if (tmp_fd < 0) {
        int err = errno;
        close(cas_fd);
        return -err;
    }

    int rc = 0;
    if (len > 0U) {
        rc = tx_write_all(tmp_fd, data, len);
    }
    if (rc == 0 && fsync(tmp_fd) < 0) {
        rc = -errno;
    }
    if (rc == 0 && fchmod(tmp_fd, 0444) < 0) {
        rc = -errno;
    }
    close(tmp_fd);

    if (rc < 0) {
        (void)unlinkat(cas_fd, tmp_name, 0);
        close(cas_fd);
        return rc;
    }

    if (renameat(cas_fd, tmp_name, cas_fd, hex) < 0) {
        int err = errno;
        (void)unlinkat(cas_fd, tmp_name, 0);
        close(cas_fd);
        return -err;
    }
    if (fsync(cas_fd) < 0) {
        int err = errno;
        close(cas_fd);
        return -err;
    }

    if (!existed) {
        s->cas_objects++;
    }
    memcpy(out_sha256_hex, hex, 65U);
    close(cas_fd);
    return 0;
}

static int tx_materialize_from_cas(int cas_fd, int cas_obj_fd, const char *sha256_hex,
                                   int dst_dir_fd, const char *leaf_name) {
    (void)unlinkat(dst_dir_fd, leaf_name, 0);

    /* 1. Try FICLONE (zero-copy CoW reflink on XFS/Btrfs) */
    int dst_fd = openat(dst_dir_fd, leaf_name,
                        O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, 0644);
    if (dst_fd >= 0) {
        if (ioctl(dst_fd, FICLONE, cas_obj_fd) == 0) {
            int rc = (fsync(dst_fd) == 0) ? 0 : -errno;
            close(dst_fd);
            return rc;
        }
        close(dst_fd);
        (void)unlinkat(dst_dir_fd, leaf_name, 0);
    }

    /* 2. Try hardlink (linkat) from CAS */
    if (linkat(cas_fd, sha256_hex, dst_dir_fd, leaf_name, 0) == 0) {
        return 0;
    }

    /* 3. Copy fallback */
    if (lseek(cas_obj_fd, 0, SEEK_SET) < 0) {
        return -errno;
    }
    dst_fd = openat(dst_dir_fd, leaf_name,
                    O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, 0644);
    if (dst_fd < 0) {
        return -errno;
    }

    uint8_t buf[TXPKG_IO_BUF_LEN];
    int rc = 0;
    for (;;) {
        ssize_t n = read(cas_obj_fd, buf, sizeof(buf));
        if (n < 0) {
            if (errno == EINTR) {
                continue;
            }
            rc = -errno;
            break;
        }
        if (n == 0) {
            break;
        }
        rc = tx_write_all(dst_fd, buf, (size_t)n);
        if (rc < 0) {
            break;
        }
    }
    if (rc == 0 && fsync(dst_fd) < 0) {
        rc = -errno;
    }
    close(dst_fd);
    if (rc < 0) {
        (void)unlinkat(dst_dir_fd, leaf_name, 0);
    }
    return rc;
}

int kira_txpkg_stage_gen(kira_txpkg_store_t *s, uint64_t gen_id,
                         const char *rel_name, const char *sha256_hex) {
    if (s == NULL || gen_id == 0U || !tx_is_valid_rel_name(rel_name) ||
        !tx_is_valid_sha256_hex(sha256_hex)) {
        return -EINVAL;
    }

    int root_fd = tx_open_root_fd(s);
    if (root_fd < 0) {
        return root_fd;
    }

    int cas_fd = openat(root_fd, "cas", TXPKG_DIR_FLAGS);
    if (cas_fd < 0) {
        int err = errno;
        close(root_fd);
        return -err;
    }

    int cas_obj_fd = openat(cas_fd, sha256_hex, O_RDONLY | O_NOFOLLOW | O_CLOEXEC);
    if (cas_obj_fd < 0) {
        int err = errno;
        close(cas_fd);
        close(root_fd);
        return -err;
    }
    struct stat cas_st;
    if (fstat(cas_obj_fd, &cas_st) < 0 || !S_ISREG(cas_st.st_mode)) {
        close(cas_obj_fd);
        close(cas_fd);
        close(root_fd);
        return -EINVAL;
    }

    int staging_fd = openat(root_fd, "staging", TXPKG_DIR_FLAGS);
    close(root_fd);
    if (staging_fd < 0) {
        int err = errno;
        close(cas_obj_fd);
        close(cas_fd);
        return -err;
    }

    char gen_name[48];
    int gn = snprintf(gen_name, sizeof(gen_name), "gen-%" PRIu64, gen_id);
    if (gn <= 0 || (size_t)gn >= sizeof(gen_name)) {
        close(staging_fd);
        close(cas_obj_fd);
        close(cas_fd);
        return -EIO;
    }

    if (mkdirat(staging_fd, gen_name, 0755) < 0 && errno != EEXIST) {
        int err = errno;
        close(staging_fd);
        close(cas_obj_fd);
        close(cas_fd);
        return -err;
    }

    int cur_dir_fd = openat(staging_fd, gen_name, TXPKG_DIR_FLAGS);
    close(staging_fd);
    if (cur_dir_fd < 0) {
        int err = errno;
        close(cas_obj_fd);
        close(cas_fd);
        return -err;
    }

    /* Walk intermediate directories with pinned dirfds + O_NOFOLLOW */
    char rel_copy[TXPKG_MAX_REL + 1U];
    memcpy(rel_copy, rel_name, strlen(rel_name) + 1U);

    char *p = rel_copy;
    char *slash = NULL;
    while ((slash = strchr(p, '/')) != NULL) {
        *slash = '\0';
        if (mkdirat(cur_dir_fd, p, 0755) < 0 && errno != EEXIST) {
            int err = errno;
            close(cur_dir_fd);
            close(cas_obj_fd);
            close(cas_fd);
            return -err;
        }
        int next_fd = openat(cur_dir_fd, p, TXPKG_DIR_FLAGS);
        close(cur_dir_fd);
        if (next_fd < 0) {
            int err = errno;
            close(cas_obj_fd);
            close(cas_fd);
            return -err;
        }
        cur_dir_fd = next_fd;
        p = slash + 1;
    }

    int rc = tx_materialize_from_cas(cas_fd, cas_obj_fd, sha256_hex, cur_dir_fd, p);
    if (rc == 0 && fsync(cur_dir_fd) < 0) {
        rc = -errno;
    }

    close(cur_dir_fd);
    close(cas_obj_fd);
    close(cas_fd);
    return rc;
}

int kira_txpkg_commit_swap(kira_txpkg_store_t *s, uint64_t gen_id) {
    if (s == NULL || gen_id == 0U || s->root_dir[0] == '\0') {
        return -EINVAL;
    }

    int root_fd = tx_open_root_fd(s);
    if (root_fd < 0) {
        return root_fd;
    }
    int staging_fd = openat(root_fd, "staging", TXPKG_DIR_FLAGS);
    if (staging_fd < 0) {
        int err = errno;
        close(root_fd);
        return -err;
    }

    char gen_name[48];
    int gn = snprintf(gen_name, sizeof(gen_name), "gen-%" PRIu64, gen_id);
    if (gn <= 0 || (size_t)gn >= sizeof(gen_name)) {
        close(staging_fd);
        close(root_fd);
        return -EIO;
    }

    int gen_fd = openat(staging_fd, gen_name, TXPKG_DIR_FLAGS);
    if (gen_fd < 0) {
        int err = errno;
        close(staging_fd);
        close(root_fd);
        return -err;
    }

    /* Barrier 1: fsync all files and subdirs inside staged generation, then stage dir */
    int rc = tx_fsync_tree_fd(gen_fd);
    close(gen_fd);
    if (rc == 0 && fsync(staging_fd) < 0) {
        rc = -errno;
    }
    if (rc < 0) {
        close(staging_fd);
        close(root_fd);
        return rc;
    }

    /* Barrier 2: atomic swap staging/gen-<id> <-> current */
    rc = tx_renameat2_exchange(staging_fd, gen_name, root_fd, "current");
    if (rc < 0) {
        close(staging_fd);
        close(root_fd);
        return rc;
    }

    /* Barrier 3: fsync parent dirs after atomic swap */
    if (fsync(root_fd) < 0 || fsync(staging_fd) < 0) {
        int err = errno;
        close(staging_fd);
        close(root_fd);
        return -err;
    }

    /* Rotate old current (now at staging/gen-<id>) into previous atomically */
    rc = tx_renameat2_exchange(staging_fd, gen_name, root_fd, "previous");
    if (rc == 0) {
        (void)fsync(root_fd);
        (void)fsync(staging_fd);
        /* Remove obsolete old previous now sitting at staging/gen-<id> */
        (void)tx_rm_rf_at(staging_fd, gen_name);
        (void)fsync(staging_fd);
    }

    s->previous_gen = s->current_gen;
    s->current_gen = gen_id;
    int save_rc = tx_save_state(root_fd, s->current_gen, s->previous_gen);
    if (rc == 0 && save_rc < 0) {
        rc = save_rc;
    }

    close(staging_fd);
    close(root_fd);
    return rc;
}

int kira_txpkg_rollback(kira_txpkg_store_t *s) {
    if (s == NULL || s->root_dir[0] == '\0') {
        return -EINVAL;
    }
    if (s->previous_gen == 0U) {
        return -ENOENT;
    }

    int root_fd = tx_open_root_fd(s);
    if (root_fd < 0) {
        return root_fd;
    }

    int cur_fd = openat(root_fd, "current", TXPKG_DIR_FLAGS);
    if (cur_fd < 0) {
        int err = errno;
        close(root_fd);
        return -err;
    }
    close(cur_fd);

    int prev_fd = openat(root_fd, "previous", TXPKG_DIR_FLAGS);
    if (prev_fd < 0) {
        int err = errno;
        close(root_fd);
        return -err;
    }
    close(prev_fd);

    int rc = tx_renameat2_exchange(root_fd, "current", root_fd, "previous");
    if (rc < 0) {
        close(root_fd);
        return rc;
    }
    if (fsync(root_fd) < 0) {
        int err = errno;
        close(root_fd);
        return -err;
    }

    uint64_t tmp = s->current_gen;
    s->current_gen = s->previous_gen;
    s->previous_gen = tmp;
    rc = tx_save_state(root_fd, s->current_gen, s->previous_gen);

    close(root_fd);
    return rc;
}

int kira_txpkg_gc_sweep(kira_txpkg_store_t *s, uint32_t *out_removed) {
    if (s == NULL || s->root_dir[0] == '\0') {
        return -EINVAL;
    }

    int root_fd = tx_open_root_fd(s);
    if (root_fd < 0) {
        return root_fd;
    }

    tx_hash_set_t reachable;
    memset(&reachable, 0, sizeof(reachable));

    /* Mark phase: scan current, previous, and active staging generation trees */
    int cur_fd = openat(root_fd, "current", TXPKG_DIR_FLAGS);
    if (cur_fd < 0) {
        int err = errno;
        close(root_fd);
        return -err;
    }
    int rc = tx_mark_tree_fd(cur_fd, &reachable);
    close(cur_fd);
    if (rc < 0) {
        tx_hash_set_free(&reachable);
        close(root_fd);
        return rc;
    }

    int prev_fd = openat(root_fd, "previous", TXPKG_DIR_FLAGS);
    if (prev_fd < 0) {
        int err = errno;
        tx_hash_set_free(&reachable);
        close(root_fd);
        return -err;
    }
    rc = tx_mark_tree_fd(prev_fd, &reachable);
    close(prev_fd);
    if (rc < 0) {
        tx_hash_set_free(&reachable);
        close(root_fd);
        return rc;
    }

    int staging_fd = openat(root_fd, "staging", TXPKG_DIR_FLAGS);
    if (staging_fd < 0) {
        int err = errno;
        tx_hash_set_free(&reachable);
        close(root_fd);
        return -err;
    }
    rc = tx_mark_tree_fd(staging_fd, &reachable);
    close(staging_fd);
    if (rc < 0) {
        tx_hash_set_free(&reachable);
        close(root_fd);
        return rc;
    }

    /* Sweep phase: unlink unreachable CAS objects */
    int cas_fd = openat(root_fd, "cas", TXPKG_DIR_FLAGS);
    close(root_fd);
    if (cas_fd < 0) {
        int err = errno;
        tx_hash_set_free(&reachable);
        return -err;
    }

    int dup_fd = fcntl(cas_fd, F_DUPFD_CLOEXEC, 0);
    if (dup_fd < 0) {
        int err = errno;
        close(cas_fd);
        tx_hash_set_free(&reachable);
        return -err;
    }
    DIR *d = fdopendir(dup_fd);
    if (d == NULL) {
        int err = errno;
        close(dup_fd);
        close(cas_fd);
        tx_hash_set_free(&reachable);
        return -err;
    }

    uint32_t removed = 0U;
    uint32_t remaining = 0U;
    struct dirent *de;
    while ((de = readdir(d)) != NULL) {
        if (!tx_is_valid_sha256_hex(de->d_name)) {
            continue;
        }
        struct stat st;
        if (fstatat(cas_fd, de->d_name, &st, AT_SYMLINK_NOFOLLOW) < 0 || !S_ISREG(st.st_mode)) {
            continue;
        }
        if (tx_hash_set_contains(&reachable, de->d_name)) {
            remaining++;
        } else {
            if (unlinkat(cas_fd, de->d_name, 0) == 0) {
                removed++;
            } else {
                remaining++;
            }
        }
    }

    closedir(d);
    if (fsync(cas_fd) < 0) {
        rc = -errno;
    }
    close(cas_fd);
    tx_hash_set_free(&reachable);

    if (rc < 0) {
        return rc;
    }

    s->cas_objects = remaining;
    s->gc_reclaimed += removed;
    if (out_removed != NULL) {
        *out_removed = removed;
    }
    return 0;
}

int kira_txpkg_probe_fsverity(const char *file_path, bool *out_enabled) {
    if (file_path == NULL || file_path[0] == '\0' || out_enabled == NULL) {
        return -EINVAL;
    }
    *out_enabled = false;

    int fd = open(file_path, O_RDONLY | O_NOFOLLOW | O_CLOEXEC);
    if (fd < 0) {
        return -errno;
    }

    struct stat st;
    if (fstat(fd, &st) < 0 || !S_ISREG(st.st_mode)) {
        close(fd);
        return -EINVAL;
    }

    struct {
        struct fsverity_digest hdr;
        uint8_t digest[64];
    } meas;
    memset(&meas, 0, sizeof(meas));
    meas.hdr.digest_size = sizeof(meas.digest);

    if (ioctl(fd, FS_IOC_MEASURE_VERITY, &meas) == 0) {
        *out_enabled = true;
        close(fd);
        return 0;
    }
    if (errno == ENODATA) {
        *out_enabled = false;
        close(fd);
        return 0;
    }

    /* Fallback to FS_IOC_GETFLAGS if FS_IOC_MEASURE_VERITY is unsupported */
    int flags = 0;
    if (ioctl(fd, FS_IOC_GETFLAGS, &flags) == 0) {
        *out_enabled = ((flags & FS_VERITY_FL) != 0);
        close(fd);
        return 0;
    }

    if (errno == EOPNOTSUPP || errno == ENOTTY || errno == EINVAL) {
        *out_enabled = false;
        close(fd);
        return 0;
    }

    int err = errno;
    close(fd);
    return -err;
}

/* =========================================================================
 * Built-in Self-Test
 * ========================================================================= */

static int tx_read_small_file(const char *path, char *out, size_t cap) {
    int fd = open(path, O_RDONLY | O_NOFOLLOW | O_CLOEXEC);
    if (fd < 0) {
        return -errno;
    }
    ssize_t n = read(fd, out, cap - 1U);
    close(fd);
    if (n < 0) {
        return -errno;
    }
    out[n] = '\0';
    return (int)n;
}

int kira_txpkg_selftest(void) {
    /* 1. Verify FIPS 180-4 SHA-256 test vector ("abc") */
    char digest[65];
    tx_sha256_buf_hex("abc", 3U, digest);
    if (strcmp(digest, "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad") != 0) {
        return -1;
    }

    char tmpl[] = "/tmp/kira_txpkg_st_XXXXXX";
    char *root = mkdtemp(tmpl);
    if (root == NULL) {
        return -2;
    }

    kira_txpkg_store_t st;
    int rc = kira_txpkg_init(&st, root);
    if (rc != 0) {
        goto fail;
    }

    char h1[65], h2[65], h3[65], h1_dup[65];
    if (kira_txpkg_cas_put(&st, "payload-v1", 10U, h1) != 0 ||
        kira_txpkg_cas_put(&st, "payload-v1", 10U, h1_dup) != 0 ||
        strcmp(h1, h1_dup) != 0 || st.cas_objects != 1U) {
        rc = -3;
        goto fail;
    }
    if (kira_txpkg_cas_put(&st, "payload-v2", 10U, h2) != 0 ||
        kira_txpkg_cas_put(&st, "orphan-blob", 11U, h3) != 0 ||
        st.cas_objects != 3U) {
        rc = -4;
        goto fail;
    }

    /* Path traversal and invalid inputs must be rejected */
    if (kira_txpkg_stage_gen(&st, 1U, "../escape", h1) == 0 ||
        kira_txpkg_stage_gen(&st, 1U, "/etc/passwd", h1) == 0 ||
        kira_txpkg_stage_gen(&st, 1U, "bin/../bad", h1) == 0) {
        rc = -5;
        goto fail;
    }

    /* Stage & commit gen 1 */
    if (kira_txpkg_stage_gen(&st, 1U, "bin/app", h1) != 0 ||
        kira_txpkg_commit_swap(&st, 1U) != 0 ||
        st.current_gen != 1U || st.previous_gen != 0U) {
        rc = -6;
        goto fail;
    }

    /* Stage & commit gen 2 */
    if (kira_txpkg_stage_gen(&st, 2U, "bin/app", h2) != 0 ||
        kira_txpkg_commit_swap(&st, 2U) != 0 ||
        st.current_gen != 2U || st.previous_gen != 1U) {
        rc = -7;
        goto fail;
    }

    char path_buf[320];
    char read_buf[32];
    snprintf(path_buf, sizeof(path_buf), "%s/current/bin/app", root);
    if (tx_read_small_file(path_buf, read_buf, sizeof(read_buf)) < 0 ||
        strcmp(read_buf, "payload-v2") != 0) {
        rc = -8;
        goto fail;
    }

    /* Rollback to gen 1 */
    if (kira_txpkg_rollback(&st) != 0 ||
        st.current_gen != 1U || st.previous_gen != 2U) {
        rc = -9;
        goto fail;
    }
    if (tx_read_small_file(path_buf, read_buf, sizeof(read_buf)) < 0 ||
        strcmp(read_buf, "payload-v1") != 0) {
        rc = -10;
        goto fail;
    }

    /* GC sweep must remove only orphan-blob */
    uint32_t removed = 0U;
    if (kira_txpkg_gc_sweep(&st, &removed) != 0 ||
        removed != 1U || st.cas_objects != 2U || st.gc_reclaimed != 1U) {
        rc = -11;
        goto fail;
    }

    /* Probe fs-verity on active file */
    bool verity_on = true;
    if (kira_txpkg_probe_fsverity(path_buf, &verity_on) != 0 || verity_on) {
        rc = -12;
        goto fail;
    }

    rc = 0;

fail:
    {
        int tmp_fd = open("/tmp", TXPKG_DIR_FLAGS);
        if (tmp_fd >= 0) {
            const char *base = strrchr(root, '/');
            if (base != NULL) {
                (void)tx_rm_rf_at(tmp_fd, base + 1);
            }
            close(tmp_fd);
        }
    }
    return rc;
}

/* =========================================================================
 * K5a KiraTrainGuard Journal, Castagnoli CRC32C, Denylist & Epoch Floor
 * ========================================================================= */

#define TXPKG_TRAIN_DENYLIST_CAP 16U
#define TXPKG_TRAIN_PATH_MAX     4096U

uint32_t kira_txpkg_crc32c(const void *data, size_t len) {
    if (data == NULL || len == 0U) {
        return 0U;
    }
    const uint8_t *p = (const uint8_t *)data;
    uint32_t crc = 0xFFFFFFFFU;
    for (size_t i = 0U; i < len; i++) {
        crc ^= (uint32_t)p[i];
        for (unsigned int bit = 0U; bit < 8U; bit++) {
            uint32_t mask = (uint32_t)(-(int32_t)(crc & 1U));
            crc = (crc >> 1U) ^ (0x82F63B78U & mask);
        }
    }
    return ~crc;
}

static void tx_fsync_parent_dir(const char *path) {
    const char *slash = strrchr(path, '/');
    char dir_buf[TXPKG_TRAIN_PATH_MAX];
    const char *dir_path = ".";

    if (slash != NULL) {
        size_t dlen = (size_t)(slash - path);
        if (dlen == 0U) {
            dir_path = "/";
        } else if (dlen < sizeof(dir_buf)) {
            memcpy(dir_buf, path, dlen);
            dir_buf[dlen] = '\0';
            dir_path = dir_buf;
        } else {
            return;
        }
    }

    int dfd = open(dir_path, TXPKG_DIR_FLAGS);
    if (dfd >= 0) {
        (void)fsync(dfd);
        close(dfd);
    }
}

int kira_txpkg_train_save(const char *path, kira_train_state_t *st) {
    if (path == NULL || path[0] == '\0' || st == NULL) {
        return -EINVAL;
    }

    size_t plen = strlen(path);
    if (plen + 5U > TXPKG_TRAIN_PATH_MAX) {
        return -ENAMETOOLONG;
    }

    char tmp_path[TXPKG_TRAIN_PATH_MAX];
    memcpy(tmp_path, path, plen);
    memcpy(tmp_path + plen, ".tmp", 5U);

    st->magic = KIRA_TRAIN_STATE_MAGIC;
    st->crc32c = kira_txpkg_crc32c(st, offsetof(kira_train_state_t, crc32c));

    int fd = open(tmp_path, O_CREAT | O_WRONLY | O_TRUNC | O_NOFOLLOW | O_CLOEXEC, 0600);
    if (fd < 0) {
        return -errno;
    }

    int rc = tx_write_all(fd, st, sizeof(*st));
    if (rc == 0 && fsync(fd) < 0) {
        rc = -errno;
    }
    if (close(fd) < 0 && rc == 0) {
        rc = -errno;
    }
    if (rc < 0) {
        (void)unlink(tmp_path);
        return rc;
    }

    if (rename(tmp_path, path) < 0) {
        int err = errno;
        (void)unlink(tmp_path);
        return -err;
    }

    tx_fsync_parent_dir(path);
    return 0;
}

int kira_txpkg_train_load(const char *path, kira_train_state_t *out) {
    if (path == NULL || path[0] == '\0' || out == NULL) {
        return -EINVAL;
    }

    int fd = open(path, O_RDONLY | O_NOFOLLOW | O_CLOEXEC);
    if (fd < 0) {
        return -errno;
    }

    struct stat fst;
    if (fstat(fd, &fst) < 0) {
        int err = errno;
        close(fd);
        return -err;
    }
    if (!S_ISREG(fst.st_mode)) {
        close(fd);
        return -EINVAL;
    }
    if (fst.st_size != (off_t)sizeof(kira_train_state_t)) {
        close(fd);
        return -EBADMSG;
    }

    kira_train_state_t tmp;
    uint8_t *dst = (uint8_t *)&tmp;
    size_t got = 0U;
    while (got < sizeof(tmp)) {
        ssize_t n = read(fd, dst + got, sizeof(tmp) - got);
        if (n < 0) {
            if (errno == EINTR) {
                continue;
            }
            int err = errno;
            close(fd);
            return -err;
        }
        if (n == 0) {
            close(fd);
            return -EBADMSG;
        }
        got += (size_t)n;
    }
    close(fd);

    if (tmp.magic != KIRA_TRAIN_STATE_MAGIC) {
        return -EBADMSG;
    }

    uint32_t expected_crc = kira_txpkg_crc32c(&tmp, offsetof(kira_train_state_t, crc32c));
    if (expected_crc != tmp.crc32c) {
        return -EBADMSG;
    }

    *out = tmp;
    return 0;
}

bool kira_txpkg_denylist_contains(const kira_train_state_t *st, uint64_t gen_id) {
    if (st == NULL || gen_id == 0U) {
        return false;
    }
    uint32_t limit = (st->denylist_count < TXPKG_TRAIN_DENYLIST_CAP)
                     ? st->denylist_count
                     : TXPKG_TRAIN_DENYLIST_CAP;
    for (uint32_t i = 0U; i < limit; i++) {
        if (st->denylist[i] == gen_id) {
            return true;
        }
    }
    return false;
}

int kira_txpkg_denylist_add(kira_train_state_t *st, uint64_t gen_id) {
    if (st == NULL || gen_id == 0U) {
        return -EINVAL;
    }
    if (kira_txpkg_denylist_contains(st, gen_id)) {
        return 0;
    }
    uint32_t slot = st->denylist_count % TXPKG_TRAIN_DENYLIST_CAP;
    st->denylist[slot] = gen_id;
    if (st->denylist_count == UINT32_MAX) {
        st->denylist_count = TXPKG_TRAIN_DENYLIST_CAP + ((slot + 1U) % TXPKG_TRAIN_DENYLIST_CAP);
    } else {
        st->denylist_count++;
    }
    return 0;
}

int kira_txpkg_check_epoch_floor(const kira_train_state_t *st,
                                 uint64_t candidate_epoch,
                                 uint64_t candidate_gen) {
    if (st == NULL) {
        return -EINVAL;
    }
    if (candidate_epoch < st->security_epoch_floor) {
        return -EACCES;
    }
    if (kira_txpkg_denylist_contains(st, candidate_gen)) {
        return -EACCES;
    }
    return 0;
}
