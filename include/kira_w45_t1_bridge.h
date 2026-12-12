#ifndef KIRA_W45_T1_BRIDGE_H
#define KIRA_W45_T1_BRIDGE_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Execute all 6 Wave 45 Team 1 live init selftests without short-circuiting.
 *
 * Returns 0 if all 6 selftests pass, or a positive failure count (1..6) if any
 * selftest fails.
 */
int kira_w45_t1_init_run_all(void);

/**
 * Execute all 4 Wave 45 Team 1 CLI-facing selftests without short-circuiting.
 *
 * Returns 0 if all 4 CLI-facing selftests pass, or a positive failure count
 * if any selftest fails.
 */
int kira_w45_t1_ctl_run_all(void);

/**
 * Format a bounds-checked JSON status summary for Wave 45 Team 1 into buf.
 *
 * Returns the number of bytes written (excluding the NUL terminator) on
 * success, or -1 if buf is NULL, cap is insufficient, or formatting fails.
 */
int kira_w45_t1_ctl_status_json(char *buf, size_t cap);

#ifdef __cplusplus
}
#endif

#endif /* KIRA_W45_T1_BRIDGE_H */
