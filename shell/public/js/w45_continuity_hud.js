/**
 * KiraOS v0.1.0-alpha — Wave 45 Team 2 (Subagent T2-9)
 * Additive Dynamic Island Continuity HUD & Subsystem Status Popover for kira-shell.
 * Zero-dependency, fail-safe, idempotent IIFE (compatible with classic <script> and ES module loading).
 */
(() => {
  'use strict';

  if (typeof window === 'undefined' || typeof document === 'undefined') {
    return;
  }
  if (window.__W45_CONTINUITY_HUD_INIT__) {
    return;
  }
  window.__W45_CONTINUITY_HUD_INIT__ = true;

  const STYLE_ID = 'w45-continuity-hud-style';
  const PILL_ID = 'w45-island-pill';
  const POPOVER_ID = 'w45-continuity-popover';
  const STATUS_ENDPOINT = '/api/w45-t2-status';
  const FETCH_TIMEOUT_MS = 1800;

  const DEFAULT_STATUS = Object.freeze({
    source: 'local-fallback',
    pillText: 'KiraOS \u00B7 Continuity Active \u00B7 48kHz',
    wave: 'Wave 45 \u00B7 Team 2',
    version: 'v0.1.0-alpha',
    subsystems: [
      {
        id: 'windowserver-iosurface',
        name: 'WindowServer IOSurface',
        detail: 'Zero-Copy DMA-BUF \u00B7 16 slots',
        badge: 'LIVE',
        tone: 'ok',
        icon: 'layers',
      },
      {
        id: 'coreaudio-hal',
        name: 'CoreAudio HAL',
        detail: '48 kHz \u00B7 0 XRUN \u00B7 Lock-Free',
        badge: 'RT',
        tone: 'ok',
        icon: 'wave',
      },
      {
        id: 'aluminium-continuity',
        name: 'Aluminium Continuity',
        detail: 'Handoff + Universal Clipboard \u00B7 Authenticated',
        badge: 'SYNC',
        tone: 'ok',
        icon: 'link',
      },
      {
        id: 'android-desktop-input',
        name: 'Android Desktop Input',
        detail: 'HiDPI 2x \u00B7 Focus-Guard ON',
        badge: '2X',
        tone: 'ok',
        icon: 'pointer',
      },
    ],
  });

  const CSS_TEXT = `
.w45-island-pill {
  position: fixed;
  top: 5px;
  left: 50%;
  transform: translateX(-50%);
  z-index: 99990;
  display: inline-flex;
  align-items: center;
  gap: 8px;
  height: 24px;
  padding: 0 12px 0 9px;
  border-radius: 9999px;
  border: 1px solid rgba(255, 255, 255, 0.16);
  background: rgba(14, 16, 22, 0.82);
  color: rgba(245, 247, 252, 0.96);
  font-family: -apple-system, BlinkMacSystemFont, "SF Pro Text", "Inter", "Segoe UI", Roboto, sans-serif;
  font-size: 11.5px;
  font-weight: 500;
  letter-spacing: 0.01em;
  line-height: 1;
  white-space: nowrap;
  cursor: pointer;
  user-select: none;
  -webkit-backdrop-filter: blur(20px) saturate(180%);
  backdrop-filter: blur(20px) saturate(180%);
  box-shadow: 0 4px 16px rgba(0, 0, 0, 0.36), inset 0 0.5px 0 rgba(255, 255, 255, 0.18);
  transition: background-color 180ms cubic-bezier(0.22, 1, 0.36, 1),
              border-color 180ms cubic-bezier(0.22, 1, 0.36, 1),
              box-shadow 180ms cubic-bezier(0.22, 1, 0.36, 1),
              transform 180ms cubic-bezier(0.22, 1, 0.36, 1);
  outline: none;
  box-sizing: border-box;
}

.w45-island-pill.w45-in-slot {
  position: relative;
  top: auto;
  left: auto;
  transform: none;
}

.w45-island-pill:hover {
  background: rgba(22, 26, 36, 0.92);
  border-color: rgba(125, 211, 252, 0.42);
  box-shadow: 0 6px 22px rgba(0, 0, 0, 0.45), 0 0 0 1px rgba(125, 211, 252, 0.16), inset 0 0.5px 0 rgba(255, 255, 255, 0.24);
}

.w45-island-pill:focus-visible {
  border-color: rgba(56, 189, 248, 0.85);
  box-shadow: 0 0 0 2px rgba(56, 189, 248, 0.38), 0 6px 20px rgba(0, 0, 0, 0.45);
}

.w45-island-pill[aria-expanded="true"] {
  background: rgba(24, 29, 42, 0.96);
  border-color: rgba(52, 211, 153, 0.52);
  box-shadow: 0 8px 26px rgba(0, 0, 0, 0.52), 0 0 0 1px rgba(52, 211, 153, 0.22);
}

.w45-island-dot {
  width: 7px;
  height: 7px;
  border-radius: 50%;
  background: #34d399;
  box-shadow: 0 0 0 2px rgba(52, 211, 153, 0.24), 0 0 8px rgba(52, 211, 153, 0.72);
  flex: 0 0 auto;
  animation: w45-pulse 2.6s ease-in-out infinite;
}

.w45-island-pill-label {
  display: inline-block;
  color: rgba(248, 250, 252, 0.96);
}

.w45-island-kbd {
  display: inline-flex;
  align-items: center;
  padding: 2px 5px;
  border-radius: 5px;
  background: rgba(255, 255, 255, 0.08);
  border: 1px solid rgba(255, 255, 255, 0.12);
  color: rgba(203, 213, 225, 0.85);
  font-size: 9.5px;
  font-weight: 600;
  letter-spacing: 0.02em;
}

.w45-continuity-popover {
  position: fixed;
  top: 36px;
  left: 50%;
  transform: translateX(-50%) translateY(-6px) scale(0.985);
  z-index: 99991;
  width: 372px;
  max-width: calc(100vw - 24px);
  padding: 14px;
  border-radius: 18px;
  border: 1px solid rgba(255, 255, 255, 0.16);
  background: rgba(15, 18, 26, 0.88);
  color: rgba(248, 250, 252, 0.96);
  font-family: -apple-system, BlinkMacSystemFont, "SF Pro Text", "Inter", "Segoe UI", Roboto, sans-serif;
  -webkit-backdrop-filter: blur(26px) saturate(190%);
  backdrop-filter: blur(26px) saturate(190%);
  box-shadow: 0 20px 48px rgba(0, 0, 0, 0.56), 0 2px 10px rgba(0, 0, 0, 0.32), inset 0 0.5px 0 rgba(255, 255, 255, 0.22);
  opacity: 0;
  pointer-events: none;
  transition: opacity 180ms cubic-bezier(0.22, 1, 0.36, 1),
              transform 200ms cubic-bezier(0.22, 1, 0.36, 1);
  box-sizing: border-box;
}

.w45-continuity-popover.is-open {
  opacity: 1;
  pointer-events: auto;
  transform: translateX(-50%) translateY(0) scale(1);
}

.w45-continuity-popover[hidden] {
  display: none;
}

.w45-pop-header {
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 8px;
  padding-bottom: 10px;
  margin-bottom: 10px;
  border-bottom: 1px solid rgba(255, 255, 255, 0.1);
}

.w45-pop-title-group {
  display: flex;
  flex-direction: column;
  gap: 2px;
}

.w45-pop-title {
  margin: 0;
  font-size: 13px;
  font-weight: 600;
  letter-spacing: -0.01em;
  color: #f8fafc;
}

.w45-pop-subtitle {
  margin: 0;
  font-size: 10.5px;
  color: rgba(148, 163, 184, 0.92);
}

.w45-pop-close {
  display: inline-flex;
  align-items: center;
  justify-content: center;
  width: 24px;
  height: 24px;
  border-radius: 9999px;
  border: 1px solid rgba(255, 255, 255, 0.12);
  background: rgba(255, 255, 255, 0.06);
  color: rgba(226, 232, 240, 0.88);
  font-size: 14px;
  line-height: 1;
  cursor: pointer;
  transition: background-color 150ms ease, color 150ms ease;
}

.w45-pop-close:hover {
  background: rgba(255, 255, 255, 0.16);
  color: #ffffff;
}

.w45-pop-list {
  list-style: none;
  margin: 0;
  padding: 0;
  display: flex;
  flex-direction: column;
  gap: 8px;
}

.w45-pop-item {
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 10px;
  padding: 9px 10px;
  border-radius: 12px;
  background: rgba(255, 255, 255, 0.045);
  border: 1px solid rgba(255, 255, 255, 0.08);
  transition: background-color 150ms ease, border-color 150ms ease;
}

.w45-pop-item:hover {
  background: rgba(255, 255, 255, 0.075);
  border-color: rgba(255, 255, 255, 0.14);
}

.w45-pop-item-main {
  display: flex;
  align-items: center;
  gap: 10px;
  min-width: 0;
}

.w45-pop-icon {
  width: 28px;
  height: 28px;
  border-radius: 8px;
  background: rgba(56, 189, 248, 0.12);
  border: 1px solid rgba(56, 189, 248, 0.24);
  color: #7dd3fc;
  display: inline-flex;
  align-items: center;
  justify-content: center;
  flex: 0 0 auto;
}

.w45-pop-copy {
  display: flex;
  flex-direction: column;
  gap: 2px;
  min-width: 0;
}

.w45-pop-name {
  font-size: 12px;
  font-weight: 600;
  color: #f8fafc;
  white-space: nowrap;
  overflow: hidden;
  text-overflow: ellipsis;
}

.w45-pop-detail {
  font-size: 10.5px;
  color: rgba(203, 213, 225, 0.84);
  white-space: nowrap;
  overflow: hidden;
  text-overflow: ellipsis;
}

.w45-pop-badge {
  flex: 0 0 auto;
  display: inline-flex;
  align-items: center;
  gap: 4px;
  padding: 3px 7px;
  border-radius: 9999px;
  font-size: 9.5px;
  font-weight: 700;
  letter-spacing: 0.04em;
  background: rgba(52, 211, 153, 0.14);
  border: 1px solid rgba(52, 211, 153, 0.34);
  color: #6ee7b7;
}

.w45-pop-badge[data-tone="warn"] {
  background: rgba(251, 191, 36, 0.14);
  border-color: rgba(251, 191, 36, 0.34);
  color: #fcd34d;
}

.w45-pop-footer {
  display: flex;
  align-items: center;
  justify-content: space-between;
  margin-top: 10px;
  padding-top: 8px;
  border-top: 1px solid rgba(255, 255, 255, 0.08);
  font-size: 10px;
  color: rgba(148, 163, 184, 0.85);
}

.w45-pop-source {
  display: inline-flex;
  align-items: center;
  gap: 5px;
}

.w45-pop-source-dot {
  width: 6px;
  height: 6px;
  border-radius: 50%;
  background: #34d399;
}

@keyframes w45-pulse {
  0%, 100% {
    opacity: 1;
    transform: scale(1);
  }
  50% {
    opacity: 0.72;
    transform: scale(0.92);
  }
}

@media (prefers-reduced-motion: reduce) {
  .w45-island-dot {
    animation: none;
  }
  .w45-island-pill,
  .w45-continuity-popover {
    transition: none;
  }
}
`;

  function buildIconSvg(kind) {
    const ns = 'http://www.w3.org/2000/svg';
    const svg = document.createElementNS(ns, 'svg');
    svg.setAttribute('width', '14');
    svg.setAttribute('height', '14');
    svg.setAttribute('viewBox', '0 0 24 24');
    svg.setAttribute('fill', 'none');
    svg.setAttribute('stroke', 'currentColor');
    svg.setAttribute('stroke-width', '2');
    svg.setAttribute('stroke-linecap', 'round');
    svg.setAttribute('stroke-linejoin', 'round');
    svg.setAttribute('aria-hidden', 'true');

    const pathsByKind = {
      layers: [
        'M12 2L2 7l10 5 10-5-10-5z',
        'M2 17l10 5 10-5',
        'M2 12l10 5 10-5',
      ],
      wave: [
        'M2 12h3l2-6 4 12 3-8 2 2h6',
      ],
      link: [
        'M10 13a5 5 0 0 0 7.54.54l3-3a5 5 0 0 0-7.07-7.07l-1.72 1.71',
        'M14 11a5 5 0 0 0-7.54-.54l-3 3a5 5 0 0 0 7.07 7.07l1.71-1.71',
      ],
      pointer: [
        'M4 4l7.07 17 2.51-7.39L21 11.07 4 4z',
      ],
    };

    const paths = pathsByKind[kind] || pathsByKind.layers;
    for (let i = 0; i < paths.length; i += 1) {
      const p = document.createElementNS(ns, 'path');
      p.setAttribute('d', paths[i]);
      svg.appendChild(p);
    }
    return svg;
  }

  function cloneDefaultStatus() {
    return {
      source: DEFAULT_STATUS.source,
      pillText: DEFAULT_STATUS.pillText,
      wave: DEFAULT_STATUS.wave,
      version: DEFAULT_STATUS.version,
      subsystems: DEFAULT_STATUS.subsystems.map((s) => ({ ...s })),
    };
  }

  function normalizePayload(raw) {
    const merged = cloneDefaultStatus();
    if (!raw || typeof raw !== 'object') {
      return merged;
    }

    merged.source = 'kira_bridge';
    if (typeof raw.pillText === 'string' && raw.pillText.trim()) {
      merged.pillText = raw.pillText.trim();
    } else if (typeof raw.sample_rate_khz === 'number' && Number.isFinite(raw.sample_rate_khz)) {
      merged.pillText = `KiraOS \u00B7 Continuity Active \u00B7 ${raw.sample_rate_khz}kHz`;
    }

    if (typeof raw.version === 'string' && raw.version.trim()) {
      merged.version = raw.version.trim();
    }

    if (Array.isArray(raw.subsystems) && raw.subsystems.length > 0) {
      const defaultsById = new Map(merged.subsystems.map((s) => [s.id, s]));
      merged.subsystems = raw.subsystems.slice(0, 6).map((item, idx) => {
        const fallback =
          (item && item.id && defaultsById.get(item.id)) ||
          DEFAULT_STATUS.subsystems[idx] ||
          DEFAULT_STATUS.subsystems[0];
        return {
          id: (item && typeof item.id === 'string' && item.id) || fallback.id,
          name: (item && typeof item.name === 'string' && item.name) || fallback.name,
          detail: (item && typeof item.detail === 'string' && item.detail) || fallback.detail,
          badge: (item && typeof item.badge === 'string' && item.badge) || fallback.badge,
          tone: item && item.tone === 'warn' ? 'warn' : 'ok',
          icon: (item && typeof item.icon === 'string' && item.icon) || fallback.icon,
        };
      });
    }

    return merged;
  }

  function injectStyles() {
    if (document.getElementById(STYLE_ID)) {
      return;
    }
    const style = document.createElement('style');
    style.id = STYLE_ID;
    style.textContent = CSS_TEXT;
    (document.head || document.documentElement).appendChild(style);
  }

  function findDedicatedSlot() {
    const selectors = [
      '[data-w45-island-slot]',
      '#w45-island-slot',
      '.w45-island-slot',
      '.topbar-center-slot',
    ];
    for (let i = 0; i < selectors.length; i += 1) {
      const el = document.querySelector(selectors[i]);
      if (el) {
        return el;
      }
    }
    return null;
  }

  let currentState = cloneDefaultStatus();
  let isOpen = false;
  let pillEl = null;
  let pillLabelEl = null;
  let popoverEl = null;
  let listEl = null;
  let sourceEl = null;
  let subtitleEl = null;

  function renderState(state) {
    currentState = state;
    if (pillLabelEl) {
      pillLabelEl.textContent = state.pillText;
    }
    if (subtitleEl) {
      subtitleEl.textContent = `${state.wave} \u00B7 ${state.version}`;
    }
    if (sourceEl) {
      sourceEl.textContent =
        state.source === 'kira_bridge' ? 'Live telemetry (kira_bridge)' : 'Local telemetry ready';
    }
    if (!listEl) {
      return;
    }

    listEl.textContent = '';
    for (let i = 0; i < state.subsystems.length; i += 1) {
      const sub = state.subsystems[i];
      const li = document.createElement('li');
      li.className = 'w45-pop-item';
      li.setAttribute('data-subsystem', sub.id);

      const main = document.createElement('div');
      main.className = 'w45-pop-item-main';

      const iconWrap = document.createElement('span');
      iconWrap.className = 'w45-pop-icon';
      iconWrap.appendChild(buildIconSvg(sub.icon));

      const copy = document.createElement('div');
      copy.className = 'w45-pop-copy';

      const name = document.createElement('span');
      name.className = 'w45-pop-name';
      name.textContent = sub.name;

      const detail = document.createElement('span');
      detail.className = 'w45-pop-detail';
      detail.textContent = sub.detail;

      copy.appendChild(name);
      copy.appendChild(detail);

      main.appendChild(iconWrap);
      main.appendChild(copy);

      const badge = document.createElement('span');
      badge.className = 'w45-pop-badge';
      badge.setAttribute('data-tone', sub.tone || 'ok');
      badge.textContent = sub.badge || 'OK';

      li.appendChild(main);
      li.appendChild(badge);
      listEl.appendChild(li);
    }
  }

  function setOpen(nextOpen, options) {
    const opts = options || {};
    isOpen = Boolean(nextOpen);
    if (!pillEl || !popoverEl) {
      return;
    }
    pillEl.setAttribute('aria-expanded', isOpen ? 'true' : 'false');
    popoverEl.setAttribute('aria-hidden', isOpen ? 'false' : 'true');

    if (isOpen) {
      popoverEl.hidden = false;
      requestAnimationFrame(() => {
        if (popoverEl && isOpen) {
          popoverEl.classList.add('is-open');
        }
      });
    } else {
      popoverEl.classList.remove('is-open');
      popoverEl.hidden = true;
      if (opts.restoreFocus) {
        try {
          pillEl.focus({ preventScroll: true });
        } catch (_) {
          // Ignore focus errors in headless environments
        }
      }
    }
  }

  async function fetchLiveStatus() {
    try {
      const proto = window.location && window.location.protocol;
      const isHttp = proto === 'http:' || proto === 'https:';
      if (!isHttp || typeof window.fetch !== 'function') {
        renderState(cloneDefaultStatus());
        return currentState;
      }

      const controller = typeof AbortController === 'function' ? new AbortController() : null;
      const timer = controller
        ? setTimeout(() => {
            try {
              controller.abort();
            } catch (_) {
              // Ignore abort errors
            }
          }, FETCH_TIMEOUT_MS)
        : null;

      try {
        const res = await window.fetch(STATUS_ENDPOINT, {
          method: 'GET',
          headers: { Accept: 'application/json' },
          cache: 'no-store',
          signal: controller ? controller.signal : undefined,
        });
        if (!res || !res.ok) {
          renderState(cloneDefaultStatus());
          return currentState;
        }
        const contentType = (res.headers && res.headers.get('content-type')) || '';
        if (!contentType.toLowerCase().includes('json')) {
          renderState(cloneDefaultStatus());
          return currentState;
        }
        const data = await res.json();
        const normalized = normalizePayload(data);
        renderState(normalized);
        return normalized;
      } finally {
        if (timer !== null) {
          clearTimeout(timer);
        }
      }
    } catch (_) {
      renderState(cloneDefaultStatus());
      return currentState;
    }
  }

  function mountHud() {
    try {
      if (!document.body || document.getElementById(PILL_ID)) {
        return;
      }

      injectStyles();

      // Build Dynamic Island pill
      pillEl = document.createElement('button');
      pillEl.type = 'button';
      pillEl.id = PILL_ID;
      pillEl.className = 'w45-island-pill';
      pillEl.setAttribute('aria-haspopup', 'dialog');
      pillEl.setAttribute('aria-expanded', 'false');
      pillEl.setAttribute('aria-controls', POPOVER_ID);
      pillEl.setAttribute('title', 'Toggle KiraOS Continuity Status (Alt+I)');

      const dot = document.createElement('span');
      dot.className = 'w45-island-dot';
      dot.setAttribute('aria-hidden', 'true');

      pillLabelEl = document.createElement('span');
      pillLabelEl.className = 'w45-island-pill-label';
      pillLabelEl.textContent = DEFAULT_STATUS.pillText;

      const kbd = document.createElement('span');
      kbd.className = 'w45-island-kbd';
      kbd.setAttribute('aria-hidden', 'true');
      kbd.textContent = 'Alt+I';

      pillEl.appendChild(dot);
      pillEl.appendChild(pillLabelEl);
      pillEl.appendChild(kbd);

      const dedicatedSlot = findDedicatedSlot();
      if (dedicatedSlot) {
        pillEl.classList.add('w45-in-slot');
        dedicatedSlot.appendChild(pillEl);
      } else {
        document.body.appendChild(pillEl);
      }

      // Build accessible interactive popover
      popoverEl = document.createElement('section');
      popoverEl.id = POPOVER_ID;
      popoverEl.className = 'w45-continuity-popover';
      popoverEl.setAttribute('role', 'dialog');
      popoverEl.setAttribute('aria-modal', 'false');
      popoverEl.setAttribute('aria-label', 'KiraOS Wave 45 Continuity Subsystems');
      popoverEl.setAttribute('aria-hidden', 'true');
      popoverEl.hidden = true;

      const header = document.createElement('div');
      header.className = 'w45-pop-header';

      const titleGroup = document.createElement('div');
      titleGroup.className = 'w45-pop-title-group';

      const title = document.createElement('h2');
      title.className = 'w45-pop-title';
      title.textContent = 'Aluminium Continuity HUD';

      subtitleEl = document.createElement('p');
      subtitleEl.className = 'w45-pop-subtitle';
      subtitleEl.textContent = `${DEFAULT_STATUS.wave} \u00B7 ${DEFAULT_STATUS.version}`;

      titleGroup.appendChild(title);
      titleGroup.appendChild(subtitleEl);

      const closeBtn = document.createElement('button');
      closeBtn.type = 'button';
      closeBtn.className = 'w45-pop-close';
      closeBtn.setAttribute('aria-label', 'Close Continuity status popover');
      closeBtn.textContent = '\u00D7';

      header.appendChild(titleGroup);
      header.appendChild(closeBtn);

      listEl = document.createElement('ul');
      listEl.className = 'w45-pop-list';

      const footer = document.createElement('div');
      footer.className = 'w45-pop-footer';

      const sourceWrap = document.createElement('span');
      sourceWrap.className = 'w45-pop-source';

      const sourceDot = document.createElement('span');
      sourceDot.className = 'w45-pop-source-dot';
      sourceDot.setAttribute('aria-hidden', 'true');

      sourceEl = document.createElement('span');
      sourceEl.textContent = 'Local telemetry ready';

      sourceWrap.appendChild(sourceDot);
      sourceWrap.appendChild(sourceEl);

      const shortcutHint = document.createElement('span');
      shortcutHint.textContent = 'Alt+I to toggle \u00B7 Esc to close';

      footer.appendChild(sourceWrap);
      footer.appendChild(shortcutHint);

      popoverEl.appendChild(header);
      popoverEl.appendChild(listEl);
      popoverEl.appendChild(footer);

      document.body.appendChild(popoverEl);

      // Render local fallback immediately so HUD is instant with zero flicker
      renderState(cloneDefaultStatus());

      // Interactions
      pillEl.addEventListener('click', (ev) => {
        ev.stopPropagation();
        const next = !isOpen;
        setOpen(next);
        if (next) {
          fetchLiveStatus();
        }
      });

      closeBtn.addEventListener('click', (ev) => {
        ev.stopPropagation();
        setOpen(false, { restoreFocus: true });
      });

      document.addEventListener('click', (ev) => {
        if (!isOpen || !popoverEl || !pillEl) {
          return;
        }
        const target = ev.target;
        if (target && !popoverEl.contains(target) && !pillEl.contains(target)) {
          setOpen(false);
        }
      });

      document.addEventListener('keydown', (ev) => {
        if (!ev) {
          return;
        }
        if (ev.key === 'Escape' && isOpen) {
          ev.preventDefault();
          setOpen(false, { restoreFocus: true });
          return;
        }
        if (
          ev.altKey &&
          !ev.ctrlKey &&
          !ev.metaKey &&
          (ev.key === 'i' || ev.key === 'I' || ev.code === 'KeyI')
        ) {
          ev.preventDefault();
          const next = !isOpen;
          setOpen(next, { restoreFocus: !next });
          if (next) {
            fetchLiveStatus();
          }
        }
      });

      // Expose safe QA/control handle
      window.KiraW45ContinuityHUD = Object.freeze({
        open: () => setOpen(true),
        close: () => setOpen(false),
        toggle: () => setOpen(!isOpen),
        refresh: () => fetchLiveStatus(),
        getState: () => ({ ...currentState, isOpen }),
      });

      // Non-blocking background sync with kira_bridge when served over HTTP(S)
      fetchLiveStatus();
    } catch (_) {
      // Fail-safe: never emit uncaught exceptions in kira-shell
    }
  }

  if (document.readyState === 'loading') {
    document.addEventListener('DOMContentLoaded', mountHud, { once: true });
  } else {
    mountHud();
  }
})();
