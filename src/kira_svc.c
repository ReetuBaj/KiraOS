/*
 * kira_svc.c — KiraOS v0.6.0 Native Service Supervisor & Watchdog Engine
 *
 * Pure C11 + POSIX implementation using fork(), execv(), waitpid(WNOHANG),
 * kill(), and CLOCK_MONOTONIC. Zero external libraries.
 */
#define _GNU_SOURCE

#include "kira_svc.h"

#include <errno.h>
#include <limits.h>
#include <signal.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

static bool has_control_char(const char *s, size_t len) {
    for (size_t i = 0; i < len; i++) {
        unsigned char c = (unsigned char)s[i];
        if (c < 0x20u || c == 0x7Fu) {
            return true;
        }
    }
    return false;
}

static bool policy_is_valid(kira_svc_restart_policy_t policy) {
    return policy == KIRA_SVC_RESTART_NEVER ||
           policy == KIRA_SVC_RESTART_ON_FAILURE ||
           policy == KIRA_SVC_RESTART_ALWAYS;
}

int kira_svc_validate_name(const char *name) {
    if (!name || name[0] == '\0') {
        return -EINVAL;
    }
    size_t len = 0;
    while (name[len] != '\0') {
        if (len >= KIRA_SVC_NAME_MAX - 1u) {
            return -ENAMETOOLONG;
        }
        unsigned char c = (unsigned char)name[len];
        if (c < 0x20u || c == 0x7Fu || c == '/' || c == '\\') {
            return -EINVAL;
        }
        if (c == '.' && name[len + 1u] == '.') {
            return -EINVAL;
        }
        len++;
    }
    if (len == 1u && name[0] == '.') {
        return -EINVAL;
    }
    return 0;
}

static int copy_str_checked(char *dst, size_t dst_cap, const char *src, bool reject_ctrl) {
    if (!dst || !src || dst_cap == 0) {
        return -EINVAL;
    }
    size_t len = strnlen(src, dst_cap);
    if (len == 0) {
        return -EINVAL;
    }
    if (len >= dst_cap) {
        return -ENAMETOOLONG;
    }
    if (reject_ctrl && has_control_char(src, len)) {
        return -EINVAL;
    }
    memcpy(dst, src, len + 1);
    return 0;
}

static uint64_t saturating_add_u64(uint64_t a, uint64_t b) {
    if (UINT64_MAX - a < b) {
        return UINT64_MAX;
    }
    return a + b;
}

static void sleep_ms_short(uint32_t ms) {
    struct timespec ts;
    ts.tv_sec  = (time_t)(ms / 1000u);
    ts.tv_nsec = (long)((ms % 1000u) * 1000000u);
    while (nanosleep(&ts, &ts) == -1 && errno == EINTR) {
        /* Retry remaining sleep duration on signal interruption. */
    }
}

static void kira_svc_close_inherited_fds_from(unsigned int first_fd) {
#ifdef CLOSE_RANGE_CLOEXEC
    if (close_range(first_fd, ~0U, CLOSE_RANGE_CLOEXEC) == 0) {
        return;
    }
#endif
    long max_fd = sysconf(_SC_OPEN_MAX);
    if (max_fd < 0 || max_fd > 4096L) {
        max_fd = 4096L;
    }
    for (long fd = (long)first_fd; fd < max_fd; fd++) {
        (void)close((int)fd);
    }
}

static int signal_service_group(pid_t target, int sig) {
    if (target <= 0) {
        errno = ESRCH;
        return -1;
    }
    if (kill(-target, sig) == 0) {
        return 0;
    }
    if (errno == ESRCH) {
        return kill(target, sig);
    }
    return -1;
}

static void record_exit_status(kira_svc_t *svc, int status, uint64_t now_ms) {
    svc->pid          = -1;
    svc->last_exit_ms = now_ms;
    if (WIFEXITED(status)) {
        svc->last_exit_code   = WEXITSTATUS(status);
        svc->last_term_signal = 0;
    } else if (WIFSIGNALED(status)) {
        svc->last_exit_code   = -1;
        svc->last_term_signal = WTERMSIG(status);
    } else {
        svc->last_exit_code   = -1;
        svc->last_term_signal = 0;
    }
}

static void transition_after_exit(kira_svc_t *svc, int status, uint64_t now_ms) {
    record_exit_status(svc, status, now_ms);

    if (svc->stop_requested) {
        svc->state            = KIRA_SVC_STOPPED;
        svc->backoff_delay_ms = 0;
        svc->next_restart_ms  = 0;
        return;
    }

    bool clean_exit = (WIFEXITED(status) && WEXITSTATUS(status) == 0);
    bool should_restart = false;

    switch (svc->restart_policy) {
        case KIRA_SVC_RESTART_NEVER:
            should_restart = false;
            break;
        case KIRA_SVC_RESTART_ON_FAILURE:
            should_restart = !clean_exit;
            break;
        case KIRA_SVC_RESTART_ALWAYS:
            should_restart = true;
            break;
        default:
            should_restart = false;
            break;
    }

    if (!should_restart) {
        svc->state            = clean_exit ? KIRA_SVC_STOPPED : KIRA_SVC_FAILED;
        svc->backoff_delay_ms = 0;
        svc->next_restart_ms  = 0;
        return;
    }

    if (svc->max_restarts > 0 && svc->restart_count >= svc->max_restarts) {
        svc->state            = KIRA_SVC_FAILED;
        svc->backoff_delay_ms = 0;
        svc->next_restart_ms  = 0;
        return;
    }

    if (svc->restart_count < UINT32_MAX) {
        svc->restart_count++;
    }
    svc->backoff_delay_ms = kira_svc_calc_backoff_ms(
        svc->backoff_base_ms, svc->backoff_max_ms, svc->restart_count);
    svc->next_restart_ms  = saturating_add_u64(now_ms, (uint64_t)svc->backoff_delay_ms);
    svc->state            = KIRA_SVC_BACKOFF;
}

void kira_svc_init(kira_svc_supervisor_t *sup) {
    if (!sup) {
        return;
    }
    memset(sup, 0, sizeof(*sup));
    for (size_t i = 0; i < KIRA_SVC_MAX_SERVICES; i++) {
        sup->services[i].pid            = -1;
        sup->services[i].last_exit_code = -1;
    }
}

int kira_svc_find(const kira_svc_supervisor_t *sup, const char *name) {
    if (!sup || !name || name[0] == '\0' || sup->count > KIRA_SVC_MAX_SERVICES) {
        return -1;
    }
    for (size_t i = 0; i < sup->count; i++) {
        if (strcmp(sup->services[i].name, name) == 0) {
            return (int)i;
        }
    }
    return -1;
}

const kira_svc_t *kira_svc_get(const kira_svc_supervisor_t *sup, int idx) {
    if (!sup || sup->count > KIRA_SVC_MAX_SERVICES || idx < 0 || (size_t)idx >= sup->count) {
        return NULL;
    }
    return &sup->services[idx];
}

uint64_t kira_svc_now_ms(void) {
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0) {
        return 0;
    }
    return (uint64_t)ts.tv_sec * 1000u + (uint64_t)(ts.tv_nsec / 1000000L);
}

uint32_t kira_svc_calc_backoff_ms(uint32_t base_ms, uint32_t max_ms, uint32_t restart_count) {
    if (restart_count == 0u || base_ms == 0u) {
        return 0u;
    }
    uint32_t cap = (max_ms > 0u) ? max_ms : base_ms;
    if (cap < base_ms) {
        cap = base_ms;
    }

    uint32_t shifts = restart_count - 1u;
    if (shifts > KIRA_SVC_MAX_BACKOFF_SHIFT) {
        return cap;
    }

    uint64_t delay = ((uint64_t)base_ms) << shifts;
    if (delay > (uint64_t)cap) {
        return cap;
    }
    return (uint32_t)delay;
}

int kira_svc_register(kira_svc_supervisor_t *sup, const kira_svc_config_t *cfg) {
    if (!sup || !cfg || !cfg->name || !cfg->binary) {
        return -EINVAL;
    }
    if (sup->count > KIRA_SVC_MAX_SERVICES) {
        return -EINVAL;
    }

    int rc = kira_svc_validate_name(cfg->name);
    if (rc != 0) {
        return rc;
    }
    if (!policy_is_valid(cfg->restart_policy)) {
        return -EINVAL;
    }
    if (kira_svc_find(sup, cfg->name) >= 0) {
        return -EEXIST;
    }
    if (sup->count >= KIRA_SVC_MAX_SERVICES) {
        return -ENOSPC;
    }

    kira_svc_t tmp;
    memset(&tmp, 0, sizeof(tmp));
    tmp.pid            = -1;
    tmp.state          = KIRA_SVC_STOPPED;
    tmp.last_exit_code = -1;

    rc = copy_str_checked(tmp.name, sizeof(tmp.name), cfg->name, true);
    if (rc != 0) {
        return rc;
    }
    rc = copy_str_checked(tmp.binary, sizeof(tmp.binary), cfg->binary, true);
    if (rc != 0) {
        return rc;
    }

    if (cfg->argv != NULL && cfg->argv[0] != NULL) {
        size_t n = 0;
        while (cfg->argv[n] != NULL) {
            if (n >= KIRA_SVC_MAX_ARGS) {
                return -E2BIG;
            }
            size_t arg_len = strnlen(cfg->argv[n], KIRA_SVC_ARG_MAX);
            if (arg_len >= KIRA_SVC_ARG_MAX) {
                return -ENAMETOOLONG;
            }
            memcpy(tmp.argv[n], cfg->argv[n], arg_len + 1);
            n++;
        }
        tmp.argc = n;
    } else {
        size_t bin_len = strlen(tmp.binary);
        if (bin_len >= KIRA_SVC_ARG_MAX) {
            return -ENAMETOOLONG;
        }
        memcpy(tmp.argv[0], tmp.binary, bin_len + 1);
        tmp.argc = 1;
    }

    tmp.restart_policy  = cfg->restart_policy;
    tmp.max_restarts    = cfg->max_restarts;
    tmp.backoff_base_ms = (cfg->backoff_base_ms > 0)
                              ? cfg->backoff_base_ms
                              : KIRA_SVC_DEFAULT_BACKOFF_BASE_MS;
    tmp.backoff_max_ms  = (cfg->backoff_max_ms > 0)
                              ? cfg->backoff_max_ms
                              : KIRA_SVC_DEFAULT_BACKOFF_MAX_MS;
    if (tmp.backoff_max_ms < tmp.backoff_base_ms) {
        tmp.backoff_max_ms = tmp.backoff_base_ms;
    }
    tmp.critical = cfg->critical;

    int idx = (int)sup->count;
    sup->services[idx] = tmp;
    sup->count++;
    return idx;
}

static int start_service_internal(kira_svc_supervisor_t *sup, int idx, bool from_backoff) {
    if (!sup || sup->count > KIRA_SVC_MAX_SERVICES || idx < 0 || (size_t)idx >= sup->count) {
        return -EINVAL;
    }

    kira_svc_t *svc = &sup->services[idx];
    switch (svc->state) {
        case KIRA_SVC_RUNNING:
            return -EALREADY;
        case KIRA_SVC_BACKOFF:
            if (!from_backoff) {
                return -EBUSY;
            }
            break;
        case KIRA_SVC_STOPPED:
        case KIRA_SVC_FAILED:
            if (from_backoff) {
                return -EINVAL;
            }
            break;
        default:
            return -EINVAL;
    }

    if (svc->argc == 0 || svc->argc > KIRA_SVC_MAX_ARGS) {
        return -EINVAL;
    }
    if (access(svc->binary, X_OK) != 0) {
        int err = errno ? -errno : -ENOENT;
        svc->state            = KIRA_SVC_FAILED;
        svc->backoff_delay_ms = 0;
        svc->next_restart_ms  = 0;
        return err;
    }

    char *exec_argv[KIRA_SVC_MAX_ARGS + 1];
    for (size_t i = 0; i < svc->argc; i++) {
        exec_argv[i] = svc->argv[i];
    }
    exec_argv[svc->argc] = NULL;

    pid_t pid = fork();
    if (pid < 0) {
        return -errno;
    }

    if (pid == 0) {
        /* Child process: isolate session/PGID, restore SIGPIPE, close FDs >= 3. */
        (void)setsid();
        (void)signal(SIGPIPE, SIG_DFL);
        kira_svc_close_inherited_fds_from(3U);
        execv(svc->binary, exec_argv);
        _exit(127);
    }

    /* Parent supervisor process. */
    if (!from_backoff) {
        svc->restart_count = 0;
    }
    svc->pid              = pid;
    svc->state            = KIRA_SVC_RUNNING;
    svc->stop_requested   = false;
    svc->last_start_ms    = kira_svc_now_ms();
    svc->backoff_delay_ms = 0;
    svc->next_restart_ms  = 0;
    sup->total_spawns++;
    return 0;
}

int kira_svc_start(kira_svc_supervisor_t *sup, int idx) {
    return start_service_internal(sup, idx, false);
}

int kira_svc_start_all(kira_svc_supervisor_t *sup) {
    if (!sup || sup->count > KIRA_SVC_MAX_SERVICES) {
        return -EINVAL;
    }
    int started = 0;
    for (size_t i = 0; i < sup->count; i++) {
        if (sup->services[i].state == KIRA_SVC_STOPPED) {
            if (kira_svc_start(sup, (int)i) == 0) {
                started++;
            }
        }
    }
    return started;
}

int kira_svc_reap(kira_svc_supervisor_t *sup, uint64_t now_ms) {
    if (!sup || sup->count > KIRA_SVC_MAX_SERVICES) {
        return -EINVAL;
    }

    int reaped = 0;
    for (;;) {
        int status = 0;
        pid_t dead = waitpid(-1, &status, WNOHANG);
        if (dead > 0) {
            reaped++;
            sup->total_reaps++;
            for (size_t i = 0; i < sup->count; i++) {
                if (sup->services[i].pid == dead) {
                    transition_after_exit(&sup->services[i], status, now_ms);
                    break;
                }
            }
        } else if (dead == 0) {
            break;
        } else {
            if (errno == EINTR) {
                continue;
            }
            /* ECHILD (no children) or other non-fatal condition: done reaping. */
            break;
        }
    }
    return reaped;
}

int kira_svc_tick(kira_svc_supervisor_t *sup, uint64_t now_ms) {
    if (!sup || sup->count > KIRA_SVC_MAX_SERVICES) {
        return -EINVAL;
    }

    int events = kira_svc_reap(sup, now_ms);
    if (events < 0) {
        return events;
    }

    for (size_t i = 0; i < sup->count; i++) {
        kira_svc_t *svc = &sup->services[i];
        if (svc->state == KIRA_SVC_BACKOFF && now_ms >= svc->next_restart_ms) {
            int rc = start_service_internal(sup, (int)i, true);
            if (rc == 0) {
                sup->total_restarts++;
                events++;
            } else {
                svc->state            = KIRA_SVC_FAILED;
                svc->backoff_delay_ms = 0;
                svc->next_restart_ms  = 0;
            }
        }
    }
    return events;
}

int kira_svc_stop(kira_svc_supervisor_t *sup, int idx, uint32_t timeout_ms) {
    if (!sup || sup->count > KIRA_SVC_MAX_SERVICES || idx < 0 || (size_t)idx >= sup->count) {
        return -EINVAL;
    }

    kira_svc_t *svc = &sup->services[idx];
    switch (svc->state) {
        case KIRA_SVC_STOPPED:
            return -EALREADY;
        case KIRA_SVC_FAILED:
            return -EINVAL;
        case KIRA_SVC_BACKOFF:
            svc->stop_requested   = true;
            svc->backoff_delay_ms = 0;
            svc->next_restart_ms  = 0;
            svc->pid              = -1;
            svc->state            = KIRA_SVC_STOPPED;
            return 0;
        case KIRA_SVC_RUNNING:
            if (svc->pid <= 0) {
                return -EINVAL;
            }
            break;
        default:
            return -EINVAL;
    }

    svc->stop_requested   = true;
    svc->backoff_delay_ms = 0;
    svc->next_restart_ms  = 0;

    pid_t target = svc->pid;
    if (signal_service_group(target, SIGTERM) != 0 && errno != ESRCH) {
        return -errno;
    }

    uint64_t deadline = saturating_add_u64(kira_svc_now_ms(), (uint64_t)timeout_ms);
    int status = 0;
    bool wait_done = false;
    bool reaped_now = false;

    for (;;) {
        pid_t w = waitpid(target, &status, WNOHANG);
        if (w == target) {
            wait_done = true;
            reaped_now = true;
            break;
        }
        if (w < 0) {
            if (errno == EINTR) {
                continue;
            }
            if (errno == ECHILD) {
                wait_done = true;
                break;
            }
            break;
        }
        if (kira_svc_now_ms() >= deadline) {
            break;
        }
        sleep_ms_short(5u);
    }

    if (!wait_done) {
        (void)signal_service_group(target, SIGKILL);
        for (;;) {
            pid_t w = waitpid(target, &status, 0);
            if (w == target) {
                reaped_now = true;
                break;
            }
            if (w < 0 && errno != EINTR) {
                break;
            }
        }
    }

    if (reaped_now) {
        record_exit_status(svc, status, kira_svc_now_ms());
        sup->total_reaps++;
    } else {
        svc->pid = -1;
    }
    svc->state = KIRA_SVC_STOPPED;
    sup->total_stops++;
    return 0;
}

int kira_svc_stop_all(kira_svc_supervisor_t *sup, uint32_t timeout_ms) {
    if (!sup || sup->count > KIRA_SVC_MAX_SERVICES) {
        return -EINVAL;
    }
    int first_err = 0;
    for (size_t i = 0; i < sup->count; i++) {
        kira_svc_t *svc = &sup->services[i];
        if (svc->state == KIRA_SVC_RUNNING || svc->state == KIRA_SVC_BACKOFF) {
            int rc = kira_svc_stop(sup, (int)i, timeout_ms);
            if (rc != 0 && first_err == 0) {
                first_err = rc;
            }
        }
    }
    return first_err;
}

const char *kira_svc_state_str(kira_svc_state_t state) {
    switch (state) {
        case KIRA_SVC_STOPPED: return "STOPPED";
        case KIRA_SVC_RUNNING: return "RUNNING";
        case KIRA_SVC_BACKOFF: return "BACKOFF";
        case KIRA_SVC_FAILED:  return "FAILED";
    }
    return "UNKNOWN";
}

const char *kira_svc_policy_str(kira_svc_restart_policy_t policy) {
    switch (policy) {
        case KIRA_SVC_RESTART_NEVER:      return "NEVER";
        case KIRA_SVC_RESTART_ON_FAILURE: return "ON_FAILURE";
        case KIRA_SVC_RESTART_ALWAYS:     return "ALWAYS";
    }
    return "UNKNOWN";
}
