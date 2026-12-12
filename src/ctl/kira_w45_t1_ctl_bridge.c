#include "kira_w45_t1_bridge.h"

#include <stddef.h>
#include <stdio.h>

extern int kira_seclave_vault_selftest(void);
extern int kira_firmware_recovery_selftest(void);
extern int kira_tcc_audit_selftest(void);
extern int kira_mach_voucher_selftest(void);

int kira_w45_t1_ctl_run_all(void)
{
    int failures = 0;

    if (kira_seclave_vault_selftest() != 0) {
        failures++;
    }
    if (kira_firmware_recovery_selftest() != 0) {
        failures++;
    }
    if (kira_tcc_audit_selftest() != 0) {
        failures++;
    }
    if (kira_mach_voucher_selftest() != 0) {
        failures++;
    }

    return failures;
}

int kira_w45_t1_ctl_status_json(char *buf, size_t cap)
{
    if (buf == NULL || cap < 128U) {
        return -1;
    }

    const int seclave_ok = (kira_seclave_vault_selftest() == 0);
    const int firmware_ok = (kira_firmware_recovery_selftest() == 0);
    const int tcc_ok = (kira_tcc_audit_selftest() == 0);
    const int mach_ok = (kira_mach_voucher_selftest() == 0);
    const int all_ok = (seclave_ok && firmware_ok && tcc_ok && mach_ok);

    const int written = snprintf(
        buf,
        cap,
        "{\"wave\":45,\"team\":1,\"modules\":4,"
        "\"seclave_vault\":%s,"
        "\"firmware_recovery\":%s,"
        "\"tcc_audit\":%s,"
        "\"mach_voucher\":%s,"
        "\"all_ok\":%s}",
        seclave_ok ? "true" : "false",
        firmware_ok ? "true" : "false",
        tcc_ok ? "true" : "false",
        mach_ok ? "true" : "false",
        all_ok ? "true" : "false");

    if (written < 0 || (size_t)written >= cap) {
        return -1;
    }

    return written;
}
