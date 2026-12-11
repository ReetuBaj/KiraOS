#define _GNU_SOURCE

#include "kira_iouring.h"

#include <errno.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#if defined(__linux__)
#include <sys/syscall.h>
#endif

static bool kira_iouring_is_pow2(uint32_t n) {
    return (n >= KIRA_IOURING_MIN_ENTRIES) &&
           (n <= KIRA_IOURING_MAX_ENTRIES) &&
           ((n & (n - 1U)) == 0U);
}

static uint64_t kira_iouring_current_tid(void) {
#if defined(__linux__) && defined(SYS_gettid)
    long tid = syscall(SYS_gettid);
    if (tid > 0) {
        return (uint64_t)tid;
    }
#endif
    return (uint64_t)getpid();
}

int kira_iouring_init_flags(kira_iouring_t *ring, uint32_t sq, uint32_t cq, uint32_t flags) {
    if (ring == NULL) {
        return -EINVAL;
    }

    const uint32_t known_flags = KIRA_IOURING_SETUP_SINGLE_ISSUER |
                                 KIRA_IOURING_SETUP_DEFER_TASKRUN |
                                 KIRA_IOURING_SETUP_SQPOLL;
    if ((flags & ~known_flags) != 0U) {
        return -EINVAL;
    }
    if ((flags & KIRA_IOURING_SETUP_SQPOLL) != 0U) {
        return -EPERM;
    }
    if (!kira_iouring_is_pow2(sq) || !kira_iouring_is_pow2(cq)) {
        return -EINVAL;
    }

    memset(ring, 0, sizeof(*ring));

    kira_iouring_sqe_t *sq_buf =
        (kira_iouring_sqe_t *)calloc((size_t)sq, sizeof(kira_iouring_sqe_t));
    if (sq_buf == NULL) {
        return -ENOMEM;
    }

    kira_iouring_cqe_t *cq_buf =
        (kira_iouring_cqe_t *)calloc((size_t)cq, sizeof(kira_iouring_cqe_t));
    if (cq_buf == NULL) {
        free(sq_buf);
        return -ENOMEM;
    }

    ring->sq.ring    = sq_buf;
    ring->sq.entries = sq;
    ring->sq.mask    = sq - 1U;
    ring->sq.head    = 0U;
    ring->sq.tail    = 0U;

    ring->cq.ring    = cq_buf;
    ring->cq.entries = cq;
    ring->cq.mask    = cq - 1U;
    ring->cq.head    = 0U;
    ring->cq.tail    = 0U;

    ring->link_cancel_active   = false;
    ring->setup_flags          = flags;
    ring->owner_tid            = kira_iouring_current_tid();
    ring->restrictions.sealed  = false;
    ring->revoked_before_epoch = 0ULL;
    ring->initialized          = true;
    return 0;
}

int kira_iouring_init_ex(kira_iouring_t *ring, uint32_t sq_entries, uint32_t cq_entries) {
    return kira_iouring_init_flags(ring, sq_entries, cq_entries, 0U);
}

int kira_iouring_init(kira_iouring_t *ring, uint32_t entries) {
    return kira_iouring_init_ex(ring, entries, entries);
}

int kira_iouring_register_restrictions(kira_iouring_t *ring,
                                       const kira_iouring_restrictions_t *r) {
    if (ring == NULL || !ring->initialized || r == NULL) {
        return -EINVAL;
    }
    if (ring->restrictions.sealed) {
        return -EEXIST;
    }
    if ((ring->setup_flags & KIRA_IOURING_SETUP_SINGLE_ISSUER) != 0U) {
        if (kira_iouring_current_tid() != ring->owner_tid) {
            return -EEXIST;
        }
    }

    ring->restrictions.allowed_ops_mask  = r->allowed_ops_mask;
    ring->restrictions.allowed_sqe_flags = r->allowed_sqe_flags;
    ring->restrictions.sealed            = true;
    return 0;
}

void kira_iouring_destroy(kira_iouring_t *ring) {
    if (ring == NULL) {
        return;
    }
    free(ring->sq.ring);
    free(ring->cq.ring);
    memset(ring, 0, sizeof(*ring));
}

uint32_t kira_iouring_sq_ready(const kira_iouring_t *ring) {
    if (ring == NULL || !ring->initialized) {
        return 0U;
    }
    return (uint32_t)(ring->sq.tail - ring->sq.head);
}

uint32_t kira_iouring_sq_space_left(const kira_iouring_t *ring) {
    if (ring == NULL || !ring->initialized) {
        return 0U;
    }
    uint32_t used = (uint32_t)(ring->sq.tail - ring->sq.head);
    if (used >= ring->sq.entries) {
        return 0U;
    }
    return ring->sq.entries - used;
}

uint32_t kira_iouring_cq_ready(const kira_iouring_t *ring) {
    if (ring == NULL || !ring->initialized) {
        return 0U;
    }
    return (uint32_t)(ring->cq.tail - ring->cq.head);
}

uint32_t kira_iouring_cq_space_left(const kira_iouring_t *ring) {
    if (ring == NULL || !ring->initialized) {
        return 0U;
    }
    uint32_t used = (uint32_t)(ring->cq.tail - ring->cq.head);
    if (used >= ring->cq.entries) {
        return 0U;
    }
    return ring->cq.entries - used;
}

kira_iouring_sqe_t *kira_iouring_get_sqe(kira_iouring_t *ring) {
    if (ring == NULL || !ring->initialized) {
        return NULL;
    }
    if ((uint32_t)(ring->sq.tail - ring->sq.head) >= ring->sq.entries) {
        return NULL;
    }
    uint32_t slot = ring->sq.tail & ring->sq.mask;
    kira_iouring_sqe_t *sqe = &ring->sq.ring[slot];
    memset(sqe, 0, sizeof(*sqe));
    ring->sq.tail++;
    return sqe;
}

int kira_iouring_prep_nop(kira_iouring_t *ring, uint64_t user_data) {
    if (ring == NULL || !ring->initialized) {
        return -EINVAL;
    }
    kira_iouring_sqe_t *sqe = kira_iouring_get_sqe(ring);
    if (sqe == NULL) {
        return -EAGAIN;
    }
    sqe->opcode    = (uint8_t)KIRA_IOURING_OP_NOP;
    sqe->flags     = (uint8_t)KIRA_IOURING_SQE_FLAG_NONE;
    sqe->fd        = -1;
    sqe->user_data = user_data;
    return 0;
}

int kira_iouring_prep_read(kira_iouring_t *ring,
                           int fd,
                           void *buf,
                           uint32_t len,
                           uint64_t offset,
                           uint64_t user_data) {
    if (ring == NULL || !ring->initialized) {
        return -EINVAL;
    }
    if (fd < 0 || (len > 0U && buf == NULL) || len > (uint32_t)INT32_MAX) {
        return -EINVAL;
    }
    kira_iouring_sqe_t *sqe = kira_iouring_get_sqe(ring);
    if (sqe == NULL) {
        return -EAGAIN;
    }
    sqe->opcode       = (uint8_t)KIRA_IOURING_OP_READ;
    sqe->flags        = (uint8_t)KIRA_IOURING_SQE_FLAG_NONE;
    sqe->fd           = (int32_t)fd;
    sqe->buf.read_buf = buf;
    sqe->len          = len;
    sqe->offset       = offset;
    sqe->user_data    = user_data;
    return 0;
}

int kira_iouring_prep_write(kira_iouring_t *ring,
                            int fd,
                            const void *buf,
                            uint32_t len,
                            uint64_t offset,
                            uint64_t user_data) {
    if (ring == NULL || !ring->initialized) {
        return -EINVAL;
    }
    if (fd < 0 || (len > 0U && buf == NULL) || len > (uint32_t)INT32_MAX) {
        return -EINVAL;
    }
    kira_iouring_sqe_t *sqe = kira_iouring_get_sqe(ring);
    if (sqe == NULL) {
        return -EAGAIN;
    }
    sqe->opcode        = (uint8_t)KIRA_IOURING_OP_WRITE;
    sqe->flags         = (uint8_t)KIRA_IOURING_SQE_FLAG_NONE;
    sqe->fd            = (int32_t)fd;
    sqe->buf.write_buf = buf;
    sqe->len           = len;
    sqe->offset        = offset;
    sqe->user_data     = user_data;
    return 0;
}

int kira_iouring_prep_fsync(kira_iouring_t *ring,
                            int fd,
                            uint16_t fsync_flags,
                            uint64_t user_data) {
    if (ring == NULL || !ring->initialized) {
        return -EINVAL;
    }
    if (fd < 0) {
        return -EINVAL;
    }
    if ((fsync_flags & (uint16_t)(~KIRA_IOURING_FSYNC_DATASYNC)) != 0U) {
        return -EINVAL;
    }
    kira_iouring_sqe_t *sqe = kira_iouring_get_sqe(ring);
    if (sqe == NULL) {
        return -EAGAIN;
    }
    sqe->opcode    = (uint8_t)KIRA_IOURING_OP_FSYNC;
    sqe->flags     = (uint8_t)KIRA_IOURING_SQE_FLAG_NONE;
    sqe->op_flags  = fsync_flags;
    sqe->fd        = (int32_t)fd;
    sqe->user_data = user_data;
    return 0;
}

static int32_t kira_iouring_exec_sqe(kira_iouring_t *ring, const kira_iouring_sqe_t *sqe) {
    if (ring->restrictions.sealed) {
        if (sqe->opcode >= 32U ||
            (ring->restrictions.allowed_ops_mask & (1U << (uint32_t)sqe->opcode)) == 0U) {
            return -EACCES;
        }
        if ((sqe->flags & (uint8_t)(~ring->restrictions.allowed_sqe_flags)) != 0U) {
            return -EACCES;
        }
    }

    switch ((kira_iouring_op_t)sqe->opcode) {
        case KIRA_IOURING_OP_NOP:
            return 0;

        case KIRA_IOURING_OP_READ: {
            if (sqe->fd < 0 || (sqe->len > 0U && sqe->buf.read_buf == NULL) ||
                sqe->len > (uint32_t)INT32_MAX) {
                return -EINVAL;
            }
            ssize_t n;
            do {
                n = pread((int)sqe->fd, sqe->buf.read_buf, (size_t)sqe->len, (off_t)sqe->offset);
            } while (n < 0 && errno == EINTR);
            if (n < 0) {
                return -errno;
            }
            ring->stats.bytes_read += (uint64_t)n;
            return (int32_t)n;
        }

        case KIRA_IOURING_OP_WRITE: {
            if (sqe->fd < 0 || (sqe->len > 0U && sqe->buf.write_buf == NULL) ||
                sqe->len > (uint32_t)INT32_MAX) {
                return -EINVAL;
            }
            ssize_t n;
            do {
                n = pwrite((int)sqe->fd, sqe->buf.write_buf, (size_t)sqe->len, (off_t)sqe->offset);
            } while (n < 0 && errno == EINTR);
            if (n < 0) {
                return -errno;
            }
            ring->stats.bytes_written += (uint64_t)n;
            return (int32_t)n;
        }

        case KIRA_IOURING_OP_FSYNC: {
            if (sqe->fd < 0) {
                return -EINVAL;
            }
            int rc;
            do {
                if ((sqe->op_flags & KIRA_IOURING_FSYNC_DATASYNC) != 0U) {
                    rc = fdatasync((int)sqe->fd);
                } else {
                    rc = fsync((int)sqe->fd);
                }
            } while (rc < 0 && errno == EINTR);
            if (rc < 0) {
                return -errno;
            }
            return 0;
        }

        default:
            return -EINVAL;
    }
}

int kira_iouring_submit(kira_iouring_t *ring) {
    if (ring == NULL || !ring->initialized) {
        return -EINVAL;
    }

    if ((ring->setup_flags & KIRA_IOURING_SETUP_SINGLE_ISSUER) != 0U) {
        if (kira_iouring_current_tid() != ring->owner_tid) {
            return -EEXIST;
        }
    }

    uint32_t pending = (uint32_t)(ring->sq.tail - ring->sq.head);
    if (pending == 0U) {
        return 0;
    }

    if ((uint32_t)(ring->cq.tail - ring->cq.head) >= ring->cq.entries) {
        ring->stats.cq_overflow++;
        return -EAGAIN;
    }

    int submitted = 0;

    while (ring->sq.head != ring->sq.tail) {
        if ((uint32_t)(ring->cq.tail - ring->cq.head) >= ring->cq.entries) {
            ring->stats.cq_overflow++;
            break;
        }

        uint32_t sq_slot = ring->sq.head & ring->sq.mask;
        kira_iouring_sqe_t sqe = ring->sq.ring[sq_slot];
        ring->sq.head++;

        int32_t res;
        if (ring->link_cancel_active) {
            res = -ECANCELED;
        } else if (ring->revoked_before_epoch > 0ULL &&
                   sqe.intent_epoch <= ring->revoked_before_epoch) {
            res = -ECANCELED;
        } else {
            res = kira_iouring_exec_sqe(ring, &sqe);
        }

        bool is_linked = (sqe.flags & KIRA_IOURING_SQE_FLAG_IO_LINK) != 0U;
        if (is_linked && res < 0) {
            ring->link_cancel_active = true;
        } else if (!is_linked) {
            ring->link_cancel_active = false;
        }

        uint32_t cq_slot = ring->cq.tail & ring->cq.mask;
        kira_iouring_cqe_t *cqe = &ring->cq.ring[cq_slot];
        cqe->user_data = sqe.user_data;
        cqe->res       = res;
        cqe->flags     = KIRA_IOURING_CQE_FLAG_NONE;
        ring->cq.tail++;

        ring->stats.submitted++;
        ring->stats.completed++;
        if (res < 0) {
            ring->stats.errors++;
        }
        submitted++;
    }

    return submitted;
}

int kira_iouring_submit_epoch(kira_iouring_t *ring, uint64_t intent_epoch) {
    if (ring == NULL || !ring->initialized) {
        return -EINVAL;
    }

    if ((ring->setup_flags & KIRA_IOURING_SETUP_SINGLE_ISSUER) != 0U) {
        if (kira_iouring_current_tid() != ring->owner_tid) {
            return -EEXIST;
        }
    }

    if (intent_epoch <= ring->revoked_before_epoch) {
        return -ESHUTDOWN;
    }

    uint32_t pending = (uint32_t)(ring->sq.tail - ring->sq.head);
    for (uint32_t i = 0U; i < pending; i++) {
        uint32_t slot = (ring->sq.head + i) & ring->sq.mask;
        if (ring->sq.ring[slot].intent_epoch == 0ULL) {
            ring->sq.ring[slot].intent_epoch = intent_epoch;
        }
    }

    return kira_iouring_submit(ring);
}

size_t kira_iouring_cancel_epoch(kira_iouring_t *ring, uint64_t max_epoch) {
    if (ring == NULL || !ring->initialized) {
        return 0U;
    }

    if (max_epoch > ring->revoked_before_epoch) {
        ring->revoked_before_epoch = max_epoch;
    }

    uint32_t pending = (uint32_t)(ring->sq.tail - ring->sq.head);
    uint32_t write_idx = ring->sq.head;
    size_t canceled = 0U;

    for (uint32_t i = 0U; i < pending; i++) {
        uint32_t read_idx = ring->sq.head + i;
        kira_iouring_sqe_t sqe = ring->sq.ring[read_idx & ring->sq.mask];

        if (sqe.intent_epoch <= ring->revoked_before_epoch) {
            if ((uint32_t)(ring->cq.tail - ring->cq.head) >= ring->cq.entries) {
                ring->stats.cq_overflow++;
                ring->sq.ring[write_idx & ring->sq.mask] = sqe;
                write_idx++;
            } else {
                uint32_t cq_slot = ring->cq.tail & ring->cq.mask;
                kira_iouring_cqe_t *cqe = &ring->cq.ring[cq_slot];
                cqe->user_data = sqe.user_data;
                cqe->res       = -ECANCELED;
                cqe->flags     = KIRA_IOURING_CQE_FLAG_NONE;
                ring->cq.tail++;

                ring->stats.completed++;
                ring->stats.errors++;
                canceled++;
            }
        } else {
            if (write_idx != read_idx) {
                ring->sq.ring[write_idx & ring->sq.mask] = sqe;
            }
            write_idx++;
        }
    }

    ring->sq.tail = write_idx;
    return canceled;
}

int kira_iouring_pop_cqe(kira_iouring_t *ring, kira_iouring_cqe_t *out_cqe) {
    if (ring == NULL || !ring->initialized || out_cqe == NULL) {
        return -EINVAL;
    }
    if (ring->cq.head == ring->cq.tail) {
        return -EAGAIN;
    }
    uint32_t slot = ring->cq.head & ring->cq.mask;
    *out_cqe = ring->cq.ring[slot];
    ring->cq.head++;
    return 0;
}

int kira_iouring_peek_cqe(const kira_iouring_t *ring, kira_iouring_cqe_t *out_cqe) {
    if (ring == NULL || !ring->initialized || out_cqe == NULL) {
        return -EINVAL;
    }
    if (ring->cq.head == ring->cq.tail) {
        return -EAGAIN;
    }
    uint32_t slot = ring->cq.head & ring->cq.mask;
    *out_cqe = ring->cq.ring[slot];
    return 0;
}

int kira_iouring_pop_cqe_batch(kira_iouring_t *ring,
                               kira_iouring_cqe_t *out_cqes,
                               uint32_t max_count) {
    if (ring == NULL || !ring->initialized || (max_count > 0U && out_cqes == NULL)) {
        return -EINVAL;
    }
    int count = 0;
    while ((uint32_t)count < max_count && ring->cq.head != ring->cq.tail) {
        uint32_t slot = ring->cq.head & ring->cq.mask;
        out_cqes[count] = ring->cq.ring[slot];
        ring->cq.head++;
        count++;
    }
    return count;
}

int kira_iouring_get_stats(const kira_iouring_t *ring, kira_iouring_stats_t *out_stats) {
    if (ring == NULL || !ring->initialized || out_stats == NULL) {
        return -EINVAL;
    }
    *out_stats = ring->stats;
    return 0;
}
