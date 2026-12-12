import { KiraWM } from './wm.js';
import { initChrome } from './dock_topbar.js';
import { createHubApp } from './app_hub.js';
import { createTerminalApp } from './app_terminal.js';
import { createSysMonApp } from './app_sysmon.js';
import { createFilesApp } from './app_files.js';
import { createGamingApp } from './app_gaming.js';
import { createSettingsApp } from './app_settings.js';
import { createServicesApp } from './app_services.js';

/**
 * Lightweight fetch wrapper for the kira-shell bridge API.
 */
async function requestJSON(url, options = {}) {
  const { headers = {}, ...rest } = options;
  const response = await fetch(url, {
    ...rest,
    headers: {
      Accept: 'application/json',
      ...headers,
    },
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
    const error = new Error(data?.error || `Request failed (${response.status}): ${url}`);
    error.status = response.status;
    error.payload = data;
    throw error;
  }

  return data;
}

export const api = {
  status() {
    return requestJSON('/api/status');
  },

  security() {
    return requestJSON('/api/security');
  },

  securityCaps() {
    return requestJSON('/api/security/caps');
  },

  securityAuditLog() {
    return requestJSON('/api/security/audit-log');
  },

  sandboxAudit() {
    return requestJSON('/api/sandbox-audit');
  },

  sandboxCheck(profile = 'strict') {
    return requestJSON('/api/sandbox-check?profile=' + encodeURIComponent(profile));
  },

  doctor() {
    return requestJSON('/api/doctor');
  },

  pkgManifest() {
    return requestJSON('/api/pkg-manifest');
  },

  pkgAudit() {
    return requestJSON('/api/pkg-audit');
  },

  health() {
    return requestJSON('/api/health');
  },

  services() {
    return requestJSON('/api/services');
  },

  supervisorUptime() {
    return requestJSON('/api/supervisor/uptime');
  },

  supervisorMetrics() {
    return requestJSON('/api/supervisor/metrics');
  },

  restartService(service) {
    const body =
      typeof service === 'object' && service !== null
        ? service
        : { service: String(service || '') };

    return requestJSON('/api/services/restart', {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify(body),
    });
  },

  stopService(service) {
    const body =
      typeof service === 'object' && service !== null
        ? service
        : { service: String(service || '') };

    return requestJSON('/api/services/stop', {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify(body),
    });
  },

  startService(service) {
    const body =
      typeof service === 'object' && service !== null
        ? service
        : { service: String(service || '') };

    return requestJSON('/api/services/start', {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify(body),
    });
  },

  gamingEnv() {
    return requestJSON('/api/gaming-env');
  },

  gamingReadiness() {
    return requestJSON('/api/gaming/readiness');
  },

  bootInitramfs() {
    return requestJSON('/api/boot/initramfs');
  },

  systemOverview: () => requestJSON('/api/system/overview'),

  bootPlan: () => requestJSON('/api/supervisor/boot-plan'),

  crashList: () => requestJSON('/api/crashes'),

  crashShow: (file) => requestJSON('/api/crashes/show?file=' + encodeURIComponent(file)),

  shaderCache() {
    return requestJSON('/api/shader-cache');
  },

  runPlan(target = 'Cyberpunk2077.exe') {
    const params = new URLSearchParams({ target: String(target) });
    return requestJSON(`/api/run-plan?${params.toString()}`);
  },

  ai(query = '') {
    const params = new URLSearchParams({ q: String(query) });
    return requestJSON(`/api/ai?${params.toString()}`);
  },

  aiTools() {
    return requestJSON('/api/ai/tools');
  },

  aiHealth() {
    return requestJSON('/api/ai/health');
  },

  termPosture: () => requestJSON('/api/terminal/posture'),

  aiIntent: ({ q, tool, context } = {}) =>
    requestJSON(
      '/api/ai?q=' +
        encodeURIComponent(tool ? (tool + (q ? ' ' + q : '')) : (q || '')) +
        (context ? '&ctx=' + encodeURIComponent(JSON.stringify(context)) : '')
    ),

  files(dir = '') {
    const params = new URLSearchParams({ dir: String(dir) });
    return requestJSON(`/api/files?${params.toString()}`);
  },

  inspect(filePath = 'build/kira-ai') {
    const params = new URLSearchParams({ path: String(filePath) });
    return requestJSON(`/api/inspect?${params.toString()}`);
  },

  exec(command, args = []) {
    const body =
      typeof command === 'object' && command !== null
        ? command
        : { cmd: String(command), args: Array.isArray(args) ? args : [] };

    return requestJSON('/api/exec', {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify(body),
    });
  },

  themeMtr() {
    return requestJSON('/api/theme/mtr', { cache: 'no-store' });
  },
};

function createKiraMTRController() {
  let snapshot = null;

  function applyCssProperties(data) {
    if (!data || typeof data !== 'object') return;
    const rootStyle = document.documentElement?.style;
    if (!rootStyle) return;

    const containers = [
      data.css_vars,
      data.cssVars,
      data.css_tokens,
      data.cssTokens,
      data.css_properties,
      data.cssProperties,
      data.properties,
      data.vars,
      data.tokens,
      data.css,
    ];

    for (const source of containers) {
      if (!source || typeof source !== 'object' || Array.isArray(source)) continue;
      for (const [key, value] of Object.entries(source)) {
        if (!key.startsWith('--')) continue;
        if (value === null || value === undefined || typeof value === 'object') continue;
        rootStyle.setProperty(key, String(value));
      }
    }

    for (const [key, value] of Object.entries(data)) {
      if (!key.startsWith('--')) continue;
      if (value === null || value === undefined || typeof value === 'object') continue;
      rootStyle.setProperty(key, String(value));
    }
  }

  return {
    async refresh() {
      const data = await api.themeMtr();
      if (!data || typeof data !== 'object') {
        return null;
      }

      applyCssProperties(data);

      if (data.epoch !== undefined && data.epoch !== null && document.documentElement) {
        document.documentElement.dataset.mtrEpoch = String(data.epoch);
      }

      snapshot = data;
      window.dispatchEvent(new CustomEvent('kira:mtr-updated', { detail: data }));
      return snapshot;
    },

    getSnapshot() {
      return snapshot;
    },
  };
}

export const KiraMTR = createKiraMTRController();
window.KiraMTR = KiraMTR;

function mountElementApp(factory, container, ctx) {
  if (!container) return;
  container.innerHTML = '';
  const el = factory(ctx?.api || api, ctx?.onNotify);
  if (el instanceof Node) {
    container.appendChild(el);
  }
}

/**
 * Balanced, zero-overlap 1920x1080 showcase layout geometry:
 * - Top bar safe zone: >= 44px (0..44px)
 * - Spotlight bar: ~52..98px
 * - Top row windows: y 124..528 (height 404, crisp breathing room below top bar & Spotlight)
 * - Vertical gap: 16px (528..544)
 * - Bottom row windows: y 544..948 (height 404, >= 98px..132px Dock safe clearance above bottom edge)
 * - Horizontal outer margins: 28px; center gutter: 20px (zero overlap)
 */
export const APP_SPECS = [
  {
    id: 'hub',
    title: 'KiraOS Universal Hub',
    icon: 'hub',
    pinned: true,
    defaultBounds: { x: 28, y: 124, width: 912, height: 404 },
    mount: (container, ctx) => mountElementApp(createHubApp, container, ctx),
  },
  {
    id: 'terminal',
    title: 'KiraTerminal (Live)',
    icon: 'terminal',
    pinned: true,
    defaultBounds: { x: 28, y: 544, width: 1032, height: 404 },
    mount: (container, ctx) => mountElementApp(createTerminalApp, container, ctx),
  },
  {
    id: 'sysmon',
    title: 'KiraSystemMonitor',
    icon: 'sysmon',
    pinned: true,
    defaultBounds: { x: 1080, y: 544, width: 812, height: 404 },
    mount: (container, ctx) => mountElementApp(createSysMonApp, container, ctx),
  },
  {
    id: 'files',
    title: 'KiraFiles',
    icon: 'files',
    pinned: true,
    defaultBounds: { x: 960, y: 124, width: 932, height: 404 },
    mount: (container, ctx) => mountElementApp(createFilesApp, container, ctx),
  },
  {
    id: 'gaming',
    title: 'KiraGameCenter',
    icon: 'gaming',
    pinned: true,
    defaultBounds: { x: 72, y: 148, width: 910, height: 780 },
    mount: (container, ctx) => mountElementApp(createGamingApp, container, ctx),
  },
  {
    id: 'settings',
    title: 'KiraSettings',
    icon: 'settings',
    pinned: true,
    defaultBounds: { x: 1002, y: 148, width: 846, height: 780 },
    mount: (container, ctx) => mountElementApp(createSettingsApp, container, ctx),
  },
  {
    id: 'services',
    title: 'KiraServices',
    icon: 'services',
    pinned: true,
    defaultBounds: { x: 28, y: 544, width: 1032, height: 404 },
    mount: (container, ctx) => mountElementApp(createServicesApp, container, ctx),
  },
];

const APPS_VIEW_LAYOUT = [
  { id: 'settings', bounds: { x: 40, y: 124, width: 910, height: 404 } },
  { id: 'sysmon', bounds: { x: 970, y: 124, width: 910, height: 404 } },
  { id: 'services', bounds: { x: 40, y: 544, width: 910, height: 404 } },
  { id: 'gaming', bounds: { x: 970, y: 544, width: 910, height: 404 } },
];

/**
 * Compute zero-overlap startup window bounds respecting >=44px topbar and >=92px Dock clearance.
 * Uses the exact balanced 1920x1080 showcase coordinates on >=1920x1080 viewports, and fits a
 * symmetric zero-overlap 2x2 grid inside wm.getWorkarea() on smaller viewports.
 */
function resolveStartupLayout(entries, wm) {
  const vw = typeof window !== 'undefined' ? window.innerWidth : 1920;
  const vh = typeof window !== 'undefined' ? window.innerHeight : 1080;
  if (vw >= 1920 && vh >= 1080) {
    return entries;
  }
  const workarea = typeof wm?.getWorkarea === 'function'
    ? wm.getWorkarea()
    : { x: 0, y: 44, w: vw, h: Math.max(400, vh - 44 - 108) };
  const padX = 20;
  const padTop = Math.max(workarea.y + 12, 56);
  const padBottom = 16;
  const gapX = 16;
  const gapY = 16;
  const availW = Math.max(660, workarea.w - padX * 2);
  const availH = Math.max(420, workarea.y + workarea.h - padTop - padBottom);
  const colW = Math.floor((availW - gapX) / 2);
  const rowH = Math.floor((availH - gapY) / 2);

  return entries.map((entry, idx) => {
    const col = idx % 2;
    const row = Math.floor(idx / 2);
    const x = workarea.x + padX + col * (colW + gapX);
    const y = padTop + row * (rowH + gapY);
    const width = col === 1 ? Math.max(320, workarea.x + workarea.w - padX - x) : colW;
    const height = row === 1 ? Math.max(200, workarea.y + workarea.h - padBottom - y) : rowH;
    return {
      id: entry.id,
      bounds: { x, y, width, height },
    };
  });
}

async function bootstrap() {
  window.__KIRA_SHELL_READY = false;
  window.__KIRA_API = api;

  const requestedTheme = String(
    window.__KIRA_THEME || new URLSearchParams(location.search).get('theme') || ''
  )
    .trim()
    .toLowerCase();
  if (requestedTheme === 'obsidian' || requestedTheme === 'cobalt') {
    document.documentElement.dataset.theme = requestedTheme;
  } else if (requestedTheme === 'aurora') {
    delete document.documentElement.dataset.theme;
  }

  window.KiraMTR.refresh().catch(() => {});

  const windowLayer = document.getElementById('window-layer');
  const wm = new KiraWM(windowLayer, { api });
  window.__KIRA_WM = wm;

  for (const spec of APP_SPECS) {
    const appDef = {
      id: spec.id,
      title: spec.title,
      icon: spec.icon,
      pinned: spec.pinned,
      defaultBounds: spec.defaultBounds,
      x: spec.defaultBounds.x,
      y: spec.defaultBounds.y,
      w: spec.defaultBounds.width,
      h: spec.defaultBounds.height,
      width: spec.defaultBounds.width,
      height: spec.defaultBounds.height,
      mount: (container, ctx) => spec.mount(container, { api, wm, ...(ctx || {}) }),
      render: (container, ctx) => spec.mount(container, { api, wm, ...(ctx || {}) }),
    };

    if (typeof wm.registerApp === 'function') {
      wm.registerApp(appDef);
    } else if (typeof wm.register === 'function') {
      wm.register(spec.id, appDef);
    }
  }

  const [
    statusResult,
    securityResult,
    securityCapsResult,
    sandboxAuditResult,
    sandboxCheckResult,
    doctorResult,
    pkgManifestResult,
    pkgAuditResult,
    aiHealthResult,
    aiToolsResult,
    supervisorUptimeResult,
    supervisorMetricsResult,
    gamingReadinessResult,
    bootInitramfsResult,
    systemOverviewResult,
    bootPlanResult,
    crashListResult,
  ] = await Promise.allSettled([
    api.status(),
    api.security(),
    api.securityCaps().catch(() => null),
    api.sandboxAudit(),
    api.sandboxCheck().catch(() => null),
    api.doctor().catch(() => null),
    api.pkgManifest().catch(() => null),
    api.pkgAudit().catch(() => null),
    api.aiHealth().catch(() => null),
    api.aiTools().catch(() => null),
    api.supervisorUptime().catch(() => null),
    api.supervisorMetrics().catch(() => null),
    api.gamingReadiness().catch(() => null),
    api.bootInitramfs().catch(() => null),
    api.systemOverview().catch(() => null),
    api.bootPlan().catch(() => null),
    api.crashList().catch(() => null),
  ]);

  const initialData = {
    status: statusResult.status === 'fulfilled' ? statusResult.value : null,
    security: securityResult.status === 'fulfilled' ? securityResult.value : null,
    securityCaps:
      securityCapsResult.status === 'fulfilled' ? securityCapsResult.value : null,
    sandboxAudit:
      sandboxAuditResult.status === 'fulfilled' ? sandboxAuditResult.value : null,
    sandboxCheck:
      sandboxCheckResult.status === 'fulfilled' ? sandboxCheckResult.value : null,
    doctor: doctorResult.status === 'fulfilled' ? doctorResult.value : null,
    pkgManifest:
      pkgManifestResult.status === 'fulfilled' ? pkgManifestResult.value : null,
    pkgAudit: pkgAuditResult.status === 'fulfilled' ? pkgAuditResult.value : null,
    aiHealth: aiHealthResult.status === 'fulfilled' ? aiHealthResult.value : null,
    aiTools: aiToolsResult.status === 'fulfilled' ? aiToolsResult.value : null,
    supervisorUptime:
      supervisorUptimeResult.status === 'fulfilled'
        ? supervisorUptimeResult.value
        : null,
    supervisorMetrics:
      supervisorMetricsResult.status === 'fulfilled'
        ? supervisorMetricsResult.value
        : null,
    gamingReadiness:
      gamingReadinessResult.status === 'fulfilled'
        ? gamingReadinessResult.value
        : null,
    bootInitramfs:
      bootInitramfsResult.status === 'fulfilled' ? bootInitramfsResult.value : null,
    systemOverview:
      systemOverviewResult.status === 'fulfilled' ? systemOverviewResult.value : null,
    bootPlan: bootPlanResult.status === 'fulfilled' ? bootPlanResult.value : null,
    crashList: crashListResult.status === 'fulfilled' ? crashListResult.value : null,
  };
  window.__KIRA_INITIAL_DATA = initialData;

  const chromeInit = initChrome({
    wm,
    api,
    apps: APP_SPECS,
    initialData,
    containers: {
      desktop: document.getElementById('desktop'),
      topbar: document.getElementById('topbar'),
      spotlight: document.getElementById('spotlight-bar'),
      controlCenter: document.getElementById('control-center'),
      dock: document.getElementById('dock-wrap'),
    },
  });
  if (chromeInit && typeof chromeInit.then === 'function') {
    await chromeInit;
  }

  const openWindow = (id, bounds) => {
    if (typeof wm.open === 'function') {
      return wm.open(id, { ...bounds, initialData });
    }
    if (typeof wm.createWindow === 'function') {
      return wm.createWindow({
        id,
        title: APP_SPECS.find((a) => a.id === id)?.title || id,
        x: bounds.x,
        y: bounds.y,
        w: bounds.width,
        h: bounds.height,
      });
    }
    return null;
  };

  window.addEventListener('keydown', (e) => {
    if (!e.altKey || e.ctrlKey || e.metaKey) return;
    let targetId = null;
    if (e.key === '5' || e.code === 'Digit5') {
      targetId = 'gaming';
    } else if (e.key === '6' || e.code === 'Digit6') {
      targetId = 'settings';
    } else if (e.key === '7' || e.code === 'Digit7') {
      targetId = 'services';
    }
    if (!targetId) return;
    const spec = APP_SPECS.find((a) => a.id === targetId);
    if (!spec) return;
    e.preventDefault();
    openWindow(spec.id, spec.defaultBounds);
  });

  const isAppsView =
    window.__KIRA_VIEW === 'apps' ||
    new URLSearchParams(location.search).get('view') === 'apps';

  const defaultStartupEntries = [
    { id: 'hub', bounds: APP_SPECS[0].defaultBounds },
    { id: 'files', bounds: APP_SPECS[3].defaultBounds },
    { id: 'terminal', bounds: APP_SPECS[1].defaultBounds },
    { id: 'sysmon', bounds: APP_SPECS[2].defaultBounds },
  ];
  const startupLayout = resolveStartupLayout(
    isAppsView ? APPS_VIEW_LAYOUT : defaultStartupEntries,
    wm
  );
  await Promise.allSettled(
    startupLayout.map(({ id, bounds }) => openWindow(id, bounds))
  );

  if (window.KiraStageManager && typeof window.KiraStageManager.refreshRail === 'function') {
    window.KiraStageManager.refreshRail();
  }

  window.__KIRA_SHELL_READY = true;
  window.dispatchEvent(
    new CustomEvent('kira:shell-ready', {
      detail: { initialData, view: isAppsView ? 'apps' : 'default' },
    })
  );
}

if (document.readyState === 'loading') {
  document.addEventListener('DOMContentLoaded', () => {
    bootstrap().catch((err) => {
      console.error('[kira-shell] Bootstrap failed:', err);
      window.__KIRA_SHELL_ERROR = String(err?.message || err);
    });
  });
} else {
  bootstrap().catch((err) => {
    console.error('[kira-shell] Bootstrap failed:', err);
    window.__KIRA_SHELL_ERROR = String(err?.message || err);
  });
}
