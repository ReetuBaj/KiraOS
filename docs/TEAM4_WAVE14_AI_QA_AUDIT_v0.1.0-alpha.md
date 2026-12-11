# KiraOS v0.1.0-alpha — Team 4 Wave 14 AI & QA Audit

- **Version:** `v0.1.0-alpha`
- **Date:** `2026-12-08`
- **Team / Wave:** Team 4 (KiraAI, Adversarial QA & Release), Wave 14
- **Audit Test:** `tests/test_team4_wave14_fd_inspect_ai_audit.c`

## 1. Wave 14 Architecture & Wiring Summary

Team 4 Wave 14 closes the end-to-end zero-copy GGUF model inspection path between `kira-ctl` and the non-blocking `kira-ai` daemon over `AF_UNIX` `SCM_RIGHTS` file-descriptor passing, while validating live `kira_mem` telemetry and adversarial file-handling invariants:

1. **Client-Side FD Open & `SCM_RIGHTS` Dispatch (`src/kira_ctl_main.c`):**
   - `kira-ctl ai-inspect <sock_path> <gguf_path> [--json]` opens `<gguf_path>` with `O_RDONLY | O_NOFOLLOW | O_CLOEXEC | O_NONBLOCK`, verifies `fstat(fd)` + `S_ISREG(st.st_mode)`, sends `"FD_INSPECT\n"` along with the validated FD via `kira_ipc_request_fd()`, and closes its local descriptor immediately after the IPC round trip.
   - Emits structured JSON errors (`{"ok":false,"error":...}`) and returns exit code `1` on open failure (including `ELOOP` for symlinks), non-regular files, IPC errors, or daemon-reported `"ok":false` responses.
2. **Daemon-Side `FD_INSPECT` & `kira_gguf_open_mmap_fd()` (`src/kira_ai.c`, `src/kira_gguf.c`):**
   - `kira-ai --daemon <sock_path>` serves concurrent clients over a non-blocking `poll()` event loop with `0600` socket permissions and `SO_PEERCRED` peer checks.
   - Received `SCM_RIGHTS` descriptors are inspected via `kira_gguf_open_mmap_fd()`, which duplicates the FD with `F_DUPFD_CLOEXEC`, re-verifies `fstat()` + `S_ISREG()`, bounds header parsing, and maps/parses GGUF v2/v3 metadata without trusting client-supplied filesystem paths.
3. **Live `JSON:mem` Telemetry (`src/kira_ai.c`):**
   - `./build/kira-ai --query "JSON:mem"` routes through `kira_mcp_route()` to `kira_mem`, emitting RFC 8259 JSON-RPC 2.0 responses containing live `/proc/meminfo`, load average, process count, `Committed_AS=`, `CommitLimit=`, `psi_some10=`, and `pgmajfault=` telemetry.

## 2. Adversarial Hardening Closures

| Attack / Failure Vector | Mitigation Implemented | Verification Coverage |
| --- | --- | --- |
| Symlink / TOCTOU swap on GGUF inspection path | Client opens with `O_RDONLY \| O_NOFOLLOW \| O_CLOEXEC \| O_NONBLOCK` and passes the pinned FD via `SCM_RIGHTS` instead of a path string | Test 2 (`test2_symlink_rejected_onofollow`) asserts non-zero exit + `{"ok":false}` |
| Non-regular files (FIFO, device, pipe, directory) | `fstat()` + `S_ISREG()` enforced on both client (`kira-ctl`) and server (`kira_gguf_open_mmap_fd`) | Covered in `test_gguf.c` (`test_open_mmap_fd`) and `kira_ctl_main.c` |
| Corrupt / non-GGUF payloads | Magic/version/truncation validation rejects invalid headers cleanly without FD or `mmap` leaks | Test 3 (`test3_corrupt_non_gguf_rejected`) asserts non-zero exit + `{"ok":false}` |
| Orphan daemon / leaked temp socket on test abort | `SIGTERM` + bounded `waitpid()` with `SIGKILL` fallback registered via `atexit()`, plus explicit `unlink()` assertions | `stop_daemon_and_cleanup()` + post-cleanup `ENOENT` checks in `main()` |

## 3. Wave 14 Integration Test Matrix (`tests/test_team4_wave14_fd_inspect_ai_audit.c`)

Auto-discovered by `scripts/kira-qa-suite.sh`; compiles standalone with `-std=c11 -O2 -Wall -Wextra -Werror -Iinclude` and zero extra `.c` source files.

| Test | Command / Target | Key Assertions |
| --- | --- | --- |
| **Test 1** | `./build/kira-ai --daemon <tmp_sock>` + `./build/kira-ctl ai-inspect <tmp_sock> <valid_gguf_v3> --json` | Exit `0`, strict RFC 8259 JSON, `"ok":true`, `"gguf_version":3` |
| **Test 2** | `./build/kira-ctl ai-inspect <tmp_sock> <symlink_to_gguf> --json` | Non-zero exit (`O_NOFOLLOW` rejection), valid JSON, `"ok":false` |
| **Test 3** | `./build/kira-ctl ai-inspect <tmp_sock> <corrupt_file> --json` | Non-zero exit, valid JSON, `"ok":false` |
| **Test 4** | `./build/kira-ai --query "JSON:mem"` | Exit `0`, valid JSON ending with `}`, `"ok":true`, `"tool":"kira_mem"`, `"Committed_AS="` |
| **Cleanup** | `SIGTERM` + `waitpid()` + `unlink()` | Daemon reaped cleanly; temp socket, valid GGUF, symlink, and corrupt file all absent (`ENOENT`) |

## 4. Verification Commands

Standalone C11 strict compilation check (verified clean with zero warnings):

```bash
gcc -std=c11 -O2 -Wall -Wextra -Werror -Iinclude \
    tests/test_team4_wave14_fd_inspect_ai_audit.c -o ./build/t_w14 && rm -f ./build/t_w14
```

Full post-wave build, QA, benchmark, and security-gate verification (run after all Wave 14 subagent edits land):

```bash
make clean && make all
./build/test_team4_wave14_fd_inspect_ai_audit
make qa
make bench
bash scripts/kira-security-gate.sh
```
