#ifndef KIRA_W45_T3_BRIDGE_H
#define KIRA_W45_T3_BRIDGE_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Wave 45 Team 3 Unified Runtime Bridge
 * Coordinates:
 *   - N183 KiraRosettaBin   (kira_rosetta_bin.h)
 *   - N175 KiraSymLinkJail  (kira_symlink_jail.h)
 *   - N177 KiraDirectInput  (kira_directinput_hid.h)
 *   - N180 KiraNetTDIQuic   (kira_net_tdi_quic.h)
 *
 * Pure ISO C11, zero static .bss, zero heap allocations.
 */

int kira_w45_t3_run_selftest(void);
int kira_w45_t3_status_json(char *buf, size_t cap);
int kira_w45_t3_redteam_json(char *buf, size_t cap);

#ifdef __cplusplus
}
#endif

#endif /* KIRA_W45_T3_BRIDGE_H */
