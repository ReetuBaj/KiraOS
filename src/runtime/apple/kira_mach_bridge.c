#include "kira_mach_bridge.h"

#include <string.h>

static bool is_valid_svc_name(const char *s) {
    if (s == NULL || s[0] == '\0') {
        return false;
    }
    size_t len = 0u;
    for (; s[len] != '\0'; ++len) {
        if (len >= KIRA_MACH_SVC_NAME_MAX - 1u) {
            return false;
        }
        unsigned char c = (unsigned char)s[len];
        bool ok = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
                  (c >= '0' && c <= '9') || c == '.' || c == '_' || c == '-';
        if (!ok) {
            return false;
        }
    }
    return len > 0u;
}

static kira_mach_port_t *find_by_name(kira_mach_table_t *tbl, const char *svc) {
    for (uint32_t i = 0u; i < KIRA_MACH_MAX_PORTS; ++i) {
        if (tbl->ports[i].active && strcmp(tbl->ports[i].service_name, svc) == 0) {
            return &tbl->ports[i];
        }
    }
    return NULL;
}

static kira_mach_port_t *find_by_port(kira_mach_table_t *tbl, uint32_t port) {
    for (uint32_t i = 0u; i < KIRA_MACH_MAX_PORTS; ++i) {
        if (tbl->ports[i].active && tbl->ports[i].port_name == port) {
            return &tbl->ports[i];
        }
    }
    return NULL;
}

void kira_mach_init(kira_mach_table_t *tbl) {
    if (tbl == NULL) {
        return;
    }
    memset(tbl, 0, sizeof(*tbl));
    tbl->next_port_name = 0x100u;
}

kira_mach_err_t kira_mach_bootstrap_check_in(kira_mach_table_t *tbl,
                                             const char *service_name,
                                             uint32_t owner_uid,
                                             int32_t owner_pid,
                                             uint32_t *out_port) {
    if (tbl == NULL || out_port == NULL || owner_pid <= 0 || !is_valid_svc_name(service_name)) {
        return KIRA_MACH_ERR_INVALID;
    }
    if (find_by_name(tbl, service_name) != NULL) {
        return KIRA_MACH_ERR_EXISTS;
    }
    for (uint32_t i = 0u; i < KIRA_MACH_MAX_PORTS; ++i) {
        if (!tbl->ports[i].active) {
            kira_mach_port_t *p = &tbl->ports[i];
            memset(p, 0, sizeof(*p));
            p->port_name = tbl->next_port_name++;
            p->owner_uid = owner_uid;
            p->owner_pid = owner_pid;
            p->rights_mask = KIRA_MACH_RIGHT_RECEIVE | KIRA_MACH_RIGHT_SEND;
            p->send_refs = 1u;
            size_t nlen = strlen(service_name);
            memcpy(p->service_name, service_name, nlen + 1u);
            p->active = true;
            tbl->active_ports++;
            *out_port = p->port_name;
            return KIRA_MACH_OK;
        }
    }
    return KIRA_MACH_ERR_FULL;
}

kira_mach_err_t kira_mach_bootstrap_look_up(kira_mach_table_t *tbl,
                                            const char *service_name,
                                            uint32_t caller_uid,
                                            uint32_t *out_port) {
    if (tbl == NULL || out_port == NULL || !is_valid_svc_name(service_name)) {
        return KIRA_MACH_ERR_INVALID;
    }
    kira_mach_port_t *p = find_by_name(tbl, service_name);
    if (p == NULL) {
        return KIRA_MACH_ERR_NOT_FOUND;
    }
    /* Same-UID or system service (uid 0) lookup only */
    if (p->owner_uid != 0u && p->owner_uid != caller_uid) {
        return KIRA_MACH_ERR_EPERM;
    }
    if ((p->rights_mask & KIRA_MACH_RIGHT_SEND) == 0u) {
        return KIRA_MACH_ERR_NO_RIGHT;
    }
    p->send_refs++;
    *out_port = p->port_name;
    return KIRA_MACH_OK;
}

kira_mach_err_t kira_mach_task_for_pid(kira_mach_table_t *tbl,
                                       uint32_t caller_uid,
                                       int32_t caller_pid,
                                       uint32_t target_uid,
                                       int32_t target_pid,
                                       uint32_t *out_task_port) {
    if (tbl == NULL || out_task_port == NULL || caller_pid <= 0 || target_pid <= 0) {
        return KIRA_MACH_ERR_INVALID;
    }
    /* Fail closed on cross-UID or non-self task_for_pid to protect W^X & Landlock */
    if (caller_uid != target_uid || caller_pid != target_pid) {
        tbl->denied_tfp++;
        return KIRA_MACH_ERR_EPERM;
    }
    *out_task_port = 0x10u; /* synthetic mach_task_self() port */
    return KIRA_MACH_OK;
}

kira_mach_err_t kira_mach_signal_to_exception(int linux_sig,
                                              uint32_t *out_exc_type) {
    if (out_exc_type == NULL) {
        return KIRA_MACH_ERR_INVALID;
    }
    /* Standard Linux signal numbers: SIGILL=4, SIGBUS=7, SIGFPE=8, SIGSEGV=11 */
    if (linux_sig == 11 || linux_sig == 7) {
        *out_exc_type = KIRA_MACH_EXC_BAD_ACCESS;
        return KIRA_MACH_OK;
    }
    if (linux_sig == 4) {
        *out_exc_type = KIRA_MACH_EXC_BAD_INSTR;
        return KIRA_MACH_OK;
    }
    if (linux_sig == 8) {
        *out_exc_type = KIRA_MACH_EXC_ARITHMETIC;
        return KIRA_MACH_OK;
    }
    return KIRA_MACH_ERR_INVALID;
}

kira_mach_err_t kira_mach_deliver_exception(kira_mach_table_t *tbl,
                                            uint32_t port_name,
                                            int linux_sig) {
    if (tbl == NULL || port_name == 0u) {
        return KIRA_MACH_ERR_INVALID;
    }
    uint32_t exc = 0u;
    if (kira_mach_signal_to_exception(linux_sig, &exc) != KIRA_MACH_OK) {
        return KIRA_MACH_ERR_INVALID;
    }
    kira_mach_port_t *p = find_by_port(tbl, port_name);
    if (p == NULL) {
        return KIRA_MACH_ERR_NOT_FOUND;
    }
    if ((p->rights_mask & KIRA_MACH_RIGHT_RECEIVE) == 0u) {
        return KIRA_MACH_ERR_NO_RIGHT;
    }
    p->exc_count++;
    return KIRA_MACH_OK;
}

int kira_mach_bridge_selftest(void) {
    kira_mach_table_t tbl;
    kira_mach_init(&tbl);
    uint32_t port = 0u, looked = 0u, task_port = 0u;
    if (kira_mach_bootstrap_check_in(&tbl, "com.apple.windowserver", 1000u, 200, &port) != KIRA_MACH_OK) {
        return -1;
    }
    if (kira_mach_bootstrap_check_in(&tbl, "com.apple.windowserver", 1000u, 200, &port) != KIRA_MACH_ERR_EXISTS) {
        return -2;
    }
    if (kira_mach_bootstrap_look_up(&tbl, "com.apple.windowserver", 2000u, &looked) != KIRA_MACH_ERR_EPERM) {
        return -3;
    }
    if (kira_mach_bootstrap_look_up(&tbl, "com.apple.windowserver", 1000u, &looked) != KIRA_MACH_OK || looked != port) {
        return -4;
    }
    if (kira_mach_task_for_pid(&tbl, 1000u, 200, 1000u, 201, &task_port) != KIRA_MACH_ERR_EPERM) {
        return -5;
    }
    if (kira_mach_task_for_pid(&tbl, 1000u, 200, 1000u, 200, &task_port) != KIRA_MACH_OK || task_port != 0x10u) {
        return -6;
    }
    if (kira_mach_deliver_exception(&tbl, port, 11) != KIRA_MACH_OK) {
        return -7;
    }
    return 0;
}
