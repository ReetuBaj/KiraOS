# KiraOS v0.1.0-alpha — Team 1 Wave 2: Live Core Daemons Specification

- **Target Release:** `v0.1.0-alpha`
- **Owner:** Team 1 (Core Kernel, Security, Init, IPC, Package & Runtime Daemons)
- **Date:** 2026-12-07
- **Preceding Baseline:** `docs/TEAM1_CORE_HARDENING_v0.1.0-alpha.md` (Wave 1 audit closures)
- **Scope:** Exact CLI and protocol contracts added in Team 1 Wave 2 across `kira-init`, `kira-ctl`, `kira-pkg`, and `kira-run`. Strictly scoped to `v0.1.0-alpha` capabilities; no unimplemented features or inflated release claims.

---

## 1. `kira-init` — Live Service Supervision & `AF_UNIX` Control Protocol

**Source:** `src/kira_init.c` (with `include/kira_ipc.h` / `src/kira_ipc.c`)

### CLI Contract

```text
kira-init --supervise <sock_path> [--spawn-ai <ai_sock>]
```

- `--supervise <sock_path>`: Starts `kira-init` in non-PID-1 live supervisor mode, binding an `AF_UNIX` `SOCK_STREAM` control socket at `<sock_path>` (subject to `sockaddr_un.sun_path` length validation; stale socket files at `<sock_path>` are unlinked before `bind()`). Existing PID-1 boot mode and `--selftest` mode remain unchanged.
- `--spawn-ai <ai_sock>` *(optional)*: Registers and launches `kira-ai --daemon <ai_sock>` as a live supervised child process under the supervisor instance.
- **Process Lifecycle & Signal Handling:**
  - Children are spawned via `fork()` + `setsid()` + `execv()` and reaped with `EINTR`-safe `waitpid()`.
  - Critical supervised services restart with capped exponential backoff (`1s, 2s, 4s, 8s, 16s, 30s`, max `10` restarts per service).
  - On `SIGTERM`, `SIGINT`, or a `stop` control request, the supervisor sends `SIGTERM` to live children, reaps them, closes and unlinks `<sock_path>`, and exits `0`.

### `AF_UNIX` Control Protocol

Clients send a single plain-text command over `AF_UNIX` stream socket `<sock_path>` (compatible with `kira_ipc_request()`, which sends the command and half-closes the write side via `shutdown(fd, SHUT_WR)`). The supervisor responds with a single UTF-8 JSON document and closes the connection.

| Command | Behavior | Response Contract (JSON) |
| :--- | :--- | :--- |
| `list` | Enumerates all registered supervised services and their live state. | JSON object/array containing each service's `name`, `binary`, `pid` (`-1` if not running), `running` (`true`/`false`), `restarts`, and `backoff_sec`. |
| `status` | Returns overall supervisor health and summary counters. | JSON object containing `version` (`"0.1.0-alpha"`), supervisor `pid`, `socket`, total/running service counts, and service summary. |
| `stop` | Initiates graceful supervisor shutdown (`SIGTERM` to children + socket unlink). | JSON acknowledgment (`"status":"stopping"` / `"ok":true`) written before teardown begins. |
| *Other / empty* | Rejects unrecognized commands without affecting supervised children. | JSON error object (`"error":"unknown command"`) with safe escaping. |

---

## 2. `kira-ctl` — Service Inspection & Native C11 HTTP/1.1 Telemetry Bridge

**Source:** `src/kira_ctl_main.c`

### CLI Contract

```text
kira-ctl services <init_sock> [--json]
kira-ctl serve-http <port>
```

#### `kira-ctl services <init_sock>`
- Connects to a running `kira-init --supervise <init_sock>` control socket using `kira_ipc_request()` (2 s `SO_RCVTIMEO`/`SO_SNDTIMEO` bounds, `MSG_NOSIGNAL`).
- Queries the supervisor's `list` / `status` JSON endpoint and renders live service state to `stdout` (human-readable table by default, or raw/structured JSON with `--json`).
- Returns non-zero (`1`) if `<init_sock>` is missing, unreachable, exceeds `sun_path` bounds, or returns an error.

#### `kira-ctl serve-http <port>`
- Starts a native C11 POSIX-socket HTTP/1.1 JSON telemetry server bound to loopback (`127.0.0.1:<port>`) with `SO_REUSEADDR`, `SIGPIPE` ignored, bounded request header reads, and per-client socket timeouts.
- Rejects invalid port numbers (`<= 0` or `> 65535`) with exit code `1`.

### HTTP/1.1 Route & Security Contract

All responses include `Content-Type: application/json`, `Content-Length`, and `Connection: close`.

| Method & Path | Status | Response Payload |
| :--- | :--- | :--- |
| `GET /api/health` | `200 OK` | Liveness and build identity (`version: "0.1.0-alpha"`, `status: "ok"`). |
| `GET /api/status` | `200 OK` | Live host telemetry: kernel (`uname`), online CPU count, total RAM (`ram_gib` from `/proc/meminfo`), Vulkan ICD count/preferred ICD, and `/proc/self/maps` W^X summary (aligned with `kira-ctl status --json`). |
| `GET /api/security` | `200 OK` | Live `/proc/self/maps` W^X audit (`wx_clean`, `wx_violations`, `vm_regions`) plus host kernel sysctls (`kptr_restrict`, `unprivileged_bpf_disabled`) and overall `status` (`"PASS"`/`"FAIL"`, aligned with `kira-ctl security-audit --json`). |
| Path traversal (`..`, `%2e%2e`, backslashes, NULs) or any unknown path | `404 Not Found` | `{"error":"not found"}` — strict allowlist routing; no filesystem static serving. |
| Unsupported HTTP method (non-`GET`) | `405 Method Not Allowed` (or `404`) | JSON error body; connection closed cleanly. |

---

## 3. `kira-pkg` — Ed25519 Trust-Root Pinning & Package Removal

**Source:** `src/kira_pkg.c` (with `include/kira_ed25519.h`, `include/kira_crypto.h`)

### CLI Contract

```text
kira-pkg keygen <dir>
kira-pkg --pack <app_id> <in> <out.kira> [--key <priv>]
kira-pkg --verify <file.kira> [--pubkey <pub>]
kira-pkg install <bundle.kira> <store_root> [--pubkey <pub>]
kira-pkg remove <app_id> <store_root>
```

### Key Generation & Trust-Root Pinning Semantics

- **`keygen <dir>`:**
  - Creates `<dir>` if needed and generates a fresh 32-byte (`KIRA_ED25519_SEED_SIZE`) Ed25519 private seed from OS entropy (`/dev/urandom` / `getrandom()`), deriving the corresponding 32-byte (`KIRA_ED25519_PUBLIC_KEY_SIZE`) RFC 8032 public key via `kira_ed25519_derive_public()`.
  - Writes the private key (`0600` permissions) and public key (`0644` permissions) into `<dir>` and wipes key material from memory with `kira_secure_zero()`.
- **`--key <priv>` (signing):**
  - Reads the 32-byte Ed25519 private seed from `<priv>` instead of the built-in development fallback seed.
  - Derives `hdr.pubkey[32]`, computes SHA-256 over the payload into `hdr.sha256[32]`, signs the header prefix `[magic..pubkey]` into `hdr.sig[64]`, and zeroes the in-memory seed immediately after signing.
  - Fails with non-zero exit status if `<priv>` is unreadable or not exactly 32 bytes.
- **`--pubkey <pub>` (trust-root pinning on `--verify` and `install`):**
  - Reads the expected 32-byte Ed25519 public key from `<pub>`.
  - Enforces all v2 bundle integrity checks (magic `"KIRA"`, version `2`, valid `app_id`, exact payload size with trailing-byte rejection, constant-time SHA-256 payload check, RFC 8032 Ed25519 signature verification) **and** verifies `kira_ct_memcmp(hdr.pubkey, pinned_pubkey, 32) == 0`.
  - Rejects any bundle signed by a different key—even if the bundle's embedded signature is mathematically valid—preventing self-signed untrusted package injection.
- **`remove <app_id> <store_root>`:**
  - Validates `<app_id>` against the strict character/traversal allowlist (`[A-Za-z0-9._-]`, non-empty, no leading `.`, no `..`, `< 48` bytes).
  - Removes `<store_root>/active/<app_id>`, `<store_root>/prev/<app_id>`, and the package's slot directory tree `<store_root>/slots/<app_id>`.
  - Returns `0` on clean removal and non-zero if `<app_id>` is invalid or not present in `<store_root>`.

---

## 4. `kira-run` — Security Profile Selection

**Source:** `src/kira_run.c` (with `include/kira_landlock.h`, `src/kira_landlock.c`)

### CLI Contract

```text
kira-run --profile <strict|gaming|network> --exec <elf> [args...]
kira-run --profile <strict|gaming|network> --plan <target> [--json]
```

- `--profile <name>` selects the sandbox policy profile applied to Landlock policy construction and `seccomp-BPF` syscall filtering.
- If `--profile` is omitted, `kira-run` defaults to `strict`.
- Any unrecognized profile value is rejected immediately with an error to `stderr` and exit code `1` (no silent fallback).

### Profile Policy Matrix (`v0.1.0-alpha`)

| Profile | Landlock Filesystem & Network Policy | `seccomp-BPF` & Privilege Posture | Intended Workload |
| :--- | :--- | :--- | :--- |
| **`strict`** *(default)* | Read-only access to `/usr`, `/lib`, `/lib64`, `/system/bin`, `/var/lib/kira/sandbox`, and binary/build dir (`KIRA_APP_SANDBOX` override supported); default-deny writes and `..` traversal; no network rule grants. | `PR_SET_NO_NEW_PRIVS` + `KIRA_AUDIT_ARCH` check + full 12-syscall deny list returning `EPERM` (`ptrace`, `mount`, `umount2`, `reboot`, `kexec_load`, `init_module`, `finit_module`, `unshare`, `setns`, `bpf`, `chroot`, `process_vm_writev`). | CLI tools, `.kira` native utilities, untrusted ELF64 binaries. |
| **`gaming`** | Extends `strict` read-only base with GPU/render/display/audio and prefix/shader paths (e.g., `/dev/dri`, Vulkan ICD dirs, Wayland/PipeWire runtime paths, Wine/Proton prefix root) while still blocking sensitive host paths (`/etc/shadow`, traversal). | Retains `PR_SET_NO_NEW_PRIVS`, `KIRA_AUDIT_ARCH` verification, and core kernel-exploitation syscall blocks (`mount`, `umount2`, `reboot`, `kexec_load`, `init_module`, `finit_module`, `bpf`, `chroot`, `process_vm_writev`). | Vulkan/DXVK/VKD3D-Proton and Wine64 gaming workloads. |
| **`network`** | Extends `strict` with network-client config read paths (e.g., `/etc/resolv.conf`, `/etc/hosts`, `/etc/ssl/certs`) and Landlock ABI v4+ TCP client/connect policy rules, while keeping host filesystem writes confined. | Retains `PR_SET_NO_NEW_PRIVS`, `KIRA_AUDIT_ARCH` verification, and the 12-syscall high-risk kernel deny list returning `EPERM`. | Networked native apps, MCP clients, isolated Chromium PWAs. |

---

## 5. Honest Scope & Known Limitations (`v0.1.0-alpha`)

1. **Loopback-Only Telemetry Bridge:** `kira-ctl serve-http <port>` is an unencrypted HTTP/1.1 loopback bridge (`127.0.0.1`) for local shell panels, QA harnesses, and diagnostics. It does not provide TLS, mTLS, or bearer-token authentication and must not be exposed on untrusted network interfaces.
2. **Local Socket Access Control:** `kira-init --supervise <sock_path>` relies on Unix filesystem permissions on `<sock_path>`. `SO_PEERCRED` UID/GID ACL checks and multi-role RBAC are not yet implemented in `v0.1.0-alpha`.
3. **Single-Key Pinning vs. Fleet PKI:** `kira-pkg` supports explicit keypair generation (`keygen`) and pinned public-key verification (`--pubkey`), closing the Wave 1 self-signed verification gap. Multi-key trust directories (`/etc/kira/keys/*.pub`), key rotation policies, and revocation lists remain post-alpha release-engineering work.
4. **Landlock Policy Evaluation vs. Kernel Enforcement:** `kira-run --profile` enforces live kernel `PR_SET_NO_NEW_PRIVS` + `seccomp-BPF` inside the forked child and validates execution paths against `kira_landlock.c` rulesets before `execv()`. Full kernel-side `landlock_create_ruleset()` / `landlock_restrict_self()` syscall enforcement across all child I/O and full user/mount/net namespace setup remain staged for post-`v0.1.0-alpha` waves.
