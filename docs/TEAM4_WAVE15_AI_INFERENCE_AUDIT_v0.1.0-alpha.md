# KiraOS v0.1.0-alpha — Team 4 Wave 15 AI & Inference Audit

- **Version:** `v0.1.0-alpha`
- **Date:** `2026-12-08`
- **Team / Wave:** Team 4 (KiraAI, Adversarial QA & Release), Wave 15
- **Audit Test:** `tests/test_team4_wave15_mcp24_inference_audit.c`

## 1. Wave 15 Summary: 24-Tool KiraMCP-v2

Team 4 Wave 15 expands the KiraAI `KiraMCP-v2` tool registry from 22 to **24 tools** by wiring live block-I/O and compressed-RAM telemetry endpoints across both direct CLI queries (`kira-ai --query`) and the non-blocking `AF_UNIX` daemon (`kira-ai --daemon <sock>` queried via `kira-ctl ai`):

1. **`kira_io` (`JSON:io`):** Exposes live disk/block I/O telemetry in RFC 8259 JSON-RPC 2.0 format (`"ok":true`, `"tool":"kira_io"`).
2. **`kira_zram` (`JSON:zram`):** Exposes live ZRAM swap/compression telemetry in RFC 8259 JSON-RPC 2.0 format (`"ok":true`, `"tool":"kira_zram"`, including `zram_pressure=` state reporting).
3. **Discovery & IPC Parity:** `./build/kira-ai --list-tools --json` advertises all 24 `KiraMCP-v2` tools (including `"kira_io"` and `"kira_zram"`), and `kira-ctl ai <sock> "JSON:io"` / `kira-ctl ai <sock> "JSON:zram"` return parity JSON payloads over `AF_UNIX`.

## 2. Seven Inference-Kernel Adversarial Audits

Wave 15 audits seven core local-inference kernels in `src/` against malformed inputs, integer overflows, out-of-bounds indexing, non-finite floating-point propagation, and resource leaks:

| # | Inference Kernel | Adversarial Vectors Audited |
| --- | --- | --- |
| 1 | `src/kira_gemm.c` | Zero/negative/overflowing matrix dimensions (`M`, `N`, `K`), NULL operand pointers, stride/buffer bounds |
| 2 | `src/kira_quant_q4k.c` | Truncated Q4_K super-block streams, unaligned block counts, NaN/Inf scale factors, dequantization bounds |
| 3 | `src/kira_flash_attn.c` | Zero sequence/head lengths, softmax `exp()` overflow/NaN stability, causal mask & scratch-buffer bounds |
| 4 | `src/kira_rope.c` | Odd/zero head dimensions, out-of-range position indices, extreme frequency bases (`theta <= 0` / NaN) |
| 5 | `src/kira_paged_kv_quant.c` | Page-table exhaustion, invalid block/slot IDs, quantized KV scale edge cases, clean teardown without leaks |
| 6 | `src/kira_moe_router.c` | Invalid `top_k > num_experts`, zero experts, all-NaN/-Inf gating logits, probability normalization invariants |
| 7 | `src/kira_spec_decode.c` | Draft/target vocab mismatch, zero/oversized draft length, invalid probability distributions, acceptance-loop bounds |

## 3. Security Gate Check 37

`scripts/kira-security-gate.sh` Check 37 validates the Wave 15 `KiraMCP-v2` surface on the compiled binaries:

- Verifies `./build/kira-ai --list-tools --json` exits `0`, emits valid JSON, and advertises `"kira_io"` and `"kira_zram"`.
- Verifies `./build/kira-ai --query "JSON:io"` and `./build/kira-ai --query "JSON:zram"` exit `0` and return valid JSON with `"ok":true` and expected tool/telemetry fields (`"tool":"kira_io"`, `"tool":"kira_zram"`, `zram_pressure=`).

## 4. Wave 15 Integration Test Matrix (`tests/test_team4_wave15_mcp24_inference_audit.c`)

Auto-discovered by `scripts/kira-qa-suite.sh`; compiles standalone with `-std=c11 -O2 -Wall -Wextra -Werror -Iinclude` and zero extra `.c` source files.

| Test | Command / Target | Key Assertions |
| --- | --- | --- |
| **Test 1** | `./build/kira-ai --list-tools --json` | Exit `0`, valid RFC 8259 JSON, `"kira_io"` and `"kira_zram"` present |
| **Test 2** | `./build/kira-ai --query "JSON:io"` | Exit `0`, valid JSON ending with `}`, `"ok":true`, `"tool":"kira_io"` |
| **Test 3** | `./build/kira-ai --query "JSON:zram"` | Exit `0`, valid JSON ending with `}`, `"ok":true`, `"tool":"kira_zram"`, `"zram_pressure="` |
| **Test 4** | `./build/kira-ai --daemon <tmp_sock>` + `./build/kira-ctl ai <tmp_sock> "JSON:io"` & `"JSON:zram"` | Socket readiness probe, exit `0`, valid JSON, `"ok":true` on both queries, clean `SIGTERM` + `waitpid()` termination and socket `unlink()` (`ENOENT`) |

## 5. Verification Commands

Standalone strict C11 compilation check (zero warnings):

```bash
gcc -std=c11 -O2 -Wall -Wextra -Werror -Iinclude \
    tests/test_team4_wave15_mcp24_inference_audit.c -o ./build/t_w15 && rm -f ./build/t_w15
```

Full post-wave build, QA, benchmark, and security-gate verification (run after all Wave 15 subagent edits land):

```bash
make clean && make all
./build/test_team4_wave15_mcp24_inference_audit
make qa
make bench
bash scripts/kira-security-gate.sh
```
