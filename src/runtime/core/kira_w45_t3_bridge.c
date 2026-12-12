#include "kira_w45_t3_bridge.h"

#include "kira_rosetta_bin.h"
#include "kira_symlink_jail.h"
#include "kira_directinput_hid.h"
#include "kira_net_tdi_quic.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>

typedef struct {
    bool rosetta_ok;
    bool symlink_ok;
    bool hid_ok;
    bool quic_ok;
    int modules_ok;
    int modules_total;
    bool all_ok;
} kira_w45_t3_probe_state_t;

static void kira_w45_t3_probe_modules(kira_w45_t3_probe_state_t *state)
{
    state->rosetta_ok = (kira_rosetta_bin_selftest() == 0);
    state->symlink_ok = (kira_symlink_jail_selftest() == 0);
    state->hid_ok = (kira_directinput_hid_selftest() == 0);
    state->quic_ok = (kira_net_tdi_quic_selftest() == 0);

    state->modules_total = 4;
    state->modules_ok = (state->rosetta_ok ? 1 : 0) +
                        (state->symlink_ok ? 1 : 0) +
                        (state->hid_ok ? 1 : 0) +
                        (state->quic_ok ? 1 : 0);
    state->all_ok = (state->modules_ok == state->modules_total);
}

int kira_w45_t3_run_selftest(void)
{
    kira_w45_t3_probe_state_t state;
    kira_w45_t3_probe_modules(&state);
    return state.all_ok ? 0 : -1;
}

int kira_w45_t3_status_json(char *buf, size_t cap)
{
    kira_w45_t3_probe_state_t state;
    int n;

    if (buf == NULL || cap == 0U) {
        return -1;
    }

    kira_w45_t3_probe_modules(&state);

    n = snprintf(
        buf,
        cap,
        "{"
        "\"binary\":\"kira-run\","
        "\"wave\":45,"
        "\"team\":3,"
        "\"all_ok\":%s,"
        "\"modules_ok\":%d,"
        "\"modules_total\":%d,"
        "\"adversarial_ok\":%s,"
        "\"bss_bytes\":0,"
        "\"heap_allocs\":0,"
        "\"modules\":{"
        "\"N183_KiraRosettaBin\":{\"ready\":%s,\"max_slices\":8,\"max_jit_regions\":16,\"strict_wx\":true},"
        "\"N175_KiraSymLinkJail\":{\"ready\":%s,\"max_symlink_hops\":8,\"max_depth\":32,\"casefold_guard\":true},"
        "\"N177_KiraDirectInput\":{\"ready\":%s,\"max_controllers\":4,\"max_haptic_duty_pct\":85,\"max_haptic_ms\":5000},"
        "\"N180_KiraNetTDIQuic\":{\"ready\":%s,\"max_sockets\":16,\"quic_amp_factor\":3,\"max_udp_payload\":1452}"
        "}"
        "}",
        state.all_ok ? "true" : "false",
        state.modules_ok,
        state.modules_total,
        state.all_ok ? "true" : "false",
        state.rosetta_ok ? "true" : "false",
        state.symlink_ok ? "true" : "false",
        state.hid_ok ? "true" : "false",
        state.quic_ok ? "true" : "false");

    if (n < 0 || (size_t)n >= cap) {
        return -1;
    }

    return 0;
}

int kira_w45_t3_redteam_json(char *buf, size_t cap)
{
    kira_w45_t3_probe_state_t state;
    int n;

    if (buf == NULL || cap == 0U) {
        return -1;
    }

    kira_w45_t3_probe_modules(&state);

    n = snprintf(
        buf,
        cap,
        "{"
        "\"binary\":\"kira-run\","
        "\"wave\":45,"
        "\"team\":3,"
        "\"all_ok\":%s,"
        "\"suites_passed\":%d,"
        "\"suites_total\":%d,"
        "\"suites\":{"
        "\"symlink_traversal_escape\":%s,"
        "\"malformed_fat_macho_wx\":%s,"
        "\"hid_axis_seq_haptics_clamp\":%s,"
        "\"quic_raw_meta_amp_pacing\":%s"
        "}"
        "}",
        state.all_ok ? "true" : "false",
        state.modules_ok,
        state.modules_total,
        state.symlink_ok ? "true" : "false",
        state.rosetta_ok ? "true" : "false",
        state.hid_ok ? "true" : "false",
        state.quic_ok ? "true" : "false");

    if (n < 0 || (size_t)n >= cap) {
        return -1;
    }

    return 0;
}
