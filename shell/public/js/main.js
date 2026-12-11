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
 * Balanced, non-overlapping 1920x1080 showcase layout geometry:
 * - Top bar: 0..38px
 * - Spotlight bar: ~48..98px
 * - Control Center (top-right): x ~1560..1896, y ~52..470
 * - Top row windows: y 160..552 (height 392)
 * - Bottom row windows: y 568..962 (height 394, 118px clearance above bottom edge / Dock)
 * - Dock (bottom-center): y ~994..1068
 */
export const APP_SPECS = [
  {
    id: 'hub',
    title: 'KiraOS Universal Hub',
    icon: 'hub',
    pinned: true,
    defaultBounds: { x: 28, y: 160, width: 920, height: 392 },
    mount: (container, ctx) => mountElementApp(createHubApp, container, ctx),
  },
  {
    id: 'terminal',
    title: 'KiraTerminal (Live)',
    icon: 'terminal',
    pinned: true,
    defaultBounds: { x: 28, y: 568, width: 1040, height: 394 },
    mount: (container, ctx) => mountElementApp(createTerminalApp, container, ctx),
  },
  {
    id: 'sysmon',
    title: 'KiraSystemMonitor',
    icon: 'sysmon',
    pinned: true,
    defaultBounds: { x: 1088, y: 568, width: 804, height: 394 },
    mount: (container, ctx) => mountElementApp(createSysMonApp, container, ctx),
  },
  {
    id: 'files',
    title: 'KiraFiles',
    icon: 'files',
    pinned: true,
    defaultBounds: { x: 968, y: 160, width: 924, height: 392 },
    mount: (container, ctx) => mountElementApp(createFilesApp, container, ctx),
  },
  {
    id: 'gaming',
    title: 'KiraGameCenter',
    icon: 'gaming',
    pinned: true,
    defaultBounds: { x: 72, y: 184, width: 920, height: 740 },
    mount: (container, ctx) => mountElementApp(createGamingApp, container, ctx),
  },
  {
    id: 'settings',
    title: 'KiraSettings',
    icon: 'settings',
    pinned: true,
    defaultBounds: { x: 1012, y: 184, width: 836, height: 740 },
    mount: (container, ctx) => mountElementApp(createSettingsApp, container, ctx),
  },
  {
    id: 'services',
    title: 'KiraServices',
    icon: 'services',
    pinned: true,
    defaultBounds: { x: 28, y: 568, width: 1040, height: 394 },
    mount: (container, ctx) => mountElementApp(createServicesApp, container, ctx),
  },
];

const APPS_VIEW_LAYOUT = [
  { id: 'settings', bounds: { x: 56, y: 146, width: 864, height: 396 } },
  { id: 'sysmon', bounds: { x: 968, y: 146, width: 896, height: 396 } },
  { id: 'services', bounds: { x: 56, y: 568, width: 864, height: 386 } },
  { id: 'gaming', bounds: { x: 968, y: 568, width: 896, height: 386 } },
];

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

  if (isAppsView) {
    await Promise.allSettled(
      APPS_VIEW_LAYOUT.map(({ id, bounds }) => openWindow(id, bounds))
    );
  } else {
    await Promise.allSettled([
      openWindow('hub', APP_SPECS[0].defaultBounds),
      openWindow('files', APP_SPECS[3].defaultBounds),
      openWindow('terminal', APP_SPECS[1].defaultBounds),
      openWindow('sysmon', APP_SPECS[2].defaultBounds),
    ]);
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
