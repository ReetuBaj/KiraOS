#include "kira_mach_guard.h"

#include <limits.h>

/*
 * RFC-W39 N142 Kira-MachGuard implementation.
 * Pure ISO C11, 0 B static .bss, zero dynamic allocation, fail-closed.
 */

kira_mg_verdict_t kira_mach_guard_check_trap(int32_t trap_num) {
    switch (trap_num) {
        case KIRA_MG_TRAP_MACH_REPLY_PORT:
        case KIRA_MG_TRAP_THREAD_SELF:
        case KIRA_MG_TRAP_TASK_SELF:
        case KIRA_MG_TRAP_HOST_SELF:
        case KIRA_MG_TRAP_MACH_MSG:
        case KIRA_MG_TRAP_MACH_MSG_OVERWRITE:
        case KIRA_MG_TRAP_SEMAPHORE_SIGNAL:
        case KIRA_MG_TRAP_SEMAPHORE_SIGNAL_ALL:
        case KIRA_MG_TRAP_SEMAPHORE_SIGNAL_THREAD:
        case KIRA_MG_TRAP_SEMAPHORE_WAIT:
        case KIRA_MG_TRAP_SEMAPHORE_WAIT_SIGNAL:
        case KIRA_MG_TRAP_SEMAPHORE_TIMEDWAIT:
        case KIRA_MG_TRAP_SEMAPHORE_TIMEDWAIT_SIGNAL:
        case KIRA_MG_TRAP_SWTCH_PRI:
        case KIRA_MG_TRAP_SWTCH:
        case KIRA_MG_TRAP_THREAD_SWITCH:
        case KIRA_MG_TRAP_MACH_TIMEBASE_INFO:
        case KIRA_MG_TRAP_MACH_WAIT_UNTIL:
            return KIRA_MG_ALLOW;

        default:
            /* Fail closed: task_for_pid (-45), pid_for_task (-46), host_priv, etc. */
            return KIRA_MG_DENY_TRAP;
    }
}

kira_mg_verdict_t kira_mach_guard_check_bsd(uint32_t bsd_num) {
    if ((bsd_num & KIRA_MG_BSD_CLASS_MASK) != KIRA_MG_BSD_CLASS) {
        return KIRA_MG_DENY_TRAP;
    }

    uint32_t nr = bsd_num & KIRA_MG_BSD_NR_MASK;
    if (nr == 0U || nr > KIRA_MG_BSD_MAX_NR) {
        return KIRA_MG_DENY_TRAP;
    }

    switch (nr) {
        case KIRA_MG_BSD_SYS_PTRACE:
        case KIRA_MG_BSD_SYS_REBOOT:
        case KIRA_MG_BSD_SYS_CHROOT:
        case KIRA_MG_BSD_SYS_SWAPON:
        case KIRA_MG_BSD_SYS_UNMOUNT:
        case KIRA_MG_BSD_SYS_MOUNT:
        case KIRA_MG_BSD_SYS_FMOUNT:
            return KIRA_MG_DENY_TRAP;

        default:
            return KIRA_MG_ALLOW;
    }
}

kira_mg_verdict_t kira_mach_guard_check_port_rights(uint32_t held_rights,
                                                    uint32_t required_rights) {
    if (required_rights == 0U) {
        return KIRA_MG_DENY_RIGHTS;
    }
    if ((required_rights & ~KIRA_MPORT_RIGHT_ALL) != 0U) {
        return KIRA_MG_DENY_RIGHTS;
    }
    if ((held_rights & ~KIRA_MPORT_RIGHT_ALL) != 0U) {
        return KIRA_MG_DENY_RIGHTS;
    }
    if ((held_rights & required_rights) != required_rights) {
        return KIRA_MG_DENY_RIGHTS;
    }
    return KIRA_MG_ALLOW;
}

kira_mg_verdict_t kira_mach_guard_check_sud_pc(const kira_mg_sud_region_t *host_region,
                                               uintptr_t pc) {
    if (host_region == NULL || pc == 0U) {
        return KIRA_MG_DENY_SUD_RANGE;
    }
    if (host_region->start == 0U || host_region->start >= host_region->end) {
        return KIRA_MG_DENY_SUD_RANGE;
    }
    if (host_region->selector_state != KIRA_MG_SUD_ALLOW &&
        host_region->selector_state != KIRA_MG_SUD_BLOCK) {
        return KIRA_MG_DENY_SUD_RANGE;
    }

    /*
     * Overflow-safe range check for [start, end):
     * Since start < end, (end - start) cannot underflow, and (pc - start)
     * is evaluated only when pc >= start.
     */
    uintptr_t span = host_region->end - host_region->start;
    bool in_host_region = (pc >= host_region->start) &&
                          ((pc - host_region->start) < span);

    if (in_host_region) {
        /* Host dispatcher PCs always bypass SUD */
        return KIRA_MG_ALLOW;
    }

    if (host_region->selector_state == KIRA_MG_SUD_ALLOW) {
        return KIRA_MG_ALLOW;
    }

    /* Guest PC outside host dispatcher window traps under SUD_BLOCK */
    return KIRA_MG_DENY_SUD_RANGE;
}

kira_mg_verdict_t kira_mach_guard_check_fairplay(uint32_t cryptid) {
    return (cryptid == 0U) ? KIRA_MG_ALLOW : KIRA_MG_DENY_FAIRPLAY;
}

int kira_mach_guard_selftest(void) {
    /* 1. Mach trap allow/deny checks */
    if (kira_mach_guard_check_trap(KIRA_MG_TRAP_MACH_REPLY_PORT) != KIRA_MG_ALLOW) {
        return -1;
    }
    if (kira_mach_guard_check_trap(KIRA_MG_TRAP_THREAD_SELF) != KIRA_MG_ALLOW) {
        return -2;
    }
    if (kira_mach_guard_check_trap(KIRA_MG_TRAP_TASK_SELF) != KIRA_MG_ALLOW) {
        return -3;
    }
    if (kira_mach_guard_check_trap(KIRA_MG_TRAP_HOST_SELF) != KIRA_MG_ALLOW) {
        return -4;
    }
    if (kira_mach_guard_check_trap(KIRA_MG_TRAP_MACH_MSG) != KIRA_MG_ALLOW) {
        return -5;
    }
    if (kira_mach_guard_check_trap(KIRA_MG_TRAP_SEMAPHORE_SIGNAL) != KIRA_MG_ALLOW) {
        return -6;
    }
    if (kira_mach_guard_check_trap(KIRA_MG_TRAP_SEMAPHORE_WAIT) != KIRA_MG_ALLOW) {
        return -7;
    }
    if (kira_mach_guard_check_trap(KIRA_MG_TRAP_TASK_FOR_PID) != KIRA_MG_DENY_TRAP) {
        return -8;
    }
    if (kira_mach_guard_check_trap(KIRA_MG_TRAP_PID_FOR_TASK) != KIRA_MG_DENY_TRAP) {
        return -9;
    }
    if (kira_mach_guard_check_trap(KIRA_MG_TRAP_HOST_PRIV) != KIRA_MG_DENY_TRAP) {
        return -10;
    }
    if (kira_mach_guard_check_trap(0) != KIRA_MG_DENY_TRAP ||
        kira_mach_guard_check_trap(INT32_MIN) != KIRA_MG_DENY_TRAP) {
        return -11;
    }

    /* 2. BSD syscall class mask & denylist */
    if (kira_mach_guard_check_bsd(KIRA_MG_BSD_CLASS | KIRA_MG_BSD_SYS_READ) != KIRA_MG_ALLOW) {
        return -12;
    }
    if (kira_mach_guard_check_bsd(KIRA_MG_BSD_CLASS | KIRA_MG_BSD_SYS_PTRACE) != KIRA_MG_DENY_TRAP) {
        return -13;
    }
    if (kira_mach_guard_check_bsd(KIRA_MG_BSD_CLASS | KIRA_MG_BSD_SYS_REBOOT) != KIRA_MG_DENY_TRAP) {
        return -14;
    }
    if (kira_mach_guard_check_bsd(KIRA_MG_BSD_CLASS | KIRA_MG_BSD_SYS_MOUNT) != KIRA_MG_DENY_TRAP) {
        return -15;
    }
    if (kira_mach_guard_check_bsd(KIRA_MG_BSD_CLASS | KIRA_MG_BSD_SYS_SWAPON) != KIRA_MG_DENY_TRAP) {
        return -16;
    }
    if (kira_mach_guard_check_bsd(KIRA_MG_BSD_SYS_READ) != KIRA_MG_DENY_TRAP) {
        return -17;
    }

    /* 3. Mach port rights bitmask */
    if (kira_mach_guard_check_port_rights(KIRA_MPORT_RIGHT_SEND | KIRA_MPORT_RIGHT_RECEIVE,
                                          KIRA_MPORT_RIGHT_SEND) != KIRA_MG_ALLOW) {
        return -18;
    }
    if (kira_mach_guard_check_port_rights(KIRA_MPORT_RIGHT_SEND,
                                          KIRA_MPORT_RIGHT_RECEIVE) != KIRA_MG_DENY_RIGHTS) {
        return -19;
    }
    if (kira_mach_guard_check_port_rights(KIRA_MPORT_RIGHT_ALL, 0U) != KIRA_MG_DENY_RIGHTS) {
        return -20;
    }

    /* 4. SUD host/guest PC separation */
    kira_mg_sud_region_t reg;
    reg.start = (uintptr_t)0x7FFF0000U;
    reg.end   = (uintptr_t)0x7FFF4000U;
    reg.selector_state = KIRA_MG_SUD_BLOCK;

    if (kira_mach_guard_check_sud_pc(&reg, (uintptr_t)0x7FFF0000U) != KIRA_MG_ALLOW) {
        return -21;
    }
    if (kira_mach_guard_check_sud_pc(&reg, (uintptr_t)0x7FFF3FFFU) != KIRA_MG_ALLOW) {
        return -22;
    }
    if (kira_mach_guard_check_sud_pc(&reg, (uintptr_t)0x7FFF4000U) != KIRA_MG_DENY_SUD_RANGE) {
        return -23;
    }
    if (kira_mach_guard_check_sud_pc(&reg, (uintptr_t)0x00401000U) != KIRA_MG_DENY_SUD_RANGE) {
        return -24;
    }
    if (kira_mach_guard_check_sud_pc(NULL, (uintptr_t)0x7FFF0100U) != KIRA_MG_DENY_SUD_RANGE) {
        return -25;
    }

    /* 5. FairPlay fail-closed */
    if (kira_mach_guard_check_fairplay(0U) != KIRA_MG_ALLOW) {
        return -26;
    }
    if (kira_mach_guard_check_fairplay(1U) != KIRA_MG_DENY_FAIRPLAY) {
        return -27;
    }

    return 0;
}
