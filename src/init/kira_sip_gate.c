/*
 * KiraOS v0.1.0-alpha — N166 Kira-SIPGate (Wave 41 Core & Security)
 *
 * Clean-room macOS Sequoia/Tahoe 26 SIP csr_config_t policy bitmask,
 * AMFI entitlement & 32-byte fs-verity digest allowlist, and synchronous
 * fanotify pre-content/permission AUTH gate with fail-closed timeout and
 * dual-core self-recursion deadlock guard.
 *
 * Pure ISO C11, 0 B static .bss, zero heap allocations, GCC 15 clean.
 */

#include "kira_sip_gate.h"

#include <string.h>

#define KIRA_SIP_PREFIX_COUNT 4u

/* Read-only protected prefix table (.rodata only, 0 B .bss / 0 relocations). */
static const char k_protected_prefixes[KIRA_SIP_PREFIX_COUNT][16] = {
    "/System",
    "/usr",
    "/boot",
    "/etc/kira"
};

static const size_t k_protected_prefix_lens[KIRA_SIP_PREFIX_COUNT] = {
    7u,
    4u,
    5u,
    9u
};

static size_t kira_sip_strnlen(const char *s, size_t max_len) {
    size_t n = 0u;
    if (s == NULL) {
        return 0u;
    }
    while (n < max_len && s[n] != '\0') {
        n++;
    }
    return n;
}

static bool kira_sip_ct_digest_is_zero(const uint8_t d[KIRA_SIP_DIGEST_LEN]) {
    if (d == NULL) {
        return true;
    }
    volatile uint8_t acc = 0u;
    for (size_t i = 0u; i < KIRA_SIP_DIGEST_LEN; ++i) {
        acc = (uint8_t)(acc | d[i]);
    }
    return acc == 0u;
}

static bool kira_sip_is_worker_pid(const kira_sip_gate_t *gate, int32_t pid) {
    if (gate == NULL || pid <= 0) {
        return false;
    }
    for (uint32_t i = 0u; i < KIRA_SIP_MAX_CORES; ++i) {
        if (gate->worker_pids[i] > 0 && gate->worker_pids[i] == pid) {
            return true;
        }
    }
    return false;
}

static bool kira_sip_is_protected_normalized(const char *norm_path) {
    if (norm_path == NULL || norm_path[0] != '/') {
        return true; /* Fail-closed on invalid path. */
    }
    for (size_t i = 0u; i < KIRA_SIP_PREFIX_COUNT; ++i) {
        size_t plen = k_protected_prefix_lens[i];
        if (memcmp(norm_path, k_protected_prefixes[i], plen) == 0) {
            char boundary = norm_path[plen];
            if (boundary == '\0' || boundary == '/') {
                return true;
            }
        }
    }
    return false;
}

bool kira_sip_ct_digest_eq(const uint8_t a[KIRA_SIP_DIGEST_LEN],
                           const uint8_t b[KIRA_SIP_DIGEST_LEN]) {
    if (a == NULL || b == NULL) {
        return false;
    }
    volatile uint8_t acc = 0u;
    for (size_t i = 0u; i < KIRA_SIP_DIGEST_LEN; ++i) {
        acc = (uint8_t)(acc | (uint8_t)(a[i] ^ b[i]));
    }
    return acc == 0u;
}

int kira_sip_normalize_path(const char *raw_path, char *out_buf, size_t out_cap) {
    if (raw_path == NULL || out_buf == NULL || out_cap < 2u) {
        return KIRA_SIP_ERR_INVAL;
    }

    size_t len = kira_sip_strnlen(raw_path, out_cap);
    if (len == 0u || len >= out_cap || raw_path[0] != '/') {
        return KIRA_SIP_ERR_INVAL;
    }

    size_t seg_starts[128];
    size_t depth = 0u;
    size_t out_len = 0u;
    size_t i = 0u;

    while (i < len) {
        while (i < len && raw_path[i] == '/') {
            i++;
        }
        if (i >= len) {
            break;
        }
        size_t start = i;
        while (i < len && raw_path[i] != '/') {
            i++;
        }
        size_t comp_len = i - start;

        if (comp_len == 1u && raw_path[start] == '.') {
            continue;
        }
        if (comp_len == 2u && raw_path[start] == '.' && raw_path[start + 1u] == '.') {
            if (depth > 0u) {
                depth--;
                out_len = seg_starts[depth];
            }
            continue;
        }

        if (depth >= 128u || out_len + 1u + comp_len >= out_cap) {
            return KIRA_SIP_ERR_OVERFLOW;
        }
        seg_starts[depth++] = out_len;
        out_buf[out_len++] = '/';
        memcpy(out_buf + out_len, raw_path + start, comp_len);
        out_len += comp_len;
    }

    if (out_len == 0u) {
        out_buf[0] = '/';
        out_buf[1] = '\0';
    } else {
        out_buf[out_len] = '\0';
    }
    return KIRA_SIP_OK;
}

bool kira_sip_is_protected_path(const char *raw_path) {
    char norm[KIRA_SIP_MAX_PATH_LEN];
    if (kira_sip_normalize_path(raw_path, norm, sizeof(norm)) != KIRA_SIP_OK) {
        return true; /* Fail-closed: malformed path is treated as protected. */
    }
    return kira_sip_is_protected_normalized(norm);
}

int kira_sip_gate_init(kira_sip_gate_t *gate,
                       int32_t self_pid,
                       kira_csr_config_t initial_csr,
                       uint32_t timeout_ms) {
    if (gate == NULL || self_pid <= 0) {
        return KIRA_SIP_ERR_INVAL;
    }
    if ((initial_csr & ~KIRA_CSR_VALID_FLAGS) != 0u) {
        return KIRA_SIP_ERR_INVAL;
    }
    if (timeout_ms > KIRA_SIP_MAX_TIMEOUT_MS) {
        return KIRA_SIP_ERR_INVAL;
    }

    memset(gate, 0, sizeof(*gate));
    gate->magic = KIRA_SIP_MAGIC;
    gate->csr_config = initial_csr;
    gate->csr_locked = false;
    gate->self_pid = self_pid;
    gate->timeout_ms = (timeout_ms == 0u) ? KIRA_SIP_DEFAULT_TIMEOUT_MS : timeout_ms;
    return KIRA_SIP_OK;
}

int kira_sip_register_worker_pid(kira_sip_gate_t *gate,
                                 uint32_t core_id,
                                 int32_t worker_pid) {
    if (gate == NULL || gate->magic != KIRA_SIP_MAGIC) {
        return KIRA_SIP_ERR_INVAL;
    }
    if (core_id >= KIRA_SIP_MAX_CORES || worker_pid <= 0) {
        return KIRA_SIP_ERR_INVAL;
    }
    gate->worker_pids[core_id] = worker_pid;
    return KIRA_SIP_OK;
}

int kira_sip_core_enter(kira_sip_gate_t *gate, uint32_t core_id) {
    if (gate == NULL || gate->magic != KIRA_SIP_MAGIC || core_id >= KIRA_SIP_MAX_CORES) {
        return KIRA_SIP_ERR_INVAL;
    }
    gate->active_core_mask |= (1u << core_id);
    return KIRA_SIP_OK;
}

int kira_sip_core_leave(kira_sip_gate_t *gate, uint32_t core_id) {
    if (gate == NULL || gate->magic != KIRA_SIP_MAGIC || core_id >= KIRA_SIP_MAX_CORES) {
        return KIRA_SIP_ERR_INVAL;
    }
    gate->active_core_mask &= ~(1u << core_id);
    return KIRA_SIP_OK;
}

int kira_sip_set_csr_config(kira_sip_gate_t *gate, kira_csr_config_t csr_config) {
    if (gate == NULL || gate->magic != KIRA_SIP_MAGIC) {
        return KIRA_SIP_ERR_INVAL;
    }
    if ((csr_config & ~KIRA_CSR_VALID_FLAGS) != 0u) {
        return KIRA_SIP_ERR_INVAL;
    }
    if (gate->csr_locked) {
        return KIRA_SIP_ERR_LOCKED;
    }
    gate->csr_config = csr_config;
    return KIRA_SIP_OK;
}

int kira_sip_lock_csr(kira_sip_gate_t *gate) {
    if (gate == NULL || gate->magic != KIRA_SIP_MAGIC) {
        return KIRA_SIP_ERR_INVAL;
    }
    gate->csr_locked = true;
    return KIRA_SIP_OK;
}

bool kira_sip_csr_check(const kira_sip_gate_t *gate, kira_csr_config_t mask) {
    if (gate == NULL || gate->magic != KIRA_SIP_MAGIC) {
        return false;
    }
    if (mask == 0u || (mask & ~KIRA_CSR_VALID_FLAGS) != 0u) {
        return false;
    }
    return (gate->csr_config & mask) == mask;
}

int kira_sip_allowlist_add(kira_sip_gate_t *gate,
                           const uint8_t digest[KIRA_SIP_DIGEST_LEN],
                           kira_amfi_entitlement_t entitlements,
                           uint32_t flags,
                           const char *path_hint) {
    if (gate == NULL || gate->magic != KIRA_SIP_MAGIC || digest == NULL) {
        return KIRA_SIP_ERR_INVAL;
    }
    if (kira_sip_ct_digest_is_zero(digest)) {
        return KIRA_SIP_ERR_INVAL;
    }
    if ((entitlements & ~KIRA_AMFI_ENT_VALID_MASK) != 0ULL) {
        return KIRA_SIP_ERR_INVAL;
    }

    size_t free_idx = KIRA_SIP_MAX_ALLOWLIST;
    for (size_t i = 0u; i < KIRA_SIP_MAX_ALLOWLIST; ++i) {
        const kira_sip_allow_entry_t *e = &gate->allowlist[i];
        bool is_active = ((e->flags & KIRA_SIP_ALLOW_FLAG_ACTIVE) != 0u) &&
                         ((e->flags & KIRA_SIP_ALLOW_FLAG_REVOKED) == 0u);
        if (is_active) {
            if (kira_sip_ct_digest_eq(e->digest, digest)) {
                return KIRA_SIP_ERR_EXISTS;
            }
        } else if (free_idx == KIRA_SIP_MAX_ALLOWLIST) {
            free_idx = i;
        }
    }

    if (free_idx == KIRA_SIP_MAX_ALLOWLIST) {
        return KIRA_SIP_ERR_FULL;
    }

    kira_sip_allow_entry_t *slot = &gate->allowlist[free_idx];
    memset(slot, 0, sizeof(*slot));
    memcpy(slot->digest, digest, KIRA_SIP_DIGEST_LEN);
    slot->entitlements = entitlements;
    slot->flags = (flags & ~KIRA_SIP_ALLOW_FLAG_REVOKED) | KIRA_SIP_ALLOW_FLAG_ACTIVE;

    if (path_hint != NULL) {
        size_t hlen = kira_sip_strnlen(path_hint, KIRA_SIP_PATH_HINT_LEN - 1u);
        if (hlen > 0u) {
            memcpy(slot->path_hint, path_hint, hlen);
        }
        slot->path_hint[hlen] = '\0';
    }

    gate->allow_count++;
    return KIRA_SIP_OK;
}

int kira_sip_allowlist_revoke(kira_sip_gate_t *gate,
                              const uint8_t digest[KIRA_SIP_DIGEST_LEN]) {
    if (gate == NULL || gate->magic != KIRA_SIP_MAGIC || digest == NULL) {
        return KIRA_SIP_ERR_INVAL;
    }
    if (kira_sip_ct_digest_is_zero(digest)) {
        return KIRA_SIP_ERR_INVAL;
    }

    size_t match_idx = KIRA_SIP_MAX_ALLOWLIST;
    for (size_t i = 0u; i < KIRA_SIP_MAX_ALLOWLIST; ++i) {
        const kira_sip_allow_entry_t *e = &gate->allowlist[i];
        bool is_active = ((e->flags & KIRA_SIP_ALLOW_FLAG_ACTIVE) != 0u) &&
                         ((e->flags & KIRA_SIP_ALLOW_FLAG_REVOKED) == 0u);
        bool eq = kira_sip_ct_digest_eq(e->digest, digest);
        if (is_active && eq && match_idx == KIRA_SIP_MAX_ALLOWLIST) {
            match_idx = i;
        }
    }

    if (match_idx == KIRA_SIP_MAX_ALLOWLIST) {
        return KIRA_SIP_ERR_NOT_FOUND;
    }

    kira_sip_allow_entry_t *slot = &gate->allowlist[match_idx];
    memset(slot->digest, 0, KIRA_SIP_DIGEST_LEN);
    slot->entitlements = KIRA_AMFI_ENT_NONE;
    slot->flags = KIRA_SIP_ALLOW_FLAG_REVOKED;
    slot->path_hint[0] = '\0';
    if (gate->allow_count > 0u) {
        gate->allow_count--;
    }
    return KIRA_SIP_OK;
}

int kira_sip_verify_digest(const kira_sip_gate_t *gate,
                           const uint8_t digest[KIRA_SIP_DIGEST_LEN],
                           kira_amfi_entitlement_t required_entitlements,
                           kira_amfi_entitlement_t *out_granted) {
    if (out_granted != NULL) {
        *out_granted = KIRA_AMFI_ENT_NONE;
    }
    if (gate == NULL || gate->magic != KIRA_SIP_MAGIC || digest == NULL) {
        return KIRA_SIP_ERR_INVAL;
    }
    if ((required_entitlements & ~KIRA_AMFI_ENT_VALID_MASK) != 0ULL) {
        return KIRA_SIP_ERR_INVAL;
    }
    if (kira_sip_ct_digest_is_zero(digest)) {
        return KIRA_SIP_ERR_DENIED;
    }

    /* Full scan with constant-time compare across all slots (no early exit). */
    bool found = false;
    kira_amfi_entitlement_t granted = KIRA_AMFI_ENT_NONE;
    for (size_t i = 0u; i < KIRA_SIP_MAX_ALLOWLIST; ++i) {
        const kira_sip_allow_entry_t *e = &gate->allowlist[i];
        bool is_active = ((e->flags & KIRA_SIP_ALLOW_FLAG_ACTIVE) != 0u) &&
                         ((e->flags & KIRA_SIP_ALLOW_FLAG_REVOKED) == 0u);
        bool eq = kira_sip_ct_digest_eq(e->digest, digest);
        if (is_active && eq) {
            found = true;
            granted = e->entitlements;
        }
    }

    if (!found) {
        return KIRA_SIP_ERR_NOT_FOUND;
    }
    if (out_granted != NULL) {
        *out_granted = granted;
    }
    if ((granted & required_entitlements) != required_entitlements) {
        return KIRA_SIP_ERR_DENIED;
    }
    return KIRA_SIP_OK;
}

int kira_sip_evaluate_event(kira_sip_gate_t *gate,
                            const kira_sip_fanotify_event_t *ev,
                            uint64_t now_ms,
                            kira_sip_response_t *out_resp) {
    if (out_resp != NULL) {
        memset(out_resp, 0, sizeof(*out_resp));
        out_resp->decision = KIRA_SIP_DECISION_DENY;
        out_resp->fan_response = KIRA_FAN_DENY;
        out_resp->reason = KIRA_SIP_REASON_INVALID_INPUT;
    }
    if (gate == NULL || gate->magic != KIRA_SIP_MAGIC || ev == NULL || out_resp == NULL) {
        return KIRA_SIP_ERR_INVAL;
    }

    gate->stats.total_evals++;

    /* 1. Self-PID and dual-core worker PID bypass to prevent fanotify deadlock. */
    if (ev->pid > 0 &&
        (ev->pid == gate->self_pid || kira_sip_is_worker_pid(gate, ev->pid))) {
        out_resp->decision = KIRA_SIP_DECISION_ALLOW;
        out_resp->fan_response = KIRA_FAN_ALLOW;
        out_resp->reason = KIRA_SIP_REASON_SELF_PID_BYPASS;
        gate->stats.self_bypass_count++;
        gate->stats.total_allowed++;
        return KIRA_SIP_OK;
    }

    if (ev->core_id >= KIRA_SIP_MAX_CORES) {
        gate->stats.total_denied++;
        return KIRA_SIP_ERR_INVAL;
    }

    /* 2. Dual-core same-core reentrancy deadlock guard. */
    uint32_t core_bit = (1u << ev->core_id);
    if ((gate->active_core_mask & core_bit) != 0u) {
        out_resp->decision = KIRA_SIP_DECISION_ALLOW;
        out_resp->fan_response = KIRA_FAN_ALLOW;
        out_resp->reason = KIRA_SIP_REASON_RECURSION_BYPASS;
        gate->stats.recursion_bypass_count++;
        gate->stats.total_allowed++;
        return KIRA_SIP_OK;
    }

    gate->active_core_mask |= core_bit;

    /* 3. Fail-closed timeout & backward clock-skew check. */
    if (now_ms < ev->event_ts_ms ||
        (now_ms - ev->event_ts_ms) > (uint64_t)gate->timeout_ms) {
        out_resp->decision = KIRA_SIP_DECISION_DENY;
        out_resp->fan_response = KIRA_FAN_DENY;
        out_resp->reason = KIRA_SIP_REASON_TIMEOUT_FAIL_CLOSED;
        gate->stats.timeout_deny_count++;
        gate->stats.total_denied++;
        gate->active_core_mask &= ~core_bit;
        return KIRA_SIP_OK;
    }

    /* 4. Path normalization & protected prefix classification. */
    char norm_path[KIRA_SIP_MAX_PATH_LEN];
    if (kira_sip_normalize_path(ev->path, norm_path, sizeof(norm_path)) != KIRA_SIP_OK) {
        out_resp->decision = KIRA_SIP_DECISION_DENY;
        out_resp->fan_response = KIRA_FAN_DENY;
        out_resp->reason = KIRA_SIP_REASON_INVALID_PATH;
        out_resp->is_protected_path = true;
        gate->stats.total_denied++;
        gate->active_core_mask &= ~core_bit;
        return KIRA_SIP_OK;
    }

    bool is_protected = kira_sip_is_protected_normalized(norm_path);
    out_resp->is_protected_path = is_protected;

    /* 5. Operation-specific SIP + AMFI/fs-verity policy enforcement. */
    switch (ev->op) {
        case KIRA_SIP_OP_WRITE_PERM:
            if (is_protected &&
                !kira_sip_csr_check(gate, KIRA_CSR_ALLOW_UNRESTRICTED_FS)) {
                out_resp->decision = KIRA_SIP_DECISION_DENY;
                out_resp->fan_response = KIRA_FAN_DENY;
                out_resp->reason = KIRA_SIP_REASON_SIP_PROTECTED_PATH;
                gate->stats.sip_path_deny_count++;
                gate->stats.total_denied++;
            } else {
                out_resp->decision = KIRA_SIP_DECISION_ALLOW;
                out_resp->fan_response = KIRA_FAN_ALLOW;
                out_resp->reason = is_protected
                    ? KIRA_SIP_REASON_CSR_OVERRIDE_ALLOW
                    : KIRA_SIP_REASON_ALLOWED;
                if (is_protected) {
                    gate->stats.csr_override_allow_count++;
                }
                gate->stats.total_allowed++;
            }
            break;

        case KIRA_SIP_OP_EXEC_PERM:
        case KIRA_SIP_OP_PRE_CONTENT: {
            kira_amfi_entitlement_t req = ev->required_entitlements;
            if (ev->op == KIRA_SIP_OP_EXEC_PERM) {
                req |= KIRA_AMFI_ENT_EXEC_SIGNED;
            }
            kira_amfi_entitlement_t granted = KIRA_AMFI_ENT_NONE;
            int vrc = KIRA_SIP_ERR_NOT_FOUND;
            if (ev->has_verity_digest) {
                vrc = kira_sip_verify_digest(gate, ev->verity_digest, req, &granted);
            }
            if (vrc == KIRA_SIP_OK) {
                out_resp->decision = KIRA_SIP_DECISION_ALLOW;
                out_resp->fan_response = KIRA_FAN_ALLOW;
                out_resp->reason = KIRA_SIP_REASON_VERITY_ALLOWLIST_MATCH;
                out_resp->granted_entitlements = granted;
                gate->stats.verity_allow_count++;
                gate->stats.total_allowed++;
            } else if (kira_sip_csr_check(gate, KIRA_CSR_ALLOW_EXECUTABLE_POLICY_OVERRIDE)) {
                out_resp->decision = KIRA_SIP_DECISION_ALLOW;
                out_resp->fan_response = KIRA_FAN_ALLOW;
                out_resp->reason = KIRA_SIP_REASON_CSR_OVERRIDE_ALLOW;
                out_resp->granted_entitlements = granted;
                gate->stats.csr_override_allow_count++;
                gate->stats.total_allowed++;
            } else {
                out_resp->decision = KIRA_SIP_DECISION_DENY;
                out_resp->fan_response = KIRA_FAN_DENY;
                out_resp->reason = (vrc == KIRA_SIP_ERR_DENIED && ev->has_verity_digest)
                    ? KIRA_SIP_REASON_AMFI_ENTITLEMENT_DENY
                    : KIRA_SIP_REASON_AMFI_DIGEST_DENY;
                out_resp->granted_entitlements = granted;
                gate->stats.amfi_deny_count++;
                gate->stats.total_denied++;
            }
            break;
        }

        case KIRA_SIP_OP_READ_PERM:
            if (ev->required_entitlements != KIRA_AMFI_ENT_NONE) {
                kira_amfi_entitlement_t granted = KIRA_AMFI_ENT_NONE;
                int vrc = ev->has_verity_digest
                    ? kira_sip_verify_digest(gate, ev->verity_digest,
                                             ev->required_entitlements, &granted)
                    : KIRA_SIP_ERR_NOT_FOUND;
                if (vrc == KIRA_SIP_OK) {
                    out_resp->decision = KIRA_SIP_DECISION_ALLOW;
                    out_resp->fan_response = KIRA_FAN_ALLOW;
                    out_resp->reason = KIRA_SIP_REASON_VERITY_ALLOWLIST_MATCH;
                    out_resp->granted_entitlements = granted;
                    gate->stats.verity_allow_count++;
                    gate->stats.total_allowed++;
                } else {
                    out_resp->decision = KIRA_SIP_DECISION_DENY;
                    out_resp->fan_response = KIRA_FAN_DENY;
                    out_resp->reason = KIRA_SIP_REASON_AMFI_ENTITLEMENT_DENY;
                    gate->stats.amfi_deny_count++;
                    gate->stats.total_denied++;
                }
            } else {
                out_resp->decision = KIRA_SIP_DECISION_ALLOW;
                out_resp->fan_response = KIRA_FAN_ALLOW;
                out_resp->reason = KIRA_SIP_REASON_ALLOWED;
                gate->stats.total_allowed++;
            }
            break;

        default:
            out_resp->decision = KIRA_SIP_DECISION_DENY;
            out_resp->fan_response = KIRA_FAN_DENY;
            out_resp->reason = KIRA_SIP_REASON_INVALID_INPUT;
            gate->stats.total_denied++;
            break;
    }

    gate->active_core_mask &= ~core_bit;
    return KIRA_SIP_OK;
}

int kira_sip_enqueue_pending(kira_sip_gate_t *gate,
                             const kira_sip_fanotify_event_t *ev) {
    if (gate == NULL || gate->magic != KIRA_SIP_MAGIC || ev == NULL) {
        return KIRA_SIP_ERR_INVAL;
    }
    if (gate->pending_count >= KIRA_SIP_MAX_PENDING) {
        gate->stats.overflow_deny_count++;
        gate->stats.total_denied++;
        return KIRA_SIP_ERR_OVERFLOW;
    }
    uint32_t tail = (gate->pending_head + gate->pending_count) % KIRA_SIP_MAX_PENDING;
    gate->pending[tail] = *ev;
    gate->pending_count++;
    return KIRA_SIP_OK;
}

int kira_sip_drain_pending(kira_sip_gate_t *gate,
                           uint64_t now_ms,
                           kira_sip_response_t *out_resps,
                           size_t max_resps,
                           size_t *out_count) {
    if (out_count != NULL) {
        *out_count = 0u;
    }
    if (gate == NULL || gate->magic != KIRA_SIP_MAGIC ||
        (max_resps > 0u && out_resps == NULL)) {
        return KIRA_SIP_ERR_INVAL;
    }

    size_t processed = 0u;
    while (gate->pending_count > 0u && processed < max_resps) {
        kira_sip_fanotify_event_t ev = gate->pending[gate->pending_head];
        gate->pending_head = (gate->pending_head + 1u) % KIRA_SIP_MAX_PENDING;
        gate->pending_count--;

        (void)kira_sip_evaluate_event(gate, &ev, now_ms, &out_resps[processed]);
        processed++;
    }

    if (out_count != NULL) {
        *out_count = processed;
    }
    return KIRA_SIP_OK;
}

int kira_sip_gate_selftest(void) {
    kira_sip_gate_t gate;
    if (kira_sip_gate_init(&gate, 42, KIRA_CSR_ENFORCING_DEFAULT, 100u) != KIRA_SIP_OK) {
        return -1;
    }
    if (kira_sip_register_worker_pid(&gate, 1u, 43) != KIRA_SIP_OK) {
        return -2;
    }

    /* 1. Protected path enforcement + traversal normalization. */
    if (!kira_sip_is_protected_path("/System/Library/CoreServices") ||
        !kira_sip_is_protected_path("/usr/bin/sh") ||
        !kira_sip_is_protected_path("/boot/vmlinuz") ||
        !kira_sip_is_protected_path("/etc/kira/policy.conf") ||
        !kira_sip_is_protected_path("/tmp/../etc/kira/policy.conf") ||
        kira_sip_is_protected_path("/etc/kira_other") ||
        kira_sip_is_protected_path("/tmp/scratch")) {
        return -3;
    }

    /* 2. Protected write denied under enforcing CSR. */
    kira_sip_fanotify_event_t ev;
    kira_sip_response_t resp;
    memset(&ev, 0, sizeof(ev));
    ev.pid = 500;
    ev.core_id = 0u;
    ev.op = KIRA_SIP_OP_WRITE_PERM;
    ev.event_ts_ms = 1000ULL;
    memcpy(ev.path, "/etc/kira/sip.conf", 19u);

    if (kira_sip_evaluate_event(&gate, &ev, 1050ULL, &resp) != KIRA_SIP_OK ||
        resp.decision != KIRA_SIP_DECISION_DENY ||
        resp.fan_response != KIRA_FAN_DENY ||
        resp.reason != KIRA_SIP_REASON_SIP_PROTECTED_PATH) {
        return -4;
    }

    /* 3. Self-PID and worker-PID bypass prevents fanotify deadlock. */
    ev.pid = 42;
    if (kira_sip_evaluate_event(&gate, &ev, 9999ULL, &resp) != KIRA_SIP_OK ||
        resp.decision != KIRA_SIP_DECISION_ALLOW ||
        resp.reason != KIRA_SIP_REASON_SELF_PID_BYPASS) {
        return -5;
    }
    ev.pid = 43;
    if (kira_sip_evaluate_event(&gate, &ev, 9999ULL, &resp) != KIRA_SIP_OK ||
        resp.decision != KIRA_SIP_DECISION_ALLOW ||
        resp.reason != KIRA_SIP_REASON_SELF_PID_BYPASS) {
        return -6;
    }

    /* 4. Fail-closed timeout and backward clock skew. */
    ev.pid = 500;
    if (kira_sip_evaluate_event(&gate, &ev, 1101ULL, &resp) != KIRA_SIP_OK ||
        resp.decision != KIRA_SIP_DECISION_DENY ||
        resp.reason != KIRA_SIP_REASON_TIMEOUT_FAIL_CLOSED) {
        return -7;
    }
    if (kira_sip_evaluate_event(&gate, &ev, 999ULL, &resp) != KIRA_SIP_OK ||
        resp.decision != KIRA_SIP_DECISION_DENY ||
        resp.reason != KIRA_SIP_REASON_TIMEOUT_FAIL_CLOSED) {
        return -8;
    }

    /* 5. Constant-time fs-verity digest & AMFI entitlement allowlist. */
    uint8_t digest[KIRA_SIP_DIGEST_LEN];
    for (size_t i = 0u; i < KIRA_SIP_DIGEST_LEN; ++i) {
        digest[i] = (uint8_t)(0xA0u + (uint8_t)i);
    }
    if (kira_sip_allowlist_add(&gate, digest,
                               KIRA_AMFI_ENT_EXEC_SIGNED | KIRA_AMFI_ENT_PLATFORM_BINARY,
                               KIRA_SIP_ALLOW_FLAG_PLATFORM,
                               "/usr/bin/kira-init") != KIRA_SIP_OK) {
        return -9;
    }

    memset(&ev, 0, sizeof(ev));
    ev.pid = 600;
    ev.core_id = 1u;
    ev.op = KIRA_SIP_OP_EXEC_PERM;
    ev.event_ts_ms = 2000ULL;
    ev.required_entitlements = KIRA_AMFI_ENT_PLATFORM_BINARY;
    ev.has_verity_digest = true;
    memcpy(ev.verity_digest, digest, KIRA_SIP_DIGEST_LEN);
    memcpy(ev.path, "/usr/bin/kira-init", 19u);

    if (kira_sip_evaluate_event(&gate, &ev, 2020ULL, &resp) != KIRA_SIP_OK ||
        resp.decision != KIRA_SIP_DECISION_ALLOW ||
        resp.reason != KIRA_SIP_REASON_VERITY_ALLOWLIST_MATCH) {
        return -10;
    }

    /* Flip last byte of digest -> must fail closed. */
    ev.verity_digest[KIRA_SIP_DIGEST_LEN - 1u] ^= 0x01u;
    if (kira_sip_evaluate_event(&gate, &ev, 2020ULL, &resp) != KIRA_SIP_OK ||
        resp.decision != KIRA_SIP_DECISION_DENY ||
        resp.reason != KIRA_SIP_REASON_AMFI_DIGEST_DENY) {
        return -11;
    }

    /* 6. CSR override + one-way lock latch. */
    if (kira_sip_set_csr_config(&gate, KIRA_CSR_ALLOW_UNRESTRICTED_FS) != KIRA_SIP_OK ||
        kira_sip_lock_csr(&gate) != KIRA_SIP_OK ||
        kira_sip_set_csr_config(&gate, KIRA_CSR_ENFORCING_DEFAULT) != KIRA_SIP_ERR_LOCKED) {
        return -12;
    }

    return 0;
}
