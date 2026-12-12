/**
 * KiraOS v0.1.0-alpha — Wave 42 Aluminium-OS Dynamic Island & Control Center
 * Zero-dependency browser module with safe self-initialization and DOM fallbacks.
 */
(function initW42IslandControlModule() {
  'use strict';

  const STYLE_ID = 'w42-island-control-styles';
  const ISLAND_ID = 'w42-dynamic-island';
  const CC_TRIGGER_ID = 'w42-cc-trigger';
  const CC_PANEL_ID = 'w42-control-center';

  const PERF_MODES = [
    { id: 'eco-2g', label: 'Eco 2G', blur: '8px', saturate: '120%' },
    { id: 'balanced-4g', label: 'Balanced 4G', blur: '20px', saturate: '160%' },
    { id: 'flagship-hidpi', label: 'Flagship HiDPI', blur: '32px', saturate: '190%' },
  ];

  const CONNECTIVITY_ITEMS = [
    { id: 'wifi', label: 'Wi-Fi', onText: 'KiraNet 6E', offText: 'Off', active: true, icon: 'wifi' },
    { id: 'bluetooth', label: 'Bluetooth', onText: 'On', offText: 'Off', active: true, icon: 'bluetooth' },
    { id: 'ambientdrop', label: 'AirDrop / AmbientDrop', onText: 'Receiving', offText: 'Off', active: true, icon: 'airdrop' },
    { id: 'focus', label: 'Focus Mode', onText: 'Active', offText: 'Off', active: false, icon: 'focus' },
  ];

  function getIconSvg(name) {
    switch (name) {
      case 'wifi':
        return '<svg viewBox="0 0 24 24" width="15" height="15" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><path d="M5 12.55a11 11 0 0 1 14.08 0"/><path d="M1.42 9a16 16 0 0 1 21.16 0"/><path d="M8.53 16.11a6 6 0 0 1 6.95 0"/><circle cx="12" cy="20" r="1" fill="currentColor"/></svg>';
      case 'bluetooth':
        return '<svg viewBox="0 0 24 24" width="15" height="15" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><polyline points="6.5 6.5 17.5 17.5 12 23 12 1 17.5 6.5 6.5 17.5"/></svg>';
      case 'airdrop':
        return '<svg viewBox="0 0 24 24" width="15" height="15" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><path d="M4.9 19.1C1 15.2 1 8.8 4.9 4.9"/><path d="M7.8 16.2c-2.3-2.3-2.3-6.1 0-8.5"/><circle cx="12" cy="12" r="2"/><path d="M16.2 7.8c2.3 2.3 2.3 6.1 0 8.5"/><path d="M19.1 4.9C23 8.8 23 15.1 19.1 19"/></svg>';
      case 'focus':
        return '<svg viewBox="0 0 24 24" width="15" height="15" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><path d="M21 12.79A9 9 0 1 1 11.21 3 7 7 0 0 0 21 12.79z"/></svg>';
      case 'brightness':
        return '<svg viewBox="0 0 24 24" width="14" height="14" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><circle cx="12" cy="12" r="4"/><path d="M12 2v2"/><path d="M12 20v2"/><path d="m4.93 4.93 1.41 1.41"/><path d="m17.66 17.66 1.41 1.41"/><path d="M2 12h2"/><path d="M20 12h2"/><path d="m6.34 17.66-1.41 1.41"/><path d="m19.07 4.93-1.41 1.41"/></svg>';
      case 'volume':
        return '<svg viewBox="0 0 24 24" width="14" height="14" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><polygon points="11 5 6 9 2 9 2 15 6 15 11 19 11 5"/><path d="M15.54 8.46a5 5 0 0 1 0 7.07"/><path d="M19.07 4.93a10 10 0 0 1 0 14.14"/></svg>';
      case 'cc':
      default:
        return '<svg viewBox="0 0 24 24" width="15" height="15" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><rect x="3" y="5" width="18" height="6" rx="3"/><circle cx="16" cy="8" r="1.5" fill="currentColor"/><rect x="3" y="13" width="18" height="6" rx="3"/><circle cx="8" cy="16" r="1.5" fill="currentColor"/></svg>';
    }
  }

  function injectStyles() {
    if (document.getElementById(STYLE_ID)) return;

    const style = document.createElement('style');
    style.id = STYLE_ID;
    style.textContent = `
      :root {
        --w42-glass-blur: 20px;
        --w42-glass-saturate: 160%;
        --w42-display-brightness: 85%;
        --w42-audio-volume: 72%;
        --w42-island-bg: rgba(10, 12, 18, 0.88);
        --w42-island-border: rgba(255, 255, 255, 0.14);
        --w42-cc-bg: rgba(18, 22, 32, 0.72);
        --w42-cc-border: rgba(255, 255, 255, 0.16);
        --w42-accent: #38bdf8;
        --w42-emerald: #10b981;
      }

      /* Dynamic Island */
      .w42-dynamic-island {
        position: relative;
        display: inline-flex;
        flex-direction: column;
        align-items: stretch;
        min-width: 244px;
        max-width: min(440px, calc(100vw - 32px));
        padding: 4px 12px;
        border-radius: 999px;
        background: var(--w42-island-bg);
        border: 1px solid var(--w42-island-border);
        color: #f8fafc;
        font-family: var(--font-sans, -apple-system, BlinkMacSystemFont, 'SF Pro Text', 'Segoe UI', system-ui, sans-serif);
        font-size: 12px;
        line-height: 1.3;
        box-shadow: 0 8px 24px rgba(0, 0, 0, 0.42), inset 0 1px 0 rgba(255, 255, 255, 0.08);
        backdrop-filter: blur(var(--w42-glass-blur)) saturate(var(--w42-glass-saturate));
        -webkit-backdrop-filter: blur(var(--w42-glass-blur)) saturate(var(--w42-glass-saturate));
        cursor: pointer;
        user-select: none;
        z-index: 9500;
        transition: border-radius 220ms cubic-bezier(0.22, 1, 0.36, 1),
                    padding 220ms cubic-bezier(0.22, 1, 0.36, 1),
                    box-shadow 220ms ease,
                    background-color 220ms ease,
                    transform 160ms ease;
      }

      .w42-dynamic-island.w42-island-fixed {
        position: fixed;
        top: 6px;
        left: 50%;
        transform: translateX(-50%);
      }

      .w42-dynamic-island.w42-island-abs {
        position: absolute;
        top: 4px;
        left: 50%;
        transform: translateX(-50%);
      }

      .w42-dynamic-island:hover {
        border-color: rgba(255, 255, 255, 0.24);
        box-shadow: 0 10px 28px rgba(0, 0, 0, 0.5), inset 0 1px 0 rgba(255, 255, 255, 0.12);
      }

      .w42-dynamic-island:focus-visible {
        outline: 2px solid var(--w42-accent);
        outline-offset: 2px;
      }

      .w42-dynamic-island.is-expanded {
        border-radius: 20px;
        padding: 10px 14px 12px;
        min-width: 340px;
        background: rgba(10, 12, 18, 0.94);
        box-shadow: 0 18px 44px rgba(0, 0, 0, 0.62), inset 0 1px 0 rgba(255, 255, 255, 0.12);
      }

      .w42-island-row {
        display: flex;
        align-items: center;
        justify-content: space-between;
        gap: 10px;
        min-height: 20px;
      }

      .w42-island-brand {
        display: inline-flex;
        align-items: center;
        gap: 7px;
        font-weight: 600;
        letter-spacing: -0.01em;
        white-space: nowrap;
      }

      .w42-island-dot {
        width: 8px;
        height: 8px;
        border-radius: 50%;
        background: var(--w42-emerald);
        box-shadow: 0 0 0 0 rgba(16, 185, 129, 0.7);
        animation: w42PulseEmerald 2s ease-in-out infinite;
        flex-shrink: 0;
      }

      @keyframes w42PulseEmerald {
        0% {
          box-shadow: 0 0 0 0 rgba(16, 185, 129, 0.72);
          opacity: 1;
        }
        65% {
          box-shadow: 0 0 0 6px rgba(16, 185, 129, 0);
          opacity: 0.92;
        }
        100% {
          box-shadow: 0 0 0 0 rgba(16, 185, 129, 0);
          opacity: 1;
        }
      }

      .w42-island-telemetry {
        display: inline-flex;
        align-items: center;
        padding: 2px 7px;
        border-radius: 999px;
        background: rgba(16, 185, 129, 0.14);
        border: 1px solid rgba(16, 185, 129, 0.3);
        color: #a7f3d0;
        font-size: 11px;
        font-weight: 500;
        font-variant-numeric: tabular-nums;
        white-space: nowrap;
      }

      .w42-island-details {
        display: none;
        margin-top: 9px;
        padding-top: 9px;
        border-top: 1px solid rgba(255, 255, 255, 0.1);
        flex-direction: column;
        gap: 7px;
      }

      .w42-dynamic-island.is-expanded .w42-island-details {
        display: flex;
      }

      .w42-island-stack {
        font-size: 11px;
        font-weight: 500;
        color: #cbd5e1;
        letter-spacing: 0.01em;
      }

      .w42-island-micro {
        display: flex;
        align-items: center;
        justify-content: space-between;
        gap: 8px;
        padding: 6px 9px;
        border-radius: 12px;
        background: rgba(255, 255, 255, 0.06);
        font-size: 11px;
        color: #e2e8f0;
      }

      .w42-island-micro-left {
        display: inline-flex;
        align-items: center;
        gap: 7px;
        min-width: 0;
      }

      .w42-eq-bars {
        display: inline-flex;
        align-items: flex-end;
        gap: 2px;
        height: 11px;
      }

      .w42-eq-bars span {
        display: block;
        width: 2px;
        background: var(--w42-accent);
        border-radius: 1px;
        animation: w42EqBounce 1.1s ease-in-out infinite alternate;
      }

      .w42-eq-bars span:nth-child(1) { height: 5px; animation-delay: 0ms; }
      .w42-eq-bars span:nth-child(2) { height: 10px; animation-delay: 180ms; }
      .w42-eq-bars span:nth-child(3) { height: 7px; animation-delay: 360ms; }

      .w42-eq-bars.is-paused span {
        animation: none;
        height: 3px;
        opacity: 0.55;
      }

      @keyframes w42EqBounce {
        from { transform: scaleY(0.45); }
        to { transform: scaleY(1); }
      }

      .w42-island-play-btn {
        border: 1px solid rgba(255, 255, 255, 0.16);
        background: rgba(255, 255, 255, 0.08);
        color: #f8fafc;
        border-radius: 999px;
        padding: 2px 8px;
        font-size: 10px;
        font-weight: 600;
        cursor: pointer;
      }

      .w42-island-play-btn:hover {
        background: rgba(255, 255, 255, 0.16);
      }

      /* Control Center Trigger */
      .w42-cc-trigger {
        display: inline-flex;
        align-items: center;
        justify-content: center;
        gap: 5px;
        height: 24px;
        padding: 0 8px;
        border-radius: 8px;
        border: 1px solid rgba(255, 255, 255, 0.14);
        background: rgba(255, 255, 255, 0.08);
        color: #f1f5f9;
        font-family: var(--font-sans, -apple-system, BlinkMacSystemFont, 'SF Pro Text', 'Segoe UI', system-ui, sans-serif);
        font-size: 11px;
        font-weight: 600;
        cursor: pointer;
        transition: background-color 140ms ease, border-color 140ms ease;
        z-index: 9510;
      }

      .w42-cc-trigger.w42-cc-trigger-fixed {
        position: fixed;
        top: 6px;
        right: 12px;
      }

      .w42-cc-trigger:hover,
      .w42-cc-trigger[aria-expanded="true"] {
        background: rgba(56, 189, 248, 0.22);
        border-color: rgba(56, 189, 248, 0.5);
        color: #ffffff;
      }

      .w42-cc-trigger:focus-visible {
        outline: 2px solid var(--w42-accent);
        outline-offset: 2px;
      }

      /* Control Center Popover */
      .w42-control-center {
        position: fixed;
        top: 40px;
        right: 12px;
        width: min(332px, calc(100vw - 24px));
        padding: 14px;
        border-radius: 20px;
        background: var(--w42-cc-bg);
        border: 1px solid var(--w42-cc-border);
        color: #f8fafc;
        font-family: var(--font-sans, -apple-system, BlinkMacSystemFont, 'SF Pro Text', 'Segoe UI', system-ui, sans-serif);
        box-shadow: 0 22px 54px rgba(0, 0, 0, 0.58), inset 0 1px 0 rgba(255, 255, 255, 0.14);
        backdrop-filter: blur(var(--w42-glass-blur)) saturate(var(--w42-glass-saturate));
        -webkit-backdrop-filter: blur(var(--w42-glass-blur)) saturate(var(--w42-glass-saturate));
        z-index: 9600;
        opacity: 0;
        transform: translateY(-8px) scale(0.98);
        pointer-events: none;
        visibility: hidden;
        transition: opacity 180ms ease, transform 180ms cubic-bezier(0.22, 1, 0.36, 1), visibility 180ms ease;
      }

      .w42-control-center.is-open {
        opacity: 1;
        transform: translateY(0) scale(1);
        pointer-events: auto;
        visibility: visible;
      }

      .w42-cc-header {
        display: flex;
        align-items: center;
        justify-content: space-between;
        margin-bottom: 11px;
      }

      .w42-cc-title {
        font-size: 12px;
        font-weight: 700;
        letter-spacing: 0.01em;
        color: #f8fafc;
      }

      .w42-cc-shortcut {
        font-size: 10px;
        font-weight: 600;
        color: #94a3b8;
        padding: 2px 6px;
        border-radius: 6px;
        background: rgba(255, 255, 255, 0.08);
      }

      .w42-cc-grid {
        display: grid;
        grid-template-columns: repeat(2, minmax(0, 1fr));
        gap: 8px;
        margin-bottom: 11px;
      }

      .w42-cc-toggle {
        display: flex;
        align-items: center;
        gap: 9px;
        padding: 9px 10px;
        border-radius: 14px;
        border: 1px solid rgba(255, 255, 255, 0.1);
        background: rgba(255, 255, 255, 0.06);
        color: #e2e8f0;
        text-align: left;
        cursor: pointer;
        transition: background-color 150ms ease, border-color 150ms ease, transform 120ms ease;
      }

      .w42-cc-toggle:hover {
        background: rgba(255, 255, 255, 0.11);
      }

      .w42-cc-toggle:active {
        transform: scale(0.98);
      }

      .w42-cc-toggle.is-active {
        background: rgba(56, 189, 248, 0.18);
        border-color: rgba(56, 189, 248, 0.46);
        color: #ffffff;
      }

      .w42-cc-toggle-icon {
        display: inline-flex;
        align-items: center;
        justify-content: center;
        width: 28px;
        height: 28px;
        border-radius: 50%;
        background: rgba(255, 255, 255, 0.12);
        color: #cbd5e1;
        flex-shrink: 0;
        transition: background-color 150ms ease, color 150ms ease;
      }

      .w42-cc-toggle.is-active .w42-cc-toggle-icon {
        background: #0ea5e9;
        color: #ffffff;
      }

      .w42-cc-toggle-meta {
        display: flex;
        flex-direction: column;
        min-width: 0;
      }

      .w42-cc-toggle-name {
        font-size: 11px;
        font-weight: 600;
        line-height: 1.2;
        white-space: nowrap;
        overflow: hidden;
        text-overflow: ellipsis;
      }

      .w42-cc-toggle-state {
        font-size: 10px;
        color: #94a3b8;
        margin-top: 2px;
      }

      .w42-cc-toggle.is-active .w42-cc-toggle-state {
        color: #bae6fd;
      }

      .w42-cc-card {
        padding: 10px 11px;
        border-radius: 14px;
        background: rgba(255, 255, 255, 0.06);
        border: 1px solid rgba(255, 255, 255, 0.1);
        margin-bottom: 9px;
      }

      .w42-cc-card:last-child {
        margin-bottom: 0;
      }

      .w42-cc-section-head {
        display: flex;
        align-items: center;
        justify-content: space-between;
        font-size: 11px;
        font-weight: 600;
        color: #cbd5e1;
        margin-bottom: 8px;
      }

      .w42-cc-blur-pill {
        font-size: 10px;
        font-variant-numeric: tabular-nums;
        color: #7dd3fc;
        background: rgba(56, 189, 248, 0.14);
        padding: 1px 6px;
        border-radius: 999px;
      }

      .w42-perf-group {
        display: grid;
        grid-template-columns: repeat(3, minmax(0, 1fr));
        gap: 5px;
      }

      .w42-perf-btn {
        border: 1px solid rgba(255, 255, 255, 0.1);
        background: rgba(255, 255, 255, 0.05);
        color: #cbd5e1;
        border-radius: 10px;
        padding: 6px 4px;
        font-size: 10.5px;
        font-weight: 600;
        cursor: pointer;
        transition: background-color 140ms ease, border-color 140ms ease, color 140ms ease;
        white-space: nowrap;
        overflow: hidden;
        text-overflow: ellipsis;
      }

      .w42-perf-btn:hover {
        background: rgba(255, 255, 255, 0.12);
      }

      .w42-perf-btn.is-selected {
        background: #0ea5e9;
        border-color: #38bdf8;
        color: #ffffff;
      }

      .w42-slider-row {
        display: flex;
        flex-direction: column;
        gap: 5px;
        margin-bottom: 10px;
      }

      .w42-slider-row:last-child {
        margin-bottom: 0;
      }

      .w42-slider-head {
        display: flex;
        align-items: center;
        justify-content: space-between;
        font-size: 11px;
        font-weight: 600;
        color: #e2e8f0;
      }

      .w42-slider-label {
        display: inline-flex;
        align-items: center;
        gap: 6px;
      }

      .w42-slider-val {
        font-size: 11px;
        font-variant-numeric: tabular-nums;
        color: #94a3b8;
      }

      .w42-slider-input {
        width: 100%;
        height: 6px;
        margin: 2px 0;
        accent-color: #38bdf8;
        cursor: pointer;
      }
    `;

    (document.head || document.documentElement).appendChild(style);
  }

  function findIslandHost() {
    const topbarCenter =
      document.getElementById('topbar-center') ||
      document.querySelector('.topbar-center, .kira-topbar-center');
    if (topbarCenter) {
      return { host: topbarCenter, mode: 'inline' };
    }

    const topbar =
      document.getElementById('topbar') ||
      document.querySelector('.topbar, .kira-topbar');
    if (topbar) {
      try {
        if (window.getComputedStyle(topbar).position === 'static') {
          topbar.style.position = 'relative';
        }
      } catch {
        // Ignore computed style errors in non-standard environments.
      }
      return { host: topbar, mode: 'abs' };
    }

    return { host: document.body, mode: 'fixed' };
  }

  function findControlTriggerHost() {
    const topbarRight =
      document.getElementById('topbar-right') ||
      document.querySelector('.topbar-right, .kira-topbar-right');
    if (topbarRight) {
      return { host: topbarRight, fixed: false };
    }

    const topbar =
      document.getElementById('topbar') ||
      document.querySelector('.topbar, .kira-topbar');
    if (topbar) {
      return { host: topbar, fixed: false };
    }

    return { host: document.body, fixed: true };
  }

  function mountDynamicIsland() {
    const { host, mode } = findIslandHost();
    if (!host) return null;

    // Hide legacy placeholder island visually while keeping its DOM nodes intact for any legacy updaters.
    const legacyIsland = document.getElementById('dynamic-island');
    if (legacyIsland && legacyIsland.id !== ISLAND_ID) {
      legacyIsland.style.display = 'none';
    }

    const island = document.createElement('div');
    island.id = ISLAND_ID;
    island.className =
      'w42-dynamic-island' +
      (mode === 'fixed' ? ' w42-island-fixed' : mode === 'abs' ? ' w42-island-abs' : '');
    island.setAttribute('role', 'button');
    island.setAttribute('tabindex', '0');
    island.setAttribute('aria-expanded', 'false');
    island.setAttribute('aria-label', 'KiraOS Aluminium Dynamic Island');

    island.innerHTML = `
      <div class="w42-island-row">
        <span class="w42-island-brand">
          <span class="w42-island-dot" aria-hidden="true"></span>
          <span>KiraOS Aluminium</span>
        </span>
        <span class="w42-island-telemetry" id="w42-island-telemetry">60 FPS · 4.1ms</span>
      </div>
      <div class="w42-island-details" id="w42-island-details">
        <div class="w42-island-stack">N172 AluminiumShell · N155 FolioPin · N157 SignpostRing</div>
        <div class="w42-island-micro">
          <span class="w42-island-micro-left">
            <span class="w42-eq-bars" id="w42-eq-bars" aria-hidden="true"><span></span><span></span><span></span></span>
            <span id="w42-micro-status">Now Playing · System Ready</span>
          </span>
          <button type="button" class="w42-island-play-btn" id="w42-island-play-btn" aria-pressed="true">Pause</button>
        </div>
      </div>
    `;

    host.appendChild(island);

    let expanded = false;
    let playing = true;

    function setExpanded(next) {
      expanded = Boolean(next);
      island.classList.toggle('is-expanded', expanded);
      island.setAttribute('aria-expanded', String(expanded));
      document.dispatchEvent(
        new CustomEvent('w42:island-toggle', { detail: { expanded } })
      );
    }

    island.addEventListener('click', (event) => {
      if (event.target && event.target.closest('#w42-island-play-btn')) return;
      setExpanded(!expanded);
    });

    island.addEventListener('keydown', (event) => {
      if (event.key === 'Enter' || event.key === ' ') {
        if (event.target && event.target.closest('#w42-island-play-btn')) return;
        event.preventDefault();
        setExpanded(!expanded);
      } else if (event.key === 'Escape' && expanded) {
        event.preventDefault();
        setExpanded(false);
      }
    });

    const playBtn = island.querySelector('#w42-island-play-btn');
    const eqBars = island.querySelector('#w42-eq-bars');
    const microStatus = island.querySelector('#w42-micro-status');

    if (playBtn) {
      playBtn.addEventListener('click', (event) => {
        event.stopPropagation();
        playing = !playing;
        playBtn.textContent = playing ? 'Pause' : 'Play';
        playBtn.setAttribute('aria-pressed', String(playing));
        if (eqBars) eqBars.classList.toggle('is-paused', !playing);
        if (microStatus) {
          microStatus.textContent = playing
            ? 'Now Playing · System Ready'
            : 'Paused · System Ready';
        }
      });
    }

    // Lightweight live FPS & signpost latency sampler (updates every ~1s).
    const telemetryEl = island.querySelector('#w42-island-telemetry');
    if (telemetryEl && typeof window.requestAnimationFrame === 'function') {
      let frames = 0;
      let lastTick = performance.now();
      let lastFrameTime = lastTick;
      let smoothMs = 4.1;

      function sampleFrame(now) {
        if (!document.body.contains(island)) return;
        frames += 1;
        const delta = now - lastFrameTime;
        lastFrameTime = now;

        if (delta > 0 && delta < 250) {
          // Estimate compositor signpost budget share (~25% of frame interval, bounded cleanly).
          const estSignpost = Math.max(1.2, Math.min(16.6, delta * 0.25));
          smoothMs = smoothMs * 0.85 + estSignpost * 0.15;
        }

        const elapsed = now - lastTick;
        if (elapsed >= 1000) {
          const fps = Math.max(1, Math.min(240, Math.round((frames * 1000) / elapsed)));
          telemetryEl.textContent = `${fps} FPS · ${smoothMs.toFixed(1)}ms`;
          frames = 0;
          lastTick = now;
        }

        window.requestAnimationFrame(sampleFrame);
      }

      window.requestAnimationFrame(sampleFrame);
    }

    return {
      element: island,
      setExpanded,
      isExpanded: () => expanded,
    };
  }

  function mountControlCenter() {
    const { host, fixed } = findControlTriggerHost();
    if (!host) return null;

    const trigger = document.createElement('button');
    trigger.id = CC_TRIGGER_ID;
    trigger.type = 'button';
    trigger.className = 'w42-cc-trigger' + (fixed ? ' w42-cc-trigger-fixed' : '');
    trigger.setAttribute('aria-label', 'Toggle Control Center (Alt+C)');
    trigger.setAttribute('aria-haspopup', 'dialog');
    trigger.setAttribute('aria-expanded', 'false');
    trigger.setAttribute('aria-controls', CC_PANEL_ID);
    trigger.title = 'Control Center (Alt+C)';
    trigger.innerHTML = `${getIconSvg('cc')}<span>Control</span>`;
    host.appendChild(trigger);

    const panel = document.createElement('aside');
    panel.id = CC_PANEL_ID;
    panel.className = 'w42-control-center';
    panel.setAttribute('role', 'dialog');
    panel.setAttribute('aria-label', 'KiraOS Aluminium Control Center');
    panel.setAttribute('aria-hidden', 'true');

    const toggleButtonsHtml = CONNECTIVITY_ITEMS.map(
      (item) => `
        <button
          type="button"
          class="w42-cc-toggle${item.active ? ' is-active' : ''}"
          data-w42-toggle="${item.id}"
          aria-pressed="${item.active ? 'true' : 'false'}"
        >
          <span class="w42-cc-toggle-icon">${getIconSvg(item.icon)}</span>
          <span class="w42-cc-toggle-meta">
            <span class="w42-cc-toggle-name">${item.label}</span>
            <span class="w42-cc-toggle-state">${item.active ? item.onText : item.offText}</span>
          </span>
        </button>
      `
    ).join('');

    const perfButtonsHtml = PERF_MODES.map((mode) => {
      const selected = mode.id === 'balanced-4g';
      return `
        <button
          type="button"
          class="w42-perf-btn${selected ? ' is-selected' : ''}"
          role="radio"
          aria-checked="${selected ? 'true' : 'false'}"
          data-w42-perf="${mode.id}"
          data-w42-blur="${mode.blur}"
          data-w42-saturate="${mode.saturate}"
        >${mode.label}</button>
      `;
    }).join('');

    panel.innerHTML = `
      <div class="w42-cc-header">
        <span class="w42-cc-title">Control Center</span>
        <span class="w42-cc-shortcut">Alt+C</span>
      </div>

      <div class="w42-cc-grid" role="group" aria-label="Connectivity Controls">
        ${toggleButtonsHtml}
      </div>

      <div class="w42-cc-card">
        <div class="w42-cc-section-head">
          <span>Aluminium-OS Performance</span>
          <span class="w42-cc-blur-pill" id="w42-blur-readout">Blur 20px</span>
        </div>
        <div class="w42-perf-group" role="radiogroup" aria-label="Aluminium-OS Performance Mode">
          ${perfButtonsHtml}
        </div>
      </div>

      <div class="w42-cc-card">
        <div class="w42-slider-row">
          <div class="w42-slider-head">
            <label class="w42-slider-label" for="w42-brightness-slider">
              ${getIconSvg('brightness')}
              <span>Display Brightness</span>
            </label>
            <span class="w42-slider-val" id="w42-brightness-val">85%</span>
          </div>
          <input
            id="w42-brightness-slider"
            class="w42-slider-input"
            type="range"
            min="0"
            max="100"
            value="85"
            aria-label="Display Brightness"
          />
        </div>

        <div class="w42-slider-row">
          <div class="w42-slider-head">
            <label class="w42-slider-label" for="w42-volume-slider">
              ${getIconSvg('volume')}
              <span>Audio Volume</span>
            </label>
            <span class="w42-slider-val" id="w42-volume-val">72%</span>
          </div>
          <input
            id="w42-volume-slider"
            class="w42-slider-input"
            type="range"
            min="0"
            max="100"
            value="72"
            aria-label="Audio Volume"
          />
        </div>
      </div>
    `;

    document.body.appendChild(panel);

    let isOpen = false;
    const state = {
      connectivity: Object.fromEntries(CONNECTIVITY_ITEMS.map((i) => [i.id, i.active])),
      performanceMode: 'balanced-4g',
      glassBlur: '20px',
      brightness: 85,
      volume: 72,
    };

    function setOpen(next) {
      isOpen = Boolean(next);
      panel.classList.toggle('is-open', isOpen);
      panel.setAttribute('aria-hidden', String(!isOpen));
      trigger.setAttribute('aria-expanded', String(isOpen));
      document.dispatchEvent(
        new CustomEvent('w42:control-center-toggle', { detail: { open: isOpen } })
      );
    }

    function applyPerfMode(modeId) {
      const mode = PERF_MODES.find((m) => m.id === modeId) || PERF_MODES[1];
      state.performanceMode = mode.id;
      state.glassBlur = mode.blur;

      document.documentElement.style.setProperty('--w42-glass-blur', mode.blur);
      document.documentElement.style.setProperty('--w42-glass-saturate', mode.saturate);
      document.documentElement.setAttribute('data-w42-perf', mode.id);

      const blurReadout = panel.querySelector('#w42-blur-readout');
      if (blurReadout) blurReadout.textContent = `Blur ${mode.blur}`;

      panel.querySelectorAll('.w42-perf-btn').forEach((btn) => {
        const selected = btn.getAttribute('data-w42-perf') === mode.id;
        btn.classList.toggle('is-selected', selected);
        btn.setAttribute('aria-checked', String(selected));
      });

      document.dispatchEvent(
        new CustomEvent('w42:perf-mode-change', {
          detail: { mode: mode.id, label: mode.label, blur: mode.blur },
        })
      );
    }

    trigger.addEventListener('click', (event) => {
      event.stopPropagation();
      setOpen(!isOpen);
    });

    // Connectivity toggles
    panel.querySelectorAll('.w42-cc-toggle').forEach((btn) => {
      btn.addEventListener('click', () => {
        const id = btn.getAttribute('data-w42-toggle');
        const spec = CONNECTIVITY_ITEMS.find((item) => item.id === id);
        if (!spec) return;

        const nextActive = !state.connectivity[id];
        state.connectivity[id] = nextActive;
        btn.classList.toggle('is-active', nextActive);
        btn.setAttribute('aria-pressed', String(nextActive));

        const stateEl = btn.querySelector('.w42-cc-toggle-state');
        if (stateEl) stateEl.textContent = nextActive ? spec.onText : spec.offText;

        document.dispatchEvent(
          new CustomEvent('w42:control-center-change', {
            detail: { control: id, value: nextActive, state: { ...state } },
          })
        );
      });
    });

    // Performance mode selector
    panel.querySelectorAll('.w42-perf-btn').forEach((btn) => {
      btn.addEventListener('click', () => {
        const modeId = btn.getAttribute('data-w42-perf');
        if (modeId) applyPerfMode(modeId);
      });
    });

    // Sliders
    const brightnessSlider = panel.querySelector('#w42-brightness-slider');
    const brightnessVal = panel.querySelector('#w42-brightness-val');
    if (brightnessSlider) {
      brightnessSlider.addEventListener('input', () => {
        const val = Number(brightnessSlider.value);
        state.brightness = val;
        if (brightnessVal) brightnessVal.textContent = `${val}%`;
        document.documentElement.style.setProperty('--w42-display-brightness', `${val}%`);
        document.dispatchEvent(
          new CustomEvent('w42:control-center-change', {
            detail: { control: 'brightness', value: val, state: { ...state } },
          })
        );
      });
    }

    const volumeSlider = panel.querySelector('#w42-volume-slider');
    const volumeVal = panel.querySelector('#w42-volume-val');
    if (volumeSlider) {
      volumeSlider.addEventListener('input', () => {
        const val = Number(volumeSlider.value);
        state.volume = val;
        if (volumeVal) volumeVal.textContent = `${val}%`;
        document.documentElement.style.setProperty('--w42-audio-volume', `${val}%`);
        document.dispatchEvent(
          new CustomEvent('w42:control-center-change', {
            detail: { control: 'volume', value: val, state: { ...state } },
          })
        );
      });
    }

    // Apply initial performance mode CSS variable explicitly
    applyPerfMode('balanced-4g');

    return {
      trigger,
      panel,
      setOpen,
      isOpen: () => isOpen,
      setPerformanceMode: applyPerfMode,
      getState: () => ({ ...state, connectivity: { ...state.connectivity } }),
    };
  }

  function init() {
    if (typeof document === 'undefined' || !document.body) return;
    if (document.getElementById(ISLAND_ID)) return;

    injectStyles();
    const islandApi = mountDynamicIsland();
    const ccApi = mountControlCenter();

    // Global keyboard shortcut (Alt+C) & Escape dismissal
    document.addEventListener('keydown', (event) => {
      if (event.altKey && !event.ctrlKey && !event.metaKey) {
        const key = (event.key || '').toLowerCase();
        if (key === 'c' || event.code === 'KeyC') {
          event.preventDefault();
          if (ccApi) ccApi.setOpen(!ccApi.isOpen());
          return;
        }
      }

      if (event.key === 'Escape') {
        if (ccApi && ccApi.isOpen()) ccApi.setOpen(false);
        if (islandApi && islandApi.isExpanded()) islandApi.setExpanded(false);
      }
    });

    // Outside click dismissal
    document.addEventListener('click', (event) => {
      const target = event.target;
      if (!target) return;

      if (
        ccApi &&
        ccApi.isOpen() &&
        !ccApi.panel.contains(target) &&
        !ccApi.trigger.contains(target)
      ) {
        ccApi.setOpen(false);
      }

      if (islandApi && islandApi.isExpanded() && !islandApi.element.contains(target)) {
        islandApi.setExpanded(false);
      }
    });

    if (typeof window !== 'undefined') {
      window.KiraW42IslandControl = {
        island: islandApi,
        controlCenter: ccApi,
      };
    }
  }

  if (typeof document !== 'undefined') {
    if (document.readyState === 'loading') {
      document.addEventListener('DOMContentLoaded', init, { once: true });
    } else {
      init();
    }
  }
})();
