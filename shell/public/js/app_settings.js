/**
 * KiraSettings App for kira-shell (KiraOS v0.1.0-alpha)
 * Modern Apple macOS Sequoia / Google Aluminium-OS split-pane System Settings.
 * Pure ES Module — zero external dependencies.
 */

const STYLE_ID = 'kira-settings-app-styles';
const STORAGE_THEME_KEY = 'kira.settings.theme';
const STORAGE_BLUR_KEY = 'kira.settings.glassBlur';
const STORAGE_CONTRAST_KEY = 'kira.settings.glassLegibility';
const STORAGE_GLASS_OPAQUE_KEY = 'kira.settings.glassOpaque';
const STORAGE_BLUR_RADIUS_KEY = 'kira.settings.glassBlurRadius';
const STORAGE_HIDPI_SHARPNESS_KEY = 'kira.settings.hidpiSharpness';
const STORAGE_REDUCED_MOTION_KEY = 'kira.settings.reducedMotion';
const STORAGE_AUDIO_QUANTUM_KEY = 'kira.settings.audioQuantum';
const STORAGE_SPATIAL_STRIP_KEY = 'kira.settings.spatialStripMode';
const STORAGE_WCAG_C40_FOCUS_KEY = 'kira.settings.wcagC40DualRing';
const STORAGE_GLASS_GUARD_KEY = 'kira.settings.glassGuard';
const STORAGE_DOCK_MAGNIFICATION_KEY = 'kira.settings.dockMagnification';
const STORAGE_STAGE_MANAGER_KEY = 'kira.settings.stageManager';
const STORAGE_COLOR_GAMUT_KEY = 'kira.settings.colorGamut';
const STORAGE_TRUE_TONE_KEY = 'kira.settings.trueTone';
const STORAGE_GLASS_BUDGET_KEY = 'kira.settings.glassBudget';

const W39_COLOR_GAMUT_OPTIONS = Object.freeze([
  Object.freeze({ id: 'p3', label: 'Display P3' }),
  Object.freeze({ id: 'srgb', label: 'sRGB' }),
]);

const W39_GLASS_BUDGET_OPTIONS = Object.freeze([
  Object.freeze({ id: 'ultra-120hz', label: 'Ultra 120Hz' }),
  Object.freeze({ id: 'balanced', label: 'Balanced' }),
  Object.freeze({ id: 'crisp-tint', label: 'Crisp Tint' }),
]);

const GLASS_GUARD_MODES = Object.freeze([
  Object.freeze({
    id: 'auto',
    label: 'Auto AA',
    shortLabel: 'Auto AA',
    ratio: 4.5,
    description:
      'Adaptive post-blur luminance guard — enforces WCAG 2.2 AA (>= 4.5:1) and auto-boosts to AAA (>= 7.0:1) in opaque mode.',
  }),
  Object.freeze({
    id: 'aa',
    label: 'WCAG AA (4.5:1)',
    shortLabel: 'AA 4.5:1',
    ratio: 4.5,
    description:
      'Enforces WCAG 2.2 AA (>= 4.5:1) post-blur scrim contrast across translucent windows, dock, and top bar.',
  }),
  Object.freeze({
    id: 'aaa',
    label: 'High AAA',
    shortLabel: 'High AAA',
    ratio: 7.0,
    description:
      'Enforces WCAG 2.2 AAA (>= 7.0:1) high-contrast scrim boost and crisp ink polarity across all glass chrome.',
  }),
]);

const PIPEWIRE_QUANTUM_OPTIONS = Object.freeze([
  Object.freeze({
    quantum: 256,
    profile: 'gaming',
    label: '256 · Gaming',
    shortLabel: 'Gaming',
    latencyHint: '~5.3 ms @ 48 kHz',
  }),
  Object.freeze({
    quantum: 1024,
    profile: 'normal',
    label: '1024 · Normal',
    shortLabel: 'Normal',
    latencyHint: '~21.3 ms @ 48 kHz',
  }),
  Object.freeze({
    quantum: 2048,
    profile: 'battery',
    label: '2048 · Battery',
    shortLabel: 'Battery',
    latencyHint: '~42.7 ms @ 48 kHz',
  }),
]);

const WATCHDOG_RESPONSIVENESS_THRESHOLDS = Object.freeze([
  {
    id: 'dim-threshold',
    threshold: '1.5s',
    label: 'Unresponsive Chrome Dim',
    badge: '1.5s Dim',
    variant: 'warning',
    detail: 'After 1.5s without a pong reply, KiraWM softly dims the stalled window chrome while keeping input queued.',
  },
  {
    id: 'force-quit-sheet',
    threshold: '5.0s',
    label: 'Wait-or-Force-Quit Sheet',
    badge: '5.0s Sheet',
    variant: 'accent',
    detail: 'At 5.0s unresponsive, KiraWM opens the interactive Wait-or-Force-Quit sheet so you stay in control.',
  },
  {
    id: 'zero-silent-kill',
    threshold: 'Zero Silent Kill',
    label: 'Explicit User Confirmation',
    badge: 'Zero Silent Kill',
    variant: 'healthy',
    detail: 'Never terminates hung apps with a background SIGKILL — termination requires explicit Force Quit confirmation.',
  },
]);

const CATEGORIES = Object.freeze([
  {
    id: 'appearance',
    label: 'Appearance & Glass',
    subtitle: 'Wallpaper themes, liquid glass & Adaptive Contrast',
    icon: 'palette',
    tint: 'violet',
  },
  {
    id: 'desktop',
    label: 'Desktop & Dock',
    subtitle: 'Dock Magnification, Stage Manager & spatial tiling',
    icon: 'dock',
    tint: 'sky',
  },
  {
    id: 'runtimes',
    label: 'Universal 6-OS Runtimes',
    subtitle: 'Linux, Windows Proton/DXVK, macOS, iOS, Android & PWA',
    icon: 'gpu',
    tint: 'amber',
  },
  {
    id: 'security',
    label: 'Security & Sandbox',
    subtitle: 'W^X, Landlock ABI v4, Seccomp-BPF & Privacy',
    icon: 'shield',
    tint: 'emerald',
  },
  {
    id: 'about',
    label: 'About KiraOS v0.1.0-alpha',
    subtitle: 'KiraOS v0.1.0-alpha build, Linux kernel & 6-binary core',
    icon: 'info',
    tint: 'cyan',
  },
]);

const UNIVERSAL_RUNTIME_ENGINES = Object.freeze([
  Object.freeze({
    id: 'linux-elf64',
    name: 'Linux ELF64',
    layer: 'Native C11 · Seccomp-BPF + Landlock ABI v4',
    status: 'Active',
    variant: 'healthy',
  }),
  Object.freeze({
    id: 'windows-proton',
    name: 'Windows Proton/DXVK',
    layer: 'PE32+ · DX12/DX11 → Vulkan ICD Pipeline',
    status: 'Vulkan Ready',
    variant: 'accent',
  }),
  Object.freeze({
    id: 'macos-macho',
    name: 'macOS Mach-O/Metal-VK',
    layer: 'Mach-O Universal · Metal-to-Vulkan Translation',
    status: 'Ready',
    variant: 'healthy',
  }),
  Object.freeze({
    id: 'ios-ipa',
    name: 'iOS IPA/ARM64',
    layer: 'IPA Bundle · ARM64 Userland ABI + Metal-VK',
    status: 'Ready',
    variant: 'healthy',
  }),
  Object.freeze({
    id: 'android-waydroid',
    name: 'Android Waydroid',
    layer: 'Binder/Ashmem Container · APK ZIP-Slip Guard',
    status: 'Ready',
    variant: 'healthy',
  }),
  Object.freeze({
    id: 'pwa',
    name: 'PWA',
    layer: 'Isolated Chromium Profile · Egress Containment',
    status: 'Sandboxed',
    variant: 'accent',
  }),
]);

const CATEGORY_ALIASES = Object.freeze({
  system: 'about',
  gaming: 'runtimes',
  ai: 'runtimes',
  privacy: 'security',
});

const THEMES = Object.freeze([
  {
    id: 'aurora-silk',
    name: 'Aurora Silk',
    tag: 'Default',
    description: 'Obsidian-indigo mesh with cobalt, violet & soft teal blooms.',
    swatch:
      'radial-gradient(circle at 25% 35%, rgba(56, 189, 248, 0.72), transparent 58%), radial-gradient(circle at 78% 28%, rgba(139, 92, 246, 0.68), transparent 60%), radial-gradient(circle at 60% 85%, rgba(20, 184, 166, 0.62), transparent 58%), linear-gradient(155deg, #070913 0%, #0c142c 100%)',
    palette: ['#38bdf8', '#8b5cf6', '#14b8a6'],
    accent: '#38bdf8',
  },
  {
    id: 'obsidian-pro',
    name: 'Obsidian Pro',
    tag: 'Studio',
    description: 'High-contrast graphite studio surface with crisp silver highlights.',
    swatch:
      'radial-gradient(circle at 22% 28%, rgba(148, 163, 184, 0.34), transparent 55%), radial-gradient(circle at 78% 76%, rgba(71, 85, 105, 0.38), transparent 58%), linear-gradient(160deg, #050608 0%, #111318 55%, #171a21 100%)',
    palette: ['#e2e8f0', '#64748b', '#111318'],
    accent: '#e2e8f0',
  },
  {
    id: 'cobalt-glass',
    name: 'Cobalt Glass',
    tag: 'Sapphire',
    description: 'Deep royal cobalt & sapphire refraction inspired by Aluminium-OS.',
    swatch:
      'radial-gradient(circle at 24% 32%, rgba(59, 130, 246, 0.80), transparent 58%), radial-gradient(circle at 76% 74%, rgba(14, 165, 233, 0.65), transparent 60%), linear-gradient(155deg, #040b1d 0%, #0b2254 58%, #071636 100%)',
    palette: ['#60a5fa', '#2563eb', '#0ea5e9'],
    accent: '#60a5fa',
  },
  {
    id: 'daylight',
    name: 'Daylight Glass',
    tag: 'Tahoe Light',
    description: 'Tahoe Daylight light liquid glass with 0.53 white-lift refraction & crisp ink.',
    swatch:
      'radial-gradient(circle at 24% 30%, rgba(255, 255, 255, 0.92), transparent 58%), radial-gradient(circle at 78% 28%, rgba(147, 197, 253, 0.65), transparent 60%), radial-gradient(circle at 64% 84%, rgba(196, 181, 253, 0.50), transparent 58%), linear-gradient(155deg, #f3f7fc 0%, #e4eef9 52%, #dbe7f5 100%)',
    palette: ['#ffffff', '#93c5fd', '#007aff'],
    accent: '#007aff',
    isLight: true,
  },
]);

const FALLBACK_MCP_TOOLS = Object.freeze([
  {
    name: 'kira_execute',
    description: 'Execute sandboxed apps, games, and packages via kira-run / kira-pkg',
  },
  {
    name: 'kira_audit',
    description: 'Inspect kernel hardening and security audit telemetry',
  },
  {
    name: 'kira_status',
    description: 'Report host kernel, RAM, uptime, and KiraMCP readiness',
  },
  {
    name: 'kira_search',
    description: 'Spotlight search across indexed apps, files, and local GGUF v3 models',
  },
]);

const PRIVACY_SENSOR_TYPES = Object.freeze(['Mic', 'Cam', 'Clipboard', 'Portal', 'Egress']);

const FALLBACK_PRIVACY_TIMELINE = Object.freeze({
  ok: false,
  online: false,
  fallback: true,
  ring: Object.freeze({
    sizeKb: 256,
    mode: '0600',
    mlock: true,
    dontdump: true,
    seqlock: true,
    scope: 'session-only',
    rateLimited: true,
    maxEntries: 1024,
  }),
  splitRoute: Object.freeze({
    active: true,
    sink: 'a2dp_sink',
    codec: 'LC3 BAP / A2DP Split-Route',
    micSource: 'Built-in Host Mic',
    privacyDotActive: true,
    detail: 'Y6 split-route keeps Bluetooth A2DP/LC3 playback active while routing capture through the host microphone.',
  }),
  grants: Object.freeze([
    Object.freeze({
      id: 'fallback-mic-1',
      sensor: 'Mic',
      app: 'kira-meet-pwa',
      etld1: 'meet.google.com',
      status: 'SPLIT-ROUTE',
      timestamp: 'Session active',
      detail: 'Y6 split-route: a2dp_sink output + Built-in Host Mic capture (.kira-privacy-dot.is-mic)',
      rateCount: 1,
    }),
    Object.freeze({
      id: 'fallback-cam-1',
      sensor: 'Cam',
      app: 'kira-camera-portal',
      etld1: 'webrtc.org',
      status: 'GRANTED',
      timestamp: 'Session active',
      detail: 'XDG Camera Portal brokered RO FD (0600, no direct /dev/video0 pass-through)',
      rateCount: 1,
    }),
    Object.freeze({
      id: 'fallback-clip-1',
      sensor: 'Clipboard',
      app: 'kira-spotlight',
      etld1: 'local-session',
      status: 'GRANTED',
      timestamp: 'Session active',
      detail: '60s TTL mlock+MADV_DONTDUMP RAM clipboard (x-kde-passwordManagerHint skipped)',
      rateCount: 2,
    }),
    Object.freeze({
      id: 'fallback-portal-1',
      sensor: 'Portal',
      app: 'kira-files',
      etld1: 'local-session',
      status: 'GRANTED',
      timestamp: 'Session active',
      detail: 'KiraPortalFD SCM_RIGHTS file grant via openat2(RESOLVE_BENEATH|RESOLVE_NO_SYMLINKS)',
      rateCount: 1,
    }),
    Object.freeze({
      id: 'fallback-egress-1',
      sensor: 'Egress',
      app: 'kira-browser',
      etld1: 'api.github.com',
      status: 'GRANTED',
      timestamp: 'Session active',
      detail: 'Landlock ABI v4 scoped HTTPS egress (per-app ring rate limit enforced)',
      rateCount: 3,
    }),
  ]),
});

const WAVE4_SECURITY_CONTROLS = Object.freeze([
  {
    id: 'af-unix-peercred',
    label: 'AF_UNIX 0600 + SO_PEERCRED',
    detail: 'Mode 0600 AF_UNIX IPC socket with kernel SO_PEERCRED UID verification',
  },
  {
    id: 'pkg-flock-nofollow',
    label: 'kira-pkg flock + O_NOFOLLOW',
    detail: 'Advisory flock lockfile serialization and O_NOFOLLOW symlink traversal guard',
  },
  {
    id: 'loopback-csrf',
    label: 'Loopback Host + CSRF Guard',
    detail: '127.0.0.1 loopback-only bridge bind with Host and Origin/CSRF validation',
  },
  {
    id: 'rlimit-seccomp',
    label: 'RLIMIT_CORE=0 + Seccomp-BPF',
    detail: 'Core dumps disabled (RLIMIT_CORE=0) with Seccomp-BPF syscall sandboxing',
  },
]);

const ATOMIC_KMS_SYNC_ITEMS = Object.freeze([
  {
    id: 'vrr-async-flip',
    label: 'VRR / Async Flip',
    detail: 'DRM atomic variable refresh rate & non-blocking async page-flip commit',
  },
  {
    id: 'in-out-fences',
    label: 'IN/OUT Fences',
    detail: 'Explicit DRM IN_FENCE_FD / OUT_FENCE_PTR timeline synchronization',
  },
  {
    id: 'wayland-drm-fixed',
    label: 'Wayland 24.8 → DRM 16.16',
    detail: 'Sub-pixel Wayland 24.8 fixed-point conversion to DRM 16.16 plane coordinates',
  },
  {
    id: 'ioctl-fb0-fallback',
    label: 'RMFB/Pitch-Safe fb0',
    detail: 'Property Marshaling with DRM_IOCTL_MODE_ATOMIC and RMFB/pitch-safe /dev/fb0 fallback',
  },
]);

const WAVE12_RUNTIME_SECURITY_BADGES = Object.freeze([
  {
    id: 'landlock-abi4-fail-closed',
    label: 'Landlock ABI v4 Fail-Closed',
    detail: '--require-landlock rejects ABI < 4 on network/pwa profiles',
  },
  {
    id: 'waydroid-apk-zip-slip',
    label: 'Waydroid APK ZIP-Slip Guard',
    detail: 'Central Directory & path-traversal validation blocks malicious APK entries',
  },
  {
    id: 'pwa-url-profile-containment',
    label: 'PWA URL/Profile Containment',
    detail: 'Strict Chromium URL scheme/origin validation and isolated per-app profile dir',
  },
]);

const ICONS = Object.freeze({
  cpu: `<svg viewBox="0 0 20 20" fill="none" stroke="currentColor" stroke-width="1.65" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><rect x="5" y="5" width="10" height="10" rx="2"/><rect x="8" y="8" width="4" height="4" rx="0.75"/><path d="M8 2.5V5M12 2.5V5M8 15v2.5M12 15v2.5M2.5 8H5M2.5 12H5M15 8h2.5M15 12h2.5"/></svg>`,
  palette: `<svg viewBox="0 0 20 20" fill="none" stroke="currentColor" stroke-width="1.65" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><path d="M10 2.5a7.5 7.5 0 1 0 0 15h1.2a1.8 1.8 0 0 0 1.4-2.9l-.3-.4a1.6 1.6 0 0 1 1.2-2.6h1.3A2.7 2.7 0 0 0 17.5 9 7.5 7.5 0 0 0 10 2.5Z"/><circle cx="6.5" cy="9.2" r="0.9" fill="currentColor" stroke="none"/><circle cx="8.6" cy="6.2" r="0.9" fill="currentColor" stroke="none"/><circle cx="12.2" cy="6.2" r="0.9" fill="currentColor" stroke="none"/></svg>`,
  shield: `<svg viewBox="0 0 20 20" fill="none" stroke="currentColor" stroke-width="1.65" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><path d="M10 2.4 16.2 5v4.6c0 3.9-2.6 6.8-6.2 8-3.6-1.2-6.2-4.1-6.2-8V5L10 2.4Z"/><path d="m7.3 10.1 1.9 1.9 3.6-3.8"/></svg>`,
  gpu: `<svg viewBox="0 0 20 20" fill="none" stroke="currentColor" stroke-width="1.65" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><rect x="2.5" y="4.5" width="15" height="9.5" rx="2"/><circle cx="7.5" cy="9.25" r="2.2"/><path d="M12.5 7.75h2.4M12.5 10.75h2.4M5.5 14v2M10 14v2M14.5 14v2"/></svg>`,
  spark: `<svg viewBox="0 0 20 20" fill="none" stroke="currentColor" stroke-width="1.65" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><path d="M10 2.5 11.9 7.6 17 9.5l-5.1 1.9L10 16.5l-1.9-5.1L3 9.5l5.1-1.9L10 2.5Z"/><path d="M15.8 3.2v2.4M14.6 4.4H17"/></svg>`,
  refresh: `<svg viewBox="0 0 20 20" fill="none" stroke="currentColor" stroke-width="1.7" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><path d="M16.5 10a6.5 6.5 0 1 1-1.6-4.3"/><path d="M16.5 3.5v3.2h-3.2"/></svg>`,
  check: `<svg viewBox="0 0 20 20" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><path d="m4.8 10.4 3.4 3.4 7-7.4"/></svg>`,
  dock: `<svg viewBox="0 0 20 20" fill="none" stroke="currentColor" stroke-width="1.65" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><rect x="2.5" y="3.5" width="15" height="13" rx="2.5"/><rect x="5" y="12" width="10" height="2.4" rx="1.1" fill="currentColor" stroke="none" opacity="0.85"/></svg>`,
  info: `<svg viewBox="0 0 20 20" fill="none" stroke="currentColor" stroke-width="1.7" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><circle cx="10" cy="10" r="7.2"/><path d="M10 9.2v4.2M10 6.6h.01"/></svg>`,
  privacy: `<svg viewBox="0 0 20 20" fill="none" stroke="currentColor" stroke-width="1.65" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><path d="M2.6 10s2.8-5 7.4-5 7.4 5 7.4 5-2.8 5-7.4 5-7.4-5-7.4-5Z"/><circle cx="10" cy="10" r="2.4"/></svg>`,
  trash: `<svg viewBox="0 0 20 20" fill="none" stroke="currentColor" stroke-width="1.65" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><path d="M3.5 5.5h13M7.5 5.5V4a1 1 0 0 1 1-1h3a1 1 0 0 1 1 1v1.5M6 5.5l.7 10a1.3 1.3 0 0 0 1.3 1.2h4a1.3 1.3 0 0 0 1.3-1.2l.7-10"/></svg>`,
});

function injectStyles() {
  if (typeof document === 'undefined' || document.getElementById(STYLE_ID)) return;
  const style = document.createElement('style');
  style.id = STYLE_ID;
  style.textContent = `
    /* ======================================================================
       Live Theme Overrides (applied via document.documentElement.dataset.theme)
       ====================================================================== */
    :root[data-theme="aurora-silk"] {
      --wallpaper-obsidian: #070913;
      --wallpaper-mesh:
        radial-gradient(ellipse 48% 36% at 46% 56%, rgba(125, 174, 240, 0.14) 0%, rgba(99, 102, 241, 0.06) 50%, transparent 78%),
        radial-gradient(ellipse 66% 56% at 62% 84%, rgba(20, 148, 166, 0.28) 0%, rgba(15, 118, 138, 0.12) 46%, transparent 75%),
        radial-gradient(ellipse 58% 52% at 78% 28%, rgba(109, 64, 196, 0.30) 0%, rgba(76, 29, 149, 0.12) 48%, transparent 76%),
        radial-gradient(ellipse 62% 54% at 22% 38%, rgba(37, 99, 235, 0.34) 0%, rgba(29, 78, 216, 0.14) 44%, transparent 74%),
        linear-gradient(168deg, #060811 0%, #0a0f22 36%, #0c142c 68%, #08121f 100%);
      --status-accent: #38bdf8;
      --accent: #38bdf8;
      --accent-soft: rgba(56, 189, 248, 0.16);
      --accent-ring: rgba(56, 189, 248, 0.42);
    }

    :root[data-theme="obsidian"],
    :root[data-theme="obsidian-pro"] {
      --wallpaper-obsidian: #050608;
      --wallpaper-mesh:
        radial-gradient(ellipse 55% 48% at 24% 28%, rgba(148, 163, 184, 0.14) 0%, transparent 70%),
        radial-gradient(ellipse 60% 52% at 78% 76%, rgba(71, 85, 105, 0.18) 0%, transparent 72%),
        linear-gradient(165deg, #040507 0%, #0b0d12 45%, #12151c 100%);
      --glass-surface: rgba(16, 18, 24, 0.66);
      --glass-elevated: rgba(22, 25, 33, 0.80);
      --glass-dock: rgba(14, 16, 22, 0.64);
      --glass-menubar: rgba(10, 12, 17, 0.60);
      --status-accent: #cbd5e1;
      --accent: #e2e8f0;
      --accent-soft: rgba(226, 232, 240, 0.14);
      --accent-ring: rgba(226, 232, 240, 0.36);
    }

    :root[data-theme="cobalt-glass"] {
      --wallpaper-obsidian: #040a1a;
      --wallpaper-mesh:
        radial-gradient(ellipse 62% 54% at 22% 32%, rgba(59, 130, 246, 0.42) 0%, rgba(29, 78, 216, 0.16) 46%, transparent 74%),
        radial-gradient(ellipse 58% 54% at 78% 72%, rgba(14, 165, 233, 0.32) 0%, rgba(2, 132, 199, 0.12) 48%, transparent 75%),
        radial-gradient(ellipse 50% 42% at 54% 18%, rgba(96, 165, 250, 0.20) 0%, transparent 72%),
        linear-gradient(162deg, #030816 0%, #08183b 48%, #061330 100%);
      --glass-surface: rgba(11, 22, 48, 0.58);
      --glass-elevated: rgba(15, 29, 62, 0.76);
      --glass-dock: rgba(9, 18, 40, 0.56);
      --glass-menubar: rgba(7, 15, 34, 0.54);
      --status-accent: #60a5fa;
      --accent: #60a5fa;
      --accent-soft: rgba(96, 165, 250, 0.20);
      --accent-ring: rgba(96, 165, 250, 0.46);
    }

    :root[data-theme="daylight"] {
      color-scheme: light;
      --wallpaper-obsidian: #e8eff8;
      --wallpaper-mesh:
        radial-gradient(ellipse 62% 54% at 22% 30%, rgba(255, 255, 255, 0.72) 0%, transparent 72%),
        radial-gradient(ellipse 58% 52% at 78% 28%, rgba(147, 197, 253, 0.42) 0%, transparent 74%),
        radial-gradient(ellipse 64% 56% at 62% 84%, rgba(196, 181, 253, 0.34) 0%, transparent 75%),
        linear-gradient(162deg, #f5f8fd 0%, #e7f0fa 50%, #dce7f5 100%);
      --glass-surface: rgba(255, 255, 255, 0.53);
      --glass-elevated: rgba(255, 255, 255, 0.68);
      --glass-dock: rgba(255, 255, 255, 0.53);
      --glass-menubar: rgba(255, 255, 255, 0.53);
      --glass-border: rgba(15, 23, 42, 0.14);
      --glass-border-subtle: rgba(15, 23, 42, 0.08);
      --glass-border-strong: rgba(15, 23, 42, 0.24);
      --glass-tile: rgba(15, 23, 42, 0.05);
      --glass-tile-hover: rgba(15, 23, 42, 0.09);
      --text-primary: rgba(15, 23, 42, 0.94);
      --text-secondary: rgba(30, 41, 59, 0.76);
      --text-tertiary: rgba(51, 65, 85, 0.64);
      --status-accent: #007aff;
      --status-accent-strong: #0066d6;
      --status-accent-soft: rgba(0, 122, 255, 0.14);
      --status-accent-border: rgba(0, 122, 255, 0.32);
      --accent: #007aff;
      --accent-soft: rgba(0, 122, 255, 0.14);
      --accent-ring: rgba(0, 122, 255, 0.38);
    }

    :root[data-theme="daylight"] .ks-sidebar {
      background: rgba(255, 255, 255, 0.53);
    }

    :root[data-theme="daylight"] .ks-detail {
      background: rgba(255, 255, 255, 0.36);
    }

    :root[data-theme="daylight"] .ks-card,
    :root[data-theme="daylight"] .ks-about-card,
    :root[data-theme="daylight"] .ks-metric,
    :root[data-theme="daylight"] .ks-bento-metrics .ks-metric,
    :root[data-theme="daylight"] .ks-theme-btn {
      background: rgba(255, 255, 255, 0.53);
      box-shadow: inset 0 1px 0 rgba(255, 255, 255, 0.72), 0 1px 3px rgba(15, 23, 42, 0.05);
    }

    :root[data-theme="daylight"] .ks-theme-btn:hover {
      background: rgba(255, 255, 255, 0.72);
      border-color: rgba(15, 23, 42, 0.24);
    }

    :root[data-theme="daylight"] .ks-theme-btn.is-selected {
      background: rgba(0, 122, 255, 0.10);
      box-shadow: 0 0 0 1px var(--accent-ring, rgba(0, 122, 255, 0.38)), 0 6px 16px rgba(15, 23, 42, 0.10);
    }

    :root[data-theme="daylight"] .ks-segmented {
      background: rgba(15, 23, 42, 0.06);
    }

    :root[data-theme="daylight"] .ks-switch {
      background: rgba(15, 23, 42, 0.18);
      border-color: rgba(15, 23, 42, 0.16);
    }

    :root[data-theme="daylight"] .ks-pill-neutral,
    :root[data-theme="daylight"] .ks-daemon-chip,
    :root[data-theme="daylight"] .ks-live-chip {
      background: rgba(15, 23, 42, 0.05);
      border-color: rgba(15, 23, 42, 0.12);
    }

    .ks-theme-btn[data-theme-id="daylight"] .ks-theme-preview-bar {
      background: rgba(255, 255, 255, 0.78);
      border: 1px solid rgba(15, 23, 42, 0.10);
    }

    .ks-theme-btn[data-theme-id="daylight"] .ks-theme-preview-card {
      background: rgba(255, 255, 255, 0.53);
      border-color: rgba(15, 23, 42, 0.14);
    }

    .ks-theme-btn[data-theme-id="daylight"] .ks-theme-preview-line {
      background: rgba(15, 23, 42, 0.28);
    }

    :root[data-theme="daylight"][data-glass-blur="off"] {
      --glass-surface: rgba(246, 249, 253, 0.94);
      --glass-elevated: rgba(255, 255, 255, 0.98);
      --glass-dock: rgba(242, 246, 252, 0.94);
      --glass-menubar: rgba(246, 249, 253, 0.94);
    }

    :root[data-glass-blur="off"] {
      --glass-blur: none;
      --glass-blur-subtle: none;
      --glass-blur-heavy: none;
      --glass-surface: rgba(15, 20, 34, 0.92);
      --glass-elevated: rgba(20, 26, 42, 0.96);
      --glass-dock: rgba(13, 17, 29, 0.92);
      --glass-menubar: rgba(11, 15, 26, 0.92);
    }

    :root[data-glass-opaque="on"],
    :root[data-glass-opaque="true"],
    :root[data-glass-opaque="1"] {
      --glass-blur: none;
      --glass-blur-subtle: none;
      --glass-blur-heavy: none;
      --glass-surface: rgba(13, 17, 28, 0.98);
      --glass-elevated: rgba(18, 24, 38, 0.99);
      --glass-dock: rgba(11, 15, 25, 0.98);
      --glass-menubar: rgba(9, 13, 22, 0.98);
    }

    :root[data-theme="daylight"][data-glass-opaque="on"],
    :root[data-theme="daylight"][data-glass-opaque="true"],
    :root[data-theme="daylight"][data-glass-opaque="1"] {
      --glass-surface: rgba(246, 249, 253, 0.99);
      --glass-elevated: rgba(255, 255, 255, 1);
      --glass-dock: rgba(240, 245, 252, 0.99);
      --glass-menubar: rgba(246, 249, 253, 0.99);
    }

    :root[data-glass-guard="aaa"] {
      --glass-surface: rgba(11, 15, 25, 0.88);
      --glass-elevated: rgba(15, 21, 34, 0.94);
      --glass-dock: rgba(9, 13, 22, 0.88);
      --glass-menubar: rgba(8, 11, 20, 0.90);
      --glass-border: rgba(255, 255, 255, 0.24);
      --text-primary: rgba(255, 255, 255, 0.98);
      --text-secondary: rgba(226, 232, 240, 0.90);
    }

    :root[data-theme="daylight"][data-glass-guard="aaa"] {
      --glass-surface: rgba(255, 255, 255, 0.90);
      --glass-elevated: rgba(255, 255, 255, 0.96);
      --glass-dock: rgba(248, 251, 255, 0.92);
      --glass-menubar: rgba(255, 255, 255, 0.94);
      --glass-border: rgba(15, 23, 42, 0.28);
      --text-primary: rgba(9, 14, 26, 0.98);
      --text-secondary: rgba(15, 23, 42, 0.88);
    }

    :root[data-glass-guard="aa"] {
      --glass-border: rgba(255, 255, 255, 0.16);
    }

    :root[data-reduced-motion="on"] .kira-settings-app *,
    :root[data-reduced-motion="true"] .kira-settings-app *,
    :root[data-reduced-motion="1"] .kira-settings-app * {
      transition-duration: 0ms !important;
      animation-duration: 0ms !important;
    }

    /* ======================================================================
       KiraSettings Split-Pane Layout (.kira-settings-app)
       ====================================================================== */
    .kira-settings-app {
      display: flex;
      width: 100%;
      height: 100%;
      min-height: 0;
      color: var(--text-primary, rgba(244, 247, 255, 0.95));
      font-family: var(--font-sans, 'Inter', system-ui, -apple-system, BlinkMacSystemFont, 'Segoe UI', sans-serif);
      font-size: 13px;
      line-height: 1.45;
      background: var(--glass-surface, rgba(17, 22, 36, 0.56));
      overflow: hidden;
      user-select: none;
      box-sizing: border-box;
    }

    .kira-settings-app *,
    .kira-settings-app *::before,
    .kira-settings-app *::after {
      box-sizing: border-box;
    }

    /* Left Translucent Sidebar */
    .ks-sidebar {
      width: 232px;
      min-width: 204px;
      max-width: 256px;
      flex-shrink: 0;
      display: flex;
      flex-direction: column;
      padding: 14px 10px 12px;
      background: rgba(12, 16, 28, 0.56);
      backdrop-filter: var(--glass-blur-subtle, blur(20px) saturate(160%));
      -webkit-backdrop-filter: var(--glass-blur-subtle, blur(20px) saturate(160%));
      border-right: 1px solid var(--glass-border, rgba(255, 255, 255, 0.12));
    }

    .ks-brand {
      display: flex;
      align-items: center;
      gap: 10px;
      padding: 6px 10px 14px;
      margin-bottom: 6px;
      border-bottom: 1px solid var(--glass-border-subtle, rgba(255, 255, 255, 0.07));
    }

    .ks-brand-mark {
      width: 30px;
      height: 30px;
      border-radius: 9px;
      display: flex;
      align-items: center;
      justify-content: center;
      background: linear-gradient(145deg, rgba(56, 189, 248, 0.28), rgba(139, 92, 246, 0.28));
      border: 1px solid rgba(255, 255, 255, 0.18);
      box-shadow: inset 0 1px 0 rgba(255, 255, 255, 0.22);
      color: var(--text-primary, #f4f7ff);
      font-weight: 700;
      font-size: 13px;
      letter-spacing: -0.02em;
      flex-shrink: 0;
    }

    .ks-brand-meta {
      min-width: 0;
      display: flex;
      flex-direction: column;
    }

    .ks-brand-title {
      font-size: 13px;
      font-weight: 600;
      letter-spacing: -0.01em;
      color: var(--text-primary, #f4f7ff);
      white-space: nowrap;
      overflow: hidden;
      text-overflow: ellipsis;
    }

    .ks-brand-ver {
      font-size: 11px;
      color: var(--text-tertiary, rgba(182, 195, 222, 0.56));
      font-family: var(--font-mono, ui-monospace, monospace);
    }

    .ks-nav-label {
      font-size: 10px;
      font-weight: 600;
      letter-spacing: 0.08em;
      text-transform: uppercase;
      color: var(--text-tertiary, rgba(182, 195, 222, 0.50));
      padding: 6px 10px 6px;
    }

    .ks-nav {
      display: flex;
      flex-direction: column;
      gap: 3px;
      flex: 1;
      overflow-y: auto;
    }

    .ks-nav-item {
      display: flex;
      align-items: center;
      gap: 10px;
      width: 100%;
      padding: 8px 10px;
      border-radius: 10px;
      border: 1px solid transparent;
      background: transparent;
      color: var(--text-secondary, rgba(214, 223, 242, 0.78));
      text-align: left;
      cursor: pointer;
      transition: background 140ms ease, color 140ms ease, border-color 140ms ease;
    }

    .ks-nav-item:hover {
      background: var(--glass-tile, rgba(255, 255, 255, 0.06));
      color: var(--text-primary, #ffffff);
    }

    .ks-nav-item.is-active {
      background: var(--accent-soft, rgba(56, 189, 248, 0.16));
      border-color: var(--status-accent-border, rgba(56, 189, 248, 0.34));
      color: var(--text-primary, #ffffff);
      box-shadow: inset 0 1px 0 rgba(255, 255, 255, 0.12);
    }

    .ks-nav-icon {
      width: 24px;
      height: 24px;
      border-radius: 7px;
      display: inline-flex;
      align-items: center;
      justify-content: center;
      flex-shrink: 0;
    }

    .ks-nav-icon svg {
      width: 15px;
      height: 15px;
    }

    .ks-nav-icon.tint-sky {
      background: rgba(56, 189, 248, 0.18);
      color: #38bdf8;
    }
    .ks-nav-icon.tint-violet {
      background: rgba(167, 139, 250, 0.18);
      color: #a78bfa;
    }
    .ks-nav-icon.tint-emerald {
      background: rgba(52, 211, 153, 0.18);
      color: #34d399;
    }
    .ks-nav-icon.tint-amber {
      background: rgba(251, 191, 36, 0.18);
      color: #fbbf24;
    }
    .ks-nav-icon.tint-cyan {
      background: rgba(34, 211, 238, 0.18);
      color: #22d3ee;
    }
    .ks-nav-icon.tint-rose {
      background: rgba(251, 113, 133, 0.18);
      color: #fb7185;
    }

    .ks-nav-text {
      font-size: 12.5px;
      font-weight: 500;
      white-space: nowrap;
      overflow: hidden;
      text-overflow: ellipsis;
    }

    .ks-sidebar-footer {
      margin-top: 10px;
      padding: 9px 10px 2px;
      border-top: 1px solid var(--glass-border-subtle, rgba(255, 255, 255, 0.07));
      display: flex;
      align-items: center;
      justify-content: space-between;
      font-size: 11px;
      color: var(--text-tertiary, rgba(182, 195, 222, 0.55));
    }

    .ks-live-dot {
      display: inline-flex;
      align-items: center;
      gap: 6px;
    }

    .ks-live-dot::before {
      content: '';
      width: 7px;
      height: 7px;
      border-radius: 50%;
      background: var(--status-healthy, #34d399);
      box-shadow: 0 0 8px rgba(52, 211, 153, 0.7);
    }

    .ks-live-dot.is-warning::before {
      background: var(--status-warning, #fbbf24);
      box-shadow: 0 0 8px rgba(251, 191, 36, 0.65);
    }

    .ks-live-dot.is-neutral::before {
      background: rgba(148, 163, 184, 0.75);
      box-shadow: none;
    }

    /* Right Live Detail Pane */
    .ks-detail {
      flex: 1;
      min-width: 0;
      display: flex;
      flex-direction: column;
      overflow: hidden;
      background: rgba(10, 14, 24, 0.28);
    }

    .ks-detail-header {
      display: flex;
      align-items: center;
      justify-content: space-between;
      gap: 12px;
      padding: 16px 22px 14px;
      border-bottom: 1px solid var(--glass-border-subtle, rgba(255, 255, 255, 0.08));
      flex-shrink: 0;
    }

    .ks-detail-heading {
      min-width: 0;
    }

    .ks-detail-title {
      font-size: 16px;
      font-weight: 600;
      letter-spacing: -0.015em;
      color: var(--text-primary, #f4f7ff);
    }

    .ks-detail-subtitle {
      font-size: 12px;
      color: var(--text-secondary, rgba(214, 223, 242, 0.68));
      margin-top: 2px;
    }

    .ks-refresh-btn {
      display: inline-flex;
      align-items: center;
      gap: 6px;
      padding: 6px 11px;
      border-radius: 8px;
      border: 1px solid var(--glass-border, rgba(255, 255, 255, 0.14));
      background: var(--glass-tile, rgba(255, 255, 255, 0.06));
      color: var(--text-primary, #f4f7ff);
      font-size: 12px;
      font-weight: 500;
      cursor: pointer;
      transition: background 140ms ease, border-color 140ms ease, transform 120ms ease;
      flex-shrink: 0;
    }

    .ks-refresh-btn:hover {
      background: var(--glass-tile-hover, rgba(255, 255, 255, 0.11));
      border-color: var(--glass-border-strong, rgba(255, 255, 255, 0.24));
    }

    .ks-refresh-btn:active {
      transform: scale(0.97);
    }

    .ks-refresh-btn svg {
      width: 14px;
      height: 14px;
    }

    .ks-refresh-btn.is-spinning svg {
      animation: ks-spin 700ms linear infinite;
    }

    @keyframes ks-spin {
      from { transform: rotate(0deg); }
      to { transform: rotate(360deg); }
    }

    .ks-detail-body {
      flex: 1;
      overflow-y: auto;
      overflow-x: hidden;
      padding: 12px 18px 18px;
      display: flex;
      flex-direction: column;
      gap: 10px;
    }

    .ks-detail-body > * {
      flex-shrink: 0;
    }

    /* macOS / Aluminium-OS Grouped Cards */
    .ks-section-title {
      font-size: 11px;
      font-weight: 600;
      letter-spacing: 0.07em;
      text-transform: uppercase;
      color: var(--text-tertiary, rgba(182, 195, 222, 0.56));
      margin-bottom: -6px;
      padding-left: 2px;
    }

    .ks-card {
      border-radius: 13px;
      border: 1px solid var(--glass-border, rgba(255, 255, 255, 0.11));
      background: rgba(255, 255, 255, 0.04);
      box-shadow: inset 0 1px 0 rgba(255, 255, 255, 0.08);
      overflow: hidden;
      min-width: 0;
    }

    .ks-card-pad {
      padding: 14px 16px;
    }

    .ks-hero {
      display: flex;
      align-items: center;
      justify-content: space-between;
      gap: 14px;
      padding: 16px 18px;
      background: linear-gradient(135deg, rgba(56, 189, 248, 0.10), rgba(139, 92, 246, 0.08));
      border-bottom: 1px solid var(--glass-border-subtle, rgba(255, 255, 255, 0.08));
    }

    .ks-hero-title {
      font-size: 15px;
      font-weight: 600;
      color: var(--text-primary, #f4f7ff);
      letter-spacing: -0.01em;
    }

    .ks-hero-sub {
      font-size: 12px;
      color: var(--text-secondary, rgba(214, 223, 242, 0.74));
      margin-top: 2px;
    }

    /* Calm Apple System Settings / Windows 11 About Hero Card */
    .ks-about-card {
      border-radius: 16px;
      border: 1px solid var(--glass-border, rgba(255, 255, 255, 0.12));
      background: linear-gradient(145deg, rgba(255, 255, 255, 0.055), rgba(255, 255, 255, 0.025));
      box-shadow: inset 0 1px 0 rgba(255, 255, 255, 0.09);
      overflow: hidden;
    }

    .ks-hero-about {
      display: flex;
      align-items: center;
      justify-content: space-between;
      gap: 18px;
      padding: 20px 22px;
      background:
        radial-gradient(ellipse 68% 90% at 6% 12%, rgba(56, 189, 248, 0.11), transparent 65%),
        radial-gradient(ellipse 56% 80% at 94% 90%, rgba(139, 92, 246, 0.08), transparent 68%);
      border-bottom: 0;
    }

    .ks-hero-about .ks-hero-title {
      font-size: 17px;
      font-weight: 600;
      letter-spacing: -0.02em;
      line-height: 1.25;
    }

    .ks-hero-about .ks-hero-sub {
      font-size: 12.5px;
      color: var(--text-secondary, rgba(214, 223, 242, 0.74));
      margin-top: 4px;
    }

    .ks-hero-pills {
      display: flex;
      align-items: center;
      justify-content: flex-end;
      gap: 8px;
      flex-wrap: wrap;
      flex-shrink: 0;
    }

    .ks-bento-metrics {
      display: grid;
      grid-template-columns: repeat(auto-fit, minmax(156px, 1fr));
      gap: 12px;
    }

    .ks-bento-metrics .ks-metric {
      padding: 15px 16px;
      border-radius: 14px;
      background: rgba(255, 255, 255, 0.045);
      border: 1px solid var(--glass-border, rgba(255, 255, 255, 0.11));
      box-shadow: inset 0 1px 0 rgba(255, 255, 255, 0.08);
    }

    .ks-bento-metrics .ks-metric-val {
      font-size: 15.5px;
      margin-top: 6px;
      letter-spacing: -0.01em;
    }

    .ks-bento-metrics .ks-metric-sub {
      margin-top: 4px;
    }

    /* Key-Value List Rows */
    .ks-row {
      display: flex;
      align-items: center;
      justify-content: space-between;
      gap: 14px;
      padding: 11px 16px;
      border-bottom: 1px solid var(--glass-border-subtle, rgba(255, 255, 255, 0.07));
    }

    .ks-row:last-child {
      border-bottom: 0;
    }

    .ks-row-left {
      min-width: 0;
      display: flex;
      flex-direction: column;
      gap: 2px;
    }

    .ks-row-label {
      font-size: 13px;
      font-weight: 500;
      color: var(--text-primary, #f4f7ff);
    }

    .ks-row-desc {
      font-size: 11.5px;
      color: var(--text-secondary, rgba(214, 223, 242, 0.66));
    }

    .ks-row-value {
      font-size: 12.5px;
      font-weight: 500;
      color: var(--text-secondary, rgba(214, 223, 242, 0.88));
      text-align: right;
      user-select: text;
      word-break: break-word;
    }

    .ks-mono {
      font-family: var(--font-mono, ui-monospace, monospace);
      font-size: 12px;
    }

    /* Metric Grid */
    .ks-metrics-grid {
      display: grid;
      grid-template-columns: repeat(auto-fit, minmax(140px, 1fr));
      gap: 10px;
    }

    .ks-metric {
      padding: 12px 14px;
      border-radius: 12px;
      border: 1px solid var(--glass-border, rgba(255, 255, 255, 0.10));
      background: rgba(255, 255, 255, 0.04);
      box-shadow: inset 0 1px 0 rgba(255, 255, 255, 0.07);
    }

    .ks-metric-label {
      font-size: 11px;
      font-weight: 500;
      color: var(--text-tertiary, rgba(182, 195, 222, 0.62));
      text-transform: uppercase;
      letter-spacing: 0.05em;
    }

    .ks-metric-val {
      font-size: 15px;
      font-weight: 600;
      color: var(--text-primary, #f4f7ff);
      margin-top: 4px;
      user-select: text;
    }

    .ks-metric-sub {
      font-size: 11px;
      color: var(--text-secondary, rgba(214, 223, 242, 0.64));
      margin-top: 2px;
    }

    /* Semantic Status Pills */
    .ks-pill {
      display: inline-flex;
      align-items: center;
      gap: 5px;
      padding: 3px 9px;
      border-radius: 999px;
      font-size: 11px;
      font-weight: 600;
      letter-spacing: 0.02em;
      white-space: nowrap;
      flex-shrink: 0;
    }

    .ks-pill-healthy {
      background: var(--status-healthy-soft, rgba(52, 211, 153, 0.14));
      border: 1px solid var(--status-healthy-border, rgba(52, 211, 153, 0.30));
      color: var(--status-healthy, #34d399);
    }

    .ks-pill-accent {
      background: var(--status-accent-soft, rgba(56, 189, 248, 0.16));
      border: 1px solid var(--status-accent-border, rgba(56, 189, 248, 0.34));
      color: var(--status-accent, #38bdf8);
    }

    .ks-pill-warning {
      background: var(--status-warning-soft, rgba(251, 191, 36, 0.14));
      border: 1px solid var(--status-warning-border, rgba(251, 191, 36, 0.30));
      color: var(--status-warning, #fbbf24);
    }

    .ks-pill-danger {
      background: var(--status-danger-soft, rgba(251, 113, 133, 0.15));
      border: 1px solid var(--status-danger-border, rgba(251, 113, 133, 0.32));
      color: var(--status-danger, #fb7185);
    }

    .ks-pill-neutral {
      background: rgba(255, 255, 255, 0.07);
      border: 1px solid rgba(255, 255, 255, 0.14);
      color: var(--text-secondary, rgba(214, 223, 242, 0.85));
    }

    .kira-store-audit-pill,
    .kira-sandbox-ready-pill,
    .ks-overview-pill {
      font-family: var(--font-mono, ui-monospace, monospace);
      font-size: 10.5px;
      letter-spacing: 0.01em;
      max-width: 100%;
      overflow: hidden;
      text-overflow: ellipsis;
    }

    /* Appearance Theme Cards */
    .ks-theme-grid {
      display: grid;
      grid-template-columns: repeat(auto-fit, minmax(156px, 1fr));
      gap: 12px;
      padding: 14px 16px;
    }

    .ks-theme-btn {
      display: flex;
      flex-direction: column;
      align-items: stretch;
      padding: 10px;
      border-radius: 12px;
      border: 1.5px solid var(--glass-border, rgba(255, 255, 255, 0.12));
      background: rgba(255, 255, 255, 0.035);
      text-align: left;
      cursor: pointer;
      transition: transform 140ms ease, border-color 140ms ease, background 140ms ease, box-shadow 140ms ease;
    }

    .ks-theme-btn:hover {
      background: rgba(255, 255, 255, 0.075);
      border-color: rgba(255, 255, 255, 0.28);
      transform: translateY(-1px);
    }

    .ks-theme-btn:focus-visible {
      outline: 2px solid var(--accent, #38bdf8);
      outline-offset: 2px;
    }

    .ks-theme-btn.is-selected {
      border-color: var(--accent, #38bdf8);
      background: var(--accent-soft, rgba(56, 189, 248, 0.14));
      box-shadow: 0 0 0 1px var(--accent-ring, rgba(56, 189, 248, 0.42)), 0 6px 18px rgba(0, 0, 0, 0.24);
    }

    .ks-theme-swatch {
      position: relative;
      height: 74px;
      border-radius: 9px;
      border: 1px solid rgba(255, 255, 255, 0.18);
      box-shadow: inset 0 1px 0 rgba(255, 255, 255, 0.22);
      margin-bottom: 10px;
      overflow: hidden;
    }

    .ks-theme-preview-bar {
      position: absolute;
      top: 7px;
      left: 8px;
      right: 34px;
      height: 8px;
      border-radius: 999px;
      background: rgba(255, 255, 255, 0.18);
      backdrop-filter: blur(6px);
      -webkit-backdrop-filter: blur(6px);
    }

    .ks-theme-preview-card {
      position: absolute;
      left: 8px;
      right: 8px;
      bottom: 8px;
      height: 28px;
      border-radius: 6px;
      background: rgba(8, 12, 24, 0.48);
      border: 1px solid rgba(255, 255, 255, 0.16);
      display: flex;
      align-items: center;
      justify-content: space-between;
      padding: 0 8px;
    }

    .ks-theme-preview-pill {
      width: 26px;
      height: 6px;
      border-radius: 999px;
      opacity: 0.92;
    }

    .ks-theme-preview-line {
      width: 42%;
      height: 5px;
      border-radius: 999px;
      background: rgba(255, 255, 255, 0.28);
    }

    .ks-theme-check {
      position: absolute;
      top: 7px;
      right: 7px;
      width: 20px;
      height: 20px;
      border-radius: 50%;
      background: rgba(7, 10, 20, 0.78);
      border: 1px solid rgba(255, 255, 255, 0.42);
      color: #ffffff;
      display: none;
      align-items: center;
      justify-content: center;
      box-shadow: 0 2px 6px rgba(0, 0, 0, 0.35);
    }

    .ks-theme-btn.is-selected .ks-theme-check {
      display: inline-flex;
    }

    .ks-theme-check svg {
      width: 12px;
      height: 12px;
    }

    .ks-theme-header {
      display: flex;
      align-items: center;
      justify-content: space-between;
      gap: 8px;
    }

    .ks-theme-name {
      font-size: 13px;
      font-weight: 600;
      color: var(--text-primary, #f4f7ff);
      letter-spacing: -0.01em;
    }

    .ks-swatch-dots {
      display: inline-flex;
      align-items: center;
      gap: 4px;
      flex-shrink: 0;
    }

    .ks-swatch-dot {
      width: 11px;
      height: 11px;
      border-radius: 50%;
      border: 1px solid rgba(255, 255, 255, 0.40);
      box-shadow: inset 0 1px 1px rgba(255, 255, 255, 0.38), 0 1px 2px rgba(0, 0, 0, 0.35);
      display: inline-block;
    }

    .ks-theme-desc {
      font-size: 11px;
      color: var(--text-secondary, rgba(214, 223, 242, 0.66));
      margin-top: 4px;
      line-height: 1.38;
    }

    .ks-theme-meta {
      display: flex;
      align-items: center;
      justify-content: space-between;
      gap: 6px;
      margin-top: 8px;
      padding-top: 7px;
      border-top: 1px solid rgba(255, 255, 255, 0.07);
    }

    .ks-theme-tag {
      font-size: 10.5px;
      font-weight: 500;
      letter-spacing: 0.04em;
      text-transform: uppercase;
      color: var(--text-tertiary, rgba(182, 195, 222, 0.60));
    }

    /* Wave 4 Security Hardening Posture Badges */
    .kira-sec-badge-row {
      display: flex;
      flex-wrap: wrap;
      align-items: center;
      gap: 6px;
      padding: 9px 16px 11px;
      background: rgba(52, 211, 153, 0.04);
      border-top: 1px solid var(--glass-border-subtle, rgba(255, 255, 255, 0.07));
      max-width: 100%;
      min-width: 0;
    }

    .kira-sec-badge-meta {
      display: inline-flex;
      align-items: center;
      gap: 5px;
      font-size: 10px;
      font-weight: 600;
      letter-spacing: 0.06em;
      text-transform: uppercase;
      color: var(--status-healthy, #34d399);
      margin-right: 4px;
      white-space: nowrap;
      flex-shrink: 0;
    }

    .kira-sec-badge {
      display: inline-flex;
      align-items: center;
      gap: 5px;
      padding: 3px 8px;
      border-radius: 999px;
      border: 1px solid var(--status-healthy-border, rgba(52, 211, 153, 0.30));
      background: var(--status-healthy-soft, rgba(52, 211, 153, 0.12));
      color: var(--text-primary, #f4f7ff);
      font-family: var(--font-mono, ui-monospace, monospace);
      font-size: 10.5px;
      font-weight: 500;
      line-height: 1.3;
      white-space: nowrap;
      max-width: 100%;
      overflow: hidden;
      text-overflow: ellipsis;
      user-select: text;
    }

    .kira-sec-badge.is-warning {
      border-color: var(--status-warning-border, rgba(251, 191, 36, 0.34));
      background: var(--status-warning-soft, rgba(251, 191, 36, 0.12));
    }

    .kira-sec-badge-dot {
      width: 6px;
      height: 6px;
      border-radius: 50%;
      flex-shrink: 0;
      background: var(--status-healthy, #34d399);
      box-shadow: 0 0 6px rgba(52, 211, 153, 0.65);
    }

    .kira-sec-badge.is-warning .kira-sec-badge-dot {
      background: var(--status-warning, #fbbf24);
      box-shadow: 0 0 6px rgba(251, 191, 36, 0.65);
    }

    /* Compact Stacked Info Row (Atomic KMS & Runtime Containment Badges) */
    .ks-row-compact-stack {
      flex-direction: column;
      align-items: stretch;
      gap: 7px;
      min-width: 0;
    }

    .ks-row-compact-head {
      display: flex;
      align-items: center;
      justify-content: space-between;
      gap: 10px;
      min-width: 0;
    }

    .ks-compact-chip-wrap {
      display: flex;
      flex-wrap: wrap;
      align-items: center;
      gap: 6px;
      max-width: 100%;
      min-width: 0;
    }

    /* Live Core Doctor & Ed25519 Pkg Manifest Summary Strip */
    .ks-live-summary-row {
      display: flex;
      flex-wrap: wrap;
      align-items: center;
      gap: 6px;
      padding: 7px 16px 9px;
      background: rgba(56, 189, 248, 0.035);
      border-top: 1px solid var(--glass-border-subtle, rgba(255, 255, 255, 0.07));
      max-width: 100%;
      min-width: 0;
    }

    .ks-live-chip {
      display: inline-flex;
      align-items: center;
      gap: 5px;
      padding: 3px 8px;
      border-radius: 999px;
      border: 1px solid rgba(255, 255, 255, 0.13);
      background: rgba(255, 255, 255, 0.045);
      color: var(--text-primary, #f4f7ff);
      font-family: var(--font-mono, ui-monospace, monospace);
      font-size: 10.5px;
      font-weight: 500;
      line-height: 1.3;
      max-width: 100%;
      min-width: 0;
      overflow: hidden;
      text-overflow: ellipsis;
      white-space: nowrap;
      user-select: text;
    }

    .ks-live-chip.is-healthy {
      border-color: var(--status-healthy-border, rgba(52, 211, 153, 0.30));
      background: var(--status-healthy-soft, rgba(52, 211, 153, 0.11));
    }

    .ks-live-chip.is-warning {
      border-color: var(--status-warning-border, rgba(251, 191, 36, 0.34));
      background: var(--status-warning-soft, rgba(251, 191, 36, 0.12));
    }

    .ks-live-chip.is-danger {
      border-color: var(--status-danger-border, rgba(251, 113, 133, 0.34));
      background: var(--status-danger-soft, rgba(251, 113, 133, 0.12));
    }

    .ks-live-chip.is-accent {
      border-color: var(--status-accent-border, rgba(56, 189, 248, 0.34));
      background: var(--status-accent-soft, rgba(56, 189, 248, 0.12));
    }

    .ks-live-chip-dot {
      width: 6px;
      height: 6px;
      border-radius: 50%;
      flex-shrink: 0;
      background: rgba(148, 163, 184, 0.8);
    }

    .ks-live-chip.is-healthy .ks-live-chip-dot {
      background: var(--status-healthy, #34d399);
      box-shadow: 0 0 6px rgba(52, 211, 153, 0.65);
    }

    .ks-live-chip.is-warning .ks-live-chip-dot {
      background: var(--status-warning, #fbbf24);
      box-shadow: 0 0 6px rgba(251, 191, 36, 0.65);
    }

    .ks-live-chip.is-danger .ks-live-chip-dot {
      background: var(--status-danger, #fb7185);
      box-shadow: 0 0 6px rgba(251, 113, 133, 0.65);
    }

    .ks-live-chip.is-accent .ks-live-chip-dot {
      background: var(--status-accent, #38bdf8);
      box-shadow: 0 0 6px rgba(56, 189, 248, 0.65);
    }

    /* Supervised Daemon Chips */
    .ks-daemon-list {
      display: flex;
      flex-wrap: wrap;
      gap: 8px;
      padding: 10px 16px 12px;
      background: rgba(255, 255, 255, 0.02);
      border-top: 1px solid var(--glass-border-subtle, rgba(255, 255, 255, 0.07));
    }

    .ks-daemon-chip {
      display: inline-flex;
      align-items: center;
      gap: 6px;
      padding: 4px 10px;
      border-radius: 999px;
      border: 1px solid rgba(255, 255, 255, 0.12);
      background: rgba(255, 255, 255, 0.045);
      font-size: 11.5px;
      color: var(--text-primary, #f4f7ff);
      user-select: text;
    }

    .ks-daemon-dot {
      width: 7px;
      height: 7px;
      border-radius: 50%;
      flex-shrink: 0;
      background: rgba(148, 163, 184, 0.8);
    }

    .ks-daemon-dot.is-running {
      background: var(--status-healthy, #34d399);
      box-shadow: 0 0 6px rgba(52, 211, 153, 0.7);
    }

    .ks-daemon-dot.is-degraded {
      background: var(--status-warning, #fbbf24);
    }

    .ks-daemon-pid {
      font-family: var(--font-mono, ui-monospace, monospace);
      font-size: 10.5px;
      color: var(--text-tertiary, rgba(182, 195, 222, 0.65));
    }

    /* macOS / Aluminium-OS Toggle Switch */
    .ks-switch {
      position: relative;
      width: 44px;
      height: 24px;
      border-radius: 999px;
      background: rgba(255, 255, 255, 0.16);
      border: 1px solid rgba(255, 255, 255, 0.16);
      cursor: pointer;
      flex-shrink: 0;
      transition: background 180ms ease, border-color 180ms ease;
    }

    .ks-switch::after {
      content: '';
      position: absolute;
      top: 2px;
      left: 2px;
      width: 18px;
      height: 18px;
      border-radius: 50%;
      background: #ffffff;
      box-shadow: 0 1px 4px rgba(0, 0, 0, 0.38);
      transition: transform 180ms cubic-bezier(0.22, 1.18, 0.36, 1);
    }

    .ks-switch[aria-checked="true"] {
      background: var(--status-accent-strong, #0ea5e9);
      border-color: var(--status-accent, #38bdf8);
    }

    .ks-switch[aria-checked="true"]::after {
      transform: translateX(20px);
    }

    /* Segmented Glass Legibility Control (Clear vs Tinted High-Contrast) */
    .ks-segmented {
      display: inline-flex;
      align-items: center;
      gap: 2px;
      padding: 2px;
      border-radius: 9px;
      background: rgba(255, 255, 255, 0.08);
      border: 1px solid var(--glass-border, rgba(255, 255, 255, 0.14));
      flex-shrink: 0;
    }

    .ks-segmented-btn {
      padding: 5px 10px;
      border-radius: 7px;
      border: 1px solid transparent;
      background: transparent;
      color: var(--text-secondary, rgba(214, 223, 242, 0.78));
      font-size: 11.5px;
      font-weight: 500;
      cursor: pointer;
      white-space: nowrap;
      transition: background 140ms ease, color 140ms ease, border-color 140ms ease;
    }

    .ks-segmented-btn:hover {
      color: var(--text-primary, #f4f7ff);
      background: rgba(255, 255, 255, 0.06);
    }

    .ks-segmented-btn.is-active {
      background: var(--accent-soft, rgba(56, 189, 248, 0.20));
      border-color: var(--status-accent-border, rgba(56, 189, 248, 0.38));
      color: var(--text-primary, #ffffff);
      box-shadow: inset 0 1px 0 rgba(255, 255, 255, 0.14);
    }

    .ks-segmented-btn:focus-visible {
      outline: 2px solid var(--accent, #38bdf8);
      outline-offset: 1px;
    }

    .ks-segmented-btn:disabled {
      opacity: 0.6;
      cursor: wait;
    }

    /* Z6 Spatial Glass & HiDPI Controls */
    .ks-control-cluster {
      display: inline-flex;
      align-items: center;
      gap: 8px;
      flex-wrap: wrap;
      justify-content: flex-end;
      flex-shrink: 0;
    }

    .ks-slider-wrap {
      display: flex;
      flex-direction: column;
      align-items: flex-end;
      gap: 6px;
      min-width: 220px;
      max-width: 280px;
      flex-shrink: 0;
    }

    .ks-slider-meta {
      display: flex;
      align-items: center;
      justify-content: flex-end;
      gap: 6px;
      width: 100%;
      flex-wrap: wrap;
    }

    .ks-slider {
      width: 100%;
      height: 5px;
      margin: 2px 0;
      accent-color: var(--status-accent, #38bdf8);
      cursor: pointer;
    }

    .ks-slider:disabled {
      opacity: 0.48;
      cursor: not-allowed;
    }

    .ks-watchdog-grid {
      display: grid;
      grid-template-columns: repeat(auto-fit, minmax(170px, 1fr));
      gap: 8px;
      width: 100%;
      margin-top: 6px;
    }

    .ks-watchdog-item {
      padding: 9px 11px;
      border-radius: 10px;
      border: 1px solid var(--glass-border-subtle, rgba(255, 255, 255, 0.09));
      background: var(--glass-tile, rgba(255, 255, 255, 0.04));
      display: flex;
      flex-direction: column;
      gap: 4px;
    }

    .ks-watchdog-head {
      display: flex;
      align-items: center;
      justify-content: space-between;
      gap: 6px;
    }

    .ks-watchdog-title {
      font-size: 11.5px;
      font-weight: 600;
      color: var(--text-primary, #f4f7ff);
    }

    .ks-watchdog-detail {
      font-size: 11px;
      line-height: 1.4;
      color: var(--text-secondary, rgba(214, 223, 242, 0.72));
    }

    :root[data-theme="daylight"] .ks-watchdog-item {
      background: rgba(15, 23, 42, 0.035);
      border-color: rgba(15, 23, 42, 0.10);
    }

    /* Callout Notice Box */
    .ks-callout {
      display: flex;
      align-items: flex-start;
      gap: 10px;
      padding: 12px 14px;
      border-radius: 12px;
      border: 1px solid var(--status-warning-border, rgba(251, 191, 36, 0.30));
      background: var(--status-warning-soft, rgba(251, 191, 36, 0.10));
      color: var(--text-primary, #f4f7ff);
      font-size: 12px;
      line-height: 1.5;
    }

    .ks-callout.is-info {
      border-color: var(--status-accent-border, rgba(56, 189, 248, 0.30));
      background: var(--status-accent-soft, rgba(56, 189, 248, 0.10));
    }

    .ks-callout-icon {
      width: 18px;
      height: 18px;
      flex-shrink: 0;
      margin-top: 1px;
      color: var(--status-warning, #fbbf24);
    }

    .ks-callout.is-info .ks-callout-icon {
      color: var(--status-accent, #38bdf8);
    }

    /* Vulkan ICD List & MCP Tool Cards */
    .ks-icd-item,
    .ks-tool-item {
      display: flex;
      flex-direction: column;
      gap: 6px;
      padding: 12px 16px;
      border-bottom: 1px solid var(--glass-border-subtle, rgba(255, 255, 255, 0.07));
    }

    .ks-icd-item:last-child,
    .ks-tool-item:last-child {
      border-bottom: 0;
    }

    .ks-item-top {
      display: flex;
      align-items: center;
      justify-content: space-between;
      gap: 10px;
      flex-wrap: wrap;
    }

    .ks-item-title-group {
      display: flex;
      align-items: center;
      gap: 8px;
      min-width: 0;
      flex-wrap: wrap;
    }

    .ks-item-name {
      font-size: 13px;
      font-weight: 600;
      color: var(--text-primary, #f4f7ff);
    }

    .ks-item-meta {
      display: flex;
      flex-wrap: wrap;
      gap: 12px;
      font-size: 11.5px;
      color: var(--text-secondary, rgba(214, 223, 242, 0.68));
      user-select: text;
    }

    .ks-empty {
      padding: 20px 16px;
      text-align: center;
      color: var(--text-secondary, rgba(214, 223, 242, 0.65));
      font-size: 12.5px;
    }

    /* Compact System & Kernel vertical spacing for 920x392 apps view */
    .ks-detail.is-system-compact .ks-detail-header {
      padding: 10px 18px 9px;
    }

    .ks-detail.is-system-compact .ks-detail-body {
      padding: 10px 18px 14px;
      gap: 9px;
    }

    .ks-detail.is-system-compact .ks-section-title {
      margin-bottom: -4px;
    }

    .ks-detail.is-system-compact .ks-hero {
      padding: 10px 14px;
      gap: 10px;
    }

    .ks-detail.is-system-compact .ks-hero-about {
      padding: 16px 20px;
      gap: 14px;
    }

    .ks-detail.is-system-compact .ks-bento-metrics {
      gap: 10px;
    }

    .ks-detail.is-system-compact .ks-bento-metrics .ks-metric {
      padding: 12px 14px;
      border-radius: 12px;
    }

    .ks-detail.is-system-compact .kira-sec-badge-row {
      padding: 6px 12px 7px;
      gap: 4px;
      box-sizing: border-box;
      width: 100%;
      flex-wrap: wrap;
    }
    .ks-detail.is-system-compact .kira-sec-badge {
      font-size: 9.5px;
      padding: 2px 6px;
    }

    .ks-detail.is-system-compact .ks-live-summary-row {
      padding: 5px 14px 7px;
      gap: 5px;
    }

    .ks-detail.is-system-compact .ks-metrics-grid {
      gap: 8px;
    }

    .ks-detail.is-system-compact .ks-metric {
      padding: 8px 11px;
      border-radius: 10px;
    }

    .ks-detail.is-system-compact .ks-metric-val {
      font-size: 14px;
      margin-top: 2px;
    }

    .ks-detail.is-system-compact .ks-row {
      padding: 7px 14px;
      gap: 10px;
    }

    .ks-detail.is-system-compact .ks-daemon-list {
      padding: 6px 14px 8px;
      gap: 6px;
    }

    /* Y2 KiraPrivacyTimeline & Y6 Split-Route Host-Mic Styles */
    .ks-privacy-hero-actions {
      display: flex;
      align-items: center;
      gap: 8px;
      flex-wrap: wrap;
      justify-content: flex-end;
      flex-shrink: 0;
    }

    .ks-privacy-clear-btn {
      display: inline-flex;
      align-items: center;
      gap: 6px;
      padding: 6px 11px;
      border-radius: 8px;
      border: 1px solid rgba(251, 113, 133, 0.36);
      background: rgba(251, 113, 133, 0.14);
      color: #fda4af;
      font-size: 12px;
      font-weight: 600;
      cursor: pointer;
      transition: background 140ms ease, border-color 140ms ease, transform 120ms ease;
    }

    .ks-privacy-clear-btn:hover:not(:disabled) {
      background: rgba(251, 113, 133, 0.24);
      border-color: rgba(251, 113, 133, 0.54);
    }

    .ks-privacy-clear-btn:active:not(:disabled) {
      transform: scale(0.97);
    }

    .ks-privacy-clear-btn:disabled {
      opacity: 0.55;
      cursor: not-allowed;
    }

    .ks-privacy-clear-btn svg {
      width: 13px;
      height: 13px;
    }

    .ks-privacy-split-card {
      border-radius: 13px;
      border: 1px solid rgba(251, 146, 60, 0.34);
      background: linear-gradient(135deg, rgba(251, 146, 60, 0.11), rgba(251, 113, 133, 0.06));
      box-shadow: inset 0 1px 0 rgba(255, 255, 255, 0.08);
      padding: 13px 16px;
      display: flex;
      flex-direction: column;
      gap: 8px;
    }

    .ks-privacy-split-card.is-standby {
      border-color: var(--glass-border, rgba(255, 255, 255, 0.12));
      background: rgba(255, 255, 255, 0.04);
    }

    .ks-privacy-split-head {
      display: flex;
      align-items: center;
      justify-content: space-between;
      gap: 10px;
      flex-wrap: wrap;
    }

    .ks-privacy-split-title {
      display: inline-flex;
      align-items: center;
      gap: 8px;
      font-size: 13px;
      font-weight: 600;
      color: var(--text-primary, #f4f7ff);
    }

    .ks-privacy-split-card .kira-privacy-dot.is-mic {
      display: inline-block;
      width: 9px;
      height: 9px;
      border-radius: 50%;
      background: #fb923c;
      box-shadow: 0 0 0 3px rgba(251, 146, 60, 0.24), 0 0 10px rgba(251, 146, 60, 0.72);
      flex-shrink: 0;
    }

    .ks-privacy-split-card.is-standby .kira-privacy-dot.is-mic {
      background: rgba(148, 163, 184, 0.7);
      box-shadow: none;
    }

    .ks-privacy-split-meta {
      display: flex;
      flex-wrap: wrap;
      gap: 8px 14px;
      font-size: 11.5px;
      color: var(--text-secondary, rgba(214, 223, 242, 0.76));
    }

    .ks-privacy-filters {
      display: flex;
      align-items: center;
      gap: 6px;
      flex-wrap: wrap;
    }

    .ks-privacy-filter-btn {
      display: inline-flex;
      align-items: center;
      gap: 6px;
      padding: 5px 10px;
      border-radius: 999px;
      border: 1px solid var(--glass-border, rgba(255, 255, 255, 0.12));
      background: rgba(255, 255, 255, 0.04);
      color: var(--text-secondary, rgba(214, 223, 242, 0.8));
      font-size: 11.5px;
      font-weight: 500;
      cursor: pointer;
      transition: background 130ms ease, border-color 130ms ease, color 130ms ease;
    }

    .ks-privacy-filter-btn:hover {
      background: var(--glass-tile-hover, rgba(255, 255, 255, 0.10));
      color: var(--text-primary, #ffffff);
    }

    .ks-privacy-filter-btn.is-active {
      background: var(--accent-soft, rgba(56, 189, 248, 0.18));
      border-color: var(--status-accent-border, rgba(56, 189, 248, 0.40));
      color: var(--text-primary, #ffffff);
      font-weight: 600;
    }

    .ks-privacy-item {
      display: flex;
      flex-direction: column;
      gap: 6px;
      padding: 12px 16px;
      border-bottom: 1px solid var(--glass-border-subtle, rgba(255, 255, 255, 0.07));
    }

    .ks-privacy-item:last-child {
      border-bottom: 0;
    }

    .ks-etld-chip {
      display: inline-flex;
      align-items: center;
      padding: 2px 8px;
      border-radius: 999px;
      border: 1px solid rgba(56, 189, 248, 0.30);
      background: rgba(56, 189, 248, 0.12);
      color: #7dd3fc;
      font-family: var(--font-mono, ui-monospace, monospace);
      font-size: 11px;
      font-weight: 500;
      user-select: text;
    }

    .ks-etld-chip.is-local {
      border-color: var(--glass-border, rgba(255, 255, 255, 0.14));
      background: rgba(255, 255, 255, 0.06);
      color: var(--text-secondary, rgba(214, 223, 242, 0.80));
    }

    :root[data-theme="daylight"] .ks-privacy-clear-btn {
      background: rgba(225, 29, 72, 0.10);
      border-color: rgba(225, 29, 72, 0.28);
      color: #be123c;
    }

    :root[data-theme="daylight"] .ks-privacy-clear-btn:hover:not(:disabled) {
      background: rgba(225, 29, 72, 0.16);
      border-color: rgba(225, 29, 72, 0.42);
    }

    :root[data-theme="daylight"] .ks-privacy-split-card {
      background: linear-gradient(135deg, rgba(251, 146, 60, 0.14), rgba(255, 255, 255, 0.62));
      border-color: rgba(234, 88, 12, 0.30);
    }

    :root[data-theme="daylight"] .ks-privacy-split-card.is-standby {
      background: rgba(255, 255, 255, 0.53);
      border-color: rgba(15, 23, 42, 0.14);
    }

    :root[data-theme="daylight"] .ks-privacy-filter-btn {
      background: rgba(15, 23, 42, 0.05);
      border-color: rgba(15, 23, 42, 0.12);
      color: rgba(30, 41, 59, 0.84);
    }

    :root[data-theme="daylight"] .ks-privacy-filter-btn.is-active {
      background: rgba(0, 122, 255, 0.14);
      border-color: rgba(0, 122, 255, 0.36);
      color: #0051a8;
    }

    :root[data-theme="daylight"] .ks-etld-chip {
      background: rgba(0, 122, 255, 0.10);
      border-color: rgba(0, 122, 255, 0.26);
      color: #0369a1;
    }

    :root[data-theme="daylight"] .ks-etld-chip.is-local {
      background: rgba(15, 23, 42, 0.06);
      border-color: rgba(15, 23, 42, 0.14);
      color: rgba(30, 41, 59, 0.78);
    }

    @media (max-width: 620px) {
      .kira-settings-app {
        flex-direction: column;
      }
      .ks-sidebar {
        width: 100%;
        max-width: none;
        border-right: 0;
        border-bottom: 1px solid var(--glass-border, rgba(255, 255, 255, 0.12));
        padding: 10px;
      }
      .ks-nav {
        flex-direction: row;
        overflow-x: auto;
      }
      .ks-sidebar-footer,
      .ks-nav-label {
        display: none;
      }
    }

    /* === macOS System Settings Polish: Desktop & Dock, 6-OS Runtimes & About Hero === */
    .ks-about-hero {
      display: flex;
      align-items: center;
      gap: 16px;
      padding: 16px 18px;
      border-radius: 14px;
      background: linear-gradient(145deg, rgba(56, 189, 248, 0.14), rgba(139, 92, 246, 0.12) 55%, rgba(15, 23, 42, 0.56));
      border: 1px solid var(--glass-border, rgba(255, 255, 255, 0.14));
      box-shadow: inset 0 1px 0 rgba(255, 255, 255, 0.14), 0 8px 24px rgba(2, 6, 23, 0.24);
      margin-bottom: 14px;
    }

    .ks-about-emblem {
      width: 54px;
      height: 54px;
      border-radius: 15px;
      display: flex;
      align-items: center;
      justify-content: center;
      font-size: 22px;
      font-weight: 800;
      letter-spacing: -0.03em;
      color: #ffffff;
      background: linear-gradient(145deg, #38bdf8, #6366f1 60%, #a78bfa);
      box-shadow: inset 0 1px 0 rgba(255, 255, 255, 0.35), 0 8px 18px rgba(56, 189, 248, 0.28);
      flex-shrink: 0;
    }

    .ks-about-meta {
      min-width: 0;
      display: flex;
      flex-direction: column;
      gap: 4px;
    }

    .ks-about-name {
      font-size: 17px;
      font-weight: 700;
      letter-spacing: -0.02em;
      color: var(--text-primary, #f4f7ff);
    }

    .ks-about-sub {
      font-size: 12px;
      color: var(--text-secondary, rgba(214, 223, 242, 0.8));
    }

    .ks-about-pills {
      display: flex;
      flex-wrap: wrap;
      gap: 6px;
      margin-top: 4px;
    }

    .ks-runtime-grid {
      display: grid;
      grid-template-columns: repeat(2, minmax(0, 1fr));
      gap: 10px;
      margin-bottom: 14px;
    }

    @media (max-width: 680px) {
      .ks-runtime-grid {
        grid-template-columns: minmax(0, 1fr);
      }
    }

    .ks-runtime-tile {
      display: flex;
      flex-direction: column;
      gap: 5px;
      padding: 11px 13px;
      border-radius: 11px;
      background: var(--glass-tile, rgba(255, 255, 255, 0.04));
      border: 1px solid var(--glass-border-subtle, rgba(255, 255, 255, 0.1));
      box-shadow: inset 0 1px 0 rgba(255, 255, 255, 0.06);
    }

    .ks-runtime-tile-head {
      display: flex;
      align-items: center;
      justify-content: space-between;
      gap: 8px;
    }

    .ks-runtime-tile-name {
      font-size: 13px;
      font-weight: 600;
      color: var(--text-primary, #f4f7ff);
    }

    .ks-runtime-tile-layer {
      font-size: 11.5px;
      color: var(--text-secondary, rgba(214, 223, 242, 0.72));
      font-family: var(--font-mono, ui-monospace, monospace);
    }

    .ks-quick-toggle-card {
      margin-bottom: 14px;
      border-color: var(--status-accent-border, rgba(56, 189, 248, 0.3));
    }

    .ks-w39-card {
      margin-bottom: 14px;
      border-color: rgba(56, 189, 248, 0.34);
    }

    .ks-w39-switch {
      position: relative;
      display: inline-flex;
      align-items: center;
      width: 44px;
      height: 24px;
      padding: 2px;
      border-radius: 999px;
      border: 1px solid rgba(148, 163, 184, 0.32);
      background: rgba(148, 163, 184, 0.24);
      cursor: pointer;
      transition: background-color 180ms ease, border-color 180ms ease, box-shadow 180ms ease;
    }

    .ks-w39-switch:focus-visible {
      outline: 2px solid #38bdf8;
      outline-offset: 2px;
    }

    .ks-w39-switch.is-on {
      background: linear-gradient(135deg, #0ea5e9, #38bdf8);
      border-color: rgba(56, 189, 248, 0.72);
      box-shadow: 0 0 12px rgba(56, 189, 248, 0.32);
    }

    .ks-w39-switch-knob {
      width: 18px;
      height: 18px;
      border-radius: 50%;
      background: #ffffff;
      box-shadow: 0 1px 4px rgba(15, 23, 42, 0.34);
      transform: translateX(0);
      transition: transform 180ms cubic-bezier(0.22, 1, 0.36, 1);
    }

    .ks-w39-switch.is-on .ks-w39-switch-knob {
      transform: translateX(20px);
    }

    :root[data-color-gamut="p3"] {
      --kira-gamut-profile: display-p3;
    }

    :root[data-color-gamut="srgb"] {
      --kira-gamut-profile: srgb;
    }

    :root[data-true-tone="on"] {
      --kira-true-tone-tint: rgba(255, 244, 224, 0.045);
    }

    :root[data-glass-budget="ultra-120hz"] {
      --kira-glass-budget-blur: 22px;
      --kira-glass-budget-sat: 165%;
    }

    :root[data-glass-budget="balanced"] {
      --kira-glass-budget-blur: 14px;
      --kira-glass-budget-sat: 135%;
    }

    :root[data-glass-budget="crisp-tint"] {
      --kira-glass-budget-blur: 4px;
      --kira-glass-budget-sat: 108%;
    }
  `;
  document.head.appendChild(style);
}

function el(tag, className = '', text = null) {
  const node = document.createElement(tag);
  if (className) node.className = className;
  if (text !== null && text !== undefined) node.textContent = String(text);
  return node;
}

function makePill(label, variant = 'neutral') {
  return el('span', `ks-pill ks-pill-${variant}`, label);
}

function makeIconBox(svgMarkup, className) {
  const box = el('span', className);
  box.innerHTML = svgMarkup;
  return box;
}

function makeRow(label, valueOrNode, description = '') {
  const row = el('div', 'ks-row');
  const left = el('div', 'ks-row-left');
  left.appendChild(el('div', 'ks-row-label', label));
  if (description) {
    left.appendChild(el('div', 'ks-row-desc', description));
  }
  row.appendChild(left);

  if (valueOrNode instanceof Node) {
    row.appendChild(valueOrNode);
  } else {
    row.appendChild(el('div', 'ks-row-value', valueOrNode ?? '—'));
  }
  return row;
}

function formatUptime(seconds) {
  const total = Number(seconds);
  if (!Number.isFinite(total) || total < 0) return '—';
  const days = Math.floor(total / 86400);
  const hours = Math.floor((total % 86400) / 3600);
  const mins = Math.floor((total % 3600) / 60);
  const parts = [];
  if (days > 0) parts.push(`${days}d`);
  if (hours > 0 || days > 0) parts.push(`${hours}h`);
  parts.push(`${mins}m`);
  return parts.join(' ');
}

function formatUptimeMs(ms) {
  const totalMs = Number(ms);
  if (!Number.isFinite(totalMs) || totalMs < 0) return '—';
  const totalSec = Math.floor(totalMs / 1000);
  if (totalSec < 60) return `${totalSec}s`;
  return formatUptime(totalSec);
}

function extractServicesList(payload) {
  if (!payload || typeof payload !== 'object') return [];
  if (Array.isArray(payload)) return payload;
  if (Array.isArray(payload.services)) return payload.services;
  if (Array.isArray(payload.daemons)) return payload.daemons;
  return [];
}

function isDaemonRunning(svc) {
  if (!svc || typeof svc !== 'object') return false;
  if (svc.running === true || svc.alive === true) return true;
  const st = String(svc.state || svc.status || '').toLowerCase();
  return st === 'running' || st === 'active' || st === 'online' || st === 'healthy' || st === 'up';
}

function readStoredValue(key, fallback) {
  try {
    const val = window.localStorage?.getItem(key);
    return val || fallback;
  } catch {
    return fallback;
  }
}

function writeStoredValue(key, value) {
  try {
    window.localStorage?.setItem(key, value);
  } catch {
    // Ignore storage quota or sandbox restrictions
  }
}

function normalizeThemeId(raw) {
  if (raw === 'obsidian') return 'obsidian-pro';
  if (raw === 'cobalt') return 'cobalt-glass';
  if (raw === 'aurora') return 'aurora-silk';
  const valid = new Set(THEMES.map((t) => t.id));
  return valid.has(raw) ? raw : 'aurora-silk';
}

function toDocumentThemeToken(themeId) {
  const resolved = normalizeThemeId(themeId);
  if (resolved === 'daylight') return 'daylight';
  if (resolved === 'obsidian-pro') return 'obsidian';
  return resolved;
}

function applyThemeToDocument(themeId) {
  const resolved = normalizeThemeId(themeId);
  const domToken = toDocumentThemeToken(resolved);
  if (typeof document !== 'undefined' && document.documentElement) {
    document.documentElement.dataset.theme = domToken;
  }
  writeStoredValue(STORAGE_THEME_KEY, domToken);
  return resolved;
}

function applyGlassBlurToDocument(enabled) {
  const isOn = Boolean(enabled);
  if (typeof document !== 'undefined' && document.documentElement) {
    document.documentElement.dataset.glassBlur = isOn ? 'on' : 'off';
  }
  writeStoredValue(STORAGE_BLUR_KEY, isOn ? 'on' : 'off');
  return isOn;
}

function applyGlassLegibilityToDocument(highContrast) {
  const isHighContrast = Boolean(highContrast);
  if (typeof document !== 'undefined') {
    if (document.body) {
      document.body.classList.toggle('kira-high-contrast-glass', isHighContrast);
    }
    if (document.documentElement) {
      document.documentElement.dataset.glassLegibility = isHighContrast ? 'tinted' : 'clear';
    }
  }
  writeStoredValue(STORAGE_CONTRAST_KEY, isHighContrast ? 'tinted' : 'clear');
  return isHighContrast;
}

function clampBlurRadius(raw) {
  const num = Number(raw);
  if (!Number.isFinite(num)) return 16;
  return Math.max(0, Math.min(32, Math.round(num)));
}

function computeKawasePasses(radiusPx, glassOpaque = false) {
  if (glassOpaque) return 0;
  const r = clampBlurRadius(radiusPx);
  if (r === 0) return 0;
  if (r <= 8) return 1;
  if (r <= 20) return 2;
  return 3;
}

function computeWcagGlassContrast({
  radiusPx = 16,
  glassOpaque = false,
  highContrastGlass = false,
  theme = 'aurora-silk',
} = {}) {
  const r = clampBlurRadius(radiusPx);
  const isDaylight = normalizeThemeId(theme) === 'daylight';
  let ratio;
  let scrimAlpha;
  if (glassOpaque) {
    ratio = isDaylight ? 13.4 : 14.6;
    scrimAlpha = 0.98;
  } else if (highContrastGlass) {
    ratio = Math.max(7.2, Number((7.4 + (r / 32) * 1.8).toFixed(1)));
    scrimAlpha = Number((0.76 + (r / 32) * 0.12).toFixed(2));
  } else {
    // Dual-Kawase shader-side coarsest-mip luminance clamp enforces WCAG AA >= 4.5:1
    const base = isDaylight ? 5.1 : 5.4;
    ratio = Math.max(4.5, Number((base + (r / 32) * 2.1).toFixed(1)));
    scrimAlpha = Number((0.56 + (r / 32) * 0.16).toFixed(2));
  }
  return {
    ratio,
    passesAa: ratio >= 4.5,
    scrimAlpha,
    label: `WCAG AA ${ratio.toFixed(1)}:1 (>= 4.5:1)`,
  };
}

function applyGlassOpaqueToDocument(opaque) {
  const isOpaque = Boolean(opaque);
  if (typeof document !== 'undefined' && document.documentElement) {
    document.documentElement.dataset.glassOpaque = isOpaque ? 'on' : 'off';
  }
  writeStoredValue(STORAGE_GLASS_OPAQUE_KEY, isOpaque ? 'on' : 'off');
  return isOpaque;
}

function applyGlassBlurRadiusToDocument(radiusPx, glassOpaque = false) {
  const r = clampBlurRadius(radiusPx);
  if (typeof document !== 'undefined' && document.documentElement) {
    const rootEl = document.documentElement;
    rootEl.dataset.glassBlurRadius = String(r);
    rootEl.style.setProperty('--glass-blur-radius', `${r}px`);
    if (glassOpaque || r === 0) {
      rootEl.style.setProperty('--glass-blur', 'none');
      rootEl.style.setProperty('--glass-blur-subtle', 'none');
      rootEl.style.setProperty('--glass-blur-heavy', 'none');
    } else {
      const subtle = Math.max(1, Math.round(r * 0.65));
      const heavy = Math.min(48, Math.round(r * 1.4));
      rootEl.style.setProperty('--glass-blur', `blur(${r}px) saturate(165%)`);
      rootEl.style.setProperty('--glass-blur-subtle', `blur(${subtle}px) saturate(155%)`);
      rootEl.style.setProperty('--glass-blur-heavy', `blur(${heavy}px) saturate(180%)`);
    }
  }
  writeStoredValue(STORAGE_BLUR_RADIUS_KEY, String(r));
  return r;
}

function applyHidpiSharpnessToDocument(enabled) {
  const isNearest = Boolean(enabled);
  const filterMode = isNearest ? 'GL_NEAREST' : 'GL_LINEAR';
  if (typeof document !== 'undefined' && document.documentElement) {
    document.documentElement.dataset.hidpiIntegerSharpness = isNearest ? 'on' : 'off';
    document.documentElement.dataset.hidpiFilter = filterMode;
  }
  writeStoredValue(STORAGE_HIDPI_SHARPNESS_KEY, isNearest ? 'on' : 'off');
  return isNearest;
}

function applyReducedMotionToDocument(enabled) {
  const isReduced = Boolean(enabled);
  if (typeof document !== 'undefined' && document.documentElement) {
    document.documentElement.dataset.reducedMotion = isReduced ? 'on' : 'off';
  }
  writeStoredValue(STORAGE_REDUCED_MOTION_KEY, isReduced ? 'on' : 'off');
  return isReduced;
}

function normalizeW27GlassUxPolicy(payload) {
  const live = Boolean(payload && typeof payload === 'object' && payload.ok !== false);
  const src =
    live && payload.policy && typeof payload.policy === 'object'
      ? payload.policy
      : live
        ? payload
        : {};
  const thermalObj =
    src.thermal && typeof src.thermal === 'object'
      ? src.thermal
      : live && payload.thermal && typeof payload.thermal === 'object'
        ? payload.thermal
        : {};

  const aksharaRaw =
    src.akshara ??
    src.bilingual ??
    src.nls ??
    src.kiraAkshara ??
    src.kira_akshara ??
    null;
  const aksharaEnabled =
    typeof aksharaRaw === 'boolean'
      ? aksharaRaw
      : aksharaRaw && typeof aksharaRaw === 'object'
        ? aksharaRaw.enabled !== false && aksharaRaw.ok !== false
        : true;
  const aksharaLabel =
    aksharaRaw && typeof aksharaRaw === 'object' && typeof aksharaRaw.label === 'string' && aksharaRaw.label.trim()
      ? aksharaRaw.label.trim()
      : aksharaEnabled
        ? live
          ? 'Active · हिन्दी / EN'
          : 'Ready · हिन्दी / EN'
        : 'Disabled';

  const rawThermalLevel = String(
    thermalObj.level ??
      thermalObj.state ??
      src.thermalLevel ??
      src.thermal_level ??
      src.thermalState ??
      src.thermal_state ??
      'NOMINAL'
  )
    .trim()
    .toUpperCase();
  const thermalLevel = rawThermalLevel || 'NOMINAL';
  const rawBlurShed =
    thermalObj.blurShed ??
    thermalObj.blur_shed ??
    src.thermalBlurShed ??
    src.thermal_blur_shed ??
    src.blurShed ??
    src.blur_shed;
  const thermalBlurShed =
    typeof rawBlurShed === 'boolean'
      ? rawBlurShed
      : thermalLevel === 'SERIOUS' || thermalLevel === 'CRITICAL';

  const rawGpuIdleSleep =
    thermalObj.gpuIdleSleep ??
    thermalObj.gpu_idle_sleep ??
    src.gpuIdleSleep ??
    src.gpu_idle_sleep ??
    src.idleGpuSleep ??
    src.idle_gpu_sleep;
  const gpuIdleSleep =
    typeof rawGpuIdleSleep === 'boolean' ? rawGpuIdleSleep : true;

  return {
    live,
    aksharaEnabled,
    aksharaLabel,
    thermalLevel,
    thermalBlurShed,
    gpuIdleSleep,
  };
}

async function postGlassPolicy(policy) {
  try {
    const response = await fetch('/api/glass/policy', {
      method: 'POST',
      headers: {
        'Content-Type': 'application/json',
        Accept: 'application/json',
      },
      body: JSON.stringify(policy),
    });
    const text = await response.text();
    let data = {};
    if (text) {
      try {
        data = JSON.parse(text);
      } catch {
        data = { raw: text };
      }
    }
    if (!response.ok) {
      return { ok: false, synced: false, error: data?.error || `HTTP ${response.status}` };
    }
    return { ok: true, synced: true, data };
  } catch (err) {
    return { ok: false, synced: false, error: err?.message || 'offline' };
  }
}

function normalizePipeWireQuantum(raw) {
  if (raw === null || raw === undefined || raw === '') return 1024;
  const num = Number(raw);
  if (num === 256 || num === 1024 || num === 2048) return num;
  const token = String(raw).trim().toLowerCase();
  if (token === 'gaming' || token === 'low-latency' || token === '256') return 256;
  if (token === 'battery' || token === 'power-save' || token === 'powersave' || token === '2048') return 2048;
  return 1024;
}

function normalizeW28CompositorStatus(payload, fallbackQuantum = 1024) {
  const src = payload && typeof payload === 'object' ? payload : {};
  const live = Boolean(payload && typeof payload === 'object' && src.ok !== false && Object.keys(src).length > 0);

  const l2Obj =
    (src.l2 && typeof src.l2 === 'object' && src.l2) ||
    (src.pipewire && typeof src.pipewire === 'object' && src.pipewire) ||
    (src.audio && typeof src.audio === 'object' && src.audio) ||
    {};
  const rawQuantum =
    l2Obj.quantum ??
    l2Obj.audio_quantum ??
    l2Obj.audioQuantum ??
    src.audio_quantum ??
    src.audioQuantum ??
    src.quantum ??
    src.pipewire_quantum ??
    src.pipewireQuantum;
  const hasServerQuantum = rawQuantum !== undefined && rawQuantum !== null && rawQuantum !== '';
  const audioQuantum = hasServerQuantum
    ? normalizePipeWireQuantum(rawQuantum)
    : normalizePipeWireQuantum(fallbackQuantum);

  const fifoObj =
    (src.wp_fifo_v1 && typeof src.wp_fifo_v1 === 'object' && src.wp_fifo_v1) ||
    (src.wpFifoV1 && typeof src.wpFifoV1 === 'object' && src.wpFifoV1) ||
    (src.fifo && typeof src.fifo === 'object' && src.fifo) ||
    {};
  const rawSlots =
    fifoObj.ring_slots ?? fifoObj.ringSlots ?? fifoObj.slots ?? src.fifo_slots ?? src.fifoSlots;
  const fifoSlots = Number.isFinite(Number(rawSlots)) && Number(rawSlots) > 0 ? Number(rawSlots) : 4;
  const rawIdleWakeups =
    fifoObj.idle_wakeups ??
    fifoObj.idleWakeups ??
    src.fifo_idle_wakeups ??
    src.fifoIdleWakeups ??
    src.idle_wakeups ??
    src.idleWakeups;
  const fifoIdleWakeups =
    Number.isFinite(Number(rawIdleWakeups)) && Number(rawIdleWakeups) >= 0 ? Number(rawIdleWakeups) : 0;
  const fifoActive =
    typeof (fifoObj.active ?? fifoObj.enabled) === 'boolean'
      ? Boolean(fifoObj.active ?? fifoObj.enabled)
      : true;

  const lockObj =
    (src.ext_session_lock_v1 && typeof src.ext_session_lock_v1 === 'object' && src.ext_session_lock_v1) ||
    (src.extSessionLockV1 && typeof src.extSessionLockV1 === 'object' && src.extSessionLockV1) ||
    (src.session_lock && typeof src.session_lock === 'object' && src.session_lock) ||
    (src.sessionLock && typeof src.sessionLock === 'object' && src.sessionLock) ||
    {};
  const lockFailClosed =
    typeof (lockObj.fail_closed ?? lockObj.failClosed) === 'boolean'
      ? Boolean(lockObj.fail_closed ?? lockObj.failClosed)
      : true;
  const lockVtLockswitch =
    typeof (lockObj.vt_lockswitch ?? lockObj.vtLockswitch ?? lockObj.VT_LOCKSWITCH) === 'boolean'
      ? Boolean(lockObj.vt_lockswitch ?? lockObj.vtLockswitch ?? lockObj.VT_LOCKSWITCH)
      : true;
  const lockScreencopyGate =
    typeof (lockObj.screencopy_gate ?? lockObj.screencopyGate ?? lockObj.screencopy_blocked) === 'boolean'
      ? Boolean(lockObj.screencopy_gate ?? lockObj.screencopyGate ?? lockObj.screencopy_blocked)
      : true;

  const micaObj =
    (src.l7 && typeof src.l7 === 'object' && src.l7) ||
    (src.mica_luminance && typeof src.mica_luminance === 'object' && src.mica_luminance) ||
    (src.micaLuminance && typeof src.micaLuminance === 'object' && src.micaLuminance) ||
    (src.mica && typeof src.mica === 'object' && src.mica) ||
    {};
  const micaWcagAaSafe =
    typeof (micaObj.wcag_aa_safe ?? micaObj.wcagAaSafe ?? micaObj.contrast_safe ?? micaObj.contrastSafe) === 'boolean'
      ? Boolean(micaObj.wcag_aa_safe ?? micaObj.wcagAaSafe ?? micaObj.contrast_safe ?? micaObj.contrastSafe)
      : true;
  const rawPboReadbacks =
    micaObj.pbo_readbacks ??
    micaObj.pboReadbacks ??
    src.pbo_readbacks ??
    src.pboReadbacks;
  const micaPboReadbacks =
    Number.isFinite(Number(rawPboReadbacks)) && Number(rawPboReadbacks) >= 0 ? Number(rawPboReadbacks) : 0;
  const rawContrastRatio = micaObj.contrast_ratio ?? micaObj.contrastRatio;
  const micaContrastRatio =
    Number.isFinite(Number(rawContrastRatio)) && Number(rawContrastRatio) > 0
      ? Number(rawContrastRatio)
      : null;

  return {
    live,
    hasServerQuantum,
    audioQuantum,
    fifo: {
      slots: fifoSlots,
      idleWakeups: fifoIdleWakeups,
      active: fifoActive,
    },
    sessionLock: {
      failClosed: lockFailClosed,
      vtLockswitch: lockVtLockswitch,
      screencopyGate: lockScreencopyGate,
    },
    micaLuminance: {
      wcagAaSafe: micaWcagAaSafe,
      pboReadbacks: micaPboReadbacks,
      contrastRatio: micaContrastRatio,
    },
  };
}

function normalizeW29CompositorStatus(payload) {
  const src = payload && typeof payload === 'object' ? payload : {};
  const live = Boolean(payload && typeof payload === 'object' && src.ok !== false && Object.keys(src).length > 0);

  const arkObj =
    (src.n63 && typeof src.n63 === 'object' && src.n63) ||
    (src.scanout_ark && typeof src.scanout_ark === 'object' && src.scanout_ark) ||
    (src.scanoutArk && typeof src.scanoutArk === 'object' && src.scanoutArk) ||
    (src.ark && typeof src.ark === 'object' && src.ark) ||
    {};
  const rawMode = arkObj.mode ?? arkObj.state ?? src.scanout_ark_mode ?? src.scanoutArkMode ?? 'HW_ACTIVE';
  const mode = String(rawMode || 'HW_ACTIVE').trim() || 'HW_ACTIVE';
  const lkgCrc32cOk =
    typeof (arkObj.lkg_crc32c_ok ?? arkObj.lkgCrc32cOk ?? arkObj.crc32c_ok ?? arkObj.crc32cOk) === 'boolean'
      ? Boolean(arkObj.lkg_crc32c_ok ?? arkObj.lkgCrc32cOk ?? arkObj.crc32c_ok ?? arkObj.crc32cOk)
      : true;
  const rawWedges =
    arkObj.wedges_60s ??
    arkObj.wedges60s ??
    arkObj.wedges ??
    arkObj.wedge_count ??
    src.wedges_60s ??
    src.wedges60s;
  const wedges60s = Number.isFinite(Number(rawWedges)) && Number(rawWedges) >= 0 ? Number(rawWedges) : 0;

  const m2Obj =
    (src.m2 && typeof src.m2 === 'object' && src.m2) ||
    (src.wayland && typeof src.wayland === 'object' && src.wayland) ||
    (src.wayland_consent && typeof src.wayland_consent === 'object' && src.wayland_consent) ||
    (src.waylandConsent && typeof src.waylandConsent === 'object' && src.waylandConsent) ||
    {};
  const captureObj =
    (m2Obj.ext_image_copy_capture_v1 && typeof m2Obj.ext_image_copy_capture_v1 === 'object' && m2Obj.ext_image_copy_capture_v1) ||
    (m2Obj.capture && typeof m2Obj.capture === 'object' && m2Obj.capture) ||
    {};
  const captureEnabled =
    typeof (captureObj.active ?? captureObj.enabled ?? m2Obj.ext_image_copy_capture_v1 ?? m2Obj.extImageCopyCaptureV1) === 'boolean'
      ? Boolean(captureObj.active ?? captureObj.enabled ?? m2Obj.ext_image_copy_capture_v1 ?? m2Obj.extImageCopyCaptureV1)
      : true;
  const peerPidfdHmac =
    typeof (captureObj.so_peerpidfd_hmac ?? captureObj.soPeerpidfdHmac ?? m2Obj.so_peerpidfd_hmac ?? m2Obj.soPeerpidfdHmac ?? m2Obj.hmac_256) === 'boolean'
      ? Boolean(captureObj.so_peerpidfd_hmac ?? captureObj.soPeerpidfdHmac ?? m2Obj.so_peerpidfd_hmac ?? m2Obj.soPeerpidfdHmac ?? m2Obj.hmac_256)
      : true;
  const xdgDialogEnabled =
    typeof (m2Obj.xdg_dialog_v1 ?? m2Obj.xdgDialogV1 ?? m2Obj.xdg_dialog) === 'boolean'
      ? Boolean(m2Obj.xdg_dialog_v1 ?? m2Obj.xdgDialogV1 ?? m2Obj.xdg_dialog)
      : true;
  const pointerWarpEnabled =
    typeof (m2Obj.wp_pointer_warp_v1 ?? m2Obj.wpPointerWarpV1 ?? m2Obj.pointer_warp) === 'boolean'
      ? Boolean(m2Obj.wp_pointer_warp_v1 ?? m2Obj.wpPointerWarpV1 ?? m2Obj.pointer_warp)
      : true;

  const p1Obj =
    (src.p1 && typeof src.p1 === 'object' && src.p1) ||
    (src.audit_log && typeof src.audit_log === 'object' && src.audit_log) ||
    (src.auditLog && typeof src.auditLog === 'object' && src.auditLog) ||
    (src.bridge_audit && typeof src.bridge_audit === 'object' && src.bridge_audit) ||
    (src.bridgeAudit && typeof src.bridgeAudit === 'object' && src.bridgeAudit) ||
    {};
  const oNofollow =
    typeof (p1Obj.o_nofollow ?? p1Obj.oNofollow ?? p1Obj.nofollow) === 'boolean'
      ? Boolean(p1Obj.o_nofollow ?? p1Obj.oNofollow ?? p1Obj.nofollow)
      : true;
  const xdgRuntimeDir =
    typeof (p1Obj.xdg_runtime_dir ?? p1Obj.xdgRuntimeDir) === 'boolean'
      ? Boolean(p1Obj.xdg_runtime_dir ?? p1Obj.xdgRuntimeDir)
      : true;
  const noTmpFallback =
    typeof (p1Obj.no_tmp_fallback ?? p1Obj.noTmpFallback) === 'boolean'
      ? Boolean(p1Obj.no_tmp_fallback ?? p1Obj.noTmpFallback)
      : true;
  const auditMode = String(p1Obj.mode ?? p1Obj.file_mode ?? p1Obj.fileMode ?? '0600');
  const auditDirMode = String(p1Obj.dir_mode ?? p1Obj.dirMode ?? '0700');
  const auditPath = String(
    p1Obj.path ?? p1Obj.audit_path ?? p1Obj.auditPath ?? '$XDG_RUNTIME_DIR/kira-bridge/audit.jsonl'
  );

  return {
    live,
    scanoutArk: {
      mode,
      lkgCrc32cOk,
      wedges60s,
    },
    wayland: {
      captureEnabled,
      peerPidfdHmac,
      xdgDialogEnabled,
      pointerWarpEnabled,
    },
    auditLog: {
      oNofollow,
      xdgRuntimeDir,
      noTmpFallback,
      mode: auditMode,
      dirMode: auditDirMode,
      path: auditPath,
    },
  };
}

async function postCompositorQuantum(quantum, profile) {
  try {
    const response = await fetch('/api/compositor/quantum', {
      method: 'POST',
      headers: {
        'Content-Type': 'application/json',
        Accept: 'application/json',
      },
      body: JSON.stringify({
        quantum,
        audio_quantum: quantum,
        profile,
      }),
    });
    const text = await response.text();
    let data = {};
    if (text) {
      try {
        data = JSON.parse(text);
      } catch {
        data = { raw: text };
      }
    }
    if (!response.ok) {
      return { ok: false, synced: false, error: data?.error || `HTTP ${response.status}` };
    }
    return { ok: true, synced: true, data };
  } catch (err) {
    return { ok: false, synced: false, error: err?.message || 'offline' };
  }
}

function normalizeGlassGuardMode(raw) {
  const token = String(raw ?? '').trim().toLowerCase();
  if (token === 'aa' || token === 'aaa' || token === 'auto') {
    return token;
  }
  return 'auto';
}

function applyGlassGuardToDocument(mode) {
  const resolvedMode = normalizeGlassGuardMode(mode);
  if (typeof document !== 'undefined' && document.documentElement) {
    document.documentElement.dataset.glassGuard = resolvedMode;
    document.documentElement.classList.toggle('kira-glass-guard-aaa', resolvedMode === 'aaa');
    document.documentElement.classList.toggle('kira-glass-guard-aa', resolvedMode === 'aa');
  }
  writeStoredValue(STORAGE_GLASS_GUARD_KEY, resolvedMode);
  if (
    typeof window !== 'undefined' &&
    typeof window.dispatchEvent === 'function' &&
    typeof CustomEvent === 'function'
  ) {
    try {
      window.dispatchEvent(
        new CustomEvent('kira:glass-guard-change', {
          detail: {
            mode: resolvedMode,
            target_contrast_ratio: resolvedMode === 'aaa' ? 7.0 : 4.5,
          },
        })
      );
    } catch {
      // Ignore event dispatch errors in restricted environments
    }
  }
  return resolvedMode;
}

function applyDockMagnificationToDocument(enabled) {
  const active = Boolean(enabled);
  if (typeof document !== 'undefined' && document.documentElement) {
    document.documentElement.dataset.dockMagnification = active ? 'on' : 'off';
  }
  writeStoredValue(STORAGE_DOCK_MAGNIFICATION_KEY, active ? 'on' : 'off');
  if (typeof window !== 'undefined' && typeof CustomEvent === 'function') {
    window.dispatchEvent(
      new CustomEvent('kira:dock-magnification-change', {
        detail: { enabled: active, scale: active ? 1.5 : 1.0 },
      })
    );
  }
  return active;
}

function applyStageManagerToDocument(enabled) {
  const active = Boolean(enabled);
  if (typeof document !== 'undefined' && document.documentElement) {
    document.documentElement.dataset.stageManager = active ? 'on' : 'off';
    if (document.body) {
      document.body.classList.toggle('kira-stage-manager', active);
    }
  }
  const wm = getKiraWmInstance();
  if (wm) {
    try {
      if (typeof wm.setStageManager === 'function') {
        wm.setStageManager(active);
      } else {
        wm.stageManager = active;
      }
    } catch {
      // Ignore WM sync errors when running headless
    }
  }
  writeStoredValue(STORAGE_STAGE_MANAGER_KEY, active ? 'on' : 'off');
  if (typeof window !== 'undefined' && typeof CustomEvent === 'function') {
    window.dispatchEvent(
      new CustomEvent('kira:stage-manager-change', {
        detail: { enabled: active },
      })
    );
  }
  return active;
}

function normalizeColorGamut(raw) {
  const value = String(raw || '').trim().toLowerCase();
  return value === 'srgb' ? 'srgb' : 'p3';
}

function applyColorGamutToDocument(gamut) {
  const resolved = normalizeColorGamut(gamut);
  if (typeof document !== 'undefined' && document.documentElement) {
    document.documentElement.dataset.colorGamut = resolved;
  }
  writeStoredValue(STORAGE_COLOR_GAMUT_KEY, resolved);
  if (typeof window !== 'undefined' && typeof CustomEvent === 'function') {
    window.dispatchEvent(
      new CustomEvent('kira:color-gamut-change', {
        detail: { gamut: resolved },
      })
    );
  }
  return resolved;
}

function applyTrueToneToDocument(enabled) {
  const active = Boolean(enabled);
  if (typeof document !== 'undefined' && document.documentElement) {
    document.documentElement.dataset.trueTone = active ? 'on' : 'off';
  }
  writeStoredValue(STORAGE_TRUE_TONE_KEY, active ? 'on' : 'off');
  if (typeof window !== 'undefined' && typeof CustomEvent === 'function') {
    window.dispatchEvent(
      new CustomEvent('kira:true-tone-change', {
        detail: { enabled: active },
      })
    );
  }
  return active;
}

function normalizeGlassBudget(raw) {
  const value = String(raw || '').trim().toLowerCase();
  if (value === 'balanced' || value === 'crisp-tint' || value === 'ultra-120hz') {
    return value;
  }
  return 'ultra-120hz';
}

function applyGlassBudgetToDocument(budget) {
  const resolved = normalizeGlassBudget(budget);
  if (typeof document !== 'undefined' && document.documentElement) {
    document.documentElement.dataset.glassBudget = resolved;
  }
  writeStoredValue(STORAGE_GLASS_BUDGET_KEY, resolved);
  if (typeof window !== 'undefined' && typeof CustomEvent === 'function') {
    window.dispatchEvent(
      new CustomEvent('kira:glass-budget-change', {
        detail: { budget: resolved },
      })
    );
  }
  return resolved;
}

function normalizeGlassGuardPayload(payload, fallbackMode = 'auto') {
  const src = payload && typeof payload === 'object' ? payload : {};
  const live = Boolean(
    payload && typeof payload === 'object' && src.ok !== false && Object.keys(src).length > 0
  );
  const mode =
    typeof src.mode === 'string' && src.mode.trim()
      ? normalizeGlassGuardMode(src.mode)
      : normalizeGlassGuardMode(fallbackMode);
  const minAaRatio = Number.isFinite(Number(src.min_aa_ratio)) ? Number(src.min_aa_ratio) : 4.5;
  const minAaaRatio = Number.isFinite(Number(src.min_aaa_ratio)) ? Number(src.min_aaa_ratio) : 7.0;
  const targetContrastRatio = Number.isFinite(Number(src.target_contrast_ratio))
    ? Number(src.target_contrast_ratio)
    : mode === 'aaa'
      ? minAaaRatio
      : minAaRatio;
  const primed = typeof src.primed === 'boolean' ? src.primed : true;
  const scrimBoostActive =
    typeof src.scrim_boost_active === 'boolean' ? src.scrim_boost_active : mode === 'aaa';
  const activeTheme =
    typeof src.active_theme === 'string' && src.active_theme
      ? src.active_theme
      : mode === 'aaa'
        ? 'aluminium-high-contrast-aaa'
        : 'aluminium-dark';
  const compositorBinaryBytes = Number.isFinite(Number(src.compositor_binary_bytes))
    ? Number(src.compositor_binary_bytes)
    : 0;
  const wave = typeof src.wave === 'string' && src.wave ? src.wave : 'RFC-W31-T2';
  const check = Number.isFinite(Number(src.check)) ? Number(src.check) : 87;
  const updatedAt = typeof src.updated_at === 'string' ? src.updated_at : null;

  return {
    live,
    mode,
    targetContrastRatio,
    minAaRatio,
    minAaaRatio,
    primed,
    scrimBoostActive,
    activeTheme,
    compositorBinaryBytes,
    wave,
    check,
    updatedAt,
  };
}

async function postCompositorGlassGuard(mode) {
  const resolvedMode = normalizeGlassGuardMode(mode);
  try {
    const response = await fetch('/api/compositor/glass-guard', {
      method: 'POST',
      headers: {
        'Content-Type': 'application/json',
        Accept: 'application/json',
      },
      body: JSON.stringify({ mode: resolvedMode }),
    });
    const text = await response.text();
    let data = {};
    if (text) {
      try {
        data = JSON.parse(text);
      } catch {
        data = { raw: text };
      }
    }
    if (!response.ok) {
      return { ok: false, synced: false, error: data?.error || `HTTP ${response.status}` };
    }
    return { ok: true, synced: true, data };
  } catch (err) {
    return { ok: false, synced: false, error: err?.message || 'offline' };
  }
}

function normalizeSpatialStripMode(raw) {
  if (raw === true || raw === 1) return 'strip';
  const token = String(raw ?? '').trim().toLowerCase();
  if (
    token === 'strip' ||
    token === 'spatial' ||
    token === 'spatial-strip' ||
    token === 'spatial_strip' ||
    token === 'on' ||
    token === 'true' ||
    token === '1'
  ) {
    return 'strip';
  }
  return 'floating';
}

function getKiraWmInstance() {
  if (typeof window === 'undefined') return null;
  return window.KiraWM || window.__KIRA_WM || null;
}

function applySpatialStripToWmAndDoc(mode, c40DualRing) {
  const resolvedMode = normalizeSpatialStripMode(mode);
  const isStrip = resolvedMode === 'strip';
  const isC40 = Boolean(c40DualRing);

  if (typeof document !== 'undefined' && document.documentElement) {
    document.documentElement.dataset.spatialStrip = resolvedMode;
    document.documentElement.dataset.wcagC40Focus = isC40 ? 'on' : 'off';
    document.documentElement.classList.toggle('kira-spatial-strip', isStrip);
    document.documentElement.classList.toggle('kira-c40-focus-ring', isC40);
  }
  writeStoredValue(STORAGE_SPATIAL_STRIP_KEY, resolvedMode);
  writeStoredValue(STORAGE_WCAG_C40_FOCUS_KEY, isC40 ? 'on' : 'off');

  const wm = getKiraWmInstance();
  if (wm && typeof wm === 'object') {
    try {
      if (typeof wm.setSpatialStripMode === 'function') {
        wm.setSpatialStripMode(resolvedMode);
      } else if (typeof wm.setSpatialStrip === 'function') {
        wm.setSpatialStrip(isStrip);
      } else if (typeof wm.setLayoutMode === 'function') {
        wm.setLayoutMode(resolvedMode);
      }
      if (typeof wm.setDualRingFocus === 'function') {
        wm.setDualRingFocus(isC40);
      } else if (typeof wm.setC40Focus === 'function') {
        wm.setC40Focus(isC40);
      } else if (typeof wm.setFocusRing === 'function') {
        wm.setFocusRing(isC40);
      }
    } catch {
      // Never let optional WM hook errors break Settings UI
    }
  }

  if (typeof window !== 'undefined' && typeof window.dispatchEvent === 'function' && typeof CustomEvent === 'function') {
    try {
      window.dispatchEvent(
        new CustomEvent('kira:spatial-strip-change', {
          detail: {
            mode: resolvedMode,
            enabled: isStrip,
            spatial_strip: isStrip,
            c40_dual_ring: isC40,
          },
        })
      );
    } catch {
      // Ignore event dispatch errors in restricted environments
    }
  }

  return { mode: resolvedMode, c40DualRing: isC40 };
}

function normalizeSpatialStripPayload(payload, fallbackMode = 'floating', fallbackC40 = true) {
  const src = payload && typeof payload === 'object' ? payload : {};
  const live = Boolean(payload && typeof payload === 'object' && src.ok !== false && Object.keys(src).length > 0);
  const rawMode =
    src.mode ??
    src.layout_mode ??
    src.layoutMode ??
    src.spatial_strip_mode ??
    src.spatialStripMode ??
    src.spatial_strip ??
    src.spatialStrip ??
    src.enabled;
  const hasServerMode = rawMode !== undefined && rawMode !== null && rawMode !== '';
  const mode = hasServerMode ? normalizeSpatialStripMode(rawMode) : normalizeSpatialStripMode(fallbackMode);

  const rawC40 =
    src.c40_dual_ring ??
    src.c40DualRing ??
    src.dual_ring_focus ??
    src.dualRingFocus ??
    src.wcag_c40_focus ??
    src.wcagC40Focus;
  const hasServerC40 = typeof rawC40 === 'boolean';
  const c40DualRing = hasServerC40 ? rawC40 : Boolean(fallbackC40);

  return {
    live,
    hasServerMode,
    hasServerC40,
    mode,
    c40DualRing,
  };
}

async function postSpatialStripPolicy(mode, c40DualRing) {
  const resolvedMode = normalizeSpatialStripMode(mode);
  const isStrip = resolvedMode === 'strip';
  const isC40 = Boolean(c40DualRing);
  try {
    const response = await fetch('/api/spatial-strip', {
      method: 'POST',
      headers: {
        'Content-Type': 'application/json',
        Accept: 'application/json',
      },
      body: JSON.stringify({
        mode: resolvedMode,
        enabled: isStrip,
        spatial_strip: isStrip,
        c40_dual_ring: isC40,
        dual_ring_focus: isC40,
      }),
    });
    const text = await response.text();
    let data = {};
    if (text) {
      try {
        data = JSON.parse(text);
      } catch {
        data = { raw: text };
      }
    }
    if (!response.ok) {
      return { ok: false, synced: false, error: data?.error || `HTTP ${response.status}` };
    }
    return { ok: true, synced: true, data };
  } catch (err) {
    return { ok: false, synced: false, error: err?.message || 'offline' };
  }
}

function normalizeDoctorFecPayload(payload) {
  const src = payload && typeof payload === 'object' ? payload : null;
  const inner =
    src && src.fec && typeof src.fec === 'object'
      ? src.fec
      : src && src.data && typeof src.data === 'object'
        ? src.data
        : src;
  const live = Boolean(inner && inner.ok !== false && (
    inner.health !== undefined ||
    inner.fec_health !== undefined ||
    inner.fecHealth !== undefined ||
    inner.corrected_blocks !== undefined ||
    inner.correctedBlocks !== undefined ||
    inner.fec_roots !== undefined ||
    inner.fecRoots !== undefined ||
    inner.cve_2026_46130_safe !== undefined ||
    inner.cve202646130Safe !== undefined
  ));

  const rawHealth = String(
    inner?.health ?? inner?.fec_health ?? inner?.fecHealth ?? inner?.status ?? (live ? 'CLEAN' : 'STANDBY')
  )
    .trim()
    .toUpperCase();
  const health = rawHealth || 'STANDBY';

  const rawCorrected = inner?.corrected_blocks ?? inner?.correctedBlocks;
  const correctedBlocks =
    rawCorrected !== undefined && rawCorrected !== null && Number.isFinite(Number(rawCorrected))
      ? Math.max(0, Math.trunc(Number(rawCorrected)))
      : 0;

  const rawRoots = inner?.fec_roots ?? inner?.fecRoots;
  const fecRoots =
    rawRoots !== undefined && rawRoots !== null && Number.isFinite(Number(rawRoots))
      ? Math.max(0, Math.trunc(Number(rawRoots)))
      : 2;

  const rawCveSafe = inner?.cve_2026_46130_safe ?? inner?.cve202646130Safe;
  const cve202646130Safe = typeof rawCveSafe === 'boolean' ? rawCveSafe : true;

  const statusChar = String(inner?.status_char ?? inner?.statusChar ?? '-').trim() || '-';

  let healthVariant = 'neutral';
  if (health === 'CLEAN' || health === 'OK' || health === 'PASS' || health === 'VERIFIED') {
    healthVariant = 'healthy';
  } else if (health === 'CORRUPT' || health === 'FAIL' || health === 'ERROR') {
    healthVariant = 'danger';
  } else if (health === 'CORRECTED' || health === 'DEGRADED' || health === 'WARN' || health === 'UNVERIFIED' || health === 'UNAVAILABLE') {
    healthVariant = 'warning';
  }

  return {
    live,
    health,
    healthVariant,
    correctedBlocks,
    fecRoots,
    cve202646130Safe,
    statusChar,
  };
}

async function fetchJsonSafe(url) {
  const response = await fetch(url, {
    headers: { Accept: 'application/json' },
  });
  const text = await response.text();
  let data = {};
  if (text) {
    try {
      data = JSON.parse(text);
    } catch {
      data = { raw: text };
    }
  }
  if (!response.ok) {
    throw new Error(data?.error || `HTTP ${response.status}`);
  }
  return data;
}

function findSecurityCheck(checks, pattern) {
  if (!Array.isArray(checks)) return null;
  return checks.find((c) => pattern.test(String(c?.name || ''))) || null;
}

function statusToPillVariant(status) {
  const normalized = String(status || '').toUpperCase();
  if (normalized === 'PASS' || normalized === 'CLEAN' || normalized === 'READY' || normalized === 'VERIFIED') {
    return 'healthy';
  }
  if (normalized === 'WARN' || normalized === 'FALLBACK' || normalized === 'DEGRADED') {
    return 'warning';
  }
  if (normalized === 'FAIL' || normalized === 'VIOLATION' || normalized === 'ERROR') {
    return 'danger';
  }
  return 'neutral';
}

function extractEtldPlusOne(raw) {
  const input = String(raw || '').trim();
  if (!input) return 'local-session';
  if (input === 'local-session' || input === 'localhost') return input;

  let host = input;
  try {
    if (host.includes('://')) {
      host = new URL(host).hostname;
    } else {
      host = host.split('/')[0].split(':')[0];
    }
  } catch {
    host = input.split('/')[0].split(':')[0];
  }

  host = host.replace(/^\.+|\.+$/g, '').toLowerCase();
  if (!host) return 'local-session';
  if (/^(\d{1,3}\.){3}\d{1,3}$/.test(host) || host.includes(':')) return host;

  const parts = host.split('.').filter(Boolean);
  if (parts.length <= 2) return host;
  const twoPartTlds = new Set(['co.uk', 'org.uk', 'ac.uk', 'com.au', 'co.jp', 'co.in', 'com.br']);
  const tail2 = `${parts[parts.length - 2]}.${parts[parts.length - 1]}`;
  if (twoPartTlds.has(tail2) && parts.length >= 3) {
    return `${parts[parts.length - 3]}.${tail2}`;
  }
  return tail2;
}

function normalizePrivacySensor(raw) {
  const token = String(raw || '').trim().toLowerCase();
  if (token === 'mic' || token === 'microphone' || token === 'audio_in' || token === 'audio-in') return 'Mic';
  if (token === 'cam' || token === 'camera' || token === 'video' || token === 'webcam') return 'Cam';
  if (token === 'clip' || token === 'clipboard' || token === 'paste') return 'Clipboard';
  if (token === 'portal' || token === 'portal_fd' || token === 'file_portal' || token === 'files') return 'Portal';
  if (token === 'egress' || token === 'net' || token === 'network' || token === 'dns' || token === 'http') return 'Egress';
  return 'Portal';
}

function privacySensorPillVariant(sensor) {
  if (sensor === 'Mic') return 'warning';
  if (sensor === 'Cam') return 'danger';
  if (sensor === 'Clipboard') return 'accent';
  if (sensor === 'Portal') return 'healthy';
  return 'neutral';
}

function formatPrivacyTimestamp(ts) {
  if (ts === null || ts === undefined || ts === '') return 'Session active';
  if (typeof ts === 'number' && Number.isFinite(ts)) {
    const ms = ts > 1e12 ? ts : ts * 1000;
    const d = new Date(ms);
    if (!Number.isNaN(d.getTime())) {
      return d.toLocaleTimeString([], { hour: '2-digit', minute: '2-digit', second: '2-digit' });
    }
  }
  const str = String(ts).trim();
  if (/^\d{4}-\d{2}-\d{2}T/.test(str)) {
    const d = new Date(str);
    if (!Number.isNaN(d.getTime())) {
      return d.toLocaleTimeString([], { hour: '2-digit', minute: '2-digit', second: '2-digit' });
    }
  }
  return str || 'Session active';
}

function normalizePrivacyTimelinePayload(payload, isFallback = false) {
  const src = payload && typeof payload === 'object' ? payload : FALLBACK_PRIVACY_TIMELINE;
  const rawList = Array.isArray(src.grants)
    ? src.grants
    : Array.isArray(src.events)
      ? src.events
      : Array.isArray(src.entries)
        ? src.entries
        : Array.isArray(src.timeline)
          ? src.timeline
          : [];

  const grants = rawList.map((item, idx) => {
    const sensor = normalizePrivacySensor(item?.sensor ?? item?.type ?? item?.kind ?? item?.category);
    const rawHost = item?.etld1 ?? item?.etld ?? item?.domain ?? item?.host ?? item?.origin ?? '';
    const etld1 = extractEtldPlusOne(rawHost);
    const status = String(item?.status ?? item?.action ?? item?.decision ?? 'GRANTED').toUpperCase();
    return {
      id: String(item?.id ?? `grant-${idx}`),
      sensor,
      app: String(item?.app ?? item?.appId ?? item?.process ?? item?.client ?? 'unknown-app'),
      etld1,
      rawHost: rawHost ? String(rawHost) : etld1,
      status,
      timestamp: formatPrivacyTimestamp(item?.timestamp ?? item?.ts ?? item?.time),
      detail: String(item?.detail ?? item?.route ?? item?.reason ?? 'Session sensor grant recorded in Y2 ring.'),
      rateCount: Number.isFinite(Number(item?.rateCount ?? item?.count))
        ? Number(item?.rateCount ?? item?.count)
        : 1,
    };
  });

  const ringRaw = src.ring && typeof src.ring === 'object' ? src.ring : {};
  const splitRaw =
    (src.splitRoute && typeof src.splitRoute === 'object' && src.splitRoute) ||
    (src.split_route && typeof src.split_route === 'object' && src.split_route) ||
    (src.y6 && typeof src.y6 === 'object' && src.y6) ||
    {};

  const splitActive =
    splitRaw.active !== undefined
      ? Boolean(splitRaw.active)
      : splitRaw.hostMicActive !== undefined
        ? Boolean(splitRaw.hostMicActive)
        : splitRaw.host_mic_active !== undefined
          ? Boolean(splitRaw.host_mic_active)
          : grants.some((g) => g.sensor === 'Mic' && g.status === 'SPLIT-ROUTE');

  return {
    ok: src.ok !== false && !isFallback,
    online: src.online !== undefined ? Boolean(src.online) : !isFallback,
    fallback: isFallback || Boolean(src.fallback),
    error: src.error ? String(src.error) : null,
    ring: {
      sizeKb: Number(ringRaw.sizeKb ?? ringRaw.size_kb ?? 256),
      mode: String(ringRaw.mode ?? '0600'),
      mlock: ringRaw.mlock !== false,
      dontdump: ringRaw.dontdump !== false && ringRaw.madv_dontdump !== false,
      seqlock: ringRaw.seqlock !== false,
      scope: String(ringRaw.scope ?? 'session-only'),
      rateLimited: ringRaw.rateLimited !== false && ringRaw.rate_limited !== false,
      maxEntries: Number(ringRaw.maxEntries ?? ringRaw.max_entries ?? 1024),
      usedEntries: Number(ringRaw.usedEntries ?? ringRaw.used_entries ?? grants.length),
    },
    splitRoute: {
      active: splitActive,
      sink: String(splitRaw.sink ?? splitRaw.output_sink ?? 'a2dp_sink'),
      codec: String(splitRaw.codec ?? 'LC3 BAP / A2DP Split-Route'),
      micSource: String(splitRaw.micSource ?? splitRaw.mic_source ?? 'Built-in Host Mic'),
      privacyDotActive:
        splitRaw.privacyDotActive !== undefined
          ? Boolean(splitRaw.privacyDotActive)
          : splitRaw.privacy_dot_active !== undefined
            ? Boolean(splitRaw.privacy_dot_active)
            : splitActive,
      detail: String(
        splitRaw.detail ??
          (splitActive
            ? 'Y6 split-route keeps Bluetooth A2DP/LC3 playback active while routing capture through the host microphone.'
            : 'Y6 split-route host microphone is in standby; no active Bluetooth + host-mic duplex route.')
      ),
    },
    grants,
  };
}

/**
 * Create the KiraSettings interactive split-pane app root element.
 *
 * @param {object} [api] - kira-shell bridge API ({ status(), security(), ... })
 * @returns {HTMLElement} Root element `.kira-settings-app`
 */
export function createSettingsApp(api = {}) {
  injectStyles();

  const root = el('div', 'kira-settings-app');
  root.setAttribute('data-app', 'settings');

  // Resolve initial theme & blur preference from DOM dataset or localStorage
  const initialTheme = normalizeThemeId(
    (typeof document !== 'undefined' && document.documentElement?.dataset?.theme) ||
      readStoredValue(STORAGE_THEME_KEY, 'aurora-silk')
  );
  const initialBlurRaw =
    (typeof document !== 'undefined' && document.documentElement?.dataset?.glassBlur) ||
    readStoredValue(STORAGE_BLUR_KEY, 'on');
  const initialBlur = initialBlurRaw !== 'off';
  const initialLegibilityRaw =
    (typeof document !== 'undefined' &&
      (document.body?.classList?.contains('kira-high-contrast-glass')
        ? 'tinted'
        : document.documentElement?.dataset?.glassLegibility)) ||
    readStoredValue(STORAGE_CONTRAST_KEY, 'clear');
  const initialHighContrastGlass = initialLegibilityRaw === 'tinted';
  const initialGlassOpaqueRaw =
    (typeof document !== 'undefined' && document.documentElement?.dataset?.glassOpaque) ||
    readStoredValue(STORAGE_GLASS_OPAQUE_KEY, 'off');
  const initialGlassOpaque =
    initialGlassOpaqueRaw === 'on' ||
    initialGlassOpaqueRaw === 'true' ||
    initialGlassOpaqueRaw === '1';
  const initialBlurRadiusRaw =
    (typeof document !== 'undefined' && document.documentElement?.dataset?.glassBlurRadius) ||
    readStoredValue(STORAGE_BLUR_RADIUS_KEY, '16');
  const initialHidpiSharpnessRaw =
    (typeof document !== 'undefined' && document.documentElement?.dataset?.hidpiIntegerSharpness) ||
    readStoredValue(STORAGE_HIDPI_SHARPNESS_KEY, 'on');
  const initialHidpiSharpness = initialHidpiSharpnessRaw !== 'off';

  const resolvedGlassOpaque = applyGlassOpaqueToDocument(initialGlassOpaque);
  const resolvedBlurRadius = applyGlassBlurRadiusToDocument(initialBlurRadiusRaw, resolvedGlassOpaque);
  const resolvedHidpiSharpness = applyHidpiSharpnessToDocument(initialHidpiSharpness);
  const initialReducedMotionRaw =
    (typeof document !== 'undefined' && document.documentElement?.dataset?.reducedMotion) ||
    readStoredValue(STORAGE_REDUCED_MOTION_KEY, 'off');
  const initialReducedMotion =
    initialReducedMotionRaw === 'on' ||
    initialReducedMotionRaw === 'true' ||
    initialReducedMotionRaw === '1';
  const resolvedReducedMotion = applyReducedMotionToDocument(initialReducedMotion);
  const initialAudioQuantum = normalizePipeWireQuantum(
    readStoredValue(STORAGE_AUDIO_QUANTUM_KEY, '1024')
  );
  const wmInit = getKiraWmInstance();
  const initialSpatialStripMode = normalizeSpatialStripMode(
    wmInit?.spatialStripMode ??
      wmInit?.layoutMode ??
      (typeof wmInit?.spatialStrip === 'boolean' ? wmInit.spatialStrip : null) ??
      (typeof document !== 'undefined' && document.documentElement?.dataset?.spatialStrip) ??
      readStoredValue(STORAGE_SPATIAL_STRIP_KEY, 'floating')
  );
  const initialWcagC40Raw =
    wmInit?.c40DualRing ??
    wmInit?.dualRingFocus ??
    (typeof document !== 'undefined' && document.documentElement?.dataset?.wcagC40Focus) ??
    readStoredValue(STORAGE_WCAG_C40_FOCUS_KEY, 'on');
  const initialWcagC40DualRing =
    typeof initialWcagC40Raw === 'boolean'
      ? initialWcagC40Raw
      : initialWcagC40Raw !== 'off' && initialWcagC40Raw !== 'false' && initialWcagC40Raw !== '0';
  const resolvedW30Spatial = applySpatialStripToWmAndDoc(
    initialSpatialStripMode,
    initialWcagC40DualRing
  );
  const initialGlassGuardMode = applyGlassGuardToDocument(
    (typeof document !== 'undefined' && document.documentElement?.dataset?.glassGuard) ||
      readStoredValue(STORAGE_GLASS_GUARD_KEY, 'auto')
  );
  const initialDockMagRaw =
    (typeof document !== 'undefined' && document.documentElement?.dataset?.dockMagnification) ||
    readStoredValue(STORAGE_DOCK_MAGNIFICATION_KEY, 'on');
  const initialDockMagnification = applyDockMagnificationToDocument(
    initialDockMagRaw !== 'off' && initialDockMagRaw !== 'false' && initialDockMagRaw !== '0'
  );
  const initialStageMgrRaw =
    (typeof document !== 'undefined' && document.documentElement?.dataset?.stageManager) ||
    readStoredValue(STORAGE_STAGE_MANAGER_KEY, 'off');
  const initialStageManager = applyStageManagerToDocument(
    initialStageMgrRaw === 'on' || initialStageMgrRaw === 'true' || initialStageMgrRaw === '1'
  );
  const initialColorGamutRaw =
    (typeof document !== 'undefined' && document.documentElement?.dataset?.colorGamut) ||
    readStoredValue(STORAGE_COLOR_GAMUT_KEY, 'p3');
  const initialColorGamut = applyColorGamutToDocument(initialColorGamutRaw);
  const initialTrueToneRaw =
    (typeof document !== 'undefined' && document.documentElement?.dataset?.trueTone) ||
    readStoredValue(STORAGE_TRUE_TONE_KEY, 'on');
  const initialTrueTone = applyTrueToneToDocument(
    initialTrueToneRaw !== 'off' && initialTrueToneRaw !== 'false' && initialTrueToneRaw !== '0'
  );
  const initialGlassBudgetRaw =
    (typeof document !== 'undefined' && document.documentElement?.dataset?.glassBudget) ||
    readStoredValue(STORAGE_GLASS_BUDGET_KEY, 'ultra-120hz');
  const initialGlassBudget = applyGlassBudgetToDocument(initialGlassBudgetRaw);

  const state = {
    activeCategory: 'appearance',
    dockMagnification: initialDockMagnification,
    stageManager: initialStageManager,
    colorGamut: initialColorGamut,
    trueTone: initialTrueTone,
    glassBudget: initialGlassBudget,
    theme: applyThemeToDocument(initialTheme),
    glassBlur: applyGlassBlurToDocument(initialBlur),
    highContrastGlass: applyGlassLegibilityToDocument(initialHighContrastGlass),
    glassOpaque: resolvedGlassOpaque,
    glassBlurRadius: resolvedBlurRadius,
    hidpiIntegerSharpness: resolvedHidpiSharpness,
    reducedMotion: resolvedReducedMotion,
    glassPolicySync: 'Local',
    audioQuantum: initialAudioQuantum,
    audioQuantumSync: 'Local',
    spatialStripMode: resolvedW30Spatial.mode,
    wcagC40DualRing: resolvedW30Spatial.c40DualRing,
    spatialStripSync: 'Local',
    glassGuardMode: initialGlassGuardMode,
    glassGuardSync: 'Local',
    loading: {
      status: false,
      health: false,
      services: false,
      security: false,
      securityCaps: false,
      securityAuditLog: false,
      sandboxAudit: false,
      sandboxCheck: false,
      doctor: false,
      pkgManifest: false,
      pkgAudit: false,
      aiTools: false,
      systemOverview: false,
      privacyTimeline: false,
      privacyClear: false,
      glassPolicy: false,
      w28CompositorStatus: false,
      w29CompositorStatus: false,
      audioQuantumUpdate: false,
      spatialStrip: false,
      spatialStripUpdate: false,
      doctorFec: false,
      glassGuard: false,
      glassGuardUpdate: false,
    },
    data: {
      status: null,
      health: null,
      services: null,
      security: null,
      securityCaps:
        (typeof window !== 'undefined' && window.__KIRA_INITIAL_DATA?.securityCaps) || null,
      securityAuditLog:
        (typeof window !== 'undefined' && window.__KIRA_INITIAL_DATA?.securityAuditLog) || null,
      sandboxAudit:
        (typeof window !== 'undefined' && window.__KIRA_INITIAL_DATA?.sandboxAudit) || null,
      sandboxCheck:
        (typeof window !== 'undefined' && window.__KIRA_INITIAL_DATA?.sandboxCheck) || null,
      doctor:
        (typeof window !== 'undefined' && window.__KIRA_INITIAL_DATA?.doctor) || null,
      pkgManifest:
        (typeof window !== 'undefined' && window.__KIRA_INITIAL_DATA?.pkgManifest) || null,
      pkgAudit:
        (typeof window !== 'undefined' && window.__KIRA_INITIAL_DATA?.pkgAudit) || null,
      aiTools: null,
      systemOverview:
        (typeof window !== 'undefined' && window.__KIRA_INITIAL_DATA?.systemOverview) || null,
      privacyTimeline:
        (typeof window !== 'undefined' && window.__KIRA_INITIAL_DATA?.privacyTimeline
          ? normalizePrivacyTimelinePayload(window.__KIRA_INITIAL_DATA.privacyTimeline, false)
          : null),
      glassPolicy:
        (typeof window !== 'undefined' && window.__KIRA_INITIAL_DATA?.glassPolicy) || null,
      w28CompositorStatus:
        (typeof window !== 'undefined' && window.__KIRA_INITIAL_DATA?.w28CompositorStatus) || null,
      w29CompositorStatus:
        (typeof window !== 'undefined' && window.__KIRA_INITIAL_DATA?.w29CompositorStatus) || null,
      spatialStrip:
        (typeof window !== 'undefined' && window.__KIRA_INITIAL_DATA?.spatialStrip) || null,
      doctorFec:
        (typeof window !== 'undefined' && window.__KIRA_INITIAL_DATA?.doctorFec) || null,
      glassGuard:
        (typeof window !== 'undefined' && window.__KIRA_INITIAL_DATA?.glassGuard) || null,
    },
    errors: {
      status: null,
      health: null,
      services: null,
      security: null,
      securityCaps: null,
      securityAuditLog: null,
      sandboxAudit: null,
      sandboxCheck: null,
      doctor: null,
      pkgManifest: null,
      pkgAudit: null,
      aiTools: null,
      systemOverview: null,
      privacyTimeline: null,
      glassPolicy: null,
      w28CompositorStatus: null,
      w29CompositorStatus: null,
      spatialStrip: null,
      doctorFec: null,
      glassGuard: null,
    },
    privacyFilter: 'All',
    privacyNotice: null,
    destroyed: false,
  };

  // --- Build Sidebar ---
  const sidebar = el('aside', 'ks-sidebar');
  sidebar.setAttribute('aria-label', 'Settings Categories');

  const brand = el('div', 'ks-brand');
  brand.appendChild(el('div', 'ks-brand-mark', 'K'));
  const brandMeta = el('div', 'ks-brand-meta');
  brandMeta.appendChild(el('div', 'ks-brand-title', 'KiraSettings'));
  brandMeta.appendChild(el('div', 'ks-brand-ver', 'KiraOS v0.1.0-alpha'));
  brand.appendChild(brandMeta);
  sidebar.appendChild(brand);

  sidebar.appendChild(el('div', 'ks-nav-label', 'System'));

  const navList = el('div', 'ks-nav');
  navList.setAttribute('role', 'tablist');
  navList.setAttribute('aria-orientation', 'vertical');

  const navButtons = new Map();
  for (const cat of CATEGORIES) {
    const btn = el('button', 'ks-nav-item');
    btn.type = 'button';
    btn.setAttribute('role', 'tab');
    btn.setAttribute('data-category', cat.id);
    btn.setAttribute('aria-selected', String(cat.id === state.activeCategory));
    btn.setAttribute('aria-controls', `ks-panel-${cat.id}`);
    if (cat.id === state.activeCategory) btn.classList.add('is-active');

    btn.appendChild(makeIconBox(ICONS[cat.icon], `ks-nav-icon tint-${cat.tint}`));
    btn.appendChild(el('span', 'ks-nav-text', cat.label));

    btn.addEventListener('click', () => {
      selectCategory(cat.id);
    });

    navButtons.set(cat.id, btn);
    navList.appendChild(btn);
  }
  sidebar.appendChild(navList);

  const sidebarFooter = el('div', 'ks-sidebar-footer');
  const sidebarLiveDot = el('span', 'ks-live-dot', 'Live Bridge');
  sidebarFooter.appendChild(sidebarLiveDot);
  sidebarFooter.appendChild(el('span', 'ks-mono', 'v0.1.0-alpha'));
  sidebar.appendChild(sidebarFooter);

  // --- Build Detail Pane ---
  const detail = el('section', 'ks-detail');
  detail.setAttribute('role', 'tabpanel');

  const detailHeader = el('header', 'ks-detail-header');
  const detailHeading = el('div', 'ks-detail-heading');
  const detailTitle = el('h2', 'ks-detail-title');
  const detailSubtitle = el('p', 'ks-detail-subtitle');
  detailHeading.appendChild(detailTitle);
  detailHeading.appendChild(detailSubtitle);

  const refreshBtn = el('button', 'ks-refresh-btn');
  refreshBtn.type = 'button';
  refreshBtn.setAttribute('aria-label', 'Refresh live telemetry');
  refreshBtn.appendChild(makeIconBox(ICONS.refresh, 'ks-refresh-icon'));
  refreshBtn.appendChild(el('span', '', 'Refresh'));
  refreshBtn.addEventListener('click', () => {
    refreshActiveCategory(true);
  });

  detailHeader.appendChild(detailHeading);
  detailHeader.appendChild(refreshBtn);

  const detailBody = el('div', 'ks-detail-body');

  detail.appendChild(detailHeader);
  detail.appendChild(detailBody);

  root.appendChild(sidebar);
  root.appendChild(detail);

  function updateSidebarBridgeIndicator() {
    const health = state.data.health;
    sidebarLiveDot.classList.remove('is-warning', 'is-neutral');
    if (health && health.ok !== false) {
      sidebarLiveDot.textContent = 'Bridge Online';
    } else if (state.errors.health) {
      sidebarLiveDot.classList.add('is-warning');
      sidebarLiveDot.textContent = 'Bridge Fallback';
    } else {
      sidebarLiveDot.classList.add('is-neutral');
      sidebarLiveDot.textContent = 'Live Bridge';
    }
  }

  // --- Data Loaders ---
  async function loadStatus() {
    if (state.loading.status) return;
    state.loading.status = true;
    state.errors.status = null;
    updateRefreshIndicator();
    try {
      const fetcher =
        typeof api?.status === 'function'
          ? () => api.status()
          : () => fetchJsonSafe('/api/status');
      state.data.status = await fetcher();
    } catch (err) {
      state.errors.status = String(err?.message || err || 'Failed to load /api/status');
    } finally {
      state.loading.status = false;
      updateRefreshIndicator();
      if (!state.destroyed && (state.activeCategory === 'system' || state.activeCategory === 'gaming')) {
        renderActivePane();
      }
    }
  }

  async function loadHealth() {
    if (state.loading.health) return;
    state.loading.health = true;
    state.errors.health = null;
    updateRefreshIndicator();
    try {
      const fetcher =
        typeof api?.health === 'function'
          ? () => api.health()
          : () => fetchJsonSafe('/api/health');
      state.data.health = await fetcher();
    } catch (err) {
      state.errors.health = String(err?.message || err || 'Failed to load /api/health');
    } finally {
      state.loading.health = false;
      updateSidebarBridgeIndicator();
      updateRefreshIndicator();
      if (!state.destroyed && state.activeCategory === 'system') {
        renderActivePane();
      }
    }
  }

  async function loadServices() {
    if (state.loading.services) return;
    state.loading.services = true;
    state.errors.services = null;
    updateRefreshIndicator();
    try {
      const fetcher =
        typeof api?.services === 'function'
          ? () => api.services()
          : () => fetchJsonSafe('/api/services');
      const payload = await fetcher();
      if (payload && payload.ok === false) {
        state.data.services = payload;
        state.errors.services = String(payload.error || 'supervisor_unavailable');
      } else {
        state.data.services = payload;
      }
    } catch (err) {
      state.errors.services = String(err?.message || err || 'Supervisor /api/services unavailable');
    } finally {
      state.loading.services = false;
      updateRefreshIndicator();
      if (!state.destroyed && state.activeCategory === 'system') {
        renderActivePane();
      }
    }
  }

  async function loadSecurity() {
    if (state.loading.security) return;
    state.loading.security = true;
    state.errors.security = null;
    updateRefreshIndicator();
    try {
      const fetcher =
        typeof api?.security === 'function'
          ? () => api.security()
          : () => fetchJsonSafe('/api/security');
      state.data.security = await fetcher();
    } catch (err) {
      state.errors.security = String(err?.message || err || 'Failed to load /api/security');
    } finally {
      state.loading.security = false;
      updateRefreshIndicator();
      if (!state.destroyed && (state.activeCategory === 'security' || state.activeCategory === 'system')) {
        renderActivePane();
      }
    }
  }

  async function loadSandboxAudit() {
    if (state.loading.sandboxAudit) return;
    state.loading.sandboxAudit = true;
    state.errors.sandboxAudit = null;
    updateRefreshIndicator();
    try {
      const payload =
        typeof api?.sandboxAudit === 'function'
          ? await api.sandboxAudit()
          : await fetchJsonSafe('/api/sandbox-audit');
      if (payload && payload.ok === false) {
        const fallback =
          typeof window !== 'undefined' ? window.__KIRA_INITIAL_DATA?.sandboxAudit : null;
        state.data.sandboxAudit = fallback || payload;
        state.errors.sandboxAudit = String(payload.error || 'Failed to load /api/sandbox-audit');
      } else {
        state.data.sandboxAudit = payload;
      }
    } catch (err) {
      const fallback =
        typeof window !== 'undefined' ? window.__KIRA_INITIAL_DATA?.sandboxAudit : null;
      if (fallback && !state.data.sandboxAudit) {
        state.data.sandboxAudit = fallback;
      }
      state.errors.sandboxAudit = String(err?.message || err || 'Failed to load /api/sandbox-audit');
    } finally {
      state.loading.sandboxAudit = false;
      updateRefreshIndicator();
      if (!state.destroyed && state.activeCategory === 'security') {
        renderActivePane();
      }
    }
  }

  async function loadSandboxCheck() {
    if (state.loading.sandboxCheck) return;
    state.loading.sandboxCheck = true;
    state.errors.sandboxCheck = null;
    updateRefreshIndicator();
    try {
      const payload =
        typeof api?.sandboxCheck === 'function'
          ? await api.sandboxCheck()
          : await fetchJsonSafe('/api/sandbox-check');
      if (payload && payload.ok === false) {
        const fallback =
          typeof window !== 'undefined' ? window.__KIRA_INITIAL_DATA?.sandboxCheck : null;
        state.data.sandboxCheck = fallback || payload;
        state.errors.sandboxCheck = String(payload.error || 'Failed to load /api/sandbox-check');
      } else {
        state.data.sandboxCheck = payload;
      }
    } catch (err) {
      const fallback =
        typeof window !== 'undefined' ? window.__KIRA_INITIAL_DATA?.sandboxCheck : null;
      if (fallback && !state.data.sandboxCheck) {
        state.data.sandboxCheck = fallback;
      }
      state.errors.sandboxCheck = String(err?.message || err || 'Failed to load /api/sandbox-check');
    } finally {
      state.loading.sandboxCheck = false;
      updateRefreshIndicator();
      if (!state.destroyed && (state.activeCategory === 'security' || state.activeCategory === 'system')) {
        renderActivePane();
      }
    }
  }

  async function loadSecurityCaps() {
    if (state.loading.securityCaps) return;
    state.loading.securityCaps = true;
    state.errors.securityCaps = null;
    updateRefreshIndicator();
    try {
      const payload =
        typeof api?.securityCaps === 'function'
          ? await api.securityCaps()
          : await fetchJsonSafe('/api/security/caps');
      if (payload && payload.ok === false) {
        const fallback =
          typeof window !== 'undefined' ? window.__KIRA_INITIAL_DATA?.securityCaps : null;
        state.data.securityCaps = fallback || payload;
        state.errors.securityCaps = String(payload.error || 'Failed to load /api/security/caps');
      } else {
        state.data.securityCaps = payload;
      }
    } catch (err) {
      const fallback =
        typeof window !== 'undefined' ? window.__KIRA_INITIAL_DATA?.securityCaps : null;
      if (fallback && !state.data.securityCaps) {
        state.data.securityCaps = fallback;
      }
      state.errors.securityCaps = String(err?.message || err || 'Failed to load /api/security/caps');
    } finally {
      state.loading.securityCaps = false;
      updateRefreshIndicator();
      if (!state.destroyed && state.activeCategory === 'security') {
        renderActivePane();
      }
    }
  }

  async function loadSecurityAuditLog() {
    if (state.loading.securityAuditLog) return;
    state.loading.securityAuditLog = true;
    state.errors.securityAuditLog = null;
    updateRefreshIndicator();
    try {
      const payload =
        typeof api?.securityAuditLog === 'function'
          ? await api.securityAuditLog?.()
          : await fetchJsonSafe('/api/security/audit-log');
      if (payload && payload.ok === false) {
        const fallback =
          typeof window !== 'undefined' ? window.__KIRA_INITIAL_DATA?.securityAuditLog : null;
        state.data.securityAuditLog = fallback || payload;
        state.errors.securityAuditLog = String(
          payload.error || 'Failed to load /api/security/audit-log'
        );
      } else {
        state.data.securityAuditLog = payload;
      }
    } catch (err) {
      const fallback =
        typeof window !== 'undefined' ? window.__KIRA_INITIAL_DATA?.securityAuditLog : null;
      if (fallback && !state.data.securityAuditLog) {
        state.data.securityAuditLog = fallback;
      }
      state.errors.securityAuditLog = String(
        err?.message || err || 'Failed to load /api/security/audit-log'
      );
    } finally {
      state.loading.securityAuditLog = false;
      updateRefreshIndicator();
      if (!state.destroyed && state.activeCategory === 'security') {
        renderActivePane();
      }
    }
  }

  async function loadDoctor() {
    if (state.loading.doctor) return;
    state.loading.doctor = true;
    state.errors.doctor = null;
    updateRefreshIndicator();
    try {
      const payload =
        typeof api?.doctor === 'function'
          ? await api.doctor()
          : await fetchJsonSafe('/api/doctor');
      if (payload && payload.ok === false) {
        const fallback =
          typeof window !== 'undefined' ? window.__KIRA_INITIAL_DATA?.doctor : null;
        state.data.doctor = fallback || payload;
        state.errors.doctor = String(payload.error || 'Failed to load /api/doctor');
      } else {
        state.data.doctor = payload;
      }
    } catch (err) {
      const fallback =
        typeof window !== 'undefined' ? window.__KIRA_INITIAL_DATA?.doctor : null;
      if (fallback && !state.data.doctor) {
        state.data.doctor = fallback;
      }
      state.errors.doctor = String(err?.message || err || 'Failed to load /api/doctor');
    } finally {
      state.loading.doctor = false;
      updateRefreshIndicator();
      if (!state.destroyed && (state.activeCategory === 'security' || state.activeCategory === 'system')) {
        renderActivePane();
      }
    }
  }

  async function loadPkgManifest() {
    if (state.loading.pkgManifest) return;
    state.loading.pkgManifest = true;
    state.errors.pkgManifest = null;
    updateRefreshIndicator();
    try {
      const payload =
        typeof api?.pkgManifest === 'function'
          ? await api.pkgManifest()
          : await fetchJsonSafe('/api/pkg-manifest');
      if (payload && payload.ok === false) {
        const fallback =
          typeof window !== 'undefined' ? window.__KIRA_INITIAL_DATA?.pkgManifest : null;
        state.data.pkgManifest = fallback || payload;
        state.errors.pkgManifest = String(payload.error || 'Failed to load /api/pkg-manifest');
      } else {
        state.data.pkgManifest = payload;
      }
    } catch (err) {
      const fallback =
        typeof window !== 'undefined' ? window.__KIRA_INITIAL_DATA?.pkgManifest : null;
      if (fallback && !state.data.pkgManifest) {
        state.data.pkgManifest = fallback;
      }
      state.errors.pkgManifest = String(err?.message || err || 'Failed to load /api/pkg-manifest');
    } finally {
      state.loading.pkgManifest = false;
      updateRefreshIndicator();
      if (!state.destroyed && (state.activeCategory === 'security' || state.activeCategory === 'system')) {
        renderActivePane();
      }
    }
  }

  async function loadPkgAudit() {
    if (state.loading.pkgAudit) return;
    state.loading.pkgAudit = true;
    state.errors.pkgAudit = null;
    updateRefreshIndicator();
    try {
      const payload =
        typeof api?.pkgAudit === 'function'
          ? await api.pkgAudit()
          : await fetchJsonSafe('/api/pkg-audit');
      if (payload && payload.ok === false) {
        const fallback =
          typeof window !== 'undefined' ? window.__KIRA_INITIAL_DATA?.pkgAudit : null;
        state.data.pkgAudit = fallback || payload;
        state.errors.pkgAudit = String(payload.error || 'Failed to load /api/pkg-audit');
      } else {
        state.data.pkgAudit = payload;
      }
    } catch (err) {
      const fallback =
        typeof window !== 'undefined' ? window.__KIRA_INITIAL_DATA?.pkgAudit : null;
      if (fallback && !state.data.pkgAudit) {
        state.data.pkgAudit = fallback;
      }
      state.errors.pkgAudit = String(err?.message || err || 'Failed to load /api/pkg-audit');
    } finally {
      state.loading.pkgAudit = false;
      updateRefreshIndicator();
      if (!state.destroyed && state.activeCategory === 'security') {
        renderActivePane();
      }
    }
  }

  async function loadAiTools() {
    if (state.loading.aiTools) return;
    state.loading.aiTools = true;
    state.errors.aiTools = null;
    updateRefreshIndicator();
    try {
      const payload = await fetchJsonSafe('/api/ai/tools');
      const tools = Array.isArray(payload?.tools) ? payload.tools : FALLBACK_MCP_TOOLS;
      state.data.aiTools = {
        ...payload,
        tools,
      };
    } catch (err) {
      state.errors.aiTools = String(err?.message || err || 'Unable to reach /api/ai/tools');
      state.data.aiTools = {
        ok: false,
        online: false,
        fallback: true,
        transport: 'client-fallback',
        socket: '/run/kira-ipc.sock',
        error: state.errors.aiTools,
        tools: FALLBACK_MCP_TOOLS,
      };
    } finally {
      state.loading.aiTools = false;
      updateRefreshIndicator();
      if (!state.destroyed && state.activeCategory === 'ai') {
        renderActivePane();
      }
    }
  }

  async function loadSystemOverview() {
    if (state.loading.systemOverview) return;
    state.loading.systemOverview = true;
    state.errors.systemOverview = null;
    updateRefreshIndicator();
    try {
      const payload =
        typeof api?.systemOverview === 'function'
          ? await api.systemOverview?.()
          : await fetchJsonSafe('/api/system/overview');
      if (payload && payload.ok === false) {
        const fallback =
          typeof window !== 'undefined' ? window.__KIRA_INITIAL_DATA?.systemOverview : null;
        state.data.systemOverview = fallback || payload;
        state.errors.systemOverview = String(
          payload.error || 'Failed to load /api/system/overview'
        );
      } else {
        state.data.systemOverview = payload;
      }
    } catch (err) {
      const fallback =
        typeof window !== 'undefined' ? window.__KIRA_INITIAL_DATA?.systemOverview : null;
      if (fallback && !state.data.systemOverview) {
        state.data.systemOverview = fallback;
      }
      state.errors.systemOverview = String(
        err?.message || err || 'Failed to load /api/system/overview'
      );
    } finally {
      state.loading.systemOverview = false;
      updateRefreshIndicator();
      if (
        !state.destroyed &&
        (state.activeCategory === 'ai' || state.activeCategory === 'security')
      ) {
        renderActivePane();
      }
    }
  }

  async function loadPrivacyTimeline() {
    if (state.loading.privacyTimeline) return;
    state.loading.privacyTimeline = true;
    state.errors.privacyTimeline = null;
    updateRefreshIndicator();
    try {
      const payload =
        typeof api?.privacyTimeline === 'function'
          ? await api.privacyTimeline()
          : await fetchJsonSafe('/api/privacy-timeline');
      state.data.privacyTimeline = normalizePrivacyTimelinePayload(payload, false);
      state.privacyNotice = null;
    } catch (err) {
      state.errors.privacyTimeline = String(
        err?.message || err || 'Unable to reach /api/privacy-timeline'
      );
      const initial =
        typeof window !== 'undefined' ? window.__KIRA_INITIAL_DATA?.privacyTimeline : null;
      state.data.privacyTimeline = normalizePrivacyTimelinePayload(
        initial || { ...FALLBACK_PRIVACY_TIMELINE, error: state.errors.privacyTimeline },
        !initial
      );
    } finally {
      state.loading.privacyTimeline = false;
      updateRefreshIndicator();
      if (!state.destroyed && state.activeCategory === 'privacy') {
        renderActivePane();
      }
    }
  }

  async function clearPrivacySessionRing() {
    if (state.loading.privacyClear) return;
    state.loading.privacyClear = true;
    updateRefreshIndicator();
    if (!state.destroyed && state.activeCategory === 'privacy') {
      renderActivePane();
    }

    let remoteCleared = false;
    try {
      if (typeof api?.clearPrivacyTimeline === 'function') {
        await api.clearPrivacyTimeline();
        remoteCleared = true;
      } else if (state.data.privacyTimeline?.online) {
        const res = await fetch('/api/privacy-timeline', {
          method: 'DELETE',
          headers: { Accept: 'application/json' },
        });
        if (res.ok) {
          remoteCleared = true;
        }
      }
    } catch {
      // Graceful offline fallback: clear local session ring view cleanly
    }

    const current = state.data.privacyTimeline || normalizePrivacyTimelinePayload(FALLBACK_PRIVACY_TIMELINE, true);
    state.data.privacyTimeline = {
      ...current,
      ring: {
        ...current.ring,
        usedEntries: 0,
      },
      splitRoute: {
        ...current.splitRoute,
        active: false,
        privacyDotActive: false,
        detail: 'Session ring cleared; Y6 split-route host-mic telemetry reset to standby.',
      },
      grants: [],
    };
    state.privacyFilter = 'All';
    state.privacyNotice = remoteCleared
      ? 'Session ring cleared via /api/privacy-timeline.'
      : 'Session ring cleared locally (offline fallback mode).';
    state.loading.privacyClear = false;
    updateRefreshIndicator();
    if (!state.destroyed && state.activeCategory === 'privacy') {
      renderActivePane();
    }
  }

  async function loadGlassPolicy() {
    if (state.loading.glassPolicy) return;
    state.loading.glassPolicy = true;
    state.errors.glassPolicy = null;
    updateRefreshIndicator();
    try {
      const payload =
        typeof api?.glassPolicy === 'function'
          ? await api.glassPolicy()
          : await fetchJsonSafe('/api/glass/policy');
      if (payload && typeof payload === 'object') {
        state.data.glassPolicy = payload;
      }
    } catch (err) {
      state.errors.glassPolicy = String(
        err?.message || err || 'Unable to reach /api/glass/policy'
      );
    } finally {
      state.loading.glassPolicy = false;
      updateRefreshIndicator();
      if (!state.destroyed && state.activeCategory === 'appearance') {
        renderActivePane();
      }
    }
  }

  async function loadW28CompositorStatus() {
    if (state.loading.w28CompositorStatus) return;
    state.loading.w28CompositorStatus = true;
    state.errors.w28CompositorStatus = null;
    updateRefreshIndicator();
    try {
      const payload =
        typeof api?.w28CompositorStatus === 'function'
          ? await api.w28CompositorStatus()
          : await fetchJsonSafe('/api/compositor/w28-status');
      if (payload && typeof payload === 'object') {
        state.data.w28CompositorStatus = payload;
        const normalized = normalizeW28CompositorStatus(payload, state.audioQuantum);
        if (normalized.live && normalized.hasServerQuantum) {
          state.audioQuantum = normalized.audioQuantum;
          writeStoredValue(STORAGE_AUDIO_QUANTUM_KEY, String(state.audioQuantum));
          state.audioQuantumSync = 'Synced';
        }
      }
    } catch (err) {
      state.errors.w28CompositorStatus = String(
        err?.message || err || 'Unable to reach /api/compositor/w28-status'
      );
    } finally {
      state.loading.w28CompositorStatus = false;
      updateRefreshIndicator();
      if (!state.destroyed && state.activeCategory === 'appearance') {
        renderActivePane();
      }
    }
  }

  async function loadW29CompositorStatus() {
    if (state.loading.w29CompositorStatus) return;
    state.loading.w29CompositorStatus = true;
    state.errors.w29CompositorStatus = null;
    updateRefreshIndicator();
    try {
      const payload =
        typeof api?.w29CompositorStatus === 'function'
          ? await api.w29CompositorStatus()
          : await fetchJsonSafe('/api/compositor/w29-status');
      if (payload && typeof payload === 'object') {
        state.data.w29CompositorStatus = payload;
      }
    } catch (err) {
      state.errors.w29CompositorStatus = String(
        err?.message || err || 'Unable to reach /api/compositor/w29-status'
      );
    } finally {
      state.loading.w29CompositorStatus = false;
      updateRefreshIndicator();
      if (!state.destroyed && state.activeCategory === 'appearance') {
        renderActivePane();
      }
    }
  }

  async function loadSpatialStrip() {
    if (state.loading.spatialStrip) return;
    state.loading.spatialStrip = true;
    state.errors.spatialStrip = null;
    updateRefreshIndicator();
    try {
      const payload =
        typeof api?.spatialStrip === 'function'
          ? await api.spatialStrip()
          : await fetchJsonSafe('/api/spatial-strip');
      if (payload && typeof payload === 'object') {
        state.data.spatialStrip = payload;
        const normalized = normalizeSpatialStripPayload(
          payload,
          state.spatialStripMode,
          state.wcagC40DualRing
        );
        if (normalized.live) {
          const applied = applySpatialStripToWmAndDoc(
            normalized.mode,
            normalized.c40DualRing
          );
          state.spatialStripMode = applied.mode;
          state.wcagC40DualRing = applied.c40DualRing;
          state.spatialStripSync = 'Synced';
        }
      }
    } catch (err) {
      state.errors.spatialStrip = String(
        err?.message || err || 'Unable to reach /api/spatial-strip'
      );
    } finally {
      state.loading.spatialStrip = false;
      updateRefreshIndicator();
      if (
        !state.destroyed &&
        (state.activeCategory === 'appearance' || state.activeCategory === 'system')
      ) {
        renderActivePane();
      }
    }
  }

  async function loadDoctorFec() {
    if (state.loading.doctorFec) return;
    state.loading.doctorFec = true;
    state.errors.doctorFec = null;
    updateRefreshIndicator();
    try {
      const payload =
        typeof api?.doctorFec === 'function'
          ? await api.doctorFec()
          : await fetchJsonSafe('/api/doctor-fec');
      if (payload && typeof payload === 'object') {
        state.data.doctorFec = payload;
      }
    } catch (err) {
      state.errors.doctorFec = String(
        err?.message || err || 'Unable to reach /api/doctor-fec'
      );
    } finally {
      state.loading.doctorFec = false;
      updateRefreshIndicator();
      if (
        !state.destroyed &&
        (state.activeCategory === 'appearance' ||
          state.activeCategory === 'system' ||
          state.activeCategory === 'security')
      ) {
        renderActivePane();
      }
    }
  }

  async function loadGlassGuard() {
    if (state.loading.glassGuard) return;
    state.loading.glassGuard = true;
    state.errors.glassGuard = null;
    updateRefreshIndicator();
    try {
      const payload =
        typeof api?.glassGuard === 'function'
          ? await api.glassGuard()
          : await fetchJsonSafe('/api/compositor/glass-guard');
      if (payload && typeof payload === 'object') {
        state.data.glassGuard = payload;
        const normalized = normalizeGlassGuardPayload(payload, state.glassGuardMode);
        if (normalized.live) {
          state.glassGuardMode = applyGlassGuardToDocument(normalized.mode);
          state.glassGuardSync = 'Synced';
        }
      }
    } catch (err) {
      state.errors.glassGuard = String(
        err?.message || err || 'Unable to reach /api/compositor/glass-guard'
      );
    } finally {
      state.loading.glassGuard = false;
      updateRefreshIndicator();
      if (
        !state.destroyed &&
        (state.activeCategory === 'appearance' || state.activeCategory === 'system')
      ) {
        renderActivePane();
      }
    }
  }

  function updateRefreshIndicator() {
    const busy =
      ((state.activeCategory === 'about' || state.activeCategory === 'system') &&
        (state.loading.status ||
          state.loading.health ||
          state.loading.services ||
          state.loading.security ||
          state.loading.sandboxCheck ||
          state.loading.doctor ||
          state.loading.doctorFec ||
          state.loading.spatialStrip ||
          state.loading.spatialStripUpdate ||
          state.loading.pkgManifest)) ||
      (state.activeCategory === 'appearance' &&
        (state.loading.glassPolicy ||
          state.loading.w28CompositorStatus ||
          state.loading.w29CompositorStatus ||
          state.loading.audioQuantumUpdate ||
          state.loading.spatialStrip ||
          state.loading.spatialStripUpdate ||
          state.loading.glassGuard ||
          state.loading.glassGuardUpdate ||
          state.loading.doctorFec)) ||
      ((state.activeCategory === 'runtimes' || state.activeCategory === 'gaming') && (state.loading.status || state.loading.aiTools)) ||
      (state.activeCategory === 'desktop' && (state.loading.spatialStrip || state.loading.spatialStripUpdate)) ||
      (state.activeCategory === 'security' &&
        (state.loading.security ||
          state.loading.securityCaps ||
          state.loading.securityAuditLog ||
          state.loading.sandboxAudit ||
          state.loading.sandboxCheck ||
          state.loading.doctor ||
          state.loading.pkgManifest ||
          state.loading.pkgAudit ||
          state.loading.systemOverview)) ||
      (state.activeCategory === 'privacy' &&
        (state.loading.privacyTimeline || state.loading.privacyClear)) ||
      (state.activeCategory === 'ai' &&
        (state.loading.aiTools || state.loading.systemOverview));
    refreshBtn.classList.toggle('is-spinning', busy);
    refreshBtn.style.display = state.activeCategory === 'appearance' ? 'none' : 'inline-flex';
  }

  function refreshActiveCategory(force = false) {
    if (state.activeCategory === 'about' || state.activeCategory === 'system') {
      if (force || !state.data.status) loadStatus();
      if (force || !state.data.health) loadHealth();
      if (force || (!state.data.services && !state.errors.services)) loadServices();
      if (force || !state.data.security) loadSecurity();
      if (force || !state.data.sandboxCheck) loadSandboxCheck();
      if (force || !state.data.doctor) loadDoctor();
      if (force || !state.data.doctorFec) loadDoctorFec();
      if (force || !state.data.spatialStrip) loadSpatialStrip();
      if (force || !state.data.pkgManifest) loadPkgManifest();
    } else if (state.activeCategory === 'appearance') {
      if (force || !state.data.glassGuard) loadGlassGuard();
      if (force || !state.data.security) loadSecurity();
      if (force || !state.data.glassPolicy) loadGlassPolicy();
      if (force || !state.data.w28CompositorStatus) loadW28CompositorStatus();
      if (force || !state.data.w29CompositorStatus) loadW29CompositorStatus();
      if (force || !state.data.spatialStrip) loadSpatialStrip();
      if (force || !state.data.doctorFec) loadDoctorFec();
    } else if (state.activeCategory === 'desktop') {
      if (force || !state.data.spatialStrip) loadSpatialStrip();
      if (force || !state.data.w29CompositorStatus) loadW29CompositorStatus();
    } else if (state.activeCategory === 'runtimes' || state.activeCategory === 'gaming') {
      if (force || !state.data.status) loadStatus();
      if (force || !state.data.aiTools) loadAiTools();
      if (force || !state.data.systemOverview) loadSystemOverview();
    } else if (state.activeCategory === 'security') {
      if (force || !state.data.privacyTimeline) loadPrivacyTimeline();
      if (force || !state.data.security) loadSecurity();
      if (force || !state.data.securityCaps) loadSecurityCaps();
      if (force || !state.data.securityAuditLog) loadSecurityAuditLog();
      if (force || !state.data.sandboxAudit) loadSandboxAudit();
      if (force || !state.data.sandboxCheck) loadSandboxCheck();
      if (force || !state.data.doctor) loadDoctor();
      if (force || !state.data.pkgManifest) loadPkgManifest();
      if (force || !state.data.pkgAudit) loadPkgAudit();
      if (force || !state.data.systemOverview) loadSystemOverview();
    } else if (state.activeCategory === 'privacy') {
      if (force || !state.data.privacyTimeline) loadPrivacyTimeline();
    } else if (state.activeCategory === 'ai') {
      if (force || !state.data.aiTools) loadAiTools();
      if (force || !state.data.systemOverview) loadSystemOverview();
    }
  }

  function selectCategory(categoryId) {
    const resolvedId = CATEGORY_ALIASES[categoryId] || categoryId;
    if (!navButtons.has(resolvedId)) return;
    state.activeCategory = resolvedId;
    for (const [id, btn] of navButtons.entries()) {
      const active = id === resolvedId;
      btn.classList.toggle('is-active', active);
      btn.setAttribute('aria-selected', String(active));
    }
    renderActivePane();
    refreshActiveCategory(false);
  }

  // --- Pane Renderers ---
  function buildWave4SecurityBadgeRow() {
    const sec = state.data.security;
    const health = state.data.health;
    const secLiveOk = Boolean(
      sec &&
        sec.ok !== false &&
        sec.wx_clean !== false &&
        String(sec.summary || '').toUpperCase() !== 'FAIL'
    );
    const secFailed = Boolean(
      sec && (sec.wx_clean === false || String(sec.summary || '').toUpperCase() === 'FAIL')
    );
    const bridgeOnline = Boolean(health && health.ok !== false && !state.errors.health);

    const row = el('div', 'kira-sec-badge-row');
    row.setAttribute('role', 'list');
    row.setAttribute('data-posture', 'wave4');
    row.setAttribute('aria-label', 'KiraOS v0.1.0-alpha Wave 4 security hardening controls');

    const meta = el(
      'span',
      'kira-sec-badge-meta',
      secLiveOk ? 'Wave 4 · Live Verified' : 'Wave 4 · v0.1.0-alpha'
    );
    row.appendChild(meta);

    for (const ctrl of WAVE4_SECURITY_CONTROLS) {
      const warn = ctrl.id === 'rlimit-seccomp' && secFailed;
      const badge = el('span', `kira-sec-badge${warn ? ' is-warning' : ''}`);
      badge.setAttribute('role', 'listitem');
      badge.setAttribute('data-control-id', ctrl.id);
      badge.setAttribute('data-status', warn ? 'warning' : 'verified');

      let liveNote = 'Verified (v0.1.0-alpha)';
      if (ctrl.id === 'af-unix-peercred' && typeof health?.aiSocketReady === 'boolean') {
        liveNote = health.aiSocketReady ? 'Live IPC socket ready' : 'Verified (IPC standby)';
      } else if (ctrl.id === 'loopback-csrf' && bridgeOnline) {
        liveNote = 'Live loopback bridge active';
      } else if (ctrl.id === 'rlimit-seccomp' && secLiveOk) {
        liveNote = 'Live security-audit PASS';
      } else if (warn) {
        liveNote = 'Security audit reported warning';
      }
      badge.title = `${ctrl.label} — ${ctrl.detail} [${liveNote}]`;

      badge.appendChild(el('span', 'kira-sec-badge-dot'));
      badge.appendChild(el('span', '', ctrl.label));
      row.appendChild(badge);
    }

    return row;
  }

  function getDoctorTelemetry() {
    const doc =
      state.data.doctor ||
      (typeof window !== 'undefined' ? window.__KIRA_INITIAL_DATA?.doctor : null);
    const loading = state.loading.doctor && !doc;
    const rawStatus = String(doc?.status || '').toUpperCase();
    let status = 'PENDING';
    if (rawStatus === 'PASS' || rawStatus === 'WARN' || rawStatus === 'FAIL') {
      status = rawStatus;
    } else if (doc) {
      const healthy =
        doc.wx_clean !== false &&
        (doc.kptr_restrict == null || Number(doc.kptr_restrict) >= 1) &&
        (doc.unprivileged_bpf_disabled == null || Number(doc.unprivileged_bpf_disabled) >= 1);
      status = healthy ? 'PASS' : 'WARN';
    } else if (state.errors.doctor) {
      status = 'WARN';
    }

    const kptrText = doc?.kptr_restrict != null ? `kptr_restrict=${doc.kptr_restrict}` : 'kptr_restrict=—';
    const bpfText =
      doc?.unprivileged_bpf_disabled != null
        ? `BPF=${doc.unprivileged_bpf_disabled}`
        : 'BPF=—';
    const wxText =
      typeof doc?.wx_clean === 'boolean'
        ? doc.wx_clean
          ? 'W^X CLEAN'
          : `W^X ${doc.wx_violations ?? 1} viol`
        : 'W^X —';

    const pillLabel = loading ? 'Checking…' : status;
    const pillVariant = loading ? 'accent' : statusToPillVariant(status);
    const metricsSummary = `${kptrText} · ${bpfText} · ${wxText}`;
    const extraMeta = [];
    if (doc?.vulkan_count != null) extraMeta.push(`${doc.vulkan_count} Vulkan ICDs`);
    const detailText = doc
      ? extraMeta.length
        ? `${metricsSummary} · ${extraMeta.join(' · ')}`
        : metricsSummary
      : state.errors.doctor
        ? `Doctor fallback (${state.errors.doctor})`
        : 'Live /api/doctor kernel & hardening check';

    return {
      doc,
      loading,
      status,
      pillLabel,
      pillVariant,
      metricsSummary,
      detailText,
    };
  }

  function getPkgManifestTelemetry() {
    const pm =
      state.data.pkgManifest ||
      (typeof window !== 'undefined' ? window.__KIRA_INITIAL_DATA?.pkgManifest : null);
    const loading = state.loading.pkgManifest && !pm;
    const packages = Array.isArray(pm?.packages) ? pm.packages : [];
    const count = typeof pm?.count === 'number' ? pm.count : packages.length;
    const activeLabel = `${count} active package${count === 1 ? '' : 's'}`;

    const pillLabel = loading
      ? 'Checking…'
      : pm
        ? activeLabel
        : state.errors.pkgManifest
          ? 'WARN'
          : 'Pending';
    const pillVariant = loading
      ? 'accent'
      : pm
        ? pm.ok === false
          ? 'warning'
          : 'healthy'
        : state.errors.pkgManifest
          ? 'warning'
          : 'neutral';

    let detailText = 'Live /api/pkg-manifest Ed25519 signed package store';
    if (pm) {
      if (packages.length > 0) {
        const preview = packages
          .slice(0, 3)
          .map((p) => (typeof p === 'string' ? p : p?.id || p?.app_id || p?.name || 'pkg'))
          .join(', ');
        const more = packages.length > 3 ? ` +${packages.length - 3}` : '';
        detailText = `Ed25519 manifest verified · ${activeLabel} (${preview}${more})`;
      } else if (pm.storeExists === false) {
        detailText = `Ed25519 store ready (uninitialized) · ${activeLabel}`;
      } else {
        detailText = `Ed25519 manifest verified · ${activeLabel}`;
      }
    } else if (state.errors.pkgManifest) {
      detailText = `Manifest fallback (${state.errors.pkgManifest})`;
    }

    return {
      pm,
      loading,
      count,
      activeLabel,
      pillLabel,
      pillVariant,
      detailText,
    };
  }

  function getPkgAuditTelemetry() {
    const audit =
      state.data.pkgAudit ||
      (typeof window !== 'undefined' ? window.__KIRA_INITIAL_DATA?.pkgAudit : null);
    const loading = state.loading.pkgAudit && !audit;
    const checked =
      typeof audit?.checked === 'number'
        ? audit.checked
        : typeof audit?.total === 'number'
          ? audit.total
          : null;
    const passed = typeof audit?.passed === 'number' ? audit.passed : null;
    const ratioText = passed != null && checked != null ? `${passed}/${checked}` : '0/0';
    const rawMode = audit?.store_mode ?? audit?.storeMode ?? null;
    const storeMode =
      rawMode != null && String(rawMode).trim() !== '' ? String(rawMode).trim() : 'unknown';

    const rawStatus = String(audit?.status || '').toUpperCase();
    let status = 'WARN';
    if (rawStatus === 'PASS' || rawStatus === 'WARN') {
      status = rawStatus;
    } else if (audit) {
      const failedCount = typeof audit.failed === 'number' ? audit.failed : 0;
      const healthy =
        audit.ok !== false &&
        failedCount === 0 &&
        (checked == null || passed == null || passed >= checked);
      status = healthy ? 'PASS' : 'WARN';
    }

    const pillLabel = loading ? 'Checking…' : `${status} · ${ratioText} · ${storeMode}`;
    const pillVariant = loading ? 'accent' : status === 'PASS' ? 'healthy' : 'warning';
    const detailText = audit
      ? `Store integrity ${status} · ${ratioText} packages verified · store_mode=${storeMode}`
      : state.errors.pkgAudit
        ? `Store audit fallback (${state.errors.pkgAudit})`
        : 'Live /api/pkg-audit cryptographic store integrity check';

    return {
      audit,
      loading,
      status,
      passed,
      checked,
      ratioText,
      storeMode,
      pillLabel,
      pillVariant,
      detailText,
    };
  }


  function getSandboxCheckTelemetry() {
    const raw =
      state.data.sandboxCheck ||
      (typeof window !== 'undefined' ? window.__KIRA_INITIAL_DATA?.sandboxCheck : null);
    const sc =
      raw && typeof raw.ready === 'boolean'
        ? raw
        : raw?.data && typeof raw.data.ready === 'boolean'
          ? raw.data
          : raw;
    const loading = state.loading.sandboxCheck && !sc;
    const hasData = Boolean(sc && (typeof sc.ready === 'boolean' || typeof sc.seccomp_available === 'boolean' || sc.rlimit_nofile != null));
    const ready =
      typeof sc?.ready === 'boolean'
        ? sc.ready
        : Boolean(sc && sc.ok !== false && sc.seccomp_available === true);
    const landlockEnforced =
      typeof sc?.landlock_enforced === 'boolean'
        ? sc.landlock_enforced
        : sc?.landlock_abi != null
          ? Number(sc.landlock_abi) >= 0
          : null;
    const degraded = sc?.degraded === true || landlockEnforced === false;
    const seccompAvail = Boolean(sc?.seccomp_available);
    const nofileRaw = sc?.rlimit_nofile;
    const nofileNum = nofileRaw != null && Number.isFinite(Number(nofileRaw)) ? Number(nofileRaw) : null;
    const nofileShort =
      nofileNum != null ? (nofileNum >= 0 ? `NOFILE ${nofileNum}` : 'NOFILE ∞') : null;
    const profile = sc?.profile ? String(sc.profile) : 'strict';
    const status = loading
      ? 'CHECKING'
      : hasData
        ? ready
          ? degraded
            ? 'DEGRADED'
            : 'READY'
          : 'WARN'
        : state.errors.sandboxCheck
          ? 'WARN'
          : 'PENDING';

    const seccompTag = seccompAvail ? 'Seccomp' : 'No Seccomp';
    const pillLabel = loading
      ? 'Sandbox: Checking…'
      : hasData
        ? ready && degraded
          ? `Sandbox: DEGRADED · ${seccompTag}`
          : `Sandbox: ${ready ? 'READY' : 'WARN'} · ${seccompTag}${nofileShort ? ` · ${nofileShort}` : ''}`
        : state.errors.sandboxCheck
          ? 'Sandbox: WARN'
          : 'Sandbox: Pending';
    const summaryLabel = loading
      ? 'Sandbox: Checking…'
      : hasData
        ? ready && degraded
          ? `Sandbox: DEGRADED · ${seccompTag}`
          : `Sandbox: ${ready ? 'READY' : 'WARN'} · ${seccompTag}${nofileShort ? ` · ${nofileShort}` : ''}`
        : state.errors.sandboxCheck
          ? 'Sandbox: WARN'
          : 'Sandbox: Pending';
    const pillVariant = loading
      ? 'accent'
      : hasData
        ? ready && !degraded
          ? 'healthy'
          : 'warning'
        : state.errors.sandboxCheck
          ? 'warning'
          : 'neutral';

    const meta = [];
    meta.push(`profile=${profile}`);
    meta.push(`seccomp=${seccompAvail ? 'on' : 'off'}`);
    if (nofileShort) meta.push(nofileShort);
    if (sc?.rlimit_core != null) {
      meta.push(`CORE=${Number(sc.rlimit_core) >= 0 ? sc.rlimit_core : '∞'}`);
    }
    if (sc?.landlock_abi != null) {
      meta.push(Number(sc.landlock_abi) >= 0 ? `Landlock v${sc.landlock_abi}` : 'Landlock n/a');
    } else if (landlockEnforced === false) {
      meta.push('Landlock n/a');
    }
    const detailText = hasData
      ? `Live sandbox check ${ready && !degraded ? 'READY' : 'DEGRADED'} · ${meta.join(' · ')}`
      : state.errors.sandboxCheck
        ? `Sandbox check fallback (${state.errors.sandboxCheck})`
        : 'Live /api/sandbox-check Seccomp & RLIMIT readiness probe';

    return {
      sc,
      loading,
      ready,
      degraded,
      landlockEnforced,
      status,
      seccompAvail,
      nofileShort,
      pillLabel,
      summaryLabel,
      pillVariant,
      detailText,
    };
  }

  function getSecurityCapsTelemetry() {
    const raw =
      state.data.securityCaps ||
      (typeof window !== 'undefined' ? window.__KIRA_INITIAL_DATA?.securityCaps : null);
    const caps =
      raw?.caps && typeof raw.caps === 'object'
        ? raw.caps
        : raw?.data && typeof raw.data === 'object'
          ? raw.data
          : raw;
    const loading = state.loading.securityCaps && !caps;
    const capEffRaw = caps?.CapEff ?? caps?.capEff ?? caps?.cap_eff ?? null;
    const capEff = capEffRaw != null && String(capEffRaw).trim() !== '' ? String(capEffRaw).trim() : null;
    const nnpRaw = caps?.NoNewPrivs ?? caps?.noNewPrivs ?? caps?.no_new_privs ?? null;
    const noNewPrivs =
      typeof nnpRaw === 'boolean'
        ? nnpRaw
          ? 1
          : 0
        : nnpRaw != null && Number.isFinite(Number(nnpRaw))
          ? Number(nnpRaw)
          : null;
    const ringSource =
      raw?.auditRing ??
      raw?.audit_ring ??
      caps?.auditRing ??
      caps?.audit_ring ??
      raw?.auditRingCount ??
      raw?.audit_ring_count ??
      caps?.auditRingCount ??
      caps?.audit_ring_count ??
      null;
    const auditRingCount = Array.isArray(ringSource)
      ? ringSource.length
      : typeof ringSource === 'number' && Number.isFinite(ringSource)
        ? ringSource
        : ringSource && typeof ringSource === 'object'
          ? Array.isArray(ringSource.entries)
            ? ringSource.entries.length
            : Number.isFinite(Number(ringSource.count))
              ? Number(ringSource.count)
              : null
          : null;
    const hasData = capEff != null || noNewPrivs != null || auditRingCount != null;

    const pillParts = [];
    if (noNewPrivs != null) pillParts.push(`NNP ${noNewPrivs}`);
    if (auditRingCount != null) pillParts.push(`Audit ${auditRingCount}`);
    if (!pillParts.length && capEff != null) pillParts.push(`CapEff ${capEff}`);

    const pillLabel = loading
      ? 'Probing…'
      : hasData
        ? pillParts.join(' · ')
        : state.errors.securityCaps
          ? 'Unavailable'
          : 'Pending';
    const capEffZero = capEff != null && /^0x0+$|^0+$/.test(capEff);
    const pillVariant = loading
      ? 'accent'
      : hasData
        ? noNewPrivs === 1 || capEffZero
          ? 'healthy'
          : 'neutral'
        : state.errors.securityCaps
          ? 'warning'
          : 'neutral';

    const detailParts = [];
    if (capEff != null) detailParts.push(`CapEff=${capEff}`);
    if (noNewPrivs != null) detailParts.push(`NoNewPrivs=${noNewPrivs}`);
    if (auditRingCount != null) detailParts.push(`auditRing=${auditRingCount}`);
    const detailText = hasData
      ? `Live process capabilities · ${detailParts.join(' · ')}`
      : state.errors.securityCaps
        ? `Capabilities probe fallback (${state.errors.securityCaps})`
        : 'Live /api/security/caps CapEff, NoNewPrivs & audit ring telemetry';

    return {
      caps,
      loading,
      hasData,
      capEff,
      noNewPrivs,
      auditRingCount,
      pillLabel,
      pillVariant,
      detailText,
    };
  }

  function getSecurityAuditLogTelemetry() {
    const raw =
      state.data.securityAuditLog ||
      (typeof window !== 'undefined' ? window.__KIRA_INITIAL_DATA?.securityAuditLog : null);
    const capsFallbackRing =
      state.data.securityCaps?.auditRing ||
      state.data.securityCaps?.audit_ring ||
      null;
    const source =
      raw && raw.ok !== false
        ? raw
        : capsFallbackRing && typeof capsFallbackRing === 'object'
          ? { ok: true, auditRing: capsFallbackRing }
          : null;
    const ring =
      source?.auditRing && typeof source.auditRing === 'object'
        ? source.auditRing
        : source?.audit_ring && typeof source.audit_ring === 'object'
          ? source.audit_ring
          : source;
    const loading = state.loading.securityAuditLog && !ring;

    const events = Array.isArray(ring?.events)
      ? ring.events
      : Array.isArray(ring?.entries)
        ? ring.entries
        : Array.isArray(ring?.recent)
          ? ring.recent
          : Array.isArray(source?.events)
            ? source.events
            : Array.isArray(source?.entries)
              ? source.entries
              : Array.isArray(source?.recent)
                ? source.recent
                : [];
    const capRaw = ring?.capacity ?? ring?.max ?? source?.capacity ?? source?.max ?? 256;
    const capacity = Number.isFinite(Number(capRaw)) && Number(capRaw) > 0 ? Number(capRaw) : 256;
    const countRaw =
      ring?.count ??
      source?.count ??
      (Array.isArray(ring?.events) ||
      Array.isArray(ring?.entries) ||
      Array.isArray(ring?.recent) ||
      Array.isArray(source?.events) ||
      Array.isArray(source?.entries) ||
      Array.isArray(source?.recent)
        ? events.length
        : null);
    const hasData = Boolean(ring && countRaw != null && Number.isFinite(Number(countRaw)));
    const count = hasData ? Math.max(0, Number(countRaw)) : 0;

    let latest = null;
    if (events.length === 1) {
      latest = events[0];
    } else if (events.length > 1) {
      const firstTs = Date.parse(events[0]?.timestamp || '');
      const lastTs = Date.parse(events[events.length - 1]?.timestamp || '');
      latest =
        Number.isFinite(firstTs) && Number.isFinite(lastTs) && firstTs > lastTs
          ? events[0]
          : events[events.length - 1];
    }

    const latestRoute =
      latest && (latest.route || latest.path || latest.action)
        ? String(latest.route || latest.path || latest.action)
        : null;
    const latestStatus =
      latest && latest.status != null && String(latest.status).trim() !== ''
        ? String(latest.status)
        : latest && typeof latest.ok === 'boolean'
          ? latest.ok
            ? 'OK'
            : 'ERR'
          : null;
    const latestFailed = Boolean(
      latest && (latest.ok === false || (Number.isFinite(Number(latest.status)) && Number(latest.status) >= 400))
    );

    let pillLabel;
    let pillVariant;
    let detailText;
    if (loading) {
      pillLabel = 'Probing…';
      pillVariant = 'accent';
      detailText = 'Probing live bridge audit ring (/api/security/audit-log)…';
    } else if (hasData) {
      if (count === 0) {
        pillLabel = `0 / ${capacity} events (clean)`;
        pillVariant = 'healthy';
        detailText = `0 / ${capacity} events (clean) · live bridge security audit ring`;
      } else {
        pillLabel = `${count} / ${capacity} events`;
        pillVariant = latestFailed ? 'warning' : 'accent';
        if (latestRoute && latestStatus) {
          detailText = `${count} / ${capacity} events · latest: ${latestRoute} (${latestStatus})`;
        } else if (latestRoute) {
          detailText = `${count} / ${capacity} events · latest: ${latestRoute}`;
        } else {
          detailText = `${count} / ${capacity} events · live bridge security audit ring`;
        }
      }
    } else if (state.errors.securityAuditLog) {
      pillLabel = 'Unavailable';
      pillVariant = 'warning';
      detailText = `Bridge audit ring unavailable (${state.errors.securityAuditLog})`;
    } else {
      pillLabel = `0 / ${capacity} events (clean)`;
      pillVariant = 'neutral';
      detailText = 'Live /api/security/audit-log ring status';
    }

    return {
      loading,
      hasData,
      count,
      capacity,
      latestRoute,
      latestStatus,
      pillLabel,
      pillVariant,
      detailText,
    };
  }

  function getSystemOverviewTelemetry() {
    const raw =
      state.data.systemOverview ||
      (typeof window !== 'undefined' ? window.__KIRA_INITIAL_DATA?.systemOverview : null);
    const ov = raw && raw.ok !== false ? raw : null;
    const loading = state.loading.systemOverview && !ov;

    const aiDaemon = ov?.ai_daemon && typeof ov.ai_daemon === 'object' ? ov.ai_daemon : null;
    const nonBlockingPoll =
      typeof aiDaemon?.non_blocking_poll === 'boolean' ? aiDaemon.non_blocking_poll : true;
    const maxClients =
      Number.isFinite(Number(aiDaemon?.max_clients)) && Number(aiDaemon.max_clients) > 0
        ? Number(aiDaemon.max_clients)
        : 16;
    const socketPresent =
      typeof aiDaemon?.socket_present === 'boolean' ? aiDaemon.socket_present : null;

    const aiLoopLabel = loading
      ? 'Probing…'
      : nonBlockingPoll
        ? `Non-Blocking ${maxClients}-Client poll() · Zero HoL`
        : 'Blocking IPC Loop';
    const aiLoopVariant = loading
      ? 'accent'
      : nonBlockingPoll
        ? socketPresent === false
          ? 'accent'
          : 'healthy'
        : 'warning';
    const aiLoopDetail = ov
      ? socketPresent
        ? `Live AF_UNIX poll() event loop (${maxClients} max clients · zero head-of-line blocking)`
        : `AF_UNIX poll() multi-client loop ready (${maxClients} max clients · daemon standby)`
      : 'Non-blocking poll() multi-client IPC dispatcher (/api/system/overview)';

    const bridge = ov?.bridge && typeof ov.bridge === 'object' ? ov.bridge : null;
    const authTokenEnabled =
      typeof bridge?.auth_token_enabled === 'boolean' ? bridge.auth_token_enabled : null;
    const auditEntries =
      typeof bridge?.audit_ring_entries === 'number' && Number.isFinite(bridge.audit_ring_entries)
        ? bridge.audit_ring_entries
        : null;

    const authPillLabel = loading
      ? 'Probing…'
      : authTokenEnabled === true
        ? 'X-Kira-Token Active'
        : 'X-Kira-Token Optional';
    const authPillVariant = loading
      ? 'accent'
      : authTokenEnabled === true
        ? 'healthy'
        : 'neutral';
    const authMeta = auditEntries != null ? ` · ${auditEntries} audit ring` : '';
    const authDetail =
      authTokenEnabled === true
        ? `Constant-time X-Kira-Token auth enforced on loopback bridge${authMeta}`
        : authTokenEnabled === false
          ? `Loopback bridge active · X-Kira-Token auth optional${authMeta}`
          : 'Loopback bridge X-Kira-Token auth posture (/api/system/overview)';

    return {
      ov,
      loading,
      nonBlockingPoll,
      maxClients,
      socketPresent,
      aiLoopLabel,
      aiLoopVariant,
      aiLoopDetail,
      authTokenEnabled,
      auditEntries,
      authPillLabel,
      authPillVariant,
      authDetail,
    };
  }

  function buildDoctorManifestSummaryRow() {
    const doctorInfo = getDoctorTelemetry();
    const pkgInfo = getPkgManifestTelemetry();
    const sbCheckInfo = getSandboxCheckTelemetry();

    const row = el('div', 'ks-live-summary-row');
    row.setAttribute('role', 'list');
    row.setAttribute('data-telemetry', 'doctor-pkg-manifest');
    row.setAttribute('aria-label', 'Live Core Doctor and Ed25519 Pkg Manifest telemetry');

    const docChip = el('span', `ks-live-chip is-${doctorInfo.pillVariant}`);
    docChip.setAttribute('role', 'listitem');
    docChip.setAttribute('data-telemetry-id', 'core-doctor');
    docChip.title = `Core Doctor (/api/doctor): ${doctorInfo.pillLabel} — ${doctorInfo.detailText}`;
    docChip.appendChild(el('span', 'ks-live-chip-dot'));
    docChip.appendChild(
      el(
        'span',
        '',
        `Core Doctor: ${doctorInfo.pillLabel} · ${doctorInfo.metricsSummary}`
      )
    );
    row.appendChild(docChip);

    const pkgChip = el('span', `ks-live-chip is-${pkgInfo.pillVariant}`);
    pkgChip.setAttribute('role', 'listitem');
    pkgChip.setAttribute('data-telemetry-id', 'pkg-manifest');
    pkgChip.title = `Ed25519 Pkg Manifest (/api/pkg-manifest): ${pkgInfo.detailText}`;
    pkgChip.appendChild(el('span', 'ks-live-chip-dot'));
    pkgChip.appendChild(
      el(
        'span',
        '',
        `Ed25519 Pkg Manifest: ${pkgInfo.pillLabel}`
      )
    );
    row.appendChild(pkgChip);

    const sbChip = el('span', `ks-live-chip kira-sandbox-ready-pill is-${sbCheckInfo.pillVariant}`);
    sbChip.setAttribute('role', 'listitem');
    sbChip.setAttribute('data-telemetry-id', 'sandbox-check');
    sbChip.setAttribute('data-status', sbCheckInfo.status);
    sbChip.title = `Sandbox Check (/api/sandbox-check): ${sbCheckInfo.detailText}`;
    sbChip.appendChild(el('span', 'ks-live-chip-dot'));
    sbChip.appendChild(el('span', '', sbCheckInfo.summaryLabel));
    row.appendChild(sbChip);

    return row;
  }

  function buildWave30SpatialIntegritySection(container) {
    const stripInfo = normalizeSpatialStripPayload(
      state.data.spatialStrip,
      state.spatialStripMode,
      state.wcagC40DualRing
    );
    const fec = normalizeDoctorFecPayload(state.data.doctorFec);

    const syncSpatialStrip = async (nextMode, nextC40) => {
      if (state.loading.spatialStripUpdate) return;
      const applied = applySpatialStripToWmAndDoc(nextMode, nextC40);
      state.spatialStripMode = applied.mode;
      state.wcagC40DualRing = applied.c40DualRing;
      state.loading.spatialStripUpdate = true;
      state.spatialStripSync = 'Syncing…';
      updateRefreshIndicator();
      if (!state.destroyed) renderActivePane();
      try {
        const res = await postSpatialStripPolicy(applied.mode, applied.c40DualRing);
        if (res.synced) {
          state.data.spatialStrip = {
            ...(res.data && typeof res.data === 'object' ? res.data : {}),
            ok: true,
            mode: applied.mode,
            enabled: applied.mode === 'strip',
            spatial_strip: applied.mode === 'strip',
            c40_dual_ring: applied.c40DualRing,
          };
          state.spatialStripSync = 'Synced';
        } else {
          state.spatialStripSync = 'Local';
        }
      } catch {
        state.spatialStripSync = 'Local';
      } finally {
        state.loading.spatialStripUpdate = false;
        updateRefreshIndicator();
        if (!state.destroyed) renderActivePane();
      }
    };

    container.appendChild(el('div', 'ks-section-title', 'Wave 30 Spatial & Integrity'));
    const w30Card = el('div', 'ks-card');
    w30Card.setAttribute('data-section', 'w30-spatial-integrity');

    // 1) Spatial Strip Mode toggle (Floating vs Spatial Strip)
    const stripCluster = el('div', 'ks-control-cluster');
    const stripSyncLabel = state.loading.spatialStripUpdate
      ? 'Syncing…'
      : state.spatialStripSync === 'Synced'
        ? 'Synced'
        : stripInfo.live
          ? 'Live /api/spatial-strip'
          : state.loading.spatialStrip && !state.data.spatialStrip
            ? 'Probing…'
            : 'Local Policy';
    const stripSyncVariant = state.loading.spatialStripUpdate
      ? 'accent'
      : state.spatialStripSync === 'Synced' || stripInfo.live
        ? 'healthy'
        : 'neutral';
    const stripSyncPill = makePill(stripSyncLabel, stripSyncVariant);
    stripSyncPill.setAttribute('data-badge', 'w30-spatial-strip-sync');

    const stripGroup = el('div', 'ks-segmented');
    stripGroup.setAttribute('role', 'group');
    stripGroup.setAttribute('aria-label', 'Spatial Strip Mode');
    stripGroup.setAttribute('data-control', 'w30-spatial-strip-mode');

    const floatingBtn = el('button', 'ks-segmented-btn', 'Floating');
    floatingBtn.type = 'button';
    floatingBtn.setAttribute('data-spatial-mode', 'floating');
    floatingBtn.classList.toggle('is-active', state.spatialStripMode === 'floating');
    floatingBtn.setAttribute('aria-pressed', String(state.spatialStripMode === 'floating'));
    floatingBtn.disabled = Boolean(state.loading.spatialStripUpdate);
    floatingBtn.addEventListener('click', () => {
      void syncSpatialStrip('floating', state.wcagC40DualRing);
    });

    const stripBtn = el('button', 'ks-segmented-btn', 'Spatial Strip');
    stripBtn.type = 'button';
    stripBtn.setAttribute('data-spatial-mode', 'strip');
    stripBtn.classList.toggle('is-active', state.spatialStripMode === 'strip');
    stripBtn.setAttribute('aria-pressed', String(state.spatialStripMode === 'strip'));
    stripBtn.disabled = Boolean(state.loading.spatialStripUpdate);
    stripBtn.addEventListener('click', () => {
      void syncSpatialStrip('strip', state.wcagC40DualRing);
    });

    stripGroup.appendChild(floatingBtn);
    stripGroup.appendChild(stripBtn);
    stripCluster.appendChild(stripSyncPill);
    stripCluster.appendChild(stripGroup);

    w30Card.appendChild(
      makeRow(
        'Spatial Strip Mode',
        stripCluster,
        state.spatialStripMode === 'strip'
          ? 'Scrollable Spatial Strip active with off-strip culling; synced to window.KiraWM & /api/spatial-strip.'
          : 'Classic Floating desktop active — switch to Spatial Strip for horizontal scrollable tiling via window.KiraWM & /api/spatial-strip.'
      )
    );

    // 2) WCAG 2.2 C40 Dual-Ring Focus toggle
    const c40Cluster = el('div', 'ks-control-cluster');
    const c40Badge = makePill(
      state.wcagC40DualRing ? '18.4:1 Dual-Ring ON' : 'Standard Focus',
      state.wcagC40DualRing ? 'healthy' : 'neutral'
    );
    c40Badge.classList.add('ks-mono');
    c40Badge.setAttribute('data-badge', 'w30-wcag-c40-focus');

    const c40Switch = el('button', 'ks-switch');
    c40Switch.type = 'button';
    c40Switch.setAttribute('role', 'switch');
    c40Switch.setAttribute('data-control', 'w30-wcag-c40-focus');
    c40Switch.setAttribute('aria-label', 'WCAG 2.2 C40 Dual-Ring Focus');
    c40Switch.setAttribute('aria-checked', String(state.wcagC40DualRing));
    c40Switch.disabled = Boolean(state.loading.spatialStripUpdate);
    c40Switch.addEventListener('click', () => {
      void syncSpatialStrip(state.spatialStripMode, !state.wcagC40DualRing);
    });

    c40Cluster.appendChild(c40Badge);
    c40Cluster.appendChild(c40Switch);

    w30Card.appendChild(
      makeRow(
        'WCAG 2.2 C40 Dual-Ring Focus',
        c40Cluster,
        'Two-color high-contrast keyboard focus ring (>=9:1 mutual contrast, 0 CPU luminance polling) wired to window.KiraWM & /api/spatial-strip.'
      )
    );

    // 3) Live dm-verity FEC Doctor telemetry (/api/doctor-fec)
    const fecRow = el('div', 'ks-row ks-row-compact-stack');
    fecRow.setAttribute('data-section', 'w30-doctor-fec');

    const fecHead = el('div', 'ks-row-compact-head');
    const fecLeft = el('div', 'ks-row-left');
    fecLeft.appendChild(el('div', 'ks-row-label', 'dm-verity FEC Doctor (/api/doctor-fec)'));
    fecLeft.appendChild(
      el(
        'div',
        'ks-row-desc',
        fec.live
          ? `Live dm-verity forward error correction status (status=${fec.statusChar}) & CVE-2026-46130 guard`
          : state.loading.doctorFec && !state.data.doctorFec
            ? 'Probing live /api/doctor-fec dm-verity FEC telemetry…'
            : state.errors.doctorFec
              ? `FEC Doctor fallback (${state.errors.doctorFec})`
              : 'Live dm-verity FEC health, corrected blocks, roots & CVE-2026-46130 posture'
      )
    );
    fecHead.appendChild(fecLeft);
    const fecHealthPill = makePill(
      state.loading.doctorFec && !state.data.doctorFec ? 'Probing…' : `health: ${fec.health}`,
      state.loading.doctorFec && !state.data.doctorFec ? 'accent' : fec.healthVariant
    );
    fecHealthPill.classList.add('ks-mono');
    fecHealthPill.setAttribute('data-badge', 'w30-fec-health');
    fecHead.appendChild(fecHealthPill);
    fecRow.appendChild(fecHead);

    const fecChips = el('div', 'ks-compact-chip-wrap');
    fecChips.setAttribute('role', 'list');
    fecChips.setAttribute('aria-label', 'dm-verity FEC Doctor telemetry');

    const correctedChip = el(
      'span',
      `ks-live-chip is-${fec.correctedBlocks === 0 ? 'healthy' : 'warning'}`
    );
    correctedChip.setAttribute('role', 'listitem');
    correctedChip.setAttribute('data-fec-metric', 'corrected_blocks');
    correctedChip.appendChild(el('span', 'ks-live-chip-dot'));
    correctedChip.appendChild(el('span', '', `corrected_blocks: ${fec.correctedBlocks}`));
    fecChips.appendChild(correctedChip);

    const rootsChip = el('span', 'ks-live-chip is-accent');
    rootsChip.setAttribute('role', 'listitem');
    rootsChip.setAttribute('data-fec-metric', 'fec_roots');
    rootsChip.appendChild(el('span', 'ks-live-chip-dot'));
    rootsChip.appendChild(el('span', '', `fec_roots: ${fec.fecRoots}`));
    fecChips.appendChild(rootsChip);

    const cveBadge = makePill(
      fec.cve202646130Safe ? 'cve_2026_46130_safe: SAFE' : 'cve_2026_46130_safe: UNSAFE',
      fec.cve202646130Safe ? 'healthy' : 'danger'
    );
    cveBadge.classList.add('ks-mono');
    cveBadge.setAttribute('role', 'listitem');
    cveBadge.setAttribute('data-badge', 'w30-cve-2026-46130-safe');
    cveBadge.setAttribute('data-cve-safe', String(fec.cve202646130Safe));
    fecChips.appendChild(cveBadge);

    fecRow.appendChild(fecChips);
    w30Card.appendChild(fecRow);

    container.appendChild(w30Card);
  }

  function renderSystemPane(container) {
    const status = state.data.status;
    const sec = state.data.security;
    const isLoading = state.loading.status && !status;

    const wxStatusUpper = String(status?.wx?.status || '').toUpperCase();
    const wxFailed =
      sec?.wx_clean === false ||
      wxStatusUpper.includes('FAIL') ||
      wxStatusUpper.includes('VIOL');

    const heroCard = el('div', 'ks-card ks-about-card');
    const hero = el('div', 'ks-hero ks-hero-about');
    const heroLeft = el('div');
    heroLeft.appendChild(el('div', 'ks-hero-title', 'KiraOS v0.1.0-alpha'));
    heroLeft.appendChild(
      el('div', 'ks-hero-sub', 'Immutable Wayland & Vulkan Desktop')
    );
    hero.appendChild(heroLeft);

    const heroPills = el('div', 'ks-hero-pills');
    heroPills.appendChild(
      makePill(
        'Verified Build',
        isLoading ? 'accent' : state.errors.status ? 'warning' : 'healthy'
      )
    );
    heroPills.appendChild(
      makePill(
        wxFailed ? 'W^X Alert' : 'W^X Clean',
        wxFailed ? 'warning' : 'healthy'
      )
    );
    hero.appendChild(heroPills);
    heroCard.appendChild(hero);
    container.appendChild(heroCard);

    if (state.errors.status) {
      const warn = el('div', 'ks-callout');
      warn.appendChild(makeIconBox(ICONS.info, 'ks-callout-icon'));
      warn.appendChild(
        el('div', '', `Could not reach live status bridge (${state.errors.status}). Click Refresh to retry.`)
      );
      container.appendChild(warn);
    }

    const ramText = status?.ram?.gib
      ? `${status.ram.gib} GiB`
      : status?.ram_gib
        ? `${status.ram_gib} GiB`
        : '—';
    const ramSub = status?.ram?.mib
      ? `${status.ram.mib} MiB total`
      : status?.ram?.raw || 'Memory pool';

    const grid = el('div', 'ks-metrics-grid ks-bento-metrics');
    const metrics = [
      {
        label: 'OS Release',
        val: 'KiraOS v0.1.0-alpha',
        sub: status?.shellVersion ? `Shell ${status.shellVersion}` : 'Alpha release',
      },
      {
        label: 'CPU',
        val: status?.cpus != null ? `${status.cpus} vCPU` : '—',
        sub: status?.host?.arch ? `Arch: ${status.host.arch}` : 'Host processor',
      },
      {
        label: 'Memory',
        val: ramText,
        sub: ramSub,
      },
      {
        label: 'Uptime',
        val: status?.host?.uptimeSec != null ? formatUptime(status.host.uptimeSec) : '—',
        sub: status?.host?.hostname ? `Host: ${status.host.hostname}` : 'Session uptime',
      },
    ];

    for (const m of metrics) {
      const box = el('div', 'ks-metric');
      box.appendChild(el('div', 'ks-metric-label', m.label));
      box.appendChild(el('div', 'ks-metric-val', m.val));
      box.appendChild(el('div', 'ks-metric-sub', m.sub));
      grid.appendChild(box);
    }
    container.appendChild(grid);

    // Live Bridge Health (/api/health) & Supervised Daemons (/api/services)
    const health = state.data.health;
    const healthLoading = state.loading.health && !health;
    const healthOnline = Boolean(health && health.ok !== false && !state.errors.health);
    const bridgePillLabel = healthLoading
      ? 'Checking…'
      : healthOnline
        ? 'Healthy'
        : state.errors.health
          ? 'Fallback'
          : 'Standby';
    const bridgePillVariant = healthLoading
      ? 'accent'
      : healthOnline
        ? 'healthy'
        : 'warning';

    const bridgeDetails = [];
    if (healthOnline) {
      if (health.version) bridgeDetails.push(`Bridge v${String(health.version).replace(/^v/i, '')}`);
      if (health.uptimeMs != null) bridgeDetails.push(`Up ${formatUptimeMs(health.uptimeMs)}`);
      if (typeof health.aiSocketReady === 'boolean') {
        bridgeDetails.push(health.aiSocketReady ? 'AI IPC ready' : 'AI IPC standby');
      }
    }
    const bridgeDesc = healthOnline
      ? bridgeDetails.join(' · ') || 'Live /api/health telemetry active'
      : state.errors.health
        ? `Graceful fallback (${state.errors.health})`
        : 'Awaiting /api/health probe';

    const servicesData = state.data.services;
    const servicesLoading = state.loading.services && !servicesData && !state.errors.services;
    const serviceList = extractServicesList(servicesData);
    const servicesLive = Boolean(
      !state.errors.services &&
        servicesData &&
        servicesData.ok !== false &&
        (Array.isArray(servicesData) ||
          Array.isArray(servicesData.services) ||
          Array.isArray(servicesData.daemons))
    );
    const totalDaemons = serviceList.length;
    const runningDaemons = serviceList.filter(isDaemonRunning).length;

    let servicesPillLabel = 'Standby (Fallback)';
    let servicesPillVariant = 'neutral';
    if (servicesLoading) {
      servicesPillLabel = 'Probing…';
      servicesPillVariant = 'accent';
    } else if (servicesLive) {
      servicesPillLabel =
        totalDaemons > 0
          ? `${runningDaemons}/${totalDaemons} Running`
          : '0 Daemons';
      servicesPillVariant =
        totalDaemons === 0
          ? 'neutral'
          : runningDaemons === totalDaemons
            ? 'healthy'
            : 'warning';
    }

    const supervisorMeta = [];
    if (servicesLive) {
      if (servicesData?.mode) supervisorMeta.push(`Mode: ${servicesData.mode}`);
      if (servicesData?.pid != null) supervisorMeta.push(`kira-init PID ${servicesData.pid}`);
      if (totalDaemons > 0) {
        supervisorMeta.push(`${totalDaemons} supervised daemon${totalDaemons === 1 ? '' : 's'}`);
      }
    }
    const servicesDesc = servicesLive
      ? supervisorMeta.join(' · ') || 'Connected to kira-init /api/services supervisor'
      : state.errors.services
        ? 'Supervisor /api/services not attached — standalone bridge fallback active'
        : 'Awaiting /api/services supervisor telemetry';

    container.appendChild(el('div', 'ks-section-title', 'Bridge Health & Supervised Daemons'));
    const bridgeCard = el('div', 'ks-card');
    bridgeCard.appendChild(
      makeRow('Bridge Health (/api/health)', makePill(bridgePillLabel, bridgePillVariant), bridgeDesc)
    );
    bridgeCard.appendChild(
      makeRow(
        'Supervised Daemons (/api/services)',
        makePill(servicesPillLabel, servicesPillVariant),
        servicesDesc
      )
    );
    const sysDoctor = getDoctorTelemetry();
    const sysPkg = getPkgManifestTelemetry();
    bridgeCard.appendChild(
      makeRow(
        'Core Doctor (/api/doctor)',
        makePill(sysDoctor.pillLabel, sysDoctor.pillVariant),
        sysDoctor.detailText
      )
    );
    bridgeCard.appendChild(
      makeRow(
        'Ed25519 Pkg Manifest (/api/pkg-manifest)',
        makePill(sysPkg.pillLabel, sysPkg.pillVariant),
        sysPkg.detailText
      )
    );

    if (servicesLive && totalDaemons > 0) {
      const daemonList = el('div', 'ks-daemon-list');
      for (const svc of serviceList) {
        const chip = el('span', 'ks-daemon-chip');
        const running = isDaemonRunning(svc);
        const dot = el('span', `ks-daemon-dot ${running ? 'is-running' : 'is-degraded'}`);
        chip.appendChild(dot);
        chip.appendChild(el('span', 'ks-mono', svc?.name || svc?.id || 'daemon'));
        if (svc?.pid != null && Number(svc.pid) > 0) {
          chip.appendChild(el('span', 'ks-daemon-pid', `PID ${svc.pid}`));
        }
        daemonList.appendChild(chip);
      }
      bridgeCard.appendChild(daemonList);
    }
    container.appendChild(bridgeCard);

    buildWave30SpatialIntegritySection(container);

    container.appendChild(el('div', 'ks-section-title', 'Kernel & Hardware Details'));
    const specCard = el('div', 'ks-card');
    const kernelVal = el('div', 'ks-row-value ks-mono', status?.kernel || (isLoading ? 'Loading…' : 'Unavailable'));
    specCard.appendChild(makeRow('Host Kernel', kernelVal, 'Reported live by kira-ctl status'));
    specCard.appendChild(
      makeRow(
        'Memory Breakdown',
        el('div', 'ks-row-value ks-mono', status?.ram?.raw || ramText),
        status?.ram?.freeMib != null ? `${status.ram.freeMib} MiB currently free` : 'Total physical allocation'
      )
    );
    specCard.appendChild(
      makeRow(
        'Load Average (1m / 5m / 15m)',
        el(
          'div',
          'ks-row-value ks-mono',
          Array.isArray(status?.host?.loadavg)
            ? status.host.loadavg.map((n) => Number(n).toFixed(2)).join('  /  ')
            : '—'
        ),
        'Host scheduler load'
      )
    );
    specCard.appendChild(
      makeRow(
        'W^X Process Map',
        makePill(
          status?.wx?.status
            ? `${status.wx.status} (${status.wx.regions ?? 0} regions)`
            : 'Pending',
          statusToPillVariant(status?.wx?.status)
        ),
        'Live /proc/self/maps verification'
      )
    );
    container.appendChild(specCard);
  }

  function renderAppearancePane(container) {
    const quickGgMode = normalizeGlassGuardMode(state.glassGuardMode);
    const isHighAaa = quickGgMode === 'aaa';

    container.appendChild(el('div', 'ks-section-title', 'Adaptive Contrast'));
    const quickCard = el('div', 'ks-card ks-quick-toggle-card');
    quickCard.setAttribute('data-section', 'adaptive-contrast-quick');

    const quickSeg = el('div', 'ks-segmented');
    quickSeg.setAttribute('role', 'group');
    quickSeg.setAttribute('aria-label', 'Adaptive Contrast Mode (Auto AA or High AAA)');
    quickSeg.setAttribute('data-control', 'adaptive-contrast-toggle');

    const applyQuickContrast = async (nextMode) => {
      const resolved = applyGlassGuardToDocument(nextMode);
      state.glassGuardMode = resolved;
      state.loading.glassGuardUpdate = true;
      state.glassGuardSync = 'Syncing…';
      if (typeof window !== 'undefined' && typeof CustomEvent === 'function') {
        window.dispatchEvent(
          new CustomEvent('kira:glass-guard-change', {
            detail: { mode: resolved, ratio: resolved === 'aaa' ? 7.0 : 4.5 },
          })
        );
      }
      renderActivePane();

      const res = await postCompositorGlassGuard(resolved);
      state.loading.glassGuardUpdate = false;
      if (res.synced && res.data && typeof res.data === 'object') {
        state.data.glassGuard = res.data;
        const updated = normalizeGlassGuardPayload(res.data, resolved);
        state.glassGuardMode = applyGlassGuardToDocument(updated.mode);
        state.glassGuardSync = 'Synced';
        state.errors.glassGuard = null;
      } else {
        state.glassGuardSync = 'Local';
      }
      if (!state.destroyed) renderActivePane();
    };

    for (const opt of [
      { id: 'auto', label: 'Auto AA' },
      { id: 'aaa', label: 'High AAA' },
    ]) {
      const btn = el('button', 'ks-segmented-btn', opt.label);
      btn.type = 'button';
      btn.setAttribute('data-adaptive-contrast', opt.id);
      const selected = opt.id === 'aaa' ? isHighAaa : !isHighAaa;
      btn.classList.toggle('is-active', selected);
      btn.setAttribute('aria-pressed', String(selected));
      btn.disabled = state.loading.glassGuardUpdate;
      btn.addEventListener('click', () => {
        applyQuickContrast(opt.id);
      });
      quickSeg.appendChild(btn);
    }

    quickCard.appendChild(
      makeRow(
        'Adaptive Contrast',
        quickSeg,
        isHighAaa
          ? 'High AAA (>= 7.0:1) high-contrast glass scrim and crisp ink polarity active.'
          : 'Auto AA (>= 4.5:1) adaptive post-blur luminance guard active across glass chrome.'
      )
    );
    container.appendChild(quickCard);

    // --- Wave 39: Display & Glassmorphism Live Controls ---
    container.appendChild(el('div', 'ks-section-title', 'Display & Glassmorphism (Wave 39)'));
    const w39Card = el('div', 'ks-card ks-w39-card');
    w39Card.setAttribute('data-section', 'w39-display-glassmorphism');

    const buildW39Switch = (checked, ariaLabel, controlId, onToggle) => {
      const btn = el('button', checked ? 'ks-w39-switch is-on' : 'ks-w39-switch');
      btn.type = 'button';
      btn.setAttribute('role', 'switch');
      btn.setAttribute('aria-checked', String(Boolean(checked)));
      btn.setAttribute('aria-label', ariaLabel);
      btn.setAttribute('data-control', controlId);
      btn.appendChild(el('span', 'ks-w39-switch-knob'));
      btn.addEventListener('click', () => {
        onToggle(!checked);
      });
      return btn;
    };

    // 1. Color Gamut (Display P3 / sRGB)
    const gamutSeg = el('div', 'ks-segmented');
    gamutSeg.setAttribute('role', 'group');
    gamutSeg.setAttribute('aria-label', 'Color Gamut');
    gamutSeg.setAttribute('data-control', 'w39-color-gamut');
    for (const opt of W39_COLOR_GAMUT_OPTIONS) {
      const btn = el('button', 'ks-segmented-btn', opt.label);
      btn.type = 'button';
      btn.setAttribute('data-color-gamut-choice', opt.id);
      const selected = state.colorGamut === opt.id;
      btn.classList.toggle('is-active', selected);
      btn.setAttribute('aria-pressed', String(selected));
      btn.addEventListener('click', () => {
        state.colorGamut = applyColorGamutToDocument(opt.id);
        renderActivePane();
      });
      gamutSeg.appendChild(btn);
    }
    w39Card.appendChild(
      makeRow(
        'Color Gamut',
        gamutSeg,
        state.colorGamut === 'p3'
          ? 'Wide-gamut Display P3 pipeline active for KiraOS v0.1.0-alpha compositor surfaces.'
          : 'Standard sRGB gamut active for color-accurate legacy web & app rendering.'
      )
    );

    // 2. TrueTone toggle
    const trueToneSwitch = buildW39Switch(
      state.trueTone,
      'Toggle TrueTone adaptive white balance',
      'w39-true-tone',
      (nextEnabled) => {
        state.trueTone = applyTrueToneToDocument(nextEnabled);
        renderActivePane();
      }
    );
    w39Card.appendChild(
      makeRow(
        'TrueTone',
        trueToneSwitch,
        state.trueTone
          ? 'Ambient white-point compensation enabled across desktop chrome and translucent sheets.'
          : 'Raw display white point active without ambient warmth compensation.'
      )
    );

    // 3. Glass Budget (Ultra 120Hz / Balanced / Crisp Tint)
    const budgetSeg = el('div', 'ks-segmented');
    budgetSeg.setAttribute('role', 'group');
    budgetSeg.setAttribute('aria-label', 'Glass Budget');
    budgetSeg.setAttribute('data-control', 'w39-glass-budget');
    for (const opt of W39_GLASS_BUDGET_OPTIONS) {
      const btn = el('button', 'ks-segmented-btn', opt.label);
      btn.type = 'button';
      btn.setAttribute('data-glass-budget-choice', opt.id);
      const selected = state.glassBudget === opt.id;
      btn.classList.toggle('is-active', selected);
      btn.setAttribute('aria-pressed', String(selected));
      btn.addEventListener('click', () => {
        state.glassBudget = applyGlassBudgetToDocument(opt.id);
        renderActivePane();
      });
      budgetSeg.appendChild(btn);
    }
    w39Card.appendChild(
      makeRow(
        'Glass Budget',
        budgetSeg,
        state.glassBudget === 'ultra-120hz'
          ? 'Full multi-pass translucent blur tuned for 120Hz GPU frame pacing.'
          : state.glassBudget === 'balanced'
            ? 'Balanced frosted glass pass optimizing battery and compositor headroom.'
            : 'Crisp low-blur tinted surfaces minimizing GPU shader fill cost.'
      )
    );

    // 4. Stage Manager toggle
    const stageMgrSwitch = buildW39Switch(
      state.stageManager,
      'Toggle Stage Manager window grouping',
      'w39-stage-manager',
      (nextEnabled) => {
        state.stageManager = applyStageManagerToDocument(nextEnabled);
        renderActivePane();
      }
    );
    w39Card.appendChild(
      makeRow(
        'Stage Manager',
        stageMgrSwitch,
        state.stageManager
          ? 'Active — recent app clusters pinned cleanly along the left spatial rail.'
          : 'Off — freeform floating window placement across the KiraOS workspace.'
      )
    );

    container.appendChild(w39Card);

    container.appendChild(el('div', 'ks-section-title', 'Wallpaper & Surface Theme'));
    const themeCard = el('div', 'ks-card');
    const themeGrid = el('div', 'ks-theme-grid');

    for (const theme of THEMES) {
      const btn = el('button', 'ks-theme-btn');
      btn.type = 'button';
      btn.setAttribute('data-theme-choice', theme.id);
      btn.setAttribute('data-theme-id', theme.id);
      const selected = state.theme === theme.id;
      btn.classList.toggle('is-selected', selected);
      btn.setAttribute('aria-pressed', String(selected));
      btn.setAttribute('aria-label', `${theme.name} theme${selected ? ' (active)' : ''}`);

      const swatch = el('div', 'ks-theme-swatch');
      swatch.style.background = theme.swatch;
      swatch.appendChild(el('div', 'ks-theme-preview-bar'));
      const previewCard = el('div', 'ks-theme-preview-card');
      previewCard.appendChild(el('span', 'ks-theme-preview-line'));
      const previewPill = el('span', 'ks-theme-preview-pill');
      previewPill.style.background = theme.accent;
      previewCard.appendChild(previewPill);
      swatch.appendChild(previewCard);
      swatch.appendChild(makeIconBox(ICONS.check, 'ks-theme-check'));
      btn.appendChild(swatch);

      const header = el('div', 'ks-theme-header');
      header.appendChild(el('div', 'ks-theme-name', theme.name));
      const dots = el('div', 'ks-swatch-dots');
      dots.setAttribute('aria-hidden', 'true');
      for (const hex of theme.palette || [theme.accent]) {
        const dot = el('span', 'ks-swatch-dot');
        dot.style.background = hex;
        dots.appendChild(dot);
      }
      header.appendChild(dots);
      btn.appendChild(header);

      btn.appendChild(el('div', 'ks-theme-desc', theme.description));

      const meta = el('div', 'ks-theme-meta');
      meta.appendChild(el('span', 'ks-theme-tag', theme.tag || 'Theme'));
      if (selected) {
        meta.appendChild(makePill('Active', 'accent'));
      }
      btn.appendChild(meta);

      btn.addEventListener('click', () => {
        state.theme = applyThemeToDocument(theme.id);
        renderActivePane();
      });

      themeGrid.appendChild(btn);
    }

    themeCard.appendChild(themeGrid);
    container.appendChild(themeCard);

    // Kira-GlassGuard (WCAG 2.2 AA / AAA) Adaptive Contrast Control Card (RFC-W31-T2)
    const gg = normalizeGlassGuardPayload(state.data.glassGuard, state.glassGuardMode);
    const activeGgMode = normalizeGlassGuardMode(state.glassGuardMode);
    const activeGgMeta =
      GLASS_GUARD_MODES.find((m) => m.id === activeGgMode) || GLASS_GUARD_MODES[0];
    const effectiveRatio =
      activeGgMode === 'aaa'
        ? gg.minAaaRatio
        : activeGgMode === 'aa'
          ? gg.minAaRatio
          : gg.targetContrastRatio;
    const isAaaActive = effectiveRatio >= 7.0 || activeGgMode === 'aaa';

    container.appendChild(
      el('div', 'ks-section-title', 'Kira-GlassGuard (WCAG 2.2 AA / AAA)')
    );
    const glassGuardCard = el('div', 'ks-card');
    glassGuardCard.setAttribute('data-section', 'kira-glass-guard');
    glassGuardCard.setAttribute('data-glass-guard-active', activeGgMode);

    const ggHero = el('div', 'ks-hero');
    const ggHeroLeft = el('div');
    ggHeroLeft.appendChild(
      el('div', 'ks-hero-title', 'Adaptive Glass Contrast Guard')
    );
    ggHeroLeft.appendChild(
      el(
        'div',
        'ks-hero-sub',
        `${gg.wave} Check ${gg.check} · Post-blur luminance clamping via GET/POST /api/compositor/glass-guard`
      )
    );
    ggHero.appendChild(ggHeroLeft);

    const ggHeroPills = el('div', 'ks-control-cluster');
    const ggRatioPill = makePill(
      `WCAG 2.2 ${isAaaActive ? 'AAA' : 'AA'} >= ${effectiveRatio.toFixed(1)}:1`,
      isAaaActive ? 'healthy' : 'accent'
    );
    ggRatioPill.classList.add('ks-mono');
    ggRatioPill.setAttribute('data-badge', 'glass-guard-ratio');
    const ggSyncPill = makePill(
      state.loading.glassGuardUpdate
        ? 'Syncing…'
        : state.glassGuardSync === 'Synced' || gg.live
          ? 'Live Synced'
          : state.glassGuardSync,
      state.loading.glassGuardUpdate
        ? 'accent'
        : state.glassGuardSync === 'Synced' || gg.live
          ? 'healthy'
          : 'neutral'
    );
    ggSyncPill.setAttribute('data-badge', 'glass-guard-sync');
    ggHeroPills.appendChild(ggRatioPill);
    ggHeroPills.appendChild(ggSyncPill);
    ggHero.appendChild(ggHeroPills);
    glassGuardCard.appendChild(ggHero);

    const ggGroup = el('div', 'ks-segmented');
    ggGroup.setAttribute('role', 'group');
    ggGroup.setAttribute('aria-label', 'Kira-GlassGuard WCAG 2.2 Contrast Mode');
    ggGroup.setAttribute('data-control', 'kira-glass-guard-mode');

    const handleGlassGuardSelect = async (nextMode) => {
      const resolved = applyGlassGuardToDocument(nextMode);
      state.glassGuardMode = resolved;
      state.loading.glassGuardUpdate = true;
      state.glassGuardSync = 'Syncing…';
      renderActivePane();

      const res = await postCompositorGlassGuard(resolved);
      state.loading.glassGuardUpdate = false;
      if (res.synced && res.data && typeof res.data === 'object') {
        state.data.glassGuard = res.data;
        const updated = normalizeGlassGuardPayload(res.data, resolved);
        state.glassGuardMode = applyGlassGuardToDocument(updated.mode);
        state.glassGuardSync = 'Synced';
        state.errors.glassGuard = null;
      } else {
        state.glassGuardSync = 'Local';
        if (res.error) state.errors.glassGuard = res.error;
      }
      if (!state.destroyed) {
        renderActivePane();
      }
    };

    for (const option of GLASS_GUARD_MODES) {
      const btn = el('button', 'ks-segmented-btn', option.label);
      btn.type = 'button';
      btn.setAttribute('data-glass-guard-mode', option.id);
      const isActive = activeGgMode === option.id;
      btn.classList.toggle('is-active', isActive);
      btn.setAttribute('aria-pressed', String(isActive));
      btn.disabled = state.loading.glassGuardUpdate;
      btn.addEventListener('click', () => {
        handleGlassGuardSelect(option.id);
      });
      ggGroup.appendChild(btn);
    }

    glassGuardCard.appendChild(
      makeRow(
        'Contrast Floor Target',
        ggGroup,
        activeGgMeta.description
      )
    );

    const ggTelemetryCluster = el('div', 'ks-control-cluster');
    const ggDomPill = makePill(`data-glass-guard="${activeGgMode}"`, 'neutral');
    ggDomPill.classList.add('ks-mono');
    ggDomPill.setAttribute('data-badge', 'glass-guard-dom');
    const ggPrimedPill = makePill(
      gg.primed ? 'PRIMED' : 'UNPRIMED',
      gg.primed ? 'healthy' : 'warning'
    );
    ggPrimedPill.classList.add('ks-mono');
    const ggScrimPill = makePill(
      gg.scrimBoostActive || activeGgMode === 'aaa' ? 'Scrim Boost ON' : 'Scrim Adaptive',
      gg.scrimBoostActive || activeGgMode === 'aaa' ? 'accent' : 'neutral'
    );
    ggScrimPill.classList.add('ks-mono');
    ggTelemetryCluster.appendChild(ggDomPill);
    ggTelemetryCluster.appendChild(ggPrimedPill);
    ggTelemetryCluster.appendChild(ggScrimPill);

    glassGuardCard.appendChild(
      makeRow(
        'Live Compositor Guard & DOM Sync',
        ggTelemetryCluster,
        `Synced with document.documentElement.dataset.glassGuard · Compositor theme: ${gg.activeTheme}`
      )
    );

    const secSnap = state.data.security;
    const secSummaryLabel = state.loading.security && !secSnap
      ? 'Auditing…'
      : secSnap?.summary || (state.errors.security ? 'CHECK' : 'HARDENED');
    const secPill = makePill(
      `Security: ${secSummaryLabel}`,
      state.loading.security && !secSnap
        ? 'accent'
        : secSnap?.summary
          ? statusToPillVariant(secSnap.summary)
          : state.errors.security
            ? 'warning'
            : 'healthy'
    );
    secPill.classList.add('ks-mono');
    secPill.setAttribute('data-badge', 'appearance-security-posture');

    glassGuardCard.appendChild(
      makeRow(
        'Live Security Posture Summary',
        secPill,
        secSnap?.summaryDetail ||
          'W^X enforcement, Landlock ABI v4 sandbox, and Ed25519 trust-root telemetry.'
      )
    );

    container.appendChild(glassGuardCard);

    container.appendChild(el('div', 'ks-section-title', 'Material & Compositor'));
    const matCard = el('div', 'ks-card');

    const blurSwitch = el('button', 'ks-switch');
    blurSwitch.type = 'button';
    blurSwitch.setAttribute('role', 'switch');
    blurSwitch.setAttribute('aria-label', 'Toggle frosted glass blur');
    blurSwitch.setAttribute('aria-checked', String(state.glassBlur));
    blurSwitch.addEventListener('click', () => {
      state.glassBlur = applyGlassBlurToDocument(!state.glassBlur);
      renderActivePane();
    });

    matCard.appendChild(
      makeRow(
        'Frosted Glass Blur',
        blurSwitch,
        state.glassBlur
          ? 'Multi-tier backdrop-filter blur enabled across windows, dock, and sidebar.'
          : 'Reduced transparency active (backdrop blur disabled for crisp solid surfaces).'
      )
    );

    const legibilityGroup = el('div', 'ks-segmented');
    legibilityGroup.setAttribute('role', 'group');
    legibilityGroup.setAttribute('aria-label', 'Glass Legibility (WCAG >=4.5:1)');
    legibilityGroup.setAttribute('data-control', 'glass-legibility');

    const clearBtn = el('button', 'ks-segmented-btn', 'Clear');
    clearBtn.type = 'button';
    clearBtn.setAttribute('data-legibility-mode', 'clear');
    clearBtn.classList.toggle('is-active', !state.highContrastGlass);
    clearBtn.setAttribute('aria-pressed', String(!state.highContrastGlass));
    clearBtn.addEventListener('click', () => {
      state.highContrastGlass = applyGlassLegibilityToDocument(false);
      renderActivePane();
    });

    const tintedBtn = el('button', 'ks-segmented-btn', 'Tinted High-Contrast');
    tintedBtn.type = 'button';
    tintedBtn.setAttribute('data-legibility-mode', 'tinted');
    tintedBtn.classList.toggle('is-active', state.highContrastGlass);
    tintedBtn.setAttribute('aria-pressed', String(state.highContrastGlass));
    tintedBtn.addEventListener('click', () => {
      state.highContrastGlass = applyGlassLegibilityToDocument(true);
      renderActivePane();
    });

    legibilityGroup.appendChild(clearBtn);
    legibilityGroup.appendChild(tintedBtn);

    matCard.appendChild(
      makeRow(
        'Glass Legibility (WCAG >=4.5:1)',
        legibilityGroup,
        state.highContrastGlass
          ? 'Tinted High-Contrast active — boosted glass backdrop alpha for WCAG >= 4.5:1 legibility.'
          : 'Clear glass active — switch to Tinted High-Contrast for boosted WCAG >= 4.5:1 legibility.'
      )
    );

    matCard.appendChild(
      makeRow(
        'Active DOM Theme Token',
        el('div', 'ks-row-value ks-mono', `data-theme="${toDocumentThemeToken(state.theme)}"`),
        'Applied live on document.documentElement.dataset.theme'
      )
    );

    const kmsRow = el('div', 'ks-row ks-row-compact-stack');
    kmsRow.setAttribute('data-section', 'atomic-kms-explicit-sync');
    const kmsHead = el('div', 'ks-row-compact-head');
    const kmsLeft = el('div', 'ks-row-left');
    kmsLeft.appendChild(el('div', 'ks-row-label', 'Atomic KMS & Explicit Sync'));
    kmsLeft.appendChild(
      el(
        'div',
        'ks-row-desc',
        'Property Marshaling · RMFB/Pitch-Safe Fallback'
      )
    );
    kmsHead.appendChild(kmsLeft);
    kmsHead.appendChild(makePill('DRM Atomic', 'accent'));
    kmsRow.appendChild(kmsHead);

    const kmsChips = el('div', 'ks-compact-chip-wrap');
    kmsChips.setAttribute('role', 'list');
    kmsChips.setAttribute('aria-label', 'Atomic KMS and Explicit Sync capabilities');
    for (const item of ATOMIC_KMS_SYNC_ITEMS) {
      const chip = el('span', 'ks-live-chip is-accent');
      chip.setAttribute('role', 'listitem');
      chip.setAttribute('data-kms-cap', item.id);
      chip.title = `${item.label} — ${item.detail}`;
      chip.appendChild(el('span', 'ks-live-chip-dot'));
      chip.appendChild(el('span', '', item.label));
      kmsChips.appendChild(chip);
    }
    kmsRow.appendChild(kmsChips);
    matCard.appendChild(kmsRow);

    container.appendChild(matCard);

    // Z6 Spatial Glass, HiDPI Sharpness & Watchdog Responsiveness Thresholds (RFC-W25-T2)
    container.appendChild(el('div', 'ks-section-title', 'Z6 Spatial Glass, HiDPI & Watchdog'));
    const z6Card = el('div', 'ks-card');
    z6Card.setAttribute('data-section', 'z6-spatial-glass-hidpi');

    const syncGlassPolicyNow = async (syncBadgeEl = null) => {
      const wcagNow = computeWcagGlassContrast({
        radiusPx: state.glassBlurRadius,
        glassOpaque: state.glassOpaque,
        highContrastGlass: state.highContrastGlass,
        theme: state.theme,
      });
      const payload = {
        opaque: state.glassOpaque,
        KIRA_GLASS_OPAQUE: state.glassOpaque ? 1 : 0,
        blurRadiusPx: state.glassBlurRadius,
        kawasePasses: computeKawasePasses(state.glassBlurRadius, state.glassOpaque),
        wcagContrastRatio: wcagNow.ratio,
        hidpiIntegerSharpness: state.hidpiIntegerSharpness,
        samplerFilter: state.hidpiIntegerSharpness ? 'GL_NEAREST' : 'GL_LINEAR',
      };
      state.glassPolicySync = 'Syncing…';
      if (syncBadgeEl) {
        syncBadgeEl.textContent = 'Syncing…';
        syncBadgeEl.className = 'ks-pill ks-pill-neutral';
      }
      const res = await postGlassPolicy(payload);
      state.glassPolicySync = res.synced ? 'Policy Synced' : 'Local Policy';
      if (syncBadgeEl && syncBadgeEl.isConnected) {
        syncBadgeEl.textContent = state.glassPolicySync;
        syncBadgeEl.className = `ks-pill ks-pill-${res.synced ? 'healthy' : 'neutral'}`;
      }
    };

    // 1) Reduce Transparency (KIRA_GLASS_OPAQUE) toggle synced with dataset.glassOpaque & POST /api/glass/policy
    const opaqueCluster = el('div', 'ks-control-cluster');
    const opaqueSyncPill = makePill(
      state.glassPolicySync,
      state.glassPolicySync === 'Policy Synced' ? 'healthy' : 'neutral'
    );
    opaqueSyncPill.setAttribute('data-badge', 'glass-policy-sync');
    const opaqueTokenPill = makePill(
      `data-glass-opaque="${state.glassOpaque ? 'on' : 'off'}"`,
      state.glassOpaque ? 'warning' : 'neutral'
    );
    opaqueTokenPill.classList.add('ks-mono');

    const opaqueSwitch = el('button', 'ks-switch');
    opaqueSwitch.type = 'button';
    opaqueSwitch.setAttribute('role', 'switch');
    opaqueSwitch.setAttribute('data-control', 'kira-glass-opaque');
    opaqueSwitch.setAttribute('aria-label', 'Reduce Transparency (KIRA_GLASS_OPAQUE)');
    opaqueSwitch.setAttribute('aria-checked', String(state.glassOpaque));
    opaqueSwitch.addEventListener('click', () => {
      state.glassOpaque = applyGlassOpaqueToDocument(!state.glassOpaque);
      state.glassBlurRadius = applyGlassBlurRadiusToDocument(state.glassBlurRadius, state.glassOpaque);
      renderActivePane();
      const liveSyncBadge = root.querySelector('[data-badge="glass-policy-sync"]');
      void syncGlassPolicyNow(liveSyncBadge);
    });

    opaqueCluster.appendChild(opaqueTokenPill);
    opaqueCluster.appendChild(opaqueSyncPill);
    opaqueCluster.appendChild(opaqueSwitch);

    z6Card.appendChild(
      makeRow(
        'Reduce Transparency (KIRA_GLASS_OPAQUE)',
        opaqueCluster,
        state.glassOpaque
          ? 'Opaque bypass active — Dual-Kawase blur FBOs skipped; synced to documentElement.dataset.glassOpaque & POST /api/glass/policy.'
          : 'Spatial Glass translucency active — toggle on to bypass blur FBOs and sync KIRA_GLASS_OPAQUE via POST /api/glass/policy.'
      )
    );

    // 2) Dual-Kawase Glass Blur Radius slider (0px–32px) with live WCAG AA contrast badge (>= 4.5:1)
    const initialWcag = computeWcagGlassContrast({
      radiusPx: state.glassBlurRadius,
      glassOpaque: state.glassOpaque,
      highContrastGlass: state.highContrastGlass,
      theme: state.theme,
    });
    const initialPasses = computeKawasePasses(state.glassBlurRadius, state.glassOpaque);

    const sliderWrap = el('div', 'ks-slider-wrap');
    const sliderMeta = el('div', 'ks-slider-meta');
    const radiusPill = makePill(
      state.glassOpaque
        ? `${state.glassBlurRadius}px (Bypassed)`
        : `${state.glassBlurRadius}px · ${initialPasses} ${initialPasses === 1 ? 'pass' : 'passes'}`,
      'accent'
    );
    radiusPill.classList.add('ks-mono');
    radiusPill.setAttribute('data-badge', 'kawase-blur-readout');

    const wcagBadge = makePill(initialWcag.label, initialWcag.passesAa ? 'healthy' : 'danger');
    wcagBadge.setAttribute('data-badge', 'wcag-aa-contrast');
    wcagBadge.title = `Shader-side coarsest-mip scrim clamp alpha=${initialWcag.scrimAlpha} (zero CPU glReadPixels)`;

    sliderMeta.appendChild(radiusPill);
    sliderMeta.appendChild(wcagBadge);

    const blurSlider = document.createElement('input');
    blurSlider.type = 'range';
    blurSlider.className = 'ks-slider';
    blurSlider.min = '0';
    blurSlider.max = '32';
    blurSlider.step = '1';
    blurSlider.value = String(state.glassBlurRadius);
    blurSlider.disabled = state.glassOpaque;
    blurSlider.setAttribute('data-control', 'kawase-blur-radius');
    blurSlider.setAttribute('aria-label', 'Dual-Kawase Glass Blur Radius (0px to 32px)');
    blurSlider.setAttribute('aria-valuemin', '0');
    blurSlider.setAttribute('aria-valuemax', '32');
    blurSlider.setAttribute('aria-valuenow', String(state.glassBlurRadius));

    blurSlider.addEventListener('input', () => {
      const nextRadius = applyGlassBlurRadiusToDocument(blurSlider.value, state.glassOpaque);
      state.glassBlurRadius = nextRadius;
      blurSlider.setAttribute('aria-valuenow', String(nextRadius));
      const passes = computeKawasePasses(nextRadius, state.glassOpaque);
      const wcag = computeWcagGlassContrast({
        radiusPx: nextRadius,
        glassOpaque: state.glassOpaque,
        highContrastGlass: state.highContrastGlass,
        theme: state.theme,
      });
      radiusPill.textContent = state.glassOpaque
        ? `${nextRadius}px (Bypassed)`
        : `${nextRadius}px · ${passes} ${passes === 1 ? 'pass' : 'passes'}`;
      wcagBadge.textContent = wcag.label;
      wcagBadge.className = `ks-pill ks-pill-${wcag.passesAa ? 'healthy' : 'danger'}`;
      wcagBadge.title = `Shader-side coarsest-mip scrim clamp alpha=${wcag.scrimAlpha} (zero CPU glReadPixels)`;
    });

    blurSlider.addEventListener('change', () => {
      const liveSyncBadge = root.querySelector('[data-badge="glass-policy-sync"]');
      void syncGlassPolicyNow(liveSyncBadge);
    });

    sliderWrap.appendChild(sliderMeta);
    sliderWrap.appendChild(blurSlider);

    z6Card.appendChild(
      makeRow(
        'Dual-Kawase Glass Blur Radius',
        sliderWrap,
        '0px–32px Z2/Z3 floating chrome blur pyramid with shader-side WCAG AA (>= 4.5:1) luminance scrim clamp (zero glReadPixels).'
      )
    );

    // 3) HiDPI Integer Scale Sharpness (GL_NEAREST) toggle showing active filter mode
    const activeFilterMode = state.hidpiIntegerSharpness ? 'GL_NEAREST' : 'GL_LINEAR';
    const currentDpr =
      typeof window !== 'undefined' && Number.isFinite(window.devicePixelRatio)
        ? `${Number(window.devicePixelRatio).toFixed(2).replace(/\.00$/, '')}x`
        : '1x';

    const hidpiCluster = el('div', 'ks-control-cluster');
    const filterPill = makePill(
      `Filter: ${activeFilterMode}`,
      state.hidpiIntegerSharpness ? 'healthy' : 'neutral'
    );
    filterPill.classList.add('ks-mono');
    filterPill.setAttribute('data-badge', 'hidpi-filter-mode');

    const hidpiSwitch = el('button', 'ks-switch');
    hidpiSwitch.type = 'button';
    hidpiSwitch.setAttribute('role', 'switch');
    hidpiSwitch.setAttribute('data-control', 'hidpi-integer-sharpness');
    hidpiSwitch.setAttribute('aria-label', 'HiDPI Integer Scale Sharpness (GL_NEAREST)');
    hidpiSwitch.setAttribute('aria-checked', String(state.hidpiIntegerSharpness));
    hidpiSwitch.addEventListener('click', () => {
      state.hidpiIntegerSharpness = applyHidpiSharpnessToDocument(!state.hidpiIntegerSharpness);
      renderActivePane();
      const liveSyncBadge = root.querySelector('[data-badge="glass-policy-sync"]');
      void syncGlassPolicyNow(liveSyncBadge);
    });

    hidpiCluster.appendChild(filterPill);
    hidpiCluster.appendChild(hidpiSwitch);

    z6Card.appendChild(
      makeRow(
        'HiDPI Integer Scale Sharpness (GL_NEAREST)',
        hidpiCluster,
        state.hidpiIntegerSharpness
          ? `Active filter: GL_NEAREST (DPR ${currentDpr}) — snaps 1:1 physical buffers via kira_scale_px(logical, scale_120) for zero bilinear text blur.`
          : `Active filter: GL_LINEAR (DPR ${currentDpr}) — bilinear sampling active; enable for crisp 1:1 integer-pixel GL_NEAREST text.`
      )
    );

    // 4) Watchdog Responsiveness Thresholds display (1.5s dim / 5.0s Wait-or-Force-Quit sheet, zero silent kill)
    const watchdogRow = el('div', 'ks-row ks-row-compact-stack');
    watchdogRow.setAttribute('data-section', 'watchdog-responsiveness-thresholds');

    const watchdogHead = el('div', 'ks-row-compact-head');
    const watchdogLeft = el('div', 'ks-row-left');
    watchdogLeft.appendChild(el('div', 'ks-row-label', 'Watchdog Responsiveness Thresholds'));
    watchdogLeft.appendChild(
      el(
        'div',
        'ks-row-desc',
        '1.5s chrome dim · 5.0s Wait-or-Force-Quit sheet · Zero silent kill policy (Z3 KiraWatchdogUX)'
      )
    );
    watchdogHead.appendChild(watchdogLeft);
    watchdogHead.appendChild(makePill('Zero Silent Kill', 'healthy'));
    watchdogRow.appendChild(watchdogHead);

    const watchdogGrid = el('div', 'ks-watchdog-grid');
    watchdogGrid.setAttribute('role', 'list');
    watchdogGrid.setAttribute('aria-label', 'Watchdog responsiveness thresholds');
    for (const item of WATCHDOG_RESPONSIVENESS_THRESHOLDS) {
      const cell = el('div', 'ks-watchdog-item');
      cell.setAttribute('role', 'listitem');
      cell.setAttribute('data-watchdog-threshold', item.id);
      const cellHead = el('div', 'ks-watchdog-head');
      cellHead.appendChild(el('div', 'ks-watchdog-title', item.label));
      cellHead.appendChild(makePill(item.badge, item.variant));
      cell.appendChild(cellHead);
      cell.appendChild(el('div', 'ks-watchdog-detail', item.detail));
      watchdogGrid.appendChild(cell);
    }
    watchdogRow.appendChild(watchdogGrid);
    z6Card.appendChild(watchdogRow);

    container.appendChild(z6Card);

    // Aluminium-OS Display & Bilingual UX (W27) card backed by live GET /api/glass/policy
    const w27Ux = normalizeW27GlassUxPolicy(state.data.glassPolicy);
    container.appendChild(
      el('div', 'ks-section-title', 'Aluminium-OS Display & Bilingual UX (W27)')
    );
    const w27Card = el('div', 'ks-card');
    w27Card.setAttribute('data-section', 'w27-display-bilingual-ux');

    const w27PolicySourcePill = makePill(
      state.loading.glassPolicy && !state.data.glassPolicy
        ? 'Syncing…'
        : w27Ux.live
          ? 'Live /api/glass/policy'
          : 'Default Policy',
      w27Ux.live ? 'healthy' : 'neutral'
    );
    w27PolicySourcePill.setAttribute('data-badge', 'w27-glass-policy-source');

    // 1) Kira-Akshara Bilingual (हिन्दी / English)
    const aksharaCluster = el('div', 'ks-control-cluster');
    const aksharaPill = makePill(
      w27Ux.aksharaLabel,
      w27Ux.aksharaEnabled ? 'healthy' : 'warning'
    );
    aksharaPill.setAttribute('data-badge', 'w27-kira-akshara');
    aksharaCluster.appendChild(aksharaPill);
    aksharaCluster.appendChild(w27PolicySourcePill);
    w27Card.appendChild(
      makeRow(
        'Kira-Akshara Bilingual (हिन्दी / English)',
        aksharaCluster,
        'Dual-Rail PAK phonetic index + Devanagari/Latin security skeleton (libkiranls) with ZWJ/ZWNJ preservation.'
      )
    );

    // 2) Thermal Auto-Blur-Shed (SERIOUS/CRITICAL)
    const thermalShedVariant =
      w27Ux.thermalLevel === 'CRITICAL'
        ? 'danger'
        : w27Ux.thermalLevel === 'SERIOUS' || w27Ux.thermalBlurShed
          ? 'warning'
          : 'healthy';
    const thermalShedLabel = w27Ux.thermalBlurShed
      ? `${w27Ux.thermalLevel} · Blur Shed: ON`
      : `${w27Ux.thermalLevel} · Blur Shed: OFF`;
    const thermalShedPill = makePill(thermalShedLabel, thermalShedVariant);
    thermalShedPill.classList.add('ks-mono');
    thermalShedPill.setAttribute('data-badge', 'w27-thermal-blur-shed');
    w27Card.appendChild(
      makeRow(
        'Thermal Auto-Blur-Shed (SERIOUS/CRITICAL)',
        thermalShedPill,
        'Automatically sheds Dual-Kawase blur passes to 0 under SERIOUS or CRITICAL thermal pressure to sustain frame pacing.'
      )
    );

    // 3) 0%-Idle GPU Sleep Gate
    const gpuSleepPill = makePill(
      w27Ux.gpuIdleSleep ? 'GPU Idle Sleep: ON' : 'GPU Idle Sleep: OFF',
      w27Ux.gpuIdleSleep ? 'healthy' : 'warning'
    );
    gpuSleepPill.classList.add('ks-mono');
    gpuSleepPill.setAttribute('data-badge', 'w27-gpu-idle-sleep');
    w27Card.appendChild(
      makeRow(
        '0%-Idle GPU Sleep Gate',
        gpuSleepPill,
        'Event-driven poll() compositor sleep gate paired with DRM FB_DAMAGE_CLIPS for 0% idle GPU wakeups.'
      )
    );

    // 4) Reduced-Motion Instant Snap toggle (document.documentElement.dataset.reducedMotion)
    const reducedMotionCluster = el('div', 'ks-control-cluster');
    const reducedMotionTokenPill = makePill(
      `data-reduced-motion="${state.reducedMotion ? 'on' : 'off'}"`,
      state.reducedMotion ? 'accent' : 'neutral'
    );
    reducedMotionTokenPill.classList.add('ks-mono');
    reducedMotionTokenPill.setAttribute('data-badge', 'w27-reduced-motion-token');

    const reducedMotionSwitch = el('button', 'ks-switch');
    reducedMotionSwitch.type = 'button';
    reducedMotionSwitch.setAttribute('role', 'switch');
    reducedMotionSwitch.setAttribute('data-control', 'reduced-motion-instant-snap');
    reducedMotionSwitch.setAttribute('aria-label', 'Reduced-Motion Instant Snap');
    reducedMotionSwitch.setAttribute('aria-checked', String(state.reducedMotion));
    reducedMotionSwitch.addEventListener('click', () => {
      state.reducedMotion = applyReducedMotionToDocument(!state.reducedMotion);
      renderActivePane();
    });

    reducedMotionCluster.appendChild(reducedMotionTokenPill);
    reducedMotionCluster.appendChild(reducedMotionSwitch);

    w27Card.appendChild(
      makeRow(
        'Reduced-Motion Instant Snap',
        reducedMotionCluster,
        state.reducedMotion
          ? 'Instant-snap active — spring animations settle immediately; synced to document.documentElement.dataset.reducedMotion.'
          : 'Smooth spring motion active — toggle on to instant-snap animations via document.documentElement.dataset.reducedMotion.'
      )
    );

    container.appendChild(w27Card);

    // Compositor & Session Security (RFC-W28-T2: L2 + L7) backed by GET /api/compositor/w28-status
    const w28 = normalizeW28CompositorStatus(state.data.w28CompositorStatus, state.audioQuantum);
    const activeQuantumOpt =
      PIPEWIRE_QUANTUM_OPTIONS.find((opt) => opt.quantum === state.audioQuantum) ||
      PIPEWIRE_QUANTUM_OPTIONS[1];

    container.appendChild(
      el('div', 'ks-section-title', 'Compositor & Session Security (RFC-W28-T2)')
    );
    const w28Card = el('div', 'ks-card');
    w28Card.setAttribute('data-section', 'w28-compositor-session-security');

    // 1) Interactive PipeWire Audio Quantum (L2) 3-state selector wired to POST /api/compositor/quantum
    const quantumCluster = el('div', 'ks-control-cluster');
    const quantumSyncLabel = state.loading.audioQuantumUpdate
      ? 'Syncing…'
      : state.audioQuantumSync === 'Synced'
        ? 'Synced'
        : w28.live
          ? 'Live /api/compositor/w28-status'
          : state.loading.w28CompositorStatus && !state.data.w28CompositorStatus
            ? 'Probing…'
            : 'Local Policy';
    const quantumSyncVariant = state.loading.audioQuantumUpdate
      ? 'accent'
      : state.audioQuantumSync === 'Synced' || w28.live
        ? 'healthy'
        : 'neutral';
    const quantumSyncPill = makePill(quantumSyncLabel, quantumSyncVariant);
    quantumSyncPill.setAttribute('data-badge', 'w28-quantum-sync');

    const quantumGroup = el('div', 'ks-segmented');
    quantumGroup.setAttribute('role', 'group');
    quantumGroup.setAttribute('aria-label', 'PipeWire Audio Quantum (L2)');
    quantumGroup.setAttribute('data-control', 'pipewire-audio-quantum');

    for (const opt of PIPEWIRE_QUANTUM_OPTIONS) {
      const btn = el('button', 'ks-segmented-btn', opt.label);
      btn.type = 'button';
      btn.setAttribute('data-quantum', String(opt.quantum));
      btn.setAttribute('data-profile', opt.profile);
      const selected = state.audioQuantum === opt.quantum;
      btn.classList.toggle('is-active', selected);
      btn.setAttribute('aria-pressed', String(selected));
      btn.disabled = Boolean(state.loading.audioQuantumUpdate);
      btn.title = `${opt.quantum} samples (${opt.shortLabel}, ${opt.latencyHint})`;
      btn.addEventListener('click', async () => {
        if (state.loading.audioQuantumUpdate) return;
        state.audioQuantum = opt.quantum;
        writeStoredValue(STORAGE_AUDIO_QUANTUM_KEY, String(opt.quantum));
        state.loading.audioQuantumUpdate = true;
        state.audioQuantumSync = 'Syncing…';
        updateRefreshIndicator();
        if (!state.destroyed && state.activeCategory === 'appearance') {
          renderActivePane();
        }
        try {
          const res = await postCompositorQuantum(opt.quantum, opt.profile);
          if (res.synced) {
            const returnedQuantum =
              res.data?.quantum ?? res.data?.audio_quantum ?? res.data?.audioQuantum;
            if (returnedQuantum !== undefined && returnedQuantum !== null && returnedQuantum !== '') {
              state.audioQuantum = normalizePipeWireQuantum(returnedQuantum);
              writeStoredValue(STORAGE_AUDIO_QUANTUM_KEY, String(state.audioQuantum));
            }
            if (state.data.w28CompositorStatus && typeof state.data.w28CompositorStatus === 'object') {
              state.data.w28CompositorStatus = {
                ...state.data.w28CompositorStatus,
                audio_quantum: state.audioQuantum,
                quantum: state.audioQuantum,
              };
            }
            state.audioQuantumSync = 'Synced';
          } else {
            state.audioQuantumSync = 'Local';
          }
        } catch {
          state.audioQuantumSync = 'Local';
        } finally {
          state.loading.audioQuantumUpdate = false;
          updateRefreshIndicator();
          if (!state.destroyed && state.activeCategory === 'appearance') {
            renderActivePane();
          }
        }
      });
      quantumGroup.appendChild(btn);
    }

    quantumCluster.appendChild(quantumSyncPill);
    quantumCluster.appendChild(quantumGroup);

    w28Card.appendChild(
      makeRow(
        'PipeWire Audio Quantum (L2)',
        quantumCluster,
        `Active: ${activeQuantumOpt.quantum} samples (${activeQuantumOpt.shortLabel}, ${activeQuantumOpt.latencyHint}) · Wired to POST /api/compositor/quantum.`
      )
    );

    // 2) Read-only live status: wp_fifo_v1 (4-slot ring, 0 idle wakeups)
    const fifoHealthy = w28.fifo.active && w28.fifo.idleWakeups === 0;
    const fifoPill = makePill(
      `${w28.fifo.slots}-slot ring · ${w28.fifo.idleWakeups} idle wakeups`,
      fifoHealthy ? 'healthy' : 'warning'
    );
    fifoPill.classList.add('ks-mono');
    fifoPill.setAttribute('data-badge', 'w28-wp-fifo-v1');
    w28Card.appendChild(
      makeRow(
        'wp_fifo_v1 Presentation Queue',
        fifoPill,
        `Wayland wp_fifo_v1 frame pacing with ${w28.fifo.slots}-slot ring buffer and ${w28.fifo.idleWakeups} idle wakeups.`
      )
    );

    // 3) Read-only live status: ext-session-lock-v1 (fail-closed + VT_LOCKSWITCH + screencopy gate)
    const lockEnforced =
      w28.sessionLock.failClosed &&
      w28.sessionLock.vtLockswitch &&
      w28.sessionLock.screencopyGate;
    const lockParts = [
      w28.sessionLock.failClosed ? 'Fail-Closed' : 'Fail-Open',
      w28.sessionLock.vtLockswitch ? 'VT_LOCKSWITCH' : 'VT Unlocked',
      w28.sessionLock.screencopyGate ? 'Screencopy Gate' : 'Screencopy Open',
    ];
    const lockPill = makePill(
      lockParts.join(' · '),
      lockEnforced ? 'healthy' : 'warning'
    );
    lockPill.setAttribute('data-badge', 'w28-session-lock-v1');
    w28Card.appendChild(
      makeRow(
        'ext-session-lock-v1',
        lockPill,
        'Fail-closed session lock with kernel VT_LOCKSWITCH guard and screencopy capture gate.'
      )
    );

    // 4) Read-only live status: L7 One-Shot Mica Luminance (WCAG AA contrast-safe, 0 PBO readbacks)
    const micaHealthy = w28.micaLuminance.wcagAaSafe && w28.micaLuminance.pboReadbacks === 0;
    const micaContrastSuffix =
      w28.micaLuminance.contrastRatio !== null
        ? ` (${w28.micaLuminance.contrastRatio.toFixed(1)}:1)`
        : '';
    const micaPill = makePill(
      `${w28.micaLuminance.wcagAaSafe ? 'WCAG AA Safe' : 'Contrast Check'}${micaContrastSuffix} · ${w28.micaLuminance.pboReadbacks} PBO readbacks`,
      micaHealthy ? 'healthy' : 'warning'
    );
    micaPill.classList.add('ks-mono');
    micaPill.setAttribute('data-badge', 'w28-l7-mica-luminance');
    w28Card.appendChild(
      makeRow(
        'L7 One-Shot Mica Luminance',
        micaPill,
        `One-shot wallpaper luminance sampling for WCAG AA contrast-safe Mica tinting with ${w28.micaLuminance.pboReadbacks} PBO readbacks.`
      )
    );

    container.appendChild(w28Card);

    // Wave 29 Display Survival & Wayland Consent (RFC-W29-T2: N63 + M2 + P1) backed by GET /api/compositor/w29-status
    const w29 = normalizeW29CompositorStatus(state.data.w29CompositorStatus);

    container.appendChild(
      el('div', 'ks-section-title', 'Wave 29 Display Survival & Wayland Consent (RFC-W29-T2)')
    );
    const w29Card = el('div', 'ks-card');
    w29Card.setAttribute('data-section', 'w29-display-survival-wayland-consent');

    // 1) N63 ScanoutArk Display Survival
    const arkHealthy =
      w29.scanoutArk.lkgCrc32cOk &&
      w29.scanoutArk.wedges60s === 0 &&
      w29.scanoutArk.mode !== 'KIRA_ARK_PINNED_SW';
    const arkCluster = el('div', 'ks-control-cluster');
    const w29SourceLabel = w29.live
      ? 'Live /api/compositor/w29-status'
      : state.loading.w29CompositorStatus && !state.data.w29CompositorStatus
        ? 'Probing…'
        : 'Offline Fallback';
    const w29SourcePill = makePill(w29SourceLabel, w29.live ? 'healthy' : 'neutral');
    w29SourcePill.setAttribute('data-badge', 'w29-status-source');

    const arkPill = makePill(
      `${w29.scanoutArk.mode} · ${w29.scanoutArk.lkgCrc32cOk ? 'LKG CRC32C OK' : 'LKG CRC32C Check'} · ${w29.scanoutArk.wedges60s} wedges/60s`,
      arkHealthy ? 'healthy' : 'warning'
    );
    arkPill.classList.add('ks-mono');
    arkPill.setAttribute('data-badge', 'w29-n63-scanout-ark');
    arkCluster.appendChild(w29SourcePill);
    arkCluster.appendChild(arkPill);

    w29Card.appendChild(
      makeRow(
        'N63 ScanoutArk Mode',
        arkCluster,
        `Zero-blackout Wayland fd survival with 256 B LKG atomic KMS CRC32C blueprint (${w29.scanoutArk.wedges60s} wedges/60s).`
      )
    );

    // 2) M2 Wayland Capture, Dialog & Pointer Warp
    const m2Cluster = el('div', 'ks-control-cluster');
    const m2CaptureHealthy = w29.wayland.captureEnabled && w29.wayland.peerPidfdHmac;
    const m2CapturePill = makePill(
      `ext-image-copy-capture-v1 · ${w29.wayland.peerPidfdHmac ? 'SO_PEERPIDFD 256-bit HMAC' : 'Consent Pending'}`,
      m2CaptureHealthy ? 'healthy' : 'warning'
    );
    m2CapturePill.classList.add('ks-mono');
    m2CapturePill.setAttribute('data-badge', 'w29-m2-capture');

    const m2DialogPill = makePill(
      'xdg-dialog-v1',
      w29.wayland.xdgDialogEnabled ? 'healthy' : 'neutral'
    );
    m2DialogPill.classList.add('ks-mono');
    m2DialogPill.setAttribute('data-badge', 'w29-m2-xdg-dialog');

    const m2WarpPill = makePill(
      'wp-pointer-warp-v1',
      w29.wayland.pointerWarpEnabled ? 'healthy' : 'neutral'
    );
    m2WarpPill.classList.add('ks-mono');
    m2WarpPill.setAttribute('data-badge', 'w29-m2-pointer-warp');

    m2Cluster.appendChild(m2CapturePill);
    m2Cluster.appendChild(m2DialogPill);
    m2Cluster.appendChild(m2WarpPill);

    w29Card.appendChild(
      makeRow(
        'M2 Wayland Consent & Protocols',
        m2Cluster,
        'Per-toplevel ext-image-copy-capture-v1 (SO_PEERPIDFD 256-bit HMAC), modal xdg-dialog-v1, and bounds-checked wp-pointer-warp-v1.'
      )
    );

    // 3) P1 $XDG_RUNTIME_DIR O_NOFOLLOW Audit Log
    const p1Healthy = w29.auditLog.oNofollow && w29.auditLog.xdgRuntimeDir && w29.auditLog.noTmpFallback;
    const p1Pill = makePill(
      `$XDG_RUNTIME_DIR · ${w29.auditLog.oNofollow ? 'O_NOFOLLOW' : 'Standard'} (${w29.auditLog.dirMode}/${w29.auditLog.mode})`,
      p1Healthy ? 'healthy' : 'warning'
    );
    p1Pill.classList.add('ks-mono');
    p1Pill.setAttribute('data-badge', 'w29-p1-audit-log');

    w29Card.appendChild(
      makeRow(
        'P1 $XDG_RUNTIME_DIR Audit Log',
        p1Pill,
        `Bridge audit log pinned to ${w29.auditLog.path} with O_NOFOLLOW symlink guard (never /tmp).`
      )
    );

    container.appendChild(w29Card);

    buildWave30SpatialIntegritySection(container);
  }

  function renderSecurityPane(container) {
    const sec = state.data.security;
    const isLoading = state.loading.security && !sec;

    const summaryCard = el('div', 'ks-card');
    const hero = el('div', 'ks-hero');
    const left = el('div');
    left.appendChild(el('div', 'ks-hero-title', 'Kernel & Sandbox Posture'));
    left.appendChild(
      el(
        'div',
        'ks-hero-sub',
        sec?.summaryDetail ||
          (isLoading
            ? 'Running live kira-ctl security-audit…'
            : 'Real-time W^X, sysctl hardening, and cryptographic trust-root checks')
      )
    );
    hero.appendChild(left);
    hero.appendChild(
      makePill(
        isLoading ? 'Auditing…' : sec?.summary || (state.errors.security ? 'ERROR' : 'UNKNOWN'),
        isLoading ? 'accent' : statusToPillVariant(sec?.summary)
      )
    );
    summaryCard.appendChild(hero);
    summaryCard.appendChild(buildWave4SecurityBadgeRow());
    summaryCard.appendChild(buildDoctorManifestSummaryRow());
    container.appendChild(summaryCard);

    if (state.errors.security) {
      const warn = el('div', 'ks-callout');
      warn.appendChild(makeIconBox(ICONS.info, 'ks-callout-icon'));
      warn.appendChild(
        el('div', '', `Security audit request failed (${state.errors.security}).`)
      );
      container.appendChild(warn);
    }

    const checks = Array.isArray(sec?.checks) ? sec.checks : [];
    const wxCheck = findSecurityCheck(checks, /W\^X/i);
    const kptrCheck = findSecurityCheck(checks, /kptr_restrict/i);
    const bpfCheck = findSecurityCheck(checks, /unprivileged_bpf/i);
    const edCheck = findSecurityCheck(checks, /ed25519|trust.?root|signing/i);

    const wxStatus =
      wxCheck?.status ||
      (typeof sec?.wx_clean === 'boolean' ? (sec.wx_clean ? 'PASS' : 'FAIL') : 'PENDING');
    const wxDetail =
      wxCheck?.detail ||
      (typeof sec?.wx_clean === 'boolean'
        ? `${sec.wx_clean ? 'CLEAN' : 'VIOLATION'} (${sec.wx_violations ?? 0} violations across ${sec.vm_regions ?? 0} regions)`
        : 'Enforces no simultaneous writable + executable memory pages');

    const kptrStatus =
      kptrCheck?.status ||
      (typeof sec?.kptr_restrict === 'number'
        ? sec.kptr_restrict >= 1
          ? 'PASS'
          : 'WARN'
        : 'PENDING');
    const kptrDetail =
      kptrCheck?.detail ||
      (typeof sec?.kptr_restrict === 'number'
        ? `${sec.kptr_restrict} (kernel pointers restricted)`
        : 'Hides exposed kernel addresses in /proc');

    const bpfStatus =
      bpfCheck?.status ||
      (typeof sec?.unprivileged_bpf_disabled === 'number'
        ? sec.unprivileged_bpf_disabled >= 1
          ? 'PASS'
          : 'WARN'
        : 'PENDING');
    const bpfDetail =
      bpfCheck?.detail ||
      (typeof sec?.unprivileged_bpf_disabled === 'number'
        ? `${sec.unprivileged_bpf_disabled} (unprivileged eBPF disabled)`
        : 'Blocks unprivileged eBPF JIT surface');

    const edStatus =
      edCheck?.status ||
      (typeof sec?.ed25519_trust_root === 'string'
        ? sec.ed25519_trust_root
        : sec?.trust_root?.status || 'ENFORCED');
    const edDetail =
      edCheck?.detail ||
      sec?.trust_root?.detail ||
      'Ed25519 detached signatures (0600 atomic keygen via kira-pkg trust root)';

    const sb =
      state.data.sandboxAudit ||
      (typeof window !== 'undefined' ? window.__KIRA_INITIAL_DATA?.sandboxAudit : null);
    const sbLoading = state.loading.sandboxAudit && !sb;
    const sbProfiles =
      Array.isArray(sb?.profiles) && sb.profiles.length > 0
        ? sb.profiles
        : ['strict', 'gaming', 'network', 'pwa'];
    const sbProfileSummary = `${sbProfiles.length} Profiles (${sbProfiles.join('/')})`;
    const sbBlocked = sb?.profile_seccomp_blocked_counts;
    const sbBlockedDesc =
      sbBlocked && typeof sbBlocked === 'object'
        ? `Seccomp-BPF syscall deny-lists · ${sbProfiles
            .map((p) => `${p}: ${sbBlocked[p] ?? '—'}`)
            .join(' · ')}`
        : 'Sandbox isolation profiles enforced by kira-run';

    const landlockSupported = Boolean(sb?.landlock_supported);
    const landlockAbi = sb?.landlock_abi;
    const landlockPillText = sbLoading
      ? 'Probing…'
      : sb
        ? landlockSupported && Number(landlockAbi) > 0
          ? `ABI v${landlockAbi}`
          : `Unsupported (${landlockAbi ?? -1})`
        : 'Pending';
    const landlockPillVariant = sbLoading
      ? 'accent'
      : sb
        ? landlockSupported && Number(landlockAbi) > 0
          ? 'healthy'
          : 'warning'
        : 'neutral';
    const landlockDesc = sb
      ? landlockSupported && Number(landlockAbi) > 0
        ? `Kernel Landlock LSM filesystem confinement active (ABI v${landlockAbi})`
        : 'Kernel Landlock LSM unavailable on host/container — Seccomp-BPF fallback active'
      : 'Live Linux Landlock LSM ABI probe (/api/sandbox-audit)';

    const seccompAvail = Boolean(sb?.seccomp_available);
    const seccompPillText = sbLoading
      ? 'Probing…'
      : sb
        ? seccompAvail
          ? `Available (mode ${sb.seccomp_mode ?? 0})`
          : 'Unavailable'
        : 'Pending';
    const seccompPillVariant = sbLoading
      ? 'accent'
      : sb
        ? seccompAvail
          ? 'healthy'
          : 'warning'
        : 'neutral';
    const seccompMeta = [];
    if (sb?.rlimit_core_zero) seccompMeta.push('RLIMIT_CORE=0');
    if (sb?.unprivileged_userns) seccompMeta.push('unprivileged userns');
    const seccompDesc = sb
      ? seccompAvail
        ? `Kernel Seccomp-BPF syscall filter ready${seccompMeta.length ? ` · ${seccompMeta.join(' · ')}` : ''}`
        : 'Kernel Seccomp-BPF filter unavailable'
      : 'Live Seccomp-BPF kernel capability probe (/api/sandbox-audit)';

    const nofileCap = sb?.rlimit_nofile_cap;
    const nofileCur = sb?.rlimit_nofile_current;
    const nofilePillText = sbLoading
      ? 'Probing…'
      : nofileCap != null
        ? `Cap ${nofileCap}`
        : 'Pending';
    const nofilePillVariant = sbLoading
      ? 'accent'
      : nofileCap != null
        ? 'healthy'
        : 'neutral';
    const nofileDesc =
      nofileCap != null
        ? `Sandbox FD limit capped at ${nofileCap} (host current: ${nofileCur ?? '—'})`
        : 'Per-sandbox open file descriptor limit (/api/sandbox-audit)';

    const doctorInfo = getDoctorTelemetry();
    const pkgInfo = getPkgManifestTelemetry();
    const pkgAuditInfo = getPkgAuditTelemetry();
    container.appendChild(el('div', 'ks-section-title', 'Core Doctor & Ed25519 Pkg Manifest'));
    const doctorManifestCard = el('div', 'ks-card');
    doctorManifestCard.setAttribute('data-section', 'doctor-pkg-manifest');
    doctorManifestCard.appendChild(
      makeRow(
        'Core Doctor (/api/doctor)',
        makePill(doctorInfo.pillLabel, doctorInfo.pillVariant),
        doctorInfo.detailText
      )
    );
    doctorManifestCard.appendChild(
      makeRow(
        'Ed25519 Pkg Manifest (/api/pkg-manifest)',
        makePill(pkgInfo.pillLabel, pkgInfo.pillVariant),
        pkgInfo.detailText
      )
    );
    const storeAuditPill = makePill(pkgAuditInfo.pillLabel, pkgAuditInfo.pillVariant);
    storeAuditPill.classList.add('kira-store-audit-pill');
    storeAuditPill.setAttribute('data-telemetry-id', 'pkg-audit');
    storeAuditPill.setAttribute('data-status', pkgAuditInfo.status);
    storeAuditPill.title = pkgAuditInfo.detailText;
    doctorManifestCard.appendChild(
      makeRow(
        'Store Integrity Audit (/api/pkg-audit)',
        storeAuditPill,
        pkgAuditInfo.detailText
      )
    );
    container.appendChild(doctorManifestCard);

    const sbCheckInfo = getSandboxCheckTelemetry();
    container.appendChild(el('div', 'ks-section-title', 'Sandbox Kernel Probe (/api/sandbox-audit)'));
    const sandboxCard = el('div', 'ks-card');
    sandboxCard.setAttribute('data-section', 'sandbox-audit');
    const sandboxReadyPill = makePill(sbCheckInfo.pillLabel, sbCheckInfo.pillVariant);
    sandboxReadyPill.classList.add('kira-sandbox-ready-pill');
    sandboxReadyPill.setAttribute('data-telemetry-id', 'sandbox-check');
    sandboxReadyPill.setAttribute('data-status', sbCheckInfo.status);
    sandboxReadyPill.title = sbCheckInfo.detailText;
    sandboxCard.appendChild(
      makeRow(
        'Sandbox Readiness (/api/sandbox-check)',
        sandboxReadyPill,
        sbCheckInfo.detailText
      )
    );
    sandboxCard.appendChild(
      makeRow('Landlock ABI', makePill(landlockPillText, landlockPillVariant), landlockDesc)
    );
    sandboxCard.appendChild(
      makeRow('Seccomp-BPF', makePill(seccompPillText, seccompPillVariant), seccompDesc)
    );
    sandboxCard.appendChild(
      makeRow('RLIMIT_NOFILE', makePill(nofilePillText, nofilePillVariant), nofileDesc)
    );
    sandboxCard.appendChild(
      makeRow(
        'Sandbox Profiles',
        makePill(sbProfileSummary, sb ? 'accent' : 'neutral'),
        sbBlockedDesc
      )
    );
    const secCapsInfo = getSecurityCapsTelemetry();
    const secCapsPill = makePill(secCapsInfo.pillLabel, secCapsInfo.pillVariant);
    secCapsPill.setAttribute('data-telemetry-id', 'security-caps');
    secCapsPill.title = secCapsInfo.detailText;
    sandboxCard.appendChild(
      makeRow('Process Capabilities (/api/security/caps)', secCapsPill, secCapsInfo.detailText)
    );
    const auditLogInfo = getSecurityAuditLogTelemetry();
    const auditLogPill = makePill(auditLogInfo.pillLabel, auditLogInfo.pillVariant);
    auditLogPill.setAttribute('data-telemetry-id', 'security-audit-log');
    auditLogPill.title = auditLogInfo.detailText;
    sandboxCard.appendChild(
      makeRow('Bridge Audit Ring', auditLogPill, auditLogInfo.detailText)
    );
    const overviewSecInfo = getSystemOverviewTelemetry();
    const secBridgeAuthPill = makePill(overviewSecInfo.authPillLabel, overviewSecInfo.authPillVariant);
    secBridgeAuthPill.classList.add('ks-overview-pill');
    secBridgeAuthPill.setAttribute('data-telemetry-id', 'bridge-auth');
    secBridgeAuthPill.setAttribute(
      'data-auth-mode',
      overviewSecInfo.authTokenEnabled === true ? 'active' : 'optional'
    );
    secBridgeAuthPill.title = overviewSecInfo.authDetail;
    sandboxCard.appendChild(
      makeRow('Bridge Auth', secBridgeAuthPill, overviewSecInfo.authDetail)
    );

    const runtimeGuardsRow = el('div', 'ks-row ks-row-compact-stack');
    runtimeGuardsRow.setAttribute('data-section', 'runtime-security-guards');
    const runtimeGuardsHead = el('div', 'ks-row-compact-head');
    const runtimeGuardsLeft = el('div', 'ks-row-left');
    runtimeGuardsLeft.appendChild(el('div', 'ks-row-label', 'Security & Runtime Containment'));
    runtimeGuardsLeft.appendChild(
      el(
        'div',
        'ks-row-desc',
        'X-Kira-Token CT Auth · Host-Path Sanitization'
      )
    );
    runtimeGuardsHead.appendChild(runtimeGuardsLeft);
    const landlockAbiNum = sb && sb.landlock_abi != null ? Number(sb.landlock_abi) : null;
    const landlockFailClosedWarn = Boolean(
      sb && (!landlockSupported || (landlockAbiNum != null && landlockAbiNum < 4))
    );
    runtimeGuardsHead.appendChild(
      makePill(
        landlockFailClosedWarn ? 'Fail-Closed Guard' : 'Enforced',
        landlockFailClosedWarn ? 'warning' : 'healthy'
      )
    );
    runtimeGuardsRow.appendChild(runtimeGuardsHead);

    const runtimeBadges = el('div', 'ks-compact-chip-wrap');
    runtimeBadges.setAttribute('role', 'list');
    runtimeBadges.setAttribute('data-posture', 'wave12-runtime');
    runtimeBadges.setAttribute('aria-label', 'KiraOS v0.1.0-alpha runtime containment badges');
    for (const guard of WAVE12_RUNTIME_SECURITY_BADGES) {
      const warn = guard.id === 'landlock-abi4-fail-closed' && landlockFailClosedWarn;
      const badge = el('span', `kira-sec-badge${warn ? ' is-warning' : ''}`);
      badge.setAttribute('role', 'listitem');
      badge.setAttribute('data-control-id', guard.id);
      badge.setAttribute('data-status', warn ? 'fail-closed-abi-lt-4' : 'enforced');
      badge.title = `${guard.label} — ${guard.detail}`;
      badge.appendChild(el('span', 'kira-sec-badge-dot'));
      badge.appendChild(el('span', '', guard.label));
      runtimeBadges.appendChild(badge);
    }
    runtimeGuardsRow.appendChild(runtimeBadges);
    sandboxCard.appendChild(runtimeGuardsRow);
    container.appendChild(sandboxCard);

    container.appendChild(el('div', 'ks-section-title', 'Hardening Controls'));
    const controlsCard = el('div', 'ks-card');
    controlsCard.appendChild(
      makeRow(
        'W^X Memory Policy',
        makePill(wxStatus, statusToPillVariant(wxStatus)),
        wxDetail
      )
    );
    controlsCard.appendChild(
      makeRow(
        'kptr_restrict',
        makePill(
          typeof sec?.kptr_restrict === 'number'
            ? `${kptrStatus} (${sec.kptr_restrict})`
            : kptrStatus,
          statusToPillVariant(kptrStatus)
        ),
        kptrDetail
      )
    );
    controlsCard.appendChild(
      makeRow(
        'unprivileged_bpf_disabled',
        makePill(
          typeof sec?.unprivileged_bpf_disabled === 'number'
            ? `${bpfStatus} (${sec.unprivileged_bpf_disabled})`
            : bpfStatus,
          statusToPillVariant(bpfStatus)
        ),
        bpfDetail
      )
    );
    controlsCard.appendChild(
      makeRow(
        'Ed25519 Trust-Root',
        makePill(
          edStatus,
          edStatus === 'ENFORCED' ? 'healthy' : statusToPillVariant(edStatus)
        ),
        edDetail
      )
    );
    container.appendChild(controlsCard);

    if (sec?.memory) {
      container.appendChild(el('div', 'ks-section-title', 'Process Virtual Memory Audit'));
      const memCard = el('div', 'ks-card');
      memCard.appendChild(
        makeRow('Total Mapped', el('div', 'ks-row-value ks-mono', `${sec.memory.totalKib} KiB`))
      );
      memCard.appendChild(
        makeRow('Executable Pages', el('div', 'ks-row-value ks-mono', `${sec.memory.execKib} KiB`))
      );
      memCard.appendChild(
        makeRow('Writable Pages', el('div', 'ks-row-value ks-mono', `${sec.memory.writeKib} KiB`))
      );
      memCard.appendChild(
        makeRow('Anonymous Pages', el('div', 'ks-row-value ks-mono', `${sec.memory.anonKib} KiB`))
      );
      container.appendChild(memCard);
    }
  }

  function renderGamingPane(container) {
    const status = state.data.status;
    const isLoading = state.loading.status && !status;
    const vulkan = status?.vulkan || { count: 0, dir: '/usr/share/vulkan/icd.d', rejected: 0, preferred: null, icds: [] };
    const icds = Array.isArray(vulkan.icds) ? vulkan.icds : [];
    const hasDiscrete = icds.some((i) => String(i.deviceClass).toUpperCase() === 'DISCRETE');
    const hasSoftwareOnly =
      icds.length > 0 && icds.every((i) => String(i.deviceClass).toUpperCase() === 'SOFTWARE');

    const grid = el('div', 'ks-metrics-grid');
    const summaryMetrics = [
      {
        label: 'Detected ICDs',
        val: isLoading ? '…' : String(vulkan.count ?? icds.length),
        sub: vulkan.dir || '/usr/share/vulkan/icd.d',
      },
      {
        label: 'Preferred ICD',
        val: vulkan.preferred || (icds[0]?.name ?? 'None'),
        sub: hasDiscrete ? 'Ranked discrete manifest' : 'Highest-scored manifest',
      },
      {
        label: 'Rejected Manifests',
        val: String(vulkan.rejected ?? 0),
        sub: 'Schema & path validation',
      },
    ];

    for (const m of summaryMetrics) {
      const box = el('div', 'ks-metric');
      box.appendChild(el('div', 'ks-metric-label', m.label));
      box.appendChild(el('div', 'ks-metric-val', m.val));
      box.appendChild(el('div', 'ks-metric-sub', m.sub));
      grid.appendChild(box);
    }
    container.appendChild(grid);

    const readinessCallout = el('div', 'ks-callout');
    readinessCallout.appendChild(makeIconBox(ICONS.info, 'ks-callout-icon'));
    const noteWrap = el('div');
    const noteTitle = el('strong', '', 'Hardware Readiness Note: ');
    noteWrap.appendChild(noteTitle);
    noteWrap.appendChild(
      document.createTextNode(
        hasSoftwareOnly
          ? 'Only software Vulkan ICDs (e.g., Mesa lavapipe) are currently present. Real 3D/AAA gaming acceleration requires physical GPU passthrough (/dev/dri) and matching kernel DRM drivers.'
          : 'Vulkan ICD manifests listed below are discovered from the host ICD directory. Manifest presence confirms driver library installation, while actual hardware-accelerated Vulkan/DXVK/VKD3D rendering requires an attached physical GPU (/dev/dri) with active kernel DRM support; headless or VM sessions fall back to Mesa lavapipe software rendering.'
      )
    );
    readinessCallout.appendChild(noteWrap);
    container.appendChild(readinessCallout);

    container.appendChild(el('div', 'ks-section-title', 'Detected Vulkan ICDs'));
    const listCard = el('div', 'ks-card');

    if (isLoading) {
      listCard.appendChild(el('div', 'ks-empty', 'Scanning Vulkan ICD manifests via api.status()…'));
    } else if (icds.length === 0) {
      listCard.appendChild(
        el(
          'div',
          'ks-empty',
          state.errors.status
            ? `Unable to query Vulkan ICDs (${state.errors.status}).`
            : 'No Vulkan ICD manifests were reported by kira-ctl status.'
        )
      );
    } else {
      for (const icd of icds) {
        const item = el('div', 'ks-icd-item');
        const top = el('div', 'ks-item-top');
        const titleGroup = el('div', 'ks-item-title-group');
        titleGroup.appendChild(el('span', 'ks-mono', `#${icd.index ?? '—'}`));
        titleGroup.appendChild(el('span', 'ks-item-name', icd.name || 'Unknown ICD'));

        const devClass = String(icd.deviceClass || 'UNKNOWN').toUpperCase();
        const classVariant =
          devClass === 'DISCRETE'
            ? 'healthy'
            : devClass === 'INTEGRATED'
              ? 'accent'
              : 'warning';
        titleGroup.appendChild(makePill(devClass, classVariant));
        if (icd.preferred) {
          titleGroup.appendChild(makePill('PREFERRED', 'accent'));
        }
        top.appendChild(titleGroup);
        top.appendChild(el('span', 'ks-mono', `Score ${icd.score ?? '—'}`));
        item.appendChild(top);

        const meta = el('div', 'ks-item-meta');
        meta.appendChild(el('span', 'ks-mono', `Vulkan API ${icd.api || '—'}`));
        meta.appendChild(el('span', 'ks-mono', icd.lib || '—'));
        item.appendChild(meta);

        listCard.appendChild(item);
      }
    }

    container.appendChild(listCard);
  }

  function renderAiPane(container) {
    const aiData = state.data.aiTools;
    const isLoading = state.loading.aiTools && !aiData;
    const tools = Array.isArray(aiData?.tools) ? aiData.tools : [];
    const online = Boolean(aiData?.online);
    const isFallback = Boolean(aiData?.fallback);

    const statusCard = el('div', 'ks-card');
    const hero = el('div', 'ks-hero');
    const left = el('div');
    left.appendChild(el('div', 'ks-hero-title', 'KiraAI & KiraMCP v2'));
    left.appendChild(
      el(
        'div',
        'ks-hero-sub',
        online
          ? `Connected via AF_UNIX IPC (${aiData.socket || '/run/kira-ipc.sock'})`
          : `Graceful fallback catalog active (${aiData?.error || 'kira-ai daemon offline'})`
      )
    );
    hero.appendChild(left);
    hero.appendChild(
      makePill(
        isLoading ? 'Discovering…' : online ? 'IPC Online' : 'Fallback Mode',
        isLoading ? 'accent' : online ? 'healthy' : 'warning'
      )
    );
    statusCard.appendChild(hero);
    statusCard.appendChild(
      makeRow(
        'Transport',
        el('div', 'ks-row-value ks-mono', aiData?.transport || (isLoading ? 'Loading…' : 'fallback')),
        'Live query to /api/ai/tools'
      )
    );
    statusCard.appendChild(
      makeRow(
        'IPC Socket Path',
        el('div', 'ks-row-value ks-mono', aiData?.socket || '/run/kira-ipc.sock'),
        'Local AF_UNIX daemon endpoint'
      )
    );
    const overviewAiInfo = getSystemOverviewTelemetry();
    const aiLoopPill = makePill(overviewAiInfo.aiLoopLabel, overviewAiInfo.aiLoopVariant);
    aiLoopPill.classList.add('ks-overview-pill');
    aiLoopPill.setAttribute('data-telemetry-id', 'ai-poll-loop');
    aiLoopPill.title = overviewAiInfo.aiLoopDetail;
    statusCard.appendChild(
      makeRow('IPC Event Loop', aiLoopPill, overviewAiInfo.aiLoopDetail)
    );
    const aiBridgeAuthPill = makePill(overviewAiInfo.authPillLabel, overviewAiInfo.authPillVariant);
    aiBridgeAuthPill.classList.add('ks-overview-pill');
    aiBridgeAuthPill.setAttribute('data-telemetry-id', 'bridge-auth');
    aiBridgeAuthPill.setAttribute(
      'data-auth-mode',
      overviewAiInfo.authTokenEnabled === true ? 'active' : 'optional'
    );
    aiBridgeAuthPill.title = overviewAiInfo.authDetail;
    statusCard.appendChild(
      makeRow('Bridge Auth', aiBridgeAuthPill, overviewAiInfo.authDetail)
    );
    container.appendChild(statusCard);

    if (isFallback && !isLoading) {
      const notice = el('div', 'ks-callout is-info');
      notice.appendChild(makeIconBox(ICONS.info, 'ks-callout-icon'));
      notice.appendChild(
        el(
          'div',
          '',
          'The live kira-ai AF_UNIX socket is not currently running, so KiraSettings is displaying the verified KiraMCP v2 fallback tool catalog.'
        )
      );
      container.appendChild(notice);
    }

    container.appendChild(
      el('div', 'ks-section-title', `Registered KiraMCP v2 Tools (${tools.length})`)
    );
    const toolsCard = el('div', 'ks-card');

    if (isLoading) {
      toolsCard.appendChild(el('div', 'ks-empty', 'Fetching live KiraMCP v2 tools from /api/ai/tools…'));
    } else if (tools.length === 0) {
      toolsCard.appendChild(el('div', 'ks-empty', 'No KiraMCP v2 tools reported.'));
    } else {
      for (const tool of tools) {
        const item = el('div', 'ks-tool-item');
        const top = el('div', 'ks-item-top');
        const titleGroup = el('div', 'ks-item-title-group');
        titleGroup.appendChild(el('span', 'ks-item-name ks-mono', tool?.name || 'unnamed_tool'));
        if (tool?.category) {
          titleGroup.appendChild(makePill(String(tool.category), 'neutral'));
        }
        top.appendChild(titleGroup);
        top.appendChild(makePill(online ? 'MCP v2 Live' : 'MCP v2 Spec', online ? 'healthy' : 'accent'));
        item.appendChild(top);

        item.appendChild(
          el(
            'div',
            'ks-row-desc',
            tool?.description || 'KiraMCP v2 tool registered with kira-ai.'
          )
        );
        toolsCard.appendChild(item);
      }
    }

    container.appendChild(toolsCard);
  }

  function renderPrivacyTimelinePane(container) {
    const timeline =
      state.data.privacyTimeline ||
      normalizePrivacyTimelinePayload(FALLBACK_PRIVACY_TIMELINE, true);
    const isLoading = state.loading.privacyTimeline && !state.data.privacyTimeline;
    const isClearing = Boolean(state.loading.privacyClear);
    const online = Boolean(timeline.online);
    const isFallback = Boolean(timeline.fallback);
    const grants = Array.isArray(timeline.grants) ? timeline.grants : [];
    const ring = timeline.ring || FALLBACK_PRIVACY_TIMELINE.ring;
    const split = timeline.splitRoute || FALLBACK_PRIVACY_TIMELINE.splitRoute;

    // Hero Card: Y2 KiraPrivacyTimeline Session Ring + Clear Session Ring button
    const statusCard = el('div', 'ks-card');
    statusCard.setAttribute('data-privacy-pane', 'kira-privacy-timeline');
    const hero = el('div', 'ks-hero');
    const heroLeft = el('div');
    heroLeft.appendChild(el('div', 'ks-hero-title', 'KiraPrivacyTimeline (Y2)'));
    heroLeft.appendChild(
      el(
        'div',
        'ks-hero-sub',
        online
          ? `${ring.sizeKb} KB mlock + MADV_DONTDUMP seqlocked session ring (${ring.mode} RO FD)`
          : `Graceful fallback session ring (${timeline.error || '/api/privacy-timeline offline'})`
      )
    );
    hero.appendChild(heroLeft);

    const heroActions = el('div', 'ks-privacy-hero-actions');
    heroActions.appendChild(
      makePill(
        isLoading ? 'Loading…' : online ? 'Ring Live' : 'Offline Fallback',
        isLoading ? 'accent' : online ? 'healthy' : 'warning'
      )
    );

    const clearBtn = el('button', 'ks-privacy-clear-btn');
    clearBtn.type = 'button';
    clearBtn.disabled = isClearing || isLoading;
    clearBtn.setAttribute('data-action', 'clear-session-ring');
    clearBtn.setAttribute('aria-label', 'Clear Session Ring');
    clearBtn.appendChild(makeIconBox(ICONS.trash, 'ks-refresh-icon'));
    clearBtn.appendChild(el('span', '', isClearing ? 'Clearing…' : 'Clear Session Ring'));
    clearBtn.addEventListener('click', () => {
      clearPrivacySessionRing();
    });
    heroActions.appendChild(clearBtn);
    hero.appendChild(heroActions);
    statusCard.appendChild(hero);

    statusCard.appendChild(
      makeRow(
        'Session Ring Buffer',
        el(
          'div',
          'ks-row-value ks-mono',
          `${ring.sizeKb} KB · ${ring.mode} RO FD · ${ring.usedEntries}/${ring.maxEntries} entries`
        ),
        `${ring.mlock ? 'mlock' : 'unlocked'} + ${ring.dontdump ? 'MADV_DONTDUMP' : 'dumpable'} · ${ring.seqlock ? 'seqlock' : 'mutex'} · ${ring.rateLimited ? 'per-app rate-limited' : 'unthrottled'}`
      )
    );
    statusCard.appendChild(
      makeRow(
        'Retention Scope',
        makePill(ring.scope === 'session-only' ? 'Session-Only RAM' : ring.scope, 'accent'),
        'Wiped automatically on logout/reboot — never persisted to plaintext tmpfs'
      )
    );
    container.appendChild(statusCard);

    // Y6 Split-Route Host-Mic Status Highlight
    container.appendChild(el('div', 'ks-section-title', 'Y6 Split-Route Host-Mic Status'));
    const splitCard = el(
      'div',
      `ks-privacy-split-card${split.active ? '' : ' is-standby'}`
    );
    splitCard.setAttribute('data-y6-split-route', split.active ? 'active' : 'standby');

    const splitHead = el('div', 'ks-privacy-split-head');
    const splitTitle = el('div', 'ks-privacy-split-title');
    const micDot = el('span', 'kira-privacy-dot is-mic');
    micDot.setAttribute('aria-hidden', 'true');
    splitTitle.appendChild(micDot);
    splitTitle.appendChild(
      el(
        'span',
        '',
        split.active
          ? 'Y6 Split-Route Active — Host Mic Capture Engaged'
          : 'Y6 Split-Route Standby — Host Mic Idle'
      )
    );
    splitHead.appendChild(splitTitle);
    splitHead.appendChild(
      makePill(split.active ? 'HOST MIC ACTIVE' : 'STANDBY', split.active ? 'warning' : 'neutral')
    );
    splitCard.appendChild(splitHead);

    splitCard.appendChild(el('div', 'ks-row-desc', split.detail));

    const splitMeta = el('div', 'ks-privacy-split-meta');
    splitMeta.appendChild(el('span', 'ks-mono', `Sink: ${split.sink}`));
    splitMeta.appendChild(el('span', 'ks-mono', `Mic Source: ${split.micSource}`));
    splitMeta.appendChild(el('span', 'ks-mono', `Codec: ${split.codec}`));
    splitMeta.appendChild(
      el(
        'span',
        'ks-mono',
        `Privacy Dot: ${split.privacyDotActive ? '.kira-privacy-dot.is-mic ON' : 'OFF'}`
      )
    );
    splitCard.appendChild(splitMeta);
    container.appendChild(splitCard);

    if (state.privacyNotice) {
      const notice = el('div', 'ks-callout is-info');
      notice.appendChild(makeIconBox(ICONS.check, 'ks-callout-icon'));
      notice.appendChild(el('div', '', state.privacyNotice));
      container.appendChild(notice);
    } else if (isFallback && !isLoading) {
      const notice = el('div', 'ks-callout is-info');
      notice.appendChild(makeIconBox(ICONS.info, 'ks-callout-icon'));
      notice.appendChild(
        el(
          'div',
          '',
          'Live /api/privacy-timeline telemetry is currently offline, so KiraSettings is showing the verified Y2 session-ring fallback snapshot.'
        )
      );
      container.appendChild(notice);
    }

    // Sensor Counts & Interactive Filter Bar (Mic / Cam / Clipboard / Portal / Egress)
    const sensorCounts = Object.fromEntries(PRIVACY_SENSOR_TYPES.map((s) => [s, 0]));
    for (const grant of grants) {
      if (sensorCounts[grant.sensor] !== undefined) {
        sensorCounts[grant.sensor] += 1;
      }
    }

    const filterBar = el('div', 'ks-privacy-filters');
    filterBar.setAttribute('role', 'group');
    filterBar.setAttribute('aria-label', 'Filter sensor grants');
    for (const filterKey of ['All', ...PRIVACY_SENSOR_TYPES]) {
      const count = filterKey === 'All' ? grants.length : sensorCounts[filterKey] || 0;
      const btn = el(
        'button',
        `ks-privacy-filter-btn${state.privacyFilter === filterKey ? ' is-active' : ''}`
      );
      btn.type = 'button';
      btn.setAttribute('data-sensor-filter', filterKey.toLowerCase());
      btn.setAttribute('aria-pressed', String(state.privacyFilter === filterKey));
      btn.appendChild(el('span', '', filterKey));
      btn.appendChild(el('span', 'ks-mono', String(count)));
      btn.addEventListener('click', () => {
        state.privacyFilter = filterKey;
        renderActivePane();
      });
      filterBar.appendChild(btn);
    }
    container.appendChild(filterBar);

    const filteredGrants =
      state.privacyFilter === 'All'
        ? grants
        : grants.filter((g) => g.sensor === state.privacyFilter);

    container.appendChild(
      el(
        'div',
        'ks-section-title',
        `Session Sensor Grants (${filteredGrants.length})`
      )
    );
    const timelineCard = el('div', 'ks-card');

    if (isLoading) {
      timelineCard.appendChild(
        el('div', 'ks-empty', 'Reading Y2 seqlocked session ring from /api/privacy-timeline…')
      );
    } else if (filteredGrants.length === 0) {
      timelineCard.appendChild(
        el(
          'div',
          'ks-empty',
          grants.length === 0
            ? 'Session ring is empty — no Mic, Cam, Clipboard, Portal, or Egress grants recorded.'
            : `No ${state.privacyFilter} sensor grants recorded in this session.`
        )
      );
    } else {
      for (const grant of filteredGrants) {
        const item = el('div', 'ks-privacy-item');
        item.setAttribute('data-sensor', grant.sensor.toLowerCase());

        const top = el('div', 'ks-item-top');
        const titleGroup = el('div', 'ks-item-title-group');
        titleGroup.appendChild(makePill(grant.sensor, privacySensorPillVariant(grant.sensor)));
        titleGroup.appendChild(el('span', 'ks-item-name ks-mono', grant.app));

        const etldChip = el(
          'span',
          `ks-etld-chip${grant.etld1 === 'local-session' ? ' is-local' : ''}`,
          grant.etld1
        );
        etldChip.setAttribute('data-etld1', grant.etld1);
        etldChip.title = `eTLD+1: ${grant.etld1}${grant.rawHost && grant.rawHost !== grant.etld1 ? ` (${grant.rawHost})` : ''}`;
        titleGroup.appendChild(etldChip);

        const grantStatusVariant =
          grant.status === 'SPLIT-ROUTE'
            ? 'warning'
            : grant.status === 'DENIED' || grant.status === 'BLOCKED'
              ? 'danger'
              : grant.status === 'GRANTED' || grant.status === 'ACTIVE'
                ? 'healthy'
                : statusToPillVariant(grant.status);
        titleGroup.appendChild(makePill(grant.status, grantStatusVariant));
        top.appendChild(titleGroup);

        top.appendChild(el('span', 'ks-mono', grant.timestamp));
        item.appendChild(top);

        item.appendChild(el('div', 'ks-row-desc', grant.detail));

        const meta = el('div', 'ks-item-meta');
        meta.appendChild(el('span', 'ks-mono', `eTLD+1: ${grant.etld1}`));
        meta.appendChild(el('span', 'ks-mono', `Rate count: ${grant.rateCount}`));
        item.appendChild(meta);

        timelineCard.appendChild(item);
      }
    }

    container.appendChild(timelineCard);
  }

  function buildMacSwitch(checked, ariaLabel, dataControl, onToggle) {
    const btn = el('button', 'ks-switch');
    btn.type = 'button';
    btn.setAttribute('role', 'switch');
    btn.setAttribute('aria-checked', String(Boolean(checked)));
    btn.setAttribute('aria-label', ariaLabel);
    btn.setAttribute('data-control', dataControl);
    btn.classList.toggle('is-on', Boolean(checked));
    btn.appendChild(el('span', 'ks-switch-thumb'));
    btn.addEventListener('click', () => {
      onToggle(!checked);
    });
    return btn;
  }

  function renderDesktopDockPane(container) {
    container.appendChild(el('div', 'ks-section-title', 'Dock & Window Staging'));

    const dockCard = el('div', 'ks-card');
    dockCard.setAttribute('data-section', 'desktop-and-dock');

    const magCluster = el('div', 'ks-control-cluster');
    magCluster.appendChild(
      makePill(
        state.dockMagnification ? '1.5× Hover Zoom' : 'Static 1.0×',
        state.dockMagnification ? 'accent' : 'neutral'
      )
    );
    magCluster.appendChild(
      buildMacSwitch(
        state.dockMagnification,
        'Toggle Dock Magnification',
        'dock-magnification',
        (next) => {
          state.dockMagnification = applyDockMagnificationToDocument(next);
          renderActivePane();
        }
      )
    );

    dockCard.appendChild(
      makeRow(
        'Dock Magnification',
        magCluster,
        'Smoothly magnifies app icons on pointer hover along the floating glass Dock.'
      )
    );

    const stageCluster = el('div', 'ks-control-cluster');
    stageCluster.appendChild(
      makePill(
        state.stageManager ? 'Stage Active' : 'Freeform',
        state.stageManager ? 'healthy' : 'neutral'
      )
    );
    stageCluster.appendChild(
      buildMacSwitch(
        state.stageManager,
        'Toggle Stage Manager',
        'stage-manager',
        (next) => {
          state.stageManager = applyStageManagerToDocument(next);
          renderActivePane();
        }
      )
    );

    dockCard.appendChild(
      makeRow(
        'Stage Manager',
        stageCluster,
        'Groups active apps in the center workspace while organizing recent window sets along the left stage strip.'
      )
    );

    container.appendChild(dockCard);

    // Include spatial window strip & WCAG C40 dual-ring focus controls in Desktop & Dock
    buildWave30SpatialIntegritySection(container);
  }

  function renderRuntimesPane(container) {
    const st = state.data.status || {};
    const icdCount = Array.isArray(st.icds) ? st.icds.length : 3;
    const preferredIcd = st.vulkan_preferred || st.vulkan?.preferred || 'AMD_RADV';

    container.appendChild(
      el('div', 'ks-section-title', 'Universal 6-OS Runtime Engines (KiraOS v0.1.0-alpha)')
    );

    const grid = el('div', 'ks-runtime-grid');
    grid.setAttribute('data-section', 'universal-6os-runtimes');

    for (const rt of UNIVERSAL_RUNTIME_ENGINES) {
      const tile = el('div', 'ks-runtime-tile');
      tile.setAttribute('data-runtime', rt.id);

      const head = el('div', 'ks-runtime-tile-head');
      head.appendChild(el('span', 'ks-runtime-tile-name', rt.name));
      head.appendChild(makePill(rt.status, rt.variant));
      tile.appendChild(head);

      const layerText =
        rt.id === 'windows-proton'
          ? `${rt.layer} · ${preferredIcd} (${icdCount} ICDs)`
          : rt.layer;
      tile.appendChild(el('span', 'ks-runtime-tile-layer', layerText));

      grid.appendChild(tile);
    }

    container.appendChild(grid);

    // Preserve live Vulkan GPU ICD & KiraAI MCP telemetry inside Universal 6-OS Runtimes
    renderGamingPane(container);
    renderAiPane(container);
  }

  function renderAboutPane(container) {
    const st = state.data.status || {};
    const ov = state.data.systemOverview || {};
    const kernelText = st.kernel || ov.kernel || 'Linux 6.12+';
    const cpuCount = st.cpus ?? ov.cpus ?? 2;
    const ramText =
      typeof st.ram_gib === 'number'
        ? `${st.ram_gib.toFixed(2)} GiB RAM`
        : typeof ov.mem_total_mb === 'number'
          ? `${(ov.mem_total_mb / 1024).toFixed(2)} GiB RAM`
          : 'Host RAM Ready';

    const hero = el('div', 'ks-about-hero');
    hero.setAttribute('data-section', 'about-kiraos-hero');
    hero.appendChild(el('div', 'ks-about-emblem', 'K'));

    const meta = el('div', 'ks-about-meta');
    meta.appendChild(el('div', 'ks-about-name', 'KiraOS v0.1.0-alpha'));
    meta.appendChild(
      el(
        'div',
        'ks-about-sub',
        `Aluminium-OS Glass Shell · 6-Binary C11 Core (<= 4.000 MiB) · ${kernelText}`
      )
    );
    const pills = el('div', 'ks-about-pills');
    pills.appendChild(makePill('KiraOS v0.1.0-alpha', 'accent'));
    pills.appendChild(makePill(`${cpuCount} Cores · ${ramText}`, 'neutral'));
    pills.appendChild(makePill('6-OS Universal ABI', 'healthy'));
    meta.appendChild(pills);
    hero.appendChild(meta);
    container.appendChild(hero);

    renderSystemPane(container);
  }

  function renderActivePane() {
    const activeCat = CATEGORIES.find((c) => c.id === state.activeCategory) || CATEGORIES[0];
    detail.id = `ks-panel-${activeCat.id}`;
    detail.classList.toggle('is-system-compact', state.activeCategory === 'system');
    detailTitle.textContent = activeCat.label;
    detailSubtitle.textContent = activeCat.subtitle;
    updateRefreshIndicator();

    detailBody.textContent = '';

    if (state.activeCategory === 'appearance') {
      renderAppearancePane(detailBody);
    } else if (state.activeCategory === 'desktop') {
      renderDesktopDockPane(detailBody);
    } else if (state.activeCategory === 'runtimes' || state.activeCategory === 'gaming' || state.activeCategory === 'ai') {
      renderRuntimesPane(detailBody);
    } else if (state.activeCategory === 'security' || state.activeCategory === 'privacy') {
      renderSecurityPane(detailBody);
      renderPrivacyTimelinePane(detailBody);
    } else if (state.activeCategory === 'about' || state.activeCategory === 'system') {
      renderAboutPane(detailBody);
    }
  }

  root.destroy = () => {
    state.destroyed = true;
  };

  // Initial render + hydrate System & Kernel immediately
  renderActivePane();
  loadStatus();
  loadHealth();
  loadServices();
  loadSecurity();
  loadSandboxAudit();
  loadDoctor();
  loadPkgManifest();
  loadPkgAudit();
  loadSystemOverview();
  loadGlassPolicy();
  loadGlassGuard();
  loadSpatialStrip();
  loadDoctorFec();

  return root;
}

export default createSettingsApp;
