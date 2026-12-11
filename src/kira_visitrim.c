#define _GNU_SOURCE
#include "kira_visitrim.h"

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/syscall.h>
#include <sys/uio.h>
#include <unistd.h>

#ifndef MADV_COLD
#define MADV_COLD 20
#endif
#ifndef MADV_PAGEOUT
#define MADV_PAGEOUT 21
#endif
#ifndef __NR_process_madvise
#define __NR_process_madvise 440
#endif

int kira_vis_shm_create_sealed(const char *name, size_t size_4k, int *out_fd, void **out_map) {
    if (!name || !*name || size_4k == 0U || (size_4k & 4095U) != 0U || !out_fd || !out_map)
        return -EINVAL;
    int fd = memfd_create(name, MFD_CLOEXEC | MFD_ALLOW_SEALING);
    if (fd < 0) return -errno;
    if (ftruncate(fd, (off_t)size_4k) < 0 ||
        fcntl(fd, F_ADD_SEALS, F_SEAL_SHRINK | F_SEAL_GROW) < 0) {
        int err = errno;
        close(fd);
        return -err;
    }
    void *map = mmap(NULL, size_4k, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (map == MAP_FAILED) {
        int err = errno;
        close(fd);
        return -err;
    }
    *out_fd = fd;
    *out_map = map;
    return 0;
}

int kira_vis_read_vis_snapshot(const kira_vis_ledger_page_t *pg, kira_vis_slot_t *out,
                               size_t cap, size_t *out_n) {
    if (!pg || !out || !out_n) return -EINVAL;
    for (uint32_t i = 0; i < KIRA_VIS_SEQLOCK_RETRIES; i++) {
        uint32_t s1 = atomic_load_explicit(&pg->seq, memory_order_acquire);
        if ((s1 & 1U) != 0U) continue;
        if (pg->magic != KIRA_VIS_SHM_MAGIC) return -EINVAL;
        uint32_t n = pg->slot_count;
        if (n > KIRA_VIS_MAX_SLOTS) n = KIRA_VIS_MAX_SLOTS;
        if ((size_t)n > cap) n = (uint32_t)cap;
        if (n > 0U) memcpy(out, pg->slots, (size_t)n * sizeof(kira_vis_slot_t));
        atomic_thread_fence(memory_order_acquire);
        if (atomic_load_explicit(&pg->seq, memory_order_acquire) == s1) {
            *out_n = (size_t)n;
            return 0;
        }
    }
    *out_n = 0U;
    return -EAGAIN;
}

int kira_vis_read_ai_phase(const kira_ai_phase_page_t *pg, kira_ai_phase_page_t *out) {
    if (!pg || !out) return -EINVAL;
    for (uint32_t i = 0; i < KIRA_VIS_SEQLOCK_RETRIES; i++) {
        uint32_t s1 = atomic_load_explicit(&pg->seq, memory_order_acquire);
        if ((s1 & 1U) != 0U) continue;
        if (pg->magic != KIRA_VIS_SHM_MAGIC) return -EINVAL;
        kira_ai_phase_page_t tmp;
        tmp.magic = pg->magic;
        atomic_init(&tmp.seq, s1);
        tmp.phase = pg->phase;
        tmp.gguf_pid = pg->gguf_pid;
        tmp.hot_va_start = pg->hot_va_start;
        tmp.hot_va_end = pg->hot_va_end;
        tmp.active_rss_kib = pg->active_rss_kib;
        tmp.updated_ms = pg->updated_ms;
        atomic_thread_fence(memory_order_acquire);
        if (atomic_load_explicit(&pg->seq, memory_order_acquire) == s1) {
            memcpy(out, &tmp, sizeof(tmp));
            return 0;
        }
    }
    return -EAGAIN;
}

int kira_vis_read_proc_starttime(pid_t pid, uint64_t *out_starttime) {
    if (pid <= 0 || !out_starttime) return -EINVAL;
    char path[64], buf[1024];
    snprintf(path, sizeof(path), "/proc/%d/stat", (int)pid);
    int fd = open(path, O_RDONLY | O_CLOEXEC);
    if (fd < 0) return -errno;
    ssize_t n = read(fd, buf, sizeof(buf) - 1U);
    int rerr = errno;
    close(fd);
    if (n <= 0) return n < 0 ? -rerr : -EIO;
    buf[n] = '\0';
    const char *p = strrchr(buf, ')');
    if (!p || p[1] != ' ') return -EINVAL;
    p += 2;
    for (int field = 3; field < 22; field++) {
        while (*p && *p != ' ') p++;
        if (*p != ' ') return -EINVAL;
        p++;
    }
    char *end = NULL;
    errno = 0;
    unsigned long long val = strtoull(p, &end, 10);
    if (errno != 0 || end == p || (*end != ' ' && *end != '\n' && *end != '\0'))
        return -EINVAL;
    *out_starttime = (uint64_t)val;
    return 0;
}

static size_t collect_anon_iovs(pid_t pid, struct iovec *iovs, size_t cap) {
    char path[64], rbuf[4096], line[256];
    snprintf(path, sizeof(path), "/proc/%d/maps", (int)pid);
    int fd = open(path, O_RDONLY | O_CLOEXEC);
    if (fd < 0) return 0U;
    size_t cnt = 0U, llen = 0U;
    ssize_t nr;
    while (cnt < cap && (nr = read(fd, rbuf, sizeof(rbuf))) > 0) {
        for (ssize_t i = 0; i < nr && cnt < cap; i++) {
            char c = rbuf[i];
            if (c != '\n') {
                if (llen + 1U < sizeof(line)) line[llen++] = c;
                continue;
            }
            line[llen] = '\0';
            llen = 0U;
            char *e1 = NULL, *e2 = NULL;
            unsigned long long s = strtoull(line, &e1, 16);
            if (!e1 || *e1 != '-') continue;
            unsigned long long e = strtoull(e1 + 1, &e2, 16);
            if (!e2 || *e2 != ' ' || e <= s) continue;
            const char *perm = e2 + 1;
            if (strncmp(perm, "rw-p ", 5) != 0) continue;
            const char *path_col = strchr(perm + 5, '/');
            if (path_col || strstr(perm + 5, "[stack") || strstr(perm + 5, "[vdso") ||
                strstr(perm + 5, "[vvar") || strstr(perm + 5, "[vsyscall"))
                continue;
            iovs[cnt].iov_base = (void *)(uintptr_t)s;
            iovs[cnt].iov_len = (size_t)(e - s);
            cnt++;
        }
    }
    close(fd);
    return cnt;
}

int kira_vis_trim_pid_advise(int pidfd, pid_t pid, uint64_t expected_starttime,
                             uint64_t now_ms, const kira_vis_slot_t *slot,
                             kira_ai_phase_t ai_phase, uint64_t *out_bytes_advised) {
    if (!slot || pid <= 0) return -EINVAL;
    if (out_bytes_advised) *out_bytes_advised = 0U;
    if (slot->vis_state == KIRA_VIS_FOCUSED) return 0;
    if (slot->last_refault_ms != 0U &&
        (now_ms < slot->last_refault_ms ||
         (now_ms - slot->last_refault_ms) < KIRA_VIS_REFAULT_HYST_MS))
        return 0;
    if (slot->last_trim_ms != 0U &&
        (now_ms < slot->last_trim_ms ||
         (now_ms - slot->last_trim_ms) < KIRA_VIS_MAPS_MIN_INT_MS))
        return 0;
    uint64_t actual_st = 0U;
    if (kira_vis_read_proc_starttime(pid, &actual_st) != 0 || actual_st != expected_starttime)
        return -ESRCH;
    int advice = (slot->vis_state == KIRA_VIS_MINIMIZED || ai_phase == KIRA_AI_PHASE_PREFILL)
                     ? MADV_PAGEOUT : MADV_COLD;
    if (pidfd < 0) return 0;
    struct iovec iovs[32];
    size_t iov_cnt = collect_anon_iovs(pid, iovs, 32U);
    if (iov_cnt == 0U) return 0;
    ssize_t r = syscall(__NR_process_madvise, pidfd, iovs, iov_cnt, advice, 0U);
    if (r < 0) {
        int err = errno;
        if (err == ENOSYS || err == EPERM || err == EACCES || err == EINVAL) return 0;
        return -err;
    }
    if (out_bytes_advised) *out_bytes_advised = (uint64_t)r;
    return 0;
}

int kira_visitrim_selftest(void) {
    int fd = -1;
    void *map = NULL;
    if (kira_vis_shm_create_sealed("kira_vis_st", 4096U, &fd, &map) != 0) return -1;
    if (ftruncate(fd, 8192) == 0) { munmap(map, 4096U); close(fd); return -2; }
    kira_vis_ledger_page_t *pg = (kira_vis_ledger_page_t *)map;
    uint64_t st = 0U;
    pid_t me = getpid();
    if (kira_vis_read_proc_starttime(me, &st) != 0 || st == 0U) {
        munmap(map, 4096U); close(fd); return -3;
    }
    pg->magic = KIRA_VIS_SHM_MAGIC;
    pg->slot_count = 1U;
    pg->slots[0] = (kira_vis_slot_t){
        .pid = (int32_t)me, .vis_state = KIRA_VIS_BG, .starttime_ticks = st,
        .last_trim_ms = 1000U, .last_refault_ms = 1000U, .trimmed_bytes = 0U
    };
    atomic_store_explicit(&pg->seq, 2U, memory_order_release);
    kira_vis_slot_t snap[4];
    size_t n = 0U;
    if (kira_vis_read_vis_snapshot(pg, snap, 4U, &n) != 0 || n != 1U || snap[0].pid != (int32_t)me) {
        munmap(map, 4096U); close(fd); return -4;
    }
    atomic_store_explicit(&pg->seq, 3U, memory_order_release);
    if (kira_vis_read_vis_snapshot(pg, snap, 4U, &n) != -EAGAIN) {
        munmap(map, 4096U); close(fd); return -5;
    }
    munmap(map, 4096U);
    close(fd);
    kira_ai_phase_page_t aip = { .magic = KIRA_VIS_SHM_MAGIC, .phase = KIRA_AI_PHASE_PREFILL };
    atomic_init(&aip.seq, 4U);
    kira_ai_phase_page_t aout;
    if (kira_vis_read_ai_phase(&aip, &aout) != 0 || aout.phase != KIRA_AI_PHASE_PREFILL) return -6;
    uint64_t adv = 99U;
    kira_vis_slot_t foc = snap[0];
    foc.vis_state = KIRA_VIS_FOCUSED;
    if (kira_vis_trim_pid_advise(-1, me, st, 5000U, &foc, KIRA_AI_PHASE_IDLE, &adv) != 0 || adv != 0U)
        return -7;
    if (kira_vis_trim_pid_advise(-1, me, st, 2500U, &snap[0], KIRA_AI_PHASE_IDLE, &adv) != 0)
        return -8;
    if (kira_vis_trim_pid_advise(-1, me, st + 1U, 5000U, &snap[0], KIRA_AI_PHASE_IDLE, &adv) != -ESRCH)
        return -9;
    if (kira_vis_trim_pid_advise(-1, me, st, 5000U, &snap[0], KIRA_AI_PHASE_PREFILL, &adv) != 0)
        return -10;
    return 0;
}
