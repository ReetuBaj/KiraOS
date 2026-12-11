#ifndef KIRA_IOURING_H
#define KIRA_IOURING_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Maximum supported ring capacity (power of two). */
#define KIRA_IOURING_MIN_ENTRIES 2U
#define KIRA_IOURING_MAX_ENTRIES 65536U

/* Setup flags for kira_iouring_init_flags() (RFC-W20-T1-A). */
#define KIRA_IOURING_SETUP_SINGLE_ISSUER (1U << 0) /* Restrict submissions to creator TID */
#define KIRA_IOURING_SETUP_DEFER_TASKRUN (1U << 1) /* Run completions strictly on issuer submit */
#define KIRA_IOURING_SETUP_SQPOLL        (1U << 2) /* Kernel SQPOLL thread; rejected (-EPERM) by default */

/* Submission Queue Entry (SQE) flags. */
#define KIRA_IOURING_SQE_FLAG_NONE    0U
#define KIRA_IOURING_SQE_FLAG_IO_LINK (1U << 0) /* Cancel subsequent linked SQEs on error */

/* Operation-specific flags. */
#define KIRA_IOURING_FSYNC_DATASYNC   (1U << 0) /* Use fdatasync() instead of fsync() */

/* Completion Queue Entry (CQE) flags. */
#define KIRA_IOURING_CQE_FLAG_NONE    0U

/* Supported asynchronous I/O opcodes. */
typedef enum kira_iouring_op {
    KIRA_IOURING_OP_NOP   = 0,
    KIRA_IOURING_OP_READ  = 1,
    KIRA_IOURING_OP_WRITE = 2,
    KIRA_IOURING_OP_FSYNC = 3
} kira_iouring_op_t;

/* Bitmask helper for kira_iouring_restrictions_t.allowed_ops_mask. */
#define KIRA_IOURING_OP_BIT(op) (1U << (uint32_t)(op))

/* One-way opcode and SQE flag allowlist (RFC-W20-T1-A). */
typedef struct kira_iouring_restrictions {
    uint32_t allowed_ops_mask;
    uint8_t  allowed_sqe_flags;
    bool     sealed;
} kira_iouring_restrictions_t;

/* Submission Queue Entry (SQE). */
typedef struct kira_iouring_sqe {
    uint8_t  opcode;
    uint8_t  flags;
    uint16_t op_flags;
    int32_t  fd;
    uint64_t offset;
    union {
        void       *read_buf;
        const void *write_buf;
    } buf;
    uint32_t len;
    uint32_t reserved;
    uint64_t user_data;
    uint64_t intent_epoch;
} kira_iouring_sqe_t;

/* Completion Queue Entry (CQE). */
typedef struct kira_iouring_cqe {
    uint64_t user_data;
    int32_t  res;   /* >= 0 byte count or 0 on success; negative -errno on error */
    uint32_t flags;
} kira_iouring_cqe_t;

/* Power-of-two Submission Queue ring buffer. */
typedef struct kira_iouring_sq {
    kira_iouring_sqe_t *ring;
    uint32_t            entries;
    uint32_t            mask;
    uint32_t            head;
    uint32_t            tail;
} kira_iouring_sq_t;

/* Power-of-two Completion Queue ring buffer. */
typedef struct kira_iouring_cq {
    kira_iouring_cqe_t *ring;
    uint32_t            entries;
    uint32_t            mask;
    uint32_t            head;
    uint32_t            tail;
} kira_iouring_cq_t;

/* Runtime telemetry counters. */
typedef struct kira_iouring_stats {
    uint64_t submitted;
    uint64_t completed;
    uint64_t errors;
    uint64_t cq_overflow;
    uint64_t bytes_read;
    uint64_t bytes_written;
} kira_iouring_stats_t;

/* Main KiraOS io_uring instance. */
typedef struct kira_iouring {
    kira_iouring_sq_t           sq;
    kira_iouring_cq_t           cq;
    kira_iouring_stats_t        stats;
    bool                        initialized;
    bool                        link_cancel_active;
    uint32_t                    setup_flags;
    uint64_t                    owner_tid;
    kira_iouring_restrictions_t restrictions;
    uint64_t                    revoked_before_epoch;
} kira_iouring_t;

/*
 * Initialize an io_uring instance with identical power-of-two SQ and CQ sizes.
 * Returns 0 on success, or negative -errno (-EINVAL, -ENOMEM).
 */
int kira_iouring_init(kira_iouring_t *ring, uint32_t entries);

/*
 * Initialize an io_uring instance with independent power-of-two SQ and CQ sizes.
 * Returns 0 on success, or negative -errno (-EINVAL, -ENOMEM).
 */
int kira_iouring_init_ex(kira_iouring_t *ring, uint32_t sq_entries, uint32_t cq_entries);

/*
 * Initialize an io_uring instance with independent power-of-two SQ/CQ sizes and setup flags.
 * Rejects KIRA_IOURING_SETUP_SQPOLL with -EPERM by default.
 * Returns 0 on success, or negative -errno (-EINVAL, -EPERM, -ENOMEM).
 */
int kira_iouring_init_flags(kira_iouring_t *ring, uint32_t sq, uint32_t cq, uint32_t flags);

/*
 * Register a one-way opcode and SQE flag allowlist on an initialized ring.
 * Once sealed, subsequent calls return -EEXIST.
 * Disallowed ops/flags fail in kira_iouring_submit() with an -EACCES CQE.
 * Returns 0 on success, -EEXIST if already sealed (or wrong thread under SINGLE_ISSUER),
 * or -EINVAL on invalid arguments.
 */
int kira_iouring_register_restrictions(kira_iouring_t *ring,
                                       const kira_iouring_restrictions_t *r);

/* Release ring memory and reset state. Safe to call on zeroed or destroyed rings. */
void kira_iouring_destroy(kira_iouring_t *ring);

/* Ring occupancy and free-space inspection helpers. */
uint32_t kira_iouring_sq_ready(const kira_iouring_t *ring);
uint32_t kira_iouring_sq_space_left(const kira_iouring_t *ring);
uint32_t kira_iouring_cq_ready(const kira_iouring_t *ring);
uint32_t kira_iouring_cq_space_left(const kira_iouring_t *ring);

/*
 * Acquire the next available SQE slot in the submission ring and advance sq.tail.
 * Returns NULL if ring is invalid/uninitialized or the SQ is full.
 */
kira_iouring_sqe_t *kira_iouring_get_sqe(kira_iouring_t *ring);

/*
 * Enqueue operations directly into the Submission Queue.
 * Returns 0 on success, -EAGAIN if SQ is full, or -EINVAL on invalid arguments.
 */
int kira_iouring_prep_nop(kira_iouring_t *ring, uint64_t user_data);

int kira_iouring_prep_read(kira_iouring_t *ring,
                           int fd,
                           void *buf,
                           uint32_t len,
                           uint64_t offset,
                           uint64_t user_data);

int kira_iouring_prep_write(kira_iouring_t *ring,
                            int fd,
                            const void *buf,
                            uint32_t len,
                            uint64_t offset,
                            uint64_t user_data);

int kira_iouring_prep_fsync(kira_iouring_t *ring,
                            int fd,
                            uint16_t fsync_flags,
                            uint64_t user_data);

/*
 * Execute all pending SQEs in batch order using real POSIX pread/pwrite/fsync/fdatasync
 * and post exact CQEs (res + user_data) into the Completion Queue.
 * Returns the number of submitted & completed SQEs (>= 0), -EAGAIN if CQ is already full
 * while SQEs are pending, -EEXIST if called from a non-owner thread on a SINGLE_ISSUER ring,
 * or -EINVAL if ring is invalid.
 */
int kira_iouring_submit(kira_iouring_t *ring);

/*
 * Epoch-bound submission (RFC-W21-T1-B / N2 ISRCC).
 * Rejects submissions with intent_epoch <= ring->revoked_before_epoch with -ESHUTDOWN.
 * Stamps untagged (intent_epoch == 0) pending SQEs with intent_epoch before submission.
 * Returns the number of submitted & completed SQEs (>= 0), or negative -errno
 * (-EINVAL, -EEXIST, -ESHUTDOWN, -EAGAIN).
 */
int kira_iouring_submit_epoch(kira_iouring_t *ring, uint64_t intent_epoch);

/*
 * Atomic epoch revocation and cancellation (RFC-W21-T1-B / N2 ISRCC).
 * Monotonically advances ring->revoked_before_epoch to max_epoch, cancels all pending
 * SQEs with sqe.intent_epoch <= ring->revoked_before_epoch by emitting -ECANCELED CQEs,
 * and leaves newer-epoch SQEs intact in FIFO order.
 * Returns the number of pending SQEs canceled.
 */
size_t kira_iouring_cancel_epoch(kira_iouring_t *ring, uint64_t max_epoch);

/*
 * Pop a single CQE from the Completion Queue head.
 * Returns 0 on success, -EAGAIN if CQ is empty, or -EINVAL on invalid arguments.
 */
int kira_iouring_pop_cqe(kira_iouring_t *ring, kira_iouring_cqe_t *out_cqe);

/*
 * Peek at the next CQE without advancing cq.head.
 * Returns 0 on success, -EAGAIN if CQ is empty, or -EINVAL on invalid arguments.
 */
int kira_iouring_peek_cqe(const kira_iouring_t *ring, kira_iouring_cqe_t *out_cqe);

/*
 * Pop up to max_count CQEs from the Completion Queue.
 * Returns the number of CQEs popped (>= 0), or -EINVAL on invalid arguments.
 */
int kira_iouring_pop_cqe_batch(kira_iouring_t *ring,
                               kira_iouring_cqe_t *out_cqes,
                               uint32_t max_count);

/* Copy runtime statistics snapshot. Returns 0 on success or -EINVAL. */
int kira_iouring_get_stats(const kira_iouring_t *ring, kira_iouring_stats_t *out_stats);

#ifdef __cplusplus
}
#endif

#endif /* KIRA_IOURING_H */
