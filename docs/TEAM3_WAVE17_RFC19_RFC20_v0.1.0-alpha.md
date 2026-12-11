# KiraOS v0.1.0-alpha — Team 3 Wave 17 Evidence (`RFC-W19-T3` & `RFC-W20-T3`)

- **Target Release:** `v0.1.0-alpha`
- **Owner:** Team 3 (Universal Native ABI, IPC/Wire Hardening, Landlock/Waydroid Sandbox, Gaming/Vulkan Runtime)
- **Date:** 2026-12-08
- **Blueprints Closed:** `RFC-W19-T3-A`, `RFC-W19-T3-B`, `RFC-W20-T3-A`, `RFC-W20-T3-B` (strictly on `v0.1.0-alpha`)

---

## 1. 10-Subagent Wave 17 Closure Matrix

| Subagent | RFC Blueprint | Target Files | Hardening & API Closure on `v0.1.0-alpha` |
| :--- | :--- | :--- | :--- |
| **1** | `RFC-W19-T3-A` | `include/kira_dbus_bridge.h`, `src/kira_dbus_bridge.c` | Rejects duplicate D-Bus header fields, unknown flags (`> 0x07U`), `body_len > 65536U`, and `unix_fds > 16U`; enforces strict `validate_object_path()`, `validate_signature()`, explicit allowlisted portal mapping, and `kira_dbusb_stamp_peer_sender()` from `SO_PEERCRED`. |
| **2** | `RFC-W19-T3-A` | `include/kira_dbus_xml.h`, `src/kira_dbus_xml.c` | Enforces `KIRA_DXML_MAX_INPUT_BYTES` (`65536U`), rejects embedded `'\0'` and internal DTD subsets (`[...]`), fails closed on tag/attribute/entity overflow, rejects nested `<interface>`/`<method>`, and overflow-checks `dxml_parse_u32`. |
| **3** | `RFC-W19-T3-A` | `include/kira_wayland_proto.h`, `src/kira_wayland_proto.c` | Rolls back `r->pos` on `get_string`/`get_array` errors, rejects embedded NULs in strings, guards `NaN`/clamps `wl_fixed` conversions, forbids unbinding/overwriting `wl_display` (`id == 1`), enforces client `new_id` in `[2, 0xFEFFFFFFu]`, and rejects `version == 0`. |
| **4** | `RFC-W19-T3-B` | `include/kira_bus.h`, `src/kira_bus.c` | Rejects reentrant `kira_bus_reset()` with `KIRA_BUS_ERR_RECURSION_LIMIT` when `dispatch_depth > 0U` (preventing `0xFFFFFFFFU` underflow) and skips active IDs on `next_sub_id` wraparound. |
| **5** | `RFC-W19-T3-B` | `include/kira_drop.h`, `src/kira_drop.c` | Rejects leading-dot hidden files, Bidi override bytes, and space-padded reserved stems (`"CON .txt"`); adds `kira_drop_open_recv_file(dirfd, filename, &fd)` with `O_WRONLY \| O_CREAT \| O_EXCL \| O_NOFOLLOW \| O_CLOEXEC` (`0600`); verifies `transfer_id` before incrementing `crc_errors`, enforces `max_retries` on `RESUME`/offset mismatches, rejects 0-byte `DATA` frames when `remaining > 0`, and resets `running_crc_state` on `request_resume(..., 0)`. |
| **6** | `RFC-W20-T3-A` | `include/kira_landlock.h`, `src/kira_landlock.c` | Adds Linux 6.12 Landlock ABI v6 (`KIRA_LL_ABI_V6`), `KIRA_LL_SCOPE_ABSTRACT_UNIX_SOCKET`, `KIRA_LL_SCOPE_SIGNAL`, `kira_ll_abi_scope_mask()`, `kira_ll_ruleset_set_scope()`, and fail-closed `KIRA_LL_ERR_UNSUPPORTED_ABI` when `require_landlock` is set on ABI `< 5` / `< 6`. |
| **7** | `RFC-W20-T3-A` | `include/kira_waydroid.h`, `src/kira_waydroid.c` | Adds `kira_waydroid_isolation_t` (scoped `binderfs_max_nodes` `1..8`, `wl_socket_path`, `session_uid`, `split_privilege`) and `kira_waydroid_validate_isolation()` enforcing `O_NOFOLLOW`, `S_ISSOCK`, and `st_uid == session_uid`. |
| **8** | `RFC-W20-T3-B` | `include/kira_wine.h`, `src/kira_wine.c` | Adds `kira_wine_sync_mode_t` (`AUTO`, `NTSYNC`, `FSYNC`, `ESYNC`, `NONE`) and `kira_wine_probe_ntsync()` (`O_RDONLY \| O_NOFOLLOW \| O_CLOEXEC` + `S_ISCHR`), auto-negotiating `WINENTSYNC=1` with mutually exclusive fallback to `WINEFSYNC=1` / `WINEESYNC=1`. |
| **9** | `RFC-W20-T3-B` | `include/kira_shader.h`, `src/kira_shader.c` | Defines `KIRA_SHADER_REPLAY_MAX_BYTES` (`2 GiB`), `kira_shader_replay_policy_t` (`cgroup_memory_max`, `worker_timeout_ms`, `max_workers`, `prefer_gpl_dxvk`), and `kira_shader_replay_policy_validate()`, clamping on-disk `max_bytes`. |
| **10** | Gate & Evidence | `scripts/kira-security-gate.sh`, `docs/TEAM3_WAVE17_RFC19_RFC20_v0.1.0-alpha.md` | Preserves Security Gate Checks 1–45, adds **Check 46** (46a header symbol invariants + 46b `kira-pkg inspect-cert` & `kira-run --selftest` live CLI verification), and records this Wave 17 evidence summary. |

---

## 2. Security Gate Check 46 Contract

Added to `scripts/kira-security-gate.sh` immediately after Check 45 and before the final summary:

- **Check 46a (Wave 17 Header API Invariants):** Verifies `KIRA_LL_ABI_V6` in `include/kira_landlock.h`, `kira_wine_probe_ntsync` in `include/kira_wine.h`, and `KIRA_SHADER_REPLAY_MAX_BYTES` in `include/kira_shader.h`.
- **Check 46b (Runtime & Packaging CLI Verification):** Verifies `./build/kira-pkg --help | grep -q "inspect-cert"` and `./build/kira-run --selftest >/dev/null 2>&1`.

---

## 3. Verification Commands (`v0.1.0-alpha`)

```bash
# 1. Bash syntax validation of the Security Gate
BASH_ENV="" bash -n scripts/kira-security-gate.sh

# 2. Full build, QA suite, and Security Gate (Checks 1–46)
make clean && make
make qa
./scripts/kira-security-gate.sh
```

---

## 4. `v0.1.0-alpha` Scope Note

All Wave 17 changes remain strictly scoped to `v0.1.0-alpha` pure-C11 (`-std=c11 -O2 -Wall -Wextra -Werror`) userspace modules, unit/integration tests, and the regression gate; no version bump or out-of-scope subsystem changes are introduced.
