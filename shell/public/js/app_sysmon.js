/**
 * KiraSystemMonitor — Live Host Telemetry & Security App Module
 * Target: kira-shell (KiraOS v0.1.0-alpha)
 * Pure ES Module: export function createSysMonApp(api)
 */

const POLL_INTERVAL_MS = 5000;
const HISTORY_LEN = 32;
const STYLE_ID = 'kira-sysmon-styles';
const SYSMON_RELEASE_TAG = 'v0.1.0-alpha';

function readWave39DisplayDataset() {
  const ds =
    typeof document !== 'undefined' && document.documentElement
      ? document.documentElement.dataset
      : {};
  return {
    release: SYSMON_RELEASE_TAG,
    colorGamut: ds.colorGamut || 'p3',
    trueTone: ds.trueTone || 'on',
    glassBudget: ds.glassBudget || 'ultra-120hz',
    stageManager: ds.stageManager || 'off',
  };
}

const FALLBACK_STATUS = Object.freeze({
  kernel: 'Linux 6.12.105+',
  arch: 'x86_64',
  userland: 'KiraOS v0.1.0-alpha',
  cpuCores: 2,
  ramGiB: 7.76,
  ramUsedGiB: null,
  ramDetail: '7.76 GiB',
  cpuLoadPct: 14.2,
  frameTimeMs: 16.6,
  wxStatus: 'CLEAN',
  wxViolations: 0,
  wxRegions: 23,
  icds: [
    {
      name: 'AMD_RADV',
      deviceClass: 'DISCRETE',
      apiVersion: '1.3.230',
      score: 113280,
      lib: '/usr/lib/x86_64-linux-gnu/libvulkan_radeon.so',
      preferred: true,
    },
    {
      name: 'INTEL_ANV',
      deviceClass: 'INTEGRATED',
      apiVersion: '1.3.230',
      score: 73280,
      lib: '/usr/lib/x86_64-linux-gnu/libvulkan_intel.so',
      preferred: false,
    },
    {
      name: 'MESA_LVPIPE',
      deviceClass: 'SOFTWARE',
      apiVersion: '1.1.230',
      score: 16280,
      lib: '/usr/lib/x86_64-linux-gnu/libvulkan_lvp.so',
      preferred: false,
    },
  ],
});

const FALLBACK_SECURITY = Object.freeze({
  wxClean: true,
  wxViolations: 0,
  regions: 23,
  ed25519: true,
  seccompLandlock: true,
  seccompBpf: true,
  ipc0600: true,
  landlock: true,
  posture: Object.freeze([
    Object.freeze({ key: 'seccomp', label: 'Seccomp-BPF', state: 'ok', detail: 'Seccomp-BPF syscall filter active' }),
    Object.freeze({ key: 'ipc', label: '0600 IPC', state: 'ok', detail: '0600 owner-only UNIX IPC socket policy' }),
    Object.freeze({ key: 'landlock', label: 'Landlock', state: 'ok', detail: 'Landlock LSM filesystem sandbox active' }),
  ]),
  policyLine: 'W^X CLEAN | Ed25519 | Seccomp+Landlock',
  summary: 'PASS',
});

const FALLBACK_AI_STATUS = Object.freeze({
  online: false,
  fallback: true,
  ready: true,
  protocol: 'KiraMCP v2',
  transport: 'direct-cli',
  toolCount: 0,
  liveToolCount: null,
  ggufParser: null,
  ipcHardening: null,
  label: 'KiraMCP v2: Ready',
});

const FALLBACK_SANDBOX_AUDIT = Object.freeze({
  available: false,
  seccompAvailable: null,
  seccompMode: null,
  landlockAbi: null,
  landlockSupported: null,
  rlimitNofileCap: null,
  rlimitNofileCurrent: null,
  rlimitCoreZero: null,
  unprivilegedUserns: null,
  profiles: Object.freeze([]),
});

const FALLBACK_SANDBOX_CHECK = Object.freeze({
  available: false,
  version: '0.1.0-alpha',
  profile: 'strict',
  landlockAbi: null,
  landlockSupported: null,
  landlockEnforced: null,
  degraded: null,
  seccompAvailable: null,
  rlimitNofile: null,
  rlimitCore: null,
  ready: null,
});

const FALLBACK_DOCTOR = Object.freeze({
  available: false,
  version: '0.1.0-alpha',
  status: 'PASS',
  wxClean: true,
  wxViolations: 0,
  kptrRestrict: null,
  unprivilegedBpfDisabled: 1,
  vulkanCount: null,
  supervisorReachable: null,
});

const FALLBACK_PKG_AUDIT = Object.freeze({
  available: false,
  version: '0.1.0-alpha',
  ok: true,
  checked: 0,
  passed: 0,
  failed: 0,
  storeMode: '0755',
  issues: Object.freeze([]),
});

const FALLBACK_BOOT_INITRAMFS = Object.freeze({
  available: false,
  version: '0.1.0-alpha',
  deterministic: Object.freeze({
    sourceDateEpoch: true,
    regularInit0755: true,
    newroot: true,
    fullIsoSha256sums: true,
  }),
  stage: Object.freeze({
    present: false,
    ok: null,
    canPackNative: null,
    python3Fallback: null,
    tools: Object.freeze([]),
  }),
  toolchain: Object.freeze({
    present: false,
    isoReady: null,
    initramfsReady: null,
    qemuReady: null,
    binariesReady: null,
    tools: Object.freeze([]),
  }),
  hostTools: Object.freeze([]),
  probeErrors: Object.freeze([]),
});

const FALLBACK_SUPERVISOR_METRICS = Object.freeze({
  available: false,
  online: false,
  pid: null,
  uptimeSec: null,
  totalRestarts: 0,
  serviceCount: null,
  managedCount: null,
  runningCount: null,
  haltedCount: null,
  auditEventsLogged: null,
});

const CORE_DAEMONS = Object.freeze([
  'kira-init',
  'kira-run',
  'kira-pkg',
  'kira-ai',
  'kira-compositor',
  'kira-ctl',
]);

const FALLBACK_WATCHDOG = Object.freeze({
  available: false,
  source: 'fallback',
  tickMs: 500,
  stalledThresholdMs: 1500,
  unresponsiveThresholdMs: 5000,
  windows: Object.freeze([]),
  counts: Object.freeze({ alive: 0, stalled: 0, unresponsive: 0 }),
  avgPingMs: null,
});

const FALLBACK_GLASS_POLICY = Object.freeze({
  available: false,
  opaqueMode: false,
  kawasePasses: 3,
  wcagContrastRatio: 7.2,
  wcagPass: true,
  sampler: 'GL_NEAREST',
  integerScale: true,
  scale120: 120,
  scaleFactor: 1.0,
  directScanoutBypass: true,
});

const FALLBACK_SECURITY_KABI = Object.freeze({
  available: false,
  cetElfIbt: true,
  cetElfShstk: true,
  cetHostShstk: null,
  cetShstkLocked: false,
  uringGuardActive: true,
  uringCve: 'CVE-2026-99802',
  uringBpfInsns: 9,
  tpm2Present: false,
  tpm2Degraded: true,
  tpm2Floor: null,
  tpm2StatusText: 'degraded (no-tpm)',
  source: 'fallback',
});

const FALLBACK_THEME_MTR = Object.freeze({
  available: false,
  abiVer: 1,
  magic: 'KMTR',
  epoch: 1,
  sealed: true,
  wcagContrastRatio: 7.2,
  wcagPass: true,
  themeName: 'default',
  source: 'fallback',
});

const FALLBACK_W27_STATUS = Object.freeze({
  available: false,
  trainGuard: Object.freeze({
    guard: 'KiraTrainGuard-v1',
    phase: 'IDLE',
    bootAttempts: 0,
    elf16kGate: true,
    ok: true,
  }),
  empop: Object.freeze({
    engine: 'EMPOP-v1',
    sealedMemfd: true,
    antiRollback: true,
    selftestPass: true,
    ok: true,
  }),
  csrdv: Object.freeze({
    redacted: true,
    redactedCount: null,
    ok: true,
  }),
  thermal: Object.freeze({
    level: 'NOMINAL',
    blurShed: false,
    gpuIdleSleep: true,
    ok: true,
  }),
  source: 'fallback',
});

const FALLBACK_W28_STATUS = Object.freeze({
  available: false,
  wpFifo: Object.freeze({
    protocol: 'wp_fifo_v1',
    ringSlots: 4,
    activeSlots: 0,
    idleGpuWakeups: 0,
    ok: true,
  }),
  pipewire: Object.freeze({
    quantum: 1024,
    sampleRateHz: 48000,
    irqPerSec: 47,
    mode: 'NORMAL',
    ok: true,
  }),
  sessionLock: Object.freeze({
    protocol: 'ext-session-lock-v1',
    locked: false,
    state: 'UNLOCKED',
    screencopyGate: 'OPEN',
    failClosed: true,
    ok: true,
  }),
  coreSecurity: Object.freeze({
    checkNumber: 74,
    status: 'PASS',
    ok: true,
    modules: Object.freeze([
      Object.freeze({
        key: 'n56',
        label: 'N56 QuorumProbe',
        ok: true,
        state: 'ok',
        detail: 'Zero-heap seccomp-bpf sealed-memfd polyglot quarantine',
      }),
      Object.freeze({
        key: 'n57',
        label: 'N57 LeaseSeal',
        ok: true,
        state: 'ok',
        detail: 'Zero-CAP_NET_ADMIN DHCP parser + quarantine routing table',
      }),
      Object.freeze({
        key: 'l1',
        label: 'L1 MGLRU-PSI',
        ok: true,
        state: 'ok',
        detail: 'MGLRU + PSI EPOLLPRI + process_mrelease + 0s-dwell memfd_secret',
      }),
      Object.freeze({
        key: 'n53',
        label: 'N53 RelocCAS',
        ok: true,
        state: 'ok',
        detail: 'kira_delta + kira_lz4 + E8/E9 BCJ relocatable CAS',
      }),
      Object.freeze({
        key: 'n54',
        label: 'N54 WORM-Ratchet',
        ok: true,
        state: 'ok',
        detail: '1 MiB WORM ring + explicit_bzero forward-secrecy ratchet',
      }),
    ]),
  }),
  source: 'fallback',
});

const FALLBACK_SCHED_STATUS = Object.freeze({
  available: false,
  endpointLive: false,
  state: 'unsupported',
  rawState: 'unavailable',
  ops: 'none',
  schedExt: 'unavailable',
  wave: 'RFC-W31-T1',
  check: 86,
  durationMs: null,
  source: 'fallback',
});

const FALLBACK_GLASS_GUARD = Object.freeze({
  available: false,
  mode: 'auto',
  wcagTier: 'AA',
  targetContrastRatio: 4.5,
  minAaRatio: 4.5,
  minAaaRatio: 7.0,
  primed: true,
  scrimBoostActive: false,
  activeTheme: 'aluminium-dark',
  wave: 'RFC-W31-T2',
  check: 87,
  source: 'fallback',
});

const C11_FOOTPRINT_BUDGET_MIB = 4.0;
const C11_FOOTPRINT_BUDGET_BYTES = 4 * 1024 * 1024;

const FALLBACK_C11_FOOTPRINT = Object.freeze({
  budgetMiB: C11_FOOTPRINT_BUDGET_MIB,
  budgetBytes: C11_FOOTPRINT_BUDGET_BYTES,
  source: 'build-manifest',
  binaries: Object.freeze([
    Object.freeze({ name: 'kira-init', bytes: 184784, color: '#38bdf8', role: 'PID 1 Supervisor' }),
    Object.freeze({ name: 'kira-pkg', bytes: 205272, color: '#34d399', role: 'Ed25519 Store' }),
    Object.freeze({ name: 'kira-compositor', bytes: 225704, color: '#a78bfa', role: 'Wayland / Glass' }),
    Object.freeze({ name: 'kira-ctl', bytes: 248616, color: '#60a5fa', role: 'Telemetry CLI' }),
    Object.freeze({ name: 'kira-ai', bytes: 289232, color: '#22d3ee', role: 'KiraMCP v2' }),
    Object.freeze({ name: 'kira-run', bytes: 294400, color: '#fbbf24', role: '6-OS Sandbox' }),
  ]),
});

const UNIVERSAL_SIX_OS_RUNTIMES = Object.freeze([
  Object.freeze({
    id: 'linux-elf64',
    name: 'Linux ELF64',
    engine: 'Native C11 · Seccomp-BPF + Landlock v4',
    badge: 'NATIVE',
    accent: '#34d399',
  }),
  Object.freeze({
    id: 'windows-proton',
    name: 'Windows Proton/DXVK',
    engine: 'PE32+ · DX12/DX11 → Vulkan ICD',
    badge: 'VULKAN',
    accent: '#38bdf8',
  }),
  Object.freeze({
    id: 'macos-macho',
    name: 'macOS Mach-O/Metal-VK',
    engine: 'Mach-O Universal · Metal-to-Vulkan Bridge',
    badge: 'METAL-VK',
    accent: '#a78bfa',
  }),
  Object.freeze({
    id: 'ios-ipa',
    name: 'iOS IPA/ARM64',
    engine: 'IPA Container · ARM64 ABI + Metal-VK',
    badge: 'ARM64',
    accent: '#60a5fa',
  }),
  Object.freeze({
    id: 'android-waydroid',
    name: 'Android Waydroid',
    engine: 'Binder/Ashmem · APK ZIP-Slip Guard',
    badge: 'CONTAINER',
    accent: '#22d3ee',
  }),
  Object.freeze({
    id: 'pwa-runtime',
    name: 'PWA',
    engine: 'Isolated Chromium Profile · Egress Containment',
    badge: 'SANDBOXED',
    accent: '#fbbf24',
  }),
]);

function normalizeC11Footprint(payload) {
  const baseBins = FALLBACK_C11_FOOTPRINT.binaries;
  const colorByName = new Map(baseBins.map((b) => [b.name, b]));
  let binaries = baseBins.map((b) => ({ ...b }));
  let source = 'build-manifest';

  const rawList =
    (Array.isArray(payload?.binaries) && payload.binaries) ||
    (Array.isArray(payload?.footprint?.binaries) && payload.footprint.binaries) ||
    null;

  if (rawList && rawList.length > 0) {
    const parsed = rawList
      .map((item) => {
        const name = String(item?.name || item?.binary || '').trim();
        const bytes = Number(item?.bytes ?? item?.size_bytes ?? item?.size ?? 0);
        if (!name || !Number.isFinite(bytes) || bytes <= 0) return null;
        const meta = colorByName.get(name);
        return {
          name,
          bytes,
          color: meta?.color || '#38bdf8',
          role: item?.role || meta?.role || 'Core C11',
        };
      })
      .filter(Boolean);
    if (parsed.length > 0) {
      binaries = parsed;
      source = 'live';
    }
  }

  const totalBytes = binaries.reduce((acc, b) => acc + b.bytes, 0);
  const totalMiB = totalBytes / (1024 * 1024);
  const budgetMiB = C11_FOOTPRINT_BUDGET_MIB;
  const pctOfBudget = clamp((totalMiB / budgetMiB) * 100, 0, 100);
  const withinBudget = totalMiB <= budgetMiB;
  const state = !withinBudget ? 'fail' : totalMiB > 3.5 ? 'warn' : 'ok';

  return {
    binaries,
    totalBytes,
    totalMiB,
    budgetMiB,
    pctOfBudget,
    withinBudget,
    state,
    source,
  };
}

function buildSixOsRuntimeStatus(statusInfo, sandboxCheck, gamingReadiness) {
  const icds = Array.isArray(statusInfo?.icds) ? statusInfo.icds : [];
  const preferredIcd = icds.find((i) => i.preferred) || icds[0] || null;
  const vulkanReady = icds.length > 0;
  const vulkanLabel = preferredIcd
    ? `${preferredIcd.name} · Vulkan ${preferredIcd.apiVersion}`
    : 'Vulkan ICD standby';
  const sandboxReady = sandboxCheck?.ready !== false;
  const protonLive = Boolean(
    gamingReadiness &&
      (gamingReadiness.proton_ready ||
        gamingReadiness.dxvk_ready ||
        gamingReadiness.ok ||
        gamingReadiness.ready)
  );

  return UNIVERSAL_SIX_OS_RUNTIMES.map((rt) => {
    let statusText = 'READY';
    let state = 'ok';
    let detail = rt.engine;

    if (rt.id === 'linux-elf64') {
      statusText = sandboxReady ? 'ACTIVE' : 'DEGRADED';
      state = sandboxReady ? 'ok' : 'warn';
      detail = `Native ELF64 · ${sandboxCheck?.profile || 'strict'} sandbox`;
    } else if (rt.id === 'windows-proton') {
      statusText = vulkanReady ? (protonLive ? 'ACTIVE' : 'READY') : 'STANDBY';
      state = vulkanReady ? 'ok' : 'warn';
      detail = `${vulkanLabel}`;
    } else if (rt.id === 'macos-macho') {
      statusText = vulkanReady ? 'READY' : 'STANDBY';
      state = vulkanReady ? 'ok' : 'warn';
      detail = `Mach-O ABI · Metal-VK (${preferredIcd?.name || 'ICD'})`;
    } else if (rt.id === 'ios-ipa') {
      statusText = vulkanReady ? 'READY' : 'STANDBY';
      state = vulkanReady ? 'ok' : 'warn';
      detail = `IPA/ARM64 · Metal-VK (${preferredIcd?.apiVersion || '1.3'})`;
    } else if (rt.id === 'android-waydroid') {
      statusText = sandboxReady ? 'READY' : 'STANDBY';
      state = sandboxReady ? 'ok' : 'warn';
      detail = 'Waydroid Container · APK ZIP-Slip Guard';
    } else if (rt.id === 'pwa-runtime') {
      statusText = sandboxReady ? 'ACTIVE' : 'READY';
      state = 'ok';
      detail = 'Isolated Chromium · Landlock Egress';
    }

    return {
      ...rt,
      statusText,
      state,
      detail,
    };
  });
}

function escapeHtml(value) {
  return String(value ?? '')
    .replace(/&/g, '&amp;')
    .replace(/</g, '&lt;')
    .replace(/>/g, '&gt;')
    .replace(/"/g, '&quot;')
    .replace(/'/g, '&#39;');
}

function clamp(n, min, max) {
  const num = Number(n);
  if (!Number.isFinite(num)) return min;
  return Math.min(max, Math.max(min, num));
}

function formatTime(date) {
  const hh = String(date.getHours()).padStart(2, '0');
  const mm = String(date.getMinutes()).padStart(2, '0');
  const ss = String(date.getSeconds()).padStart(2, '0');
  return `${hh}:${mm}:${ss}`;
}

function injectStyles() {
  if (typeof document === 'undefined') return;
  if (document.getElementById(STYLE_ID)) return;

  const style = document.createElement('style');
  style.id = STYLE_ID;
  style.textContent = `
.kira-sysmon {
  --sm-bg: var(--kira-bg-panel, #0b1120);
  --sm-card: var(--kira-bg-card, rgba(15, 23, 42, 0.88));
  --sm-card-hover: rgba(30, 41, 59, 0.92);
  --sm-border: var(--kira-border, rgba(148, 163, 184, 0.16));
  --sm-text: var(--kira-text, #f1f5f9);
  --sm-muted: var(--kira-text-muted, #94a3b8);
  --sm-cyan: var(--kira-accent, #38bdf8);
  --sm-violet: #a78bfa;
  --sm-emerald: #34d399;
  --sm-amber: #fbbf24;
  --sm-rose: #fb7185;
  display: flex;
  flex-direction: column;
  gap: 9px;
  padding: 10px 14px;
  height: 100%;
  box-sizing: border-box;
  overflow-y: auto;
  color: var(--sm-text);
  background: radial-gradient(circle at top right, rgba(56, 189, 248, 0.08), transparent 45%),
              radial-gradient(circle at bottom left, rgba(167, 139, 250, 0.07), transparent 45%),
              var(--sm-bg);
  font-family: var(--kira-font-sans, Inter, system-ui, -apple-system, BlinkMacSystemFont, "Segoe UI", sans-serif);
  font-size: 13px;
  line-height: 1.45;
  -webkit-font-smoothing: antialiased;
}

.kira-sysmon * {
  box-sizing: border-box;
}

.kira-sysmon-header {
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 12px;
  flex-wrap: wrap;
}

.kira-sysmon-title-group {
  display: flex;
  align-items: center;
  gap: 10px;
}

.kira-sysmon-title {
  margin: 0;
  font-size: 15px;
  font-weight: 700;
  letter-spacing: -0.015em;
  color: var(--sm-text);
}

.kira-sysmon-version {
  font-size: 11px;
  font-weight: 600;
  padding: 2px 8px;
  border-radius: 999px;
  background: rgba(56, 189, 248, 0.14);
  color: var(--sm-cyan);
  border: 1px solid rgba(56, 189, 248, 0.28);
  font-family: var(--kira-font-mono, ui-monospace, SFMono-Regular, Menlo, monospace);
}

.kira-sysmon-controls {
  display: flex;
  align-items: center;
  gap: 10px;
}

.kira-sysmon-live-pill {
  display: inline-flex;
  align-items: center;
  gap: 6px;
  padding: 4px 10px;
  border-radius: 999px;
  font-size: 11px;
  font-weight: 600;
  background: rgba(52, 211, 153, 0.12);
  color: var(--sm-emerald);
  border: 1px solid rgba(52, 211, 153, 0.28);
  font-family: var(--kira-font-mono, ui-monospace, SFMono-Regular, Menlo, monospace);
}

.kira-sysmon-live-pill.is-degraded {
  background: rgba(251, 191, 36, 0.12);
  color: var(--sm-amber);
  border-color: rgba(251, 191, 36, 0.3);
}

.kira-doctor-pill {
  display: inline-flex;
  align-items: center;
  gap: 5px;
  padding: 4px 10px;
  border-radius: 999px;
  font-size: 10.5px;
  font-weight: 600;
  line-height: 1.3;
  white-space: nowrap;
  flex-shrink: 0;
  font-family: var(--kira-font-mono, ui-monospace, SFMono-Regular, Menlo, monospace);
  background: rgba(52, 211, 153, 0.12);
  border: 1px solid rgba(52, 211, 153, 0.3);
  color: var(--sm-emerald);
}

.kira-doctor-pill.is-warn {
  background: rgba(251, 191, 36, 0.12);
  border-color: rgba(251, 191, 36, 0.32);
  color: var(--sm-amber);
}

.kira-doctor-pill.is-fail {
  background: rgba(251, 113, 133, 0.12);
  border-color: rgba(251, 113, 133, 0.34);
  color: var(--sm-rose);
}

.kira-sysmon-dot {
  width: 7px;
  height: 7px;
  border-radius: 50%;
  background: currentColor;
  box-shadow: 0 0 8px currentColor;
  animation: kiraSysmonPulse 2s ease-in-out infinite;
}

@keyframes kiraSysmonPulse {
  0%, 100% { opacity: 1; transform: scale(1); }
  50% { opacity: 0.45; transform: scale(0.85); }
}

.kira-sysmon-refresh-btn {
  display: inline-flex;
  align-items: center;
  gap: 6px;
  padding: 5px 12px;
  border-radius: 8px;
  border: 1px solid var(--sm-border);
  background: rgba(30, 41, 59, 0.85);
  color: var(--sm-text);
  font-size: 12px;
  font-weight: 600;
  cursor: pointer;
  transition: background 140ms ease, border-color 140ms ease, transform 100ms ease;
}

.kira-sysmon-refresh-btn:hover {
  background: rgba(51, 65, 85, 0.9);
  border-color: rgba(56, 189, 248, 0.45);
}

.kira-sysmon-refresh-btn:active {
  transform: translateY(1px);
}

.kira-sysmon-refresh-btn:disabled {
  opacity: 0.6;
  cursor: wait;
}

.kira-sysmon-refresh-btn.is-spinning svg {
  animation: kiraSysmonSpin 700ms linear infinite;
}

@keyframes kiraSysmonSpin {
  from { transform: rotate(0deg); }
  to { transform: rotate(360deg); }
}

.kira-sysmon-kpi-grid {
  display: grid;
  grid-template-columns: repeat(4, minmax(0, 1fr));
  gap: 10px;
}

@media (max-width: 760px) {
  .kira-sysmon-kpi-grid {
    grid-template-columns: repeat(2, minmax(0, 1fr));
  }
}

.kira-sysmon-kpi {
  background: var(--sm-card);
  border: 1px solid var(--sm-border);
  border-radius: 10px;
  padding: 8px 11px;
  display: flex;
  flex-direction: column;
  gap: 3px;
  transition: border-color 150ms ease, background 150ms ease;
}

.kira-sysmon-kpi:hover {
  border-color: rgba(56, 189, 248, 0.32);
  background: var(--sm-card-hover);
}

.kira-sysmon-kpi-label {
  font-size: 10.5px;
  font-weight: 600;
  text-transform: uppercase;
  letter-spacing: 0.06em;
  color: var(--sm-muted);
}

.kira-sysmon-kpi-value {
  font-size: 14px;
  font-weight: 700;
  color: var(--sm-text);
  font-family: var(--kira-font-mono, ui-monospace, SFMono-Regular, Menlo, monospace);
  word-break: break-word;
}

.kira-sysmon-kpi-value.is-policy {
  font-size: 11.5px;
  color: var(--sm-emerald);
  line-height: 1.3;
}

.kira-sysmon-kpi-sub {
  font-size: 11px;
  color: var(--sm-muted);
}

.kira-sysmon-kpi-sandbox {
  display: inline-flex;
  align-items: center;
  gap: 4px;
  max-width: 100%;
  font-size: 10px;
  font-weight: 600;
  line-height: 1.25;
  color: var(--sm-emerald);
  font-family: var(--kira-font-mono, ui-monospace, SFMono-Regular, Menlo, monospace);
  white-space: nowrap;
  overflow: hidden;
  text-overflow: ellipsis;
}

.kira-sysmon-kpi-sandbox.is-warn {
  color: var(--sm-amber);
}

.kira-sysmon-kpi-sandbox.is-fail {
  color: var(--sm-rose);
}

.kira-sysmon-kpi-sandbox-text {
  overflow: hidden;
  text-overflow: ellipsis;
  white-space: nowrap;
  min-width: 0;
}

.kira-sysmon-panel {
  background: var(--sm-card);
  border: 1px solid var(--sm-border);
  border-radius: 12px;
  padding: 10px 12px;
  display: flex;
  flex-direction: column;
  gap: 7px;
}

.kira-sysmon-panel-head {
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 10px;
  flex-wrap: wrap;
}

.kira-sysmon-panel-title {
  margin: 0;
  font-size: 13px;
  font-weight: 700;
  letter-spacing: 0.01em;
  color: var(--sm-text);
}

.kira-sysmon-legend {
  display: flex;
  align-items: center;
  gap: 14px;
  font-size: 11.5px;
  font-family: var(--kira-font-mono, ui-monospace, SFMono-Regular, Menlo, monospace);
  color: var(--sm-muted);
}

.kira-sysmon-legend-item {
  display: inline-flex;
  align-items: center;
  gap: 6px;
}

.kira-sysmon-swatch {
  width: 9px;
  height: 9px;
  border-radius: 3px;
}

.kira-sysmon-chart-wrap {
  position: relative;
  width: 100%;
  height: 112px;
  border-radius: 8px;
  background: rgba(2, 6, 23, 0.55);
  border: 1px solid rgba(148, 163, 184, 0.12);
  overflow: hidden;
}

.kira-sysmon-chart-svg {
  display: block;
  width: 100%;
  height: 100%;
}

.kira-sysmon-chart-footer {
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 8px;
  min-width: 0;
  font-size: 11px;
  color: var(--sm-muted);
  font-family: var(--kira-font-mono, ui-monospace, SFMono-Regular, Menlo, monospace);
}

.kira-sysmon-chart-footer > [data-role="chart-stats"] {
  min-width: 0;
  overflow: hidden;
  text-overflow: ellipsis;
  white-space: nowrap;
}

.kira-sysmon-chart-footer > [data-role="last-updated"] {
  flex-shrink: 0;
  white-space: nowrap;
}

.kira-sup-metrics-readout {
  display: inline-flex;
  align-items: center;
  gap: 4px;
  min-width: 0;
  white-space: nowrap;
  overflow: hidden;
  text-overflow: ellipsis;
  font-size: 10.5px;
  font-weight: 600;
  color: var(--sm-cyan);
}

.kira-sup-metrics-readout.is-ok {
  color: var(--sm-emerald);
}

.kira-sup-metrics-readout.is-warn {
  color: var(--sm-amber);
}

.kira-sup-metrics-readout.is-standby {
  color: var(--sm-muted);
}

.kira-crash-count-readout {
  display: inline-flex;
  align-items: center;
  gap: 4px;
  flex-shrink: 0;
  white-space: nowrap;
  font-size: 10.5px;
  font-weight: 600;
  padding: 1px 6px;
  border-radius: 999px;
  border: 1px solid rgba(148, 163, 184, 0.22);
  background: rgba(15, 23, 42, 0.45);
  color: var(--sm-muted);
}

.kira-crash-count-readout.is-ok {
  color: var(--sm-emerald);
  border-color: rgba(52, 211, 153, 0.3);
}

.kira-crash-count-readout.is-warn {
  color: var(--sm-amber);
  border-color: rgba(251, 191, 36, 0.38);
}

.kira-crash-count-readout.is-standby {
  color: var(--sm-muted);
}

.kira-sysmon-status-strip {
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 6px;
  row-gap: 4px;
  padding-top: 6px;
  border-top: 1px solid rgba(148, 163, 184, 0.14);
  flex-wrap: wrap;
  min-height: 26px;
}

.kira-sysmon-status-pills {
  display: flex;
  align-items: center;
  gap: 5px;
  min-width: 0;
  flex-shrink: 1;
  flex-wrap: wrap;
}

.kira-sysmon-meta-pill {
  display: inline-flex;
  align-items: center;
  gap: 4px;
  padding: 2px 7px;
  border-radius: 999px;
  font-size: 10px;
  font-weight: 600;
  white-space: nowrap;
  font-family: var(--kira-font-mono, ui-monospace, SFMono-Regular, Menlo, monospace);
  background: rgba(15, 23, 42, 0.92);
  border: 1px solid rgba(148, 163, 184, 0.22);
  color: var(--sm-text);
}

.kira-sec-badge-row {
  display: inline-flex;
  align-items: center;
  gap: 3px;
  flex-wrap: nowrap;
  flex-shrink: 1;
  min-width: 0;
  overflow: hidden;
}

.kira-sec-badge {
  display: inline-flex;
  align-items: center;
  gap: 3px;
  padding: 1.5px 5px;
  border-radius: 999px;
  font-size: 9px;
  font-weight: 600;
  line-height: 1.35;
  white-space: nowrap;
  flex-shrink: 0;
  font-family: var(--kira-font-mono, ui-monospace, SFMono-Regular, Menlo, monospace);
  background: rgba(52, 211, 153, 0.11);
  border: 1px solid rgba(52, 211, 153, 0.3);
  color: var(--sm-emerald);
}

.kira-sec-badge.is-warn {
  background: rgba(251, 191, 36, 0.12);
  border-color: rgba(251, 191, 36, 0.32);
  color: var(--sm-amber);
}

.kira-sec-badge.is-fail {
  background: rgba(251, 113, 133, 0.12);
  border-color: rgba(251, 113, 133, 0.34);
  color: var(--sm-rose);
}

.kira-sec-badge-dot {
  width: 5px;
  height: 5px;
  border-radius: 50%;
  background: currentColor;
  flex-shrink: 0;
}

.kira-sysmon-meta-pill.is-vulkan {
  background: rgba(56, 189, 248, 0.1);
  border-color: rgba(56, 189, 248, 0.3);
  color: #e0f2fe;
}

.kira-sysmon-meta-pill.is-ai {
  background: rgba(52, 211, 153, 0.1);
  border-color: rgba(52, 211, 153, 0.3);
  color: var(--sm-emerald);
}

.kira-sysmon-meta-pill.is-ai.is-standby {
  background: rgba(167, 139, 250, 0.12);
  border-color: rgba(167, 139, 250, 0.32);
  color: #ddd6fe;
}

.kira-sysmon-meta-pill.is-ai.is-offline {
  background: rgba(251, 191, 36, 0.12);
  border-color: rgba(251, 191, 36, 0.3);
  color: var(--sm-amber);
}

.kira-store-audit-pill {
  background: rgba(52, 211, 153, 0.1);
  border-color: rgba(52, 211, 153, 0.3);
  color: var(--sm-emerald);
}

.kira-store-audit-pill.is-warn {
  background: rgba(251, 191, 36, 0.12);
  border-color: rgba(251, 191, 36, 0.32);
  color: var(--sm-amber);
}

.kira-store-audit-pill.is-fail {
  background: rgba(251, 113, 133, 0.12);
  border-color: rgba(251, 113, 133, 0.34);
  color: var(--sm-rose);
}

.kira-sysmon-mini-dot {
  width: 6px;
  height: 6px;
  border-radius: 50%;
  background: currentColor;
  flex-shrink: 0;
}

.kira-sysmon-pill.is-compact {
  padding: 1px 6px;
  font-size: 9.5px;
  line-height: 1.3;
}

.kira-sysmon-status-hint {
  font-size: 9.5px;
  color: var(--sm-muted);
  white-space: nowrap;
  overflow: hidden;
  text-overflow: ellipsis;
  min-width: 0;
  flex-shrink: 1;
  font-family: var(--kira-font-mono, ui-monospace, SFMono-Regular, Menlo, monospace);
}

.kira-sysmon-icd-list {
  display: flex;
  flex-direction: column;
  gap: 8px;
}

.kira-sysmon-icd-row {
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 12px;
  padding: 10px 12px;
  border-radius: 9px;
  background: rgba(2, 6, 23, 0.45);
  border: 1px solid rgba(148, 163, 184, 0.12);
  transition: border-color 140ms ease, background 140ms ease;
}

.kira-sysmon-icd-row.is-preferred {
  border-color: rgba(56, 189, 248, 0.38);
  background: linear-gradient(90deg, rgba(56, 189, 248, 0.1), rgba(2, 6, 23, 0.45) 60%);
}

.kira-sysmon-icd-main {
  display: flex;
  flex-direction: column;
  gap: 3px;
  min-width: 0;
}

.kira-sysmon-icd-top {
  display: flex;
  align-items: center;
  gap: 8px;
  flex-wrap: wrap;
}

.kira-sysmon-icd-name {
  font-size: 13px;
  font-weight: 700;
  color: var(--sm-text);
  font-family: var(--kira-font-mono, ui-monospace, SFMono-Regular, Menlo, monospace);
}

.kira-sysmon-pill {
  display: inline-flex;
  align-items: center;
  padding: 2px 8px;
  border-radius: 999px;
  font-size: 10px;
  font-weight: 700;
  letter-spacing: 0.05em;
  text-transform: uppercase;
  font-family: var(--kira-font-mono, ui-monospace, SFMono-Regular, Menlo, monospace);
}

.kira-sysmon-pill.is-preferred {
  background: rgba(52, 211, 153, 0.18);
  color: var(--sm-emerald);
  border: 1px solid rgba(52, 211, 153, 0.45);
  box-shadow: 0 0 10px rgba(52, 211, 153, 0.15);
}

.kira-sysmon-pill.is-class {
  background: rgba(148, 163, 184, 0.14);
  color: #cbd5e1;
  border: 1px solid rgba(148, 163, 184, 0.24);
}

.kira-sysmon-icd-lib {
  font-size: 11px;
  color: var(--sm-muted);
  font-family: var(--kira-font-mono, ui-monospace, SFMono-Regular, Menlo, monospace);
  overflow: hidden;
  text-overflow: ellipsis;
  white-space: nowrap;
}

.kira-sysmon-icd-meta {
  display: flex;
  flex-direction: column;
  align-items: flex-end;
  gap: 2px;
  flex-shrink: 0;
  font-family: var(--kira-font-mono, ui-monospace, SFMono-Regular, Menlo, monospace);
}

.kira-sysmon-icd-api {
  font-size: 12px;
  font-weight: 600;
  color: var(--sm-cyan);
}

.kira-sysmon-icd-score {
  font-size: 10.5px;
  color: var(--sm-muted);
}

.kira-sysmon-boot-panel {
  gap: 6px;
}

.kira-sysmon-boot-badges {
  display: flex;
  flex-wrap: wrap;
  align-items: center;
  gap: 6px;
  min-width: 0;
}

.kira-boot-pill {
  display: inline-flex;
  align-items: center;
  gap: 5px;
  max-width: 100%;
  padding: 2.5px 8px;
  border-radius: 999px;
  font-size: 10px;
  font-weight: 600;
  line-height: 1.3;
  font-family: var(--kira-font-mono, ui-monospace, SFMono-Regular, Menlo, monospace);
  background: rgba(52, 211, 153, 0.11);
  border: 1px solid rgba(52, 211, 153, 0.3);
  color: var(--sm-emerald);
  white-space: nowrap;
  overflow: hidden;
  text-overflow: ellipsis;
}

.kira-boot-pill.is-warn {
  background: rgba(251, 191, 36, 0.12);
  border-color: rgba(251, 191, 36, 0.32);
  color: var(--sm-amber);
}

.kira-boot-pill.is-fail {
  background: rgba(251, 113, 133, 0.12);
  border-color: rgba(251, 113, 133, 0.34);
  color: var(--sm-rose);
}

.kira-boot-pill.is-info {
  background: rgba(56, 189, 248, 0.11);
  border-color: rgba(56, 189, 248, 0.3);
  color: #bae6fd;
}

.kira-sysmon-boot-tools-row {
  display: flex;
  flex-wrap: wrap;
  align-items: center;
  gap: 5px;
  padding-top: 5px;
  border-top: 1px solid rgba(148, 163, 184, 0.12);
  min-width: 0;
}

.kira-boot-tools-label {
  font-size: 10px;
  font-weight: 600;
  text-transform: uppercase;
  letter-spacing: 0.05em;
  color: var(--sm-muted);
  margin-right: 2px;
  white-space: nowrap;
}

.kira-boot-tool-chip {
  display: inline-flex;
  align-items: center;
  gap: 4px;
  padding: 1.5px 6px;
  border-radius: 6px;
  font-size: 10px;
  font-weight: 600;
  line-height: 1.3;
  white-space: nowrap;
  font-family: var(--kira-font-mono, ui-monospace, SFMono-Regular, Menlo, monospace);
  background: rgba(15, 23, 42, 0.85);
  border: 1px solid rgba(148, 163, 184, 0.22);
  color: var(--sm-muted);
}

.kira-boot-tool-chip.is-avail {
  background: rgba(52, 211, 153, 0.1);
  border-color: rgba(52, 211, 153, 0.32);
  color: var(--sm-emerald);
}

.kira-boot-tool-chip.is-missing {
  background: rgba(251, 191, 36, 0.08);
  border-color: rgba(251, 191, 36, 0.28);
  color: var(--sm-amber);
}

.kira-sysmon-compositor-panel {
  gap: 8px;
  min-width: 0;
  max-width: 100%;
  overflow: hidden;
}

.kira-comp-subgrid {
  display: grid;
  grid-template-columns: repeat(2, minmax(0, 1fr));
  gap: 8px;
  min-width: 0;
}

@media (max-width: 680px) {
  .kira-comp-subgrid {
    grid-template-columns: minmax(0, 1fr);
  }
}

.kira-comp-subcard {
  display: flex;
  flex-direction: column;
  gap: 6px;
  min-width: 0;
  padding: 8px 10px;
  border-radius: 9px;
  background: rgba(2, 6, 23, 0.48);
  border: 1px solid rgba(148, 163, 184, 0.13);
  overflow: hidden;
}

.kira-comp-subcard-head {
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 8px;
  min-width: 0;
}

.kira-comp-subcard-title {
  font-size: 10.5px;
  font-weight: 700;
  text-transform: uppercase;
  letter-spacing: 0.05em;
  color: var(--sm-muted);
  white-space: nowrap;
  overflow: hidden;
  text-overflow: ellipsis;
}

.kira-comp-subcard-meta {
  font-size: 10px;
  font-weight: 600;
  color: var(--sm-cyan);
  font-family: var(--kira-font-mono, ui-monospace, SFMono-Regular, Menlo, monospace);
  white-space: nowrap;
  flex-shrink: 0;
}

.kira-wd-list {
  display: flex;
  flex-wrap: wrap;
  align-items: center;
  gap: 5px;
  min-width: 0;
}

.kira-wd-chip {
  display: inline-flex;
  align-items: center;
  gap: 5px;
  max-width: 100%;
  min-width: 0;
  padding: 2.5px 7px;
  border-radius: 7px;
  font-size: 10px;
  line-height: 1.3;
  font-family: var(--kira-font-mono, ui-monospace, SFMono-Regular, Menlo, monospace);
  background: rgba(15, 23, 42, 0.86);
  border: 1px solid rgba(148, 163, 184, 0.2);
  color: var(--sm-text);
}

.kira-wd-chip.is-alive {
  border-color: rgba(52, 211, 153, 0.34);
  background: rgba(52, 211, 153, 0.09);
}

.kira-wd-chip.is-stalled {
  border-color: rgba(251, 191, 36, 0.4);
  background: rgba(251, 191, 36, 0.11);
}

.kira-wd-chip.is-unresponsive {
  border-color: rgba(251, 113, 133, 0.44);
  background: rgba(251, 113, 133, 0.13);
}

.kira-wd-name {
  font-weight: 600;
  color: var(--sm-text);
  max-width: 112px;
  overflow: hidden;
  text-overflow: ellipsis;
  white-space: nowrap;
}

.kira-wd-badge {
  display: inline-flex;
  align-items: center;
  padding: 1px 5px;
  border-radius: 999px;
  font-size: 9px;
  font-weight: 700;
  letter-spacing: 0.04em;
  text-transform: uppercase;
  white-space: nowrap;
  flex-shrink: 0;
}

.kira-wd-badge.is-alive {
  background: rgba(52, 211, 153, 0.18);
  color: var(--sm-emerald);
}

.kira-wd-badge.is-stalled {
  background: rgba(251, 191, 36, 0.2);
  color: var(--sm-amber);
}

.kira-wd-badge.is-unresponsive {
  background: rgba(251, 113, 133, 0.22);
  color: var(--sm-rose);
}

.kira-wd-ping {
  font-size: 9.5px;
  color: var(--sm-muted);
  white-space: nowrap;
  flex-shrink: 0;
}

.kira-glass-badges {
  display: flex;
  flex-wrap: wrap;
  align-items: center;
  gap: 5px;
  min-width: 0;
}

.kira-glass-pill {
  display: inline-flex;
  align-items: center;
  gap: 4px;
  max-width: 100%;
  min-width: 0;
  padding: 2.5px 7px;
  border-radius: 999px;
  font-size: 10px;
  font-weight: 600;
  line-height: 1.3;
  white-space: nowrap;
  overflow: hidden;
  text-overflow: ellipsis;
  font-family: var(--kira-font-mono, ui-monospace, SFMono-Regular, Menlo, monospace);
  background: rgba(56, 189, 248, 0.11);
  border: 1px solid rgba(56, 189, 248, 0.3);
  color: #bae6fd;
}

.kira-glass-pill.is-ok {
  background: rgba(52, 211, 153, 0.11);
  border-color: rgba(52, 211, 153, 0.32);
  color: var(--sm-emerald);
}

.kira-glass-pill.is-warn {
  background: rgba(251, 191, 36, 0.12);
  border-color: rgba(251, 191, 36, 0.34);
  color: var(--sm-amber);
}

.kira-glass-pill.is-opaque {
  background: rgba(167, 139, 250, 0.14);
  border-color: rgba(167, 139, 250, 0.36);
  color: #ddd6fe;
}

.kira-daemon-strip-wrap {
  display: flex;
  flex-direction: column;
  gap: 5px;
  padding-top: 6px;
  border-top: 1px solid rgba(148, 163, 184, 0.12);
  min-width: 0;
}

.kira-daemon-strip-head {
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 8px;
  min-width: 0;
}

.kira-daemon-strip {
  display: grid;
  grid-template-columns: repeat(6, minmax(0, 1fr));
  gap: 6px;
  min-width: 0;
}

@media (max-width: 720px) {
  .kira-daemon-strip {
    grid-template-columns: repeat(3, minmax(0, 1fr));
  }
}

@media (max-width: 420px) {
  .kira-daemon-strip {
    grid-template-columns: repeat(2, minmax(0, 1fr));
  }
}

.kira-daemon-chip {
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 4px;
  min-width: 0;
  padding: 4px 7px;
  border-radius: 7px;
  background: rgba(15, 23, 42, 0.85);
  border: 1px solid rgba(148, 163, 184, 0.2);
  font-family: var(--kira-font-mono, ui-monospace, SFMono-Regular, Menlo, monospace);
}

.kira-daemon-chip.is-ok {
  border-color: rgba(52, 211, 153, 0.32);
  background: rgba(52, 211, 153, 0.08);
}

.kira-daemon-chip.is-warn {
  border-color: rgba(251, 191, 36, 0.36);
  background: rgba(251, 191, 36, 0.09);
}

.kira-daemon-chip.is-fail {
  border-color: rgba(251, 113, 133, 0.38);
  background: rgba(251, 113, 133, 0.1);
}

.kira-daemon-chip-left {
  display: inline-flex;
  align-items: center;
  gap: 4px;
  min-width: 0;
  overflow: hidden;
}

.kira-daemon-dot {
  width: 6px;
  height: 6px;
  border-radius: 50%;
  flex-shrink: 0;
  background: var(--sm-muted);
}

.kira-daemon-chip.is-ok .kira-daemon-dot {
  background: var(--sm-emerald);
  box-shadow: 0 0 6px rgba(52, 211, 153, 0.55);
}

.kira-daemon-chip.is-warn .kira-daemon-dot {
  background: var(--sm-amber);
}

.kira-daemon-chip.is-fail .kira-daemon-dot {
  background: var(--sm-rose);
}

.kira-daemon-name {
  font-size: 9.5px;
  font-weight: 700;
  color: var(--sm-text);
  overflow: hidden;
  text-overflow: ellipsis;
  white-space: nowrap;
}

.kira-daemon-state {
  font-size: 8.5px;
  font-weight: 700;
  letter-spacing: 0.03em;
  text-transform: uppercase;
  color: var(--sm-muted);
  white-space: nowrap;
  flex-shrink: 0;
}

.kira-daemon-chip.is-ok .kira-daemon-state {
  color: var(--sm-emerald);
}

.kira-daemon-chip.is-warn .kira-daemon-state {
  color: var(--sm-amber);
}

.kira-daemon-chip.is-fail .kira-daemon-state {
  color: var(--sm-rose);
}

.kira-w26-strip-wrap {
  display: flex;
  flex-direction: column;
  gap: 5px;
  padding-top: 6px;
  border-top: 1px solid rgba(148, 163, 184, 0.12);
  min-width: 0;
  max-width: 100%;
}

.kira-w26-strip-head {
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 8px;
  min-width: 0;
}

.kira-w26-strip {
  display: grid;
  grid-template-columns: repeat(4, minmax(0, 1fr));
  gap: 6px;
  min-width: 0;
  max-width: 100%;
}

@media (max-width: 960px) {
  .kira-w26-strip {
    grid-template-columns: repeat(2, minmax(0, 1fr));
  }
}

@media (max-width: 520px) {
  .kira-w26-strip {
    grid-template-columns: minmax(0, 1fr);
  }
}

.kira-w26-pill {
  display: inline-flex;
  align-items: center;
  gap: 5px;
  min-width: 0;
  max-width: 100%;
  padding: 3.5px 8px;
  border-radius: 999px;
  font-size: 10px;
  font-weight: 600;
  line-height: 1.3;
  font-family: var(--kira-font-mono, ui-monospace, SFMono-Regular, Menlo, monospace);
  background: rgba(52, 211, 153, 0.1);
  border: 1px solid rgba(52, 211, 153, 0.3);
  color: var(--sm-emerald);
  overflow: hidden;
}

.kira-w26-pill.is-info {
  background: rgba(56, 189, 248, 0.1);
  border-color: rgba(56, 189, 248, 0.3);
  color: #bae6fd;
}

.kira-w26-pill.is-warn {
  background: rgba(251, 191, 36, 0.11);
  border-color: rgba(251, 191, 36, 0.34);
  color: var(--sm-amber);
}

.kira-w26-pill.is-fail {
  background: rgba(251, 113, 133, 0.12);
  border-color: rgba(251, 113, 133, 0.36);
  color: var(--sm-rose);
}

.kira-w26-pill-text {
  min-width: 0;
  overflow: hidden;
  text-overflow: ellipsis;
  white-space: nowrap;
}

.kira-w27-strip-wrap {
  display: flex;
  flex-direction: column;
  gap: 6px;
  padding: 8px 10px;
  margin-top: 2px;
  border-radius: 10px;
  background: linear-gradient(135deg, rgba(15, 23, 42, 0.72), rgba(30, 41, 59, 0.56));
  backdrop-filter: blur(14px) saturate(155%);
  -webkit-backdrop-filter: blur(14px) saturate(155%);
  border: 1px solid rgba(56, 189, 248, 0.22);
  box-shadow: inset 0 1px 0 rgba(255, 255, 255, 0.08);
  min-width: 0;
  max-width: 100%;
}

.kira-w27-strip-head {
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 8px;
  min-width: 0;
}

.kira-w27-strip {
  display: grid;
  grid-template-columns: repeat(4, minmax(0, 1fr));
  gap: 6px;
  min-width: 0;
  max-width: 100%;
}

@media (max-width: 960px) {
  .kira-w27-strip {
    grid-template-columns: repeat(2, minmax(0, 1fr));
  }
}

@media (max-width: 520px) {
  .kira-w27-strip {
    grid-template-columns: minmax(0, 1fr);
  }
}

.kira-w27-pill {
  display: inline-flex;
  align-items: center;
  gap: 5px;
  min-width: 0;
  max-width: 100%;
  padding: 4px 8px;
  border-radius: 999px;
  font-size: 10px;
  font-weight: 600;
  line-height: 1.3;
  font-family: var(--kira-font-mono, ui-monospace, SFMono-Regular, Menlo, monospace);
  background: rgba(52, 211, 153, 0.11);
  border: 1px solid rgba(52, 211, 153, 0.32);
  color: var(--sm-emerald);
  overflow: hidden;
}

.kira-w27-pill.is-info {
  background: rgba(56, 189, 248, 0.12);
  border-color: rgba(56, 189, 248, 0.34);
  color: #bae6fd;
}

.kira-w27-pill.is-warn {
  background: rgba(251, 191, 36, 0.12);
  border-color: rgba(251, 191, 36, 0.36);
  color: var(--sm-amber);
}

.kira-w27-pill.is-fail {
  background: rgba(251, 113, 133, 0.13);
  border-color: rgba(251, 113, 133, 0.38);
  color: var(--sm-rose);
}

.kira-w27-pill-text {
  min-width: 0;
  overflow: hidden;
  text-overflow: ellipsis;
  white-space: nowrap;
}

.kira-w28-card {
  display: flex;
  flex-direction: column;
  gap: 7px;
  padding: 9px 10px;
  margin-top: 2px;
  border-radius: 10px;
  background: linear-gradient(135deg, rgba(15, 23, 42, 0.76), rgba(30, 41, 59, 0.58));
  backdrop-filter: blur(14px) saturate(155%);
  -webkit-backdrop-filter: blur(14px) saturate(155%);
  border: 1px solid rgba(56, 189, 248, 0.24);
  box-shadow: inset 0 1px 0 rgba(255, 255, 255, 0.08);
  min-width: 0;
  max-width: 100%;
}

.kira-w28-head {
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 8px;
  min-width: 0;
  flex-wrap: wrap;
}

.kira-w28-metrics-grid {
  display: grid;
  grid-template-columns: repeat(3, minmax(0, 1fr));
  gap: 6px;
  min-width: 0;
  max-width: 100%;
}

@media (max-width: 720px) {
  .kira-w28-metrics-grid {
    grid-template-columns: minmax(0, 1fr);
  }
}

.kira-w28-tile {
  display: flex;
  flex-direction: column;
  gap: 2px;
  min-width: 0;
  padding: 6px 8px;
  border-radius: 8px;
  background: rgba(15, 23, 42, 0.72);
  border: 1px solid rgba(52, 211, 153, 0.26);
  font-family: var(--kira-font-mono, ui-monospace, SFMono-Regular, Menlo, monospace);
}

.kira-w28-tile.is-info {
  border-color: rgba(56, 189, 248, 0.3);
}

.kira-w28-tile.is-warn {
  border-color: rgba(251, 191, 36, 0.36);
}

.kira-w28-tile.is-fail {
  border-color: rgba(251, 113, 133, 0.4);
}

.kira-w28-tile-label {
  font-size: 9.5px;
  font-weight: 700;
  letter-spacing: 0.04em;
  color: var(--sm-muted);
  white-space: nowrap;
  overflow: hidden;
  text-overflow: ellipsis;
}

.kira-w28-tile-value {
  font-size: 11px;
  font-weight: 700;
  color: var(--sm-emerald);
  white-space: nowrap;
  overflow: hidden;
  text-overflow: ellipsis;
}

.kira-w28-tile.is-info .kira-w28-tile-value {
  color: #bae6fd;
}

.kira-w28-tile.is-warn .kira-w28-tile-value {
  color: var(--sm-amber);
}

.kira-w28-tile.is-fail .kira-w28-tile-value {
  color: var(--sm-rose);
}

.kira-w28-tile-sub {
  font-size: 9.5px;
  color: var(--sm-muted);
  white-space: nowrap;
  overflow: hidden;
  text-overflow: ellipsis;
}

.kira-w28-sec-block {
  display: flex;
  flex-direction: column;
  gap: 5px;
  padding-top: 6px;
  border-top: 1px solid rgba(148, 163, 184, 0.14);
  min-width: 0;
}

.kira-w28-sec-head {
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 8px;
  min-width: 0;
}

.kira-w28-sec-title {
  font-size: 10px;
  font-weight: 700;
  letter-spacing: 0.03em;
  color: var(--sm-emerald);
  font-family: var(--kira-font-mono, ui-monospace, SFMono-Regular, Menlo, monospace);
  white-space: nowrap;
  overflow: hidden;
  text-overflow: ellipsis;
}

.kira-w28-sec-title.is-warn {
  color: var(--sm-amber);
}

.kira-w28-sec-title.is-fail {
  color: var(--sm-rose);
}

.kira-w28-sec-pills {
  display: flex;
  align-items: center;
  flex-wrap: wrap;
  gap: 5px;
  min-width: 0;
}

.kira-w28-pill {
  display: inline-flex;
  align-items: center;
  gap: 4px;
  padding: 2.5px 7px;
  border-radius: 999px;
  font-size: 9.5px;
  font-weight: 600;
  line-height: 1.3;
  white-space: nowrap;
  font-family: var(--kira-font-mono, ui-monospace, SFMono-Regular, Menlo, monospace);
  background: rgba(52, 211, 153, 0.11);
  border: 1px solid rgba(52, 211, 153, 0.32);
  color: var(--sm-emerald);
}

.kira-w28-pill.is-info {
  background: rgba(56, 189, 248, 0.12);
  border-color: rgba(56, 189, 248, 0.34);
  color: #bae6fd;
}

.kira-w28-pill.is-warn {
  background: rgba(251, 191, 36, 0.12);
  border-color: rgba(251, 191, 36, 0.36);
  color: var(--sm-amber);
}

.kira-w28-pill.is-fail {
  background: rgba(251, 113, 133, 0.13);
  border-color: rgba(251, 113, 133, 0.38);
  color: var(--sm-rose);
}

.kira-w31-card {
  display: flex;
  flex-direction: column;
  gap: 6px;
  padding: 8px 10px;
  margin-top: 2px;
  border-radius: 10px;
  background: linear-gradient(135deg, rgba(15, 23, 42, 0.8), rgba(30, 41, 59, 0.6));
  backdrop-filter: blur(14px) saturate(155%);
  -webkit-backdrop-filter: blur(14px) saturate(155%);
  border: 1px solid rgba(56, 189, 248, 0.24);
  box-shadow: inset 0 1px 0 rgba(255, 255, 255, 0.08);
  min-width: 0;
  max-width: 100%;
  font-variant-numeric: tabular-nums;
}

.kira-w31-head {
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 8px;
  min-width: 0;
  flex-wrap: wrap;
}

.kira-w31-metrics-grid {
  display: grid;
  grid-template-columns: repeat(2, minmax(0, 1fr));
  gap: 6px;
  min-width: 0;
  max-width: 100%;
}

@media (max-width: 640px) {
  .kira-w31-metrics-grid {
    grid-template-columns: minmax(0, 1fr);
  }
}

.kira-w31-tile {
  display: flex;
  flex-direction: column;
  gap: 3px;
  min-width: 0;
  padding: 6px 8px;
  border-radius: 8px;
  background: rgba(15, 23, 42, 0.74);
  border: 1px solid rgba(52, 211, 153, 0.26);
  font-family: var(--kira-font-mono, ui-monospace, SFMono-Regular, Menlo, monospace);
  font-variant-numeric: tabular-nums;
}

.kira-w31-tile.is-info {
  border-color: rgba(56, 189, 248, 0.32);
}

.kira-w31-tile.is-warn {
  border-color: rgba(251, 191, 36, 0.36);
}

.kira-w31-tile.is-fail {
  border-color: rgba(251, 113, 133, 0.4);
}

.kira-w31-tile.is-muted {
  border-color: rgba(148, 163, 184, 0.26);
}

.kira-w31-tile-head {
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 6px;
  min-width: 0;
}

.kira-w31-tile-label {
  font-size: 9.5px;
  font-weight: 700;
  letter-spacing: 0.04em;
  color: var(--sm-muted);
  white-space: nowrap;
  overflow: hidden;
  text-overflow: ellipsis;
  min-width: 0;
}

.kira-w31-tile-badge {
  display: inline-flex;
  align-items: center;
  gap: 4px;
  flex-shrink: 0;
  padding: 1.5px 6px;
  border-radius: 999px;
  font-size: 9px;
  font-weight: 700;
  letter-spacing: 0.03em;
  line-height: 1.25;
  white-space: nowrap;
  background: rgba(52, 211, 153, 0.13);
  border: 1px solid rgba(52, 211, 153, 0.34);
  color: var(--sm-emerald);
}

.kira-w31-tile.is-info .kira-w31-tile-badge {
  background: rgba(56, 189, 248, 0.13);
  border-color: rgba(56, 189, 248, 0.36);
  color: #bae6fd;
}

.kira-w31-tile.is-warn .kira-w31-tile-badge {
  background: rgba(251, 191, 36, 0.13);
  border-color: rgba(251, 191, 36, 0.38);
  color: var(--sm-amber);
}

.kira-w31-tile.is-fail .kira-w31-tile-badge {
  background: rgba(251, 113, 133, 0.14);
  border-color: rgba(251, 113, 133, 0.4);
  color: var(--sm-rose);
}

.kira-w31-tile.is-muted .kira-w31-tile-badge {
  background: rgba(148, 163, 184, 0.12);
  border-color: rgba(148, 163, 184, 0.3);
  color: var(--sm-muted);
}

.kira-w31-tile-value {
  font-size: 11px;
  font-weight: 700;
  color: var(--sm-emerald);
  white-space: nowrap;
  overflow: hidden;
  text-overflow: ellipsis;
  font-variant-numeric: tabular-nums;
}

.kira-w31-tile.is-info .kira-w31-tile-value {
  color: #bae6fd;
}

.kira-w31-tile.is-warn .kira-w31-tile-value {
  color: var(--sm-amber);
}

.kira-w31-tile.is-fail .kira-w31-tile-value {
  color: var(--sm-rose);
}

.kira-w31-tile.is-muted .kira-w31-tile-value {
  color: var(--sm-text);
}

.kira-w31-tile-sub {
  font-size: 9.5px;
  color: var(--sm-muted);
  white-space: nowrap;
  overflow: hidden;
  text-overflow: ellipsis;
  font-variant-numeric: tabular-nums;
}

/* === Activity Monitor Polish: 5-Card Metric Strip, 6-Binary C11 Footprint Gauge & 6-OS Runtime Grid === */
.kira-sysmon-kpi-grid {
  grid-template-columns: repeat(5, minmax(0, 1fr));
}

@media (max-width: 960px) {
  .kira-sysmon-kpi-grid {
    grid-template-columns: repeat(3, minmax(0, 1fr));
  }
}

@media (max-width: 640px) {
  .kira-sysmon-kpi-grid {
    grid-template-columns: repeat(2, minmax(0, 1fr));
  }
}

.kira-sysmon-kpi {
  box-shadow: inset 0 1px 0 rgba(255, 255, 255, 0.08), 0 4px 14px rgba(2, 6, 23, 0.24);
  backdrop-filter: blur(16px) saturate(145%);
  -webkit-backdrop-filter: blur(16px) saturate(145%);
  font-variant-numeric: tabular-nums;
}

.kira-sysmon-panel {
  box-shadow: inset 0 1px 0 rgba(255, 255, 255, 0.07), 0 6px 20px rgba(2, 6, 23, 0.22);
  backdrop-filter: blur(18px) saturate(150%);
  -webkit-backdrop-filter: blur(18px) saturate(150%);
}

.kira-am-dual-grid {
  display: grid;
  grid-template-columns: minmax(0, 1fr) minmax(0, 1.25fr);
  gap: 9px;
}

@media (max-width: 860px) {
  .kira-am-dual-grid {
    grid-template-columns: minmax(0, 1fr);
  }
}

.kira-footprint-head-meta {
  display: inline-flex;
  align-items: center;
  gap: 8px;
  font-family: var(--kira-font-mono, ui-monospace, SFMono-Regular, Menlo, monospace);
  font-variant-numeric: tabular-nums;
}

.kira-footprint-readout {
  font-size: 12px;
  font-weight: 700;
  color: var(--sm-text);
}

.kira-footprint-budget-pill {
  display: inline-flex;
  align-items: center;
  gap: 5px;
  padding: 2px 8px;
  border-radius: 999px;
  font-size: 10.5px;
  font-weight: 700;
  letter-spacing: 0.03em;
  background: rgba(52, 211, 153, 0.14);
  color: var(--sm-emerald);
  border: 1px solid rgba(52, 211, 153, 0.34);
}

.kira-footprint-budget-pill.is-warn {
  background: rgba(251, 191, 36, 0.14);
  color: var(--sm-amber);
  border-color: rgba(251, 191, 36, 0.36);
}

.kira-footprint-budget-pill.is-fail {
  background: rgba(251, 113, 133, 0.14);
  color: var(--sm-rose);
  border-color: rgba(251, 113, 133, 0.38);
}

.kira-footprint-bar-wrap {
  display: flex;
  flex-direction: column;
  gap: 5px;
}

.kira-footprint-track {
  position: relative;
  display: flex;
  align-items: stretch;
  width: 100%;
  height: 12px;
  border-radius: 999px;
  overflow: hidden;
  background: rgba(2, 6, 23, 0.65);
  border: 1px solid rgba(148, 163, 184, 0.2);
  box-shadow: inset 0 1px 3px rgba(0, 0, 0, 0.45);
}

.kira-footprint-seg {
  height: 100%;
  min-width: 3px;
  transition: width 240ms ease;
  border-right: 1px solid rgba(2, 6, 23, 0.55);
}

.kira-footprint-seg:last-child {
  border-right: none;
}

.kira-footprint-scale {
  display: flex;
  align-items: center;
  justify-content: space-between;
  font-size: 10px;
  color: var(--sm-muted);
  font-family: var(--kira-font-mono, ui-monospace, SFMono-Regular, Menlo, monospace);
  font-variant-numeric: tabular-nums;
}

.kira-footprint-bins {
  display: grid;
  grid-template-columns: repeat(3, minmax(0, 1fr));
  gap: 6px;
}

@media (max-width: 640px) {
  .kira-footprint-bins {
    grid-template-columns: repeat(2, minmax(0, 1fr));
  }
}

.kira-footprint-bin-chip {
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 6px;
  padding: 5px 8px;
  border-radius: 8px;
  background: rgba(2, 6, 23, 0.42);
  border: 1px solid rgba(148, 163, 184, 0.14);
  font-size: 11px;
  font-family: var(--kira-font-mono, ui-monospace, SFMono-Regular, Menlo, monospace);
  font-variant-numeric: tabular-nums;
}

.kira-footprint-bin-left {
  display: inline-flex;
  align-items: center;
  gap: 6px;
  min-width: 0;
}

.kira-footprint-bin-dot {
  width: 7px;
  height: 7px;
  border-radius: 50%;
  flex-shrink: 0;
}

.kira-footprint-bin-name {
  color: var(--sm-text);
  font-weight: 600;
  overflow: hidden;
  text-overflow: ellipsis;
  white-space: nowrap;
}

.kira-footprint-bin-size {
  color: var(--sm-muted);
  font-size: 10.5px;
  flex-shrink: 0;
}

.kira-runtime-grid {
  display: grid;
  grid-template-columns: repeat(3, minmax(0, 1fr));
  gap: 7px;
}

@media (max-width: 640px) {
  .kira-runtime-grid {
    grid-template-columns: repeat(2, minmax(0, 1fr));
  }
}

.kira-runtime-card {
  display: flex;
  flex-direction: column;
  gap: 4px;
  padding: 7px 9px;
  border-radius: 9px;
  background: rgba(2, 6, 23, 0.42);
  border: 1px solid rgba(148, 163, 184, 0.15);
  transition: border-color 140ms ease, background 140ms ease;
}

.kira-runtime-card:hover {
  background: rgba(30, 41, 59, 0.55);
  border-color: rgba(56, 189, 248, 0.34);
}

.kira-runtime-card-top {
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 6px;
}

.kira-runtime-name {
  font-size: 11.5px;
  font-weight: 700;
  color: var(--sm-text);
  white-space: nowrap;
  overflow: hidden;
  text-overflow: ellipsis;
}

.kira-runtime-pill {
  display: inline-flex;
  align-items: center;
  gap: 4px;
  padding: 1px 6px;
  border-radius: 999px;
  font-size: 9.5px;
  font-weight: 700;
  letter-spacing: 0.04em;
  font-family: var(--kira-font-mono, ui-monospace, SFMono-Regular, Menlo, monospace);
  background: rgba(52, 211, 153, 0.14);
  color: var(--sm-emerald);
  border: 1px solid rgba(52, 211, 153, 0.3);
  flex-shrink: 0;
}

.kira-runtime-pill.is-warn {
  background: rgba(251, 191, 36, 0.14);
  color: var(--sm-amber);
  border-color: rgba(251, 191, 36, 0.34);
}

.kira-runtime-detail {
  font-size: 10.5px;
  color: var(--sm-muted);
  white-space: nowrap;
  overflow: hidden;
  text-overflow: ellipsis;
  font-family: var(--kira-font-mono, ui-monospace, SFMono-Regular, Menlo, monospace);
}
`;
  document.head.appendChild(style);
}

/**
 * Parses raw `kira-ctl status` text if the backend returns stdout/raw text.
 */
function parseRawStatusText(raw) {
  if (typeof raw !== 'string' || !raw.trim()) return {};
  const parsed = {};

  const kernelMatch = raw.match(/Host Kernel\s*:\s*([^\n(]+)(?:\(([^)]+)\))?/i);
  if (kernelMatch) {
    parsed.kernel = kernelMatch[1].trim();
    if (kernelMatch[2]) parsed.arch = kernelMatch[2].trim();
  }

  const cpuMatch = raw.match(/Online CPUs\s*:\s*(\d+)/i);
  if (cpuMatch) parsed.cpuCores = Number(cpuMatch[1]);

  const ramMatch = raw.match(/Total RAM\s*:\s*([\d.]+)\s*GiB/i);
  if (ramMatch) parsed.ramGiB = Number(ramMatch[1]);

  const icdRegex =
    /\[\d+\]\s+([A-Z0-9_]+)\s*\|\s*class=([A-Z0-9_]+)\s*\|\s*api=([0-9.]+)(?:\s*\|\s*score=(\d+))?(?:\s*\|\s*lib=([^\s\[]+))?(\s*\[PREFERRED\])?/gi;
  const icds = [];
  let match;
  while ((match = icdRegex.exec(raw)) !== null) {
    icds.push({
      name: match[1],
      deviceClass: match[2],
      apiVersion: match[3],
      score: match[4] ? Number(match[4]) : null,
      lib: match[5] || '',
      preferred: Boolean(match[6]),
    });
  }
  if (icds.length > 0) parsed.icds = icds;

  return parsed;
}

/**
 * Normalizes JSON or text payloads from GET /api/status (including kira_bridge.mjs).
 */
function normalizeStatus(payload) {
  if (!payload || typeof payload !== 'object') {
    return { ...FALLBACK_STATUS, icds: FALLBACK_STATUS.icds.map((i) => ({ ...i })) };
  }

  const rawText = payload.raw || payload.stdout || payload.output || '';
  const fromRaw = parseRawStatusText(rawText);

  const kernelRaw =
    payload.kernel ||
    payload.hostKernel ||
    payload.host_kernel ||
    payload.os?.kernel ||
    fromRaw.kernel ||
    FALLBACK_STATUS.kernel;

  const kernelArchMatch = String(kernelRaw).match(/\(([^)]+)\)/);
  const arch =
    payload.arch ||
    payload.architecture ||
    payload.host?.arch ||
    payload.os?.arch ||
    fromRaw.arch ||
    (kernelArchMatch ? kernelArchMatch[1] : null) ||
    FALLBACK_STATUS.arch;

  let cpuCores =
    payload.cpuCores ??
    payload.cpu_cores ??
    payload.onlineCpus ??
    payload.online_cpus ??
    payload.cpus ??
    payload.cpu?.cores ??
    fromRaw.cpuCores ??
    FALLBACK_STATUS.cpuCores;
  if (Array.isArray(cpuCores)) cpuCores = cpuCores.length;
  cpuCores = Number(cpuCores) || FALLBACK_STATUS.cpuCores;

  let ramGiB = null;
  let ramUsedGiB = null;
  const memObj = payload.ram || payload.memory;
  if (typeof payload.ramGiB === 'number') {
    ramGiB = payload.ramGiB;
  } else if (typeof payload.ram_gib === 'number') {
    ramGiB = payload.ram_gib;
  } else if (typeof payload.totalRamGiB === 'number') {
    ramGiB = payload.totalRamGiB;
  } else if (typeof payload.total_ram_gib === 'number') {
    ramGiB = payload.total_ram_gib;
  } else if (memObj && typeof memObj === 'object') {
    if (typeof memObj.gib === 'number') ramGiB = memObj.gib;
    else if (typeof memObj.totalGiB === 'number') ramGiB = memObj.totalGiB;
    else if (typeof memObj.total_gib === 'number') ramGiB = memObj.total_gib;
    else if (typeof memObj.totalBytes === 'number') ramGiB = memObj.totalBytes / 1073741824;
    else if (typeof memObj.mib === 'number') ramGiB = memObj.mib / 1024;

    if (typeof memObj.usedGiB === 'number') {
      ramUsedGiB = memObj.usedGiB;
    } else if (typeof memObj.mib === 'number' && typeof memObj.freeMib === 'number') {
      ramUsedGiB = Math.max(0, (memObj.mib - memObj.freeMib) / 1024);
    } else if (typeof memObj.usedBytes === 'number') {
      ramUsedGiB = memObj.usedBytes / 1073741824;
    }
  } else if (typeof payload.totalRam === 'string') {
    const m = payload.totalRam.match(/([\d.]+)\s*GiB/i);
    if (m) ramGiB = Number(m[1]);
  } else if (typeof fromRaw.ramGiB === 'number') {
    ramGiB = fromRaw.ramGiB;
  }

  if (!Number.isFinite(ramGiB) || ramGiB <= 0) ramGiB = FALLBACK_STATUS.ramGiB;

  let cpuLoadPct = null;
  const loadArr = payload.host?.loadavg || payload.loadavg || payload.loadAvg;
  if (typeof payload.cpuLoadPct === 'number') cpuLoadPct = payload.cpuLoadPct;
  else if (typeof payload.cpu_load_pct === 'number') cpuLoadPct = payload.cpu_load_pct;
  else if (typeof payload.cpuPercent === 'number') cpuLoadPct = payload.cpuPercent;
  else if (typeof payload.cpu_percent === 'number') cpuLoadPct = payload.cpu_percent;
  else if (typeof payload.cpu?.usagePct === 'number') cpuLoadPct = payload.cpu.usagePct;
  else if (Array.isArray(loadArr) && typeof loadArr[0] === 'number') {
    cpuLoadPct = clamp((loadArr[0] / Math.max(1, cpuCores)) * 100, 1, 100);
  }

  let frameTimeMs = null;
  if (typeof payload.frameTimeMs === 'number') frameTimeMs = payload.frameTimeMs;
  else if (typeof payload.frame_time_ms === 'number') frameTimeMs = payload.frame_time_ms;
  else if (typeof payload.fps === 'number' && payload.fps > 0) frameTimeMs = 1000 / payload.fps;

  const rawIcds =
    payload.vulkan?.icds ||
    payload.vulkanIcds ||
    payload.vulkan_icds ||
    payload.icds ||
    payload.gpus ||
    fromRaw.icds ||
    FALLBACK_STATUS.icds;

  const icds =
    Array.isArray(rawIcds) && rawIcds.length > 0
      ? rawIcds.map((item, idx) => {
          if (typeof item === 'string') {
            return {
              name: item,
              deviceClass: idx === 0 ? 'DISCRETE' : 'INTEGRATED',
              apiVersion: '1.3.230',
              score: null,
              lib: '',
              preferred: idx === 0,
            };
          }
          return {
            name: item.name || item.driver || item.id || `ICD_${idx + 1}`,
            deviceClass: (item.deviceClass || item.class || item.type || 'GPU').toUpperCase(),
            apiVersion: item.apiVersion || item.api_version || item.api || '1.3.0',
            score: typeof item.score === 'number' ? item.score : null,
            lib: item.lib || item.library || item.path || '',
            preferred: Boolean(item.preferred || item.isPreferred || item.is_preferred),
          };
        })
      : FALLBACK_STATUS.icds.map((i) => ({ ...i }));

  if (icds.length > 0 && !icds.some((i) => i.preferred)) {
    icds[0].preferred = true;
  }

  const rawVulkanCount =
    payload.vulkan?.count ?? payload.vulkanCount ?? payload.vulkan_count;
  const vulkanCount =
    typeof rawVulkanCount === 'number' && Number.isFinite(rawVulkanCount) && rawVulkanCount >= 0
      ? rawVulkanCount
      : icds.length;

  const preferredIcd = icds.find((i) => i.preferred) || icds[0];
  const vulkanPreferred =
    payload.vulkan?.preferred ||
    payload.vulkanPreferred ||
    payload.vulkan_preferred ||
    preferredIcd?.name ||
    'AMD_RADV';

  const wxStatus = payload.wx?.status || FALLBACK_STATUS.wxStatus;
  const wxViolations =
    typeof payload.wx?.violations === 'number' ? payload.wx.violations : FALLBACK_STATUS.wxViolations;
  const wxRegions =
    typeof payload.wx?.regions === 'number' ? payload.wx.regions : FALLBACK_STATUS.wxRegions;

  return {
    kernel: String(kernelRaw).replace(/\s*\([^)]+\)\s*$/, '').trim(),
    arch,
    userland: payload.shellVersion
      ? `KiraOS v${payload.shellVersion}`
      : payload.userland || payload.version || FALLBACK_STATUS.userland,
    cpuCores,
    ramGiB,
    ramUsedGiB,
    ramDetail: `${ramGiB.toFixed(2)} GiB`,
    cpuLoadPct,
    frameTimeMs,
    wxStatus,
    wxViolations,
    wxRegions,
    vulkanCount,
    vulkanPreferred: String(vulkanPreferred),
    icds,
  };
}

/**
 * Normalizes JSON or text payloads from GET /api/security (including kira_bridge.mjs).
 */
function normalizeSecurity(payload, statusInfo) {
  if (!payload || typeof payload !== 'object') {
    return { ...FALLBACK_SECURITY };
  }

  const rawText = payload.raw || payload.stdout || payload.output || '';
  const checks = Array.isArray(payload.checks) ? payload.checks : [];
  const wxCheck = checks.find((c) => /W\^X/i.test(String(c?.name || '')));
  const wxCheckDetail = String(wxCheck?.detail || '');

  const violMatch = (wxCheckDetail || rawText).match(/(\d+)\s+violations/i);
  const regMatch = (wxCheckDetail || rawText).match(/across\s+(\d+)\s+regions/i);

  const wxViolations =
    typeof payload.wxViolations === 'number'
      ? payload.wxViolations
      : typeof payload.wx_violations === 'number'
        ? payload.wx_violations
        : typeof payload.violations === 'number'
          ? payload.violations
          : violMatch
            ? Number(violMatch[1])
            : typeof statusInfo?.wxViolations === 'number'
              ? statusInfo.wxViolations
              : FALLBACK_SECURITY.wxViolations;

  const wxClean =
    typeof payload.wxClean === 'boolean'
      ? payload.wxClean
      : typeof payload.wx_clean === 'boolean'
        ? payload.wx_clean
        : wxCheck
          ? wxCheck.status === 'PASS' || /clean/i.test(wxCheckDetail)
          : typeof payload.passed === 'boolean'
            ? payload.passed && wxViolations === 0
            : wxViolations === 0;

  const regions =
    typeof payload.regions === 'number'
      ? payload.regions
      : regMatch
        ? Number(regMatch[1])
        : typeof statusInfo?.wxRegions === 'number'
          ? statusInfo.wxRegions
          : FALLBACK_SECURITY.regions;

  const ed25519 =
    typeof payload.ed25519 === 'boolean'
      ? payload.ed25519
      : payload.signing
        ? /ed25519/i.test(String(payload.signing))
        : true;

  const seccompLandlock =
    typeof payload.seccompLandlock === 'boolean'
      ? payload.seccompLandlock
      : typeof payload.seccomp_landlock === 'boolean'
        ? payload.seccomp_landlock
        : true;

  const summary = String(payload.summary || payload.status || (wxClean ? 'PASS' : 'WARN')).toUpperCase();
  const auditDegraded = payload.ok === false || summary === 'FAIL' || summary === 'WARN';

  const seccompCheck = checks.find((c) => /seccomp|unprivileged_bpf/i.test(String(c?.name || '')));
  const ipcCheck = checks.find((c) => /0600|ipc|socket/i.test(String(c?.name || '')));
  const landlockCheck = checks.find((c) => /landlock/i.test(String(c?.name || '')));

  const bpfDisabled =
    typeof payload.unprivileged_bpf_disabled === 'number'
      ? payload.unprivileged_bpf_disabled >= 1
      : null;

  const seccompBpf =
    typeof payload.seccompBpf === 'boolean'
      ? payload.seccompBpf
      : typeof payload.seccomp_bpf === 'boolean'
        ? payload.seccomp_bpf
        : typeof payload.seccomp === 'boolean'
          ? payload.seccomp
          : seccompCheck
            ? seccompCheck.status === 'PASS'
            : bpfDisabled !== null
              ? bpfDisabled && seccompLandlock
              : seccompLandlock;

  const ipcModeStr = String(
    payload.ipcMode ?? payload.ipc_mode ?? payload.socketMode ?? payload.socket_mode ?? ''
  );
  const ipc0600 =
    typeof payload.ipc0600 === 'boolean'
      ? payload.ipc0600
      : typeof payload.ipc_0600 === 'boolean'
        ? payload.ipc_0600
        : ipcModeStr
          ? /0?600/.test(ipcModeStr)
          : ipcCheck
            ? ipcCheck.status === 'PASS'
            : payload.ok !== false && summary !== 'FAIL';

  const landlock =
    typeof payload.landlock === 'boolean'
      ? payload.landlock
      : typeof payload.landlockEnabled === 'boolean'
        ? payload.landlockEnabled
        : typeof payload.landlock_enabled === 'boolean'
          ? payload.landlock_enabled
          : landlockCheck
            ? landlockCheck.status === 'PASS'
            : seccompLandlock;

  const resolveBadgeState = (enabled, check) => {
    if (!enabled) return 'fail';
    if (check && check.status === 'FAIL') return 'fail';
    if (check && check.status === 'WARN') return 'warn';
    if (auditDegraded) return 'warn';
    return 'ok';
  };

  const posture = [
    {
      key: 'seccomp',
      label: 'Seccomp-BPF',
      state: resolveBadgeState(seccompBpf, seccompCheck),
      detail: seccompCheck?.detail
        ? `Seccomp-BPF: ${seccompCheck.detail}`
        : `Seccomp-BPF: ${seccompBpf ? 'Enforced' : 'Inactive'} · Audit ${summary}`,
    },
    {
      key: 'ipc',
      label: '0600 IPC',
      state: resolveBadgeState(ipc0600, ipcCheck),
      detail: ipcCheck?.detail
        ? `0600 IPC: ${ipcCheck.detail}`
        : `0600 IPC: ${ipc0600 ? 'Owner-only UNIX socket (0600)' : 'Permissive IPC'} · Audit ${summary}`,
    },
    {
      key: 'landlock',
      label: 'Landlock',
      state: resolveBadgeState(landlock, landlockCheck),
      detail: landlockCheck?.detail
        ? `Landlock: ${landlockCheck.detail}`
        : `Landlock: ${landlock ? 'LSM sandbox active' : 'Inactive'} · Audit ${summary}`,
    },
  ];

  const policyLine =
    payload.policyLine ||
    payload.policy_line ||
    payload.policy ||
    [
      wxClean ? 'W^X CLEAN' : `W^X VIOLATIONS (${wxViolations})`,
      ed25519 ? 'Ed25519' : 'Unsigned',
      seccompLandlock ? 'Seccomp+Landlock' : 'Sandbox Off',
    ].join(' | ');

  return {
    wxClean,
    wxViolations,
    regions,
    ed25519,
    seccompLandlock,
    seccompBpf,
    ipc0600,
    landlock,
    posture,
    policyLine: String(policyLine),
    summary,
  };
}

/**
 * Normalizes JSON payloads from GET /api/ai/tools and GET /api/ai/health (KiraMCP v2).
 */
function normalizeAiStatus(payload, healthPayload = null) {
  const hasToolsPayload = Boolean(payload && typeof payload === 'object');
  const hasHealthPayload = Boolean(healthPayload && typeof healthPayload === 'object');

  if (!hasToolsPayload && !hasHealthPayload) {
    return { ...FALLBACK_AI_STATUS };
  }

  const healthOk = hasHealthPayload && healthPayload.ok !== false;
  const rawHealthToolCount = healthOk
    ? (healthPayload.tool_count ?? healthPayload.toolCount)
    : null;
  const liveToolCount =
    typeof rawHealthToolCount === 'number' &&
    Number.isFinite(rawHealthToolCount) &&
    rawHealthToolCount > 0
      ? Math.trunc(rawHealthToolCount)
      : null;

  const healthMcpVersion =
    healthOk &&
    typeof healthPayload.mcp_version === 'number' &&
    Number.isFinite(healthPayload.mcp_version)
      ? `KiraMCP v${healthPayload.mcp_version}`
      : healthOk && typeof healthPayload.protocol === 'string' && healthPayload.protocol.trim()
        ? healthPayload.protocol.trim()
        : null;

  const online = hasToolsPayload ? Boolean(payload.online) : false;
  const fallback = hasToolsPayload ? Boolean(payload.fallback) : true;
  const ok = hasToolsPayload ? payload.ok !== false : healthOk;
  const protocol = String(
    (hasToolsPayload && (payload.protocol || payload.mcpVersion)) ||
      healthMcpVersion ||
      FALLBACK_AI_STATUS.protocol
  );
  const transport = String(
    (hasToolsPayload && payload.transport) || (online ? 'ipc-socket' : 'direct-cli')
  );
  const toolsPayloadCount = hasToolsPayload
    ? Array.isArray(payload.tools)
      ? payload.tools.length
      : typeof payload.tool_count === 'number' && Number.isFinite(payload.tool_count)
        ? Math.trunc(payload.tool_count)
        : typeof payload.toolCount === 'number' && Number.isFinite(payload.toolCount)
          ? Math.trunc(payload.toolCount)
          : 0
    : 0;
  const toolCount = liveToolCount ?? toolsPayloadCount;
  const ready = Boolean(online || healthOk || (ok && (fallback || toolCount > 0)));
  const label = !ready
    ? `${protocol}: Offline`
    : liveToolCount !== null
      ? `${protocol}: ${liveToolCount} ${liveToolCount === 1 ? 'tool' : 'tools'}`
      : `${protocol}: Ready`;

  const ggufParser =
    healthOk && typeof healthPayload.gguf_parser === 'string' && healthPayload.gguf_parser.trim()
      ? healthPayload.gguf_parser.trim()
      : null;
  const ipcHardening =
    healthOk && typeof healthPayload.ipc_hardening === 'string' && healthPayload.ipc_hardening.trim()
      ? healthPayload.ipc_hardening.trim()
      : null;

  return {
    online,
    fallback,
    ready,
    protocol,
    transport,
    toolCount,
    liveToolCount,
    ggufParser,
    ipcHardening,
    label,
  };
}

/**
 * Normalizes JSON payloads from GET /api/sandbox-audit (kira-run --audit-sandbox --json).
 */
function normalizeSandboxAudit(payload) {
  if (!payload || typeof payload !== 'object') {
    return { ...FALLBACK_SANDBOX_AUDIT };
  }

  const seccompAvailable =
    typeof payload.seccomp_available === 'boolean'
      ? payload.seccomp_available
      : typeof payload.seccompAvailable === 'boolean'
        ? payload.seccompAvailable
        : null;

  const seccompMode =
    typeof payload.seccomp_mode === 'number' && Number.isFinite(payload.seccomp_mode)
      ? payload.seccomp_mode
      : typeof payload.seccompMode === 'number' && Number.isFinite(payload.seccompMode)
        ? payload.seccompMode
        : null;

  const landlockAbi =
    typeof payload.landlock_abi === 'number' && Number.isFinite(payload.landlock_abi)
      ? payload.landlock_abi
      : typeof payload.landlockAbi === 'number' && Number.isFinite(payload.landlockAbi)
        ? payload.landlockAbi
        : null;

  const landlockSupported =
    typeof payload.landlock_supported === 'boolean'
      ? payload.landlock_supported
      : typeof payload.landlockSupported === 'boolean'
        ? payload.landlockSupported
        : landlockAbi !== null
          ? landlockAbi >= 1
          : null;

  const rlimitNofileCap =
    typeof payload.rlimit_nofile_cap === 'number' && Number.isFinite(payload.rlimit_nofile_cap)
      ? payload.rlimit_nofile_cap
      : typeof payload.rlimitNofileCap === 'number' && Number.isFinite(payload.rlimitNofileCap)
        ? payload.rlimitNofileCap
        : null;

  const rlimitNofileCurrent =
    typeof payload.rlimit_nofile_current === 'number' &&
    Number.isFinite(payload.rlimit_nofile_current)
      ? payload.rlimit_nofile_current
      : typeof payload.rlimitNofileCurrent === 'number' &&
          Number.isFinite(payload.rlimitNofileCurrent)
        ? payload.rlimitNofileCurrent
        : null;

  const rlimitCoreZero =
    typeof payload.rlimit_core_zero === 'boolean'
      ? payload.rlimit_core_zero
      : typeof payload.rlimitCoreZero === 'boolean'
        ? payload.rlimitCoreZero
        : null;

  const unprivilegedUserns =
    typeof payload.unprivileged_userns === 'boolean'
      ? payload.unprivileged_userns
      : typeof payload.unprivilegedUserns === 'boolean'
        ? payload.unprivilegedUserns
        : null;

  const profiles = Array.isArray(payload.profiles) ? payload.profiles.map(String) : [];

  const available = Boolean(
    payload.ok !== false &&
      (seccompAvailable !== null || landlockAbi !== null || rlimitNofileCap !== null)
  );

  return {
    available,
    seccompAvailable,
    seccompMode,
    landlockAbi,
    landlockSupported,
    rlimitNofileCap,
    rlimitNofileCurrent,
    rlimitCoreZero,
    unprivilegedUserns,
    profiles,
  };
}

/**
 * Normalizes JSON payloads from GET /api/sandbox-check (kira-run --check-sandbox --json).
 */
function normalizeSandboxCheck(payload) {
  if (!payload || typeof payload !== 'object') {
    return { ...FALLBACK_SANDBOX_CHECK };
  }

  const landlockAbi =
    typeof payload.landlock_abi === 'number' && Number.isFinite(payload.landlock_abi)
      ? Math.trunc(payload.landlock_abi)
      : typeof payload.landlockAbi === 'number' && Number.isFinite(payload.landlockAbi)
        ? Math.trunc(payload.landlockAbi)
        : null;

  const landlockSupported =
    typeof payload.landlock_supported === 'boolean'
      ? payload.landlock_supported
      : typeof payload.landlockSupported === 'boolean'
        ? payload.landlockSupported
        : landlockAbi !== null
          ? landlockAbi >= 1
          : null;

  const landlockEnforced =
    typeof payload.landlock_enforced === 'boolean'
      ? payload.landlock_enforced
      : typeof payload.landlockEnforced === 'boolean'
        ? payload.landlockEnforced
        : null;

  const degraded =
    typeof payload.degraded === 'boolean'
      ? payload.degraded
      : landlockEnforced === false
        ? true
        : null;

  const seccompAvailable =
    typeof payload.seccomp_available === 'boolean'
      ? payload.seccomp_available
      : typeof payload.seccompAvailable === 'boolean'
        ? payload.seccompAvailable
        : null;

  const rlimitNofile =
    typeof payload.rlimit_nofile === 'number' && Number.isFinite(payload.rlimit_nofile)
      ? payload.rlimit_nofile
      : typeof payload.rlimitNofile === 'number' && Number.isFinite(payload.rlimitNofile)
        ? payload.rlimitNofile
        : null;

  const rlimitCore =
    typeof payload.rlimit_core === 'number' && Number.isFinite(payload.rlimit_core)
      ? payload.rlimit_core
      : typeof payload.rlimitCore === 'number' && Number.isFinite(payload.rlimitCore)
        ? payload.rlimitCore
        : null;

  const ready =
    typeof payload.ready === 'boolean'
      ? payload.ready
      : seccompAvailable !== null
        ? seccompAvailable
        : null;

  const profile =
    typeof payload.profile === 'string' && payload.profile.trim()
      ? payload.profile.trim()
      : FALLBACK_SANDBOX_CHECK.profile;

  const version =
    typeof payload.version === 'string' && payload.version.trim()
      ? payload.version.trim()
      : FALLBACK_SANDBOX_CHECK.version;

  const available = Boolean(
    payload.ok !== false &&
      (seccompAvailable !== null ||
        landlockAbi !== null ||
        landlockEnforced !== null ||
        degraded !== null ||
        ready !== null)
  );

  return {
    available,
    version,
    profile,
    landlockAbi,
    landlockSupported,
    landlockEnforced,
    degraded,
    seccompAvailable,
    rlimitNofile,
    rlimitCore,
    ready,
  };
}

/**
 * Formats compact Seccomp / Landlock ABI readiness for the Security Policy KPI card.
 */
function formatSandboxReadiness(sandboxCheck, sandboxAudit) {
  const chk = sandboxCheck && sandboxCheck.available ? sandboxCheck : null;
  const aud = sandboxAudit && sandboxAudit.available ? sandboxAudit : null;

  const seccompAvail =
    chk && typeof chk.seccompAvailable === 'boolean'
      ? chk.seccompAvailable
      : aud && typeof aud.seccompAvailable === 'boolean'
        ? aud.seccompAvailable
        : null;

  const landlockAbi =
    chk && typeof chk.landlockAbi === 'number'
      ? chk.landlockAbi
      : aud && typeof aud.landlockAbi === 'number'
        ? aud.landlockAbi
        : null;

  const landlockSupported =
    chk && typeof chk.landlockSupported === 'boolean'
      ? chk.landlockSupported
      : aud && typeof aud.landlockSupported === 'boolean'
        ? aud.landlockSupported
        : landlockAbi !== null
          ? landlockAbi >= 1
          : null;

  const landlockEnforced =
    chk && typeof chk.landlockEnforced === 'boolean' ? chk.landlockEnforced : null;

  const degraded =
    chk && typeof chk.degraded === 'boolean' ? chk.degraded : null;

  const isDegraded = degraded === true || landlockEnforced === false;

  const ready = chk && typeof chk.ready === 'boolean' ? chk.ready : seccompAvail;

  const seccompText =
    seccompAvail === true ? 'Seccomp OK' : seccompAvail === false ? 'Seccomp Off' : 'Seccomp Ready';
  const landlockText = isDegraded
    ? 'Landlock Degraded'
    : typeof landlockAbi === 'number'
      ? landlockSupported && landlockAbi >= 1
        ? `Landlock ABI v${landlockAbi}`
        : 'Landlock ABI N/A'
      : 'Landlock Ready';

  let state = 'ok';
  if (seccompAvail === false || ready === false) {
    state = 'fail';
  } else if (isDegraded) {
    state = 'warn';
  } else if (typeof landlockAbi === 'number' && (!landlockSupported || landlockAbi < 1)) {
    state = 'warn';
  }

  const label =
    isDegraded && seccompAvail !== false && ready !== false
      ? 'Seccomp OK · Landlock Degraded'
      : `${seccompText} · ${landlockText}`;

  const parts = [
    `Sandbox (${chk?.profile || 'strict'}): ${
      ready === false ? 'Not Ready' : isDegraded ? 'Degraded' : 'Ready'
    }`,
    `Seccomp-BPF: ${seccompAvail === false ? 'Unavailable' : 'Available'}`,
    isDegraded
      ? typeof landlockAbi === 'number'
        ? `Landlock ABI ${landlockAbi} (degraded / not enforced)`
        : 'Landlock Degraded (not enforced)'
      : typeof landlockAbi === 'number'
        ? landlockSupported && landlockAbi >= 1
          ? `Landlock ABI v${landlockAbi}`
          : `Landlock ABI ${landlockAbi} (fail-open)`
        : 'Landlock ABI pending',
  ];
  if (chk && typeof chk.rlimitNofile === 'number') {
    parts.push(`NOFILE=${chk.rlimitNofile < 0 ? 'unlimited' : chk.rlimitNofile}`);
  }
  if (chk && typeof chk.rlimitCore === 'number') {
    parts.push(`CORE=${chk.rlimitCore < 0 ? 'unlimited' : chk.rlimitCore}`);
  }
  parts.push(chk ? 'Live sandboxCheck' : aud ? 'Live sandboxAudit' : 'Fallback');

  return {
    label,
    state,
    title: parts.join(' · '),
  };
}

/**
 * Normalizes JSON payloads from GET /api/doctor (kira-ctl doctor --json).
 */
function normalizeDoctor(payload) {
  if (!payload || typeof payload !== 'object') {
    return { ...FALLBACK_DOCTOR };
  }

  const wxViolations =
    typeof payload.wx_violations === 'number' && Number.isFinite(payload.wx_violations)
      ? payload.wx_violations
      : typeof payload.wxViolations === 'number' && Number.isFinite(payload.wxViolations)
        ? payload.wxViolations
        : 0;

  const wxClean =
    typeof payload.wx_clean === 'boolean'
      ? payload.wx_clean
      : typeof payload.wxClean === 'boolean'
        ? payload.wxClean
        : wxViolations === 0;

  const kptrRestrict =
    typeof payload.kptr_restrict === 'number' && Number.isFinite(payload.kptr_restrict)
      ? payload.kptr_restrict
      : typeof payload.kptrRestrict === 'number' && Number.isFinite(payload.kptrRestrict)
        ? payload.kptrRestrict
        : null;

  const unprivilegedBpfDisabled =
    typeof payload.unprivileged_bpf_disabled === 'number' &&
    Number.isFinite(payload.unprivileged_bpf_disabled)
      ? payload.unprivileged_bpf_disabled
      : typeof payload.unprivilegedBpfDisabled === 'number' &&
          Number.isFinite(payload.unprivilegedBpfDisabled)
        ? payload.unprivilegedBpfDisabled
        : null;

  const vulkanCount =
    typeof payload.vulkan_count === 'number' && Number.isFinite(payload.vulkan_count)
      ? payload.vulkan_count
      : typeof payload.vulkanCount === 'number' && Number.isFinite(payload.vulkanCount)
        ? payload.vulkanCount
        : null;

  const supervisorReachable =
    typeof payload.supervisor_reachable === 'boolean'
      ? payload.supervisor_reachable
      : typeof payload.supervisorReachable === 'boolean'
        ? payload.supervisorReachable
        : null;

  const rawStatus = payload.status || (payload.ok === false ? 'WARN' : wxClean ? 'PASS' : 'FAIL');
  const status = String(rawStatus).toUpperCase();
  const version =
    typeof payload.version === 'string' && payload.version.trim()
      ? payload.version.trim()
      : FALLBACK_DOCTOR.version;

  const available = Boolean(
    payload.ok !== false &&
      (typeof payload.status === 'string' ||
        typeof payload.wx_clean === 'boolean' ||
        typeof payload.wxClean === 'boolean' ||
        unprivilegedBpfDisabled !== null)
  );

  return {
    available,
    version,
    status,
    wxClean,
    wxViolations,
    kptrRestrict,
    unprivilegedBpfDisabled,
    vulkanCount,
    supervisorReachable,
  };
}

/**
 * Formats the compact .kira-doctor-pill label, state, and tooltip.
 */
function formatDoctorPill(doctor) {
  const doc = doctor && typeof doctor === 'object' ? doctor : FALLBACK_DOCTOR;
  const statusText = doc.status || 'PASS';
  const wxText = doc.wxClean ? 'W^X Clean' : `W^X ${doc.wxViolations}V`;
  const bpfVal =
    typeof doc.unprivilegedBpfDisabled === 'number' ? doc.unprivilegedBpfDisabled : 1;
  const label = `Doctor: ${statusText} · ${wxText} · BPF=${bpfVal}`;

  let state = 'ok';
  if (statusText === 'FAIL' || !doc.wxClean) {
    state = 'fail';
  } else if (statusText === 'WARN' || bpfVal < 1) {
    state = 'warn';
  }

  const parts = [`KiraOS Doctor ${statusText}`, `${wxText} (${doc.wxViolations} violations)`, `BPF=${bpfVal}`];
  if (typeof doc.kptrRestrict === 'number') parts.push(`kptr_restrict=${doc.kptrRestrict}`);
  if (typeof doc.vulkanCount === 'number') parts.push(`Vulkan ICDs=${doc.vulkanCount}`);
  if (typeof doc.supervisorReachable === 'boolean') {
    parts.push(`Supervisor=${doc.supervisorReachable ? 'online' : 'standby'}`);
  }
  parts.push(doc.available ? 'Live' : 'Fallback');

  return {
    label,
    state,
    title: parts.join(' · '),
  };
}

/**
 * Normalizes JSON payloads from GET /api/pkg-audit (kira-pkg audit-store --json).
 */
function normalizePkgAudit(payload) {
  if (!payload || typeof payload !== 'object') {
    return { ...FALLBACK_PKG_AUDIT, issues: [] };
  }

  const checked =
    typeof payload.checked === 'number' && Number.isFinite(payload.checked)
      ? Math.max(0, Math.trunc(payload.checked))
      : 0;
  const passed =
    typeof payload.passed === 'number' && Number.isFinite(payload.passed)
      ? Math.max(0, Math.trunc(payload.passed))
      : typeof payload.healthy === 'number' && Number.isFinite(payload.healthy)
        ? Math.max(0, Math.trunc(payload.healthy))
        : 0;
  const failed =
    typeof payload.failed === 'number' && Number.isFinite(payload.failed)
      ? Math.max(0, Math.trunc(payload.failed))
      : 0;

  const issues = Array.isArray(payload.issues) ? payload.issues.map(String) : [];
  const issueCount =
    typeof payload.issues === 'number' && Number.isFinite(payload.issues)
      ? Math.max(0, Math.trunc(payload.issues))
      : issues.length;

  const rawMode = payload.store_mode ?? payload.storeMode ?? payload.mode;
  const storeMode =
    typeof rawMode === 'string' && rawMode.trim()
      ? rawMode.trim()
      : FALLBACK_PKG_AUDIT.storeMode;

  const ok =
    typeof payload.ok === 'boolean'
      ? payload.ok
      : failed === 0 && issueCount === 0;

  const version =
    typeof payload.version === 'string' && payload.version.trim()
      ? payload.version.trim()
      : FALLBACK_PKG_AUDIT.version;

  const available = Boolean(
    typeof payload.ok === 'boolean' ||
      typeof payload.store_mode === 'string' ||
      typeof payload.storeMode === 'string' ||
      typeof payload.checked === 'number'
  );

  return {
    available,
    version,
    ok,
    checked,
    passed,
    failed,
    storeMode,
    issues,
  };
}

/**
 * Formats the compact .kira-store-audit-pill label, state, and tooltip.
 */
function formatStoreAuditPill(pkgAudit) {
  const audit = pkgAudit && typeof pkgAudit === 'object' ? pkgAudit : FALLBACK_PKG_AUDIT;
  const mode = audit.storeMode || '0755';
  const issueCount = Array.isArray(audit.issues) ? audit.issues.length : 0;
  const hasFail = !audit.ok || audit.failed > 0 || issueCount > 0;
  const statusTag = hasFail ? 'FAIL' : 'OK';
  const state = hasFail ? 'fail' : 'ok';
  const label = `Store ${statusTag} · ${mode}`;

  const parts = [
    `KiraOS Store Audit ${statusTag}`,
    `mode ${mode}`,
    `checked=${audit.checked}`,
    `passed=${audit.passed}`,
    `failed=${audit.failed}`,
  ];
  if (issueCount > 0) parts.push(`issues=${issueCount}`);
  parts.push(audit.available ? 'Live' : 'Fallback');

  return {
    label,
    state,
    title: parts.join(' · '),
  };
}

/**
 * Normalizes JSON payloads from GET /api/boot/initramfs (initramfs_stage + iso_toolchain).
 */
function normalizeBootInitramfs(payload) {
  if (!payload || typeof payload !== 'object') {
    return {
      ...FALLBACK_BOOT_INITRAMFS,
      deterministic: { ...FALLBACK_BOOT_INITRAMFS.deterministic },
      stage: { ...FALLBACK_BOOT_INITRAMFS.stage, tools: [] },
      toolchain: { ...FALLBACK_BOOT_INITRAMFS.toolchain, tools: [] },
      hostTools: [],
      probeErrors: [],
    };
  }

  const rawDet = payload.deterministic_packing ?? payload.deterministicPacking ?? null;
  const deterministic = {
    sourceDateEpoch:
      typeof rawDet?.source_date_epoch === 'boolean'
        ? rawDet.source_date_epoch
        : typeof rawDet?.sourceDateEpoch === 'boolean'
          ? rawDet.sourceDateEpoch
          : FALLBACK_BOOT_INITRAMFS.deterministic.sourceDateEpoch,
    regularInit0755:
      typeof rawDet?.regular_init_0755 === 'boolean'
        ? rawDet.regular_init_0755
        : typeof rawDet?.regularInit0755 === 'boolean'
          ? rawDet.regularInit0755
          : FALLBACK_BOOT_INITRAMFS.deterministic.regularInit0755,
    newroot:
      typeof rawDet?.newroot === 'boolean'
        ? rawDet.newroot
        : FALLBACK_BOOT_INITRAMFS.deterministic.newroot,
    fullIsoSha256sums:
      typeof rawDet?.full_iso_sha256sums === 'boolean'
        ? rawDet.full_iso_sha256sums
        : typeof rawDet?.fullIsoSha256sums === 'boolean'
          ? rawDet.fullIsoSha256sums
          : FALLBACK_BOOT_INITRAMFS.deterministic.fullIsoSha256sums,
  };

  const rawStage = payload.initramfs_stage ?? payload.initramfsStage ?? null;
  const stagePresent = Boolean(rawStage && typeof rawStage === 'object' && !Array.isArray(rawStage));
  const stageTools = [];
  if (stagePresent) {
    const prereqs = rawStage.prerequisites;
    if (prereqs && typeof prereqs === 'object' && !Array.isArray(prereqs)) {
      for (const [name, info] of Object.entries(prereqs)) {
        if (info && typeof info === 'object') {
          stageTools.push({
            name: String(name),
            available: Boolean(info.present ?? info.available),
            path: typeof info.path === 'string' && info.path.trim() ? info.path.trim() : null,
            executable: typeof info.executable === 'boolean' ? info.executable : null,
            source: 'initramfs_stage',
          });
        }
      }
    } else {
      const stageFlagMap = [
        ['build/kira-init', rawStage.kira_init_present],
        ['cpio', rawStage.cpio_present],
        ['gzip', rawStage.gzip_present],
        ['busybox', rawStage.busybox_present],
      ];
      for (const [name, val] of stageFlagMap) {
        if (typeof val === 'boolean') {
          stageTools.push({
            name,
            available: val,
            path: null,
            executable: null,
            source: 'initramfs_stage',
          });
        }
      }
    }
  }

  const stage = {
    present: stagePresent,
    ok: stagePresent && typeof rawStage.ok === 'boolean' ? rawStage.ok : null,
    canPackNative:
      stagePresent && typeof rawStage.can_pack_native === 'boolean'
        ? rawStage.can_pack_native
        : null,
    python3Fallback:
      stagePresent && typeof rawStage.python3_fallback === 'boolean'
        ? rawStage.python3_fallback
        : null,
    tools: stageTools,
  };

  const rawToolchain = payload.iso_toolchain ?? payload.isoToolchain ?? null;
  const toolchainPresent = Boolean(
    rawToolchain && typeof rawToolchain === 'object' && !Array.isArray(rawToolchain)
  );
  const toolchainTools = [];
  if (toolchainPresent && rawToolchain.tools && typeof rawToolchain.tools === 'object') {
    for (const [name, info] of Object.entries(rawToolchain.tools)) {
      if (info && typeof info === 'object') {
        toolchainTools.push({
          name: String(name),
          available: Boolean(info.available ?? info.present),
          path: typeof info.path === 'string' && info.path.trim() ? info.path.trim() : null,
          executable: null,
          source: 'iso_toolchain',
        });
      }
    }
  }

  const toolchain = {
    present: toolchainPresent,
    isoReady:
      toolchainPresent && typeof rawToolchain.iso_ready === 'boolean'
        ? rawToolchain.iso_ready
        : null,
    initramfsReady:
      toolchainPresent && typeof rawToolchain.initramfs_ready === 'boolean'
        ? rawToolchain.initramfs_ready
        : null,
    qemuReady:
      toolchainPresent && typeof rawToolchain.qemu_ready === 'boolean'
        ? rawToolchain.qemu_ready
        : null,
    binariesReady:
      toolchainPresent && typeof rawToolchain.binaries_ready === 'boolean'
        ? rawToolchain.binaries_ready
        : null,
    tools: toolchainTools,
  };

  // Merge probed host tools from initramfs_stage and iso_toolchain without losing honesty
  const mergedMap = new Map();
  for (const item of [...stageTools, ...toolchainTools]) {
    const existing = mergedMap.get(item.name);
    if (!existing) {
      mergedMap.set(item.name, { ...item });
    } else {
      mergedMap.set(item.name, {
        ...existing,
        available: existing.available || item.available,
        path: existing.path || item.path,
        source:
          existing.source === item.source ? existing.source : 'initramfs_stage+iso_toolchain',
      });
    }
  }
  const hostTools = Array.from(mergedMap.values());

  const probeErrors = Array.isArray(payload.probe_errors)
    ? payload.probe_errors.map((e) =>
        typeof e === 'string' ? e : `${e?.probe || 'probe'}: ${e?.error || 'failed'}`
      )
    : [];

  const version =
    typeof payload.version === 'string' && payload.version.trim()
      ? payload.version.trim()
      : FALLBACK_BOOT_INITRAMFS.version;

  const available = Boolean(
    payload.ok !== false && (stagePresent || toolchainPresent || rawDet !== null)
  );

  return {
    available,
    version,
    deterministic,
    stage,
    toolchain,
    hostTools,
    probeErrors,
  };
}

/**
 * Formats Boot, Initramfs & ISO Readiness badges and toolchain summary.
 */
function formatBootReadiness(bootData) {
  const data = bootData && typeof bootData === 'object' ? bootData : FALLBACK_BOOT_INITRAMFS;
  const det = data.deterministic || FALLBACK_BOOT_INITRAMFS.deterministic;
  const stage = data.stage || FALLBACK_BOOT_INITRAMFS.stage;
  const toolchain = data.toolchain || FALLBACK_BOOT_INITRAMFS.toolchain;
  const hostTools = Array.isArray(data.hostTools) ? data.hostTools : [];

  const detOk = Boolean(det.sourceDateEpoch && det.regularInit0755 && det.newroot);
  const detBadge = {
    label: detOk
      ? 'SOURCE_DATE_EPOCH · /init 0755 + /newroot'
      : 'Initramfs Deterministic Check: Partial',
    state: detOk ? 'ok' : 'warn',
    title: `Deterministic initramfs packing: SOURCE_DATE_EPOCH=${det.sourceDateEpoch ? 'on' : 'off'} · /init 0755=${det.regularInit0755 ? 'yes' : 'no'} · /newroot=${det.newroot ? 'yes' : 'no'}`,
  };

  const shaOk = Boolean(det.fullIsoSha256sums);
  const shaBadge = {
    label: shaOk
      ? 'ISO SHA256SUMS · grub.cfg, kiraos.conf, system/shell/*'
      : 'ISO SHA256SUMS · Partial Coverage',
    state: shaOk ? 'ok' : 'warn',
    title: shaOk
      ? 'Full etc/kira/SHA256SUMS coverage verified for boot/grub/grub.cfg, boot/loader/entries/kiraos.conf, system/shell/*, system/bin/*, and etc/os-release'
      : 'ISO SHA256SUMS coverage incomplete',
  };

  const availCount = hostTools.filter((t) => t.available).length;
  const missingCount = hostTools.length - availCount;

  let packLabel = 'Pack: Probe Pending';
  let packState = 'info';
  if (stage.present) {
    if (stage.canPackNative) {
      packLabel = 'Initramfs: Native CPIO+gzip';
      packState = 'ok';
    } else if (stage.python3Fallback && stage.ok) {
      packLabel = 'Initramfs: Python3 Fallback';
      packState = 'warn';
    } else {
      packLabel = 'Initramfs: Missing Prereqs';
      packState = 'fail';
    }
  }

  let isoLabel = 'ISO Toolchain: Pending';
  let isoState = 'info';
  if (toolchain.present) {
    if (toolchain.isoReady && toolchain.binariesReady !== false) {
      isoLabel = 'UEFI ISO: Host Ready';
      isoState = 'ok';
    } else if (toolchain.binariesReady === false) {
      isoLabel = 'UEFI ISO: Binaries Missing';
      isoState = 'fail';
    } else {
      isoLabel = 'UEFI ISO: Missing Host Tools';
      isoState = 'warn';
    }
  }

  const summaryText =
    hostTools.length > 0
      ? `${availCount}/${hostTools.length} host tools available (${missingCount} missing)`
      : data.available
        ? 'Live probe · no tool rows'
        : 'Awaiting live probe';

  return {
    detBadge,
    shaBadge,
    packBadge: {
      label: packLabel,
      state: packState,
      title: stage.present
        ? `initramfs_stage: ok=${stage.ok} · native_cpio=${stage.canPackNative} · python3_fallback=${stage.python3Fallback}`
        : 'initramfs_stage probe not yet received',
    },
    isoBadge: {
      label: isoLabel,
      state: isoState,
      title: toolchain.present
        ? `iso_toolchain: iso_ready=${toolchain.isoReady} · initramfs_ready=${toolchain.initramfsReady} · qemu_ready=${toolchain.qemuReady} · binaries_ready=${toolchain.binariesReady}`
        : 'iso_toolchain probe not yet received',
    },
    summaryText,
    hostTools,
  };
}

/**
 * Normalizes JSON payloads from GET /api/supervisor/metrics (kira-ctl supervisor-metrics).
 */
function normalizeSupervisorMetrics(payload) {
  if (!payload || typeof payload !== 'object') {
    return { ...FALLBACK_SUPERVISOR_METRICS };
  }

  const nested =
    (payload.metrics && typeof payload.metrics === 'object' ? payload.metrics : null) ||
    (payload.supervisor && typeof payload.supervisor === 'object' ? payload.supervisor : null) ||
    {};

  const rawPid =
    payload.pid ??
    payload.supervisor_pid ??
    payload.supervisorPid ??
    nested.pid ??
    nested.supervisor_pid ??
    nested.supervisorPid;
  const pid =
    typeof rawPid === 'number' && Number.isFinite(rawPid) && rawPid > 0
      ? Math.trunc(rawPid)
      : null;

  const rawUptime =
    payload.uptime_sec ??
    payload.uptimeSec ??
    payload.uptime ??
    nested.uptime_sec ??
    nested.uptimeSec ??
    nested.uptime;
  const uptimeSec =
    typeof rawUptime === 'number' && Number.isFinite(rawUptime) && rawUptime >= 0
      ? Math.floor(rawUptime)
      : null;

  const rawRestarts =
    payload.total_restarts ??
    payload.totalRestarts ??
    payload.restarts ??
    nested.total_restarts ??
    nested.totalRestarts ??
    nested.restarts;
  const hasRestarts =
    typeof rawRestarts === 'number' && Number.isFinite(rawRestarts) && rawRestarts >= 0;
  const totalRestarts = hasRestarts ? Math.trunc(rawRestarts) : 0;

  const toCount = (a, b, c, d) => {
    const v = a ?? b ?? c ?? d;
    return typeof v === 'number' && Number.isFinite(v) && v >= 0 ? Math.trunc(v) : null;
  };

  const serviceCount = toCount(
    payload.service_count,
    payload.serviceCount,
    nested.service_count,
    nested.serviceCount
  );
  const managedCount = toCount(
    payload.managed_count,
    payload.managedCount,
    nested.managed_count,
    nested.managedCount
  );
  const runningCount = toCount(
    payload.running_count,
    payload.runningCount,
    nested.running_count,
    nested.runningCount
  );
  const haltedCount = toCount(
    payload.halted_count,
    payload.haltedCount,
    nested.halted_count,
    nested.haltedCount
  );
  const auditEventsLogged = toCount(
    payload.audit_events_logged,
    payload.auditEventsLogged,
    nested.audit_events_logged,
    nested.auditEventsLogged
  );

  const online = Boolean(payload.ok !== false && (pid !== null || uptimeSec !== null));
  const available = Boolean(payload.ok !== false && (online || hasRestarts));

  return {
    available,
    online,
    pid,
    uptimeSec,
    totalRestarts,
    serviceCount,
    managedCount,
    runningCount,
    haltedCount,
    auditEventsLogged,
  };
}

function formatUptimeCompact(sec) {
  if (typeof sec !== 'number' || !Number.isFinite(sec) || sec < 0) return '—';
  const s = Math.floor(sec);
  if (s < 60) return `${s}s`;
  if (s < 3600) return `${Math.floor(s / 60)}m ${s % 60}s`;
  if (s < 86400) return `${Math.floor(s / 3600)}h ${Math.floor((s % 3600) / 60)}m`;
  return `${Math.floor(s / 86400)}d ${Math.floor((s % 86400) / 3600)}h`;
}

/**
 * Formats compact supervisor metrics (PID, uptime, total restarts) for the telemetry footer.
 */
function formatSupervisorMetrics(metrics) {
  const m = metrics && typeof metrics === 'object' ? metrics : FALLBACK_SUPERVISOR_METRICS;
  const pidText = typeof m.pid === 'number' ? String(m.pid) : '—';
  const upText = formatUptimeCompact(m.uptimeSec);
  const restarts = typeof m.totalRestarts === 'number' ? m.totalRestarts : 0;
  const restartUnit = restarts === 1 ? 'restart' : 'restarts';
  const label = `Sup PID ${pidText} · up ${upText} · ${restarts} ${restartUnit}`;

  let state = 'standby';
  if (m.online || m.available) {
    state = (typeof m.haltedCount === 'number' && m.haltedCount > 0) || restarts > 0 ? 'warn' : 'ok';
  }

  const parts = [
    `Supervisor PID: ${pidText}`,
    `Uptime: ${upText}`,
    `Total Restarts: ${restarts}`,
  ];
  if (typeof m.runningCount === 'number' && typeof m.managedCount === 'number') {
    parts.push(`Services: ${m.runningCount}/${m.managedCount} running`);
  }
  if (typeof m.haltedCount === 'number' && m.haltedCount > 0) {
    parts.push(`Halted: ${m.haltedCount}`);
  }
  if (typeof m.auditEventsLogged === 'number') {
    parts.push(`Audit Events: ${m.auditEventsLogged}`);
  }
  parts.push(m.available ? 'Live' : 'Standby');

  return {
    label,
    state,
    title: parts.join(' · '),
  };
}

/**
 * Normalizes GET /api/crashes (or window.__KIRA_INITIAL_DATA.crashList) payload.
 */
function normalizeCrashList(payload) {
  if (!payload) {
    return { available: false, count: 0, latestName: null };
  }
  if (Array.isArray(payload)) {
    const first = payload[0];
    const latestName =
      first && typeof first === 'object'
        ? first.name || first.file || null
        : typeof first === 'string'
          ? first
          : null;
    return { available: true, count: payload.length, latestName };
  }
  if (typeof payload !== 'object') {
    return { available: false, count: 0, latestName: null };
  }
  const srcObj =
    payload.data && typeof payload.data === 'object' && !Array.isArray(payload.data)
      ? payload.data
      : payload;
  const list = Array.isArray(srcObj.reports)
    ? srcObj.reports
    : Array.isArray(srcObj.crashes)
      ? srcObj.crashes
      : Array.isArray(srcObj.items)
        ? srcObj.items
        : null;
  const rawCount =
    typeof srcObj.count === 'number' && Number.isFinite(srcObj.count)
      ? srcObj.count
      : typeof srcObj.total === 'number' && Number.isFinite(srcObj.total)
        ? srcObj.total
        : list
          ? list.length
          : null;
  const count = rawCount !== null && rawCount >= 0 ? Math.floor(rawCount) : 0;
  const first = list && list.length > 0 ? list[0] : null;
  const latestName =
    first && typeof first === 'object'
      ? first.name || first.file || null
      : typeof first === 'string'
        ? first
        : null;
  const available = Boolean(
    rawCount !== null || list !== null || srcObj.ok === true || payload.ok === true
  );
  return { available, count, latestName };
}

/**
 * Formats compact crash-count indicator ("Crashes: 0" or "Crashes: N") for the telemetry footer.
 */
function formatCrashCountBadge(crashList) {
  const c = crashList && typeof crashList === 'object' ? crashList : { available: false, count: 0, latestName: null };
  const count = typeof c.count === 'number' && Number.isFinite(c.count) && c.count >= 0 ? Math.floor(c.count) : 0;
  const state = count > 0 ? 'warn' : c.available ? 'ok' : 'standby';
  const parts = [`Crash reports: ${count}`];
  if (c.latestName) {
    parts.push(`Latest: ${c.latestName}`);
  }
  parts.push(c.available ? 'Live' : 'Standby');
  return {
    label: `Crashes: ${count}`,
    state,
    title: parts.join(' · '),
  };
}

/**
 * Reads a live window watchdog snapshot from KiraWM (instance or global).
 */
function readWmWatchdogSnapshot(wm) {
  try {
    if (wm && typeof wm.getWatchdogSnapshot === 'function') {
      return wm.getWatchdogSnapshot();
    }
    if (typeof window !== 'undefined' && window.__KIRA_WM && typeof window.__KIRA_WM.getWatchdogSnapshot === 'function') {
      return window.__KIRA_WM.getWatchdogSnapshot();
    }
    if (typeof globalThis !== 'undefined' && globalThis.KiraWM && typeof globalThis.KiraWM.getWatchdogSnapshot === 'function') {
      return globalThis.KiraWM.getWatchdogSnapshot();
    }
  } catch {
    // Fall back to /api/wm/watchdog or defaults
  }
  return null;
}

/**
 * Normalizes window watchdog state into ALIVE / STALLED / UNRESPONSIVE + ping ms.
 */
function normalizeWatchdogState(rawState, pingMs, stalledMs = 1500, unresponsiveMs = 5000) {
  const s = String(rawState || '').trim().toUpperCase();
  if (s.includes('UNRESPONSIVE') || s.includes('HUNG') || s.includes('DEAD') || s.includes('FROZEN')) {
    return 'UNRESPONSIVE';
  }
  if (s.includes('STALLED') || s.includes('SLOW') || s.includes('WARN')) {
    return 'STALLED';
  }
  if (s === 'ALIVE' || s === 'OK' || s === 'RESPONSIVE' || s === 'HEALTHY') {
    return 'ALIVE';
  }
  if (typeof pingMs === 'number' && Number.isFinite(pingMs)) {
    if (pingMs >= unresponsiveMs) return 'UNRESPONSIVE';
    if (pingMs >= stalledMs) return 'STALLED';
  }
  return 'ALIVE';
}

/**
 * Normalizes watchdog telemetry from KiraWM.getWatchdogSnapshot() and/or GET /api/wm/watchdog.
 */
function normalizeWatchdogSnapshot(wmSnapshot, apiPayload) {
  const src =
    wmSnapshot && typeof wmSnapshot === 'object'
      ? wmSnapshot
      : apiPayload && typeof apiPayload === 'object'
        ? apiPayload
        : null;

  if (!src) {
    return {
      ...FALLBACK_WATCHDOG,
      windows: [],
      counts: { alive: 0, stalled: 0, unresponsive: 0 },
    };
  }

  const source = wmSnapshot && typeof wmSnapshot === 'object' ? 'KiraWM' : '/api/wm/watchdog';
  const stalledThresholdMs =
    typeof src.stalled_threshold_ms === 'number' && Number.isFinite(src.stalled_threshold_ms)
      ? src.stalled_threshold_ms
      : typeof src.stalledThresholdMs === 'number' && Number.isFinite(src.stalledThresholdMs)
        ? src.stalledThresholdMs
        : 1500;
  const unresponsiveThresholdMs =
    typeof src.unresponsive_threshold_ms === 'number' && Number.isFinite(src.unresponsive_threshold_ms)
      ? src.unresponsive_threshold_ms
      : typeof src.unresponsiveThresholdMs === 'number' && Number.isFinite(src.unresponsiveThresholdMs)
        ? src.unresponsiveThresholdMs
        : 5000;
  const tickMs =
    typeof src.tick_ms === 'number' && Number.isFinite(src.tick_ms)
      ? src.tick_ms
      : typeof src.tickMs === 'number' && Number.isFinite(src.tickMs)
        ? src.tickMs
        : 500;

  const rawList = Array.isArray(src)
    ? src
    : Array.isArray(src.windows)
      ? src.windows
      : Array.isArray(src.surfaces)
        ? src.surfaces
        : Array.isArray(src.entries)
          ? src.entries
          : [];

  const windows = rawList
    .filter((item) => item && typeof item === 'object')
    .map((item, idx) => {
      const rawPing =
        item.pingMs ??
        item.ping_ms ??
        item.latencyMs ??
        item.latency_ms ??
        item.rttMs ??
        item.rtt_ms ??
        item.hangMs ??
        item.hang_ms ??
        item.elapsedMs ??
        item.elapsed_ms;
      const pingMs =
        typeof rawPing === 'number' && Number.isFinite(rawPing) && rawPing >= 0
          ? Math.round(rawPing)
          : null;
      const state = normalizeWatchdogState(
        item.state ?? item.hangState ?? item.hang_state ?? item.status,
        pingMs,
        stalledThresholdMs,
        unresponsiveThresholdMs
      );
      const id = String(item.id || item.windowId || item.window_id || `win-${idx + 1}`);
      const title = String(item.title || item.appId || item.app_id || item.name || id);
      return {
        id,
        title,
        state,
        pingMs,
        traced: Boolean(item.traced || item.tracerPid > 0 || item.tracer_pid > 0),
      };
    });

  const counts = { alive: 0, stalled: 0, unresponsive: 0 };
  let pingSum = 0;
  let pingCount = 0;
  for (const w of windows) {
    if (w.state === 'UNRESPONSIVE') counts.unresponsive += 1;
    else if (w.state === 'STALLED') counts.stalled += 1;
    else counts.alive += 1;
    if (typeof w.pingMs === 'number') {
      pingSum += w.pingMs;
      pingCount += 1;
    }
  }

  const avgPingMs =
    pingCount > 0
      ? Math.round(pingSum / pingCount)
      : typeof src.avgPingMs === 'number' && Number.isFinite(src.avgPingMs)
        ? Math.round(src.avgPingMs)
        : typeof src.avg_ping_ms === 'number' && Number.isFinite(src.avg_ping_ms)
          ? Math.round(src.avg_ping_ms)
          : null;

  return {
    available: true,
    source,
    tickMs,
    stalledThresholdMs,
    unresponsiveThresholdMs,
    windows,
    counts,
    avgPingMs,
  };
}

/**
 * Normalizes Spatial Glass & HiDPI Scaling policy from GET /api/glass/policy.
 */
function normalizeGlassPolicy(payload) {
  const hostDpr =
    typeof window !== 'undefined' && typeof window.devicePixelRatio === 'number' && window.devicePixelRatio > 0
      ? window.devicePixelRatio
      : 1.0;

  if (!payload || typeof payload !== 'object') {
    const isInt = Math.abs(hostDpr - Math.round(hostDpr)) < 0.001;
    return {
      ...FALLBACK_GLASS_POLICY,
      scaleFactor: Number(hostDpr.toFixed(2)),
      scale120: Math.round(hostDpr * 120),
      integerScale: isInt,
      sampler: isInt ? 'GL_NEAREST' : 'LINEAR',
    };
  }

  const src =
    payload.policy && typeof payload.policy === 'object'
      ? payload.policy
      : payload.glass && typeof payload.glass === 'object'
        ? payload.glass
        : payload;

  const rawOpaque =
    src.opaque_mode ??
    src.opaqueMode ??
    src.kira_glass_opaque ??
    src.kiraGlassOpaque ??
    payload.opaque_mode ??
    payload.opaqueMode;
  const opaqueMode =
    typeof rawOpaque === 'boolean'
      ? rawOpaque
      : typeof rawOpaque === 'number'
        ? rawOpaque !== 0
        : String(src.mode || '').toUpperCase().includes('OPAQUE');

  const rawPasses =
    src.kawase_passes ??
    src.kawasePasses ??
    src.dual_kawase_passes ??
    src.dualKawasePasses ??
    src.blur_passes ??
    src.blurPasses ??
    src.passes;
  const kawasePasses =
    typeof rawPasses === 'number' && Number.isFinite(rawPasses) && rawPasses >= 0
      ? Math.trunc(rawPasses)
      : opaqueMode
        ? 0
        : FALLBACK_GLASS_POLICY.kawasePasses;

  const rawContrastX10 = src.contrast_x10 ?? src.contrastX10 ?? src.wcag_contrast_x10;
  const rawContrast =
    src.wcag_contrast_ratio ??
    src.wcagContrastRatio ??
    src.contrast_ratio ??
    src.contrastRatio ??
    (typeof rawContrastX10 === 'number' && Number.isFinite(rawContrastX10) ? rawContrastX10 / 10 : null);
  const wcagContrastRatio =
    typeof rawContrast === 'number' && Number.isFinite(rawContrast) && rawContrast > 0
      ? Number(rawContrast.toFixed(1))
      : FALLBACK_GLASS_POLICY.wcagContrastRatio;
  const wcagPass =
    typeof src.wcag_aa === 'boolean'
      ? src.wcag_aa
      : typeof src.wcagPass === 'boolean'
        ? src.wcagPass
        : wcagContrastRatio >= 4.5;

  const rawScale120 = src.scale_120 ?? src.scale120;
  const rawScale = src.scale_factor ?? src.scaleFactor ?? src.scale ?? src.hidpi_scale ?? src.dpr;
  const scale120 =
    typeof rawScale120 === 'number' && Number.isFinite(rawScale120) && rawScale120 > 0
      ? Math.round(rawScale120)
      : typeof rawScale === 'number' && Number.isFinite(rawScale) && rawScale > 0
        ? Math.round(rawScale * 120)
        : Math.round(hostDpr * 120);
  const scaleFactor = Number((scale120 / 120).toFixed(2));

  const rawIntegerScale =
    src.integer_scale ?? src.integerScale ?? src.is_integer_scale ?? src.exact_pixel_snap;
  const integerScale =
    typeof rawIntegerScale === 'boolean' ? rawIntegerScale : scale120 % 120 === 0;

  const rawSampler = String(
    src.sampler ?? src.gl_filter ?? src.glFilter ?? src.filter ?? src.scale_filter ?? src.scaleFilter ?? ''
  )
    .trim()
    .toUpperCase();
  const sampler = rawSampler.includes('NEAREST')
    ? 'GL_NEAREST'
    : rawSampler.includes('LINEAR')
      ? 'LINEAR'
      : integerScale
        ? 'GL_NEAREST'
        : 'LINEAR';

  const available = Boolean(
    payload.ok !== false &&
      (rawOpaque !== undefined ||
        rawPasses !== undefined ||
        rawContrast !== null ||
        rawSampler !== '' ||
        rawScale120 !== undefined ||
        rawScale !== undefined)
  );

  const thermalObj =
    src.thermal && typeof src.thermal === 'object'
      ? src.thermal
      : payload.thermal && typeof payload.thermal === 'object'
        ? payload.thermal
        : {};
  const rawThermalLevel = String(
    thermalObj.level ??
      thermalObj.state ??
      src.thermal_level ??
      src.thermalLevel ??
      src.thermal_state ??
      src.thermalState ??
      'NOMINAL'
  )
    .trim()
    .toUpperCase();
  const thermalLevel = rawThermalLevel || 'NOMINAL';
  const rawBlurShed =
    thermalObj.blur_shed ??
    thermalObj.blurShed ??
    src.thermal_blur_shed ??
    src.thermalBlurShed ??
    src.blur_shed ??
    src.blurShed;
  const thermalBlurShed =
    typeof rawBlurShed === 'boolean'
      ? rawBlurShed
      : thermalLevel === 'SERIOUS' || thermalLevel === 'CRITICAL';
  const rawGpuIdleSleep =
    thermalObj.gpu_idle_sleep ??
    thermalObj.gpuIdleSleep ??
    src.gpu_idle_sleep ??
    src.gpuIdleSleep ??
    src.idle_gpu_sleep ??
    src.idleGpuSleep;
  const gpuIdleSleep =
    typeof rawGpuIdleSleep === 'boolean' ? rawGpuIdleSleep : true;

  return {
    available,
    opaqueMode,
    kawasePasses,
    wcagContrastRatio,
    wcagPass,
    sampler,
    integerScale,
    scale120,
    scaleFactor,
    directScanoutBypass:
      typeof src.direct_scanout_bypass === 'boolean'
        ? src.direct_scanout_bypass
        : FALLBACK_GLASS_POLICY.directScanoutBypass,
    thermalLevel,
    thermalBlurShed,
    gpuIdleSleep,
  };
}

/**
 * Normalizes JSON payloads from GET /api/system/w27-status (RFC-W27-T1/T2)
 * with optional live thermal fusion from GET /api/glass/policy.
 */
function normalizeW27Status(payload, glassPolicy = null) {
  const gp = glassPolicy && typeof glassPolicy === 'object' ? glassPolicy : null;
  const gpThermalLevel = gp && typeof gp.thermalLevel === 'string' ? gp.thermalLevel : null;
  const gpBlurShed = gp && typeof gp.thermalBlurShed === 'boolean' ? gp.thermalBlurShed : null;
  const gpGpuIdleSleep = gp && typeof gp.gpuIdleSleep === 'boolean' ? gp.gpuIdleSleep : null;

  if (!payload || typeof payload !== 'object') {
    return {
      ...FALLBACK_W27_STATUS,
      trainGuard: { ...FALLBACK_W27_STATUS.trainGuard },
      empop: { ...FALLBACK_W27_STATUS.empop },
      csrdv: { ...FALLBACK_W27_STATUS.csrdv },
      thermal: {
        level: gpThermalLevel || FALLBACK_W27_STATUS.thermal.level,
        blurShed: gpBlurShed !== null ? gpBlurShed : FALLBACK_W27_STATUS.thermal.blurShed,
        gpuIdleSleep:
          gpGpuIdleSleep !== null ? gpGpuIdleSleep : FALLBACK_W27_STATUS.thermal.gpuIdleSleep,
        ok: (gpThermalLevel || 'NOMINAL') !== 'CRITICAL',
      },
      source: gp?.available ? 'glass-policy' : 'fallback',
    };
  }

  const src =
    payload.w27 && typeof payload.w27 === 'object'
      ? payload.w27
      : payload.status && typeof payload.status === 'object'
        ? payload.status
        : payload;

  const tgRaw =
    src.trainGuard ??
    src.train_guard ??
    src.trainStatus ??
    src.train_status ??
    src.train ??
    {};
  const tgPhaseRaw = String(
    tgRaw.phase ?? src.train_phase ?? src.trainPhase ?? src.phase ?? FALLBACK_W27_STATUS.trainGuard.phase
  )
    .trim()
    .toUpperCase();
  const trainGuard = {
    guard: String(tgRaw.guard || FALLBACK_W27_STATUS.trainGuard.guard),
    phase: tgPhaseRaw || 'IDLE',
    bootAttempts:
      typeof (tgRaw.boot_attempts ?? tgRaw.bootAttempts) === 'number'
        ? tgRaw.boot_attempts ?? tgRaw.bootAttempts
        : 0,
    elf16kGate:
      typeof (tgRaw.elf16k_gate ?? tgRaw.elf16kGate) === 'boolean'
        ? tgRaw.elf16k_gate ?? tgRaw.elf16kGate
        : true,
    ok: tgRaw.ok !== false,
  };

  const empopRaw =
    src.empop ??
    src.policyStatus ??
    src.policy_status ??
    src.policy ??
    {};
  const empop = {
    engine: String(empopRaw.engine || FALLBACK_W27_STATUS.empop.engine),
    sealedMemfd:
      typeof (empopRaw.sealed_memfd ?? empopRaw.sealedMemfd) === 'boolean'
        ? empopRaw.sealed_memfd ?? empopRaw.sealedMemfd
        : true,
    antiRollback:
      typeof (empopRaw.anti_rollback ?? empopRaw.antiRollback) === 'boolean'
        ? empopRaw.anti_rollback ?? empopRaw.antiRollback
        : true,
    selftestPass:
      typeof (empopRaw.selftest_pass ?? empopRaw.selftestPass) === 'boolean'
        ? empopRaw.selftest_pass ?? empopRaw.selftestPass
        : empopRaw.ok !== false,
    ok: empopRaw.ok !== false,
  };

  const rdvRaw =
    src.csrdv ??
    src.cs_rdv ??
    src.diagView ??
    src.diag_view ??
    src.diagnostics ??
    {};
  const rawRedactedSecrets =
    rdvRaw.redacted_secrets ?? rdvRaw.redactedSecrets ?? rdvRaw.redacted ?? true;
  const redactedCount =
    typeof rawRedactedSecrets === 'number' && Number.isFinite(rawRedactedSecrets)
      ? rawRedactedSecrets
      : typeof (rdvRaw.redacted_count ?? rdvRaw.redactedCount) === 'number'
        ? rdvRaw.redacted_count ?? rdvRaw.redactedCount
        : null;
  const csrdv = {
    redacted:
      typeof rawRedactedSecrets === 'boolean'
        ? rawRedactedSecrets
        : typeof rawRedactedSecrets === 'number'
          ? true
          : Boolean(rawRedactedSecrets),
    redactedCount,
    ok: rdvRaw.ok !== false,
  };

  const thRaw =
    src.thermal ??
    src.thermalSustain ??
    src.thermal_sustain ??
    {};
  const thLevelRaw = String(
    thRaw.level ??
      thRaw.state ??
      src.thermal_level ??
      src.thermalLevel ??
      gpThermalLevel ??
      FALLBACK_W27_STATUS.thermal.level
  )
    .trim()
    .toUpperCase();
  const thLevel = thLevelRaw || 'NOMINAL';
  const rawThBlurShed =
    thRaw.blur_shed ?? thRaw.blurShed ?? src.blur_shed ?? src.blurShed ?? gpBlurShed;
  const thBlurShed =
    typeof rawThBlurShed === 'boolean'
      ? rawThBlurShed
      : thLevel === 'SERIOUS' || thLevel === 'CRITICAL';
  const rawThGpuIdle =
    thRaw.gpu_idle_sleep ??
    thRaw.gpuIdleSleep ??
    src.gpu_idle_sleep ??
    src.gpuIdleSleep ??
    gpGpuIdleSleep;
  const thGpuIdleSleep = typeof rawThGpuIdle === 'boolean' ? rawThGpuIdle : true;

  const thermal = {
    level: thLevel,
    blurShed: thBlurShed,
    gpuIdleSleep: thGpuIdleSleep,
    ok: thRaw.ok !== false && thLevel !== 'CRITICAL',
  };

  return {
    available: payload.ok !== false,
    trainGuard,
    empop,
    csrdv,
    thermal,
    source: String(payload.source || 'api'),
  };
}

/**
 * Normalizes JSON payloads from GET /api/compositor/w28-status (RFC-W28-T1 + RFC-W28-T2).
 */
function normalizeW28Status(payload) {
  if (!payload || typeof payload !== 'object') {
    return {
      ...FALLBACK_W28_STATUS,
      wpFifo: { ...FALLBACK_W28_STATUS.wpFifo },
      pipewire: { ...FALLBACK_W28_STATUS.pipewire },
      sessionLock: { ...FALLBACK_W28_STATUS.sessionLock },
      coreSecurity: {
        ...FALLBACK_W28_STATUS.coreSecurity,
        modules: FALLBACK_W28_STATUS.coreSecurity.modules.map((m) => ({ ...m })),
      },
      source: 'fallback',
    };
  }

  const src =
    payload.w28 && typeof payload.w28 === 'object'
      ? payload.w28
      : payload.compositor && typeof payload.compositor === 'object'
        ? payload.compositor
        : payload.status && typeof payload.status === 'object'
          ? payload.status
          : payload;

  const fifoRaw =
    src.wp_fifo_v1 ?? src.wpFifo ?? src.wp_fifo ?? src.fifo ?? {};
  const ringSlotsNum = Number(
    fifoRaw.ring_slots ??
      fifoRaw.ringSlots ??
      fifoRaw.slots ??
      fifoRaw.capacity ??
      FALLBACK_W28_STATUS.wpFifo.ringSlots
  );
  const ringSlots =
    Number.isFinite(ringSlotsNum) && ringSlotsNum > 0
      ? Math.round(ringSlotsNum)
      : FALLBACK_W28_STATUS.wpFifo.ringSlots;
  const activeSlotsNum = Number(
    fifoRaw.active_slots ?? fifoRaw.activeSlots ?? fifoRaw.used ?? fifoRaw.depth ?? 0
  );
  const activeSlots = Number.isFinite(activeSlotsNum)
    ? clamp(Math.round(activeSlotsNum), 0, ringSlots)
    : 0;
  const idleWakeupsNum = Number(
    fifoRaw.idle_gpu_wakeups ??
      fifoRaw.idleGpuWakeups ??
      fifoRaw.idle_wakeups ??
      fifoRaw.idleWakeups ??
      src.idle_gpu_wakeups ??
      src.idleGpuWakeups ??
      0
  );
  const idleGpuWakeups =
    Number.isFinite(idleWakeupsNum) && idleWakeupsNum >= 0 ? Math.round(idleWakeupsNum) : 0;
  const wpFifo = {
    protocol: String(fifoRaw.protocol || 'wp_fifo_v1'),
    ringSlots,
    activeSlots,
    idleGpuWakeups,
    ok: fifoRaw.ok !== false && idleGpuWakeups === 0,
  };

  const pwRaw =
    src.pipewire ??
    src.pipeWire ??
    src.pipewire_quantum ??
    src.pipewireQuantum ??
    src.audio ??
    {};
  const rawQuantum =
    typeof pwRaw === 'number'
      ? pwRaw
      : pwRaw.quantum ??
        pwRaw.active_quantum ??
        pwRaw.activeQuantum ??
        src.quantum ??
        FALLBACK_W28_STATUS.pipewire.quantum;
  const quantumNum = Number(rawQuantum);
  const quantum =
    Number.isFinite(quantumNum) && quantumNum > 0
      ? Math.round(quantumNum)
      : FALLBACK_W28_STATUS.pipewire.quantum;
  const sampleRateNum = Number(
    (typeof pwRaw === 'object' && pwRaw
      ? pwRaw.sample_rate_hz ?? pwRaw.sampleRateHz ?? pwRaw.sample_rate
      : null) ?? FALLBACK_W28_STATUS.pipewire.sampleRateHz
  );
  const sampleRateHz =
    Number.isFinite(sampleRateNum) && sampleRateNum > 0 ? Math.round(sampleRateNum) : 48000;
  const rawIrq =
    typeof pwRaw === 'object' && pwRaw
      ? pwRaw.irq_per_sec ??
        pwRaw.irqPerSec ??
        pwRaw.irqs_per_sec ??
        pwRaw.irqsPerSec ??
        pwRaw.irq_hz ??
        pwRaw.irqHz
      : null;
  const irqNum = Number(rawIrq ?? src.irq_per_sec ?? src.irqPerSec);
  const irqPerSec =
    Number.isFinite(irqNum) && irqNum >= 0
      ? Math.round(irqNum)
      : Math.max(1, Math.round(sampleRateHz / quantum));
  const pwModeRaw =
    typeof pwRaw === 'object' && pwRaw ? pwRaw.mode ?? pwRaw.profile ?? pwRaw.state : null;
  const pwMode = pwModeRaw
    ? String(pwModeRaw).trim().toUpperCase()
    : quantum <= 256
      ? 'LOW-LATENCY'
      : quantum >= 2048
        ? 'POWER-SAVE'
        : 'NORMAL';
  const pipewire = {
    quantum,
    sampleRateHz,
    irqPerSec,
    mode: pwMode,
    ok: typeof pwRaw === 'object' && pwRaw ? pwRaw.ok !== false : true,
  };

  const lockRaw =
    src['ext-session-lock-v1'] ??
    src.ext_session_lock_v1 ??
    src.session_lock ??
    src.sessionLock ??
    src.lock ??
    {};
  const lockStateRaw = String(
    lockRaw.state ?? lockRaw.status ?? src.session_lock_state ?? src.sessionLockState ?? ''
  )
    .trim()
    .toUpperCase();
  const locked =
    typeof (lockRaw.locked ?? lockRaw.is_locked ?? lockRaw.isLocked) === 'boolean'
      ? Boolean(lockRaw.locked ?? lockRaw.is_locked ?? lockRaw.isLocked)
      : lockStateRaw === 'LOCKED';
  const lockState = locked ? 'LOCKED' : 'UNLOCKED';
  const rawGate =
    lockRaw.screencopy_gate ??
    lockRaw.screencopyGate ??
    lockRaw.screencopy ??
    src.screencopy_gate ??
    src.screencopyGate;
  let screencopyGate;
  if (typeof rawGate === 'boolean') {
    screencopyGate = rawGate ? 'BLOCKED' : 'OPEN';
  } else if (typeof rawGate === 'string' && rawGate.trim()) {
    screencopyGate = rawGate.trim().toUpperCase();
  } else {
    screencopyGate = locked ? 'BLOCKED' : 'OPEN';
  }
  const failClosed =
    typeof (lockRaw.fail_closed ?? lockRaw.failClosed) === 'boolean'
      ? Boolean(lockRaw.fail_closed ?? lockRaw.failClosed)
      : true;
  const sessionLock = {
    protocol: String(lockRaw.protocol || 'ext-session-lock-v1'),
    locked,
    state: lockState,
    screencopyGate,
    failClosed,
    ok: lockRaw.ok !== false && (!locked || screencopyGate !== 'OPEN'),
  };

  const secRaw =
    src.core_security ??
    src.coreSecurity ??
    src.rfc_w28_t1 ??
    src.rfcW28T1 ??
    src.t1 ??
    src.security ??
    {};
  const checkNumRaw = Number(
    secRaw.check_number ?? secRaw.checkNumber ?? secRaw.check ?? 74
  );
  const checkNumber = Number.isFinite(checkNumRaw) && checkNumRaw > 0 ? Math.round(checkNumRaw) : 74;

  const moduleAliases = {
    n56: ['n56', 'N56', 'quorum_probe', 'quorumProbe', 'N56 QuorumProbe'],
    n57: ['n57', 'N57', 'lease_seal', 'leaseSeal', 'N57 LeaseSeal'],
    l1: ['l1', 'L1', 'mglru_psi', 'mglruPsi', 'L1 MGLRU-PSI'],
    n53: ['n53', 'N53', 'reloc_cas', 'relocCas', 'N53 RelocCAS'],
    n54: ['n54', 'N54', 'worm_ratchet', 'wormRatchet', 'worm_chain', 'wormChain', 'N54 WORM-Ratchet'],
  };

  const rawModulesList = Array.isArray(secRaw.modules)
    ? secRaw.modules
    : Array.isArray(secRaw.checks)
      ? secRaw.checks
      : null;
  const rawModulesMap =
    secRaw.modules && typeof secRaw.modules === 'object' && !Array.isArray(secRaw.modules)
      ? secRaw.modules
      : secRaw;

  const modules = FALLBACK_W28_STATUS.coreSecurity.modules.map((def) => {
    const aliases = moduleAliases[def.key] || [def.key];
    let matched = null;
    if (rawModulesList) {
      matched =
        rawModulesList.find((item) => {
          if (!item || typeof item !== 'object') return false;
          const id = String(item.key ?? item.id ?? item.name ?? item.label ?? '').toLowerCase();
          return aliases.some((a) => id.includes(a.toLowerCase()));
        }) || null;
    } else if (rawModulesMap && typeof rawModulesMap === 'object') {
      for (const alias of aliases) {
        if (Object.prototype.hasOwnProperty.call(rawModulesMap, alias)) {
          matched = rawModulesMap[alias];
          break;
        }
      }
    }

    let ok = true;
    let state = 'ok';
    let detail = def.detail;
    if (typeof matched === 'boolean') {
      ok = matched;
      state = matched ? 'ok' : 'fail';
    } else if (typeof matched === 'string') {
      const upper = matched.trim().toUpperCase();
      ok = upper === 'PASS' || upper === 'OK' || upper === 'ACTIVE' || upper === 'ENABLED';
      state = ok ? 'ok' : upper === 'WARN' || upper === 'DEGRADED' ? 'warn' : 'fail';
    } else if (matched && typeof matched === 'object') {
      const statusStr = String(matched.status ?? matched.state ?? '').trim().toUpperCase();
      if (typeof matched.ok === 'boolean') {
        ok = matched.ok;
      } else if (statusStr) {
        ok = statusStr === 'PASS' || statusStr === 'OK' || statusStr === 'ACTIVE' || statusStr === 'ENABLED';
      }
      state = ok
        ? 'ok'
        : statusStr === 'WARN' || statusStr === 'DEGRADED'
          ? 'warn'
          : 'fail';
      if (typeof matched.detail === 'string' && matched.detail.trim()) {
        detail = matched.detail.trim();
      }
    }

    return {
      key: def.key,
      label: def.label,
      ok,
      state,
      detail,
    };
  });

  const allModulesOk = modules.every((m) => m.ok);
  const secStatusRaw = String(secRaw.status ?? (secRaw.ok === false || !allModulesOk ? 'WARN' : 'PASS'))
    .trim()
    .toUpperCase();
  const coreSecurity = {
    checkNumber,
    status: secStatusRaw || (allModulesOk ? 'PASS' : 'WARN'),
    ok: secRaw.ok !== false && allModulesOk && secStatusRaw !== 'FAIL',
    modules,
  };

  return {
    available: payload.ok !== false,
    wpFifo,
    pipewire,
    sessionLock,
    coreSecurity,
    source: String(payload.source || 'api'),
  };
}

/**
 * Normalizes JSON payloads from GET /api/sched-status (RFC-W31-T1 Kira-SCXWatch).
 */
function normalizeSchedStatus(payload) {
  if (!payload || typeof payload !== 'object' || Array.isArray(payload)) {
    return { ...FALLBACK_SCHED_STATUS };
  }

  const src =
    payload.data && typeof payload.data === 'object' && !Array.isArray(payload.data)
      ? payload.data
      : payload.scx && typeof payload.scx === 'object' && !Array.isArray(payload.scx)
        ? payload.scx
        : payload;

  const rawStateCandidate =
    typeof src.state === 'string' && src.state.trim()
      ? src.state.trim()
      : typeof src.sched_ext === 'string' && src.sched_ext.trim()
        ? src.sched_ext.trim()
        : typeof src.schedExt === 'string' && src.schedExt.trim()
          ? src.schedExt.trim()
          : '';

  const rawStateLower = rawStateCandidate.toLowerCase();
  let state = 'unsupported';
  if (rawStateLower === 'enabled' || rawStateLower === 'active') {
    state = 'enabled';
  } else if (rawStateLower === 'disabled' || rawStateLower === 'off') {
    state = 'disabled';
  } else if (
    !rawStateLower ||
    rawStateLower === 'unsupported' ||
    rawStateLower === 'unavailable' ||
    rawStateLower === 'none' ||
    rawStateLower === 'unknown'
  ) {
    state = 'unsupported';
  } else {
    state = rawStateLower.slice(0, 24);
  }

  const rawOpsCandidate =
    typeof src.ops === 'string'
      ? src.ops.trim()
      : typeof src.active_ops === 'string'
        ? src.active_ops.trim()
        : typeof src.activeOps === 'string'
          ? src.activeOps.trim()
          : '';
  const ops =
    rawOpsCandidate &&
    rawOpsCandidate.toLowerCase() !== 'none' &&
    rawOpsCandidate.toLowerCase() !== 'null' &&
    rawOpsCandidate.toLowerCase() !== 'undefined'
      ? rawOpsCandidate.slice(0, 48)
      : 'none';

  const schedExt =
    typeof src.sched_ext === 'string' && src.sched_ext.trim()
      ? src.sched_ext.trim().toLowerCase()
      : rawStateLower || 'unavailable';

  const checkNum = Number(src.check);
  const check = Number.isFinite(checkNum) && checkNum > 0 ? Math.round(checkNum) : 86;

  const durNum = Number(src.durationMs ?? src.duration_ms);
  const durationMs = Number.isFinite(durNum) && durNum >= 0 ? Math.round(durNum) : null;

  const hasFields = Boolean(rawStateCandidate || typeof src.available === 'boolean' || rawOpsCandidate);
  const endpointLive = Boolean(hasFields && src.fallback !== true && src.ok !== false);
  const available = Boolean(src.available === true || state === 'enabled' || state === 'disabled');

  return {
    available,
    endpointLive,
    state,
    rawState: rawStateLower || 'unavailable',
    ops,
    schedExt,
    wave: typeof src.wave === 'string' && src.wave.trim() ? src.wave.trim() : 'RFC-W31-T1',
    check,
    durationMs,
    source: endpointLive ? '/api/sched-status' : 'fallback',
  };
}

/**
 * Normalizes JSON payloads from GET /api/compositor/glass-guard (RFC-W31-T2 Q7 Kira-GlassGuard).
 */
function normalizeGlassGuard(payload) {
  if (!payload || typeof payload !== 'object' || Array.isArray(payload)) {
    return { ...FALLBACK_GLASS_GUARD };
  }

  const src =
    payload.data && typeof payload.data === 'object' && !Array.isArray(payload.data)
      ? payload.data
      : payload.glassGuard && typeof payload.glassGuard === 'object' && !Array.isArray(payload.glassGuard)
        ? payload.glassGuard
        : payload.glass_guard && typeof payload.glass_guard === 'object' && !Array.isArray(payload.glass_guard)
          ? payload.glass_guard
          : payload;

  const hasRecognizedField = Boolean(
    typeof src.mode === 'string' ||
      src.target_contrast_ratio !== undefined ||
      src.targetContrastRatio !== undefined ||
      typeof src.primed === 'boolean' ||
      typeof src.scrim_boost_active === 'boolean' ||
      typeof src.scrimBoostActive === 'boolean'
  );
  if (!hasRecognizedField || src.ok === false) {
    return { ...FALLBACK_GLASS_GUARD };
  }

  const rawMode = typeof src.mode === 'string' ? src.mode.trim().toLowerCase() : '';
  const mode = rawMode === 'aa' || rawMode === 'aaa' || rawMode === 'auto' ? rawMode : 'auto';

  const minAaNum = Number(src.min_aa_ratio ?? src.minAaRatio);
  const minAaRatio = Number.isFinite(minAaNum) && minAaNum >= 1 ? Number(minAaNum.toFixed(1)) : 4.5;

  const minAaaNum = Number(src.min_aaa_ratio ?? src.minAaaRatio);
  const minAaaRatio = Number.isFinite(minAaaNum) && minAaaNum >= 1 ? Number(minAaaNum.toFixed(1)) : 7.0;

  const targetNum = Number(src.target_contrast_ratio ?? src.targetContrastRatio ?? src.target_ratio);
  const targetContrastRatio =
    Number.isFinite(targetNum) && targetNum >= 1
      ? Number(targetNum.toFixed(1))
      : mode === 'aaa'
        ? minAaaRatio
        : minAaRatio;

  const wcagTier = mode === 'aaa' || targetContrastRatio >= minAaaRatio ? 'AAA' : 'AA';

  const primed =
    typeof src.primed === 'boolean'
      ? src.primed
      : typeof src.is_primed === 'boolean'
        ? src.is_primed
        : true;

  const scrimBoostActive =
    typeof src.scrim_boost_active === 'boolean'
      ? src.scrim_boost_active
      : typeof src.scrimBoostActive === 'boolean'
        ? src.scrimBoostActive
        : mode === 'aaa';

  const themeRaw =
    typeof src.active_theme === 'string' && src.active_theme.trim()
      ? src.active_theme.trim()
      : typeof src.activeTheme === 'string' && src.activeTheme.trim()
        ? src.activeTheme.trim()
        : 'aluminium-dark';

  const checkNum = Number(src.check);
  const check = Number.isFinite(checkNum) && checkNum > 0 ? Math.round(checkNum) : 87;

  return {
    available: true,
    mode,
    wcagTier,
    targetContrastRatio,
    minAaRatio,
    minAaaRatio,
    primed,
    scrimBoostActive,
    activeTheme: themeRaw.slice(0, 48),
    wave: typeof src.wave === 'string' && src.wave.trim() ? src.wave.trim() : 'RFC-W31-T2',
    check,
    source: '/api/compositor/glass-guard',
  };
}

/**
 * Normalizes JSON payloads from GET /api/security/kabi (RFC-W26-T1/T2).
 */
function normalizeSecurityKabi(payload) {
  if (!payload || typeof payload !== 'object') {
    return { ...FALLBACK_SECURITY_KABI };
  }

  const src =
    payload.kabi && typeof payload.kabi === 'object'
      ? payload.kabi
      : payload.security && typeof payload.security === 'object'
        ? payload.security
        : payload;

  const cetObj =
    src.cet && typeof src.cet === 'object'
      ? src.cet
      : payload.cet && typeof payload.cet === 'object'
        ? payload.cet
        : null;
  const uringObj =
    src.io_uring && typeof src.io_uring === 'object'
      ? src.io_uring
      : src.ioUring && typeof src.ioUring === 'object'
        ? src.ioUring
        : src.uring && typeof src.uring === 'object'
          ? src.uring
          : payload.io_uring && typeof payload.io_uring === 'object'
            ? payload.io_uring
            : payload.uring && typeof payload.uring === 'object'
              ? payload.uring
              : null;
  const tpmObj =
    src.tpm2 && typeof src.tpm2 === 'object'
      ? src.tpm2
      : src.tpm && typeof src.tpm === 'object'
        ? src.tpm
        : src.anti_rollback && typeof src.anti_rollback === 'object'
          ? src.anti_rollback
          : src.antiRollback && typeof src.antiRollback === 'object'
            ? src.antiRollback
            : payload.tpm2 && typeof payload.tpm2 === 'object'
              ? payload.tpm2
              : null;

  const rawElfIbt =
    cetObj?.elf_ibt ??
    cetObj?.elfIbt ??
    cetObj?.ibt ??
    src.cet_elf_ibt ??
    src.cetElfIbt ??
    src.elf_ibt ??
    src.ibt;
  const cetElfIbt =
    typeof rawElfIbt === 'boolean' ? rawElfIbt : FALLBACK_SECURITY_KABI.cetElfIbt;

  const rawElfShstk =
    cetObj?.elf_shstk ??
    cetObj?.elfShstk ??
    cetObj?.shstk ??
    src.cet_elf_shstk ??
    src.cetElfShstk ??
    src.elf_shstk;
  const cetElfShstk =
    typeof rawElfShstk === 'boolean' ? rawElfShstk : FALLBACK_SECURITY_KABI.cetElfShstk;

  const rawHostShstk =
    cetObj?.host_shstk ??
    cetObj?.hostShstk ??
    cetObj?.host_supported ??
    cetObj?.hostSupported ??
    cetObj?.host ??
    src.has_cet_shstk ??
    src.hasCetShstk ??
    src.cet_host_shstk ??
    src.cetHostShstk;
  const cetHostShstk = typeof rawHostShstk === 'boolean' ? rawHostShstk : null;

  const rawShstkLocked =
    cetObj?.locked ??
    cetObj?.shstk_locked ??
    cetObj?.shstkLocked ??
    src.shstk_locked ??
    src.shstkLocked;
  const cetShstkLocked = typeof rawShstkLocked === 'boolean' ? rawShstkLocked : false;

  const rawUringActive =
    uringObj?.active ??
    uringObj?.enabled ??
    uringObj?.blocked ??
    uringObj?.guard_active ??
    uringObj?.guardActive ??
    src.blocks_uring_blind_reg ??
    src.blocksUringBlindReg ??
    src.uring_guard_active ??
    src.uringGuardActive;
  const uringGuardActive =
    typeof rawUringActive === 'boolean'
      ? rawUringActive
      : FALLBACK_SECURITY_KABI.uringGuardActive;

  const rawInsns =
    uringObj?.bpf_insns ??
    uringObj?.bpfInsns ??
    uringObj?.insns ??
    uringObj?.insn_count ??
    uringObj?.insnCount ??
    src.uring_bpf_insns ??
    src.uringBpfInsns ??
    src.bpf_insns;
  const uringBpfInsns =
    typeof rawInsns === 'number' && Number.isFinite(rawInsns) && rawInsns > 0
      ? Math.trunc(rawInsns)
      : FALLBACK_SECURITY_KABI.uringBpfInsns;

  const uringCve = String(
    uringObj?.cve ?? src.uring_cve ?? src.uringCve ?? FALLBACK_SECURITY_KABI.uringCve
  ).trim() || FALLBACK_SECURITY_KABI.uringCve;

  const rawTpmPresent =
    tpmObj?.present ??
    tpmObj?.tpm_present ??
    tpmObj?.tpmPresent ??
    tpmObj?.available ??
    src.tpm2_present ??
    src.tpm2Present ??
    src.tpm_present;
  const tpm2Present = typeof rawTpmPresent === 'boolean' ? rawTpmPresent : false;

  const rawTpmDegraded =
    tpmObj?.degraded ?? src.tpm2_degraded ?? src.tpm2Degraded;
  const tpm2Degraded =
    typeof rawTpmDegraded === 'boolean' ? rawTpmDegraded : !tpm2Present;

  const rawFloor =
    tpmObj?.floor ??
    tpmObj?.packed_floor ??
    tpmObj?.packedFloor ??
    tpmObj?.version ??
    src.tpm2_floor ??
    src.tpm2Floor ??
    src.anti_rollback_floor;
  const tpm2Floor =
    rawFloor !== undefined && rawFloor !== null && String(rawFloor).trim() !== ''
      ? rawFloor
      : null;

  const rawTpmStatus = String(
    tpmObj?.status ?? tpmObj?.mode ?? src.tpm2_status ?? src.tpm2Status ?? ''
  ).trim();
  let tpm2StatusText;
  if (tpm2Present && !tpm2Degraded) {
    tpm2StatusText = tpm2Floor !== null ? `floor ${tpm2Floor}` : 'active';
  } else if (rawTpmStatus && !/^degraded$/i.test(rawTpmStatus)) {
    tpm2StatusText = rawTpmStatus;
  } else {
    tpm2StatusText = FALLBACK_SECURITY_KABI.tpm2StatusText;
  }

  const available = Boolean(
    payload.ok !== false &&
      (cetObj !== null ||
        uringObj !== null ||
        tpmObj !== null ||
        rawElfIbt !== undefined ||
        rawElfShstk !== undefined ||
        rawHostShstk !== undefined ||
        rawUringActive !== undefined ||
        rawInsns !== undefined ||
        rawTpmPresent !== undefined ||
        rawTpmDegraded !== undefined)
  );

  return {
    available,
    cetElfIbt,
    cetElfShstk,
    cetHostShstk,
    cetShstkLocked,
    uringGuardActive,
    uringCve,
    uringBpfInsns,
    tpm2Present,
    tpm2Degraded,
    tpm2Floor,
    tpm2StatusText,
    source: available ? 'live' : 'fallback',
  };
}

/**
 * Normalizes JSON payloads from GET /api/theme/mtr (Kira-MTR v1).
 */
function normalizeThemeMtr(payload) {
  if (!payload || typeof payload !== 'object') {
    return { ...FALLBACK_THEME_MTR };
  }

  const src =
    payload.mtr && typeof payload.mtr === 'object'
      ? payload.mtr
      : payload.page && typeof payload.page === 'object'
        ? payload.page
        : payload;

  const rawAbiVer = src.abi_ver ?? src.abiVer ?? src.version ?? payload.abi_ver;
  const abiVer =
    typeof rawAbiVer === 'number' && Number.isFinite(rawAbiVer) && rawAbiVer > 0
      ? Math.trunc(rawAbiVer)
      : FALLBACK_THEME_MTR.abiVer;

  const rawEpoch = src.epoch ?? payload.epoch;
  const epoch =
    typeof rawEpoch === 'number' && Number.isFinite(rawEpoch) && rawEpoch >= 0
      ? Math.trunc(rawEpoch)
      : FALLBACK_THEME_MTR.epoch;

  const magic = String(src.magic ?? payload.magic ?? FALLBACK_THEME_MTR.magic).trim() || 'KMTR';

  const rawSealed =
    src.sealed ??
    src.f_seal_write ??
    src.fSealWrite ??
    payload.sealed;
  const sealed = typeof rawSealed === 'boolean' ? rawSealed : FALLBACK_THEME_MTR.sealed;

  const wcagObj =
    src.wcag && typeof src.wcag === 'object'
      ? src.wcag
      : payload.wcag && typeof payload.wcag === 'object'
        ? payload.wcag
        : null;
  const rawContrastX10 =
    src.contrast_x10 ?? src.contrastX10 ?? src.wcag_contrast_x10 ?? wcagObj?.contrast_x10;
  const rawContrast =
    src.wcag_contrast_ratio ??
    src.wcagContrastRatio ??
    src.contrast_ratio ??
    src.contrastRatio ??
    wcagObj?.contrast_ratio ??
    wcagObj?.contrastRatio ??
    wcagObj?.ratio ??
    payload.wcag_contrast_ratio ??
    payload.wcagContrastRatio ??
    (typeof rawContrastX10 === 'number' && Number.isFinite(rawContrastX10)
      ? rawContrastX10 / 10
      : null);
  const wcagContrastRatio =
    typeof rawContrast === 'number' && Number.isFinite(rawContrast) && rawContrast > 0
      ? Number(rawContrast.toFixed(1))
      : FALLBACK_THEME_MTR.wcagContrastRatio;

  const rawWcagPass =
    src.wcag_aa ??
    src.wcagAa ??
    src.wcag_pass ??
    src.wcagPass ??
    wcagObj?.aa ??
    wcagObj?.pass;
  const wcagPass =
    typeof rawWcagPass === 'boolean' ? rawWcagPass : wcagContrastRatio >= 4.5;

  const themeName =
    String(src.theme ?? src.name ?? src.preset ?? payload.theme ?? FALLBACK_THEME_MTR.themeName).trim() ||
    'default';

  const available = Boolean(
    payload.ok !== false &&
      (rawEpoch !== undefined ||
        rawAbiVer !== undefined ||
        src.magic !== undefined ||
        rawContrast !== null ||
        payload.mtr !== undefined)
  );

  return {
    available,
    abiVer,
    magic,
    epoch,
    sealed,
    wcagContrastRatio,
    wcagPass,
    themeName,
    source: available ? 'live' : 'fallback',
  };
}

/**
 * Builds the 6-daemon health strip from /api/services plus live subsystem probes.
 */
function buildDaemonHealthStrip(servicesPayload, st) {
  const svcList = Array.isArray(servicesPayload)
    ? servicesPayload
    : Array.isArray(servicesPayload?.services)
      ? servicesPayload.services
      : [];

  const svcMap = new Map();
  for (const item of svcList) {
    if (!item || typeof item !== 'object') continue;
    const rawName = String(item.name || item.id || item.service || '').trim().toLowerCase();
    if (!rawName) continue;
    const rawState = String(item.state || item.status || '').trim().toUpperCase();
    const pid =
      typeof item.pid === 'number' && Number.isFinite(item.pid) && item.pid > 0
        ? Math.trunc(item.pid)
        : null;
    svcMap.set(rawName, { state: rawState, pid });
  }

  return CORE_DAEMONS.map((name) => {
    const svc = svcMap.get(name);
    if (svc && svc.state) {
      let state = 'standby';
      let label = svc.state;
      if (svc.state === 'RUNNING' || svc.state === 'ACTIVE' || svc.state === 'READY' || svc.state === 'OK') {
        state = 'ok';
        label = 'UP';
      } else if (svc.state === 'BACKOFF' || svc.state === 'STARTING' || svc.state === 'DEGRADED' || svc.state === 'STANDBY') {
        state = 'warn';
        label = svc.state === 'BACKOFF' ? 'BACKOFF' : 'WARN';
      } else if (svc.state === 'FAILED' || svc.state === 'CRASHED' || svc.state === 'ERROR') {
        state = 'fail';
        label = 'FAIL';
      } else {
        label = 'IDLE';
      }
      return {
        name,
        state,
        label,
        title: `${name}: ${svc.state}${svc.pid ? ` (PID ${svc.pid})` : ''} [kira-init]`,
      };
    }

    if (name === 'kira-init') {
      const online = Boolean(st.supervisorMetrics?.online || st.doctor?.supervisorReachable);
      return {
        name,
        state: online ? 'ok' : 'standby',
        label: online ? 'UP' : 'STBY',
        title: online
          ? `kira-init: PID 1 supervisor online${st.supervisorMetrics?.pid ? ` (PID ${st.supervisorMetrics.pid})` : ''}`
          : 'kira-init: supervisor standby',
      };
    }
    if (name === 'kira-run') {
      const ok = st.sandboxCheck?.available
        ? st.sandboxCheck.ready !== false
        : Boolean(st.sandboxAudit?.available || st.live);
      const degraded = st.sandboxCheck?.degraded === true;
      return {
        name,
        state: degraded ? 'warn' : ok ? 'ok' : 'standby',
        label: degraded ? 'DEGR' : ok ? 'OK' : 'STBY',
        title: degraded
          ? 'kira-run: sandbox runtime active (Landlock degraded on host kernel)'
          : ok
            ? 'kira-run: container & sandbox runtime ready'
            : 'kira-run: standby',
      };
    }
    if (name === 'kira-pkg') {
      const failed = st.pkgAudit && (!st.pkgAudit.ok || st.pkgAudit.failed > 0);
      const ok = Boolean(st.pkgAudit?.available || st.live);
      return {
        name,
        state: failed ? 'fail' : ok ? 'ok' : 'standby',
        label: failed ? 'FAIL' : ok ? 'OK' : 'STBY',
        title: failed
          ? `kira-pkg: store audit failed (${st.pkgAudit.failed} issues)`
          : `kira-pkg: store ${st.pkgAudit?.storeMode || '0755'} verified`,
      };
    }
    if (name === 'kira-ai') {
      const online = Boolean(st.ai?.online);
      const ready = Boolean(st.ai?.ready);
      return {
        name,
        state: online ? 'ok' : ready ? 'ok' : 'warn',
        label: online ? 'UP' : ready ? 'RDY' : 'OFF',
        title: `kira-ai: ${st.ai?.label || 'KiraMCP v2'}`,
      };
    }
    if (name === 'kira-compositor') {
      const unresp = st.watchdog?.counts?.unresponsive || 0;
      const stalled = st.watchdog?.counts?.stalled || 0;
      const ok = Boolean(st.watchdog?.available || st.glassPolicy?.available || st.live);
      return {
        name,
        state: unresp > 0 ? 'fail' : stalled > 0 ? 'warn' : ok ? 'ok' : 'standby',
        label: unresp > 0 ? 'HANG' : stalled > 0 ? 'SLOW' : ok ? 'UP' : 'STBY',
        title: `kira-compositor: ${st.glassPolicy?.sampler || 'GL_NEAREST'} · ${st.glassPolicy?.opaqueMode ? 'OPAQUE' : `Kawase ${st.glassPolicy?.kawasePasses ?? 3}p`}`,
      };
    }
    // kira-ctl
    const ctlOk = Boolean(st.live || st.doctor?.available);
    return {
      name,
      state: ctlOk ? 'ok' : 'standby',
      label: ctlOk ? 'OK' : 'STBY',
      title: ctlOk ? 'kira-ctl: CLI & telemetry bridge reachable' : 'kira-ctl: fallback telemetry',
    };
  });
}

/**
 * Merges Wave 4 security posture badges with live kernel sandbox audit telemetry.
 */
function buildPostureBadges(security, sandboxAudit, sandboxCheck) {
  const basePosture =
    Array.isArray(security?.posture) && security.posture.length > 0
      ? security.posture
      : FALLBACK_SECURITY.posture;

  const hasAudit = Boolean(sandboxAudit && sandboxAudit.available);
  const hasCheck = Boolean(sandboxCheck && sandboxCheck.available);

  const liveSeccompAvail =
    hasCheck && typeof sandboxCheck.seccompAvailable === 'boolean'
      ? sandboxCheck.seccompAvailable
      : hasAudit && typeof sandboxAudit.seccompAvailable === 'boolean'
        ? sandboxAudit.seccompAvailable
        : null;

  const liveLandlockAbi =
    hasCheck && typeof sandboxCheck.landlockAbi === 'number'
      ? sandboxCheck.landlockAbi
      : hasAudit && typeof sandboxAudit.landlockAbi === 'number'
        ? sandboxAudit.landlockAbi
        : null;

  const liveLandlockSupported =
    hasCheck && typeof sandboxCheck.landlockSupported === 'boolean'
      ? sandboxCheck.landlockSupported
      : hasAudit && typeof sandboxAudit.landlockSupported === 'boolean'
        ? sandboxAudit.landlockSupported
        : liveLandlockAbi !== null
          ? liveLandlockAbi >= 1
          : null;

  const liveLandlockEnforced =
    hasCheck && typeof sandboxCheck.landlockEnforced === 'boolean'
      ? sandboxCheck.landlockEnforced
      : null;

  const liveDegraded =
    hasCheck && typeof sandboxCheck.degraded === 'boolean'
      ? sandboxCheck.degraded
      : null;

  const isDegraded = liveDegraded === true || liveLandlockEnforced === false;

  const badges = basePosture.map((badge) => {
    if (badge.key === 'seccomp' && typeof liveSeccompAvail === 'boolean') {
      const avail = liveSeccompAvail;
      const modeSuffix =
        hasAudit && typeof sandboxAudit.seccompMode === 'number'
          ? ` (mode ${sandboxAudit.seccompMode})`
          : '';
      const readySuffix =
        hasCheck && typeof sandboxCheck.ready === 'boolean'
          ? ` · ${sandboxCheck.ready ? (isDegraded ? 'degraded' : 'ready') : 'not ready'}`
          : isDegraded
            ? ' · degraded'
            : '';
      return {
        ...badge,
        label: avail ? 'Seccomp-BPF' : 'Seccomp Off',
        state: !avail ? 'fail' : badge.state === 'fail' ? 'fail' : badge.state === 'warn' ? 'warn' : 'ok',
        detail: `Seccomp-BPF: ${avail ? 'Available' : 'Unavailable'}${modeSuffix}${readySuffix}`,
        source: hasCheck ? 'sandbox-check' : 'sandbox-audit',
      };
    }

    if (badge.key === 'landlock' && (typeof liveLandlockAbi === 'number' || isDegraded)) {
      const abi = typeof liveLandlockAbi === 'number' ? liveLandlockAbi : null;
      const supported =
        typeof liveLandlockSupported === 'boolean'
          ? liveLandlockSupported
          : abi !== null
            ? abi >= 1
            : false;
      const enforced = !isDegraded && supported && abi !== null && abi >= 1;
      const label = isDegraded
        ? 'Landlock Degraded'
        : enforced
          ? `Landlock v${abi}`
          : 'Landlock N/A';
      const detail = isDegraded
        ? abi !== null && supported && abi >= 1
          ? `Landlock LSM: ABI v${abi} degraded (not enforced)`
          : abi !== null
            ? `Landlock LSM: ABI ${abi} degraded (not enforced on host kernel)`
            : 'Landlock LSM: Degraded (not enforced)'
        : enforced
          ? `Landlock LSM: ABI v${abi} active`
          : `Landlock LSM: ABI ${abi} (unsupported on host kernel)`;
      return {
        ...badge,
        label,
        state: enforced ? (badge.state === 'fail' ? 'warn' : badge.state) : 'warn',
        detail,
        source: hasCheck ? 'sandbox-check' : 'sandbox-audit',
      };
    }

    return badge;
  });

  if (hasAudit && typeof sandboxAudit.rlimitNofileCap === 'number') {
    const cap = sandboxAudit.rlimitNofileCap;
    const hostSuffix =
      typeof sandboxAudit.rlimitNofileCurrent === 'number'
        ? ` (host ${sandboxAudit.rlimitNofileCurrent})`
        : '';
    const coreSuffix = sandboxAudit.rlimitCoreZero === true ? ' · RLIMIT_CORE=0' : '';
    badges.push({
      key: 'nofile',
      label: `NOFILE ${cap}`,
      state: cap > 0 ? 'ok' : 'warn',
      detail: `RLIMIT_NOFILE cap: ${cap}${hostSuffix}${coreSuffix}`,
      source: 'sandbox-audit',
    });
  } else {
    badges.push({
      key: 'nofile',
      label: 'NOFILE cap',
      state: 'ok',
      detail: 'RLIMIT_NOFILE sandbox descriptor cap (static fallback)',
      source: 'static',
    });
  }

  return badges;
}

/**
 * Generates a smooth cubic Bezier SVG path string from an array of { x, y } points.
 */
function buildSmoothPath(points) {
  if (!points.length) return '';
  if (points.length === 1) return `M ${points[0].x.toFixed(2)} ${points[0].y.toFixed(2)}`;

  let d = `M ${points[0].x.toFixed(2)} ${points[0].y.toFixed(2)}`;
  for (let i = 0; i < points.length - 1; i += 1) {
    const p0 = points[Math.max(0, i - 1)];
    const p1 = points[i];
    const p2 = points[i + 1];
    const p3 = points[Math.min(points.length - 1, i + 2)];

    const cp1x = p1.x + (p2.x - p0.x) / 6;
    const cp1y = p1.y + (p2.y - p0.y) / 6;
    const cp2x = p2.x - (p3.x - p1.x) / 6;
    const cp2y = p2.y - (p3.y - p1.y) / 6;

    d += ` C ${cp1x.toFixed(2)} ${cp1y.toFixed(2)}, ${cp2x.toFixed(2)} ${cp2y.toFixed(2)}, ${p2.x.toFixed(2)} ${p2.y.toFixed(2)}`;
  }
  return d;
}

/**
 * Renders the anti-aliased dual-series SVG Telemetry Sparkline (60Hz frame-time & CPU load).
 */
function renderSparklineSvg(frameHistory, cpuHistory) {
  const width = 640;
  const height = 112;
  const padTop = 10;
  const padBottom = 12;
  const padLeft = 6;
  const padRight = 6;
  const plotW = width - padLeft - padRight;
  const plotH = height - padTop - padBottom;
  const baseLineY = height - padBottom;

  const count = Math.max(2, frameHistory.length);
  const stepX = plotW / (count - 1);

  const frameMaxMs = 33.33;
  const framePts = frameHistory.map((ms, idx) => {
    const x = padLeft + idx * stepX;
    const norm = clamp(ms / frameMaxMs, 0, 1);
    const y = padTop + (1 - norm) * plotH;
    return { x, y };
  });

  const cpuPts = cpuHistory.map((pct, idx) => {
    const x = padLeft + idx * stepX;
    const norm = clamp(pct / 100, 0, 1);
    const y = padTop + (1 - norm) * plotH;
    return { x, y };
  });

  const frameLine = buildSmoothPath(framePts);
  const frameArea = `${frameLine} L ${framePts[framePts.length - 1].x.toFixed(2)} ${baseLineY} L ${framePts[0].x.toFixed(2)} ${baseLineY} Z`;

  const cpuLine = buildSmoothPath(cpuPts);
  const cpuArea = `${cpuLine} L ${cpuPts[cpuPts.length - 1].x.toFixed(2)} ${baseLineY} L ${cpuPts[0].x.toFixed(2)} ${baseLineY} Z`;

  const y60Hz = padTop + (1 - 16.67 / frameMaxMs) * plotH;
  const lastFramePt = framePts[framePts.length - 1];
  const lastCpuPt = cpuPts[cpuPts.length - 1];
  const gridYs = [0.25, 0.5, 0.75].map((ratio) => (padTop + ratio * plotH).toFixed(2));

  return `
<svg class="kira-sysmon-chart-svg" viewBox="0 0 ${width} ${height}" preserveAspectRatio="none" shape-rendering="geometricPrecision" role="img" aria-label="60Hz Frame Time and CPU Load Real-Time Telemetry Sparkline">
  <defs>
    <linearGradient id="kiraSmFrameGrad" x1="0" y1="0" x2="0" y2="1">
      <stop offset="0%" stop-color="#38bdf8" stop-opacity="0.34" />
      <stop offset="100%" stop-color="#38bdf8" stop-opacity="0.01" />
    </linearGradient>
    <linearGradient id="kiraSmCpuGrad" x1="0" y1="0" x2="0" y2="1">
      <stop offset="0%" stop-color="#a78bfa" stop-opacity="0.30" />
      <stop offset="100%" stop-color="#a78bfa" stop-opacity="0.01" />
    </linearGradient>
  </defs>

  ${gridYs
    .map(
      (gy) =>
        `<line x1="${padLeft}" y1="${gy}" x2="${width - padRight}" y2="${gy}" stroke="rgba(148,163,184,0.12)" stroke-width="1" vector-effect="non-scaling-stroke" />`
    )
    .join('')}

  <line x1="${padLeft}" y1="${y60Hz.toFixed(2)}" x2="${width - padRight}" y2="${y60Hz.toFixed(2)}" stroke="rgba(56,189,248,0.38)" stroke-width="1" stroke-dasharray="4 4" vector-effect="non-scaling-stroke" />
  <text x="${width - padRight - 4}" y="${(y60Hz - 4).toFixed(2)}" text-anchor="end" fill="rgba(56,189,248,0.75)" font-size="10" font-family="ui-monospace, SFMono-Regular, Menlo, monospace">16.67ms (60Hz)</text>

  <path d="${cpuArea}" fill="url(#kiraSmCpuGrad)" />
  <path d="${frameArea}" fill="url(#kiraSmFrameGrad)" />

  <path d="${cpuLine}" fill="none" stroke="#a78bfa" stroke-width="2" stroke-linecap="round" stroke-linejoin="round" vector-effect="non-scaling-stroke" />
  <path d="${frameLine}" fill="none" stroke="#38bdf8" stroke-width="2.2" stroke-linecap="round" stroke-linejoin="round" vector-effect="non-scaling-stroke" />

  <circle cx="${lastCpuPt.x.toFixed(2)}" cy="${lastCpuPt.y.toFixed(2)}" r="3.5" fill="#a78bfa" stroke="#0b1120" stroke-width="1.5" />
  <circle cx="${lastFramePt.x.toFixed(2)}" cy="${lastFramePt.y.toFixed(2)}" r="3.8" fill="#38bdf8" stroke="#0b1120" stroke-width="1.5" />
</svg>`;
}

/**
 * Fetches JSON from GET /api/status or GET /api/security using kira-shell's api bridge or fetch().
 */
async function fetchEndpointJson(api, path) {
  if (path === '/api/status' && api && typeof api.status === 'function') {
    return api.status();
  }
  if (path === '/api/security' && api && typeof api.security === 'function') {
    return api.security();
  }
  if (path === '/api/ai/tools' && api && typeof api.aiTools === 'function') {
    return api.aiTools();
  }
  if (path === '/api/ai/health' && api && typeof api.aiHealth === 'function') {
    return api.aiHealth();
  }
  if (path === '/api/sandbox-audit' && api && typeof api.sandboxAudit === 'function') {
    return api.sandboxAudit();
  }
  if (path === '/api/sandbox-check' && api && typeof api.sandboxCheck === 'function') {
    return api.sandboxCheck();
  }
  if (path === '/api/doctor' && api && typeof api.doctor === 'function') {
    return api.doctor();
  }
  if (path === '/api/pkg-audit' && api && typeof api.pkgAudit === 'function') {
    return api.pkgAudit();
  }
  if (path === '/api/boot/initramfs' && api && typeof api.bootInitramfs === 'function') {
    return api.bootInitramfs();
  }
  if (path === '/api/supervisor/metrics' && api && typeof api.supervisorMetrics === 'function') {
    return api.supervisorMetrics();
  }
  if (path === '/api/crashes' && api && typeof api.crashList === 'function') {
    return api.crashList();
  }
  if (path === '/api/wm/watchdog' && api && typeof api.wmWatchdog === 'function') {
    return api.wmWatchdog();
  }
  if (path === '/api/glass/policy' && api && typeof api.glassPolicy === 'function') {
    return api.glassPolicy();
  }
  if (path === '/api/services' && api && typeof api.services === 'function') {
    return api.services();
  }
  if (path === '/api/security/kabi' && api && typeof api.securityKabi === 'function') {
    return api.securityKabi();
  }
  if (path === '/api/theme/mtr' && api && typeof api.themeMtr === 'function') {
    return api.themeMtr();
  }
  if (path === '/api/system/w27-status' && api && typeof api.w27Status === 'function') {
    return api.w27Status();
  }
  if (path === '/api/compositor/w28-status' && api && typeof api.w28Status === 'function') {
    return api.w28Status();
  }
  if (path === '/api/sched-status' && api && typeof api.schedStatus === 'function') {
    return api.schedStatus();
  }
  if (path === '/api/compositor/glass-guard' && api && typeof api.glassGuard === 'function') {
    return api.glassGuard();
  }
  if (api && typeof api.get === 'function') {
    return api.get(path);
  }
  if (api && typeof api.fetchJson === 'function') {
    return api.fetchJson(path);
  }
  const baseUrl = api && typeof api.baseUrl === 'string' ? api.baseUrl.replace(/\/$/, '') : '';
  const fetcher =
    api && typeof api.fetch === 'function' ? api.fetch.bind(api) : globalThis.fetch.bind(globalThis);
  const res = await fetcher(`${baseUrl}${path}`, {
    method: 'GET',
    headers: { Accept: 'application/json' },
    cache: 'no-store',
  });
  if (!res.ok) {
    throw new Error(`HTTP ${res.status} on ${path}`);
  }
  const contentType = res.headers?.get?.('content-type') || '';
  if (contentType.includes('application/json')) {
    return res.json();
  }
  const text = await res.text();
  try {
    return JSON.parse(text);
  } catch {
    return { raw: text };
  }
}

/**
 * Creates and returns the KiraSystemMonitor application DOM element.
 * Supports both `createSysMonApp(api)` and `createSysMonApp(containerEl, ctx)`.
 * @param {object|HTMLElement} [apiOrContainer]
 * @param {object} [ctx]
 * @returns {HTMLElement}
 */
export function createSysMonApp(apiOrContainer = {}, ctx = {}) {
  injectStyles();

  const isContainer =
    typeof HTMLElement !== 'undefined' && apiOrContainer instanceof HTMLElement;
  const hostContainer = isContainer ? apiOrContainer : null;
  const api = isContainer ? ctx?.api || {} : apiOrContainer || {};
  const wm = isContainer ? ctx?.wm || null : api?.wm || null;

  const root = document.createElement('section');
  root.className = 'kira-sysmon';
  root.setAttribute('aria-label', 'KiraSystemMonitor');

  const frameHistory = Array.from({ length: HISTORY_LEN }, (_, i) =>
    Number((16.4 + Math.sin(i * 0.45) * 0.45).toFixed(2))
  );
  const cpuHistory = Array.from({ length: HISTORY_LEN }, (_, i) =>
    Number((12.5 + Math.cos(i * 0.35) * 2.8).toFixed(1))
  );

  let latestMeasuredFrameMs = 16.6;
  let lastRafTs = 0;
  let rafId = 0;
  let pollTimer = null;
  let inFlight = false;
  let destroyed = false;
  let hasBeenConnected = false;

  const initialSandboxAudit =
    typeof globalThis !== 'undefined' ? globalThis.__KIRA_INITIAL_DATA?.sandboxAudit : null;
  const initialSandboxCheck =
    typeof window !== 'undefined'
      ? window.__KIRA_INITIAL_DATA?.sandboxCheck
      : typeof globalThis !== 'undefined'
        ? globalThis.__KIRA_INITIAL_DATA?.sandboxCheck
        : null;
  const initialDoctor =
    typeof window !== 'undefined'
      ? window.__KIRA_INITIAL_DATA?.doctor
      : typeof globalThis !== 'undefined'
        ? globalThis.__KIRA_INITIAL_DATA?.doctor
        : null;
  const initialAiHealth =
    typeof window !== 'undefined'
      ? window.__KIRA_INITIAL_DATA?.aiHealth
      : typeof globalThis !== 'undefined'
        ? globalThis.__KIRA_INITIAL_DATA?.aiHealth
        : null;
  const initialPkgAudit =
    typeof window !== 'undefined'
      ? window.__KIRA_INITIAL_DATA?.pkgAudit
      : typeof globalThis !== 'undefined'
        ? globalThis.__KIRA_INITIAL_DATA?.pkgAudit
        : null;
  const initialBootInitramfs =
    typeof window !== 'undefined'
      ? window.__KIRA_INITIAL_DATA?.bootInitramfs
      : typeof globalThis !== 'undefined'
        ? globalThis.__KIRA_INITIAL_DATA?.bootInitramfs
        : null;
  const initialSupervisorMetrics =
    typeof window !== 'undefined'
      ? window.__KIRA_INITIAL_DATA?.supervisorMetrics
      : typeof globalThis !== 'undefined'
        ? globalThis.__KIRA_INITIAL_DATA?.supervisorMetrics
        : null;
  const initialCrashList =
    typeof window !== 'undefined'
      ? window.__KIRA_INITIAL_DATA?.crashList
      : typeof globalThis !== 'undefined'
        ? globalThis.__KIRA_INITIAL_DATA?.crashList
        : null;

  const state = {
    status: normalizeStatus(null),
    security: normalizeSecurity(null, null),
    ai: normalizeAiStatus(null, initialAiHealth),
    aiToolsRaw: null,
    aiHealthRaw: initialAiHealth,
    sandboxAudit: normalizeSandboxAudit(initialSandboxAudit),
    sandboxCheck: normalizeSandboxCheck(initialSandboxCheck),
    doctor: normalizeDoctor(initialDoctor),
    pkgAudit: normalizePkgAudit(initialPkgAudit),
    bootInitramfs: normalizeBootInitramfs(initialBootInitramfs),
    supervisorMetrics: normalizeSupervisorMetrics(initialSupervisorMetrics),
    crashList: normalizeCrashList(initialCrashList),
    watchdog: normalizeWatchdogSnapshot(
      readWmWatchdogSnapshot(wm),
      typeof window !== 'undefined'
        ? window.__KIRA_INITIAL_DATA?.wmWatchdog
        : typeof globalThis !== 'undefined'
          ? globalThis.__KIRA_INITIAL_DATA?.wmWatchdog
          : null
    ),
    glassPolicy: normalizeGlassPolicy(
      typeof window !== 'undefined'
        ? window.__KIRA_INITIAL_DATA?.glassPolicy
        : typeof globalThis !== 'undefined'
          ? globalThis.__KIRA_INITIAL_DATA?.glassPolicy
          : null
    ),
    securityKabi: normalizeSecurityKabi(
      typeof window !== 'undefined'
        ? window.__KIRA_INITIAL_DATA?.securityKabi
        : typeof globalThis !== 'undefined'
          ? globalThis.__KIRA_INITIAL_DATA?.securityKabi
          : null
    ),
    themeMtr: normalizeThemeMtr(
      typeof window !== 'undefined'
        ? window.__KIRA_INITIAL_DATA?.themeMtr
        : typeof globalThis !== 'undefined'
          ? globalThis.__KIRA_INITIAL_DATA?.themeMtr
          : null
    ),
    w27Status: normalizeW27Status(
      typeof window !== 'undefined'
        ? window.__KIRA_INITIAL_DATA?.w27Status
        : typeof globalThis !== 'undefined'
          ? globalThis.__KIRA_INITIAL_DATA?.w27Status
          : null,
      typeof window !== 'undefined'
        ? window.__KIRA_INITIAL_DATA?.glassPolicy
        : typeof globalThis !== 'undefined'
          ? globalThis.__KIRA_INITIAL_DATA?.glassPolicy
          : null
    ),
    w28Status: normalizeW28Status(
      typeof window !== 'undefined'
        ? window.__KIRA_INITIAL_DATA?.w28Status
        : typeof globalThis !== 'undefined'
          ? globalThis.__KIRA_INITIAL_DATA?.w28Status
          : null
    ),
    schedStatus: normalizeSchedStatus(
      typeof window !== 'undefined'
        ? window.__KIRA_INITIAL_DATA?.schedStatus
        : typeof globalThis !== 'undefined'
          ? globalThis.__KIRA_INITIAL_DATA?.schedStatus
          : null
    ),
    glassGuard: normalizeGlassGuard(
      typeof window !== 'undefined'
        ? window.__KIRA_INITIAL_DATA?.glassGuard
        : typeof globalThis !== 'undefined'
          ? globalThis.__KIRA_INITIAL_DATA?.glassGuard
          : null
    ),
    servicesRaw:
      typeof window !== 'undefined'
        ? window.__KIRA_INITIAL_DATA?.services || null
        : typeof globalThis !== 'undefined'
          ? globalThis.__KIRA_INITIAL_DATA?.services || null
          : null,
    footprint: normalizeC11Footprint(
      typeof window !== 'undefined'
        ? window.__KIRA_INITIAL_DATA?.binaryFootprint
        : typeof globalThis !== 'undefined'
          ? globalThis.__KIRA_INITIAL_DATA?.binaryFootprint
          : null
    ),
    gamingReadiness:
      typeof window !== 'undefined'
        ? window.__KIRA_INITIAL_DATA?.gamingReadiness || null
        : typeof globalThis !== 'undefined'
          ? globalThis.__KIRA_INITIAL_DATA?.gamingReadiness || null
          : null,
    live: false,
    lastUpdated: new Date(),
  };

  root.innerHTML = `
    <header class="kira-sysmon-header">
      <div class="kira-sysmon-title-group">
        <h2 class="kira-sysmon-title">KiraSystemMonitor</h2>
        <span class="kira-sysmon-version">KiraOS v0.1.0-alpha</span>
      </div>
      <div class="kira-sysmon-controls">
        <span class="kira-doctor-pill" data-role="doctor-pill" data-state="ok" title="KiraOS Doctor">
          <span class="kira-sec-badge-dot"></span>
          <span data-role="doctor-label">${escapeHtml(formatDoctorPill(state.doctor).label)}</span>
        </span>
        <span class="kira-sysmon-live-pill" data-role="live-pill">
          <span class="kira-sysmon-dot"></span>
          <span data-role="live-label">POLLING · 5s</span>
        </span>
        <button type="button" class="kira-sysmon-refresh-btn" data-role="refresh-btn" title="Refresh telemetry now">
          <svg width="13" height="13" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2.2" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true">
            <path d="M21 12a9 9 0 1 1-2.64-6.36" />
            <polyline points="21 3 21 9 15 9" />
          </svg>
          <span>Refresh</span>
        </button>
      </div>
    </header>

    <div class="kira-sysmon-kpi-grid" data-role="kpi-grid">
      <article class="kira-sysmon-kpi">
        <span class="kira-sysmon-kpi-label">Host Kernel</span>
        <span class="kira-sysmon-kpi-value" data-role="kpi-kernel">${escapeHtml(state.status.kernel)}</span>
        <span class="kira-sysmon-kpi-sub" data-role="kpi-arch">${escapeHtml(state.status.arch)}</span>
      </article>
      <article class="kira-sysmon-kpi">
        <span class="kira-sysmon-kpi-label">CPU Cores</span>
        <span class="kira-sysmon-kpi-value" data-role="kpi-cpus">${escapeHtml(state.status.cpuCores)} Cores</span>
        <span class="kira-sysmon-kpi-sub" data-role="kpi-cpu-load">Load: ${cpuHistory[cpuHistory.length - 1].toFixed(1)}%</span>
      </article>
      <article class="kira-sysmon-kpi">
        <span class="kira-sysmon-kpi-label">Total RAM</span>
        <span class="kira-sysmon-kpi-value" data-role="kpi-ram">${escapeHtml(state.status.ramDetail)}</span>
        <span class="kira-sysmon-kpi-sub" data-role="kpi-ram-sub">Host Physical Memory</span>
      </article>
      <article class="kira-sysmon-kpi">
        <span class="kira-sysmon-kpi-label">GPU / Vulkan ICD</span>
        <span class="kira-sysmon-kpi-value" data-role="kpi-gpu">${escapeHtml(state.status.vulkanPreferred || 'AMD_RADV')}</span>
        <span class="kira-sysmon-kpi-sub" data-role="kpi-gpu-sub">${state.status.icds.length} ICDs · Vulkan Ready</span>
      </article>
      <article class="kira-sysmon-kpi">
        <span class="kira-sysmon-kpi-label">Security Policy</span>
        <span class="kira-sysmon-kpi-value is-policy" data-role="kpi-security">${escapeHtml(state.security.policyLine)}</span>
        <span class="kira-sysmon-kpi-sub" data-role="kpi-security-sub">0 violations · ${state.security.regions} regions</span>
      </article>
    </div>

    <section class="kira-sysmon-panel">
      <div class="kira-sysmon-panel-head">
        <h3 class="kira-sysmon-panel-title">Real-Time Telemetry Sparkline</h3>
        <div class="kira-sysmon-legend">
          <span class="kira-sysmon-legend-item">
            <span class="kira-sysmon-swatch" style="background:#38bdf8;"></span>
            <span data-role="legend-frame">60Hz Frame: 16.6ms</span>
          </span>
          <span class="kira-sysmon-legend-item">
            <span class="kira-sysmon-swatch" style="background:#a78bfa;"></span>
            <span data-role="legend-cpu">CPU Load: 14.2%</span>
          </span>
        </div>
      </div>
      <div class="kira-sysmon-chart-wrap" data-role="chart-wrap"></div>
      <div class="kira-sysmon-chart-footer">
        <span data-role="chart-stats">Target: 16.67ms (60Hz) · Vector SVG</span>
        <span class="kira-sup-metrics-readout is-standby" data-role="supervisor-metrics" data-state="${escapeHtml(formatSupervisorMetrics(state.supervisorMetrics).state)}" title="${escapeHtml(formatSupervisorMetrics(state.supervisorMetrics).title)}">${escapeHtml(formatSupervisorMetrics(state.supervisorMetrics).label)}</span>
        <span class="kira-crash-count-readout is-standby" data-role="crash-count" data-state="${escapeHtml(formatCrashCountBadge(state.crashList).state)}" title="${escapeHtml(formatCrashCountBadge(state.crashList).title)}">${escapeHtml(formatCrashCountBadge(state.crashList).label)}</span>
        <span data-role="last-updated">Updated ${formatTime(state.lastUpdated)}</span>
      </div>
      <div class="kira-sysmon-status-strip" data-role="status-strip">
        <div class="kira-sysmon-status-pills">
          <span class="kira-sysmon-meta-pill is-vulkan" data-role="vulkan-pill">
            <span class="kira-sysmon-mini-dot" style="color:var(--sm-cyan);"></span>
            <span data-role="vulkan-count-label">Vulkan: ${state.status.vulkanCount} ICDs</span>
            <span class="kira-sysmon-pill is-preferred is-compact" data-role="vulkan-preferred-badge">${escapeHtml(state.status.vulkanPreferred)}</span>
          </span>
          <span class="kira-sysmon-meta-pill is-ai" data-role="ai-pill">
            <span class="kira-sysmon-mini-dot"></span>
            <span data-role="ai-status-label">${escapeHtml(state.ai.label)}</span>
          </span>
          <span class="kira-sysmon-meta-pill kira-store-audit-pill" data-role="store-audit-pill" data-state="ok" title="${escapeHtml(formatStoreAuditPill(state.pkgAudit).title)}">
            <span class="kira-sysmon-mini-dot"></span>
            <span data-role="store-audit-label">${escapeHtml(formatStoreAuditPill(state.pkgAudit).label)}</span>
          </span>
          <span class="kira-sysmon-meta-pill kira-sandbox-ready-pill" data-role="kpi-sandbox-readiness" data-state="ok" title="${escapeHtml(formatSandboxReadiness(state.sandboxCheck, state.sandboxAudit).title)}">
            <span class="kira-sysmon-mini-dot"></span>
            <span data-role="kpi-sandbox-readiness-label">${escapeHtml(formatSandboxReadiness(state.sandboxCheck, state.sandboxAudit).label)}</span>
          </span>
        </div>
        <div class="kira-sec-badge-row" data-role="sec-badge-row" aria-label="Live Security Posture"></div>
        <span class="kira-sysmon-status-hint" data-role="vulkan-api-hint">Vulkan 1.3.230 · DISCRETE</span>
      </div>
    </section>

    <section class="kira-sysmon-panel kira-sysmon-compositor-panel" data-role="compositor-watchdog-panel">
      <div class="kira-sysmon-panel-head">
        <h3 class="kira-sysmon-panel-title">Compositor &amp; Watchdog Telemetry</h3>
        <span class="kira-sysmon-kpi-sub" data-role="compositor-summary">Watchdog 500ms · Spatial Glass · 6 Daemons</span>
      </div>
      <div class="kira-comp-subgrid">
        <div class="kira-comp-subcard" data-role="watchdog-card">
          <div class="kira-comp-subcard-head">
            <span class="kira-comp-subcard-title">Window Watchdog (Ping/Pong)</span>
            <span class="kira-comp-subcard-meta" data-role="watchdog-meta">0 windows</span>
          </div>
          <div class="kira-wd-list" data-role="watchdog-list" aria-label="Window Watchdog Status"></div>
        </div>
        <div class="kira-comp-subcard" data-role="glass-policy-card">
          <div class="kira-comp-subcard-head">
            <span class="kira-comp-subcard-title">Spatial Glass &amp; HiDPI Scaling</span>
            <span class="kira-comp-subcard-meta" data-role="glass-scale-meta">1.00x (120/120)</span>
          </div>
          <div class="kira-glass-badges" data-role="glass-policy-badges" aria-label="Spatial Glass and HiDPI Policy"></div>
        </div>
      </div>
      <div class="kira-daemon-strip-wrap">
        <div class="kira-daemon-strip-head">
          <span class="kira-comp-subcard-title">Core 6-Daemon Health Strip</span>
          <span class="kira-comp-subcard-meta" data-role="daemon-strip-meta">6/6 core daemons</span>
        </div>
        <div class="kira-daemon-strip" data-role="daemon-health-strip" aria-label="KiraOS 6-Daemon Health Strip"></div>
      </div>
      <div class="kira-w26-strip-wrap" data-role="w26-telemetry-strip">
        <div class="kira-w26-strip-head">
          <span class="kira-comp-subcard-title">Kernel Security &amp; Kira-MTR (W26)</span>
          <span class="kira-comp-subcard-meta" data-role="w26-strip-meta">Fallback telemetry</span>
        </div>
        <div class="kira-w26-strip" aria-label="Kernel Security and Kira-MTR W26 Telemetry">
          <span class="kira-w26-pill" data-role="w26-cet-pill" data-state="ok">
            <span class="kira-sec-badge-dot"></span>
            <span class="kira-w26-pill-text" data-role="w26-cet-label">CET/SHSTK: IBT/SHSTK</span>
          </span>
          <span class="kira-w26-pill" data-role="w26-uring-pill" data-state="ok">
            <span class="kira-sec-badge-dot"></span>
            <span class="kira-w26-pill-text" data-role="w26-uring-label">io_uring CVE-2026-99802: 9 insns</span>
          </span>
          <span class="kira-w26-pill is-info" data-role="w26-mtr-pill" data-state="ok">
            <span class="kira-sec-badge-dot"></span>
            <span class="kira-w26-pill-text" data-role="w26-mtr-label">Kira-MTR v1 · ep.1 · AA 7.2:1</span>
          </span>
          <span class="kira-w26-pill is-warn" data-role="w26-tpm2-pill" data-state="warn">
            <span class="kira-sec-badge-dot"></span>
            <span class="kira-w26-pill-text" data-role="w26-tpm2-label">TPM2 Anti-Rollback: degraded (no-tpm)</span>
          </span>
        </div>
      </div>
    </section>

    <section class="kira-sysmon-panel kira-sysmon-boot-panel" data-role="boot-readiness-panel">
      <div class="kira-sysmon-panel-head">
        <h3 class="kira-sysmon-panel-title">Boot, Initramfs &amp; ISO Readiness</h3>
        <span class="kira-sysmon-kpi-sub" data-role="boot-summary">${escapeHtml(formatBootReadiness(state.bootInitramfs).summaryText)}</span>
      </div>
      <div class="kira-sysmon-boot-badges">
        <span class="kira-boot-pill" data-role="boot-deterministic-badge" data-state="ok">
          <span class="kira-sec-badge-dot"></span>
          <span data-role="boot-deterministic-label">${escapeHtml(formatBootReadiness(state.bootInitramfs).detBadge.label)}</span>
        </span>
        <span class="kira-boot-pill" data-role="boot-sha256-badge" data-state="ok">
          <span class="kira-sec-badge-dot"></span>
          <span data-role="boot-sha256-label">${escapeHtml(formatBootReadiness(state.bootInitramfs).shaBadge.label)}</span>
        </span>
        <span class="kira-boot-pill is-info" data-role="boot-pack-badge" data-state="info">
          <span class="kira-sec-badge-dot"></span>
          <span data-role="boot-pack-label">${escapeHtml(formatBootReadiness(state.bootInitramfs).packBadge.label)}</span>
        </span>
        <span class="kira-boot-pill is-info" data-role="boot-iso-badge" data-state="info">
          <span class="kira-sec-badge-dot"></span>
          <span data-role="boot-iso-label">${escapeHtml(formatBootReadiness(state.bootInitramfs).isoBadge.label)}</span>
        </span>
      </div>
      <div class="kira-sysmon-boot-tools-row" data-role="boot-toolchain-list" aria-label="Host Initramfs and ISO Toolchain Status"></div>
    </section>

    <section class="kira-sysmon-panel">
      <div class="kira-sysmon-panel-head">
        <h3 class="kira-sysmon-panel-title">Detected Vulkan GPU ICDs</h3>
        <span class="kira-sysmon-kpi-sub" data-role="icd-count">${state.status.icds.length} ICDs detected</span>
      </div>
      <div class="kira-sysmon-icd-list" data-role="icd-list"></div>
    </section>
  `;

  const refs = {
    doctorPill: root.querySelector('[data-role="doctor-pill"]'),
    doctorLabel: root.querySelector('[data-role="doctor-label"]'),
    livePill: root.querySelector('[data-role="live-pill"]'),
    liveLabel: root.querySelector('[data-role="live-label"]'),
    refreshBtn: root.querySelector('[data-role="refresh-btn"]'),
    kpiKernel: root.querySelector('[data-role="kpi-kernel"]'),
    kpiArch: root.querySelector('[data-role="kpi-arch"]'),
    kpiCpus: root.querySelector('[data-role="kpi-cpus"]'),
    kpiCpuLoad: root.querySelector('[data-role="kpi-cpu-load"]'),
    kpiRam: root.querySelector('[data-role="kpi-ram"]'),
    kpiRamSub: root.querySelector('[data-role="kpi-ram-sub"]'),
    kpiGpu: root.querySelector('[data-role="kpi-gpu"]'),
    kpiGpuSub: root.querySelector('[data-role="kpi-gpu-sub"]'),
    kpiSecurity: root.querySelector('[data-role="kpi-security"]'),
    kpiSecuritySub: root.querySelector('[data-role="kpi-security-sub"]'),
    kpiSandboxReadiness: root.querySelector('[data-role="kpi-sandbox-readiness"]'),
    kpiSandboxReadinessLabel: root.querySelector('[data-role="kpi-sandbox-readiness-label"]'),
    legendFrame: root.querySelector('[data-role="legend-frame"]'),
    legendCpu: root.querySelector('[data-role="legend-cpu"]'),
    chartWrap: root.querySelector('[data-role="chart-wrap"]'),
    chartStats: root.querySelector('[data-role="chart-stats"]'),
    supervisorMetrics: root.querySelector('[data-role="supervisor-metrics"]'),
    crashCount: root.querySelector('[data-role="crash-count"]'),
    lastUpdated: root.querySelector('[data-role="last-updated"]'),
    vulkanPill: root.querySelector('[data-role="vulkan-pill"]'),
    vulkanCountLabel: root.querySelector('[data-role="vulkan-count-label"]'),
    vulkanPreferredBadge: root.querySelector('[data-role="vulkan-preferred-badge"]'),
    aiPill: root.querySelector('[data-role="ai-pill"]'),
    aiStatusLabel: root.querySelector('[data-role="ai-status-label"]'),
    storeAuditPill: root.querySelector('[data-role="store-audit-pill"]'),
    storeAuditLabel: root.querySelector('[data-role="store-audit-label"]'),
    secBadgeRow: root.querySelector('[data-role="sec-badge-row"]'),
    vulkanApiHint: root.querySelector('[data-role="vulkan-api-hint"]'),
    bootSummary: root.querySelector('[data-role="boot-summary"]'),
    bootDetBadge: root.querySelector('[data-role="boot-deterministic-badge"]'),
    bootDetLabel: root.querySelector('[data-role="boot-deterministic-label"]'),
    bootShaBadge: root.querySelector('[data-role="boot-sha256-badge"]'),
    bootShaLabel: root.querySelector('[data-role="boot-sha256-label"]'),
    bootPackBadge: root.querySelector('[data-role="boot-pack-badge"]'),
    bootPackLabel: root.querySelector('[data-role="boot-pack-label"]'),
    bootIsoBadge: root.querySelector('[data-role="boot-iso-badge"]'),
    bootIsoLabel: root.querySelector('[data-role="boot-iso-label"]'),
    bootToolchainList: root.querySelector('[data-role="boot-toolchain-list"]'),
    compositorSummary: root.querySelector('[data-role="compositor-summary"]'),
    watchdogMeta: root.querySelector('[data-role="watchdog-meta"]'),
    watchdogList: root.querySelector('[data-role="watchdog-list"]'),
    glassScaleMeta: root.querySelector('[data-role="glass-scale-meta"]'),
    glassPolicyBadges: root.querySelector('[data-role="glass-policy-badges"]'),
    daemonStripMeta: root.querySelector('[data-role="daemon-strip-meta"]'),
    daemonHealthStrip: root.querySelector('[data-role="daemon-health-strip"]'),
    w26StripMeta: root.querySelector('[data-role="w26-strip-meta"]'),
    w26CetPill: root.querySelector('[data-role="w26-cet-pill"]'),
    w26CetLabel: root.querySelector('[data-role="w26-cet-label"]'),
    w26UringPill: root.querySelector('[data-role="w26-uring-pill"]'),
    w26UringLabel: root.querySelector('[data-role="w26-uring-label"]'),
    w26MtrPill: root.querySelector('[data-role="w26-mtr-pill"]'),
    w26MtrLabel: root.querySelector('[data-role="w26-mtr-label"]'),
    w26Tpm2Pill: root.querySelector('[data-role="w26-tpm2-pill"]'),
    w26Tpm2Label: root.querySelector('[data-role="w26-tpm2-label"]'),
    icdCount: root.querySelector('[data-role="icd-count"]'),
    icdList: root.querySelector('[data-role="icd-list"]'),
    w27StripMeta: null,
    w27TrainPill: null,
    w27TrainLabel: null,
    w27EmpopPill: null,
    w27EmpopLabel: null,
    w27CsrdvPill: null,
    w27CsrdvLabel: null,
    w27ThermalPill: null,
    w27ThermalLabel: null,
    w28CardMeta: null,
    w28FifoTile: null,
    w28FifoValue: null,
    w28FifoSub: null,
    w28PwTile: null,
    w28PwValue: null,
    w28PwSub: null,
    w28LockTile: null,
    w28LockValue: null,
    w28LockSub: null,
    w28SecTitle: null,
    w28SecPills: null,
    w31CardMeta: null,
    w31ScxTile: null,
    w31ScxBadge: null,
    w31ScxValue: null,
    w31ScxSub: null,
    w31GgTile: null,
    w31GgBadge: null,
    w31GgValue: null,
    w31GgSub: null,
    footprintReadout: null,
    footprintBudgetPill: null,
    footprintTrack: null,
    footprintScalePct: null,
    footprintBins: null,
    runtimeSummary: null,
    runtimeGrid: null,
  };

  // Build Activity Monitor "6-Binary C11 Footprint Gauge (<= 4.000 MiB)" & "Universal 6-OS Runtime Engines" panels
  // using ONLY safe DOM APIs (document.createElement + textContent).
  {
    const dualGrid = document.createElement('div');
    dualGrid.className = 'kira-am-dual-grid';
    dualGrid.setAttribute('data-role', 'activity-monitor-core-grid');

    // Panel A: 6-Binary C11 Footprint Gauge
    const fpPanel = document.createElement('section');
    fpPanel.className = 'kira-sysmon-panel';
    fpPanel.setAttribute('data-role', 'footprint-gauge-panel');

    const fpHead = document.createElement('div');
    fpHead.className = 'kira-sysmon-panel-head';

    const fpTitle = document.createElement('h3');
    fpTitle.className = 'kira-sysmon-panel-title';
    fpTitle.textContent = '6-Binary C11 Footprint Gauge';

    const fpMeta = document.createElement('div');
    fpMeta.className = 'kira-footprint-head-meta';

    const fpReadout = document.createElement('span');
    fpReadout.className = 'kira-footprint-readout';
    fpReadout.setAttribute('data-role', 'footprint-readout');
    fpReadout.textContent = '1.381 MiB / 4.000 MiB';

    const fpBudgetPill = document.createElement('span');
    fpBudgetPill.className = 'kira-footprint-budget-pill';
    fpBudgetPill.setAttribute('data-role', 'footprint-budget-pill');
    fpBudgetPill.setAttribute('data-state', 'ok');
    fpBudgetPill.textContent = 'PASS <= 4.000 MiB';

    fpMeta.appendChild(fpReadout);
    fpMeta.appendChild(fpBudgetPill);
    fpHead.appendChild(fpTitle);
    fpHead.appendChild(fpMeta);

    const fpBarWrap = document.createElement('div');
    fpBarWrap.className = 'kira-footprint-bar-wrap';

    const fpTrack = document.createElement('div');
    fpTrack.className = 'kira-footprint-track';
    fpTrack.setAttribute('role', 'progressbar');
    fpTrack.setAttribute('aria-label', '6-Binary C11 Footprint against 4.000 MiB budget');
    fpTrack.setAttribute('aria-valuemin', '0');
    fpTrack.setAttribute('aria-valuemax', '4.000');
    fpTrack.setAttribute('data-role', 'footprint-track');

    const fpScale = document.createElement('div');
    fpScale.className = 'kira-footprint-scale';
    const fpScaleStart = document.createElement('span');
    fpScaleStart.textContent = '0.000 MiB';
    const fpScalePct = document.createElement('span');
    fpScalePct.setAttribute('data-role', 'footprint-scale-pct');
    fpScalePct.textContent = '34.5% of 4.000 MiB budget';
    const fpScaleMax = document.createElement('span');
    fpScaleMax.textContent = 'Budget: 4.000 MiB';
    fpScale.appendChild(fpScaleStart);
    fpScale.appendChild(fpScalePct);
    fpScale.appendChild(fpScaleMax);

    fpBarWrap.appendChild(fpTrack);
    fpBarWrap.appendChild(fpScale);

    const fpBins = document.createElement('div');
    fpBins.className = 'kira-footprint-bins';
    fpBins.setAttribute('data-role', 'footprint-bins');

    fpPanel.appendChild(fpHead);
    fpPanel.appendChild(fpBarWrap);
    fpPanel.appendChild(fpBins);

    // Panel B: Universal 6-OS Runtime Engines
    const rtPanel = document.createElement('section');
    rtPanel.className = 'kira-sysmon-panel';
    rtPanel.setAttribute('data-role', 'runtime-engines-panel');

    const rtHead = document.createElement('div');
    rtHead.className = 'kira-sysmon-panel-head';

    const rtTitle = document.createElement('h3');
    rtTitle.className = 'kira-sysmon-panel-title';
    rtTitle.textContent = '6-OS Runtime Engine Status';

    const rtSummary = document.createElement('span');
    rtSummary.className = 'kira-sysmon-kpi-sub';
    rtSummary.setAttribute('data-role', 'runtime-summary');
    rtSummary.textContent = '6/6 Universal Engines Ready';

    rtHead.appendChild(rtTitle);
    rtHead.appendChild(rtSummary);

    const rtGrid = document.createElement('div');
    rtGrid.className = 'kira-runtime-grid';
    rtGrid.setAttribute('data-role', 'runtime-engines-grid');
    rtGrid.setAttribute('aria-label', 'Universal 6-OS Runtime Engine Status');

    rtPanel.appendChild(rtHead);
    rtPanel.appendChild(rtGrid);

    dualGrid.appendChild(fpPanel);
    dualGrid.appendChild(rtPanel);

    const compositorPanel = root.querySelector('[data-role="compositor-watchdog-panel"]');
    if (compositorPanel && compositorPanel.parentNode === root) {
      root.insertBefore(dualGrid, compositorPanel);
    } else {
      root.appendChild(dualGrid);
    }

    refs.footprintReadout = fpReadout;
    refs.footprintBudgetPill = fpBudgetPill;
    refs.footprintTrack = fpTrack;
    refs.footprintScalePct = fpScalePct;
    refs.footprintBins = fpBins;
    refs.runtimeSummary = rtSummary;
    refs.runtimeGrid = rtGrid;
  }

  // Build "W27 Core Security & Thermal" glassmorphic telemetry strip using ONLY safe DOM APIs
  // (document.createElement + textContent; zero innerHTML with dynamic data).
  {
    const createW27Pill = (pillRole, labelRole, initialText, extraClass = '') => {
      const pill = document.createElement('span');
      pill.className = extraClass ? `kira-w27-pill ${extraClass}` : 'kira-w27-pill';
      pill.setAttribute('data-role', pillRole);
      pill.setAttribute('data-state', 'ok');

      const dot = document.createElement('span');
      dot.className = 'kira-sec-badge-dot';
      dot.setAttribute('aria-hidden', 'true');

      const label = document.createElement('span');
      label.className = 'kira-w27-pill-text';
      label.setAttribute('data-role', labelRole);
      label.textContent = initialText;

      pill.appendChild(dot);
      pill.appendChild(label);
      return { pill, label };
    };

    const w27Wrap = document.createElement('div');
    w27Wrap.className = 'kira-w27-strip-wrap';
    w27Wrap.setAttribute('data-role', 'w27-telemetry-strip');

    const w27Head = document.createElement('div');
    w27Head.className = 'kira-w27-strip-head';

    const w27Title = document.createElement('span');
    w27Title.className = 'kira-comp-subcard-title';
    w27Title.textContent = 'W27 Core Security & Thermal';

    const w27Meta = document.createElement('span');
    w27Meta.className = 'kira-comp-subcard-meta';
    w27Meta.setAttribute('data-role', 'w27-strip-meta');
    w27Meta.textContent = 'Fallback telemetry';

    w27Head.appendChild(w27Title);
    w27Head.appendChild(w27Meta);

    const w27Grid = document.createElement('div');
    w27Grid.className = 'kira-w27-strip';
    w27Grid.setAttribute('aria-label', 'W27 Core Security and Thermal Telemetry');

    const train = createW27Pill('w27-trainguard-pill', 'w27-trainguard-label', 'KiraTrainGuard: IDLE');
    const empop = createW27Pill('w27-empop-pill', 'w27-empop-label', 'EMPOP-v1: sealed memfd');
    const csrdv = createW27Pill('w27-csrdv-pill', 'w27-csrdv-label', 'CS-RDV: Redacted', 'is-info');
    const thermal = createW27Pill(
      'w27-thermal-pill',
      'w27-thermal-label',
      'Thermal: NOMINAL · Blur Shed: OFF · GPU Idle Sleep: ON'
    );

    w27Grid.appendChild(train.pill);
    w27Grid.appendChild(empop.pill);
    w27Grid.appendChild(csrdv.pill);
    w27Grid.appendChild(thermal.pill);

    w27Wrap.appendChild(w27Head);
    w27Wrap.appendChild(w27Grid);

    const compositorPanel = root.querySelector('[data-role="compositor-watchdog-panel"]');
    if (compositorPanel) {
      compositorPanel.appendChild(w27Wrap);
    } else {
      root.appendChild(w27Wrap);
    }

    refs.w27StripMeta = w27Meta;
    refs.w27TrainPill = train.pill;
    refs.w27TrainLabel = train.label;
    refs.w27EmpopPill = empop.pill;
    refs.w27EmpopLabel = empop.label;
    refs.w27CsrdvPill = csrdv.pill;
    refs.w27CsrdvLabel = csrdv.label;
    refs.w27ThermalPill = thermal.pill;
    refs.w27ThermalLabel = thermal.label;
  }

  // Build "Wave 28 Compositor & Core Security Telemetry" card using ONLY safe DOM APIs
  // (document.createElement + textContent; zero innerHTML with dynamic data).
  {
    const createW28Tile = (tileRole, labelText, initialValue, initialSub) => {
      const tile = document.createElement('div');
      tile.className = 'kira-w28-tile';
      tile.setAttribute('data-role', tileRole);
      tile.setAttribute('data-state', 'ok');

      const labelEl = document.createElement('span');
      labelEl.className = 'kira-w28-tile-label';
      labelEl.textContent = labelText;

      const valueEl = document.createElement('span');
      valueEl.className = 'kira-w28-tile-value';
      valueEl.textContent = initialValue;

      const subEl = document.createElement('span');
      subEl.className = 'kira-w28-tile-sub';
      subEl.textContent = initialSub;

      tile.appendChild(labelEl);
      tile.appendChild(valueEl);
      tile.appendChild(subEl);
      return { tile, valueEl, subEl };
    };

    const w28Wrap = document.createElement('div');
    w28Wrap.className = 'kira-w28-card';
    w28Wrap.setAttribute('data-role', 'w28-telemetry-card');

    const w28Head = document.createElement('div');
    w28Head.className = 'kira-w28-head';

    const w28Title = document.createElement('span');
    w28Title.className = 'kira-comp-subcard-title';
    w28Title.textContent = 'Wave 28 Compositor & Core Security Telemetry';

    const w28Meta = document.createElement('span');
    w28Meta.className = 'kira-comp-subcard-meta';
    w28Meta.setAttribute('data-role', 'w28-card-meta');
    w28Meta.textContent = 'Fallback telemetry';

    w28Head.appendChild(w28Title);
    w28Head.appendChild(w28Meta);

    const w28Grid = document.createElement('div');
    w28Grid.className = 'kira-w28-metrics-grid';
    w28Grid.setAttribute('aria-label', 'Wave 28 Compositor Telemetry');

    const fifoTile = createW28Tile(
      'w28-fifo-tile',
      'wp_fifo_v1',
      '4-slot frame-pacing ring',
      '0 idle GPU wakeups'
    );
    const pwTile = createW28Tile(
      'w28-pipewire-tile',
      'PipeWire Quantum',
      '1024 · 47 IRQ/s',
      'Mode: NORMAL (256/1024/2048)'
    );
    const lockTile = createW28Tile(
      'w28-session-lock-tile',
      'ext-session-lock-v1',
      'UNLOCKED',
      'Screencopy Gate: OPEN'
    );

    w28Grid.appendChild(fifoTile.tile);
    w28Grid.appendChild(pwTile.tile);
    w28Grid.appendChild(lockTile.tile);

    const secBlock = document.createElement('div');
    secBlock.className = 'kira-w28-sec-block';

    const secHead = document.createElement('div');
    secHead.className = 'kira-w28-sec-head';

    const secTitle = document.createElement('span');
    secTitle.className = 'kira-w28-sec-title';
    secTitle.setAttribute('data-role', 'w28-sec-title');
    secTitle.textContent = 'RFC-W28-T1 Core Security (Check 74 PASS)';

    secHead.appendChild(secTitle);

    const secPills = document.createElement('div');
    secPills.className = 'kira-w28-sec-pills';
    secPills.setAttribute('data-role', 'w28-sec-pills');
    secPills.setAttribute('aria-label', 'RFC-W28-T1 Core Security Modules');

    const pillRefs = {};
    for (const mod of FALLBACK_W28_STATUS.coreSecurity.modules) {
      const pill = document.createElement('span');
      pill.className = 'kira-w28-pill';
      pill.setAttribute('data-role', `w28-sec-pill-${mod.key}`);
      pill.setAttribute('data-state', 'ok');

      const dot = document.createElement('span');
      dot.className = 'kira-sec-badge-dot';
      dot.setAttribute('aria-hidden', 'true');

      const label = document.createElement('span');
      label.textContent = mod.label;

      pill.appendChild(dot);
      pill.appendChild(label);
      secPills.appendChild(pill);
      pillRefs[mod.key] = { pill, label };
    }

    secBlock.appendChild(secHead);
    secBlock.appendChild(secPills);

    w28Wrap.appendChild(w28Head);
    w28Wrap.appendChild(w28Grid);
    w28Wrap.appendChild(secBlock);

    const compositorPanel = root.querySelector('[data-role="compositor-watchdog-panel"]');
    if (compositorPanel) {
      compositorPanel.appendChild(w28Wrap);
    } else {
      root.appendChild(w28Wrap);
    }

    refs.w28CardMeta = w28Meta;
    refs.w28FifoTile = fifoTile.tile;
    refs.w28FifoValue = fifoTile.valueEl;
    refs.w28FifoSub = fifoTile.subEl;
    refs.w28PwTile = pwTile.tile;
    refs.w28PwValue = pwTile.valueEl;
    refs.w28PwSub = pwTile.subEl;
    refs.w28LockTile = lockTile.tile;
    refs.w28LockValue = lockTile.valueEl;
    refs.w28LockSub = lockTile.subEl;
    refs.w28SecTitle = secTitle;
    refs.w28SecPills = pillRefs;
  }

  // Build "Wave 31 Scheduler & GlassGuard Telemetry" card using ONLY safe DOM APIs
  // (document.createElement + textContent; zero innerHTML with dynamic data).
  {
    const createW31Tile = (tileRole, labelText, initialBadge, initialValue, initialSub) => {
      const tile = document.createElement('div');
      tile.className = 'kira-w31-tile';
      tile.setAttribute('data-role', tileRole);
      tile.setAttribute('data-state', 'ok');

      const headEl = document.createElement('div');
      headEl.className = 'kira-w31-tile-head';

      const labelEl = document.createElement('span');
      labelEl.className = 'kira-w31-tile-label';
      labelEl.textContent = labelText;

      const badgeEl = document.createElement('span');
      badgeEl.className = 'kira-w31-tile-badge';
      badgeEl.textContent = initialBadge;

      headEl.appendChild(labelEl);
      headEl.appendChild(badgeEl);

      const valueEl = document.createElement('span');
      valueEl.className = 'kira-w31-tile-value';
      valueEl.textContent = initialValue;

      const subEl = document.createElement('span');
      subEl.className = 'kira-w31-tile-sub';
      subEl.textContent = initialSub;

      tile.appendChild(headEl);
      tile.appendChild(valueEl);
      tile.appendChild(subEl);
      return { tile, badgeEl, valueEl, subEl };
    };

    const w31Wrap = document.createElement('div');
    w31Wrap.className = 'kira-w31-card';
    w31Wrap.setAttribute('data-role', 'w31-telemetry-card');

    const w31Head = document.createElement('div');
    w31Head.className = 'kira-w31-head';

    const w31Title = document.createElement('span');
    w31Title.className = 'kira-comp-subcard-title';
    w31Title.textContent = 'Wave 31 SCXWatch & GlassGuard Telemetry';

    const w31Meta = document.createElement('span');
    w31Meta.className = 'kira-comp-subcard-meta';
    w31Meta.setAttribute('data-role', 'w31-card-meta');
    w31Meta.textContent = 'Fallback telemetry';

    w31Head.appendChild(w31Title);
    w31Head.appendChild(w31Meta);

    const w31Grid = document.createElement('div');
    w31Grid.className = 'kira-w31-metrics-grid';
    w31Grid.setAttribute('aria-label', 'Wave 31 Scheduler and GlassGuard Telemetry');

    const scxTile = createW31Tile(
      'w31-scx-tile',
      'Kira-SCXWatch · sched_ext',
      'UNSUPPORTED',
      'State: unsupported · ops: none',
      'Check 86 · kira-ctl sched-status'
    );
    const ggTile = createW31Tile(
      'w31-glassguard-tile',
      'Q7 Kira-GlassGuard · WCAG 2.2',
      'PRIMED',
      'Target: AA 4.5:1 · AUTO',
      'Primed: YES · Scrim Boost: OFF'
    );

    w31Grid.appendChild(scxTile.tile);
    w31Grid.appendChild(ggTile.tile);

    w31Wrap.appendChild(w31Head);
    w31Wrap.appendChild(w31Grid);

    const compositorPanel = root.querySelector('[data-role="compositor-watchdog-panel"]');
    if (compositorPanel) {
      compositorPanel.appendChild(w31Wrap);
    } else {
      root.appendChild(w31Wrap);
    }

    refs.w31CardMeta = w31Meta;
    refs.w31ScxTile = scxTile.tile;
    refs.w31ScxBadge = scxTile.badgeEl;
    refs.w31ScxValue = scxTile.valueEl;
    refs.w31ScxSub = scxTile.subEl;
    refs.w31GgTile = ggTile.tile;
    refs.w31GgBadge = ggTile.badgeEl;
    refs.w31GgValue = ggTile.valueEl;
    refs.w31GgSub = ggTile.subEl;
  }

  function render() {
    const {
      status,
      security,
      ai,
      sandboxAudit,
      sandboxCheck,
      doctor,
      pkgAudit,
      bootInitramfs,
      supervisorMetrics,
      crashList,
      watchdog,
      glassPolicy,
      securityKabi,
      themeMtr,
      w27Status,
      w28Status,
      schedStatus,
      glassGuard,
      servicesRaw,
      live,
      lastUpdated,
    } = state;
    const latestFrame = frameHistory[frameHistory.length - 1];
    const latestCpu = cpuHistory[cpuHistory.length - 1];
    const hz = latestFrame > 0 ? Math.round(1000 / latestFrame) : 60;

    const doctorView = formatDoctorPill(doctor);
    refs.doctorLabel.textContent = doctorView.label;
    refs.doctorPill.dataset.state = doctorView.state;
    refs.doctorPill.classList.toggle('is-warn', doctorView.state === 'warn');
    refs.doctorPill.classList.toggle('is-fail', doctorView.state === 'fail');
    refs.doctorPill.title = doctorView.title;

    refs.livePill.classList.toggle('is-degraded', !live);
    refs.liveLabel.textContent = live ? 'LIVE · 5s' : 'FALLBACK · 5s';

    refs.kpiKernel.textContent = status.kernel;
    refs.kpiArch.textContent = `${status.arch} · ${status.userland}`;

    refs.kpiCpus.textContent = `${status.cpuCores} ${status.cpuCores === 1 ? 'Core' : 'Cores'}`;
    refs.kpiCpuLoad.textContent = `Load: ${latestCpu.toFixed(1)}%`;

    refs.kpiRam.textContent = status.ramDetail;
    refs.kpiRamSub.textContent =
      typeof status.ramUsedGiB === 'number'
        ? `${status.ramUsedGiB.toFixed(2)} GiB used`
        : 'Host Physical Memory';

    if (refs.kpiGpu && refs.kpiGpuSub) {
      const topIcd = status.icds.find((i) => i.preferred) || status.icds[0];
      const topIcdCount =
        typeof status.vulkanCount === 'number' ? status.vulkanCount : status.icds.length;
      refs.kpiGpu.textContent = status.vulkanPreferred || topIcd?.name || 'Vulkan ICD';
      refs.kpiGpuSub.textContent = topIcd
        ? `${topIcdCount} ICD${topIcdCount === 1 ? '' : 's'} · v${topIcd.apiVersion} · ${topIcd.deviceClass}`
        : `${topIcdCount} ICDs detected`;
    }

    if (refs.footprintTrack && refs.footprintBins) {
      const fp = state.footprint || normalizeC11Footprint(null);
      refs.footprintReadout.textContent = `${fp.totalMiB.toFixed(3)} MiB / ${fp.budgetMiB.toFixed(3)} MiB`;
      refs.footprintBudgetPill.textContent = fp.withinBudget
        ? `PASS <= ${fp.budgetMiB.toFixed(3)} MiB`
        : `OVER > ${fp.budgetMiB.toFixed(3)} MiB`;
      refs.footprintBudgetPill.dataset.state = fp.state;
      refs.footprintBudgetPill.classList.toggle('is-warn', fp.state === 'warn');
      refs.footprintBudgetPill.classList.toggle('is-fail', fp.state === 'fail');
      refs.footprintTrack.setAttribute('aria-valuenow', fp.totalMiB.toFixed(3));
      refs.footprintScalePct.textContent = `${fp.pctOfBudget.toFixed(1)}% of ${fp.budgetMiB.toFixed(3)} MiB budget (${fp.binaries.length} binaries)`;

      refs.footprintTrack.textContent = '';
      refs.footprintBins.textContent = '';
      for (const bin of fp.binaries) {
        const binMiB = bin.bytes / (1024 * 1024);
        const widthPct = Math.max(0.8, (binMiB / fp.budgetMiB) * 100);
        const seg = document.createElement('div');
        seg.className = 'kira-footprint-seg';
        seg.style.width = `${widthPct.toFixed(2)}%`;
        seg.style.background = bin.color;
        seg.title = `${bin.name} (${bin.role}): ${(bin.bytes / 1024).toFixed(1)} KiB`;
        refs.footprintTrack.appendChild(seg);

        const chip = document.createElement('div');
        chip.className = 'kira-footprint-bin-chip';
        chip.title = `${bin.name} · ${bin.role} · ${bin.bytes.toLocaleString()} bytes`;

        const left = document.createElement('span');
        left.className = 'kira-footprint-bin-left';
        const dot = document.createElement('span');
        dot.className = 'kira-footprint-bin-dot';
        dot.style.background = bin.color;
        const nameEl = document.createElement('span');
        nameEl.className = 'kira-footprint-bin-name';
        nameEl.textContent = bin.name;
        left.appendChild(dot);
        left.appendChild(nameEl);

        const sizeEl = document.createElement('span');
        sizeEl.className = 'kira-footprint-bin-size';
        sizeEl.textContent = `${(bin.bytes / 1024).toFixed(0)}K`;

        chip.appendChild(left);
        chip.appendChild(sizeEl);
        refs.footprintBins.appendChild(chip);
      }
    }

    if (refs.runtimeGrid && refs.runtimeSummary) {
      const runtimes = buildSixOsRuntimeStatus(status, sandboxCheck, state.gamingReadiness);
      const readyCount = runtimes.filter((r) => r.state === 'ok').length;
      refs.runtimeSummary.textContent = `${readyCount}/6 Engines Ready · KiraOS v0.1.0-alpha`;
      refs.runtimeGrid.textContent = '';
      for (const rt of runtimes) {
        const card = document.createElement('div');
        card.className = 'kira-runtime-card';
        card.setAttribute('data-runtime-id', rt.id);
        card.setAttribute('data-state', rt.state);

        const top = document.createElement('div');
        top.className = 'kira-runtime-card-top';

        const nameEl = document.createElement('span');
        nameEl.className = 'kira-runtime-name';
        nameEl.textContent = rt.name;

        const pill = document.createElement('span');
        pill.className = `kira-runtime-pill${rt.state === 'warn' ? ' is-warn' : ''}`;
        pill.textContent = rt.statusText;

        top.appendChild(nameEl);
        top.appendChild(pill);

        const detailEl = document.createElement('span');
        detailEl.className = 'kira-runtime-detail';
        detailEl.textContent = rt.detail;
        detailEl.title = `${rt.name} · ${rt.detail}`;

        card.appendChild(top);
        card.appendChild(detailEl);
        refs.runtimeGrid.appendChild(card);
      }
    }

    refs.kpiSecurity.textContent = security.policyLine;
    refs.kpiSecurity.style.color = security.wxClean ? 'var(--sm-emerald)' : 'var(--sm-rose)';
    refs.kpiSecuritySub.textContent = `${security.wxViolations} W^X violations · ${security.regions} regions`;

    const sandboxReadinessView = formatSandboxReadiness(sandboxCheck, sandboxAudit);
    refs.kpiSandboxReadinessLabel.textContent = sandboxReadinessView.label;
    refs.kpiSandboxReadiness.dataset.state = sandboxReadinessView.state;
    refs.kpiSandboxReadiness.classList.toggle('is-warn', sandboxReadinessView.state === 'warn');
    refs.kpiSandboxReadiness.classList.toggle('is-fail', sandboxReadinessView.state === 'fail');
    refs.kpiSandboxReadiness.title = sandboxReadinessView.title;

    refs.legendFrame.textContent = `60Hz Frame: ${latestFrame.toFixed(1)}ms (${hz}Hz)`;
    refs.legendCpu.textContent = `CPU Load: ${latestCpu.toFixed(1)}%`;
    refs.chartWrap.innerHTML = renderSparklineSvg(frameHistory, cpuHistory);

    const avgFrame = frameHistory.reduce((a, b) => a + b, 0) / frameHistory.length;
    const avgCpu = cpuHistory.reduce((a, b) => a + b, 0) / cpuHistory.length;
    refs.chartStats.textContent = `Avg Frame: ${avgFrame.toFixed(2)}ms · Avg CPU: ${avgCpu.toFixed(1)}% · ${HISTORY_LEN} samples`;
    if (refs.supervisorMetrics) {
      const supView = formatSupervisorMetrics(supervisorMetrics);
      refs.supervisorMetrics.textContent = supView.label;
      refs.supervisorMetrics.dataset.state = supView.state;
      refs.supervisorMetrics.classList.toggle('is-ok', supView.state === 'ok');
      refs.supervisorMetrics.classList.toggle('is-warn', supView.state === 'warn');
      refs.supervisorMetrics.classList.toggle('is-standby', supView.state === 'standby');
      refs.supervisorMetrics.title = supView.title;
    }
    if (refs.crashCount) {
      const crashView = formatCrashCountBadge(crashList);
      refs.crashCount.textContent = crashView.label;
      refs.crashCount.dataset.state = crashView.state;
      refs.crashCount.classList.toggle('is-ok', crashView.state === 'ok');
      refs.crashCount.classList.toggle('is-warn', crashView.state === 'warn');
      refs.crashCount.classList.toggle('is-standby', crashView.state === 'standby');
      refs.crashCount.title = crashView.title;
    }
    refs.lastUpdated.textContent = `Updated ${formatTime(lastUpdated)}`;

    const icdTotal =
      typeof status.vulkanCount === 'number' ? status.vulkanCount : status.icds.length;
    const preferredIcd = status.icds.find((i) => i.preferred) || status.icds[0];
    const preferredName = status.vulkanPreferred || preferredIcd?.name || 'AMD_RADV';

    refs.vulkanCountLabel.textContent = `Vulkan: ${icdTotal} ICD${icdTotal === 1 ? '' : 's'}`;
    refs.vulkanPreferredBadge.textContent = preferredName;
    refs.vulkanPill.title = `Detected ${icdTotal} Vulkan ICD${icdTotal === 1 ? '' : 's'} · Preferred: ${preferredName}`;
    refs.vulkanApiHint.textContent = preferredIcd
      ? `Vulkan ${preferredIcd.apiVersion} · ${preferredIcd.deviceClass}`
      : 'Vulkan Ready';

    refs.aiStatusLabel.textContent = ai.label;
    refs.aiPill.classList.toggle('is-standby', !ai.online && ai.ready);
    refs.aiPill.classList.toggle('is-offline', !ai.ready);
    const aiTitleParts = [ai.protocol, ai.transport];
    if (ai.toolCount > 0) aiTitleParts.push(`${ai.toolCount} ${ai.toolCount === 1 ? 'tool' : 'tools'}`);
    if (ai.ggufParser) aiTitleParts.push(`GGUF ${ai.ggufParser}`);
    if (ai.ipcHardening) aiTitleParts.push(ai.ipcHardening);
    refs.aiPill.title = aiTitleParts.join(' · ');

    const storeAuditView = formatStoreAuditPill(pkgAudit);
    refs.storeAuditLabel.textContent = storeAuditView.label;
    refs.storeAuditPill.dataset.state = storeAuditView.state;
    refs.storeAuditPill.classList.toggle('is-warn', storeAuditView.state === 'warn');
    refs.storeAuditPill.classList.toggle('is-fail', storeAuditView.state === 'fail');
    refs.storeAuditPill.title = storeAuditView.title;

    const postureBadges = buildPostureBadges(security, sandboxAudit, sandboxCheck);
    refs.secBadgeRow.innerHTML = postureBadges
      .map((badge) => {
        const stateClass =
          badge.state === 'fail' ? ' is-fail' : badge.state === 'warn' ? ' is-warn' : '';
        const isLiveBadge =
          badge.source === 'sandbox-check' || badge.source === 'sandbox-audit'
            ? true
            : live && badge.source !== 'static';
        const modeTag = isLiveBadge ? 'Live' : 'Fallback';
        const titleText = `${badge.detail} (${modeTag})`;
        return `<span class="kira-sec-badge${stateClass}" data-sec-key="${escapeHtml(badge.key)}" data-state="${escapeHtml(badge.state)}" title="${escapeHtml(titleText)}"><span class="kira-sec-badge-dot"></span><span>${escapeHtml(badge.label)}</span></span>`;
      })
      .join('');

    // Render Compositor & Watchdog Telemetry card
    const wd = watchdog || FALLBACK_WATCHDOG;
    const gp = glassPolicy || FALLBACK_GLASS_POLICY;
    const daemons = buildDaemonHealthStrip(servicesRaw, state);
    const healthyDaemons = daemons.filter((d) => d.state === 'ok').length;

    if (refs.compositorSummary) {
      const wdPingSummary = typeof wd.avgPingMs === 'number' ? `${wd.avgPingMs}ms avg` : `${wd.tickMs}ms tick`;
      const modeTag = gp.opaqueMode ? 'OPAQUE' : `Kawase ${gp.kawasePasses}p`;
      refs.compositorSummary.textContent = `${wdPingSummary} · ${modeTag} · ${gp.sampler} · ${healthyDaemons}/6 daemons OK`;
    }

    if (refs.watchdogMeta) {
      const totalWin = wd.windows.length;
      const parts = [];
      if (wd.counts.unresponsive > 0) parts.push(`${wd.counts.unresponsive} UNRESP`);
      if (wd.counts.stalled > 0) parts.push(`${wd.counts.stalled} STALLED`);
      parts.push(`${wd.counts.alive} ALIVE`);
      if (typeof wd.avgPingMs === 'number') parts.push(`${wd.avgPingMs}ms`);
      refs.watchdogMeta.textContent = totalWin > 0 ? parts.join(' · ') : `Idle · ${wd.tickMs}ms tick`;
      refs.watchdogMeta.title = `Source: ${wd.source} · Stalled >= ${wd.stalledThresholdMs}ms · Unresponsive >= ${wd.unresponsiveThresholdMs}ms`;
    }

    if (refs.watchdogList) {
      if (wd.windows.length > 0) {
        refs.watchdogList.innerHTML = wd.windows
          .slice(0, 8)
          .map((win) => {
            const cls =
              win.state === 'UNRESPONSIVE'
                ? 'is-unresponsive'
                : win.state === 'STALLED'
                  ? 'is-stalled'
                  : 'is-alive';
            const pingText = typeof win.pingMs === 'number' ? `${win.pingMs}ms` : '—';
            const titleText = `${win.title} (${win.id}) · ${win.state} · ping ${pingText}${win.traced ? ' · TracerPid attached' : ''}`;
            return `<span class="kira-wd-chip ${cls}" data-window-id="${escapeHtml(win.id)}" data-wd-state="${escapeHtml(win.state)}" title="${escapeHtml(titleText)}"><span class="kira-wd-name">${escapeHtml(win.title)}</span><span class="kira-wd-badge ${cls}">${escapeHtml(win.state)}</span><span class="kira-wd-ping">${escapeHtml(pingText)}</span></span>`;
          })
          .join('');
      } else {
        const pingText = typeof wd.avgPingMs === 'number' ? `${wd.avgPingMs}ms` : '0ms';
        refs.watchdogList.innerHTML = `<span class="kira-wd-chip is-alive" data-wd-state="ALIVE" title="Compositor watchdog active (${escapeHtml(wd.source)}) · no stalled surfaces"><span class="kira-wd-name">Compositor Shell</span><span class="kira-wd-badge is-alive">ALIVE</span><span class="kira-wd-ping">${escapeHtml(pingText)}</span></span>`;
      }
    }

    if (refs.glassScaleMeta) {
      refs.glassScaleMeta.textContent = `${gp.scaleFactor.toFixed(2)}x (${gp.scale120}/120)`;
      refs.glassScaleMeta.title = `kira_scale_px rounding law · scale_120=${gp.scale120} · ${gp.integerScale ? '1:1 integer pixel snap' : 'fractional scale'}`;
    }

    if (refs.glassPolicyBadges) {
      const opaqueCls = gp.opaqueMode ? 'is-opaque' : 'is-ok';
      const opaqueLabel = gp.opaqueMode ? 'KIRA_GLASS_OPAQUE: ON' : 'KIRA_GLASS_OPAQUE: OFF';
      const kawaseCls = gp.opaqueMode ? 'is-opaque' : gp.kawasePasses > 0 ? 'is-ok' : 'is-warn';
      const kawaseLabel = gp.opaqueMode
        ? 'Dual-Kawase: Bypassed (0p)'
        : `Dual-Kawase: ${gp.kawasePasses} ${gp.kawasePasses === 1 ? 'pass' : 'passes'}`;
      const wcagCls = gp.wcagPass ? 'is-ok' : 'is-warn';
      const wcagLabel = `WCAG AA ${gp.wcagContrastRatio.toFixed(1)}:1`;
      const samplerCls = gp.sampler === 'GL_NEAREST' && gp.integerScale ? 'is-ok' : 'is-warn';
      const samplerLabel = `${gp.sampler} · ${gp.integerScale ? 'Integer 1:1' : 'Fractional'}`;
      const policyMode = gp.available ? 'Live /api/glass/policy' : 'Default policy';

      refs.glassPolicyBadges.innerHTML = [
        `<span class="kira-glass-pill ${opaqueCls}" data-glass-key="opaque" title="KIRA_GLASS_OPAQUE bypass flag (${escapeHtml(policyMode)})">${escapeHtml(opaqueLabel)}</span>`,
        `<span class="kira-glass-pill ${kawaseCls}" data-glass-key="kawase" title="Dual-Kawase blur FBO pyramid passes (${escapeHtml(policyMode)})">${escapeHtml(kawaseLabel)}</span>`,
        `<span class="kira-glass-pill ${wcagCls}" data-glass-key="wcag" title="Shader-clamped WCAG AA >= 4.5:1 foreground contrast (${escapeHtml(policyMode)})">${escapeHtml(wcagLabel)}</span>`,
        `<span class="kira-glass-pill ${samplerCls}" data-glass-key="sampler" title="HiDPI scaling filter: GL_NEAREST on integer scales vs LINEAR on fractional (${escapeHtml(policyMode)})">${escapeHtml(samplerLabel)}</span>`,
      ].join('');
    }

    if (refs.daemonStripMeta) {
      refs.daemonStripMeta.textContent = `${healthyDaemons}/6 healthy`;
    }

    if (refs.daemonHealthStrip) {
      refs.daemonHealthStrip.innerHTML = daemons
        .map((d) => {
          const cls =
            d.state === 'ok'
              ? 'is-ok'
              : d.state === 'warn'
                ? 'is-warn'
                : d.state === 'fail'
                  ? 'is-fail'
                  : 'is-standby';
          return `<div class="kira-daemon-chip ${cls}" data-daemon="${escapeHtml(d.name)}" data-state="${escapeHtml(d.state)}" title="${escapeHtml(d.title)}"><span class="kira-daemon-chip-left"><span class="kira-daemon-dot"></span><span class="kira-daemon-name">${escapeHtml(d.name)}</span></span><span class="kira-daemon-state">${escapeHtml(d.label)}</span></div>`;
        })
        .join('');
    }

    // Render Kernel Security & Kira-MTR (W26) telemetry strip using textContent only
    const kabi = securityKabi || FALLBACK_SECURITY_KABI;
    const mtr = themeMtr || FALLBACK_THEME_MTR;

    const applyW26Pill = (pillEl, labelEl, text, pillState, titleText) => {
      if (!pillEl || !labelEl) return;
      labelEl.textContent = text;
      pillEl.dataset.state = pillState;
      pillEl.classList.toggle('is-info', pillState === 'info');
      pillEl.classList.toggle('is-warn', pillState === 'warn');
      pillEl.classList.toggle('is-fail', pillState === 'fail');
      pillEl.title = titleText;
    };

    if (refs.w26StripMeta) {
      if (kabi.available && mtr.available) {
        refs.w26StripMeta.textContent = 'Live KABI + MTR';
      } else if (kabi.available) {
        refs.w26StripMeta.textContent = 'Live KABI · MTR fallback';
      } else if (mtr.available) {
        refs.w26StripMeta.textContent = 'KABI fallback · Live MTR';
      } else {
        refs.w26StripMeta.textContent = 'Fallback telemetry';
      }
    }

    const cetElfTag =
      kabi.cetElfIbt && kabi.cetElfShstk
        ? 'IBT/SHSTK'
        : kabi.cetElfIbt
          ? 'IBT'
          : kabi.cetElfShstk
            ? 'SHSTK'
            : 'NONE';
    const cetHostTag = kabi.cetShstkLocked
      ? 'host locked'
      : kabi.cetHostShstk === true
        ? 'host active'
        : kabi.cetHostShstk === false
          ? 'host no-cet'
          : 'ELF';
    const cetState = !kabi.cetElfIbt && !kabi.cetElfShstk ? 'warn' : 'ok';
    applyW26Pill(
      refs.w26CetPill,
      refs.w26CetLabel,
      `CET/SHSTK: ${cetElfTag} · ${cetHostTag}`,
      cetState,
      `Intel CET ELF (${cetElfTag}) · Host SHSTK: ${cetHostTag} (${kabi.available ? 'Live /api/security/kabi' : 'Fallback'})`
    );

    const uringState = kabi.uringGuardActive ? 'ok' : 'fail';
    const uringText = kabi.uringGuardActive
      ? `io_uring ${kabi.uringCve}: ${kabi.uringBpfInsns} insns`
      : `io_uring ${kabi.uringCve}: inactive`;
    applyW26Pill(
      refs.w26UringPill,
      refs.w26UringLabel,
      uringText,
      uringState,
      `Seccomp BPF Guard for ${kabi.uringCve} io_uring_register(fd=-1): ${kabi.uringGuardActive ? `active (${kabi.uringBpfInsns} insns)` : 'inactive'} (${kabi.available ? 'Live /api/security/kabi' : 'Fallback'})`
    );

    const mtrWcagOk = Boolean(mtr.wcagPass && mtr.wcagContrastRatio >= 4.5);
    const mtrState = mtrWcagOk ? 'info' : 'warn';
    const mtrText = `Kira-MTR v${mtr.abiVer} · ep.${mtr.epoch} · AA ${mtr.wcagContrastRatio.toFixed(1)}:1`;
    applyW26Pill(
      refs.w26MtrPill,
      refs.w26MtrLabel,
      mtrText,
      mtrState,
      `${mtr.magic} v${mtr.abiVer} (${mtr.sealed ? 'F_SEAL_WRITE' : 'unsealed'}) · Epoch ${mtr.epoch} · WCAG AA ${mtr.wcagContrastRatio.toFixed(1)}:1 (>= 4.5:1 ${mtrWcagOk ? 'PASS' : 'WARN'}) · Theme: ${mtr.themeName} (${mtr.available ? 'Live /api/theme/mtr' : 'Fallback'})`
    );

    const tpmState = kabi.tpm2Present && !kabi.tpm2Degraded ? 'ok' : 'warn';
    const tpmText = `TPM2 Anti-Rollback: ${kabi.tpm2StatusText}`;
    applyW26Pill(
      refs.w26Tpm2Pill,
      refs.w26Tpm2Label,
      tpmText,
      tpmState,
      `TPM2 NV Anti-Rollback floor: ${kabi.tpm2StatusText} (${kabi.available ? 'Live /api/security/kabi' : 'Fallback'})`
    );

    // Render W27 Core Security & Thermal telemetry strip using safe DOM (textContent only)
    const w27 = w27Status || FALLBACK_W27_STATUS;
    const applyW27Pill = (pillEl, labelEl, text, pillState, titleText) => {
      if (!pillEl || !labelEl) return;
      labelEl.textContent = text;
      pillEl.dataset.state = pillState;
      pillEl.classList.toggle('is-info', pillState === 'info');
      pillEl.classList.toggle('is-warn', pillState === 'warn');
      pillEl.classList.toggle('is-fail', pillState === 'fail');
      pillEl.title = titleText;
    };

    if (refs.w27StripMeta) {
      if (w27.available && gp.available) {
        refs.w27StripMeta.textContent = 'Live W27 + Glass';
      } else if (w27.available) {
        refs.w27StripMeta.textContent = 'Live W27 · Glass fallback';
      } else if (gp.available) {
        refs.w27StripMeta.textContent = 'W27 fallback · Live Glass';
      } else {
        refs.w27StripMeta.textContent = 'Fallback telemetry';
      }
    }

    const tgPhase = w27.trainGuard?.phase || 'IDLE';
    const tgState =
      tgPhase === 'IDLE' || tgPhase === 'COMMITTED'
        ? 'ok'
        : tgPhase === 'ROLLBACK'
          ? 'warn'
          : 'info';
    applyW27Pill(
      refs.w27TrainPill,
      refs.w27TrainLabel,
      `KiraTrainGuard: ${tgPhase}`,
      tgState,
      `${w27.trainGuard?.guard || 'KiraTrainGuard-v1'} · Phase: ${tgPhase} · Boot attempts: ${w27.trainGuard?.bootAttempts ?? 0} · ELF16K gate: ${w27.trainGuard?.elf16kGate !== false ? 'ON' : 'OFF'} (${w27.available ? 'Live /api/system/w27-status' : 'Fallback'})`
    );

    const empopSealed = Boolean(w27.empop?.sealedMemfd !== false);
    const empopPass = Boolean(w27.empop?.selftestPass !== false && w27.empop?.ok !== false);
    const empopState = empopSealed && empopPass ? 'ok' : 'warn';
    const empopLabel = empopSealed
      ? empopPass
        ? 'EMPOP-v1: sealed memfd'
        : 'EMPOP-v1: selftest warn'
      : 'EMPOP-v1: unsealed';
    applyW27Pill(
      refs.w27EmpopPill,
      refs.w27EmpopLabel,
      empopLabel,
      empopState,
      `${w27.empop?.engine || 'EMPOP-v1'} · Sealed memfd: ${empopSealed ? 'YES' : 'NO'} · Anti-rollback: ${w27.empop?.antiRollback !== false ? 'ON' : 'OFF'} · Selftest: ${empopPass ? 'PASS' : 'WARN'} (${w27.available ? 'Live /api/system/w27-status' : 'Fallback'})`
    );

    const rdvRedacted = Boolean(w27.csrdv?.redacted !== false);
    const rdvOk = Boolean(w27.csrdv?.ok !== false);
    const rdvState = rdvRedacted && rdvOk ? 'info' : 'warn';
    const rdvCountSuffix =
      typeof w27.csrdv?.redactedCount === 'number' ? ` (${w27.csrdv.redactedCount})` : '';
    applyW27Pill(
      refs.w27CsrdvPill,
      refs.w27CsrdvLabel,
      rdvRedacted ? `CS-RDV: Redacted${rdvCountSuffix}` : 'CS-RDV: Unredacted',
      rdvState,
      `Capability-Scoped Redacted Diagnostic Views (CS-RDV) · Secrets redacted: ${rdvRedacted ? 'YES' : 'NO'} (${w27.available ? 'Live /api/system/w27-status' : 'Fallback'})`
    );

    const thLevel = w27.thermal?.level || gp.thermalLevel || 'NOMINAL';
    const thBlurShed =
      typeof w27.thermal?.blurShed === 'boolean'
        ? w27.thermal.blurShed
        : Boolean(gp.thermalBlurShed);
    const thGpuIdleSleep =
      typeof w27.thermal?.gpuIdleSleep === 'boolean'
        ? w27.thermal.gpuIdleSleep
        : gp.gpuIdleSleep !== false;
    const thState =
      thLevel === 'CRITICAL'
        ? 'fail'
        : thLevel === 'SERIOUS' || thBlurShed
          ? 'warn'
          : 'ok';
    const thText = `Thermal: ${thLevel} · Blur Shed: ${thBlurShed ? 'ON' : 'OFF'} · GPU Idle Sleep: ${thGpuIdleSleep ? 'ON' : 'OFF'}`;
    applyW27Pill(
      refs.w27ThermalPill,
      refs.w27ThermalLabel,
      thText,
      thState,
      `Thermal Sustain: ${thLevel} · Blur Shed: ${thBlurShed ? 'ON' : 'OFF'} · GPU Idle Sleep: ${thGpuIdleSleep ? 'ON' : 'OFF'} (${w27.available || gp.available ? 'Live telemetry' : 'Fallback'})`
    );

    // Render Wave 28 Compositor & Core Security Telemetry card using safe DOM (textContent only)
    const w28 = w28Status || FALLBACK_W28_STATUS;
    const applyW28Tile = (tileEl, valueEl, subEl, valueText, subText, tileState, titleText) => {
      if (!tileEl || !valueEl || !subEl) return;
      valueEl.textContent = valueText;
      subEl.textContent = subText;
      tileEl.dataset.state = tileState;
      tileEl.classList.toggle('is-info', tileState === 'info');
      tileEl.classList.toggle('is-warn', tileState === 'warn');
      tileEl.classList.toggle('is-fail', tileState === 'fail');
      tileEl.title = titleText;
    };

    if (refs.w28CardMeta) {
      refs.w28CardMeta.textContent = w28.available
        ? 'Live /api/compositor/w28-status'
        : 'Fallback telemetry';
    }

    const fifo = w28.wpFifo || FALLBACK_W28_STATUS.wpFifo;
    const fifoState = fifo.ok ? 'ok' : 'warn';
    const fifoSlotText = `${fifo.ringSlots}-slot frame-pacing ring`;
    const fifoSubText = `${fifo.idleGpuWakeups} idle GPU wakeups${fifo.activeSlots > 0 ? ` · ${fifo.activeSlots}/${fifo.ringSlots} queued` : ''}`;
    applyW28Tile(
      refs.w28FifoTile,
      refs.w28FifoValue,
      refs.w28FifoSub,
      fifoSlotText,
      fifoSubText,
      fifoState,
      `${fifo.protocol}: ${fifo.ringSlots}-slot frame-pacing ring · ${fifo.activeSlots} active · ${fifo.idleGpuWakeups} idle GPU wakeups (${w28.available ? 'Live' : 'Fallback'})`
    );

    const pw = w28.pipewire || FALLBACK_W28_STATUS.pipewire;
    const pwState = !pw.ok ? 'warn' : pw.quantum <= 256 ? 'info' : 'ok';
    applyW28Tile(
      refs.w28PwTile,
      refs.w28PwValue,
      refs.w28PwSub,
      `${pw.quantum} · ${pw.irqPerSec} IRQ/s`,
      `Mode: ${pw.mode} (256/1024/2048)`,
      pwState,
      `PipeWire Quantum: ${pw.quantum} samples @ ${pw.sampleRateHz} Hz · ${pw.irqPerSec} IRQ/s · Mode: ${pw.mode} (${w28.available ? 'Live' : 'Fallback'})`
    );

    const lock = w28.sessionLock || FALLBACK_W28_STATUS.sessionLock;
    const lockState = !lock.ok ? 'fail' : lock.locked ? 'warn' : 'ok';
    applyW28Tile(
      refs.w28LockTile,
      refs.w28LockValue,
      refs.w28LockSub,
      lock.state,
      `Screencopy Gate: ${lock.screencopyGate}`,
      lockState,
      `${lock.protocol}: ${lock.state} · Screencopy Gate: ${lock.screencopyGate} · Fail-closed: ${lock.failClosed ? 'ON' : 'OFF'} (${w28.available ? 'Live' : 'Fallback'})`
    );

    const coreSec = w28.coreSecurity || FALLBACK_W28_STATUS.coreSecurity;
    if (refs.w28SecTitle) {
      refs.w28SecTitle.textContent = `RFC-W28-T1 Core Security (Check ${coreSec.checkNumber} ${coreSec.status})`;
      refs.w28SecTitle.classList.toggle('is-warn', !coreSec.ok && coreSec.status !== 'FAIL');
      refs.w28SecTitle.classList.toggle('is-fail', coreSec.status === 'FAIL');
    }
    if (refs.w28SecPills && Array.isArray(coreSec.modules)) {
      for (const mod of coreSec.modules) {
        const entry = refs.w28SecPills[mod.key];
        if (!entry) continue;
        entry.label.textContent = mod.label;
        entry.pill.dataset.state = mod.state;
        entry.pill.classList.toggle('is-info', mod.state === 'info');
        entry.pill.classList.toggle('is-warn', mod.state === 'warn');
        entry.pill.classList.toggle('is-fail', mod.state === 'fail');
        entry.pill.title = `${mod.label}: ${mod.ok ? 'PASS' : mod.state.toUpperCase()} · ${mod.detail} (${w28.available ? 'Live /api/compositor/w28-status' : 'Fallback'})`;
      }
    }

    // Render Wave 31 SCXWatch & GlassGuard Telemetry card using safe DOM (textContent only)
    const scx = schedStatus || FALLBACK_SCHED_STATUS;
    const gg = glassGuard || FALLBACK_GLASS_GUARD;
    const applyW31Tile = (tileEl, badgeEl, valueEl, subEl, badgeText, valueText, subText, tileState, titleText) => {
      if (!tileEl || !badgeEl || !valueEl || !subEl) return;
      badgeEl.textContent = badgeText;
      valueEl.textContent = valueText;
      subEl.textContent = subText;
      tileEl.dataset.state = tileState;
      tileEl.classList.toggle('is-info', tileState === 'info');
      tileEl.classList.toggle('is-warn', tileState === 'warn');
      tileEl.classList.toggle('is-fail', tileState === 'fail');
      tileEl.classList.toggle('is-muted', tileState === 'muted');
      tileEl.title = titleText;
    };

    if (refs.w31CardMeta) {
      if (scx.endpointLive && gg.available) {
        refs.w31CardMeta.textContent = 'Live SCXWatch + GlassGuard';
      } else if (scx.endpointLive) {
        refs.w31CardMeta.textContent = 'Live SCXWatch · GlassGuard fallback';
      } else if (gg.available) {
        refs.w31CardMeta.textContent = 'SCXWatch fallback · Live GlassGuard';
      } else {
        refs.w31CardMeta.textContent = 'Fallback telemetry';
      }
    }

    const scxStateStr = scx.state || 'unsupported';
    const scxOpsStr = scx.ops || 'none';
    const scxTileState =
      scxStateStr === 'enabled'
        ? 'ok'
        : scxStateStr === 'disabled'
          ? 'info'
          : 'muted';
    const scxBadgeText = scxStateStr.toUpperCase();
    const scxValueText = `State: ${scxStateStr} · ops: ${scxOpsStr}`;
    const scxLatencySuffix =
      typeof scx.durationMs === 'number' && Number.isFinite(scx.durationMs)
        ? ` · ${scx.durationMs}ms`
        : '';
    const scxSubText = scx.endpointLive
      ? `Check ${scx.check} · kira-ctl sched-status${scxLatencySuffix}`
      : `Check ${scx.check} · Fallback (${scx.rawState || 'unavailable'})`;
    applyW31Tile(
      refs.w31ScxTile,
      refs.w31ScxBadge,
      refs.w31ScxValue,
      refs.w31ScxSub,
      scxBadgeText,
      scxValueText,
      scxSubText,
      scxTileState,
      `Kira-SCXWatch (${scx.wave} Check ${scx.check}): state=${scxStateStr} · raw=${scx.rawState || 'unavailable'} · ops=${scxOpsStr} (${scx.endpointLive ? 'Live /api/sched-status' : 'Fallback'})`
    );

    const ggRatio =
      typeof gg.targetContrastRatio === 'number' && Number.isFinite(gg.targetContrastRatio)
        ? gg.targetContrastRatio.toFixed(1)
        : '4.5';
    const ggTier = gg.wcagTier === 'AAA' ? 'AAA' : 'AA';
    const ggModeLabel = (gg.mode || 'auto').toUpperCase();
    const ggPrimed = Boolean(gg.primed);
    const ggBoost = Boolean(gg.scrimBoostActive);
    const ggTileState = !ggPrimed ? 'warn' : ggBoost ? 'info' : 'ok';
    const ggBadgeText = !ggPrimed
      ? 'UNPRIMED'
      : ggBoost
        ? 'SCRIM BOOST'
        : `WCAG ${ggTier}`;
    const ggValueText = `Target: ${ggTier} ${ggRatio}:1 · ${ggModeLabel}`;
    const ggSubText = `Primed: ${ggPrimed ? 'YES' : 'NO'} · Scrim Boost: ${ggBoost ? 'ON' : 'OFF'}`;
    applyW31Tile(
      refs.w31GgTile,
      refs.w31GgBadge,
      refs.w31GgValue,
      refs.w31GgSub,
      ggBadgeText,
      ggValueText,
      ggSubText,
      ggTileState,
      `Q7 Kira-GlassGuard (${gg.wave} Check ${gg.check}): mode=${gg.mode} · WCAG ${ggTier} >= ${ggRatio}:1 · primed=${ggPrimed ? 'YES' : 'NO'} · scrim_boost=${ggBoost ? 'ON' : 'OFF'} · theme=${gg.activeTheme} (${gg.available ? 'Live /api/compositor/glass-guard' : 'Fallback'})`
    );

    const bootView = formatBootReadiness(bootInitramfs);
    const applyBootBadge = (el, labelEl, badge) => {
      if (!el || !labelEl) return;
      labelEl.textContent = badge.label;
      el.dataset.state = badge.state;
      el.classList.toggle('is-warn', badge.state === 'warn');
      el.classList.toggle('is-fail', badge.state === 'fail');
      el.classList.toggle('is-info', badge.state === 'info');
      el.title = badge.title;
    };
    if (refs.bootSummary) refs.bootSummary.textContent = bootView.summaryText;
    applyBootBadge(refs.bootDetBadge, refs.bootDetLabel, bootView.detBadge);
    applyBootBadge(refs.bootShaBadge, refs.bootShaLabel, bootView.shaBadge);
    applyBootBadge(refs.bootPackBadge, refs.bootPackLabel, bootView.packBadge);
    applyBootBadge(refs.bootIsoBadge, refs.bootIsoLabel, bootView.isoBadge);

    if (refs.bootToolchainList) {
      if (bootView.hostTools.length > 0) {
        const chipsHtml = bootView.hostTools
          .map((tool) => {
            const cls = tool.available ? 'is-avail' : 'is-missing';
            const mark = tool.available ? '✓' : '✕';
            const titleText = tool.available
              ? `${tool.name}: available${tool.path ? ` (${tool.path})` : ''} [${tool.source}]`
              : `${tool.name}: missing on host [${tool.source}]`;
            return `<span class="kira-boot-tool-chip ${cls}" data-tool="${escapeHtml(tool.name)}" data-available="${tool.available ? 'true' : 'false'}" title="${escapeHtml(titleText)}">${mark} ${escapeHtml(tool.name)}</span>`;
          })
          .join('');
        refs.bootToolchainList.innerHTML = `<span class="kira-boot-tools-label">Host Toolchain:</span>${chipsHtml}`;
      } else {
        refs.bootToolchainList.innerHTML =
          '<span class="kira-boot-tools-label">Host Toolchain:</span><span class="kira-boot-tool-chip">Awaiting live initramfs_stage &amp; iso_toolchain probe</span>';
      }
    }

    refs.icdCount.textContent = `${icdTotal} ICD${icdTotal === 1 ? '' : 's'} detected`;
    refs.icdList.innerHTML = status.icds
      .map((icd) => {
        const preferredBadge = icd.preferred
          ? '<span class="kira-sysmon-pill is-preferred">PREFERRED</span>'
          : '';
        const classBadge = icd.deviceClass
          ? `<span class="kira-sysmon-pill is-class">${escapeHtml(icd.deviceClass)}</span>`
          : '';
        const scoreLine =
          typeof icd.score === 'number'
            ? `<span class="kira-sysmon-icd-score">score ${escapeHtml(icd.score.toLocaleString())}</span>`
            : '';
        const libLine = icd.lib
          ? `<span class="kira-sysmon-icd-lib" title="${escapeHtml(icd.lib)}">${escapeHtml(icd.lib)}</span>`
          : '';

        return `
          <div class="kira-sysmon-icd-row${icd.preferred ? ' is-preferred' : ''}">
            <div class="kira-sysmon-icd-main">
              <div class="kira-sysmon-icd-top">
                <span class="kira-sysmon-icd-name">${escapeHtml(icd.name)}</span>
                ${preferredBadge}
                ${classBadge}
              </div>
              ${libLine}
            </div>
            <div class="kira-sysmon-icd-meta">
              <span class="kira-sysmon-icd-api">Vulkan ${escapeHtml(icd.apiVersion)}</span>
              ${scoreLine}
            </div>
          </div>
        `;
      })
      .join('');
  }

  function pushSample(frameMs, cpuPct) {
    frameHistory.push(clamp(frameMs, 4, 33.33));
    if (frameHistory.length > HISTORY_LEN) frameHistory.shift();

    cpuHistory.push(clamp(cpuPct, 0, 100));
    if (cpuHistory.length > HISTORY_LEN) cpuHistory.shift();
  }

  async function refreshTelemetry() {
    if (destroyed || inFlight) return;
    if (hasBeenConnected && !root.isConnected) {
      cleanup();
      return;
    }

    inFlight = true;
    refs.refreshBtn.disabled = true;
    refs.refreshBtn.classList.add('is-spinning');

    try {
      const sandboxAuditPromise =
        typeof api?.sandboxAudit === 'function'
          ? Promise.resolve(api.sandboxAudit())
          : fetchEndpointJson(api, '/api/sandbox-audit');
      const sandboxCheckPromise =
        typeof api?.sandboxCheck === 'function'
          ? Promise.resolve(api.sandboxCheck())
          : fetchEndpointJson(api, '/api/sandbox-check');
      const doctorPromise =
        typeof api?.doctor === 'function'
          ? Promise.resolve(api.doctor())
          : fetchEndpointJson(api, '/api/doctor');
      const aiHealthPromise =
        typeof api?.aiHealth === 'function'
          ? Promise.resolve(api.aiHealth())
          : fetchEndpointJson(api, '/api/ai/health');
      const pkgAuditPromise =
        typeof api?.pkgAudit === 'function'
          ? Promise.resolve(api.pkgAudit())
          : fetchEndpointJson(api, '/api/pkg-audit');
      const bootInitramfsPromise =
        typeof api?.bootInitramfs === 'function'
          ? Promise.resolve(api.bootInitramfs())
          : fetchEndpointJson(api, '/api/boot/initramfs');
      const supervisorMetricsPromise =
        typeof api?.supervisorMetrics === 'function'
          ? Promise.resolve(api.supervisorMetrics())
          : fetchEndpointJson(api, '/api/supervisor/metrics');
      const crashListPromise =
        typeof api?.crashList === 'function'
          ? Promise.resolve(api.crashList())
          : fetchEndpointJson(api, '/api/crashes');
      const wmWatchdogPromise =
        typeof api?.wmWatchdog === 'function'
          ? Promise.resolve(api.wmWatchdog())
          : fetchEndpointJson(api, '/api/wm/watchdog');
      const glassPolicyPromise = Promise.resolve()
        .then(() =>
          typeof api?.glassPolicy === 'function'
            ? api.glassPolicy()
            : fetchEndpointJson(api, '/api/glass/policy')
        )
        .catch(() => null);
      const servicesPromise =
        typeof api?.services === 'function'
          ? Promise.resolve(api.services())
          : fetchEndpointJson(api, '/api/services');
      const securityKabiPromise =
        typeof api?.securityKabi === 'function'
          ? Promise.resolve(api.securityKabi())
          : fetchEndpointJson(api, '/api/security/kabi');
      const themeMtrPromise =
        typeof api?.themeMtr === 'function'
          ? Promise.resolve(api.themeMtr())
          : fetchEndpointJson(api, '/api/theme/mtr');
      const w27StatusPromise = Promise.resolve()
        .then(() =>
          typeof api?.w27Status === 'function'
            ? api.w27Status()
            : fetchEndpointJson(api, '/api/system/w27-status')
        )
        .catch(() => null);
      const w28StatusPromise = Promise.resolve()
        .then(() =>
          typeof api?.w28Status === 'function'
            ? api.w28Status()
            : fetchEndpointJson(api, '/api/compositor/w28-status')
        )
        .catch(() => null);
      const schedStatusPromise = Promise.resolve()
        .then(() =>
          typeof api?.schedStatus === 'function'
            ? api.schedStatus()
            : fetchEndpointJson(api, '/api/sched-status')
        )
        .catch(() => null);
      const glassGuardPromise = Promise.resolve()
        .then(() =>
          typeof api?.glassGuard === 'function'
            ? api.glassGuard()
            : fetchEndpointJson(api, '/api/compositor/glass-guard')
        )
        .catch(() => null);
      const gamingReadinessPromise = Promise.resolve()
        .then(() =>
          typeof api?.gamingReadiness === 'function'
            ? api.gamingReadiness()
            : fetchEndpointJson(api, '/api/gaming/readiness')
        )
        .catch(() => null);

      const [
        statusRes,
        secRes,
        aiRes,
        aiHealthRes,
        sandboxRes,
        sandboxCheckRes,
        doctorRes,
        pkgAuditRes,
        bootInitramfsRes,
        supervisorMetricsRes,
        crashListRes,
        wmWatchdogRes,
        glassPolicyRes,
        servicesRes,
        securityKabiRes,
        themeMtrRes,
        w27StatusRes,
        w28StatusRes,
        schedStatusRes,
        glassGuardRes,
        gamingReadinessRes,
      ] = await Promise.allSettled([
        fetchEndpointJson(api, '/api/status'),
        fetchEndpointJson(api, '/api/security'),
        fetchEndpointJson(api, '/api/ai/tools'),
        aiHealthPromise,
        sandboxAuditPromise,
        sandboxCheckPromise,
        doctorPromise,
        pkgAuditPromise,
        bootInitramfsPromise,
        supervisorMetricsPromise,
        crashListPromise,
        wmWatchdogPromise,
        glassPolicyPromise,
        servicesPromise,
        securityKabiPromise,
        themeMtrPromise,
        w27StatusPromise,
        w28StatusPromise,
        schedStatusPromise,
        glassGuardPromise,
        gamingReadinessPromise,
      ]);

      const statusOk = statusRes.status === 'fulfilled' && statusRes.value;
      const secOk = secRes.status === 'fulfilled' && secRes.value;
      const aiOk = aiRes.status === 'fulfilled' && aiRes.value;
      const aiHealthRaw =
        aiHealthRes.status === 'fulfilled' && aiHealthRes.value
          ? aiHealthRes.value
          : typeof window !== 'undefined'
            ? window.__KIRA_INITIAL_DATA?.aiHealth
            : typeof globalThis !== 'undefined'
              ? globalThis.__KIRA_INITIAL_DATA?.aiHealth
              : null;
      const sandboxRaw =
        sandboxRes.status === 'fulfilled' && sandboxRes.value
          ? sandboxRes.value
          : typeof globalThis !== 'undefined'
            ? globalThis.__KIRA_INITIAL_DATA?.sandboxAudit
            : null;
      const normalizedSandbox = normalizeSandboxAudit(sandboxRaw);
      const sandboxCheckRaw =
        sandboxCheckRes.status === 'fulfilled' && sandboxCheckRes.value
          ? sandboxCheckRes.value
          : typeof window !== 'undefined'
            ? window.__KIRA_INITIAL_DATA?.sandboxCheck
            : typeof globalThis !== 'undefined'
              ? globalThis.__KIRA_INITIAL_DATA?.sandboxCheck
              : null;
      const normalizedSandboxCheck = normalizeSandboxCheck(sandboxCheckRaw);
      const doctorRaw =
        doctorRes.status === 'fulfilled' && doctorRes.value
          ? doctorRes.value
          : typeof window !== 'undefined'
            ? window.__KIRA_INITIAL_DATA?.doctor
            : typeof globalThis !== 'undefined'
              ? globalThis.__KIRA_INITIAL_DATA?.doctor
              : null;
      const normalizedDoctor = normalizeDoctor(doctorRaw);
      const pkgAuditRaw =
        pkgAuditRes.status === 'fulfilled' && pkgAuditRes.value
          ? pkgAuditRes.value
          : typeof window !== 'undefined'
            ? window.__KIRA_INITIAL_DATA?.pkgAudit
            : typeof globalThis !== 'undefined'
              ? globalThis.__KIRA_INITIAL_DATA?.pkgAudit
              : null;
      const normalizedPkgAudit = normalizePkgAudit(pkgAuditRaw);
      const bootInitramfsRaw =
        bootInitramfsRes.status === 'fulfilled' && bootInitramfsRes.value
          ? bootInitramfsRes.value
          : typeof window !== 'undefined'
            ? window.__KIRA_INITIAL_DATA?.bootInitramfs
            : typeof globalThis !== 'undefined'
              ? globalThis.__KIRA_INITIAL_DATA?.bootInitramfs
              : null;
      const normalizedBootInitramfs = normalizeBootInitramfs(bootInitramfsRaw);
      const supervisorMetricsRaw =
        supervisorMetricsRes.status === 'fulfilled' && supervisorMetricsRes.value
          ? supervisorMetricsRes.value
          : typeof window !== 'undefined'
            ? window.__KIRA_INITIAL_DATA?.supervisorMetrics
            : typeof globalThis !== 'undefined'
              ? globalThis.__KIRA_INITIAL_DATA?.supervisorMetrics
              : null;
      const normalizedSupervisorMetrics = normalizeSupervisorMetrics(supervisorMetricsRaw);
      const crashListRaw =
        crashListRes.status === 'fulfilled' && crashListRes.value
          ? crashListRes.value
          : typeof window !== 'undefined'
            ? window.__KIRA_INITIAL_DATA?.crashList
            : typeof globalThis !== 'undefined'
              ? globalThis.__KIRA_INITIAL_DATA?.crashList
              : null;
      const normalizedCrashList = normalizeCrashList(crashListRaw);

      if (statusOk) {
        state.status = normalizeStatus(statusRes.value);
      }
      if (secOk) {
        state.security = normalizeSecurity(secRes.value, state.status);
      } else if (statusOk) {
        state.security = normalizeSecurity({}, state.status);
      }
      if (aiOk) {
        state.aiToolsRaw = aiRes.value;
      }
      if (aiHealthRaw) {
        state.aiHealthRaw = aiHealthRaw;
      }
      if (aiOk || aiHealthRaw) {
        state.ai = normalizeAiStatus(state.aiToolsRaw, state.aiHealthRaw);
      }
      if (normalizedSandbox.available) {
        state.sandboxAudit = normalizedSandbox;
      }
      if (normalizedSandboxCheck.available) {
        state.sandboxCheck = normalizedSandboxCheck;
      }
      if (normalizedDoctor.available) {
        state.doctor = normalizedDoctor;
      }
      if (normalizedPkgAudit.available) {
        state.pkgAudit = normalizedPkgAudit;
      }
      if (normalizedBootInitramfs.available) {
        state.bootInitramfs = normalizedBootInitramfs;
      }
      if (normalizedSupervisorMetrics.available) {
        state.supervisorMetrics = normalizedSupervisorMetrics;
      }
      if (normalizedCrashList.available) {
        state.crashList = normalizedCrashList;
      }

      const liveWmSnapshot = readWmWatchdogSnapshot(wm);
      const apiWatchdogRaw =
        wmWatchdogRes.status === 'fulfilled' && wmWatchdogRes.value
          ? wmWatchdogRes.value
          : typeof window !== 'undefined'
            ? window.__KIRA_INITIAL_DATA?.wmWatchdog
            : typeof globalThis !== 'undefined'
              ? globalThis.__KIRA_INITIAL_DATA?.wmWatchdog
              : null;
      const normalizedWatchdog = normalizeWatchdogSnapshot(liveWmSnapshot, apiWatchdogRaw);
      if (normalizedWatchdog.available) {
        state.watchdog = normalizedWatchdog;
      }

      const glassPolicyRaw =
        glassPolicyRes.status === 'fulfilled' && glassPolicyRes.value
          ? glassPolicyRes.value
          : typeof window !== 'undefined'
            ? window.__KIRA_INITIAL_DATA?.glassPolicy
            : typeof globalThis !== 'undefined'
              ? globalThis.__KIRA_INITIAL_DATA?.glassPolicy
              : null;
      const normalizedGlassPolicy = normalizeGlassPolicy(glassPolicyRaw);
      if (normalizedGlassPolicy.available) {
        state.glassPolicy = normalizedGlassPolicy;
      }

      if (servicesRes.status === 'fulfilled' && servicesRes.value) {
        state.servicesRaw = servicesRes.value;
      }

      const securityKabiRaw =
        securityKabiRes.status === 'fulfilled' && securityKabiRes.value
          ? securityKabiRes.value
          : typeof window !== 'undefined'
            ? window.__KIRA_INITIAL_DATA?.securityKabi
            : typeof globalThis !== 'undefined'
              ? globalThis.__KIRA_INITIAL_DATA?.securityKabi
              : null;
      const normalizedSecurityKabi = normalizeSecurityKabi(securityKabiRaw);
      if (normalizedSecurityKabi.available) {
        state.securityKabi = normalizedSecurityKabi;
      }

      const themeMtrRaw =
        themeMtrRes.status === 'fulfilled' && themeMtrRes.value
          ? themeMtrRes.value
          : typeof window !== 'undefined'
            ? window.__KIRA_INITIAL_DATA?.themeMtr
            : typeof globalThis !== 'undefined'
              ? globalThis.__KIRA_INITIAL_DATA?.themeMtr
              : null;
      const normalizedThemeMtr = normalizeThemeMtr(themeMtrRaw);
      if (normalizedThemeMtr.available) {
        state.themeMtr = normalizedThemeMtr;
      }

      const w27StatusRaw =
        w27StatusRes.status === 'fulfilled' && w27StatusRes.value
          ? w27StatusRes.value
          : typeof window !== 'undefined'
            ? window.__KIRA_INITIAL_DATA?.w27Status
            : typeof globalThis !== 'undefined'
              ? globalThis.__KIRA_INITIAL_DATA?.w27Status
              : null;
      const normalizedW27Status = normalizeW27Status(w27StatusRaw, state.glassPolicy);
      state.w27Status = normalizedW27Status;

      const w28StatusRaw =
        w28StatusRes.status === 'fulfilled' && w28StatusRes.value
          ? w28StatusRes.value
          : typeof window !== 'undefined'
            ? window.__KIRA_INITIAL_DATA?.w28Status
            : typeof globalThis !== 'undefined'
              ? globalThis.__KIRA_INITIAL_DATA?.w28Status
              : null;
      const normalizedW28Status = normalizeW28Status(w28StatusRaw);
      state.w28Status = normalizedW28Status;

      const schedStatusRaw =
        schedStatusRes.status === 'fulfilled' && schedStatusRes.value
          ? schedStatusRes.value
          : typeof window !== 'undefined'
            ? window.__KIRA_INITIAL_DATA?.schedStatus
            : typeof globalThis !== 'undefined'
              ? globalThis.__KIRA_INITIAL_DATA?.schedStatus
              : null;
      const normalizedSchedStatus = normalizeSchedStatus(schedStatusRaw);
      state.schedStatus = normalizedSchedStatus;

      const glassGuardRaw =
        glassGuardRes.status === 'fulfilled' && glassGuardRes.value
          ? glassGuardRes.value
          : typeof window !== 'undefined'
            ? window.__KIRA_INITIAL_DATA?.glassGuard
            : typeof globalThis !== 'undefined'
              ? globalThis.__KIRA_INITIAL_DATA?.glassGuard
              : null;
      const normalizedGlassGuard = normalizeGlassGuard(glassGuardRaw);
      state.glassGuard = normalizedGlassGuard;

      if (gamingReadinessRes.status === 'fulfilled' && gamingReadinessRes.value) {
        state.gamingReadiness = gamingReadinessRes.value;
      }

      state.live = Boolean(
        statusOk ||
          secOk ||
          normalizedSandbox.available ||
          normalizedSandboxCheck.available ||
          normalizedDoctor.available ||
          normalizedPkgAudit.available ||
          normalizedBootInitramfs.available ||
          normalizedSupervisorMetrics.available ||
          normalizedSecurityKabi.available ||
          normalizedThemeMtr.available ||
          normalizedW27Status.available ||
          normalizedW28Status.available ||
          normalizedSchedStatus.endpointLive ||
          normalizedGlassGuard.available ||
          state.ai.liveToolCount !== null
      );
      state.lastUpdated = new Date();

      const nextFrameMs =
        typeof state.status.frameTimeMs === 'number'
          ? state.status.frameTimeMs
          : latestMeasuredFrameMs;

      const prevCpu = cpuHistory[cpuHistory.length - 1];
      const nextCpuPct =
        typeof state.status.cpuLoadPct === 'number'
          ? state.status.cpuLoadPct
          : clamp(prevCpu + (Math.random() - 0.48) * 3.5, 4, 48);

      pushSample(nextFrameMs, nextCpuPct);
      render();
    } finally {
      inFlight = false;
      if (!destroyed) {
        refs.refreshBtn.disabled = false;
        refs.refreshBtn.classList.remove('is-spinning');
      }
    }
  }

  function sampleFrameClock(ts) {
    if (destroyed) return;
    if (root.isConnected) {
      hasBeenConnected = true;
    } else if (hasBeenConnected) {
      cleanup();
      return;
    }
    if (lastRafTs > 0) {
      const dt = ts - lastRafTs;
      if (dt > 2 && dt < 100) {
        latestMeasuredFrameMs = latestMeasuredFrameMs * 0.85 + dt * 0.15;
      }
    }
    lastRafTs = ts;
    rafId = globalThis.requestAnimationFrame(sampleFrameClock);
  }

  function cleanup() {
    if (destroyed) return;
    destroyed = true;
    if (pollTimer !== null) {
      clearInterval(pollTimer);
      pollTimer = null;
    }
    if (rafId && typeof globalThis.cancelAnimationFrame === 'function') {
      globalThis.cancelAnimationFrame(rafId);
      rafId = 0;
    }
  }

  refs.refreshBtn.addEventListener('click', () => {
    refreshTelemetry();
  });

  if (api && typeof api.onClose === 'function') {
    api.onClose(cleanup);
  }

  root.refresh = refreshTelemetry;
  root.destroy = cleanup;
  root.unmount = cleanup;

  if (hostContainer) {
    hostContainer.innerHTML = '';
    hostContainer.appendChild(root);
  }

  render();
  refreshTelemetry();
  pollTimer = setInterval(refreshTelemetry, POLL_INTERVAL_MS);

  if (typeof globalThis.requestAnimationFrame === 'function') {
    rafId = globalThis.requestAnimationFrame(sampleFrameClock);
  }

  return root;
}

export const createSysmonApp = createSysMonApp;
export default createSysMonApp;
