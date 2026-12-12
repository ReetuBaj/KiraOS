/**
 * KiraOS v0.1.0-alpha — Wave 42 Team 2
 * Stage Manager Strip, Spotlight (Ctrl+K / Cmd+K) Launcher & SpringBoard Category Pills.
 * Zero-dependency browser JS (compatible with classic <script> and <script type="module">).
 */
(function (global) {
  'use strict';

  var INIT_FLAG = '__KIRA_W42_STAGE_SPRINGBOARD_INIT__';
  var STYLE_ID = 'w42-stage-springboard-styles';
  var STAGE_STRIP_ID = 'w42-stage-strip';
  var SPOTLIGHT_ID = 'w42-spotlight-overlay';
  var SPOTLIGHT_INPUT_ID = 'w42-spotlight-input';
  var SPOTLIGHT_LIST_ID = 'w42-spotlight-results';
  var TOAST_ID = 'w42-stage-toast';

  var STAGE_ITEMS = [
    {
      id: 'terminal',
      label: 'Terminal',
      subtitle: 'Shell',
      glyph: '>_',
      accent: '#38bdf8',
      previewType: 'terminal',
      aliases: ['terminal', 'term', 'shell', 'console', 'bash', 'cli']
    },
    {
      id: 'files',
      label: 'Files',
      subtitle: 'Workspace',
      glyph: '[]',
      accent: '#60a5fa',
      previewType: 'files',
      aliases: ['files', 'file-manager', 'filemanager', 'finder', 'explorer', 'folder']
    },
    {
      id: 'monitor',
      label: 'System Monitor',
      subtitle: 'Telemetry',
      glyph: '~',
      accent: '#34d399',
      previewType: 'monitor',
      aliases: ['monitor', 'system-monitor', 'sysmon', 'activity', 'telemetry', 'performance']
    },
    {
      id: 'apphub',
      label: 'App Hub',
      subtitle: 'SpringBoard',
      glyph: '::',
      accent: '#a78bfa',
      previewType: 'apphub',
      aliases: ['apphub', 'app-hub', 'springboard', 'launcher', 'apps', 'store']
    }
  ];

  var SPOTLIGHT_ITEMS = [
    {
      id: 'app-terminal',
      group: 'KiraOS Apps',
      title: 'Terminal',
      subtitle: 'Interactive POSIX shell & kernel console',
      badge: 'App',
      targetApp: 'terminal',
      keywords: 'terminal shell bash console cli command'
    },
    {
      id: 'app-files',
      group: 'KiraOS Apps',
      title: 'File Manager',
      subtitle: 'Browse local directories and workspace volumes',
      badge: 'App',
      targetApp: 'files',
      keywords: 'file manager files finder folder directory storage'
    },
    {
      id: 'app-monitor',
      group: 'KiraOS Apps',
      title: 'System Monitor',
      subtitle: 'Live CPU, memory, scheduler and ring telemetry',
      badge: 'App',
      targetApp: 'monitor',
      keywords: 'system monitor activity cpu ram telemetry performance'
    },
    {
      id: 'app-settings',
      group: 'KiraOS Apps',
      title: 'Settings',
      subtitle: 'Display, AluminiumShell glass, audio & security',
      badge: 'App',
      targetApp: 'settings',
      keywords: 'settings preferences config system display security'
    },
    {
      id: 'app-springboard',
      group: 'KiraOS Apps',
      title: 'SpringBoard App Hub',
      subtitle: 'All installed KiraOS apps organized by category',
      badge: 'App',
      targetApp: 'apphub',
      keywords: 'springboard app hub launcher apps catalog'
    },
    {
      id: 'app-gaming',
      group: 'KiraOS Apps',
      title: 'Gaming',
      subtitle: 'Vulkan / DX12 compatibility layer & game library',
      badge: 'App',
      targetApp: 'gaming',
      keywords: 'gaming games vulkan dx12 proton gpu play'
    },
    {
      id: 'cmd-aluminium-layout',
      group: 'Wave 42 Commands',
      title: 'AluminiumShell Layout',
      subtitle: 'Cycle spatial glass tiling & stage rail geometry',
      badge: 'W42',
      command: 'aluminium-shell-layout',
      keywords: 'aluminiumshell layout window tiling stage glass wave 42'
    },
    {
      id: 'cmd-foliopin-occlusion',
      group: 'Wave 42 Commands',
      title: 'FolioPin Occlusion',
      subtitle: 'Toggle pinned surface occlusion & z-order lock',
      badge: 'W42',
      command: 'foliopin-occlusion',
      keywords: 'foliopin occlusion pin surface z-order wave 42'
    },
    {
      id: 'cmd-signpostring-telemetry',
      group: 'Wave 42 Commands',
      title: 'SignpostRing Telemetry',
      subtitle: 'Inspect lock-free signpost ring frame timings',
      badge: 'W42',
      command: 'signpostring-telemetry',
      keywords: 'signpostring telemetry ring buffer profiler frame timings wave 42'
    },
    {
      id: 'cmd-control-center',
      group: 'Wave 42 Commands',
      title: 'Control Center',
      subtitle: 'Toggle quick system switches, audio & brightness',
      badge: 'W42',
      command: 'control-center',
      keywords: 'control center quick settings wifi audio brightness wave 42'
    }
  ];

  var SPRINGBOARD_CATEGORIES = [
    { id: 'all', label: 'All' },
    { id: 'system', label: 'System' },
    { id: 'productivity', label: 'Productivity' },
    { id: 'developer', label: 'Developer' },
    { id: 'gaming', label: 'Gaming' },
    { id: 'utilities', label: 'Utilities' }
  ];

  var state = {
    activeStageId: 'terminal',
    spotlightOpen: false,
    spotlightQuery: '',
    spotlightIndex: 0,
    filteredItems: SPOTLIGHT_ITEMS.slice(),
    observer: null,
    toastTimer: null,
    layoutCycleIndex: 0,
    folioPinEnabled: false
  };

  function injectStyles() {
    if (document.getElementById(STYLE_ID)) {
      return;
    }
    var style = document.createElement('style');
    style.id = STYLE_ID;
    style.textContent = [
      /* Stage Manager Left-Edge Strip (strictly below 44px topbar and above 108px dock) */
      '.w42-stage-strip {',
      '  position: fixed;',
      '  top: 56px;',
      '  left: 0;',
      '  bottom: 112px;',
      '  width: 160px;',
      '  z-index: 420;',
      '  display: flex;',
      '  flex-direction: column;',
      '  justify-content: center;',
      '  gap: 10px;',
      '  padding: 8px 10px 8px 12px;',
      '  pointer-events: auto;',
      '  box-sizing: border-box;',
      '  transform: translateX(-152px);',
      '  transition: transform 220ms cubic-bezier(0.22, 1, 0.36, 1);',
      '  font-family: var(--font-sans, -apple-system, BlinkMacSystemFont, "SF Pro Text", "Segoe UI", system-ui, sans-serif);',
      '}',
      '.w42-stage-strip::after {',
      '  content: "";',
      '  position: absolute;',
      '  right: 2px;',
      '  top: 50%;',
      '  transform: translateY(-50%);',
      '  width: 4px;',
      '  height: 54px;',
      '  border-radius: 999px;',
      '  background: rgba(148, 163, 184, 0.45);',
      '  box-shadow: 0 0 10px rgba(96, 165, 250, 0.35);',
      '  transition: opacity 180ms ease;',
      '}',
      '.w42-stage-strip:hover, .w42-stage-strip:focus-within, .w42-stage-strip.is-open {',
      '  transform: translateX(0);',
      '}',
      '.w42-stage-strip:hover::after, .w42-stage-strip:focus-within::after, .w42-stage-strip.is-open::after {',
      '  opacity: 0;',
      '}',
      '.w42-stage-strip-inner {',
      '  display: flex;',
      '  flex-direction: column;',
      '  gap: 10px;',
      '  max-height: 100%;',
      '  overflow-y: auto;',
      '  overflow-x: hidden;',
      '  scrollbar-width: none;',
      '  pointer-events: auto;',
      '  padding: 4px 2px;',
      '}',
      '.w42-stage-strip-inner::-webkit-scrollbar { display: none; }',
      '.w42-stage-card {',
      '  position: relative;',
      '  width: 100%;',
      '  border: 1px solid rgba(255, 255, 255, 0.14);',
      '  border-radius: 14px;',
      '  background: linear-gradient(155deg, rgba(30, 36, 48, 0.72), rgba(16, 20, 29, 0.62));',
      '  backdrop-filter: blur(18px) saturate(160%);',
      '  -webkit-backdrop-filter: blur(18px) saturate(160%);',
      '  color: rgba(245, 248, 255, 0.94);',
      '  padding: 8px;',
      '  text-align: left;',
      '  cursor: pointer;',
      '  box-sizing: border-box;',
      '  box-shadow: 0 8px 20px rgba(0, 0, 0, 0.28), inset 0 1px 0 rgba(255, 255, 255, 0.12);',
      '  transform: perspective(520px) rotateY(7deg) scale(0.96);',
      '  transform-origin: left center;',
      '  transition: transform 180ms ease, border-color 180ms ease, box-shadow 180ms ease, background 180ms ease;',
      '  outline: none;',
      '}',
      '.w42-stage-card:hover, .w42-stage-card:focus-visible {',
      '  transform: perspective(520px) rotateY(2deg) scale(1);',
      '  border-color: rgba(255, 255, 255, 0.3);',
      '  background: linear-gradient(155deg, rgba(40, 49, 66, 0.82), rgba(20, 26, 38, 0.74));',
      '}',
      '.w42-stage-card.is-active {',
      '  transform: perspective(520px) rotateY(0deg) scale(1);',
      '  border-color: rgba(96, 165, 250, 0.92);',
      '  box-shadow: 0 0 0 2px rgba(96, 165, 250, 0.38), 0 10px 24px rgba(0, 0, 0, 0.36), inset 0 1px 0 rgba(255, 255, 255, 0.2);',
      '}',
      '.w42-stage-preview {',
      '  position: relative;',
      '  height: 46px;',
      '  border-radius: 8px;',
      '  background: rgba(9, 12, 19, 0.72);',
      '  border: 1px solid rgba(255, 255, 255, 0.08);',
      '  margin-bottom: 7px;',
      '  padding: 6px 7px;',
      '  box-sizing: border-box;',
      '  overflow: hidden;',
      '  display: flex;',
      '  flex-direction: column;',
      '  justify-content: space-between;',
      '}',
      '.w42-stage-dots {',
      '  display: flex;',
      '  gap: 3px;',
      '}',
      '.w42-stage-dot {',
      '  width: 4px;',
      '  height: 4px;',
      '  border-radius: 50%;',
      '  opacity: 0.78;',
      '}',
      '.w42-stage-lines {',
      '  display: flex;',
      '  flex-direction: column;',
      '  gap: 4px;',
      '}',
      '.w42-stage-line {',
      '  height: 3px;',
      '  border-radius: 99px;',
      '  background: rgba(255, 255, 255, 0.22);',
      '}',
      '.w42-stage-grid {',
      '  display: grid;',
      '  grid-template-columns: repeat(4, 1fr);',
      '  gap: 4px;',
      '  margin-top: 4px;',
      '}',
      '.w42-stage-cell {',
      '  height: 8px;',
      '  border-radius: 3px;',
      '  background: rgba(167, 139, 250, 0.38);',
      '}',
      '.w42-stage-bars {',
      '  display: flex;',
      '  align-items: flex-end;',
      '  gap: 4px;',
      '  height: 22px;',
      '}',
      '.w42-stage-bar {',
      '  flex: 1;',
      '  border-radius: 2px 2px 0 0;',
      '  background: rgba(52, 211, 153, 0.6);',
      '}',
      '.w42-stage-meta {',
      '  display: flex;',
      '  align-items: center;',
      '  justify-content: space-between;',
      '  gap: 6px;',
      '}',
      '.w42-stage-title {',
      '  font-size: 11px;',
      '  font-weight: 600;',
      '  letter-spacing: 0.01em;',
      '  white-space: nowrap;',
      '  overflow: hidden;',
      '  text-overflow: ellipsis;',
      '}',
      '.w42-stage-badge {',
      '  flex-shrink: 0;',
      '  min-width: 18px;',
      '  height: 18px;',
      '  padding: 0 5px;',
      '  border-radius: 999px;',
      '  background: rgba(255, 255, 255, 0.12);',
      '  border: 1px solid rgba(255, 255, 255, 0.16);',
      '  color: rgba(240, 246, 255, 0.92);',
      '  font-size: 10px;',
      '  font-weight: 600;',
      '  line-height: 16px;',
      '  text-align: center;',
      '  box-sizing: border-box;',
      '}',
      '.w42-stage-card.is-active .w42-stage-badge {',
      '  background: rgba(96, 165, 250, 0.28);',
      '  border-color: rgba(147, 197, 253, 0.65);',
      '  color: #ffffff;',
      '}',
      '.w42-stage-hint {',
      '  margin-top: 2px;',
      '  padding: 5px 8px;',
      '  border-radius: 10px;',
      '  border: 1px solid rgba(255, 255, 255, 0.1);',
      '  background: rgba(15, 20, 30, 0.56);',
      '  backdrop-filter: blur(14px);',
      '  -webkit-backdrop-filter: blur(14px);',
      '  color: rgba(226, 232, 240, 0.78);',
      '  font-size: 10px;',
      '  display: flex;',
      '  align-items: center;',
      '  justify-content: space-between;',
      '  cursor: pointer;',
      '  transition: border-color 160ms ease, color 160ms ease;',
      '}',
      '.w42-stage-hint:hover {',
      '  border-color: rgba(255, 255, 255, 0.28);',
      '  color: #ffffff;',
      '}',
      '.w42-kbd {',
      '  font-family: ui-monospace, SFMono-Regular, Menlo, monospace;',
      '  font-size: 10px;',
      '  padding: 1px 5px;',
      '  border-radius: 5px;',
      '  background: rgba(255, 255, 255, 0.1);',
      '  border: 1px solid rgba(255, 255, 255, 0.14);',
      '  color: rgba(241, 245, 249, 0.9);',
      '}',

      /* macOS Spotlight Glass Launcher Modal */
      '.w42-spotlight-overlay {',
      '  position: fixed;',
      '  inset: 0;',
      '  z-index: 9800;',
      '  display: none;',
      '  align-items: flex-start;',
      '  justify-content: center;',
      '  padding: 12vh 16px 24px;',
      '  background: rgba(6, 10, 18, 0.48);',
      '  backdrop-filter: blur(10px);',
      '  -webkit-backdrop-filter: blur(10px);',
      '  box-sizing: border-box;',
      '  font-family: var(--font-sans, -apple-system, BlinkMacSystemFont, "SF Pro Text", "Segoe UI", system-ui, sans-serif);',
      '}',
      '.w42-spotlight-overlay.is-open {',
      '  display: flex;',
      '}',
      '.w42-spotlight-panel {',
      '  width: 100%;',
      '  max-width: 580px;',
      '  border-radius: 18px;',
      '  border: 1px solid rgba(255, 255, 255, 0.18);',
      '  background: linear-gradient(180deg, rgba(28, 34, 46, 0.9), rgba(16, 20, 30, 0.88));',
      '  backdrop-filter: blur(28px) saturate(180%);',
      '  -webkit-backdrop-filter: blur(28px) saturate(180%);',
      '  box-shadow: 0 28px 70px rgba(0, 0, 0, 0.56), inset 0 1px 0 rgba(255, 255, 255, 0.18);',
      '  overflow: hidden;',
      '  color: #f8fafc;',
      '}',
      '.w42-spotlight-header {',
      '  display: flex;',
      '  align-items: center;',
      '  gap: 10px;',
      '  padding: 14px 16px;',
      '  border-bottom: 1px solid rgba(255, 255, 255, 0.1);',
      '}',
      '.w42-spotlight-icon {',
      '  width: 18px;',
      '  height: 18px;',
      '  flex-shrink: 0;',
      '  color: rgba(148, 163, 184, 0.9);',
      '}',
      '.w42-spotlight-input {',
      '  flex: 1;',
      '  background: transparent;',
      '  border: none;',
      '  outline: none;',
      '  color: #f8fafc;',
      '  font-size: 16px;',
      '  font-weight: 500;',
      '  font-family: inherit;',
      '}',
      '.w42-spotlight-input::placeholder {',
      '  color: rgba(148, 163, 184, 0.72);',
      '}',
      '.w42-spotlight-results {',
      '  max-height: 360px;',
      '  overflow-y: auto;',
      '  padding: 8px;',
      '}',
      '.w42-spotlight-group {',
      '  padding: 6px 10px 4px;',
      '  font-size: 10px;',
      '  font-weight: 700;',
      '  letter-spacing: 0.08em;',
      '  text-transform: uppercase;',
      '  color: rgba(148, 163, 184, 0.78);',
      '}',
      '.w42-spotlight-item {',
      '  width: 100%;',
      '  display: flex;',
      '  align-items: center;',
      '  justify-content: space-between;',
      '  gap: 12px;',
      '  padding: 9px 11px;',
      '  border: 1px solid transparent;',
      '  border-radius: 11px;',
      '  background: transparent;',
      '  color: #f1f5f9;',
      '  text-align: left;',
      '  cursor: pointer;',
      '  box-sizing: border-box;',
      '  transition: background 120ms ease, border-color 120ms ease;',
      '}',
      '.w42-spotlight-item:hover, .w42-spotlight-item.is-selected {',
      '  background: rgba(96, 165, 250, 0.22);',
      '  border-color: rgba(147, 197, 253, 0.34);',
      '}',
      '.w42-spotlight-item-main {',
      '  min-width: 0;',
      '  display: flex;',
      '  flex-direction: column;',
      '  gap: 2px;',
      '}',
      '.w42-spotlight-item-title {',
      '  font-size: 13px;',
      '  font-weight: 600;',
      '}',
      '.w42-spotlight-item-sub {',
      '  font-size: 11px;',
      '  color: rgba(203, 213, 225, 0.76);',
      '  white-space: nowrap;',
      '  overflow: hidden;',
      '  text-overflow: ellipsis;',
      '}',
      '.w42-spotlight-badge {',
      '  flex-shrink: 0;',
      '  padding: 2px 7px;',
      '  border-radius: 999px;',
      '  font-size: 10px;',
      '  font-weight: 600;',
      '  background: rgba(255, 255, 255, 0.1);',
      '  border: 1px solid rgba(255, 255, 255, 0.14);',
      '  color: rgba(226, 232, 240, 0.9);',
      '}',
      '.w42-spotlight-badge.is-w42 {',
      '  background: rgba(139, 92, 246, 0.26);',
      '  border-color: rgba(196, 181, 253, 0.42);',
      '  color: #ede9fe;',
      '}',
      '.w42-spotlight-empty {',
      '  padding: 22px 12px;',
      '  text-align: center;',
      '  font-size: 13px;',
      '  color: rgba(148, 163, 184, 0.85);',
      '}',
      '.w42-spotlight-footer {',
      '  display: flex;',
      '  align-items: center;',
      '  justify-content: space-between;',
      '  padding: 8px 14px;',
      '  border-top: 1px solid rgba(255, 255, 255, 0.08);',
      '  font-size: 11px;',
      '  color: rgba(148, 163, 184, 0.8);',
      '}',

      /* SpringBoard iOS-style Category Pill Indicators */
      '.w42-sb-pills {',
      '  display: flex;',
      '  flex-wrap: wrap;',
      '  align-items: center;',
      '  gap: 6px;',
      '  padding: 8px 12px;',
      '  margin: 0 0 10px 0;',
      '  border-bottom: 1px solid rgba(255, 255, 255, 0.08);',
      '  box-sizing: border-box;',
      '}',
      '.w42-sb-pill {',
      '  appearance: none;',
      '  border: 1px solid rgba(255, 255, 255, 0.14);',
      '  background: rgba(255, 255, 255, 0.07);',
      '  color: rgba(226, 232, 240, 0.86);',
      '  border-radius: 999px;',
      '  padding: 4px 11px;',
      '  font-size: 11px;',
      '  font-weight: 600;',
      '  letter-spacing: 0.01em;',
      '  cursor: pointer;',
      '  transition: background 150ms ease, border-color 150ms ease, color 150ms ease, transform 150ms ease;',
      '}',
      '.w42-sb-pill:hover {',
      '  background: rgba(255, 255, 255, 0.14);',
      '  color: #ffffff;',
      '}',
      '.w42-sb-pill.is-active {',
      '  background: rgba(96, 165, 250, 0.28);',
      '  border-color: rgba(147, 197, 253, 0.72);',
      '  color: #ffffff;',
      '  box-shadow: 0 2px 10px rgba(59, 130, 246, 0.25);',
      '}',
      '.w42-sb-tile-dim {',
      '  opacity: 0.26 !important;',
      '  transform: scale(0.95);',
      '  transition: opacity 160ms ease, transform 160ms ease;',
      '}',

      /* Subtle non-overlapping command feedback toast */
      '.w42-stage-toast {',
      '  position: fixed;',
      '  top: 54px;',
      '  right: 16px;',
      '  z-index: 9700;',
      '  padding: 7px 12px;',
      '  border-radius: 999px;',
      '  border: 1px solid rgba(255, 255, 255, 0.18);',
      '  background: rgba(20, 26, 38, 0.84);',
      '  backdrop-filter: blur(16px);',
      '  -webkit-backdrop-filter: blur(16px);',
      '  color: #f8fafc;',
      '  font-size: 11px;',
      '  font-weight: 500;',
      '  box-shadow: 0 10px 26px rgba(0, 0, 0, 0.34);',
      '  opacity: 0;',
      '  pointer-events: none;',
      '  transform: translateY(-6px);',
      '  transition: opacity 180ms ease, transform 180ms ease;',
      '}',
      '.w42-stage-toast.is-visible {',
      '  opacity: 1;',
      '  transform: translateY(0);',
      '}',
      '@media (max-width: 680px) {',
      '  .w42-stage-strip { width: 112px; left: 8px; }',
      '  .w42-stage-preview { height: 34px; }',
      '}'
    ].join('\n');

    (document.head || document.documentElement).appendChild(style);
  }

  function normalizeText(value) {
    return String(value || '').toLowerCase().replace(/[^a-z0-9]+/g, ' ').trim();
  }

  function matchesAnyAlias(text, aliases) {
    var norm = normalizeText(text);
    if (!norm) {
      return false;
    }
    for (var i = 0; i < aliases.length; i++) {
      var alias = normalizeText(aliases[i]);
      if (alias && norm.indexOf(alias) !== -1) {
        return true;
      }
    }
    return false;
  }

  function showToast(message) {
    var toast = document.getElementById(TOAST_ID);
    if (!toast) {
      toast = document.createElement('div');
      toast.id = TOAST_ID;
      toast.className = 'w42-stage-toast';
      toast.setAttribute('role', 'status');
      toast.setAttribute('aria-live', 'polite');
      (document.getElementById('desktop') || document.body).appendChild(toast);
    }
    toast.textContent = message;
    toast.classList.add('is-visible');
    if (state.toastTimer) {
      global.clearTimeout(state.toastTimer);
    }
    state.toastTimer = global.setTimeout(function () {
      toast.classList.remove('is-visible');
    }, 2200);
  }

  function getAppAliases(appId) {
    for (var i = 0; i < STAGE_ITEMS.length; i++) {
      if (STAGE_ITEMS[i].id === appId) {
        return STAGE_ITEMS[i].aliases;
      }
    }
    if (appId === 'settings') {
      return ['settings', 'preferences', 'config'];
    }
    if (appId === 'gaming') {
      return ['gaming', 'games', 'game-hub', 'vulkan'];
    }
    return [appId];
  }

  function getWindowElements() {
    var layer = document.getElementById('window-layer');
    if (!layer) {
      return [];
    }
    var nodes = layer.children;
    var result = [];
    for (var i = 0; i < nodes.length; i++) {
      var el = nodes[i];
      if (el && el.nodeType === 1 && !el.hidden) {
        result.push(el);
      }
    }
    return result;
  }

  function describeElement(el) {
    if (!el || el.nodeType !== 1) {
      return '';
    }
    var parts = [
      el.id || '',
      el.className || '',
      el.getAttribute('data-app') || '',
      el.getAttribute('data-app-id') || '',
      el.getAttribute('data-window-id') || '',
      el.getAttribute('data-launch') || '',
      el.getAttribute('aria-label') || '',
      el.getAttribute('title') || ''
    ];
    var header = el.querySelector('.window-title, .kira-window-title, header, h1, h2, h3');
    if (header && header.textContent) {
      parts.push(header.textContent);
    }
    return parts.join(' ');
  }

  function findWindowsForApp(appId) {
    var aliases = getAppAliases(appId);
    var windows = getWindowElements();
    var matched = [];
    for (var i = 0; i < windows.length; i++) {
      if (matchesAnyAlias(describeElement(windows[i]), aliases)) {
        matched.push(windows[i]);
      }
    }
    return matched;
  }

  function triggerExistingApp(appId) {
    var aliases = getAppAliases(appId);

    // 1. Focus an existing open window if present
    var matchedWindows = findWindowsForApp(appId);
    if (matchedWindows.length > 0) {
      var win = matchedWindows[0];
      try {
        win.dispatchEvent(new MouseEvent('mousedown', { bubbles: true, cancelable: true }));
        win.dispatchEvent(new MouseEvent('click', { bubbles: true, cancelable: true }));
        if (typeof win.focus === 'function') {
          win.focus();
        }
      } catch (_err) {
        // Safe fallback: ignore synthetic event failures
      }
      return true;
    }

    // 2. Click a matching dock or desktop trigger button if present
    var candidates = document.querySelectorAll(
      '#dock-wrap button, #dock-wrap [role="button"], [data-app], [data-app-id], [data-launch]'
    );
    for (var i = 0; i < candidates.length; i++) {
      var btn = candidates[i];
      if (btn.closest && (btn.closest('#' + STAGE_STRIP_ID) || btn.closest('#' + SPOTLIGHT_ID))) {
        continue;
      }
      var text = describeElement(btn) + ' ' + (btn.textContent || '');
      if (matchesAnyAlias(text, aliases)) {
        try {
          btn.click();
        } catch (_clickErr) {
          // Ignore click errors from detached elements
        }
        return true;
      }
    }

    return false;
  }

  function buildPreviewMarkup(item) {
    if (item.previewType === 'terminal') {
      return (
        '<div class="w42-stage-dots">' +
          '<span class="w42-stage-dot" style="background:#f87171"></span>' +
          '<span class="w42-stage-dot" style="background:#fbbf24"></span>' +
          '<span class="w42-stage-dot" style="background:#34d399"></span>' +
        '</div>' +
        '<div class="w42-stage-lines">' +
          '<span class="w42-stage-line" style="width:74%;background:' + item.accent + ';opacity:0.78"></span>' +
          '<span class="w42-stage-line" style="width:52%"></span>' +
          '<span class="w42-stage-line" style="width:86%"></span>' +
        '</div>'
      );
    }
    if (item.previewType === 'files') {
      return (
        '<div class="w42-stage-dots">' +
          '<span class="w42-stage-dot" style="background:#60a5fa"></span>' +
          '<span class="w42-stage-dot" style="background:rgba(255,255,255,0.35)"></span>' +
        '</div>' +
        '<div class="w42-stage-grid">' +
          '<span class="w42-stage-cell" style="background:rgba(96,165,250,0.48)"></span>' +
          '<span class="w42-stage-cell" style="background:rgba(96,165,250,0.34)"></span>' +
          '<span class="w42-stage-cell" style="background:rgba(96,165,250,0.48)"></span>' +
          '<span class="w42-stage-cell" style="background:rgba(96,165,250,0.28)"></span>' +
        '</div>'
      );
    }
    if (item.previewType === 'monitor') {
      return (
        '<div class="w42-stage-dots">' +
          '<span class="w42-stage-dot" style="background:#34d399"></span>' +
          '<span class="w42-stage-dot" style="background:rgba(255,255,255,0.3)"></span>' +
        '</div>' +
        '<div class="w42-stage-bars">' +
          '<span class="w42-stage-bar" style="height:45%"></span>' +
          '<span class="w42-stage-bar" style="height:78%"></span>' +
          '<span class="w42-stage-bar" style="height:56%"></span>' +
          '<span class="w42-stage-bar" style="height:92%"></span>' +
          '<span class="w42-stage-bar" style="height:64%"></span>' +
        '</div>'
      );
    }
    return (
      '<div class="w42-stage-dots">' +
        '<span class="w42-stage-dot" style="background:#a78bfa"></span>' +
        '<span class="w42-stage-dot" style="background:#38bdf8"></span>' +
        '<span class="w42-stage-dot" style="background:#f472b6"></span>' +
      '</div>' +
      '<div class="w42-stage-grid">' +
        '<span class="w42-stage-cell"></span>' +
        '<span class="w42-stage-cell" style="background:rgba(56,189,248,0.42)"></span>' +
        '<span class="w42-stage-cell" style="background:rgba(244,114,182,0.42)"></span>' +
        '<span class="w42-stage-cell" style="background:rgba(52,211,153,0.42)"></span>' +
      '</div>'
    );
  }

  function selectStage(stageId, options) {
    var opts = options || {};
    state.activeStageId = stageId;

    var strip = document.getElementById(STAGE_STRIP_ID);
    if (strip) {
      var cards = strip.querySelectorAll('.w42-stage-card');
      for (var i = 0; i < cards.length; i++) {
        var card = cards[i];
        var isActive = card.getAttribute('data-stage-id') === stageId;
        card.classList.toggle('is-active', isActive);
        card.setAttribute('aria-pressed', isActive ? 'true' : 'false');
      }
    }

    var triggered = false;
    if (!opts.silent) {
      triggered = triggerExistingApp(stageId);
      document.dispatchEvent(
        new CustomEvent('kira:w42:stage-select', {
          detail: { stageId: stageId, triggeredExisting: triggered }
        })
      );
    }

    refreshWindowCounts();
    enhanceSpringboardViews();
    return triggered;
  }

  function refreshWindowCounts() {
    var strip = document.getElementById(STAGE_STRIP_ID);
    if (!strip) {
      return;
    }
    for (var i = 0; i < STAGE_ITEMS.length; i++) {
      var item = STAGE_ITEMS[i];
      var count = findWindowsForApp(item.id).length;
      var badge = strip.querySelector('[data-stage-badge="' + item.id + '"]');
      if (badge) {
        badge.textContent = String(count);
        badge.setAttribute('aria-label', count + ' open windows');
      }
    }
  }

  function mountStageStrip() {
    if (document.getElementById(STAGE_STRIP_ID)) {
      refreshWindowCounts();
      return;
    }

    var host = document.getElementById('desktop') || document.body;
    if (!host) {
      return;
    }

    var strip = document.createElement('aside');
    strip.id = STAGE_STRIP_ID;
    strip.className = 'w42-stage-strip';
    strip.setAttribute('role', 'complementary');
    strip.setAttribute('aria-label', 'Wave 42 Stage Manager');

    var inner = document.createElement('div');
    inner.className = 'w42-stage-strip-inner';

    for (var i = 0; i < STAGE_ITEMS.length; i++) {
      (function (item) {
        var btn = document.createElement('button');
        btn.type = 'button';
        btn.className = 'w42-stage-card' + (item.id === state.activeStageId ? ' is-active' : '');
        btn.setAttribute('data-stage-id', item.id);
        btn.setAttribute('aria-pressed', item.id === state.activeStageId ? 'true' : 'false');
        btn.setAttribute('aria-label', 'Switch stage to ' + item.label);

        btn.innerHTML =
          '<div class="w42-stage-preview" aria-hidden="true">' +
            buildPreviewMarkup(item) +
          '</div>' +
          '<div class="w42-stage-meta">' +
            '<span class="w42-stage-title">' + item.label + '</span>' +
            '<span class="w42-stage-badge" data-stage-badge="' + item.id + '">0</span>' +
          '</div>';

        btn.addEventListener('click', function () {
          selectStage(item.id);
        });

        inner.appendChild(btn);
      })(STAGE_ITEMS[i]);
    }

    var hintBtn = document.createElement('button');
    hintBtn.type = 'button';
    hintBtn.className = 'w42-stage-hint';
    hintBtn.setAttribute('aria-label', 'Open Spotlight Launcher');
    hintBtn.innerHTML = '<span>Spotlight</span><span class="w42-kbd">Ctrl+K</span>';
    hintBtn.addEventListener('click', function () {
      openSpotlight();
    });
    inner.appendChild(hintBtn);

    strip.appendChild(inner);
    host.appendChild(strip);
    refreshWindowCounts();
  }

  function filterSpotlightItems(query) {
    var q = normalizeText(query);
    if (!q) {
      return SPOTLIGHT_ITEMS.slice();
    }
    var tokens = q.split(' ');
    var out = [];
    for (var i = 0; i < SPOTLIGHT_ITEMS.length; i++) {
      var item = SPOTLIGHT_ITEMS[i];
      var haystack = normalizeText(item.title + ' ' + item.subtitle + ' ' + item.group + ' ' + item.keywords);
      var allMatch = true;
      for (var t = 0; t < tokens.length; t++) {
        if (tokens[t] && haystack.indexOf(tokens[t]) === -1) {
          allMatch = false;
          break;
        }
      }
      if (allMatch) {
        out.push(item);
      }
    }
    return out;
  }

  function executeSpotlightItem(item) {
    if (!item) {
      return;
    }
    closeSpotlight();

    if (item.targetApp) {
      var isStageApp = false;
      for (var i = 0; i < STAGE_ITEMS.length; i++) {
        if (STAGE_ITEMS[i].id === item.targetApp) {
          isStageApp = true;
          break;
        }
      }
      if (isStageApp) {
        selectStage(item.targetApp);
      } else {
        triggerExistingApp(item.targetApp);
      }
      showToast('Launched ' + item.title);
      return;
    }

    if (item.command === 'control-center') {
      var cc = document.getElementById('control-center');
      if (cc) {
        cc.classList.toggle('is-open');
        cc.classList.toggle('open');
      }
      showToast('Control Center toggled');
    } else if (item.command === 'aluminium-shell-layout') {
      var modes = ['Split 50/50', 'Focus 66/33', '3-Column Spatial'];
      var mode = modes[state.layoutCycleIndex % modes.length];
      state.layoutCycleIndex += 1;
      showToast('AluminiumShell Layout: ' + mode);
    } else if (item.command === 'foliopin-occlusion') {
      state.folioPinEnabled = !state.folioPinEnabled;
      showToast('FolioPin Occlusion: ' + (state.folioPinEnabled ? 'Active' : 'Standby'));
    } else if (item.command === 'signpostring-telemetry') {
      selectStage('monitor');
      showToast('SignpostRing Telemetry ready');
    }

    document.dispatchEvent(
      new CustomEvent('kira:w42:command', {
        detail: { command: item.command, title: item.title }
      })
    );
  }

  function renderSpotlightResults() {
    var listEl = document.getElementById(SPOTLIGHT_LIST_ID);
    if (!listEl) {
      return;
    }
    var items = state.filteredItems;
    if (state.spotlightIndex >= items.length) {
      state.spotlightIndex = 0;
    }
    if (state.spotlightIndex < 0) {
      state.spotlightIndex = items.length > 0 ? items.length - 1 : 0;
    }

    listEl.innerHTML = '';

    if (items.length === 0) {
      var empty = document.createElement('div');
      empty.className = 'w42-spotlight-empty';
      empty.textContent = 'No matching KiraOS apps or Wave 42 commands.';
      listEl.appendChild(empty);
      return;
    }

    var lastGroup = '';
    for (var i = 0; i < items.length; i++) {
      (function (item, idx) {
        if (item.group !== lastGroup) {
          lastGroup = item.group;
          var groupEl = document.createElement('div');
          groupEl.className = 'w42-spotlight-group';
          groupEl.textContent = item.group;
          listEl.appendChild(groupEl);
        }

        var row = document.createElement('button');
        row.type = 'button';
        row.className = 'w42-spotlight-item' + (idx === state.spotlightIndex ? ' is-selected' : '');
        row.setAttribute('role', 'option');
        row.setAttribute('aria-selected', idx === state.spotlightIndex ? 'true' : 'false');
        row.setAttribute('data-spotlight-index', String(idx));

        var badgeClass = 'w42-spotlight-badge' + (item.badge === 'W42' ? ' is-w42' : '');
        row.innerHTML =
          '<span class="w42-spotlight-item-main">' +
            '<span class="w42-spotlight-item-title">' + item.title + '</span>' +
            '<span class="w42-spotlight-item-sub">' + item.subtitle + '</span>' +
          '</span>' +
          '<span class="' + badgeClass + '">' + item.badge + '</span>';

        row.addEventListener('mouseenter', function () {
          state.spotlightIndex = idx;
          updateSpotlightSelection();
        });
        row.addEventListener('click', function () {
          executeSpotlightItem(item);
        });

        listEl.appendChild(row);
      })(items[i], i);
    }
  }

  function updateSpotlightSelection() {
    var listEl = document.getElementById(SPOTLIGHT_LIST_ID);
    if (!listEl) {
      return;
    }
    var rows = listEl.querySelectorAll('.w42-spotlight-item');
    for (var i = 0; i < rows.length; i++) {
      var isSelected = i === state.spotlightIndex;
      rows[i].classList.toggle('is-selected', isSelected);
      rows[i].setAttribute('aria-selected', isSelected ? 'true' : 'false');
      if (isSelected && typeof rows[i].scrollIntoView === 'function') {
        rows[i].scrollIntoView({ block: 'nearest' });
      }
    }
  }

  function openSpotlight() {
    var overlay = document.getElementById(SPOTLIGHT_ID);
    if (!overlay) {
      mountSpotlight();
      overlay = document.getElementById(SPOTLIGHT_ID);
    }
    if (!overlay) {
      return;
    }
    state.spotlightOpen = true;
    state.spotlightQuery = '';
    state.spotlightIndex = 0;
    state.filteredItems = SPOTLIGHT_ITEMS.slice();

    overlay.classList.add('is-open');
    overlay.setAttribute('aria-hidden', 'false');

    var input = document.getElementById(SPOTLIGHT_INPUT_ID);
    if (input) {
      input.value = '';
      renderSpotlightResults();
      global.setTimeout(function () {
        input.focus();
      }, 0);
    }
  }

  function closeSpotlight() {
    var overlay = document.getElementById(SPOTLIGHT_ID);
    if (!overlay) {
      return;
    }
    state.spotlightOpen = false;
    overlay.classList.remove('is-open');
    overlay.setAttribute('aria-hidden', 'true');
  }

  function toggleSpotlight() {
    if (state.spotlightOpen) {
      closeSpotlight();
    } else {
      openSpotlight();
    }
  }

  function mountSpotlight() {
    if (document.getElementById(SPOTLIGHT_ID)) {
      return;
    }

    var host = document.getElementById('desktop') || document.body;
    if (!host) {
      return;
    }

    var overlay = document.createElement('div');
    overlay.id = SPOTLIGHT_ID;
    overlay.className = 'w42-spotlight-overlay';
    overlay.setAttribute('role', 'dialog');
    overlay.setAttribute('aria-modal', 'true');
    overlay.setAttribute('aria-hidden', 'true');
    overlay.setAttribute('aria-label', 'KiraOS Spotlight Launcher');

    overlay.innerHTML =
      '<div class="w42-spotlight-panel" role="document">' +
        '<div class="w42-spotlight-header">' +
          '<svg class="w42-spotlight-icon" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" aria-hidden="true">' +
            '<circle cx="11" cy="11" r="7"></circle>' +
            '<path d="M20 20l-3.5-3.5"></path>' +
          '</svg>' +
          '<input id="' + SPOTLIGHT_INPUT_ID + '" class="w42-spotlight-input" type="text" autocomplete="off" spellcheck="false" placeholder="Search KiraOS apps &amp; Wave 42 commands..." aria-label="Spotlight search" />' +
          '<span class="w42-kbd">Esc</span>' +
        '</div>' +
        '<div id="' + SPOTLIGHT_LIST_ID + '" class="w42-spotlight-results" role="listbox" aria-label="Spotlight results"></div>' +
        '<div class="w42-spotlight-footer">' +
          '<span>KiraOS Spotlight · Wave 42</span>' +
          '<span><span class="w42-kbd">↑↓</span> Navigate · <span class="w42-kbd">↵</span> Run</span>' +
        '</div>' +
      '</div>';

    overlay.addEventListener('click', function (e) {
      if (e.target === overlay) {
        closeSpotlight();
      }
    });

    host.appendChild(overlay);

    var input = document.getElementById(SPOTLIGHT_INPUT_ID);
    if (input) {
      input.addEventListener('input', function () {
        state.spotlightQuery = input.value;
        state.filteredItems = filterSpotlightItems(state.spotlightQuery);
        state.spotlightIndex = 0;
        renderSpotlightResults();
      });

      input.addEventListener('keydown', function (e) {
        if (e.key === 'ArrowDown') {
          e.preventDefault();
          if (state.filteredItems.length > 0) {
            state.spotlightIndex = (state.spotlightIndex + 1) % state.filteredItems.length;
            updateSpotlightSelection();
          }
        } else if (e.key === 'ArrowUp') {
          e.preventDefault();
          if (state.filteredItems.length > 0) {
            state.spotlightIndex =
              (state.spotlightIndex - 1 + state.filteredItems.length) % state.filteredItems.length;
            updateSpotlightSelection();
          }
        } else if (e.key === 'Enter') {
          e.preventDefault();
          executeSpotlightItem(state.filteredItems[state.spotlightIndex]);
        } else if (e.key === 'Escape') {
          e.preventDefault();
          closeSpotlight();
        }
      });
    }

    renderSpotlightResults();
  }

  function inferTileCategory(tile) {
    var explicit = normalizeText(tile.getAttribute('data-category') || '');
    if (explicit) {
      return explicit;
    }
    var text = normalizeText(describeElement(tile) + ' ' + (tile.textContent || ''));
    if (/(game|gaming|vulkan|dx12|proton|play)/.test(text)) {
      return 'gaming';
    }
    if (/(terminal|code|dev|shell|git|compiler|debug)/.test(text)) {
      return 'developer';
    }
    if (/(file|note|doc|mail|calendar|calc|browser)/.test(text)) {
      return 'productivity';
    }
    if (/(setting|monitor|system|control|security|telemetry)/.test(text)) {
      return 'system';
    }
    return 'utilities';
  }

  function applySpringboardFilter(container, categoryId) {
    var tiles = container.querySelectorAll(
      '[data-app], [data-app-id], .app-tile, .springboard-tile, .apphub-item, .kira-app-card'
    );
    for (var i = 0; i < tiles.length; i++) {
      var tile = tiles[i];
      if (categoryId === 'all') {
        tile.classList.remove('w42-sb-tile-dim');
      } else {
        var tileCat = inferTileCategory(tile);
        tile.classList.toggle('w42-sb-tile-dim', tileCat !== categoryId);
      }
    }
  }

  function enhanceSpringboardContainer(container) {
    if (!container || container.getAttribute('data-w42-springboard-enhanced') === '1') {
      return;
    }
    var body =
      container.querySelector('.win-body, .win-content, .window-body, .kira-window-body, .app-hub-body, .springboard-body, .hub-body');
    if (!body) {
      var tb = container.querySelector('.win-titlebar, .titlebar, .window-header');
      body = (tb && tb.nextElementSibling) ? tb.nextElementSibling : container;
    }
    if (!body || body.querySelector('.w42-sb-pills')) {
      container.setAttribute('data-w42-springboard-enhanced', '1');
      return;
    }

    var bar = document.createElement('div');
    bar.className = 'w42-sb-pills';
    bar.setAttribute('role', 'tablist');
    bar.setAttribute('aria-label', 'SpringBoard Categories');

    for (var i = 0; i < SPRINGBOARD_CATEGORIES.length; i++) {
      (function (cat) {
        var pill = document.createElement('button');
        pill.type = 'button';
        pill.className = 'w42-sb-pill' + (cat.id === 'all' ? ' is-active' : '');
        pill.setAttribute('role', 'tab');
        pill.setAttribute('aria-selected', cat.id === 'all' ? 'true' : 'false');
        pill.setAttribute('data-sb-category', cat.id);
        pill.textContent = cat.label;

        pill.addEventListener('click', function () {
          var siblings = bar.querySelectorAll('.w42-sb-pill');
          for (var j = 0; j < siblings.length; j++) {
            var active = siblings[j] === pill;
            siblings[j].classList.toggle('is-active', active);
            siblings[j].setAttribute('aria-selected', active ? 'true' : 'false');
          }
          applySpringboardFilter(body, cat.id);
        });

        bar.appendChild(pill);
      })(SPRINGBOARD_CATEGORIES[i]);
    }

    body.insertBefore(bar, body.firstChild);
    container.setAttribute('data-w42-springboard-enhanced', '1');
  }

  function enhanceSpringboardViews() {
    var aliases = getAppAliases('apphub');
    var windows = getWindowElements();
    for (var i = 0; i < windows.length; i++) {
      if (matchesAnyAlias(describeElement(windows[i]), aliases)) {
        enhanceSpringboardContainer(windows[i]);
      }
    }

    var overlays = document.querySelectorAll(
      '[id*="springboard" i], [id*="apphub" i], [id*="app-hub" i], [class*="springboard" i], [class*="apphub" i]'
    );
    for (var k = 0; k < overlays.length; k++) {
      var el = overlays[k];
      if (el.id === STAGE_STRIP_ID || el.id === SPOTLIGHT_ID) {
        continue;
      }
      enhanceSpringboardContainer(el);
    }
  }

  function bindGlobalShortcuts() {
    document.addEventListener('keydown', function (e) {
      var key = e.key ? e.key.toLowerCase() : '';
      if ((e.ctrlKey || e.metaKey) && !e.altKey && key === 'k') {
        e.preventDefault();
        toggleSpotlight();
        return;
      }
      if (e.key === 'Escape' && state.spotlightOpen) {
        e.preventDefault();
        closeSpotlight();
      }
    });
  }

  function startDomObserver() {
    if (state.observer || typeof MutationObserver === 'undefined') {
      return;
    }
    var target = document.getElementById('window-layer') || document.getElementById('desktop');
    if (!target) {
      return;
    }
    state.observer = new MutationObserver(function () {
      refreshWindowCounts();
      enhanceSpringboardViews();
    });
    state.observer.observe(target, { childList: true, subtree: true, attributes: true, attributeFilter: ['hidden', 'class'] });
  }

  function init() {
    if (global[INIT_FLAG]) {
      return;
    }
    global[INIT_FLAG] = true;

    injectStyles();
    mountStageStrip();
    mountSpotlight();
    bindGlobalShortcuts();
    startDomObserver();
    enhanceSpringboardViews();
  }

  global.KiraW42StageSpringboard = {
    init: init,
    openSpotlight: openSpotlight,
    closeSpotlight: closeSpotlight,
    toggleSpotlight: toggleSpotlight,
    selectStage: selectStage,
    refreshWindowCounts: refreshWindowCounts,
    enhanceSpringboard: enhanceSpringboardViews
  };

  if (document.readyState === 'loading') {
    document.addEventListener('DOMContentLoaded', init, { once: true });
  } else {
    init();
  }
})(typeof window !== 'undefined' ? window : this);
