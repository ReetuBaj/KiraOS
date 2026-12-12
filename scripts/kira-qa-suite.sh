#!/usr/bin/env bash
set -u
ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT_DIR" || exit 1

QA_LOG_DIR="$(mktemp -d "${TMPDIR:-/tmp}/kira_qa_XXXXXX")"
QA_OUT_LOG="$QA_LOG_DIR/out.log"
mkdir -p "$ROOT_DIR/build"
QA_BIN_DIR="$ROOT_DIR/build/.qa_run_$$"
mkdir -p "$QA_BIN_DIR"

cleanup_qa() {
    rm -rf "${QA_LOG_DIR:-}" "${QA_BIN_DIR:-}"
}
trap cleanup_qa EXIT INT TERM

PASS=0
FAIL=0
ROWS=()

run_check() {
    local name="$1"
    shift
    local t0 t1 dur
    t0=$(date +%s%3N)
    if "$@" >"$QA_OUT_LOG" 2>&1; then
        t1=$(date +%s%3N)
        dur=$((t1 - t0))
        PASS=$((PASS + 1))
        ROWS+=("$(printf " %-38s | PASS   | %-10s | exit 0" "$name" "${dur}ms")")
    else
        local rc=$?
        t1=$(date +%s%3N)
        dur=$((t1 - t0))
        FAIL=$((FAIL + 1))
        ROWS+=("$(printf " %-38s | FAIL   | %-10s | exit %d" "$name" "${dur}ms" "$rc")")
        echo "  [FAIL] $name (exit $rc)"
        sed 's/^/    | /' "$QA_OUT_LOG"
    fi
}

echo "KiraOS v0.1.0-alpha QA Harness — Workspace: $ROOT_DIR"
run_check "bash -n scripts/kira-build-iso.sh" bash -n "$ROOT_DIR/scripts/kira-build-iso.sh"
run_check "bash -n scripts/kira-install.sh" bash -n "$ROOT_DIR/scripts/kira-install.sh"
run_check "bash -n scripts/kira-bench.sh" bash -n "$ROOT_DIR/scripts/kira-bench.sh"
run_check "bash -n scripts/kira-live-demo.sh" bash -n "$ROOT_DIR/scripts/kira-live-demo.sh"
run_check "bash -n scripts/kira-release-pack.sh" bash -n "$ROOT_DIR/scripts/kira-release-pack.sh"
run_check "bash -n scripts/kira-rootfs-bundle.sh" bash -n "$ROOT_DIR/scripts/kira-rootfs-bundle.sh"
run_check "bash -n scripts/kira-wine-prefix.sh" bash -n "$ROOT_DIR/scripts/kira-wine-prefix.sh"
run_check "bash -n scripts/kira-qemu-boot.sh" bash -n "$ROOT_DIR/scripts/kira-qemu-boot.sh"
run_check "bash -n scripts/kira-core-daemon-demo.sh" bash -n "$ROOT_DIR/scripts/kira-core-daemon-demo.sh"
run_check "bash -n scripts/kira-supervisor-live-demo.sh" bash -n "$ROOT_DIR/scripts/kira-supervisor-live-demo.sh"
run_check "bash -n scripts/kira-proton-launch.sh" bash -n "$ROOT_DIR/scripts/kira-proton-launch.sh"
run_check "bash -n scripts/kira-waydroid-bridge.sh" bash -n "$ROOT_DIR/scripts/kira-waydroid-bridge.sh"
run_check "bash -n scripts/kira-pwa-launch.sh" bash -n "$ROOT_DIR/scripts/kira-pwa-launch.sh"
run_check "bash -n scripts/kira-initramfs-stage.sh" bash -n "$ROOT_DIR/scripts/kira-initramfs-stage.sh"
run_check "bash -n scripts/kira-apk-inspect.sh" bash -n "$ROOT_DIR/scripts/kira-apk-inspect.sh"
run_check "bash -n scripts/kira-shader-cache.sh" bash -n "$ROOT_DIR/scripts/kira-shader-cache.sh"
run_check "bash -n scripts/kira-shell-screenshot.sh" bash -n "$ROOT_DIR/scripts/kira-shell-screenshot.sh"
run_check "bash -n scripts/kira-security-gate.sh" bash -n "$ROOT_DIR/scripts/kira-security-gate.sh"
run_check "bash -n scripts/kira-qa-suite.sh" bash -n "$ROOT_DIR/scripts/kira-qa-suite.sh"
run_check "scripts/kira-security-gate.sh" bash "$ROOT_DIR/scripts/kira-security-gate.sh"
run_check "node --check kira-shell JS" bash -c 'set -e; NODE_BIN="$(command -v node || echo /home/spark/toolchain/tools/node/bin/node)"; for f in "$1/shell/server/kira_bridge.mjs" "$1/scripts/kira-shell-capture.mjs" "$1"/shell/public/js/*.js; do "$NODE_BIN" --check "$f"; done' _ "$ROOT_DIR"
run_check "scripts/kira-install.sh --dry-run" bash "$ROOT_DIR/scripts/kira-install.sh" --dry-run
run_check "make test" make -C "$ROOT_DIR" test

declare -A KIRA_SRC_MAP=()
while IFS= read -r _sp; do
    KIRA_SRC_MAP["$(basename "$_sp")"]="$_sp"
done < <(find "$ROOT_DIR/src" -type f -name '*.c')

for t in "$ROOT_DIR"/tests/*/test_*.c "$ROOT_DIR"/tests/test_*.c; do
    [ -f "$t" ] || continue
    base="$(basename "$t" .c)"
    mod="${base#test_}"
    src="${KIRA_SRC_MAP["kira_${mod}.c"]:-}"
    bin="$QA_BIN_DIR/${base}"
    if [ -f "$src" ]; then
        extra_srcs=""
        if [[ "$base" == "test_drm_atomic_ioctl" ]]; then
            extra_srcs="'$ROOT_DIR/src/compositor/kira_drm_atomic.c' '$ROOT_DIR/src/compositor/kira_wayland_frac.c'"
        elif [[ "$base" == "test_dlc" ]]; then
            extra_srcs="'$ROOT_DIR/src/common/kira_crypto.c' '$ROOT_DIR/src/common/kira_ed25519.c'"
        elif [[ "$base" == "test_compat_capsule" ]]; then
            extra_srcs="'$ROOT_DIR/src/common/kira_crypto.c' '$ROOT_DIR/src/common/kira_ed25519.c'"
        elif [[ "$base" == "test_empop" ]]; then
            extra_srcs="'$ROOT_DIR/src/common/kira_crypto.c' '$ROOT_DIR/src/common/kira_ed25519.c'"
        elif [[ "$base" == "test_ambient_drop" ]]; then
            extra_srcs="'$ROOT_DIR/src/common/kira_crypto.c'"
        elif [[ "$base" == "test_blur" ]]; then
            extra_srcs="'$ROOT_DIR/src/common/kira_thermal_router.c'"
        elif [[ "$base" == "test_fastpath_bi" ]]; then
            extra_srcs="'$ROOT_DIR/src/common/kira_nls.c'"
        elif [[ "$base" == "test_quant_iq4" ]]; then
            extra_srcs="'$ROOT_DIR/src/ai/kira_quant_q4k.c'"
        elif [[ "$base" == "test_tripwire" ]]; then
            extra_srcs="'$ROOT_DIR/src/ai/kira_rag_index.c'"
        elif [[ "$base" == "test_ifc" ]]; then
            extra_srcs="'$ROOT_DIR/src/common/kira_ambient_drop.c' '$ROOT_DIR/src/common/kira_crypto.c'"
        elif [[ "$base" == "test_quorum_probe" || "$base" == "test_lease_seal" || "$base" == "test_mglru_psi" || "$base" == "test_worm_ratchet" || "$base" == "test_skill_cfi" || "$base" == "test_lora_mux" ]]; then
            extra_srcs="'$ROOT_DIR/src/common/kira_crypto.c'"
        elif [[ "$base" == "test_undo_wal" ]]; then
            extra_srcs="'$ROOT_DIR/src/common/kira_ambient_drop.c' '$ROOT_DIR/src/common/kira_crypto.c'"
        elif [[ "$base" == "test_gguf" ]]; then
            extra_srcs="'$ROOT_DIR/src/common/kira_utf8.c'"
        elif [[ "$base" == "test_chat_ui" ]]; then
            extra_srcs="'$ROOT_DIR/src/ai/kira_md.c' '$ROOT_DIR/src/common/kira_utf8.c'"
        elif [[ "$base" == "test_reloccas" ]]; then
            extra_srcs="'$ROOT_DIR/src/pkg/kira_lz4.c' '$ROOT_DIR/src/common/kira_crypto.c'"
        elif [[ "$base" == "test_wayland_screencopy" ]]; then
            extra_srcs="'$ROOT_DIR/src/common/kira_crypto.c' '$ROOT_DIR/src/compositor/kira_wl_fifo_lock.c'"
        elif [[ "$base" == "test_barge_ux" ]]; then
            extra_srcs="'$ROOT_DIR/src/common/kira_crypto.c'"
        elif [[ "$base" == "test_prov_gate" ]]; then
            extra_srcs="'$ROOT_DIR/src/common/kira_crypto.c' '$ROOT_DIR/src/common/kira_ed25519.c'"
        elif [[ "$base" == "test_miniboot" || "$base" == "test_mach_cap" ]]; then
            extra_srcs="'$ROOT_DIR/src/common/kira_crypto.c'"
        elif [[ "$base" == "test_cancelq" ]]; then
            extra_srcs="'$ROOT_DIR/src/common/kira_rundown.c'"
        fi
        run_check "unit:tests/${base}.c" bash -c "cd '$ROOT_DIR' && gcc -std=c11 -O2 -Wall -Wextra -Werror -I'$ROOT_DIR/include' '$src' $extra_srcs '$t' -lm -o '$bin' && '$bin'"
    elif [[ "$base" == "test_tpm2_pcr11" ]]; then
        run_check "unit:tests/${base}.c" bash -c "cd '$ROOT_DIR' && gcc -std=c11 -O2 -Wall -Wextra -Werror -I'$ROOT_DIR/include' '$ROOT_DIR/src/common/kira_tpm2.c' '$t' -lm -o '$bin' && '$bin'"
    elif [[ "$base" == "test_kira_ipc_quota" ]]; then
        run_check "unit:tests/${base}.c" bash -c "cd '$ROOT_DIR' && gcc -std=c11 -O2 -Wall -Wextra -Werror -D_GNU_SOURCE -I'$ROOT_DIR/include' '$ROOT_DIR/src/common/kira_ipc.c' '$t' -lm -o '$bin' && '$bin'"
    elif [[ "$base" == "test_txpkg_w29_audit" ]]; then
        run_check "unit:tests/${base}.c" bash -c "cd '$ROOT_DIR' && gcc -std=c11 -O2 -Wall -Wextra -Werror -I'$ROOT_DIR/include' '$ROOT_DIR/src/pkg/kira_txpkg.c' '$ROOT_DIR/src/pkg/kira_reloccas.c' '$ROOT_DIR/src/common/kira_crypto.c' '$ROOT_DIR/src/common/kira_ed25519.c' '$ROOT_DIR/src/pkg/kira_lz4.c' '$ROOT_DIR/src/pkg/kira_delta.c' '$ROOT_DIR/src/common/kira_fs_atomic.c' '$t' -lm -o '$bin' && '$bin'"
    elif [[ "$base" == "test_w29_t2" ]]; then
        run_check "unit:tests/${base}.c" bash -c "cd '$ROOT_DIR' && gcc -std=c11 -O2 -Wall -Wextra -Werror -I'$ROOT_DIR/include' '$ROOT_DIR/src/compositor/kira_scanout_ark.c' '$ROOT_DIR/src/compositor/kira_ai_shell_gate.c' '$ROOT_DIR/src/compositor/kira_wl_fifo_lock.c' '$ROOT_DIR/src/compositor/kira_clipboard_mime.c' '$ROOT_DIR/src/common/kira_ambient_drop.c' '$ROOT_DIR/src/common/kira_crypto.c' '$t' -lm -o '$bin' && '$bin'"
    elif [[ "$base" == "test_w29_t3" ]]; then
        run_check "unit:tests/${base}.c" bash -c "cd '$ROOT_DIR' && gcc -std=c11 -O2 -Wall -Wextra -Werror -I'$ROOT_DIR/include' '$ROOT_DIR/src/runtime/android/kira_waydroid.c' '$ROOT_DIR/src/compositor/kira_wayland_seat.c' '$ROOT_DIR/src/runtime/win32/kira_gaming.c' '$t' -lm -o '$bin' && '$bin'"
    elif [[ "$base" == "test_w29_t4" ]]; then
        run_check "unit:tests/${base}.c" bash -c "cd '$ROOT_DIR' && gcc -std=c11 -O2 -Wall -Wextra -Werror -I'$ROOT_DIR/include' '$ROOT_DIR/src/ai/kira_gguf.c' '$ROOT_DIR/src/common/kira_utf8.c' '$ROOT_DIR/src/ai/kira_loop_breaker.c' '$ROOT_DIR/src/ai/kira_ifc.c' '$ROOT_DIR/src/ai/kira_quant_iq4.c' '$ROOT_DIR/src/ai/kira_quant_q4k.c' '$ROOT_DIR/src/ai/kira_undo_wal.c' '$ROOT_DIR/src/common/kira_ambient_drop.c' '$ROOT_DIR/src/common/kira_crypto.c' '$ROOT_DIR/src/ai/kira_output_guard.c' '$ROOT_DIR/src/ai/kira_arg_sanitize.c' '$t' -lm -o '$bin' && '$bin'"
    elif [[ "$base" == "test_w30_t1" ]]; then
        run_check "unit:tests/${base}.c" bash -c "cd '$ROOT_DIR' && gcc -std=c11 -O2 -Wall -Wextra -Werror -I'$ROOT_DIR/include' '$ROOT_DIR/src/init/kira_charge.c' '$ROOT_DIR/src/common/kira_fs_atomic.c' '$ROOT_DIR/src/common/kira_kabi612.c' '$ROOT_DIR/src/runtime/core/kira_ns.c' '$ROOT_DIR/src/common/kira_quorum_probe.c' '$ROOT_DIR/src/common/kira_crypto.c' '$t' -lm -o '$bin' && '$bin'"
    elif [[ "$base" == "test_w30_t2" ]]; then
        run_check "unit:tests/${base}.c" bash -c "cd '$ROOT_DIR' && gcc -std=c11 -O2 -Wall -Wextra -Werror -I'$ROOT_DIR/include' '$ROOT_DIR/src/compositor/kira_spatial_strip.c' '$ROOT_DIR/src/compositor/kira_sdf_gfx.c' '$ROOT_DIR/src/compositor/fb.c' '$ROOT_DIR/src/ai/kira_md.c' '$ROOT_DIR/src/common/kira_utf8.c' '$t' -lm -o '$bin' && '$bin'"
    elif [[ "$base" == "test_w30_t3" ]]; then
        run_check "unit:tests/${base}.c" bash -c "cd '$ROOT_DIR' && gcc -std=c11 -O2 -Wall -Wextra -Werror -I'$ROOT_DIR/include' '$ROOT_DIR/src/runtime/core/kira_portal_fd.c' '$ROOT_DIR/src/runtime/android/kira_waydroid.c' '$ROOT_DIR/src/runtime/win32/kira_gaming.c' '$t' -o '$bin' && '$bin'"
    elif [[ "$base" == "test_w30_t4" ]]; then
        run_check "unit:tests/${base}.c" bash -c "cd '$ROOT_DIR' && gcc -std=c11 -O2 -Wall -Wextra -Werror -I'$ROOT_DIR/include' '$ROOT_DIR/src/ai/kira_sampler.c' '$ROOT_DIR/src/ai/kira_rope.c' '$ROOT_DIR/src/ai/kira_spec_decode.c' '$ROOT_DIR/src/ai/kira_skill_cfi.c' '$ROOT_DIR/src/common/kira_crypto.c' '$t' -lm -o '$bin' && '$bin'"
    elif [[ "$base" == "test_w31_t1" ]]; then
        run_check "unit:tests/${base}.c" bash -c "cd '$ROOT_DIR' && gcc -std=c11 -O2 -Wall -Wextra -Werror -I'$ROOT_DIR/include' '$ROOT_DIR/src/init/kira_depfence.c' '$ROOT_DIR/src/init/kira_pnparb.c' '$ROOT_DIR/src/init/kira_seccomp_audit.c' '$ROOT_DIR/src/ctl/kira_scx_watch.c' '$ROOT_DIR/src/init/kira_uevent.c' '$ROOT_DIR/src/common/kira_quorum_probe.c' '$ROOT_DIR/src/common/kira_crypto.c' '$t' -o '$bin' && '$bin'"
    elif [[ "$base" == "test_w31_t2" ]]; then
        run_check "unit:tests/${base}.c" bash -c "cd '$ROOT_DIR' && gcc -std=c11 -O2 -Wall -Wextra -Werror -I'$ROOT_DIR/include' '$t' -o '$bin' && '$bin'"
    elif [[ "$base" == "test_w31_t3" ]]; then
        run_check "unit:tests/${base}.c" bash -c "cd '$ROOT_DIR' && gcc -std=c11 -O2 -Wall -Wextra -Werror -I'$ROOT_DIR/include' '$ROOT_DIR/src/runtime/core/kira_pwa.c' '$ROOT_DIR/src/runtime/android/kira_waydroid.c' '$ROOT_DIR/src/pkg/kira_mdns.c' '$ROOT_DIR/src/runtime/core/kira_landlock.c' '$t' -o '$bin' && '$bin'"
    elif [[ "$base" == "test_w31_t4" ]]; then
        run_check "unit:tests/${base}.c" bash -c "cd '$ROOT_DIR' && gcc -std=c11 -O2 -Wall -Wextra -Werror -I'$ROOT_DIR/include' '$ROOT_DIR/src/ai/kira_ifc.c' '$ROOT_DIR/src/common/kira_ambient_drop.c' '$ROOT_DIR/src/common/kira_thermal_router.c' '$ROOT_DIR/src/ai/kira_rag_index.c' '$ROOT_DIR/src/ai/kira_gguf.c' '$ROOT_DIR/src/common/kira_utf8.c' '$ROOT_DIR/src/ai/kira_jsonrpc.c' '$ROOT_DIR/src/common/kira_crypto.c' '$t' -lm -o '$bin' && '$bin'"
    elif [[ "$base" == "test_w32" ]]; then
        run_check "unit:tests/${base}.c" bash -c "cd '$ROOT_DIR' && gcc -std=c11 -O2 -Wall -Wextra -Werror -I'$ROOT_DIR/include' '$ROOT_DIR/src/runtime/core/kira_uad.c' '$ROOT_DIR/src/runtime/core/kira_shot.c' '$ROOT_DIR/src/runtime/gpu/kira_shader.c' '$ROOT_DIR/src/common/kira_crypto.c' '$t' -lm -o '$bin' && '$bin'"
    elif [[ "$base" == "test_w33_mac_bundle" ]]; then
        run_check "unit:tests/${base}.c" bash -c "cd '$ROOT_DIR' && gcc -std=c11 -O2 -Wall -Wextra -Werror -I'$ROOT_DIR/include' '$ROOT_DIR/src/runtime/apple/kira_plist.c' '$ROOT_DIR/src/runtime/apple/kira_mac_bundle.c' '$t' -o '$bin' && '$bin'"
    elif [[ "$base" == "test_w33_darwin_metal" ]]; then
        run_check "unit:tests/${base}.c" bash -c "cd '$ROOT_DIR' && gcc -std=c11 -O2 -Wall -Wextra -Werror -I'$ROOT_DIR/include' '$ROOT_DIR/src/runtime/apple/kira_darwin_abi.c' '$ROOT_DIR/src/runtime/apple/kira_metal_vk.c' '$t' -o '$bin' && '$bin'"
    elif [[ "$base" == "test_w33_ios_runtime" ]]; then
        run_check "unit:tests/${base}.c" bash -c "cd '$ROOT_DIR' && gcc -std=c11 -O2 -Wall -Wextra -Werror -I'$ROOT_DIR/include' '$ROOT_DIR/src/runtime/apple/kira_ipa.c' '$ROOT_DIR/src/runtime/apple/kira_ios_sandbox.c' '$t' -o '$bin' && '$bin'"
    elif [[ "$base" == "test_w41_t1_e2e" ]]; then
        run_check "unit:tests/${base}.c" bash -c "cd '$ROOT_DIR' && gcc -std=c11 -O2 -Wall -Wextra -Werror -I'$ROOT_DIR/include' '$ROOT_DIR/src/init/kira_apfs_clone.c' '$ROOT_DIR/src/init/kira_sip_gate.c' '$ROOT_DIR/src/init/kira_springboard.c' '$ROOT_DIR/src/init/kira_darling_mach.c' '$ROOT_DIR/src/init/kira_wait_graph.c' '$ROOT_DIR/src/init/kira_task_coalition.c' '$ROOT_DIR/src/init/kira_net_policy_fd.c' '$ROOT_DIR/src/pkg/kira_trust_chain.c' '$ROOT_DIR/src/init/kira_boot_order_dag.c' '$ROOT_DIR/src/init/kira_w41_t1_init_bridge.c' '$ROOT_DIR/src/ctl/kira_w41_t1_ctl_bridge.c' '$t' -o '$bin' && '$bin'"
    elif [[ "$base" == "test_w33_uikit_and_e2e" ]]; then
        run_check "unit:tests/${base}.c" bash -c "cd '$ROOT_DIR' && gcc -std=c11 -O2 -Wall -Wextra -Werror -I'$ROOT_DIR/include' '$ROOT_DIR/src/runtime/apple/kira_ios_uikit_bridge.c' '$ROOT_DIR/src/runtime/apple/kira_plist.c' '$ROOT_DIR/src/runtime/apple/kira_ios_sandbox.c' '$ROOT_DIR/src/runtime/apple/kira_metal_vk.c' '$ROOT_DIR/src/runtime/apple/kira_darwin_abi.c' '$t' -o '$bin' && '$bin'"
    elif [[ "$base" == "test_w42_t3_abi_apple" ]]; then
        run_check "unit:tests/${base}.c" bash -c "cd '$ROOT_DIR' && gcc -std=c11 -O2 -D_FORTIFY_SOURCE=3 -Wall -Wextra -Werror -I'$ROOT_DIR/include' '$ROOT_DIR/src/runtime/abi/kira_abins.c' '$ROOT_DIR/src/runtime/abi/kira_fault_bridge.c' '$ROOT_DIR/src/runtime/apple/kira_dyld4_fixups.c' '$t' -o '$bin' && '$bin'"
    elif [[ "$base" == "test_w42_t3_io_android_vm" ]]; then
        run_check "unit:tests/${base}.c" bash -c "cd '$ROOT_DIR' && gcc -std=c11 -O2 -D_FORTIFY_SOURCE=3 -Wall -Wextra -Werror -I'$ROOT_DIR/include' '$ROOT_DIR/src/runtime/io/kira_uring_netpipe.c' '$ROOT_DIR/src/runtime/android/kira_waydroid_art.c' '$ROOT_DIR/src/runtime/vm/kira_cros_mvm.c' '$t' -o '$bin' && '$bin'"
    elif [[ "$base" == "test_w42_t4_ai_stack" ]]; then
        run_check "unit:tests/${base}.c" bash -c "cd '$ROOT_DIR' && gcc -std=c11 -O2 -D_FORTIFY_SOURCE=3 -Wall -Wextra -Werror -I'$ROOT_DIR/include' '$ROOT_DIR/src/ai/kira_w42_capgate.c' '$ROOT_DIR/src/ai/kira_w42_stream_ux.c' '$ROOT_DIR/src/ai/kira_w42_graph_bm25.c' '$ROOT_DIR/src/ai/kira_w42_bitpack158.c' '$t' -o '$bin' && '$bin'"
    elif [[ "$base" == "test_wave45_t2_compositor" ]]; then
      extra_srcs=(
        "$ROOT_DIR/src/compositor/kira_w45_iosurface.c"
        "$ROOT_DIR/src/compositor/kira_w45_coreaudio_hal.c"
        "$ROOT_DIR/src/compositor/kira_w45_continuity.c"
        "$ROOT_DIR/src/compositor/kira_w45_android_input.c"
        "$ROOT_DIR/src/compositor/kira_w45_t2_bridge.c"
        "$ROOT_DIR/src/compositor/kira_w45_render_polish.c"
      )
    elif [[ "$base" == "test_wave45_t4_ai_qa" || "$base" == "test_wave45_t4_ai_bench" ]]; then
        run_check "unit:tests/${base}.c" bash -c "cd '$ROOT_DIR' && gcc -std=c11 -O2 -D_FORTIFY_SOURCE=3 -Wall -Wextra -Werror -I'$ROOT_DIR/include' '$ROOT_DIR/src/ai/kira_w45_mla_cache.c' '$ROOT_DIR/src/ai/kira_w45_mxfp4_kernels.c' '$ROOT_DIR/src/ai/kira_w45_camel_taint.c' '$ROOT_DIR/src/ai/kira_w45_apple_ai_mcp.c' '$ROOT_DIR/src/ai/kira_w45_t4_bridge.c' '$t' -lm -o '$bin' && '$bin'"
    elif [[ "$base" == "test_w45_t3_rosetta_bin" || "$base" == "test_w45_t3_symlink_jail" || "$base" == "test_w45_t3_directinput_hid" || "$base" == "test_w45_t3_net_tdi_quic" || "$base" == "test_wave45_t3_compat_qa" || "$base" == "test_wave45_t3_adversarial" || "$base" == "test_wave45_t3_bench" ]]; then
        run_check "unit:tests/${base}.c" bash -c "cd '$ROOT_DIR' && gcc -std=c11 -O2 -D_FORTIFY_SOURCE=3 -Wall -Wextra -Werror -I'$ROOT_DIR/include' '$ROOT_DIR/src/runtime/apple/kira_rosetta_bin.c' '$ROOT_DIR/src/runtime/core/kira_symlink_jail.c' '$ROOT_DIR/src/runtime/win32/kira_directinput_hid.c' '$ROOT_DIR/src/runtime/io/kira_net_tdi_quic.c' '$ROOT_DIR/src/runtime/core/kira_w45_t3_bridge.c' '$t' -lm -o '$bin' && '$bin'"
    elif [[ "$base" == "test_wave45_t1_core_security" ]]; then
        run_check "unit:tests/${base}.c" bash -c "cd '$ROOT_DIR' && gcc -std=c11 -O2 -D_FORTIFY_SOURCE=3 -Wall -Wextra -Werror -I'$ROOT_DIR/include' '$ROOT_DIR/src/init/kira_ios_ext_host.c' '$ROOT_DIR/src/init/kira_seclave_vault.c' '$ROOT_DIR/src/init/kira_firmware_recovery.c' '$ROOT_DIR/src/init/kira_tcc_audit.c' '$ROOT_DIR/src/init/kira_mach_voucher.c' '$ROOT_DIR/src/init/kira_linux7_landlock.c' '$ROOT_DIR/src/init/kira_w45_t1_init_bridge.c' '$ROOT_DIR/src/ctl/kira_w45_t1_ctl_bridge.c' '$t' -o '$bin' && '$bin'"
    else
        run_check "intg:tests/${base}.c" bash -c "cd '$ROOT_DIR' && gcc -std=c11 -O2 -Wall -Wextra -Werror -I'$ROOT_DIR/include' '$t' -lm -o '$bin' && '$bin'"
    fi
done

echo ""
echo "================================================================================"
echo " KiraOS v0.1.0-alpha End-to-End QA Summary"
echo "================================================================================"
printf " %-38s | %-6s | %-10s | %s\n" "CHECK" "STATUS" "DURATION" "DETAILS"
echo " ---------------------------------------+--------+------------+-----------------"
for r in "${ROWS[@]}"; do
    echo "$r"
done
echo "--------------------------------------------------------------------------------"
echo " TOTAL: $((PASS + FAIL))   PASS: $PASS   FAIL: $FAIL   SKIP: 0"
echo "================================================================================"
[ "$FAIL" -eq 0 ]
