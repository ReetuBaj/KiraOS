CC := gcc
CFLAGS := -std=c11 -O2 -Wall -Wextra -Werror -Iinclude -ffunction-sections -fdata-sections -fstack-clash-protection -ftrivial-auto-var-init=zero
ARCH := $(shell uname -m)
ifeq ($(ARCH),x86_64)
CFLAGS += -fcf-protection=full -Wl,-z,ibt,-z,shstk
endif

BINS := build/kira-init build/kira-run build/kira-pkg build/kira-ai build/kira-compositor build/kira-ctl

.PHONY: all test qa bench clean

all: $(BINS)

build/kira-init: src/kira_init.c src/kira_svc.c src/kira_config.c src/kira_log.c src/kira_ota.c src/kira_cron.c src/kira_auth.c src/kira_snap.c src/kira_kv.c src/kira_disk.c src/kira_crash.c src/kira_gpt.c src/kira_overlay.c src/kira_doctor.c src/kira_idle.c src/kira_fstab.c src/kira_fan.c src/kira_charge.c src/kira_usbc.c src/kira_ntp.c src/kira_squash.c src/kira_sysctl.c src/kira_acpi.c src/kira_efivar.c src/kira_uevent.c src/kira_bus.c src/kira_route.c src/kira_kmod.c src/kira_cpio.c src/kira_zram.c src/kira_smart.c src/kira_hosts.c src/kira_rtc.c src/kira_wifi.c src/kira_loop.c src/kira_dag.c src/kira_telemetry.c src/kira_guard.c src/kira_logq.c src/kira_luks.c src/kira_ctl.c src/kira_evloop.c src/kira_btrfs.c src/kira_netlink.c src/kira_cgroupv2.c src/kira_wireguard.c src/kira_dbus_bridge.c src/kira_udev_rules.c src/kira_dmverity.c src/kira_systemd_unit.c src/kira_pcap.c src/kira_iouring.c src/kira_nftables.c src/kira_fs_inotify.c src/kira_nvme_io.c src/kira_tpm2.c src/kira_proc_maps.c src/kira_cgroup_io.c src/kira_ring_mpsc.c src/kira_efi_gpt_boot.c src/kira_mem_arena.c src/kira_initramfs.c src/kira_timer_wheel.c src/kira_mptcp_sched.c src/kira_ota_verity_bundle.c src/kira_ext4_sb.c src/kira_sched_edf.c src/kira_elf_dwarf.c src/kira_elf_unwind.c src/kira_gpt_backup.c src/kira_worksteal.c src/kira_fs_atomic.c src/kira_mseal.c src/kira_capsule.c src/kira_rescue16k.c src/kira_kabi612.c src/kira_net_iso.c src/kira_crashpoint.c src/kira_quorum_probe.c src/kira_lease_seal.c src/kira_mglru_psi.c src/kira_worm_ratchet.c src/kira_visitrim.c src/kira_crypto.c src/kira_depfence.c src/kira_pnparb.c src/kira_seccomp_audit.c
	@mkdir -p build
	$(CC) $(CFLAGS) -Wl,-z,now -Wl,--gc-sections $^ -o $@

build/kira-run: src/kira_run.c src/kira_gaming.c src/kira_apk.c src/kira_pwa.c src/kira_cgroup.c src/kira_ns.c src/kira_fw.c src/kira_shader.c src/kira_gamepad.c src/kira_sockmon.c src/kira_elf.c src/kira_pe.c src/kira_vpn.c src/kira_hud.c src/kira_haptics.c src/kira_prof.c src/kira_dhcp.c src/kira_waydroid.c src/kira_vdf.c src/kira_reg.c src/kira_adb.c src/kira_perm.c src/kira_macho.c src/kira_dex.c src/kira_gprof.c src/kira_seccomp.c src/kira_hid.c src/kira_wine.c src/kira_vk.c src/kira_flatpak.c src/kira_elf_dyn.c src/kira_binder.c src/kira_dxvk.c src/kira_ebpf_elf.c src/kira_gamemode.c src/kira_steam_compat.c src/kira_oci_image.c src/kira_landlock.c src/kira_apk_manifest.c src/kira_elf_sym.c src/kira_vulkan_pipeline.c src/kira_android_art.c src/kira_elf_reloc.c src/kira_shader_spirv.c src/kira_android_aab.c src/kira_elf_loader.c src/kira_android_selinux.c src/kira_elf_ldso.c src/kira_vk_sync2.c src/kira_android_binder_rpc.c src/kira_vk_mem.c src/kira_android_keystore.c src/kira_vk_desc.c src/kira_android_zygote.c src/kira_portal_fd.c src/kira_kabi612.c src/kira_compat_capsule.c src/kira_ed25519.c src/kira_crypto.c src/kira_net_iso.c src/kira_horizon_dns.c src/kira_fhr_ring.c src/kira_uad.c src/kira_shot.c src/kira_plist.c src/kira_mac_bundle.c src/kira_darwin_abi.c src/kira_metal_vk.c src/kira_ipa.c src/kira_ios_sandbox.c src/kira_ios_uikit_bridge.c
	@mkdir -p build
	$(CC) $(CFLAGS) -Wl,-z,now -Wl,--gc-sections $^ -o $@

build/kira-pkg: src/kira_pkg.c src/kira_crypto.c src/kira_vault.c src/kira_http.c src/kira_dns.c src/kira_lz4.c src/kira_x509.c src/kira_tls.c src/kira_curve.c src/kira_store.c src/kira_semver.c src/kira_tar.c src/kira_ssh.c src/kira_mdns.c src/kira_drop.c src/kira_aes.c src/kira_zip.c src/kira_toml.c src/kira_mime.c src/kira_h2.c src/kira_kdf.c src/kira_delta.c src/kira_aead.c src/kira_mirror.c src/kira_proxy.c src/kira_ed25519.c src/kira_xattr.c src/kira_zstd_hdr.c src/kira_dbus_xml.c src/kira_secboot_pe.c src/kira_quic_hdr.c src/kira_ssh_wire.c src/kira_tls13_ks.c src/kira_fido2_cbor.c src/kira_bbr_cc.c src/kira_acme_jws.c src/kira_passkey_ecdsa.c src/kira_dns_doh.c src/kira_wireguard_noise.c src/kira_http3_qpack.c src/kira_ssh_ed25519_cert.c src/kira_bgp_rpki.c src/kira_fs_atomic.c src/kira_txpkg.c src/kira_net_iso.c src/kira_kabi612.c src/kira_dlc.c src/kira_elf.c src/kira_reloccas.c
	@mkdir -p build
	$(CC) $(CFLAGS) -Wl,-z,now -Wl,--gc-sections $^ -o $@

build/kira-ai: src/kira_ai.c src/kira_ipc.c src/kira_models.c src/kira_tok.c src/kira_chat_ui.c src/kira_md.c src/kira_search.c src/kira_jsonrpc.c src/kira_wsock.c src/kira_gemm.c src/kira_vec.c src/kira_prompt.c src/kira_sse.c src/kira_schema.c src/kira_chunk.c src/kira_gguf.c src/kira_kvcache.c src/kira_bpe.c src/kira_sampler.c src/kira_rope.c src/kira_rag_index.c src/kira_quant_q4k.c src/kira_spec_decode.c src/kira_lora.c src/kira_flash_attn.c src/kira_moe_router.c src/kira_ssm_mamba.c src/kira_paged_kv_quant.c src/kira_zram.c src/kira_arg_sanitize.c src/kira_cap_delegate.c src/kira_ksym.c src/kira_output_guard.c src/kira_quarantine.c src/kira_thermal_router.c src/kira_ai_sched_io.c src/kira_ifc.c src/kira_skill_cfi.c src/kira_fastpath_bi.c src/kira_quant_iq4.c src/kira_tripwire.c src/kira_nls.c src/kira_ambient_drop.c src/kira_undo_wal.c src/kira_visitrim.c src/kira_utf8.c src/kira_loop_breaker.c src/kira_crypto.c
	@mkdir -p build
	$(CC) $(CFLAGS) -Wl,-z,now -Wl,--gc-sections $^ -lm -o $@

build/kira-compositor: src/kira_compositor.c src/kira_drm.c src/kira_ipc.c src/kira_wm.c src/kira_pty.c src/kira_vt.c src/kira_net.c src/kira_power.c src/kira_audio.c src/kira_bt.c src/kira_fs.c src/kira_proc.c src/kira_notify.c src/kira_clip.c src/kira_apps.c src/kira_keymap.c src/kira_theme.c src/kira_edid.c src/kira_input.c src/kira_hw.c src/kira_wl.c src/kira_png.c src/kira_a11y.c src/kira_font.c src/kira_wav.c src/kira_anim.c src/kira_color.c src/kira_rec.c src/kira_chart.c src/kira_files_ui.c src/kira_dock.c src/kira_term_ui.c src/kira_settings_ui.c src/kira_media.c src/kira_pdf.c src/kira_ws.c src/kira_locale.c src/kira_print.c src/kira_cam.c src/kira_damage.c src/kira_avrcp.c src/kira_gesture.c src/kira_monitors.c src/kira_jpeg.c src/kira_eq.c src/kira_palette.c src/kira_utf8.c src/kira_touch.c src/kira_abuf.c src/kira_svg.c src/kira_annotate.c src/kira_snapzone.c src/kira_dnd.c src/kira_hotkey.c src/kira_pip.c src/kira_cursor.c src/kira_blur.c src/kira_xkb.c src/kira_mixer.c src/kira_wayland_proto.c src/kira_profiler_ui.c src/kira_dmabuf.c src/kira_font_ttf.c src/kira_alsa.c src/kira_pty_vt100.c src/kira_edid_hdr.c src/kira_pipewire.c src/kira_bluetooth_hci.c src/kira_iccp.c src/kira_clipboard_mime.c src/kira_drm_atomic.c src/kira_drm_atomic_ioctl.c src/kira_wayland_dmabuf.c src/kira_opus_ogg.c src/kira_wayland_xdg.c src/kira_wayland_seat.c src/kira_webp_hdr.c src/kira_wayland_shm.c src/kira_mp4_box.c src/kira_wayland_layer.c src/kira_flac_hdr.c src/kira_wayland_frac.c src/kira_fsr_upscale.c src/kira_av1_obu.c src/kira_wayland_input_method.c src/kira_hdr_tonemap.c src/kira_wayland_dnd_proto.c src/kira_hevc_nal.c src/kira_wayland_screencopy.c src/kira_aac_adts.c src/fb.c src/kira_sdf_gfx.c src/kira_vector_icons.c src/kira_action_registry.c src/kira_a2ui.c src/kira_nls.c src/kira_ambient_drop.c src/kira_thermal_router.c src/kira_wl_fifo_lock.c src/kira_expose_mica.c src/kira_visitrim.c src/kira_scanout_ark.c src/kira_ai_shell_gate.c src/kira_spatial_strip.c src/kira_crypto.c
	@mkdir -p build
	$(CC) $(CFLAGS) -Wl,-z,now -Wl,--gc-sections $^ -lm -o $@

build/kira-ctl: src/kira_ctl_main.c src/kira_vk.c src/kira_proc_maps.c src/kira_ipc.c src/kira_wine.c src/kira_tpm2.c src/kira_acpi.c src/kira_crash.c src/kira_ota.c src/kira_mseal.c src/kira_capsule.c src/kira_rescue16k.c src/kira_kabi612.c src/kira_net_iso.c src/kira_crashpoint.c src/kira_csrdv.c src/kira_empop.c src/kira_ed25519.c src/kira_quorum_probe.c src/kira_lease_seal.c src/kira_mglru_psi.c src/kira_worm_ratchet.c src/kira_visitrim.c src/kira_crypto.c src/kira_scx_watch.c
	@mkdir -p build
	$(CC) $(CFLAGS) -Wl,-z,now -Wl,--gc-sections $^ -o $@

test: all
	./build/kira-init --selftest
	./build/kira-ai --selftest
	./build/kira-run --selftest
	./build/kira-pkg --selftest
	./build/kira-ctl --selftest
	./build/kira-compositor

qa:
	/bin/bash $(CURDIR)/scripts/kira-qa-suite.sh

bench: all
	/bin/bash $(CURDIR)/scripts/kira-bench.sh

clean:
	rm -rf build

pgo-gen: clean
	$(MAKE) CFLAGS="$(CFLAGS) -fprofile-generate=build/pgo" all

pgo-use:
	$(MAKE) CFLAGS="$(CFLAGS) -fprofile-use=build/pgo -fprofile-correction" all
