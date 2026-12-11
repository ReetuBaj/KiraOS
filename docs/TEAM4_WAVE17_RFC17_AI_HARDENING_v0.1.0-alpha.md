# KiraOS v0.1.0-alpha — Team 4 Wave 17 KiraAI Hardening Evidence

- **Version:** `v0.1.0-alpha`
- **Date:** `2026-12-08`
- **Team / Wave:** Team 4 (KiraAI, Adversarial QA & Release), Wave 17
- **RFC Closure:** `RFC-W17-T4-A`, `RFC-W17-T4-B` (100% Closed)
- **Integration Test:** `tests/test_team4_wave17_rfc17_ai_hardening.c`

## 1. Executive Summary

Team 4 Wave 17 completes 100% closure of `RFC-W17-T4-A` and `RFC-W17-T4-B` strictly on `v0.1.0-alpha`, hardening the KiraAI model registry, vector math engine, Markdown/chat renderers, JSON tool schema validator, tokenizer/chunker/search retrieval pipeline, `kira-ai --selftest` live wiring, and Security Gate Check 44.

## 2. RFC-W17-T4-A/B Closure Matrix

| Component | RFC Scope | Hardening & Verification Summary |
| --- | --- | --- |
| `kira_models` | `RFC-W17-T4-A` | Enforced `KIRA_GGUF_MAX_TENSORS` / `KIRA_GGUF_MAX_KV` caps (`1,000,000`), switched inspect/scan to `open`/`openat(..., O_RDONLY \| O_NOFOLLOW \| O_CLOEXEC)` + `fstat()` `S_ISREG` (eliminating symlink/FIFO TOCTOU), rejected control chars in filenames, and added saturating `uint64_t` math in `kira_models_estimate_memory()`. |
| `kira_vec` | `RFC-W17-T4-A` | Added double-precision `kira_vec_sqrtd()` and max-abs rescaled `kira_vec_l2_norm_d()` eliminating float32 narrowing overflow/underflow on extreme-magnitude vectors (`1e20f`, `1e-25f`), returned `0.0f` on non-finite inputs, and rejected non-finite `min_score` (`NaN`/`Inf`) with `KIRA_VEC_ERR_ARGS`. |
| `kira_md` | `RFC-W17-T4-B` | Bounded inline recursion to `KIRA_MD_MAX_INLINE_DEPTH` (`16`) and delimiter scans to `KIRA_MD_MAX_DELIM_SCAN` (`4096`), added `SIZE_MAX` allocation guards, and stripped C0/ESC/DEL control bytes against terminal escape injection. |
| `kira_chat_ui` | `RFC-W17-T4-B` | Computed dynamic CommonMark backtick fence lengths (`max(3, max_run + 1)`) in `export_markdown()`, stripped C0/ESC control bytes, guarded `writer_printf()` against `SIZE_MAX` overflow, and clamped truncations strictly on valid UTF-8 codepoint boundaries. |
| `kira_schema` | `RFC-W17-T4-B` | Capped unknown keys at `KIRA_SCHEMA_MAX_UNKNOWN_KEYS` (`256`) with `SIZE_MAX / sizeof(char *)` guard and enforced `param->max_len` during `parse_json_string()` decoding to block pre-validation string heap blowup. |
| `kira_tok` | `RFC-W17-T4-B` | Hardened BPE encode/decode bounds, explicit-stack decode depth/output caps, and malformed UTF-8/token-ID validation with zero external dependencies. |
| `kira_chunk` | `RFC-W17-T4-B` | Verified UTF-8 forward-progress chunking invariants, overlap/window bounds checks, and zero-stall splitting on adversarial multi-byte sequences. |
| `kira_search` | `RFC-W17-T4-B` | Hardened hybrid/BM25 lexical and vector score fusion against non-finite scores, empty/oversized queries, and rank-list truncation edge cases. |
| `kira-ai --selftest` | `RFC-W17-T4-A/B` | Wired Wave 17 hardened AI subsystem checks directly into `./build/kira-ai --selftest` alongside 24-tool `KiraMCP-v2` parity (`kira_io`, `kira_zram`, `kira_mem`) and `--health --json`. |
| `scripts/kira-security-gate.sh` | `RFC-W17-T4-A/B` | Added **Security Gate Check 44** verifying Wave 17 KiraAI hardening invariants across `v0.1.0-alpha` sources and binaries. |

## 3. Integration Test Matrix (`tests/test_team4_wave17_rfc17_ai_hardening.c`)

Auto-discovered by `scripts/kira-qa-suite.sh`; compiles standalone with `-std=c11 -O2 -Wall -Wextra -Werror` and zero external dependencies, using an isolated `mkdtemp()` directory cleaned up on exit.

| Test | Target Command | Verified Invariants |
| --- | --- | --- |
| **Test 1** | `./build/kira-ai --selftest` | Exits `0` within monotonic deadline and emits `SELFTEST PASS`. |
| **Test 2** | `./build/kira-ai --list-tools --json` | Exits `0`, valid RFC 8259 JSON, `"count" >= 24`, includes `"kira_io"` and `"kira_zram"`. |
| **Test 3** | `./build/kira-ai --health --json` | Exits `0`, valid RFC 8259 JSON, contains `"ok":true` or `"status"`. |
| **Test 4** | `./build/kira-ai --query "JSON:mem"` & `"JSON:zram"` | Both exit `0`, valid RFC 8259 JSON, `"ok":true`, `"tool":"kira_mem"` and `"tool":"kira_zram"`. |

## 4. Verification Commands

Standalone strict C11 syntax check:

```bash
BASH_ENV="" gcc -std=c11 -O2 -Wall -Wextra -Werror -fsyntax-only \
    tests/test_team4_wave17_rfc17_ai_hardening.c
```

Full post-wave build, QA, and security-gate verification on `v0.1.0-alpha`:

```bash
make clean && make all
make qa
bash scripts/kira-security-gate.sh
```
