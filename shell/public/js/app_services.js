/**
 * KiraOS v0.1.0-alpha — KiraServices
 * Live Daemon & Supervisor Manager for kira-shell
 *
 * Pure ES module:
 *   export function createServicesApp(api) -> HTMLElement (.kira-services-app)
 *   export default createServicesApp
 */

const STYLE_ID = 'kira-services-styles';
const DEFAULT_VERSION = 'KiraOS v0.1.0-alpha';
const AUTO_REFRESH_MS = 6000;
const ACTION_FEEDBACK_MS = 4000;

const SERVICES_STYLES = `
.kira-services-app {
  position: relative;
  display: flex;
  flex-direction: column;
  height: 100%;
  min-height: 0;
  color: var(--text-primary, rgba(244, 247, 255, 0.95));
  font-family: var(--font-sans, 'Inter', system-ui, -apple-system, sans-serif);
  background:
    radial-gradient(ellipse 76% 48% at 10% 0%, rgba(16, 185, 129, 0.10), transparent 62%),
    radial-gradient(ellipse 68% 46% at 90% 4%, rgba(56, 189, 248, 0.11), transparent 64%),
    radial-gradient(ellipse 60% 40% at 50% 100%, rgba(139, 92, 246, 0.08), transparent 70%),
    rgba(9, 13, 24, 0.78);
  overflow: hidden;
  user-select: none;
  box-sizing: border-box;
}

.kira-services-app *,
.kira-services-app *::before,
.kira-services-app *::after {
  box-sizing: border-box;
}

/* --- Header --- */
.ksvc-header {
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 10px;
  padding: 10px 14px;
  background: linear-gradient(180deg, rgba(16, 23, 42, 0.86), rgba(11, 16, 30, 0.70));
  border-bottom: 1px solid var(--glass-border, rgba(255, 255, 255, 0.12));
  flex-shrink: 0;
  flex-wrap: nowrap;
  overflow: hidden;
}

.ksvc-header-left {
  display: flex;
  align-items: center;
  gap: 8px;
  min-width: 0;
  flex: 1 1 auto;
  flex-wrap: nowrap;
  overflow: hidden;
}

.ksvc-brand {
  display: flex;
  align-items: center;
  gap: 9px;
}

.ksvc-logo {
  width: 28px;
  height: 28px;
  border-radius: 8px;
  display: inline-flex;
  align-items: center;
  justify-content: center;
  background: linear-gradient(135deg, rgba(16, 185, 129, 0.24), rgba(56, 189, 248, 0.22));
  border: 1px solid rgba(52, 211, 153, 0.34);
  color: #6ee7b7;
  flex-shrink: 0;
}

.ksvc-title-group {
  display: flex;
  flex-direction: column;
  gap: 1px;
}

.ksvc-title {
  margin: 0;
  font-size: 14px;
  font-weight: 600;
  letter-spacing: -0.015em;
  color: rgba(248, 250, 252, 0.96);
  line-height: 1.2;
}

.ksvc-subtitle {
  font-size: 11px;
  color: rgba(186, 198, 224, 0.76);
  font-family: var(--font-mono, ui-monospace, monospace);
}

.ksvc-meta-pills {
  display: flex;
  align-items: center;
  gap: 6px;
  flex-wrap: nowrap;
  min-width: 0;
  overflow: hidden;
}

.ksvc-badge {
  display: inline-flex;
  align-items: center;
  gap: 5px;
  padding: 2.5px 8px;
  border-radius: 999px;
  font-size: 10.5px;
  font-weight: 600;
  letter-spacing: 0.015em;
  border: 1px solid rgba(255, 255, 255, 0.14);
  background: rgba(255, 255, 255, 0.06);
  color: rgba(226, 232, 240, 0.92);
  white-space: nowrap;
  flex-shrink: 0;
}

.kira-doctor-pill {
  font-family: var(--font-mono, ui-monospace, monospace);
  font-size: 10.5px;
  padding: 2.5px 8px;
  border-radius: 999px;
  white-space: nowrap;
  overflow: hidden;
  text-overflow: ellipsis;
  max-width: 245px;
  flex-shrink: 1;
  min-width: 0;
}

.kira-doctor-pill--pass {
  background: rgba(16, 185, 129, 0.15);
  border-color: rgba(52, 211, 153, 0.42);
  color: #6ee7b7;
}

.kira-doctor-pill--warn {
  background: rgba(245, 158, 11, 0.16);
  border-color: rgba(251, 191, 36, 0.42);
  color: #fcd34d;
}

.kira-doctor-pill--fail {
  background: rgba(244, 63, 94, 0.16);
  border-color: rgba(251, 113, 133, 0.44);
  color: #fda4af;
}

.kira-doctor-pill--loading {
  background: rgba(148, 163, 184, 0.12);
  border-color: rgba(148, 163, 184, 0.28);
  color: #cbd5e1;
}

.kira-store-audit-pill {
  font-family: var(--font-mono, ui-monospace, monospace);
  font-size: 10.5px;
  padding: 2.5px 8px;
  border-radius: 999px;
  white-space: nowrap;
  overflow: hidden;
  text-overflow: ellipsis;
  max-width: 175px;
  flex-shrink: 1;
  min-width: 0;
}

.kira-store-audit-pill--pass {
  background: rgba(16, 185, 129, 0.15);
  border-color: rgba(52, 211, 153, 0.42);
  color: #6ee7b7;
}

.kira-store-audit-pill--warn {
  background: rgba(245, 158, 11, 0.16);
  border-color: rgba(251, 191, 36, 0.42);
  color: #fcd34d;
}

.kira-store-audit-pill--loading {
  background: rgba(148, 163, 184, 0.12);
  border-color: rgba(148, 163, 184, 0.28);
  color: #cbd5e1;
}

.ksvc-badge--pid {
  font-family: var(--font-mono, ui-monospace, monospace);
  background: rgba(15, 23, 42, 0.72);
  border-color: rgba(148, 163, 184, 0.28);
  color: #cbd5e1;
  max-width: 240px;
  flex-shrink: 1;
  min-width: 0;
  overflow: hidden;
  text-overflow: ellipsis;
}

.ksvc-badge--supervisor {
  background: rgba(16, 185, 129, 0.16);
  border-color: rgba(52, 211, 153, 0.42);
  color: #6ee7b7;
}

.ksvc-badge--standalone {
  background: rgba(245, 158, 11, 0.16);
  border-color: rgba(251, 191, 36, 0.42);
  color: #fcd34d;
}

.ksvc-dot {
  width: 6px;
  height: 6px;
  border-radius: 50%;
  background: currentColor;
  box-shadow: 0 0 8px currentColor;
  flex-shrink: 0;
}

.ksvc-header-right {
  display: flex;
  align-items: center;
  gap: 8px;
  flex-shrink: 0;
}

.ksvc-summary {
  font-size: 11px;
  color: rgba(186, 198, 224, 0.78);
  font-family: var(--font-mono, ui-monospace, monospace);
  white-space: nowrap;
}

.ksvc-btn {
  display: inline-flex;
  align-items: center;
  justify-content: center;
  gap: 6px;
  padding: 5px 11px;
  border-radius: 8px;
  border: 1px solid rgba(255, 255, 255, 0.15);
  background: rgba(255, 255, 255, 0.07);
  color: rgba(244, 247, 255, 0.94);
  font-family: inherit;
  font-size: 12px;
  font-weight: 500;
  cursor: pointer;
  transition: background 140ms ease, border-color 140ms ease, transform 100ms ease, opacity 140ms ease;
}

.ksvc-btn:hover:not(:disabled) {
  background: rgba(56, 189, 248, 0.18);
  border-color: rgba(56, 189, 248, 0.45);
}

.ksvc-btn:active:not(:disabled) {
  transform: translateY(1px);
}

.ksvc-btn:disabled {
  opacity: 0.5;
  cursor: not-allowed;
}

.ksvc-action-group {
  display: inline-flex;
  align-items: center;
  justify-content: flex-end;
  gap: 4px;
  flex-wrap: nowrap;
}

.ksvc-btn--stop,
.ksvc-btn--start,
.ksvc-btn--restart {
  padding: 3px 7px;
  font-size: 10.5px;
  font-weight: 600;
  line-height: 1.25;
  border-radius: 6px;
  white-space: nowrap;
}

.ksvc-btn--stop {
  background: rgba(244, 63, 94, 0.13);
  border-color: rgba(251, 113, 133, 0.36);
  color: #fda4af;
}

.ksvc-btn--stop:hover:not(:disabled) {
  background: rgba(244, 63, 94, 0.25);
  border-color: rgba(251, 113, 133, 0.64);
  color: #fff1f2;
}

.ksvc-btn--start {
  background: rgba(16, 185, 129, 0.13);
  border-color: rgba(52, 211, 153, 0.36);
  color: #6ee7b7;
}

.ksvc-btn--start:hover:not(:disabled) {
  background: rgba(16, 185, 129, 0.25);
  border-color: rgba(52, 211, 153, 0.64);
  color: #ecfdf5;
}

.ksvc-btn--restart {
  background: rgba(56, 189, 248, 0.12);
  border-color: rgba(56, 189, 248, 0.32);
  color: #bae6fd;
}

.ksvc-btn--restart:hover:not(:disabled) {
  background: rgba(56, 189, 248, 0.24);
  border-color: rgba(125, 211, 252, 0.62);
  color: #f0f9ff;
}

.ksvc-spin {
  display: inline-block;
  animation: ksvc-rotate 0.85s linear infinite;
}

@keyframes ksvc-rotate {
  from { transform: rotate(0deg); }
  to { transform: rotate(360deg); }
}

/* --- Inline Alert / Toast Strip --- */
.ksvc-notice {
  display: none;
  align-items: center;
  justify-content: space-between;
  gap: 10px;
  padding: 7px 16px;
  font-size: 12px;
  border-bottom: 1px solid rgba(255, 255, 255, 0.09);
  flex-shrink: 0;
}

.ksvc-notice.is-visible {
  display: flex;
}

.ksvc-notice--info {
  background: rgba(56, 189, 248, 0.12);
  color: #bae6fd;
}

.ksvc-notice--success {
  background: rgba(16, 185, 129, 0.14);
  color: #a7f3d0;
}

.ksvc-notice--warning {
  background: rgba(245, 158, 11, 0.14);
  color: #fde68a;
}

.ksvc-notice--error {
  background: rgba(244, 63, 94, 0.16);
  color: #fecdd3;
}

.ksvc-notice-dismiss {
  background: transparent;
  border: none;
  color: inherit;
  opacity: 0.75;
  cursor: pointer;
  font-size: 14px;
  line-height: 1;
  padding: 0 4px;
}

.ksvc-notice-dismiss:hover {
  opacity: 1;
}

/* --- Service Table --- */
.ksvc-body {
  flex: 1 1 auto;
  min-height: 0;
  overflow: auto;
  padding: 12px 16px;
}

.ksvc-table-card {
  border-radius: 12px;
  border: 1px solid var(--glass-border, rgba(255, 255, 255, 0.12));
  background: rgba(13, 18, 32, 0.62);
  box-shadow: inset 0 1px 0 rgba(255, 255, 255, 0.07);
  overflow: hidden;
}

.ksvc-table {
  width: 100%;
  border-collapse: collapse;
  font-size: 12.5px;
}

.ksvc-table thead th {
  text-align: left;
  padding: 9px 12px;
  font-size: 10.5px;
  font-weight: 600;
  text-transform: uppercase;
  letter-spacing: 0.06em;
  color: rgba(168, 182, 210, 0.78);
  background: rgba(255, 255, 255, 0.035);
  border-bottom: 1px solid rgba(255, 255, 255, 0.09);
  white-space: nowrap;
}

.ksvc-table thead th.ksvc-col-num,
.ksvc-table tbody td.ksvc-col-num {
  text-align: right;
  font-family: var(--font-mono, ui-monospace, monospace);
}

.ksvc-table thead th.ksvc-col-action,
.ksvc-table tbody td.ksvc-col-action {
  text-align: right;
  width: 184px;
  white-space: nowrap;
}

.ksvc-table tbody tr {
  border-bottom: 1px solid rgba(255, 255, 255, 0.06);
  transition: background 120ms ease;
}

.ksvc-table tbody tr:last-child {
  border-bottom: none;
}

.ksvc-table tbody tr:hover {
  background: rgba(255, 255, 255, 0.04);
}

.ksvc-table tbody td {
  padding: 9px 12px;
  vertical-align: middle;
  color: rgba(236, 241, 252, 0.92);
}

.ksvc-svc-name {
  display: inline-flex;
  align-items: center;
  gap: 6px;
  font-weight: 600;
  color: rgba(248, 250, 252, 0.96);
}

.ksvc-critical-tag {
  font-size: 9.5px;
  font-weight: 600;
  text-transform: uppercase;
  letter-spacing: 0.05em;
  padding: 1px 5px;
  border-radius: 4px;
  background: rgba(139, 92, 246, 0.18);
  border: 1px solid rgba(167, 139, 250, 0.34);
  color: #ddd6fe;
}

.ksvc-binary {
  font-family: var(--font-mono, ui-monospace, monospace);
  font-size: 11.5px;
  color: rgba(186, 198, 224, 0.82);
  max-width: 210px;
  overflow: hidden;
  text-overflow: ellipsis;
  white-space: nowrap;
}

.ksvc-status-pill {
  display: inline-flex;
  align-items: center;
  gap: 5px;
  padding: 2.5px 8px;
  border-radius: 999px;
  font-size: 11px;
  font-weight: 600;
  letter-spacing: 0.015em;
  text-transform: lowercase;
  border: 1px solid transparent;
  white-space: nowrap;
}

.ksvc-status-pill--running {
  background: rgba(16, 185, 129, 0.16);
  border-color: rgba(52, 211, 153, 0.42);
  color: #34d399;
}

.ksvc-status-pill--standby {
  background: rgba(245, 158, 11, 0.16);
  border-color: rgba(251, 191, 36, 0.42);
  color: #fbbf24;
}

.ksvc-status-pill--backoff {
  background: rgba(251, 146, 60, 0.16);
  border-color: rgba(251, 146, 60, 0.42);
  color: #fdba74;
}

.ksvc-status-pill--stopped,
.ksvc-status-pill--halted {
  background: rgba(244, 63, 94, 0.16);
  border-color: rgba(251, 113, 133, 0.42);
  color: #fda4af;
}

.ksvc-unmanaged {
  font-size: 11px;
  color: rgba(148, 163, 184, 0.65);
  font-style: italic;
}

.ksvc-empty {
  padding: 28px 16px;
  text-align: center;
  color: rgba(186, 198, 224, 0.72);
  font-size: 12.5px;
}

/* --- Compact Bottom Strip: KiraMCP v2 Tools --- */
.ksvc-mcp-strip {
  display: flex;
  flex-direction: column;
  gap: 5px;
  padding: 6px 14px;
  background: linear-gradient(180deg, rgba(11, 16, 30, 0.78), rgba(8, 12, 24, 0.92));
  border-top: 1px solid var(--glass-border, rgba(255, 255, 255, 0.12));
  flex-shrink: 0;
  min-height: 36px;
  width: 100%;
  max-width: 100%;
  overflow: hidden;
}

.ksvc-mcp-row {
  display: flex;
  align-items: flex-start;
  gap: 8px 10px;
  width: 100%;
  min-width: 0;
}

.ksvc-mcp-label {
  display: inline-flex;
  align-items: center;
  gap: 6px;
  padding-top: 2px;
  font-size: 11px;
  font-weight: 600;
  color: rgba(226, 232, 240, 0.92);
  white-space: nowrap;
  flex-shrink: 0;
}

.ksvc-mcp-count {
  font-family: var(--font-mono, ui-monospace, monospace);
  font-size: 10px;
  padding: 1px 6px;
  border-radius: 999px;
  background: rgba(56, 189, 248, 0.14);
  border: 1px solid rgba(56, 189, 248, 0.34);
  color: #7dd3fc;
}

.ksvc-mcp-dot {
  width: 6px;
  height: 6px;
  border-radius: 50%;
  background: #34d399;
  box-shadow: 0 0 8px rgba(52, 211, 153, 0.8);
}

.ksvc-mcp-dot--offline {
  background: #fbbf24;
  box-shadow: 0 0 8px rgba(251, 191, 36, 0.7);
}

.ksvc-mcp-tools {
  display: flex;
  flex-wrap: wrap;
  align-items: center;
  align-content: flex-start;
  gap: 3px 4px;
  overflow-x: hidden;
  overflow-y: auto;
  max-height: 76px;
  min-width: 0;
  flex: 1 1 0%;
  scrollbar-width: thin;
}

.ksvc-tool-chip,
.kira-mcp-pill-interactive {
  display: inline-flex;
  align-items: center;
  gap: 4px;
  padding: 2px 6px;
  border-radius: 5px;
  font-family: var(--font-mono, ui-monospace, monospace);
  font-size: 10px;
  line-height: 1.3;
  color: rgba(224, 242, 254, 0.92);
  background: rgba(255, 255, 255, 0.055);
  border: 1px solid rgba(255, 255, 255, 0.11);
  white-space: nowrap;
  max-width: 100%;
  overflow: hidden;
  text-overflow: ellipsis;
  flex-shrink: 0;
  cursor: pointer;
  appearance: none;
  -webkit-appearance: none;
  transition: background 120ms ease, border-color 120ms ease, color 120ms ease, transform 90ms ease;
}

.ksvc-tool-chip:hover,
.kira-mcp-pill-interactive:hover {
  background: rgba(56, 189, 248, 0.18);
  border-color: rgba(56, 189, 248, 0.45);
  color: #f0f9ff;
}

.kira-mcp-pill-interactive:focus-visible {
  outline: 1.5px solid rgba(56, 189, 248, 0.8);
  outline-offset: 1px;
}

.kira-mcp-pill-interactive:active {
  transform: translateY(0.5px);
}

.kira-mcp-pill-interactive.is-active {
  background: rgba(16, 185, 129, 0.20);
  border-color: rgba(52, 211, 153, 0.55);
  color: #a7f3d0;
}

.kira-mcp-pill-interactive.is-loading {
  background: rgba(56, 189, 248, 0.22);
  border-color: rgba(125, 211, 252, 0.62);
  color: #e0f2fe;
}

.ksvc-mcp-empty {
  font-size: 11px;
  line-height: 1.5;
  color: rgba(148, 163, 184, 0.75);
  white-space: nowrap;
}

/* --- Compact Inline Live IPC Result Bar --- */
.kira-mcp-live-bar {
  display: flex;
  align-items: center;
  gap: 8px;
  width: 100%;
  min-width: 0;
  height: 24px;
  padding: 0 9px;
  border-radius: 6px;
  background: rgba(15, 23, 42, 0.82);
  border: 1px solid rgba(56, 189, 248, 0.22);
  font-family: var(--font-mono, ui-monospace, monospace);
  font-size: 10.5px;
  line-height: 1;
  color: rgba(226, 232, 240, 0.92);
  overflow: hidden;
  flex-shrink: 0;
}

.kira-mcp-live-bar.is-idle {
  border-color: rgba(255, 255, 255, 0.08);
  background: rgba(15, 23, 42, 0.52);
  color: rgba(148, 163, 184, 0.78);
}

.kira-mcp-live-bar.is-ok {
  border-color: rgba(52, 211, 153, 0.34);
  background: rgba(6, 78, 59, 0.22);
}

.kira-mcp-live-bar.is-error {
  border-color: rgba(251, 113, 133, 0.42);
  background: rgba(136, 19, 55, 0.24);
  color: #fecdd3;
}

.kira-mcp-live-tag {
  display: inline-flex;
  align-items: center;
  padding: 1px 6px;
  border-radius: 4px;
  font-size: 10px;
  font-weight: 600;
  background: rgba(56, 189, 248, 0.16);
  border: 1px solid rgba(56, 189, 248, 0.32);
  color: #7dd3fc;
  white-space: nowrap;
  flex-shrink: 0;
}

.kira-mcp-live-bar.is-ok .kira-mcp-live-tag {
  background: rgba(16, 185, 129, 0.18);
  border-color: rgba(52, 211, 153, 0.38);
  color: #6ee7b7;
}

.kira-mcp-live-bar.is-error .kira-mcp-live-tag {
  background: rgba(244, 63, 94, 0.2);
  border-color: rgba(251, 113, 133, 0.42);
  color: #fda4af;
}

.kira-mcp-live-text {
  flex: 1 1 auto;
  min-width: 0;
  overflow: hidden;
  text-overflow: ellipsis;
  white-space: nowrap;
  user-select: text;
}

.kira-mcp-live-meta {
  font-size: 9.5px;
  color: rgba(148, 163, 184, 0.8);
  white-space: nowrap;
  flex-shrink: 0;
}

.ksvc-action-feedback {
  display: none;
  align-items: center;
  gap: 5px;
  padding: 1px 7px;
  border-radius: 4px;
  font-family: var(--font-mono, ui-monospace, monospace);
  font-size: 10px;
  font-weight: 600;
  line-height: 1.2;
  white-space: nowrap;
  overflow: hidden;
  text-overflow: ellipsis;
  max-width: 55%;
  flex-shrink: 0;
  border: 1px solid transparent;
}

.ksvc-action-feedback.is-visible {
  display: inline-flex;
}

.ksvc-action-feedback--ok {
  background: rgba(16, 185, 129, 0.18);
  border-color: rgba(52, 211, 153, 0.40);
  color: #6ee7b7;
}

.ksvc-action-feedback--warn {
  background: rgba(245, 158, 11, 0.18);
  border-color: rgba(251, 191, 36, 0.42);
  color: #fcd34d;
}

.ksvc-action-feedback--error {
  background: rgba(244, 63, 94, 0.18);
  border-color: rgba(251, 113, 133, 0.44);
  color: #fda4af;
}

.ksvc-footer-telemetry {
  display: inline-flex;
  align-items: center;
  gap: 5px;
  flex-shrink: 0;
  margin-left: auto;
}

.ksvc-footer-pill {
  display: inline-flex;
  align-items: center;
  padding: 1px 6px;
  border-radius: 4px;
  font-family: var(--font-mono, ui-monospace, monospace);
  font-size: 10px;
  font-weight: 600;
  line-height: 1.2;
  white-space: nowrap;
  flex-shrink: 0;
  border: 1px solid rgba(148, 163, 184, 0.28);
  background: rgba(148, 163, 184, 0.12);
  color: rgba(226, 232, 240, 0.9);
}

.ksvc-footer-pill--dag {
  background: rgba(56, 189, 248, 0.14);
  border-color: rgba(56, 189, 248, 0.34);
  color: #7dd3fc;
}

.ksvc-footer-pill--ok {
  background: rgba(16, 185, 129, 0.14);
  border-color: rgba(52, 211, 153, 0.34);
  color: #6ee7b7;
}

.ksvc-footer-pill--warn {
  background: rgba(245, 158, 11, 0.18);
  border-color: rgba(251, 191, 36, 0.44);
  color: #fcd34d;
}
`;

function injectStyles() {
  if (typeof document === 'undefined') return;
  if (document.getElementById(STYLE_ID)) return;
  const style = document.createElement('style');
  style.id = STYLE_ID;
  style.textContent = SERVICES_STYLES;
  document.head.appendChild(style);
}

function el(tag, className, textContent) {
  const node = document.createElement(tag);
  if (className) node.className = className;
  if (textContent !== undefined && textContent !== null) {
    node.textContent = String(textContent);
  }
  return node;
}

function createRefreshIcon(spinning = false) {
  const ns = 'http://www.w3.org/2000/svg';
  const svg = document.createElementNS(ns, 'svg');
  svg.setAttribute('width', '13');
  svg.setAttribute('height', '13');
  svg.setAttribute('viewBox', '0 0 24 24');
  svg.setAttribute('fill', 'none');
  svg.setAttribute('stroke', 'currentColor');
  svg.setAttribute('stroke-width', '2.1');
  svg.setAttribute('stroke-linecap', 'round');
  svg.setAttribute('stroke-linejoin', 'round');
  if (spinning) svg.classList.add('ksvc-spin');

  const path1 = document.createElementNS(ns, 'path');
  path1.setAttribute('d', 'M21 12a9 9 0 1 1-2.64-6.36');
  const path2 = document.createElementNS(ns, 'polyline');
  path2.setAttribute('points', '21 3 21 9 15 9');
  svg.appendChild(path1);
  svg.appendChild(path2);
  return svg;
}

function createSupervisorIcon() {
  const ns = 'http://www.w3.org/2000/svg';
  const svg = document.createElementNS(ns, 'svg');
  svg.setAttribute('width', '15');
  svg.setAttribute('height', '15');
  svg.setAttribute('viewBox', '0 0 24 24');
  svg.setAttribute('fill', 'none');
  svg.setAttribute('stroke', 'currentColor');
  svg.setAttribute('stroke-width', '2');
  svg.setAttribute('stroke-linecap', 'round');
  svg.setAttribute('stroke-linejoin', 'round');

  const r1 = document.createElementNS(ns, 'rect');
  r1.setAttribute('x', '3');
  r1.setAttribute('y', '4');
  r1.setAttribute('width', '18');
  r1.setAttribute('height', '6');
  r1.setAttribute('rx', '2');

  const r2 = document.createElementNS(ns, 'rect');
  r2.setAttribute('x', '3');
  r2.setAttribute('y', '14');
  r2.setAttribute('width', '18');
  r2.setAttribute('height', '6');
  r2.setAttribute('rx', '2');

  const c1 = document.createElementNS(ns, 'circle');
  c1.setAttribute('cx', '7');
  c1.setAttribute('cy', '7');
  c1.setAttribute('r', '1');

  const c2 = document.createElementNS(ns, 'circle');
  c2.setAttribute('cx', '7');
  c2.setAttribute('cy', '17');
  c2.setAttribute('r', '1');

  svg.appendChild(r1);
  svg.appendChild(r2);
  svg.appendChild(c1);
  svg.appendChild(c2);
  return svg;
}

async function fetchJsonFallback(url, options = {}) {
  const res = await fetch(url, {
    headers: {
      Accept: 'application/json',
      ...(options.headers || {}),
    },
    ...options,
  });
  const text = await res.text();
  let data = {};
  if (text) {
    try {
      data = JSON.parse(text);
    } catch {
      data = { raw: text };
    }
  }
  if (!res.ok) {
    const err = new Error(data?.error || `HTTP ${res.status} (${url})`);
    err.status = res.status;
    err.payload = data;
    throw err;
  }
  return data;
}

function resolveActionHttpStatus(errOrResult) {
  const rawStatus =
    errOrResult?.status ??
    errOrResult?.statusCode ??
    errOrResult?.payload?.status ??
    errOrResult?.response?.status;
  const numStatus = Number(rawStatus);
  if (Number.isFinite(numStatus) && numStatus > 0) {
    return numStatus;
  }
  const msg = String(errOrResult?.message || errOrResult?.error || '');
  if (/(?:HTTP\s+|\(|status\s*[:=]?\s*)401\b/i.test(msg)) return 401;
  if (/(?:HTTP\s+|\(|status\s*[:=]?\s*)429\b/i.test(msg)) return 429;
  return null;
}

async function callServicesApi(api) {
  if (api && typeof api.services === 'function') {
    return api.services();
  }
  return fetchJsonFallback('/api/services');
}

async function callRestartServiceApi(api, name) {
  if (api && typeof api.restartService === 'function') {
    return api.restartService(name);
  }
  return fetchJsonFallback('/api/services/restart', {
    method: 'POST',
    headers: { 'Content-Type': 'application/json' },
    body: JSON.stringify({ service: String(name), name: String(name) }),
  });
}

async function callStopServiceApi(api, name) {
  if (api && typeof api.stopService === 'function') {
    return api.stopService(name);
  }
  return fetchJsonFallback('/api/services/stop', {
    method: 'POST',
    headers: { 'Content-Type': 'application/json' },
    body: JSON.stringify({ service: String(name), name: String(name) }),
  });
}

async function callStartServiceApi(api, name) {
  if (api && typeof api.startService === 'function') {
    return api.startService(name);
  }
  return fetchJsonFallback('/api/services/start', {
    method: 'POST',
    headers: { 'Content-Type': 'application/json' },
    body: JSON.stringify({ service: String(name), name: String(name) }),
  });
}

function getInitialDoctorData() {
  if (typeof window !== 'undefined' && window.__KIRA_INITIAL_DATA?.doctor) {
    return window.__KIRA_INITIAL_DATA.doctor;
  }
  return null;
}

async function callDoctorApi(api) {
  if (api && typeof api.doctor === 'function') {
    return api.doctor();
  }
  const initial = getInitialDoctorData();
  if (initial) {
    return initial;
  }
  return fetchJsonFallback('/api/doctor');
}

function normalizeDoctorPayload(raw) {
  if (!raw || typeof raw !== 'object') return null;
  const src = raw.data && typeof raw.data === 'object' ? raw.data : raw;
  if (src.ok === false && !src.status) {
    return {
      status: 'FAIL',
      wxClean: false,
      wxViolations: null,
      vulkanCount: null,
      kptrRestrict: null,
      unprivilegedBpfDisabled: null,
      error: String(src.error || 'Doctor unavailable'),
    };
  }
  const statusRaw = String(src.status || (src.ok === false ? 'FAIL' : 'PASS')).trim().toUpperCase();
  const wxViolationsRaw = src.wx_violations ?? src.wxViolations;
  const wxViolations = Number.isFinite(Number(wxViolationsRaw)) ? Number(wxViolationsRaw) : 0;
  const wxClean = typeof src.wx_clean === 'boolean'
    ? src.wx_clean
    : typeof src.wxClean === 'boolean'
      ? src.wxClean
      : wxViolations === 0;
  const vulkanRaw = src.vulkan_count ?? src.vulkanCount ?? src.icd_count ?? src.icdCount;
  const vulkanNum = Number(vulkanRaw);
  const vulkanCount = Number.isFinite(vulkanNum) && vulkanNum >= 0 ? vulkanNum : null;

  return {
    status: statusRaw || 'PASS',
    wxClean,
    wxViolations,
    vulkanCount,
    kptrRestrict: src.kptr_restrict ?? src.kptrRestrict ?? null,
    unprivilegedBpfDisabled: src.unprivileged_bpf_disabled ?? src.unprivilegedBpfDisabled ?? null,
    error: src.error ? String(src.error) : null,
  };
}

function formatDoctorPill(doctor) {
  if (!doctor) {
    return {
      tone: 'loading',
      label: 'Doctor: …',
      title: 'Checking KiraOS system doctor telemetry…',
    };
  }
  const parts = [`Doctor: ${doctor.status}`];
  if (doctor.wxClean === true) {
    parts.push('W^X');
  } else if (doctor.wxClean === false) {
    parts.push(
      Number.isFinite(doctor.wxViolations) && doctor.wxViolations > 0
        ? `W^X:${doctor.wxViolations}`
        : 'W^X!'
    );
  }
  if (doctor.vulkanCount !== null && Number.isFinite(doctor.vulkanCount)) {
    parts.push(`${doctor.vulkanCount} ICD${doctor.vulkanCount === 1 ? '' : 's'}`);
  }

  let tone = 'pass';
  if (doctor.status === 'FAIL' || doctor.status === 'ERROR') {
    tone = 'fail';
  } else if (doctor.status !== 'PASS' || doctor.wxClean === false) {
    tone = 'warn';
  }

  const details = [`KiraOS Doctor: ${doctor.status}`];
  if (doctor.wxClean !== null) {
    details.push(doctor.wxClean ? 'W^X clean (0 violations)' : `W^X violations: ${doctor.wxViolations ?? '?'}`);
  }
  if (doctor.vulkanCount !== null) {
    details.push(`${doctor.vulkanCount} Vulkan ICD${doctor.vulkanCount === 1 ? '' : 's'}`);
  }
  if (doctor.kptrRestrict !== null) {
    details.push(`kptr_restrict=${doctor.kptrRestrict}`);
  }
  if (doctor.unprivilegedBpfDisabled !== null) {
    details.push(`bpf_disabled=${doctor.unprivilegedBpfDisabled}`);
  }
  if (doctor.error) {
    details.push(doctor.error);
  }

  return {
    tone,
    label: parts.join(' · '),
    title: details.join(' | '),
  };
}

function getInitialPkgAuditData() {
  if (typeof window !== 'undefined' && window.__KIRA_INITIAL_DATA?.pkgAudit) {
    return window.__KIRA_INITIAL_DATA.pkgAudit;
  }
  return null;
}

async function callPkgAuditApi(api) {
  if (api && typeof api.pkgAudit === 'function') {
    return api.pkgAudit();
  }
  const initial = getInitialPkgAuditData();
  if (initial) {
    return initial;
  }
  return fetchJsonFallback('/api/pkg-audit');
}

function normalizePkgAuditPayload(raw) {
  if (!raw || typeof raw !== 'object') return null;
  const src = raw.data && typeof raw.data === 'object' ? raw.data : raw;
  const checkedNum = Number(src.checked);
  const passedNum = Number(src.passed);
  const failedNum = Number(src.failed);
  const checked = Number.isFinite(checkedNum) && checkedNum >= 0 ? checkedNum : null;
  const passed = Number.isFinite(passedNum) && passedNum >= 0 ? passedNum : null;
  const failed = Number.isFinite(failedNum) && failedNum >= 0 ? failedNum : null;
  const issues = Array.isArray(src.issues) ? src.issues.map((item) => String(item)) : [];
  const statusRaw = typeof src.status === 'string' ? src.status.trim().toUpperCase() : '';
  const isPass =
    src.ok === true &&
    (failed === null || failed === 0) &&
    issues.length === 0 &&
    (!statusRaw || statusRaw === 'PASS' || statusRaw === 'OK');

  return {
    ok: isPass,
    status: isPass ? 'PASS' : 'WARN',
    checked,
    passed,
    failed,
    storeMode: src.store_mode ?? src.storeMode ?? null,
    issues,
    error: src.error ? String(src.error) : null,
  };
}

function formatPkgAuditPill(audit) {
  if (!audit) {
    return {
      tone: 'loading',
      label: 'Store Audit: …',
      title: 'Checking KiraOS package store integrity…',
    };
  }
  const isPass = audit.ok === true && audit.status === 'PASS';
  const tone = isPass ? 'pass' : 'warn';
  const label = isPass ? 'Store Audit: PASS' : 'Store Audit: WARN';

  const details = [`KiraOS Store Audit: ${audit.status}`];
  if (audit.checked !== null) {
    details.push(`checked=${audit.checked}`);
  }
  if (audit.passed !== null) {
    details.push(`passed=${audit.passed}`);
  }
  if (audit.failed !== null) {
    details.push(`failed=${audit.failed}`);
  }
  if (audit.storeMode) {
    details.push(`mode=${audit.storeMode}`);
  }
  if (audit.issues && audit.issues.length > 0) {
    details.push(`issues=${audit.issues.length}: ${audit.issues[0]}`);
  } else if (audit.error) {
    details.push(audit.error);
  }

  return {
    tone,
    label,
    title: details.join(' | '),
  };
}

function getInitialSupervisorUptimeData() {
  if (typeof window !== 'undefined' && window.__KIRA_INITIAL_DATA?.supervisorUptime) {
    return window.__KIRA_INITIAL_DATA.supervisorUptime;
  }
  return null;
}

async function callSupervisorUptimeApi(api) {
  if (typeof api?.supervisorUptime === 'function') {
    return api.supervisorUptime();
  }
  return fetchJsonFallback('/api/supervisor/uptime');
}

function normalizeSupervisorUptimePayload(raw) {
  if (!raw || typeof raw !== 'object') return null;
  const src = raw.data && typeof raw.data === 'object' ? raw.data : raw;
  if (
    src.ok === false &&
    src.uptime_sec == null &&
    src.uptimeSec == null &&
    src.uptimeSeconds == null &&
    src.uptime_ms == null &&
    src.uptimeMs == null
  ) {
    return null;
  }

  let uptimeSec = null;
  const secCandidate = src.uptime_sec ?? src.uptimeSec ?? src.uptimeSeconds;
  if (secCandidate !== undefined && secCandidate !== null && secCandidate !== '') {
    const secNum = Number(secCandidate);
    if (Number.isFinite(secNum) && secNum >= 0) {
      uptimeSec = Math.floor(secNum);
    }
  } else {
    const msCandidate = src.uptime_ms ?? src.uptimeMs;
    if (msCandidate !== undefined && msCandidate !== null && msCandidate !== '') {
      const msNum = Number(msCandidate);
      if (Number.isFinite(msNum) && msNum >= 0) {
        uptimeSec = Math.floor(msNum / 1000);
      }
    }
  }

  const pidCandidate = src.pid ?? src.supervisor_pid ?? src.supervisorPid;
  const pidNum = Number(pidCandidate);
  const pid = Number.isFinite(pidNum) && pidNum > 0 ? pidNum : null;

  const managedCandidate = src.managed_count ?? src.managedCount;
  const managedNum = Number(managedCandidate);
  const managedCount = Number.isFinite(managedNum) && managedNum >= 0 ? managedNum : null;

  const runningCandidate = src.running_count ?? src.runningCount;
  const runningNum = Number(runningCandidate);
  const runningCount = Number.isFinite(runningNum) && runningNum >= 0 ? runningNum : null;

  const restartsCandidate = src.total_restarts ?? src.totalRestarts;
  const restartsNum = Number(restartsCandidate);
  const totalRestarts = Number.isFinite(restartsNum) && restartsNum >= 0 ? restartsNum : null;

  if (uptimeSec === null && pid === null) {
    return null;
  }

  return {
    ok: src.ok !== false,
    pid,
    uptimeSec,
    managedCount,
    runningCount,
    totalRestarts,
  };
}

function getInitialSupervisorMetricsData() {
  if (typeof window !== 'undefined' && window.__KIRA_INITIAL_DATA?.supervisorMetrics) {
    return window.__KIRA_INITIAL_DATA.supervisorMetrics;
  }
  return null;
}

async function callSupervisorMetricsApi(api) {
  if (typeof api?.supervisorMetrics === 'function') {
    return api.supervisorMetrics();
  }
  return fetchJsonFallback('/api/supervisor/metrics');
}

function normalizeSupervisorMetricsPayload(raw) {
  if (!raw || typeof raw !== 'object') return null;
  const src = raw.data && typeof raw.data === 'object' ? raw.data : raw;
  if (
    src.ok === false &&
    src.uptime_sec == null &&
    src.uptimeSec == null &&
    src.uptimeSeconds == null &&
    src.total_restarts == null &&
    src.totalRestarts == null
  ) {
    return null;
  }

  let uptimeSec = null;
  const secCandidate = src.uptime_sec ?? src.uptimeSec ?? src.uptimeSeconds;
  if (secCandidate !== undefined && secCandidate !== null && secCandidate !== '') {
    const secNum = Number(secCandidate);
    if (Number.isFinite(secNum) && secNum >= 0) {
      uptimeSec = Math.floor(secNum);
    }
  } else {
    const msCandidate = src.uptime_ms ?? src.uptimeMs;
    if (msCandidate !== undefined && msCandidate !== null && msCandidate !== '') {
      const msNum = Number(msCandidate);
      if (Number.isFinite(msNum) && msNum >= 0) {
        uptimeSec = Math.floor(msNum / 1000);
      }
    }
  }

  const pidCandidate = src.pid ?? src.supervisor_pid ?? src.supervisorPid;
  const pidNum = Number(pidCandidate);
  const pid = Number.isFinite(pidNum) && pidNum > 0 ? pidNum : null;

  const parseNonNeg = (val) => {
    if (val === undefined || val === null || val === '') return null;
    const n = Number(val);
    return Number.isFinite(n) && n >= 0 ? Math.floor(n) : null;
  };

  const serviceCount = parseNonNeg(src.service_count ?? src.serviceCount);
  const managedCount = parseNonNeg(src.managed_count ?? src.managedCount);
  const runningCount = parseNonNeg(src.running_count ?? src.runningCount);
  const haltedCount = parseNonNeg(src.halted_count ?? src.haltedCount);
  const totalRestarts = parseNonNeg(src.total_restarts ?? src.totalRestarts);
  const auditEventsLogged = parseNonNeg(src.audit_events_logged ?? src.auditEventsLogged);

  if (uptimeSec === null && totalRestarts === null && pid === null) {
    return null;
  }

  return {
    ok: src.ok !== false,
    pid,
    uptimeSec,
    serviceCount,
    managedCount,
    runningCount,
    haltedCount,
    totalRestarts,
    auditEventsLogged,
  };
}

function formatCompactUptime(seconds) {
  const total = Number(seconds);
  if (!Number.isFinite(total) || total < 0) return null;
  const whole = Math.floor(total);
  if (whole < 60) return `${whole}s`;
  const days = Math.floor(whole / 86400);
  const hours = Math.floor((whole % 86400) / 3600);
  const mins = Math.floor((whole % 3600) / 60);
  const secs = whole % 60;
  if (days > 0) {
    return hours > 0 ? `${days}d ${hours}h` : `${days}d`;
  }
  if (hours > 0) {
    return mins > 0 ? `${hours}h ${mins}m` : `${hours}h`;
  }
  return secs > 0 ? `${mins}m ${secs}s` : `${mins}m`;
}

function getInitialBootPlanData() {
  if (typeof window !== 'undefined' && window.__KIRA_INITIAL_DATA?.bootPlan) {
    return window.__KIRA_INITIAL_DATA.bootPlan;
  }
  return null;
}

async function callBootPlanApi(api) {
  if (typeof api?.bootPlan === 'function') {
    return api.bootPlan();
  }
  return fetchJsonFallback('/api/supervisor/boot-plan');
}

function normalizeBootPlanPayload(raw) {
  if (!raw || typeof raw !== 'object') return null;
  const src = raw.data && typeof raw.data === 'object' ? raw.data : raw;
  if (src.ok === false && src.waves == null && src.wave_count == null && src.waveCount == null) {
    return null;
  }
  const parseNonNeg = (val) => {
    if (val === undefined || val === null || val === '') return null;
    const n = Number(val);
    return Number.isFinite(n) && n >= 0 ? Math.floor(n) : null;
  };
  const waves = Array.isArray(src.waves)
    ? src.waves.length
    : parseNonNeg(src.waves ?? src.wave_count ?? src.waveCount);
  const criticalPathMs = parseNonNeg(src.critical_path_ms ?? src.criticalPathMs);
  const maxParallelism = parseNonNeg(src.max_parallelism ?? src.maxParallelism);
  const serviceCount = Array.isArray(src.services)
    ? src.services.length
    : parseNonNeg(src.service_count ?? src.serviceCount);
  if (waves === null && criticalPathMs === null && serviceCount === null) {
    return null;
  }
  return {
    ok: src.ok !== false,
    waves,
    criticalPathMs,
    maxParallelism,
    serviceCount,
  };
}

function getInitialCrashListData() {
  if (typeof window !== 'undefined' && window.__KIRA_INITIAL_DATA?.crashList) {
    return window.__KIRA_INITIAL_DATA.crashList;
  }
  return null;
}

async function callCrashListApi(api) {
  if (typeof api?.crashList === 'function') {
    return api.crashList();
  }
  return fetchJsonFallback('/api/crashes');
}

function normalizeCrashListPayload(raw) {
  if (!raw || typeof raw !== 'object') return null;
  const src = raw.data && typeof raw.data === 'object' ? raw.data : raw;
  if (
    src.ok === false &&
    src.count == null &&
    !Array.isArray(src.reports) &&
    !Array.isArray(src.crashes) &&
    !Array.isArray(src.files)
  ) {
    return null;
  }
  const reports = Array.isArray(src.reports)
    ? src.reports
    : Array.isArray(src.crashes)
      ? src.crashes
      : Array.isArray(src.files)
        ? src.files
        : [];
  const hasList =
    Array.isArray(src.reports) || Array.isArray(src.crashes) || Array.isArray(src.files);
  const rawCount = src.count ?? src.total ?? (hasList ? reports.length : null);
  const count =
    rawCount !== null && rawCount !== undefined && rawCount !== '' && Number.isFinite(Number(rawCount)) && Number(rawCount) >= 0
      ? Math.floor(Number(rawCount))
      : null;
  if (count === null) {
    return null;
  }
  return {
    ok: src.ok !== false,
    count,
    dir: typeof src.dir === 'string' ? src.dir : null,
    latestName: reports[0]?.name ? String(reports[0].name) : null,
  };
}

async function callAiToolsApi(api) {
  if (api && typeof api.aiTools === 'function') {
    return api.aiTools();
  }
  return fetchJsonFallback('/api/ai/tools');
}

const MCP_TOOL_QUERY_MAP = Object.freeze({
  kira_status: 'status',
  kira_audit: 'audit',
  kira_gaming_env: 'gaming',
  kira_run_plan: 'game',
  kira_pkg_verify: 'install',
  kira_gguf_inspect: 'inspect',
  kira_mem: 'mem',
  kira_version: 'version',
  kira_uptime: 'uptime',
  kira_disk: 'disk',
  kira_sandbox: 'sandbox',
  kira_cpu: 'cpuinfo',
  kira_load: 'load',
  kira_net: 'net',
  kira_procs: 'procs',
  kira_env: 'env',
  kira_mounts: 'mounts',
  kira_fd: 'fd',
  kira_limits: 'limits',
  kira_cgroup: 'cgroup',
  kira_sched: 'sched',
  kira_caps: 'caps',
});

function resolveMcpQueryKey(toolName) {
  const key = String(toolName || '').trim().toLowerCase();
  if (Object.prototype.hasOwnProperty.call(MCP_TOOL_QUERY_MAP, key)) {
    return MCP_TOOL_QUERY_MAP[key];
  }
  return key.replace(/^kira_/, '') || 'status';
}

async function callAiQueryApi(api, query) {
  if (api && typeof api.ai === 'function') {
    return api.ai(query);
  }
  return fetchJsonFallback(`/api/ai?q=${encodeURIComponent(String(query))}`);
}

function parseMcpLiveResult(payload, fallbackTool) {
  if (typeof payload === 'string') {
    const trimmed = payload.trim();
    try {
      const parsed = JSON.parse(trimmed);
      if (parsed && typeof parsed === 'object') {
        return {
          ok: parsed.ok !== false,
          tool: String(parsed.tool || fallbackTool || 'kira_mcp'),
          text: String(parsed.result ?? parsed.response ?? parsed.message ?? trimmed),
          meta: '',
        };
      }
    } catch {
      return { ok: true, tool: fallbackTool || 'kira_mcp', text: trimmed, meta: '' };
    }
  }

  const obj = payload && typeof payload === 'object' ? payload : {};
  const rawResponse = typeof obj.response === 'string'
    ? obj.response.trim()
    : typeof obj.raw === 'string'
      ? obj.raw.trim()
      : '';

  let inner = null;
  if (rawResponse && rawResponse.startsWith('{')) {
    try {
      inner = JSON.parse(rawResponse);
    } catch {
      inner = null;
    }
  }

  const tool = String(inner?.tool || obj.tool || fallbackTool || 'kira_mcp');
  const text = String(
    inner?.result ??
    obj.result ??
    (rawResponse || obj.error || JSON.stringify(obj))
  ).replace(/\s+/g, ' ').trim();
  const ok = obj.ok !== false && inner?.ok !== false;

  const metaParts = [];
  if (obj.transport) metaParts.push(String(obj.transport));
  if (Number.isFinite(Number(obj.durationMs))) metaParts.push(`${Math.round(Number(obj.durationMs))}ms`);
  return { ok, tool, text, meta: metaParts.join(' · ') };
}

function formatCleanBinaryPath(p) {
  const raw = String(p ?? '').trim();
  if (!raw || raw === '—' || raw === '-') return '—';

  // Strip any sandbox/container /working_dir/.../ prefix so raw container paths never leak into UI
  const cleaned = raw.replace(
    /\/working_dir\/(?:[^/\s]+\/)+/g,
    '/system/bin/'
  );
  const normalized = cleaned.replace(/\/{2,}/g, '/').replace(/\/$/, '') || '/';

  if (normalized.includes('/working_dir')) {
    const base = normalized.split('/').filter(Boolean).pop();
    return base ? `/system/bin/${base}` : '—';
  }
  return normalized;
}

function normalizeServicesPayload(raw) {
  const src = raw && typeof raw === 'object' && raw.data && typeof raw.data === 'object'
    ? raw.data
    : raw && typeof raw === 'object'
      ? raw
      : {};

  const versionRaw = src.version || raw?.version || '0.1.0-alpha';
  const versionLabel = String(versionRaw).toLowerCase().startsWith('kiraos')
    ? String(versionRaw)
    : `KiraOS v${String(versionRaw).replace(/^v/i, '')}`;

  const rawMode = String(src.mode || raw?.mode || '').toLowerCase();
  const mode = rawMode === 'supervisor' ? 'supervisor' : 'standalone';

  const pidCandidate = src.pid ?? src.supervisor_pid ?? src.supervisorPid ?? raw?.pid;
  const pidNum = Number(pidCandidate);
  const pid = Number.isFinite(pidNum) && pidNum > 0 ? pidNum : null;

  const list = Array.isArray(src.services)
    ? src.services
    : Array.isArray(raw?.services)
      ? raw.services
      : [];

  const services = list.map((item) => {
    const svc = item && typeof item === 'object' ? item : {};
    const statusRaw = String(svc.status || svc.state || 'standby').toLowerCase();
    const pidVal = Number(svc.pid);
    const restartsVal = Number(svc.restarts);
    const backoffVal = Number(svc.backoff_sec ?? svc.backoffSec ?? 0);
    const managed = typeof svc.managed === 'boolean'
      ? svc.managed
      : mode === 'supervisor';

    return {
      name: String(svc.name || 'unknown'),
      binary: formatCleanBinaryPath(svc.binary || svc.bin || svc.cmd || '—'),
      status: statusRaw,
      pid: Number.isFinite(pidVal) && pidVal > 0 ? pidVal : 0,
      restarts: Number.isFinite(restartsVal) && restartsVal >= 0 ? restartsVal : 0,
      backoff_sec: Number.isFinite(backoffVal) && backoffVal >= 0 ? backoffVal : 0,
      critical: Boolean(svc.critical),
      managed,
    };
  });

  return {
    version: versionLabel || DEFAULT_VERSION,
    mode,
    pid,
    services,
  };
}

function normalizeAiToolsPayload(raw) {
  const src = raw && typeof raw === 'object' && raw.data && typeof raw.data === 'object'
    ? raw.data
    : raw && typeof raw === 'object'
      ? raw
      : {};

  const protocol = String(src.protocol || src.mcpVersion || 'KiraMCP v2');
  let rawTools = Array.isArray(raw)
    ? raw
    : Array.isArray(src.tools)
      ? src.tools
      : Array.isArray(raw?.tools)
        ? raw.tools
        : [];
  if (rawTools.length === 0) {
    const resStr = String(src.result || raw?.result || src.raw || raw?.raw || '');
    const colonIdx = resStr.indexOf(':');
    const listPart = colonIdx >= 0 ? resStr.slice(colonIdx + 1) : resStr;
    if (listPart.includes('kira_')) {
      rawTools = listPart.split(',').map((s) => s.trim()).filter((s) => /^kira_[a-z0-9_]+$/i.test(s));
    }
  }

  const tools = rawTools
    .map((entry) => {
      if (typeof entry === 'string') {
        return { name: entry, description: '' };
      }
      if (entry && typeof entry === 'object') {
        return {
          name: String(entry.name || entry.id || entry.tool || 'tool'),
          description: String(entry.description || entry.summary || ''),
        };
      }
      return null;
    })
    .filter(Boolean);

  const online = Boolean(src.online || (src.ok !== false && tools.length > 0));
  return { protocol, online, tools };
}

function statusPillModifier(status) {
  if (status === 'running' || status === 'active' || status === 'online') {
    return 'running';
  }
  if (status === 'standby' || status === 'idle' || status === 'ready') {
    return 'standby';
  }
  if (status === 'backoff' || status === 'restarting') {
    return 'backoff';
  }
  if (status === 'halted') {
    return 'halted';
  }
  return 'stopped';
}

function dispatchNotify(onNotify, { title, message, level = 'info', service = null }) {
  if (typeof window !== 'undefined' && typeof CustomEvent !== 'undefined') {
    window.dispatchEvent(
      new CustomEvent('kira:notify', {
        bubbles: true,
        detail: {
          title,
          message,
          level,
          tone: level,
          service,
          source: 'KiraServices',
          timestamp: Date.now(),
        },
      })
    );
  }

  if (typeof onNotify === 'function') {
    try {
      if (onNotify.length <= 1) {
        onNotify(message ? `${title}: ${message}` : title);
      } else {
        onNotify(title, message || '', level);
      }
    } catch {
      // Never let external notification callbacks disrupt the services UI
    }
  }
}

export function createServicesApp(api, onNotify) {
  injectStyles();

  const root = el('div', 'kira-services-app');
  root.dataset.app = 'services';

  const state = {
    loading: false,
    servicesData: {
      version: DEFAULT_VERSION,
      mode: 'standalone',
      pid: null,
      services: [],
    },
    aiToolsData: {
      protocol: 'KiraMCP v2',
      online: false,
      tools: [],
    },
    doctorData: normalizeDoctorPayload(getInitialDoctorData()),
    pkgAuditData: normalizePkgAuditPayload(getInitialPkgAuditData()),
    supervisorUptimeData: normalizeSupervisorUptimePayload(getInitialSupervisorUptimeData()),
    supervisorMetricsData: normalizeSupervisorMetricsPayload(getInitialSupervisorMetricsData()),
    bootPlanData: normalizeBootPlanPayload(getInitialBootPlanData()),
    crashListData: normalizeCrashListPayload(getInitialCrashListData()),
    restarting: new Set(),
    pendingActions: new Map(),
    lastUpdated: null,
    notice: null,
    noticeTimer: null,
    actionFeedbackTimer: null,
    pollTimer: null,
    destroyed: false,
    mcpLive: {
      activeTool: null,
      loadingTool: null,
      status: 'idle',
      tag: 'IPC',
      text: 'Click any KiraMCP v2 tool pill to run a live JSON IPC query',
      meta: '',
      seq: 0,
    },
  };

  // --- Header ---
  const header = el('header', 'ksvc-header');
  const headerLeft = el('div', 'ksvc-header-left');

  const brand = el('div', 'ksvc-brand');
  const logo = el('div', 'ksvc-logo');
  logo.appendChild(createSupervisorIcon());

  const titleGroup = el('div', 'ksvc-title-group');
  const titleEl = el('h2', 'ksvc-title', 'KiraServices');
  const subtitleEl = el('div', 'ksvc-subtitle', DEFAULT_VERSION);
  titleGroup.appendChild(titleEl);
  titleGroup.appendChild(subtitleEl);

  brand.appendChild(logo);
  brand.appendChild(titleGroup);

  const metaPills = el('div', 'ksvc-meta-pills');
  const pidBadge = el('span', 'ksvc-badge ksvc-badge--pid', 'PID —');
  const modeBadge = el('span', 'ksvc-badge ksvc-badge--standalone');
  const modeDot = el('span', 'ksvc-dot');
  const modeText = el('span', '', 'standalone');
  modeBadge.appendChild(modeDot);
  modeBadge.appendChild(modeText);

  const doctorBadge = el('span', 'ksvc-badge kira-doctor-pill kira-doctor-pill--loading');
  const doctorDot = el('span', 'ksvc-dot');
  const doctorText = el('span', '', 'Doctor: …');
  doctorBadge.appendChild(doctorDot);
  doctorBadge.appendChild(doctorText);

  const storeAuditBadge = el('span', 'ksvc-badge kira-store-audit-pill kira-store-audit-pill--loading');
  const storeAuditDot = el('span', 'ksvc-dot');
  const storeAuditText = el('span', '', 'Store Audit: …');
  storeAuditBadge.appendChild(storeAuditDot);
  storeAuditBadge.appendChild(storeAuditText);

  metaPills.appendChild(pidBadge);
  metaPills.appendChild(modeBadge);
  metaPills.appendChild(doctorBadge);
  metaPills.appendChild(storeAuditBadge);

  headerLeft.appendChild(brand);
  headerLeft.appendChild(metaPills);

  const headerRight = el('div', 'ksvc-header-right');
  const summaryEl = el('span', 'ksvc-summary', '0/0 running');
  const refreshBtn = el('button', 'ksvc-btn');
  refreshBtn.type = 'button';
  refreshBtn.setAttribute('aria-label', 'Refresh services and tools');
  const refreshIconWrap = el('span', '');
  refreshIconWrap.appendChild(createRefreshIcon(false));
  const refreshLabel = el('span', '', 'Refresh');
  refreshBtn.appendChild(refreshIconWrap);
  refreshBtn.appendChild(refreshLabel);

  headerRight.appendChild(summaryEl);
  headerRight.appendChild(refreshBtn);

  header.appendChild(headerLeft);
  header.appendChild(headerRight);

  // --- Inline Notice Bar ---
  const noticeBar = el('div', 'ksvc-notice ksvc-notice--info');
  noticeBar.setAttribute('role', 'status');
  const noticeText = el('span', '');
  const noticeDismiss = el('button', 'ksvc-notice-dismiss', '×');
  noticeDismiss.type = 'button';
  noticeDismiss.setAttribute('aria-label', 'Dismiss notice');
  noticeBar.appendChild(noticeText);
  noticeBar.appendChild(noticeDismiss);

  // --- Body / Table ---
  const body = el('div', 'ksvc-body');
  const tableCard = el('div', 'ksvc-table-card');
  const table = el('table', 'ksvc-table');

  const thead = el('thead');
  const headRow = el('tr');
  const columns = [
    { label: 'Service', cls: '' },
    { label: 'Binary', cls: '' },
    { label: 'Status', cls: '' },
    { label: 'PID', cls: 'ksvc-col-num' },
    { label: 'Restarts', cls: 'ksvc-col-num' },
    { label: 'Backoff', cls: 'ksvc-col-num' },
    { label: 'Action', cls: 'ksvc-col-action' },
  ];
  for (const col of columns) {
    headRow.appendChild(el('th', col.cls, col.label));
  }
  thead.appendChild(headRow);

  const tbody = el('tbody');
  table.appendChild(thead);
  table.appendChild(tbody);
  tableCard.appendChild(table);
  body.appendChild(tableCard);

  // --- Compact Bottom Strip (KiraMCP v2 Tools) ---
  const mcpStrip = el('footer', 'ksvc-mcp-strip');
  const mcpRow = el('div', 'ksvc-mcp-row');
  const mcpLabel = el('div', 'ksvc-mcp-label');
  const mcpDot = el('span', 'ksvc-mcp-dot ksvc-mcp-dot--offline');
  const mcpTitle = el('span', '', 'KiraMCP v2');
  const mcpCount = el('span', 'ksvc-mcp-count', '0 tools');
  mcpLabel.appendChild(mcpDot);
  mcpLabel.appendChild(mcpTitle);
  mcpLabel.appendChild(mcpCount);

  const mcpToolsRow = el('div', 'ksvc-mcp-tools');
  mcpRow.appendChild(mcpLabel);
  mcpRow.appendChild(mcpToolsRow);

  const mcpLiveBar = el('div', 'kira-mcp-live-bar is-idle');
  mcpLiveBar.setAttribute('role', 'status');
  mcpLiveBar.setAttribute('aria-live', 'polite');
  const mcpLiveTag = el('span', 'kira-mcp-live-tag', 'IPC');
  const mcpLiveText = el('span', 'kira-mcp-live-text', state.mcpLive.text);
  const mcpLiveMeta = el('span', 'kira-mcp-live-meta', '');
  const actionFeedbackEl = el('span', 'ksvc-action-feedback', '');
  actionFeedbackEl.setAttribute('role', 'status');
  actionFeedbackEl.setAttribute('aria-live', 'polite');

  const footerTelemetry = el('div', 'ksvc-footer-telemetry');
  const dagBootPill = el('span', 'ksvc-footer-pill ksvc-footer-pill--dag', 'DAG: —');
  const crashCountPill = el('span', 'ksvc-footer-pill', 'Crashes: —');
  footerTelemetry.appendChild(dagBootPill);
  footerTelemetry.appendChild(crashCountPill);

  mcpLiveBar.appendChild(mcpLiveTag);
  mcpLiveBar.appendChild(mcpLiveText);
  mcpLiveBar.appendChild(mcpLiveMeta);
  mcpLiveBar.appendChild(actionFeedbackEl);
  mcpLiveBar.appendChild(footerTelemetry);

  mcpStrip.appendChild(mcpRow);
  mcpStrip.appendChild(mcpLiveBar);

  root.appendChild(header);
  root.appendChild(noticeBar);
  root.appendChild(body);
  root.appendChild(mcpStrip);

  function showNotice(message, level = 'info', autoHideMs = 4500) {
    if (state.noticeTimer) {
      clearTimeout(state.noticeTimer);
      state.noticeTimer = null;
    }
    noticeBar.className = `ksvc-notice ksvc-notice--${level} is-visible`;
    noticeText.textContent = message;
    if (autoHideMs > 0) {
      state.noticeTimer = setTimeout(() => {
        noticeBar.classList.remove('is-visible');
        state.noticeTimer = null;
      }, autoHideMs);
    }
  }

  function hideNotice() {
    if (state.noticeTimer) {
      clearTimeout(state.noticeTimer);
      state.noticeTimer = null;
    }
    noticeBar.classList.remove('is-visible');
  }

  noticeDismiss.addEventListener('click', hideNotice);

  function clearActionFeedback() {
    if (state.actionFeedbackTimer) {
      clearTimeout(state.actionFeedbackTimer);
      state.actionFeedbackTimer = null;
    }
    actionFeedbackEl.className = 'ksvc-action-feedback';
    actionFeedbackEl.textContent = '';
    actionFeedbackEl.title = '';
  }

  function showActionFeedback(message, tone = 'ok', autoClearMs = ACTION_FEEDBACK_MS) {
    if (state.actionFeedbackTimer) {
      clearTimeout(state.actionFeedbackTimer);
      state.actionFeedbackTimer = null;
    }
    const safeTone = tone === 'warn' || tone === 'error' ? tone : 'ok';
    actionFeedbackEl.className = `ksvc-action-feedback ksvc-action-feedback--${safeTone} is-visible`;
    actionFeedbackEl.textContent = message;
    actionFeedbackEl.title = message;
    if (autoClearMs > 0) {
      state.actionFeedbackTimer = setTimeout(() => {
        clearActionFeedback();
      }, autoClearMs);
    }
  }

  function renderHeader() {
    const { version, mode, pid, services } = state.servicesData;
    subtitleEl.textContent = version || DEFAULT_VERSION;
    const metricsData = state.supervisorMetricsData;
    const uptimeData = state.supervisorUptimeData;
    const effectivePid = pid || metricsData?.pid || uptimeData?.pid || null;
    const effectiveUptimeSec = metricsData?.uptimeSec ?? uptimeData?.uptimeSec ?? null;
    const effectiveManagedCount = metricsData?.managedCount ?? uptimeData?.managedCount ?? null;
    const effectiveRunningCount = metricsData?.runningCount ?? uptimeData?.runningCount ?? null;
    const effectiveHaltedCount = metricsData?.haltedCount ?? null;
    const effectiveTotalRestarts = metricsData?.totalRestarts ?? uptimeData?.totalRestarts ?? null;
    const effectiveAuditEvents = metricsData?.auditEventsLogged ?? null;

    const pidBase = effectivePid ? `PID ${effectivePid}` : 'Supervisor PID —';
    const uptimeLabel =
      effectiveUptimeSec !== null ? formatCompactUptime(effectiveUptimeSec) : null;
    pidBadge.textContent = uptimeLabel ? `${pidBase} · Up ${uptimeLabel}` : pidBase;
    if (effectiveUptimeSec !== null) {
      pidBadge.dataset.uptimeSec = String(effectiveUptimeSec);
    } else {
      delete pidBadge.dataset.uptimeSec;
    }
    if (effectiveTotalRestarts !== null) {
      pidBadge.dataset.totalRestarts = String(effectiveTotalRestarts);
    } else {
      delete pidBadge.dataset.totalRestarts;
    }

    const pidDetails = [pidBase];
    if (uptimeLabel) {
      pidDetails.push(`Uptime: ${uptimeLabel}`);
    }
    if (effectiveManagedCount !== null) {
      pidDetails.push(
        effectiveRunningCount !== null
          ? `${effectiveRunningCount}/${effectiveManagedCount} managed running`
          : `${effectiveManagedCount} managed`
      );
    }
    if (effectiveHaltedCount !== null && effectiveHaltedCount > 0) {
      pidDetails.push(`Halted: ${effectiveHaltedCount}`);
    }
    if (effectiveTotalRestarts !== null) {
      pidDetails.push(`Restarts: ${effectiveTotalRestarts}`);
    }
    if (effectiveAuditEvents !== null) {
      pidDetails.push(`Audit events: ${effectiveAuditEvents}`);
    }
    pidBadge.title = pidDetails.join(' | ');

    modeBadge.className = `ksvc-badge ksvc-badge--${mode === 'supervisor' ? 'supervisor' : 'standalone'}`;
    modeText.textContent = mode;

    const docView = formatDoctorPill(state.doctorData);
    doctorBadge.className = `ksvc-badge kira-doctor-pill kira-doctor-pill--${docView.tone}`;
    doctorText.textContent = docView.label;
    doctorBadge.title = docView.title;

    const auditView = formatPkgAuditPill(state.pkgAuditData);
    storeAuditBadge.className = `ksvc-badge kira-store-audit-pill kira-store-audit-pill--${auditView.tone}`;
    storeAuditText.textContent = auditView.label;
    storeAuditBadge.title = auditView.title;

    const runningCount = services.filter((s) => statusPillModifier(s.status) === 'running').length;
    const runningBase = `${runningCount}/${services.length} running`;
    summaryEl.textContent =
      effectiveTotalRestarts !== null
        ? `${runningBase} · ${effectiveTotalRestarts} rst`
        : runningBase;
    if (effectiveTotalRestarts !== null) {
      summaryEl.dataset.totalRestarts = String(effectiveTotalRestarts);
    } else {
      delete summaryEl.dataset.totalRestarts;
    }
    const summaryDetails = [runningBase];
    if (effectiveTotalRestarts !== null) {
      summaryDetails.push(`Total restarts: ${effectiveTotalRestarts}`);
    }
    if (uptimeLabel) {
      summaryDetails.push(`Supervisor uptime: ${uptimeLabel}`);
    }
    if (effectiveHaltedCount !== null && effectiveHaltedCount > 0) {
      summaryDetails.push(`Halted: ${effectiveHaltedCount}`);
    }
    summaryEl.title = summaryDetails.join(' | ');

    refreshBtn.disabled = state.loading;
    refreshIconWrap.innerHTML = '';
    refreshIconWrap.appendChild(createRefreshIcon(state.loading));
    refreshLabel.textContent = state.loading ? 'Refreshing…' : 'Refresh';
  }

  async function handleServiceAction(svc, action) {
    if (!svc || !svc.name || state.pendingActions.has(svc.name)) return;
    state.pendingActions.set(svc.name, action);
    if (action === 'restart') {
      state.restarting.add(svc.name);
    }
    renderTable();

    const verbPast = action === 'stop' ? 'Stopped' : action === 'start' ? 'Started' : 'Restarted';
    const verbInf = action === 'stop' ? 'stop' : action === 'start' ? 'start' : 'restart';

    try {
      const result = action === 'stop'
        ? await callStopServiceApi(api, svc.name)
        : action === 'start'
          ? await callStartServiceApi(api, svc.name)
          : await callRestartServiceApi(api, svc.name);

      if (result && result.ok === false) {
        const err = new Error(result.error || `Failed to ${verbInf} ${svc.name}`);
        const resStatus = resolveActionHttpStatus(result);
        if (resStatus !== null) err.status = resStatus;
        throw err;
      }

      const newPid = result?.pid ?? result?.service?.pid ?? null;
      const detailMsg = action === 'stop'
        ? `Stopped ${svc.name}`
        : newPid
          ? `${verbPast} ${svc.name} (PID ${newPid})`
          : `${verbPast} ${svc.name}`;

      showActionFeedback(detailMsg, 'ok', ACTION_FEEDBACK_MS);
      showNotice(detailMsg, 'success');
      dispatchNotify(onNotify, {
        title: 'KiraServices',
        message: detailMsg,
        level: 'success',
        service: svc.name,
      });
    } catch (err) {
      const httpStatus = resolveActionHttpStatus(err);
      let feedbackMsg;
      let feedbackTone = 'error';
      let noticeLevel = 'error';
      let errMsg;

      if (httpStatus === 401) {
        feedbackMsg = 'Auth token required';
        errMsg = `Failed to ${verbInf} ${svc.name}: Auth token required`;
      } else if (httpStatus === 429) {
        feedbackMsg = 'Action already in flight';
        feedbackTone = 'warn';
        noticeLevel = 'warning';
        errMsg = `Failed to ${verbInf} ${svc.name}: Action already in flight`;
      } else {
        errMsg = `Failed to ${verbInf} ${svc.name}: ${err?.message || String(err)}`;
        feedbackMsg = errMsg;
      }

      showActionFeedback(feedbackMsg, feedbackTone, ACTION_FEEDBACK_MS);
      showNotice(errMsg, noticeLevel, noticeLevel === 'warning' ? 4500 : 6500);
      dispatchNotify(onNotify, {
        title: 'KiraServices',
        message: errMsg,
        level: noticeLevel,
        service: svc.name,
      });
    } finally {
      state.pendingActions.delete(svc.name);
      state.restarting.delete(svc.name);
      await hydrate({ silent: true });
    }
  }

  function renderTable() {
    tbody.innerHTML = '';
    const services = state.servicesData.services;

    if (!services.length) {
      const tr = el('tr');
      const td = el('td', 'ksvc-empty', state.loading ? 'Loading live daemon telemetry…' : 'No registered services reported by supervisor.');
      td.colSpan = 7;
      tr.appendChild(td);
      tbody.appendChild(tr);
      return;
    }

    for (const svc of services) {
      const tr = el('tr');
      tr.dataset.service = svc.name;

      // Name
      const tdName = el('td');
      const nameWrap = el('span', 'ksvc-svc-name', svc.name);
      if (svc.critical) {
        nameWrap.appendChild(el('span', 'ksvc-critical-tag', 'core'));
      }
      tdName.appendChild(nameWrap);
      tr.appendChild(tdName);

      // Binary
      const tdBin = el('td');
      const cleanBinary = formatCleanBinaryPath(svc.binary);
      const binEl = el('div', 'ksvc-binary', cleanBinary);
      binEl.title = cleanBinary;
      tdBin.appendChild(binEl);
      tr.appendChild(tdBin);

      // Status pill (emerald running vs amber standby)
      const tdStatus = el('td');
      const pillTone = statusPillModifier(svc.status);
      const pill = el('span', `ksvc-status-pill ksvc-status-pill--${pillTone}`);
      pill.appendChild(el('span', 'ksvc-dot'));
      pill.appendChild(el('span', '', svc.status));
      tdStatus.appendChild(pill);
      tr.appendChild(tdStatus);

      // PID
      tr.appendChild(el('td', 'ksvc-col-num', svc.pid > 0 ? String(svc.pid) : '—'));

      // Restarts
      tr.appendChild(el('td', 'ksvc-col-num', String(svc.restarts)));

      // Backoff (sec)
      tr.appendChild(el('td', 'ksvc-col-num', `${svc.backoff_sec}s`));

      // Action
      const tdAction = el('td', 'ksvc-col-action');
      if (svc.managed) {
        const activeAction = state.pendingActions.get(svc.name) || null;
        const isBusy = Boolean(activeAction);
        const isRunning = pillTone === 'running';
        const isStopped = pillTone === 'stopped' || pillTone === 'halted';

        const actionGroup = el('div', 'ksvc-action-group');

        const stopBtn = el(
          'button',
          'ksvc-btn ksvc-btn--stop kira-svc-btn-stop',
          activeAction === 'stop' ? 'Stopping…' : 'Stop'
        );
        stopBtn.type = 'button';
        stopBtn.dataset.service = svc.name;
        stopBtn.disabled = isBusy || isStopped;
        stopBtn.title = `Stop managed daemon ${svc.name}`;
        stopBtn.addEventListener('click', () => {
          handleServiceAction(svc, 'stop');
        });

        const startBtn = el(
          'button',
          'ksvc-btn ksvc-btn--start kira-svc-btn-start',
          activeAction === 'start' ? 'Starting…' : 'Start'
        );
        startBtn.type = 'button';
        startBtn.dataset.service = svc.name;
        startBtn.disabled = isBusy || isRunning;
        startBtn.title = `Start managed daemon ${svc.name}`;
        startBtn.addEventListener('click', () => {
          handleServiceAction(svc, 'start');
        });

        const restartBtn = el(
          'button',
          'ksvc-btn ksvc-btn--restart kira-svc-btn-restart',
          activeAction === 'restart' ? 'Restarting…' : 'Restart'
        );
        restartBtn.type = 'button';
        restartBtn.dataset.service = svc.name;
        restartBtn.disabled = isBusy;
        restartBtn.title = `Restart managed daemon ${svc.name}`;
        restartBtn.addEventListener('click', () => {
          handleServiceAction(svc, 'restart');
        });

        actionGroup.appendChild(stopBtn);
        actionGroup.appendChild(startBtn);
        actionGroup.appendChild(restartBtn);
        tdAction.appendChild(actionGroup);
      } else {
        tdAction.appendChild(el('span', 'ksvc-unmanaged', 'unmanaged'));
      }
      tr.appendChild(tdAction);

      tbody.appendChild(tr);
    }
  }

  function renderMcpLiveBar() {
    const live = state.mcpLive;
    const cls = live.status === 'ok'
      ? 'kira-mcp-live-bar is-ok'
      : live.status === 'error'
        ? 'kira-mcp-live-bar is-error'
        : live.status === 'loading'
          ? 'kira-mcp-live-bar'
          : 'kira-mcp-live-bar is-idle';
    mcpLiveBar.className = cls;
    mcpLiveTag.textContent = live.tag || 'IPC';
    mcpLiveText.textContent = live.text || '';
    mcpLiveText.title = live.text || '';
    mcpLiveMeta.textContent = live.meta || '';
    mcpLiveMeta.style.display = live.meta ? '' : 'none';
    renderFooterTelemetry();
  }

  function renderFooterTelemetry() {
    const bp = state.bootPlanData;
    if (bp && bp.waves !== null) {
      dagBootPill.textContent = `DAG: ${bp.waves} ${bp.waves === 1 ? 'wave' : 'waves'}`;
      dagBootPill.className = 'ksvc-footer-pill ksvc-footer-pill--dag';
      dagBootPill.dataset.dagWaves = String(bp.waves);
      const bpDetails = [`Boot DAG: ${bp.waves} ${bp.waves === 1 ? 'wave' : 'waves'}`];
      if (bp.criticalPathMs !== null) {
        bpDetails.push(`Critical path: ${bp.criticalPathMs}ms`);
      }
      if (bp.maxParallelism !== null) {
        bpDetails.push(`Max parallelism: ${bp.maxParallelism}`);
      }
      if (bp.serviceCount !== null) {
        bpDetails.push(`Services: ${bp.serviceCount}`);
      }
      dagBootPill.title = bpDetails.join(' | ');
    } else {
      dagBootPill.textContent = 'DAG: —';
      dagBootPill.className = 'ksvc-footer-pill';
      delete dagBootPill.dataset.dagWaves;
      dagBootPill.title = 'Supervisor DAG boot plan unavailable';
    }

    const cl = state.crashListData;
    if (cl && cl.count !== null) {
      crashCountPill.textContent = `Crashes: ${cl.count}`;
      crashCountPill.className =
        cl.count === 0
          ? 'ksvc-footer-pill ksvc-footer-pill--ok'
          : 'ksvc-footer-pill ksvc-footer-pill--warn';
      crashCountPill.dataset.crashCount = String(cl.count);
      const clDetails = [`Crash reports: ${cl.count}`];
      if (cl.dir) {
        clDetails.push(`dir=${cl.dir}`);
      }
      if (cl.latestName) {
        clDetails.push(`latest=${cl.latestName}`);
      }
      crashCountPill.title = clDetails.join(' | ');
    } else {
      crashCountPill.textContent = 'Crashes: —';
      crashCountPill.className = 'ksvc-footer-pill';
      delete crashCountPill.dataset.crashCount;
      crashCountPill.title = 'Crash report telemetry unavailable';
    }
  }

  async function handleMcpToolClick(toolName) {
    if (!toolName || state.destroyed) return;
    const queryKey = resolveMcpQueryKey(toolName);
    const query = `JSON:${queryKey}`;
    const reqSeq = ++state.mcpLive.seq;

    state.mcpLive.activeTool = toolName;
    state.mcpLive.loadingTool = toolName;
    state.mcpLive.status = 'loading';
    state.mcpLive.tag = toolName;
    state.mcpLive.text = `Querying ${query}…`;
    state.mcpLive.meta = 'ipc';
    renderAiTools();
    renderMcpLiveBar();

    try {
      const payload = await callAiQueryApi(api, query);
      if (state.destroyed || reqSeq !== state.mcpLive.seq) return;
      const parsed = parseMcpLiveResult(payload, toolName);
      state.mcpLive.loadingTool = null;
      state.mcpLive.status = parsed.ok ? 'ok' : 'error';
      state.mcpLive.tag = parsed.tool || toolName;
      state.mcpLive.text = parsed.text || `${toolName}: ok`;
      state.mcpLive.meta = parsed.meta || query;
    } catch (err) {
      if (state.destroyed || reqSeq !== state.mcpLive.seq) return;
      state.mcpLive.loadingTool = null;
      state.mcpLive.status = 'error';
      state.mcpLive.tag = toolName;
      state.mcpLive.text = `IPC error (${query}): ${err?.message || String(err)}`;
      state.mcpLive.meta = 'failed';
    }

    renderAiTools();
    renderMcpLiveBar();
  }

  function renderAiTools() {
    const { protocol, online, tools } = state.aiToolsData;
    mcpTitle.textContent = protocol || 'KiraMCP v2';
    mcpCount.textContent = `${tools.length} tool${tools.length === 1 ? '' : 's'}`;
    mcpDot.className = online ? 'ksvc-mcp-dot' : 'ksvc-mcp-dot ksvc-mcp-dot--offline';

    mcpToolsRow.innerHTML = '';
    if (!tools.length) {
      mcpToolsRow.appendChild(
        el('span', 'ksvc-mcp-empty', state.loading ? 'Querying KiraMCP v2 tools…' : 'No tools registered')
      );
      renderMcpLiveBar();
      return;
    }

    for (const tool of tools) {
      const queryKey = resolveMcpQueryKey(tool.name);
      const isActive = state.mcpLive.activeTool === tool.name;
      const isLoading = state.mcpLive.loadingTool === tool.name;
      const chipCls = [
        'ksvc-tool-chip',
        'kira-mcp-pill-interactive',
        isActive ? 'is-active' : '',
        isLoading ? 'is-loading' : '',
      ].filter(Boolean).join(' ');

      const chip = el('button', chipCls, tool.name);
      chip.type = 'button';
      chip.dataset.tool = tool.name;
      chip.dataset.queryKey = queryKey;
      chip.setAttribute('aria-pressed', isActive ? 'true' : 'false');
      chip.title = tool.description
        ? `${tool.name} — ${tool.description} (click to run JSON:${queryKey})`
        : `${tool.name} (click to run JSON:${queryKey})`;
      chip.addEventListener('click', () => {
        handleMcpToolClick(tool.name);
      });
      mcpToolsRow.appendChild(chip);
    }

    renderMcpLiveBar();
  }

  function render() {
    renderHeader();
    renderTable();
    renderAiTools();
    renderFooterTelemetry();
  }

  async function hydrate({ silent = false } = {}) {
    if (state.destroyed || state.loading) return;
    state.loading = true;
    renderHeader();
    if (!state.servicesData.services.length) {
      renderTable();
    }

    const [
      servicesRes,
      toolsRes,
      doctorRes,
      pkgAuditRes,
      uptimeRes,
      metricsRes,
      bootPlanRes,
      crashListRes,
    ] = await Promise.allSettled([
      callServicesApi(api),
      callAiToolsApi(api),
      callDoctorApi(api),
      callPkgAuditApi(api),
      callSupervisorUptimeApi(api),
      callSupervisorMetricsApi(api),
      callBootPlanApi(api),
      callCrashListApi(api),
    ]);

    if (state.destroyed) return;

    if (servicesRes.status === 'fulfilled') {
      state.servicesData = normalizeServicesPayload(servicesRes.value);
      state.lastUpdated = Date.now();
    } else if (!silent) {
      const msg = servicesRes.reason?.message || 'Unable to query /api/services';
      showNotice(`Service telemetry unavailable: ${msg}`, 'warning', 5500);
    }

    if (toolsRes.status === 'fulfilled') {
      state.aiToolsData = normalizeAiToolsPayload(toolsRes.value);
    }

    if (doctorRes.status === 'fulfilled' && doctorRes.value) {
      const rawDoc = doctorRes.value;
      if (rawDoc.ok === false && getInitialDoctorData()) {
        state.doctorData = normalizeDoctorPayload(getInitialDoctorData());
      } else {
        state.doctorData = normalizeDoctorPayload(rawDoc);
      }
    } else if (!state.doctorData) {
      const fallbackDoc = getInitialDoctorData();
      if (fallbackDoc) {
        state.doctorData = normalizeDoctorPayload(fallbackDoc);
      }
    }

    if (pkgAuditRes.status === 'fulfilled' && pkgAuditRes.value) {
      const rawAudit = pkgAuditRes.value;
      const hasAuditMetrics =
        typeof rawAudit.checked === 'number' ||
        typeof rawAudit.failed === 'number' ||
        Array.isArray(rawAudit.issues);
      if (rawAudit.ok === false && !hasAuditMetrics && getInitialPkgAuditData()) {
        state.pkgAuditData = normalizePkgAuditPayload(getInitialPkgAuditData());
      } else {
        state.pkgAuditData = normalizePkgAuditPayload(rawAudit);
      }
    } else if (!state.pkgAuditData) {
      const fallbackAudit = getInitialPkgAuditData();
      if (fallbackAudit) {
        state.pkgAuditData = normalizePkgAuditPayload(fallbackAudit);
      } else if (pkgAuditRes.status === 'rejected') {
        state.pkgAuditData = normalizePkgAuditPayload({
          ok: false,
          error: pkgAuditRes.reason?.message || 'Store audit unavailable',
        });
      }
    }

    if (uptimeRes.status === 'fulfilled' && uptimeRes.value) {
      const normalizedUptime = normalizeSupervisorUptimePayload(uptimeRes.value);
      if (normalizedUptime && normalizedUptime.uptimeSec !== null) {
        state.supervisorUptimeData = normalizedUptime;
      } else {
        const fallbackUptime = normalizeSupervisorUptimePayload(getInitialSupervisorUptimeData());
        if (fallbackUptime) {
          state.supervisorUptimeData = fallbackUptime;
        } else if (normalizedUptime) {
          state.supervisorUptimeData = normalizedUptime;
        }
      }
    } else if (!state.supervisorUptimeData) {
      const fallbackUptime = normalizeSupervisorUptimePayload(getInitialSupervisorUptimeData());
      if (fallbackUptime) {
        state.supervisorUptimeData = fallbackUptime;
      }
    }

    if (metricsRes.status === 'fulfilled' && metricsRes.value) {
      const normalizedMetrics = normalizeSupervisorMetricsPayload(metricsRes.value);
      if (
        normalizedMetrics &&
        (normalizedMetrics.uptimeSec !== null || normalizedMetrics.totalRestarts !== null)
      ) {
        state.supervisorMetricsData = normalizedMetrics;
      } else {
        const fallbackMetrics = normalizeSupervisorMetricsPayload(getInitialSupervisorMetricsData());
        if (fallbackMetrics) {
          state.supervisorMetricsData = fallbackMetrics;
        } else if (normalizedMetrics) {
          state.supervisorMetricsData = normalizedMetrics;
        }
      }
    } else if (!state.supervisorMetricsData) {
      const fallbackMetrics = normalizeSupervisorMetricsPayload(getInitialSupervisorMetricsData());
      if (fallbackMetrics) {
        state.supervisorMetricsData = fallbackMetrics;
      }
    }

    if (bootPlanRes.status === 'fulfilled' && bootPlanRes.value) {
      const normalizedBootPlan = normalizeBootPlanPayload(bootPlanRes.value);
      if (normalizedBootPlan) {
        state.bootPlanData = normalizedBootPlan;
      } else {
        const fallbackBootPlan = normalizeBootPlanPayload(getInitialBootPlanData());
        if (fallbackBootPlan) {
          state.bootPlanData = fallbackBootPlan;
        }
      }
    } else if (!state.bootPlanData) {
      const fallbackBootPlan = normalizeBootPlanPayload(getInitialBootPlanData());
      if (fallbackBootPlan) {
        state.bootPlanData = fallbackBootPlan;
      }
    }

    if (crashListRes.status === 'fulfilled' && crashListRes.value) {
      const normalizedCrashList = normalizeCrashListPayload(crashListRes.value);
      if (normalizedCrashList) {
        state.crashListData = normalizedCrashList;
      } else {
        const fallbackCrashList = normalizeCrashListPayload(getInitialCrashListData());
        if (fallbackCrashList) {
          state.crashListData = fallbackCrashList;
        }
      }
    } else if (!state.crashListData) {
      const fallbackCrashList = normalizeCrashListPayload(getInitialCrashListData());
      if (fallbackCrashList) {
        state.crashListData = fallbackCrashList;
      }
    }

    state.loading = false;
    render();
  }

  refreshBtn.addEventListener('click', () => {
    hydrate({ silent: false });
  });

  // Clean up background polling if the window is closed/unmounted
  root.destroy = () => {
    state.destroyed = true;
    if (state.pollTimer) {
      clearInterval(state.pollTimer);
      state.pollTimer = null;
    }
    if (state.noticeTimer) {
      clearTimeout(state.noticeTimer);
      state.noticeTimer = null;
    }
    if (state.actionFeedbackTimer) {
      clearTimeout(state.actionFeedbackTimer);
      state.actionFeedbackTimer = null;
    }
  };

  render();
  hydrate({ silent: false });

  if (typeof setInterval === 'function') {
    state.pollTimer = setInterval(() => {
      if (state.destroyed) {
        clearInterval(state.pollTimer);
        state.pollTimer = null;
        return;
      }
      if (root.isConnected) {
        hydrate({ silent: true });
      }
    }, AUTO_REFRESH_MS);
  }

  return root;
}

export default createServicesApp;
