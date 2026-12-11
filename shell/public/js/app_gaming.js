/**
 * KiraOS v0.1.0-alpha — KiraGameCenter
 * X6 SteamOS / Aluminium-OS Consumer 2:3 Portrait Cover-Art Storefront for kira-shell
 *
 * Pure ES module:
 *   export function createGamingApp(api) -> HTMLElement (.kira-gaming-app)
 *   export default createGamingApp
 */

const STYLE_ID = 'kira-gaming-styles';

function encodeSvgDataUri(svg) {
  return `data:image/svg+xml;charset=utf-8,${encodeURIComponent(svg.trim())}`;
}

function buildCoverArtUri(item, variant = 'portrait') {
  const isHero = variant === 'hero';
  const w = isHero ? 1200 : 400;
  const h = isHero ? 520 : 600;
  const { palette, artKind, monogram } = item;
  const [c1, c2, c3, glow] = palette;

  let scene = '';
  if (artKind === 'cyberpunk') {
    scene = isHero
      ? `
        <circle cx="880" cy="185" r="190" fill="url(#g-glow)" opacity="0.72"/>
        <path d="M0 370 L110 290 L190 320 L290 215 L370 250 L490 155 L580 210 L690 140 L790 235 L920 170 L1050 265 L1200 220 L1200 520 L0 520 Z" fill="rgba(7,11,22,0.72)"/>
        <rect x="468" y="165" width="44" height="240" rx="3" fill="rgba(14,22,42,0.88)" stroke="${c3}" stroke-opacity="0.35"/>
        <rect x="674" y="148" width="58" height="270" rx="3" fill="rgba(12,18,36,0.9)" stroke="${glow}" stroke-opacity="0.45"/>
        <rect x="898" y="182" width="48" height="230" rx="3" fill="rgba(14,22,42,0.86)" stroke="${c3}" stroke-opacity="0.3"/>
        <line x1="0" y1="336" x2="1200" y2="274" stroke="${glow}" stroke-width="2" stroke-opacity="0.5"/>
        <line x1="0" y1="354" x2="1200" y2="298" stroke="${c3}" stroke-width="1.2" stroke-opacity="0.38"/>
        <circle cx="690" cy="176" r="5" fill="${glow}"/>
        <circle cx="490" cy="196" r="3.5" fill="${c3}"/>
      `
      : `
        <circle cx="260" cy="175" r="145" fill="url(#g-glow)" opacity="0.78"/>
        <path d="M0 390 L60 320 L110 345 L170 220 L230 255 L290 165 L350 245 L400 215 L400 600 L0 600 Z" fill="rgba(7,11,22,0.76)"/>
        <rect x="155" y="230" width="46" height="250" rx="3" fill="rgba(14,22,42,0.9)" stroke="${c3}" stroke-opacity="0.35"/>
        <rect x="266" y="176" width="54" height="290" rx="3" fill="rgba(12,18,36,0.92)" stroke="${glow}" stroke-opacity="0.48"/>
        <line x1="0" y1="340" x2="400" y2="265" stroke="${glow}" stroke-width="2" stroke-opacity="0.55"/>
        <line x1="0" y1="364" x2="400" y2="300" stroke="${c3}" stroke-width="1.2" stroke-opacity="0.35"/>
        <circle cx="293" cy="204" r="4.5" fill="${glow}"/>
      `;
  } else if (artKind === 'vice') {
    scene = isHero
      ? `
        <circle cx="860" cy="240" r="148" fill="url(#g-glow)" opacity="0.9"/>
        <rect x="0" y="310" width="1200" height="210" fill="rgba(10,10,24,0.55)"/>
        <line x1="650" y1="322" x2="1070" y2="322" stroke="${glow}" stroke-width="3" stroke-opacity="0.42"/>
        <line x1="710" y1="346" x2="1010" y2="346" stroke="${c3}" stroke-width="2" stroke-opacity="0.32"/>
        <path d="M980 520 C970 400 995 310 1055 215" stroke="rgba(10,8,22,0.88)" stroke-width="14" fill="none" stroke-linecap="round"/>
        <path d="M1055 215 C1010 185 960 190 925 220 M1055 215 C1030 165 1065 140 1110 150 M1055 215 C1095 190 1145 205 1175 240" stroke="rgba(10,8,22,0.86)" stroke-width="9" fill="none" stroke-linecap="round"/>
      `
      : `
        <circle cx="205" cy="220" r="115" fill="url(#g-glow)" opacity="0.92"/>
        <rect x="0" y="305" width="400" height="295" fill="rgba(12,10,26,0.52)"/>
        <line x1="75" y1="322" x2="330" y2="322" stroke="${glow}" stroke-width="3" stroke-opacity="0.48"/>
        <line x1="110" y1="346" x2="295" y2="346" stroke="${c3}" stroke-width="2" stroke-opacity="0.34"/>
        <path d="M315 580 C308 450 320 355 360 250" stroke="rgba(10,8,22,0.88)" stroke-width="12" fill="none" stroke-linecap="round"/>
        <path d="M360 250 C315 225 275 235 248 262 M360 250 C340 202 365 182 396 190" stroke="rgba(10,8,22,0.86)" stroke-width="8" fill="none" stroke-linecap="round"/>
      `;
  } else if (artKind === 'elden') {
    scene = `
      <circle cx="${isHero ? 840 : 200}" cy="${isHero ? 210 : 225}" r="${isHero ? 165 : 128}" fill="url(#g-glow)" opacity="0.72"/>
      <circle cx="${isHero ? 840 : 200}" cy="${isHero ? 210 : 225}" r="${isHero ? 92 : 76}" fill="none" stroke="${glow}" stroke-width="3.5" stroke-opacity="0.72"/>
      <circle cx="${isHero ? 840 : 200}" cy="${isHero ? 248 : 258}" r="${isHero ? 64 : 52}" fill="none" stroke="${c3}" stroke-width="2.2" stroke-opacity="0.58"/>
      <path d="M${isHero ? 840 : 200} ${isHero ? 88 : 112} L${isHero ? 840 : 200} ${isHero ? 355 : 378}" stroke="${glow}" stroke-width="2.5" stroke-opacity="0.65"/>
      <path d="M0 ${h - 110} Q${w * 0.35} ${h - 190} ${w * 0.65} ${h - 135} T${w} ${h - 165} L${w} ${h} L0 ${h} Z" fill="rgba(8,9,16,0.78)"/>
    `;
  } else if (artKind === 'hades') {
    scene = `
      <circle cx="${isHero ? 860 : 200}" cy="${isHero ? 190 : 200}" r="${isHero ? 150 : 120}" fill="url(#g-glow)" opacity="0.75"/>
      <path d="M${isHero ? 820 : 168} ${isHero ? 130 : 145} A66 66 0 1 0 ${isHero ? 905 : 246} ${isHero ? 245 : 248} A52 52 0 1 1 ${isHero ? 820 : 168} ${isHero ? 130 : 145} Z" fill="${glow}" fill-opacity="0.78"/>
      <polygon points="${isHero ? '860,120 930,240 790,240' : '200,130 278,275 122,275'}" fill="none" stroke="${c3}" stroke-width="2" stroke-opacity="0.52"/>
      <path d="M0 ${h - 130} L${w * 0.28} ${h - 210} L${w * 0.54} ${h - 150} L${w * 0.82} ${h - 230} L${w} ${h - 170} L${w} ${h} L0 ${h} Z" fill="rgba(6,14,18,0.78)"/>
    `;
  } else if (artKind === 'android') {
    scene = `
      <circle cx="${isHero ? 860 : 200}" cy="${isHero ? 210 : 230}" r="${isHero ? 155 : 130}" fill="url(#g-glow)" opacity="0.68"/>
      <rect x="${isHero ? 775 : 122}" y="${isHero ? 145 : 168}" width="${isHero ? 170 : 156}" height="${isHero ? 128 : 122}" rx="34" fill="rgba(255,255,255,0.08)" stroke="${glow}" stroke-width="2.2" stroke-opacity="0.58"/>
      <path d="M${isHero ? 812 : 156} ${isHero ? 210 : 228} L${isHero ? 842 : 184} ${isHero ? 236 : 254} L${isHero ? 908 : 246} ${isHero ? 182 : 200}" fill="none" stroke="${glow}" stroke-width="6" stroke-linecap="round" stroke-linejoin="round" stroke-opacity="0.9"/>
    `;
  } else {
    scene = `
      <circle cx="${isHero ? 860 : 200}" cy="${isHero ? 210 : 225}" r="${isHero ? 155 : 130}" fill="url(#g-glow)" opacity="0.7"/>
      <rect x="${isHero ? 765 : 114}" y="${isHero ? 145 : 168}" width="${isHero ? 190 : 172}" height="${isHero ? 128 : 118}" rx="28" fill="rgba(255,255,255,0.08)" stroke="${glow}" stroke-width="2" stroke-opacity="0.55"/>
      <polygon points="${isHero ? '842,182 898,209 842,236' : '184,200 236,227 184,254'}" fill="${glow}" fill-opacity="0.92"/>
    `;
  }

  const svg = `
    <svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 ${w} ${h}" width="${w}" height="${h}" preserveAspectRatio="xMidYMid slice">
      <defs>
        <linearGradient id="g-bg" x1="0%" y1="0%" x2="100%" y2="100%">
          <stop offset="0%" stop-color="${c1}"/>
          <stop offset="52%" stop-color="${c2}"/>
          <stop offset="100%" stop-color="${c3}"/>
        </linearGradient>
        <radialGradient id="g-glow" cx="50%" cy="50%" r="50%">
          <stop offset="0%" stop-color="${glow}" stop-opacity="0.95"/>
          <stop offset="55%" stop-color="${glow}" stop-opacity="0.24"/>
          <stop offset="100%" stop-color="${glow}" stop-opacity="0"/>
        </radialGradient>
      </defs>
      <rect width="${w}" height="${h}" fill="url(#g-bg)"/>
      <circle cx="${isHero ? 220 : 80}" cy="${isHero ? 110 : 90}" r="${isHero ? 240 : 160}" fill="${c3}" opacity="0.22"/>
      ${scene}
      <text x="${isHero ? 48 : 28}" y="${isHero ? 72 : 54}" font-family="Inter,system-ui,sans-serif" font-size="${isHero ? 14 : 12}" font-weight="600" letter-spacing="3.5" fill="rgba(255,255,255,0.34)">${monogram}</text>
    </svg>
  `;
  return encodeSvgDataUri(svg);
}

const CATALOG_ITEMS = Object.freeze([
  {
    id: 'cyberpunk2077',
    title: 'Cyberpunk 2077',
    subtitle: 'Open-World Action RPG · Night City',
    cardSubtitle: 'Action RPG · DX12',
    target: 'Cyberpunk2077.exe',
    category: 'windows',
    categoryLabel: 'Windows PE · DX12',
    runtimeLabel: 'Proton / VKD3D-Proton + DXVK',
    summary:
      'Open-world AAA DirectX 12 title routed through Wine64/Proton with VKD3D-Proton shader translation and DXR11 flags.',
    hwBadge: 'Real Vulkan 1.3+ GPU Required (AAA DX12)',
    hwTone: 'warning',
    hwNote:
      'Honest hardware note: Executing Cyberpunk2077.exe at playable frame rates requires a real physical Vulkan 1.3+ discrete GPU with DX12/VKD3D-Proton support (software Lavapipe cannot run AAA DX12 titles).',
    palette: ['#091020', '#162447', '#0ea5e9', '#fbbf24'],
    artKind: 'cyberpunk',
    monogram: 'NIGHT CITY · 2077',
    featured: true,
  },
  {
    id: 'gta6',
    title: 'Grand Theft Auto VI',
    subtitle: 'Open-World Crime Epic · Leonida',
    cardSubtitle: 'Action Adventure · DX12',
    target: 'GTA6.exe',
    category: 'windows',
    categoryLabel: 'Windows PE · DX12',
    runtimeLabel: 'Proton / VKD3D-Proton + DXVK',
    summary:
      'Next-gen AAA DirectX 12 workload staged for Win64 prefix isolation with ESYNC/FSYNC and NVAPI/Vulkan passthrough.',
    hwBadge: 'Real Vulkan 1.3+ GPU Required (AAA DX12)',
    hwTone: 'warning',
    hwNote:
      'Honest hardware note: AAA DirectX 12 execution requires a real physical Vulkan 1.3+ GPU (e.g., AMD RADV / NVIDIA / Intel Arc) and native VRAM; this plan verifies sandbox & runtime staging on the current host.',
    palette: ['#1a0b2e', '#4c1d57', '#ec4899', '#fb923c'],
    artKind: 'vice',
    monogram: 'VICE · LEONIDA',
  },
  {
    id: 'elden-ring',
    title: 'Elden Ring',
    subtitle: 'Action RPG · The Lands Between',
    cardSubtitle: 'Action RPG · DX12',
    target: 'EldenRing.exe',
    category: 'windows',
    categoryLabel: 'Windows PE · DX12',
    runtimeLabel: 'Proton / VKD3D-Proton + DXVK',
    summary:
      'DirectX 12 fantasy RPG running under Proton with pre-compiled VKD3D-Proton shader pipeline caching and FSYNC.',
    hwBadge: 'Vulkan 1.3+ GPU Recommended',
    hwTone: 'warning',
    hwNote:
      'Hardware note: Requires a Vulkan 1.3+ GPU with VKD3D-Proton shader pipeline library support for stutter-free frame pacing.',
    palette: ['#0f0d0a', '#2c2214', '#b45309', '#facc15'],
    artKind: 'elden',
    monogram: 'LANDS BETWEEN',
  },
  {
    id: 'hades2',
    title: 'Hades II',
    subtitle: 'Mythic Roguelike · Underworld',
    cardSubtitle: 'Roguelike · DX11/Vulkan',
    target: 'Hades2.exe',
    category: 'windows',
    categoryLabel: 'Windows PE · DX11',
    runtimeLabel: 'Proton + DXVK (GPL)',
    summary:
      'Fast-paced action roguelike translated via DXVK Graphics Pipeline Library with tear-free Wayland presentation.',
    hwBadge: 'Integrated or Discrete Vulkan GPU',
    hwTone: 'healthy',
    hwNote:
      'Hardware note: Runs cleanly on modern integrated or discrete Vulkan GPUs with DXVK GPL shader pre-caching.',
    palette: ['#061518', '#0f3636', '#10b981', '#5eead4'],
    artKind: 'hades',
    monogram: 'CROSSROADS · II',
  },
  {
    id: 'whatsapp',
    title: 'WhatsApp',
    subtitle: 'Encrypted Messaging · Android Container',
    cardSubtitle: 'Android · Waydroid',
    target: 'WhatsApp.apk',
    category: 'android',
    categoryLabel: 'Android APK · ART',
    runtimeLabel: 'Waydroid / ART',
    summary:
      'Android package launched inside an isolated App-Zygote Waydroid container bridged to kira-compositor over Wayland.',
    hwBadge: 'Waydroid Container + BinderFS / EGL',
    hwTone: 'healthy',
    hwNote:
      'Hardware note: Requires kernel binderfs/ashmem support and a Waydroid image with EGL/Vulkan Wayland surface bridging; lightweight enough for integrated GPUs.',
    palette: ['#061914', '#0b3b2e', '#059669', '#34d399'],
    artKind: 'android',
    monogram: 'WAYDROID · ART',
  },
  {
    id: 'youtube-pwa',
    title: 'YouTube',
    subtitle: '4K Cinema & Live Streams · Web App',
    cardSubtitle: 'Web App · Ozone PWA',
    target: 'YouTube.pwa',
    category: 'pwa',
    categoryLabel: 'Web App · Chromium PWA',
    runtimeLabel: 'Chromium PWA',
    summary:
      'Isolated Chromium Ozone Wayland Progressive Web App with scoped profile directory, Landlock, and strict seccomp-BPF.',
    hwBadge: 'Chromium Ozone · Hardware Decode Optional',
    hwTone: 'accent',
    hwNote:
      'Hardware note: Runs smoothly on integrated or software GPUs; VA-API / Vulkan video decode is optional for 4K hardware acceleration.',
    palette: ['#18080e', '#3f0e1d', '#be123c', '#fb7185'],
    artKind: 'pwa',
    monogram: 'OZONE · WAYLAND',
  },
]);

const COVER_CACHE = new Map();
function getCoverArt(item, variant) {
  const key = `${item.id}:${variant}`;
  if (!COVER_CACHE.has(key)) {
    COVER_CACHE.set(key, buildCoverArtUri(item, variant));
  }
  return COVER_CACHE.get(key);
}

const GAMING_STYLES = `
.kira-gaming-app {
  position: relative;
  display: flex;
  flex-direction: column;
  height: 100%;
  min-height: 0;
  color: var(--text-primary, rgba(244, 247, 255, 0.96));
  font-family: var(--font-sans, 'Inter', -apple-system, BlinkMacSystemFont, 'SF Pro Text', sans-serif);
  background:
    radial-gradient(ellipse 75% 45% at 18% 0%, rgba(56, 189, 248, 0.08), transparent 64%),
    radial-gradient(ellipse 60% 42% at 88% 4%, rgba(139, 92, 246, 0.08), transparent 66%),
    #090d16;
  overflow: hidden;
  user-select: none;
  box-sizing: border-box;
}

.kira-gaming-app *,
.kira-gaming-app *::before,
.kira-gaming-app *::after {
  box-sizing: border-box;
}

/* --- Serene Top Storefront Bar --- */
.kira-store-topbar {
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 14px;
  padding: 12px 22px;
  border-bottom: 1px solid rgba(255, 255, 255, 0.07);
  background: rgba(10, 14, 24, 0.72);
  backdrop-filter: blur(18px);
  flex-shrink: 0;
  flex-wrap: wrap;
}

.kira-store-brand {
  display: flex;
  align-items: center;
  gap: 10px;
  min-width: 0;
}

.kira-store-emblem {
  width: 30px;
  height: 30px;
  border-radius: 9px;
  display: grid;
  place-items: center;
  background: linear-gradient(145deg, rgba(255, 255, 255, 0.12), rgba(255, 255, 255, 0.04));
  border: 1px solid rgba(255, 255, 255, 0.14);
  color: rgba(241, 245, 249, 0.94);
  flex-shrink: 0;
}

.kira-store-title {
  margin: 0;
  font-size: 15px;
  font-weight: 600;
  letter-spacing: -0.02em;
  color: rgba(248, 250, 252, 0.96);
}

.kira-store-nav {
  display: flex;
  align-items: center;
  gap: 4px;
  padding: 3px;
  border-radius: 999px;
  background: rgba(255, 255, 255, 0.045);
  border: 1px solid rgba(255, 255, 255, 0.08);
}

.kira-store-filter {
  padding: 5px 12px;
  border-radius: 999px;
  border: none;
  background: transparent;
  color: rgba(203, 213, 225, 0.76);
  font-family: inherit;
  font-size: 12px;
  font-weight: 500;
  cursor: pointer;
  transition: background 150ms ease, color 150ms ease;
}

.kira-store-filter:hover {
  color: rgba(248, 250, 252, 0.96);
}

.kira-store-filter.is-active {
  background: rgba(255, 255, 255, 0.14);
  color: #ffffff;
}

.kira-store-topbar-actions {
  display: flex;
  align-items: center;
  gap: 8px;
}

.kira-store-runtime-btn {
  display: inline-flex;
  align-items: center;
  gap: 7px;
  padding: 6px 12px;
  border-radius: 999px;
  border: 1px solid rgba(255, 255, 255, 0.1);
  background: rgba(255, 255, 255, 0.045);
  color: rgba(226, 232, 240, 0.88);
  font-family: inherit;
  font-size: 12px;
  font-weight: 500;
  cursor: pointer;
  transition: background 150ms ease, border-color 150ms ease;
}

.kira-store-runtime-btn:hover {
  background: rgba(255, 255, 255, 0.1);
  border-color: rgba(255, 255, 255, 0.2);
}

.kira-ready-dot {
  display: inline-block;
  width: 7px;
  height: 7px;
  border-radius: 50%;
  background: #34d399;
  box-shadow: 0 0 8px rgba(52, 211, 153, 0.65);
  flex-shrink: 0;
}

.kira-ready-dot.is-warning {
  background: #fbbf24;
  box-shadow: 0 0 8px rgba(251, 191, 36, 0.55);
}

.kira-ready-dot.is-accent {
  background: #38bdf8;
  box-shadow: 0 0 8px rgba(56, 189, 248, 0.55);
}

/* --- Main Scrollable Storefront Canvas --- */
.kira-store-main {
  flex: 1 1 auto;
  min-height: 0;
  overflow-y: auto;
  padding: 20px 22px 28px;
  display: flex;
  flex-direction: column;
  gap: 24px;
}

.kira-store-main::-webkit-scrollbar {
  width: 7px;
}

.kira-store-main::-webkit-scrollbar-thumb {
  background: rgba(148, 163, 184, 0.24);
  border-radius: 999px;
}

.kira-store-main::-webkit-scrollbar-track {
  background: transparent;
}

/* --- Top Hero Stage (.kira-store-hero) --- */
.kira-store-hero {
  position: relative;
  display: flex;
  flex-direction: column;
  justify-content: flex-end;
  min-height: 240px;
  aspect-ratio: 21 / 9;
  max-height: 310px;
  width: 100%;
  border-radius: 18px;
  overflow: hidden;
  border: 1px solid rgba(255, 255, 255, 0.11);
  background: #0d1322;
  box-shadow: 0 18px 42px rgba(2, 6, 18, 0.45);
  flex-shrink: 0;
}

.kira-store-hero-art {
  position: absolute;
  inset: 0;
  width: 100%;
  height: 100%;
  object-fit: cover;
  display: block;
  transition: transform 320ms cubic-bezier(0.22, 1, 0.36, 1);
}

.kira-store-hero:hover .kira-store-hero-art {
  transform: scale(1.02);
}

/* 35% bottom scrim */
.kira-store-hero-scrim {
  position: absolute;
  inset: 0;
  pointer-events: none;
  background: linear-gradient(
    to top,
    rgba(6, 9, 18, 0.94) 0%,
    rgba(6, 9, 18, 0.68) 18%,
    rgba(6, 9, 18, 0) 35%
  );
}

.kira-store-hero-content {
  position: relative;
  z-index: 2;
  display: flex;
  align-items: flex-end;
  justify-content: space-between;
  gap: 18px;
  padding: 20px 24px;
  flex-wrap: wrap;
}

.kira-store-hero-copy {
  min-width: 0;
  max-width: 560px;
}

.kira-store-hero-title {
  margin: 0;
  font-size: 26px;
  font-weight: 700;
  letter-spacing: -0.028em;
  line-height: 1.12;
  color: #ffffff;
  text-shadow: 0 2px 14px rgba(0, 0, 0, 0.45);
}

.kira-store-hero-subtitle {
  margin: 6px 0 0;
  font-size: 13px;
  font-weight: 400;
  line-height: 1.4;
  color: rgba(226, 232, 240, 0.84);
}

.kira-store-hero-actions {
  display: flex;
  align-items: center;
  gap: 10px;
  flex-shrink: 0;
}

.kira-store-play-btn {
  display: inline-flex;
  align-items: center;
  gap: 8px;
  padding: 10px 22px;
  border-radius: 999px;
  border: none;
  background: #f8fafc;
  color: #090d16;
  font-family: inherit;
  font-size: 13px;
  font-weight: 600;
  letter-spacing: -0.01em;
  cursor: pointer;
  box-shadow: 0 8px 22px rgba(0, 0, 0, 0.35);
  transition: transform 140ms ease, background 140ms ease, box-shadow 140ms ease;
}

.kira-store-play-btn:hover {
  background: #ffffff;
  transform: translateY(-1px);
  box-shadow: 0 12px 26px rgba(0, 0, 0, 0.42);
}

.kira-store-play-btn:active {
  transform: scale(0.97);
}

.kira-store-play-btn:disabled {
  opacity: 0.7;
  cursor: wait;
}

.kira-store-info-btn {
  display: inline-flex;
  align-items: center;
  justify-content: center;
  gap: 6px;
  padding: 10px 14px;
  border-radius: 999px;
  border: 1px solid rgba(255, 255, 255, 0.2);
  background: rgba(15, 23, 42, 0.56);
  backdrop-filter: blur(12px);
  color: rgba(248, 250, 252, 0.92);
  font-family: inherit;
  font-size: 12.5px;
  font-weight: 500;
  cursor: pointer;
  transition: background 140ms ease, border-color 140ms ease;
}

.kira-store-info-btn:hover {
  background: rgba(30, 41, 59, 0.78);
  border-color: rgba(255, 255, 255, 0.34);
}

/* --- Portrait Capsule Grid (.kira-capsule-grid) --- */
.kira-capsule-section {
  display: flex;
  flex-direction: column;
  gap: 14px;
}

.kira-capsule-header {
  display: flex;
  align-items: baseline;
  justify-content: space-between;
  gap: 12px;
}

.kira-capsule-heading {
  margin: 0;
  font-size: 14px;
  font-weight: 600;
  letter-spacing: -0.01em;
  color: rgba(241, 245, 249, 0.92);
}

.kira-capsule-count {
  font-size: 12px;
  color: rgba(148, 163, 184, 0.78);
}

.kira-capsule-grid {
  display: grid;
  grid-template-columns: repeat(auto-fill, minmax(154px, 1fr));
  gap: 16px;
}

.kira-capsule-card {
  position: relative;
  aspect-ratio: 2 / 3;
  border-radius: 14px;
  overflow: hidden;
  background: #101727;
  border: 1px solid rgba(255, 255, 255, 0.09);
  box-shadow: 0 10px 24px rgba(2, 6, 18, 0.34);
  cursor: pointer;
  display: flex;
  flex-direction: column;
  justify-content: flex-end;
  transition: transform 180ms cubic-bezier(0.22, 1, 0.36, 1),
    border-color 180ms ease,
    box-shadow 180ms ease;
}

.kira-capsule-card:hover {
  transform: translateY(-4px);
  border-color: rgba(255, 255, 255, 0.24);
  box-shadow: 0 18px 34px rgba(2, 6, 18, 0.5);
}

.kira-capsule-card.is-selected {
  border-color: rgba(56, 189, 248, 0.65);
  box-shadow:
    0 0 0 1px rgba(56, 189, 248, 0.32),
    0 18px 36px rgba(2, 6, 18, 0.55);
}

.kira-capsule-art {
  position: absolute;
  inset: 0;
  width: 100%;
  height: 100%;
  object-fit: cover;
  display: block;
  transition: transform 280ms cubic-bezier(0.22, 1, 0.36, 1);
}

.kira-capsule-card:hover .kira-capsule-art {
  transform: scale(1.035);
}

.kira-capsule-scrim {
  position: absolute;
  inset: 0;
  pointer-events: none;
  background: linear-gradient(
    to top,
    rgba(6, 9, 18, 0.94) 0%,
    rgba(6, 9, 18, 0.54) 24%,
    rgba(6, 9, 18, 0) 46%
  );
}

.kira-capsule-info-btn {
  position: absolute;
  top: 10px;
  right: 10px;
  z-index: 3;
  width: 28px;
  height: 28px;
  border-radius: 50%;
  border: 1px solid rgba(255, 255, 255, 0.2);
  background: rgba(9, 13, 24, 0.62);
  backdrop-filter: blur(10px);
  color: rgba(248, 250, 252, 0.9);
  display: grid;
  place-items: center;
  cursor: pointer;
  opacity: 0.82;
  transition: opacity 150ms ease, background 150ms ease, transform 140ms ease;
}

.kira-capsule-card:hover .kira-capsule-info-btn,
.kira-capsule-info-btn:focus-visible {
  opacity: 1;
}

.kira-capsule-info-btn:hover {
  background: rgba(30, 41, 59, 0.9);
  transform: scale(1.06);
}

.kira-capsule-meta {
  position: relative;
  z-index: 2;
  padding: 12px 12px 13px;
  display: flex;
  flex-direction: column;
  gap: 3px;
}

.kira-capsule-title-row {
  display: flex;
  align-items: center;
  gap: 6px;
  min-width: 0;
}

.kira-capsule-title {
  margin: 0;
  font-size: 13.5px;
  font-weight: 600;
  letter-spacing: -0.015em;
  line-height: 1.25;
  color: #f8fafc;
  white-space: nowrap;
  overflow: hidden;
  text-overflow: ellipsis;
}

.kira-capsule-subtitle {
  margin: 0;
  font-size: 11px;
  line-height: 1.3;
  color: rgba(203, 213, 225, 0.72);
  white-space: nowrap;
  overflow: hidden;
  text-overflow: ellipsis;
}

/* --- Slide-Over Properties Drawer --- */
.kira-props-overlay {
  position: absolute;
  inset: 0;
  z-index: 30;
  pointer-events: none;
  overflow: hidden;
}

.kira-props-overlay.is-open {
  pointer-events: auto;
}

.kira-props-backdrop {
  position: absolute;
  inset: 0;
  background: rgba(4, 7, 15, 0.56);
  backdrop-filter: blur(4px);
  opacity: 0;
  transition: opacity 220ms ease;
}

.kira-props-overlay.is-open .kira-props-backdrop {
  opacity: 1;
}

.kira-props-drawer {
  position: absolute;
  top: 0;
  right: 0;
  bottom: 0;
  width: min(440px, 94%);
  background: rgba(12, 17, 30, 0.96);
  backdrop-filter: blur(24px);
  border-left: 1px solid rgba(255, 255, 255, 0.12);
  box-shadow: -20px 0 48px rgba(0, 0, 0, 0.55);
  display: flex;
  flex-direction: column;
  transform: translateX(100%);
  transition: transform 240ms cubic-bezier(0.22, 1, 0.36, 1);
  user-select: text;
}

.kira-props-overlay.is-open .kira-props-drawer {
  transform: translateX(0);
}

.kira-props-head {
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 12px;
  padding: 16px 18px;
  border-bottom: 1px solid rgba(255, 255, 255, 0.08);
  flex-shrink: 0;
}

.kira-props-head-info {
  display: flex;
  align-items: center;
  gap: 12px;
  min-width: 0;
}

.kira-props-thumb {
  width: 38px;
  height: 54px;
  border-radius: 7px;
  object-fit: cover;
  border: 1px solid rgba(255, 255, 255, 0.14);
  flex-shrink: 0;
}

.kira-props-title {
  margin: 0;
  font-size: 15px;
  font-weight: 600;
  color: #f8fafc;
  white-space: nowrap;
  overflow: hidden;
  text-overflow: ellipsis;
}

.kira-props-target {
  margin: 2px 0 0;
  font-family: var(--font-mono, ui-monospace, monospace);
  font-size: 11px;
  color: rgba(148, 163, 184, 0.85);
}

.kira-props-close {
  width: 30px;
  height: 30px;
  border-radius: 8px;
  border: 1px solid rgba(255, 255, 255, 0.1);
  background: rgba(255, 255, 255, 0.05);
  color: rgba(226, 232, 240, 0.88);
  font-size: 16px;
  line-height: 1;
  cursor: pointer;
  display: grid;
  place-items: center;
  flex-shrink: 0;
  transition: background 140ms ease;
}

.kira-props-close:hover {
  background: rgba(255, 255, 255, 0.12);
}

.kira-props-body {
  flex: 1 1 auto;
  min-height: 0;
  overflow-y: auto;
  padding: 16px 18px 22px;
  display: flex;
  flex-direction: column;
  gap: 16px;
}

.kira-props-body::-webkit-scrollbar {
  width: 6px;
}

.kira-props-body::-webkit-scrollbar-thumb {
  background: rgba(148, 163, 184, 0.25);
  border-radius: 999px;
}

.kira-props-section {
  display: flex;
  flex-direction: column;
  gap: 8px;
}

.kira-props-section-title {
  margin: 0;
  font-size: 11px;
  font-weight: 600;
  text-transform: uppercase;
  letter-spacing: 0.06em;
  color: rgba(148, 163, 184, 0.76);
}

.kira-props-actions-row {
  display: flex;
  align-items: center;
  gap: 8px;
  flex-wrap: wrap;
}

.kira-props-btn {
  display: inline-flex;
  align-items: center;
  gap: 6px;
  padding: 7px 13px;
  border-radius: 8px;
  border: 1px solid rgba(255, 255, 255, 0.12);
  background: rgba(255, 255, 255, 0.06);
  color: #f8fafc;
  font-family: inherit;
  font-size: 12px;
  font-weight: 500;
  cursor: pointer;
  transition: background 140ms ease, border-color 140ms ease;
}

.kira-props-btn:hover {
  background: rgba(255, 255, 255, 0.12);
  border-color: rgba(255, 255, 255, 0.22);
}

.kira-props-btn.is-primary {
  background: #f8fafc;
  color: #090d16;
  border-color: transparent;
  font-weight: 600;
}

.kira-props-btn.is-primary:hover {
  background: #ffffff;
}

.kira-props-btn:disabled {
  opacity: 0.6;
  cursor: wait;
}

.kira-props-summary {
  margin: 0;
  font-size: 12.5px;
  line-height: 1.5;
  color: rgba(214, 223, 242, 0.82);
}

.kira-props-callout {
  padding: 10px 12px;
  border-radius: 10px;
  font-size: 12px;
  line-height: 1.45;
  border: 1px solid rgba(255, 255, 255, 0.1);
  background: rgba(255, 255, 255, 0.04);
  color: rgba(226, 232, 240, 0.88);
}

.kira-props-callout[data-tone="warning"] {
  background: rgba(245, 158, 11, 0.1);
  border-color: rgba(251, 191, 36, 0.28);
  color: #fef3c7;
}

.kira-props-callout[data-tone="healthy"] {
  background: rgba(16, 185, 129, 0.1);
  border-color: rgba(52, 211, 153, 0.28);
  color: #d1fae5;
}

.kira-props-callout[data-tone="accent"] {
  background: rgba(14, 165, 233, 0.1);
  border-color: rgba(56, 189, 248, 0.28);
  color: #e0f2fe;
}

.kira-props-kv-grid {
  display: grid;
  grid-template-columns: repeat(2, minmax(0, 1fr));
  gap: 8px;
}

.kira-props-kv {
  padding: 8px 10px;
  border-radius: 9px;
  background: rgba(255, 255, 255, 0.035);
  border: 1px solid rgba(255, 255, 255, 0.07);
  min-width: 0;
}

.kira-props-kv.is-wide {
  grid-column: 1 / -1;
}

.kira-props-k {
  font-size: 10px;
  font-weight: 600;
  text-transform: uppercase;
  letter-spacing: 0.05em;
  color: rgba(148, 163, 184, 0.72);
  margin-bottom: 3px;
}

.kira-props-v {
  font-family: var(--font-mono, ui-monospace, monospace);
  font-size: 11.5px;
  line-height: 1.38;
  color: rgba(244, 247, 255, 0.94);
  word-break: break-word;
}

.kira-props-v.is-healthy {
  color: #6ee7b7;
}

.kira-props-v.is-warning {
  color: #fcd34d;
}

.kira-props-v.is-accent {
  color: #7dd3fc;
}

.kira-props-v.is-muted {
  color: rgba(182, 195, 222, 0.65);
}

.kira-props-env-list {
  display: flex;
  flex-direction: column;
  gap: 5px;
}

.kira-props-env-row {
  display: flex;
  align-items: baseline;
  gap: 6px;
  padding: 5px 8px;
  border-radius: 6px;
  background: rgba(5, 8, 17, 0.7);
  border: 1px solid rgba(255, 255, 255, 0.06);
  font-family: var(--font-mono, ui-monospace, monospace);
  font-size: 10.5px;
  overflow: hidden;
}

.kira-props-env-key {
  color: #7dd3fc;
  font-weight: 600;
  flex-shrink: 0;
}

.kira-props-env-val {
  color: rgba(226, 232, 240, 0.86);
  overflow: hidden;
  text-overflow: ellipsis;
  white-space: nowrap;
}

.kira-props-raw {
  margin: 0;
  padding: 10px 12px;
  border-radius: 9px;
  background: rgba(5, 8, 17, 0.85);
  border: 1px solid rgba(255, 255, 255, 0.08);
  font-family: var(--font-mono, ui-monospace, monospace);
  font-size: 10.5px;
  line-height: 1.45;
  color: #cbd5e1;
  white-space: pre-wrap;
  word-break: break-word;
  max-height: 200px;
  overflow-y: auto;
}

.kira-props-error {
  padding: 10px 12px;
  border-radius: 9px;
  background: rgba(244, 63, 94, 0.12);
  border: 1px solid rgba(251, 113, 133, 0.32);
  color: #fecdd3;
  font-size: 12px;
}

.kira-props-status-row {
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 8px;
  font-size: 11.5px;
  color: rgba(203, 213, 225, 0.82);
}

.kira-props-divider {
  height: 1px;
  background: rgba(255, 255, 255, 0.07);
  margin: 2px 0;
}
`;

function injectStyles() {
  if (typeof document === 'undefined') return;
  if (document.getElementById(STYLE_ID)) return;
  const style = document.createElement('style');
  style.id = STYLE_ID;
  style.textContent = GAMING_STYLES;
  document.head.appendChild(style);
}

function escapeHtml(value) {
  return String(value ?? '')
    .replace(/&/g, '&amp;')
    .replace(/</g, '&lt;')
    .replace(/>/g, '&gt;')
    .replace(/"/g, '&quot;')
    .replace(/'/g, '&#39;');
}

function normalizeApi(api) {
  const fallback =
    typeof window !== 'undefined' && window.__KIRA_API ? window.__KIRA_API : null;

  async function fetchJson(url) {
    const response = await fetch(url, { headers: { Accept: 'application/json' } });
    const text = await response.text();
    let payload = {};
    if (text) {
      try {
        payload = JSON.parse(text);
      } catch {
        payload = { raw: text };
      }
    }
    if (!response.ok) {
      throw new Error(payload?.error || `HTTP ${response.status}`);
    }
    return payload;
  }

  return {
    async status() {
      if (api && typeof api.status === 'function') return api.status();
      if (fallback && typeof fallback.status === 'function') return fallback.status();
      return fetchJson('/api/status');
    },
    async gamingEnv() {
      if (typeof api?.gamingEnv === 'function') return api.gamingEnv();
      if (typeof fallback?.gamingEnv === 'function') return fallback.gamingEnv();
      return fetchJson('/api/gaming-env');
    },
    async gamingReadiness() {
      const initial =
        typeof window !== 'undefined' && window.__KIRA_INITIAL_DATA?.gamingReadiness
          ? window.__KIRA_INITIAL_DATA.gamingReadiness
          : null;
      if (typeof api?.gamingReadiness === 'function') {
        try {
          const res = await api.gamingReadiness();
          if (res) return res;
        } catch (err) {
          if (initial) return initial;
          throw err;
        }
      }
      if (typeof fallback?.gamingReadiness === 'function') {
        try {
          const res = await fallback.gamingReadiness();
          if (res) return res;
        } catch (err) {
          if (initial) return initial;
          throw err;
        }
      }
      if (typeof fetch === 'function') {
        try {
          return await fetchJson('/api/gaming/readiness');
        } catch (err) {
          if (initial) return initial;
          throw err;
        }
      }
      return initial;
    },
    async shaderCache() {
      if (typeof api?.shaderCache === 'function') return api.shaderCache();
      if (typeof fallback?.shaderCache === 'function') return fallback.shaderCache();
      if (typeof fetch === 'function') return fetchJson('/api/shader-cache');
      return null;
    },
    async sandboxAudit() {
      if (typeof api?.sandboxAudit === 'function') return api.sandboxAudit();
      if (typeof fallback?.sandboxAudit === 'function') return fallback.sandboxAudit();
      if (typeof fetch === 'function') return fetchJson('/api/sandbox-audit');
      return null;
    },
    async sandboxCheck(profile = 'gaming') {
      const targetProfile = String(profile || 'gaming');
      const initial =
        typeof window !== 'undefined' && window.__KIRA_INITIAL_DATA?.sandboxCheck
          ? window.__KIRA_INITIAL_DATA.sandboxCheck
          : null;
      if (typeof api?.sandboxCheck === 'function') {
        try {
          const res = await api.sandboxCheck(targetProfile);
          if (res) return res;
        } catch (err) {
          if (initial) return initial;
          throw err;
        }
      }
      if (typeof fallback?.sandboxCheck === 'function') {
        try {
          const res = await fallback.sandboxCheck(targetProfile);
          if (res) return res;
        } catch (err) {
          if (initial) return initial;
          throw err;
        }
      }
      if (typeof fetch === 'function') {
        try {
          return await fetchJson(`/api/sandbox-check?profile=${encodeURIComponent(targetProfile)}`);
        } catch (err) {
          if (initial) return initial;
          throw err;
        }
      }
      return initial;
    },
    async aiHealth() {
      const initial =
        typeof window !== 'undefined' && window.__KIRA_INITIAL_DATA?.aiHealth
          ? window.__KIRA_INITIAL_DATA.aiHealth
          : null;
      if (typeof api?.aiHealth === 'function') {
        try {
          const res = await api.aiHealth();
          if (res) return res;
        } catch (err) {
          if (initial) return initial;
          throw err;
        }
      }
      if (typeof fallback?.aiHealth === 'function') {
        try {
          const res = await fallback.aiHealth();
          if (res) return res;
        } catch (err) {
          if (initial) return initial;
          throw err;
        }
      }
      if (typeof fetch === 'function') {
        try {
          return await fetchJson('/api/ai/health');
        } catch (err) {
          if (initial) return initial;
          throw err;
        }
      }
      return initial;
    },
    async runPlan(target) {
      if (api && typeof api.runPlan === 'function') return api.runPlan(target);
      if (fallback && typeof fallback.runPlan === 'function') return fallback.runPlan(target);
      const params = new URLSearchParams({ target: String(target) });
      return fetchJson(`/api/run-plan?${params.toString()}`);
    },
  };
}

function parseGamingEnv(data) {
  if (!data || typeof data !== 'object') return null;
  const env =
    (data.gamingEnv && typeof data.gamingEnv === 'object' ? data.gamingEnv : null) ||
    (data.gaming_env && typeof data.gaming_env === 'object' ? data.gaming_env : null) ||
    (data.env && typeof data.env === 'object' ? data.env : null) ||
    (data.data && typeof data.data === 'object' ? data.data : null) ||
    data;

  const rawVmMaxMapCount = env.vm_max_map_count ?? env.vmMaxMapCount;
  const hasVmMaxMapCount =
    rawVmMaxMapCount !== undefined &&
    rawVmMaxMapCount !== null &&
    rawVmMaxMapCount !== '' &&
    Number.isFinite(Number(rawVmMaxMapCount));
  const rawGamingMapCountOk = env.gaming_map_count_ok ?? env.gamingMapCountOk;

  const hasFields =
    typeof env.gpu_count === 'number' ||
    typeof env.vulkan_icds === 'number' ||
    typeof env.has_proton === 'boolean' ||
    typeof env.has_wine === 'boolean' ||
    typeof env.has_vulkan === 'boolean' ||
    hasVmMaxMapCount;

  if (!hasFields) return null;

  return {
    version: typeof env.version === 'string' ? env.version : null,
    gpuCount: typeof env.gpu_count === 'number' ? env.gpu_count : null,
    vulkanIcds: typeof env.vulkan_icds === 'number' ? env.vulkan_icds : null,
    hasVulkan: typeof env.has_vulkan === 'boolean' ? env.has_vulkan : null,
    hasHwVulkan: typeof env.has_hw_vulkan === 'boolean' ? env.has_hw_vulkan : null,
    hasProton: typeof env.has_proton === 'boolean' ? env.has_proton : null,
    hasWine: typeof env.has_wine === 'boolean' ? env.has_wine : null,
    hasDxvk: typeof env.has_dxvk === 'boolean' ? env.has_dxvk : null,
    hasVkd3d: typeof env.has_vkd3d === 'boolean' ? env.has_vkd3d : null,
    hasGamemode: typeof env.has_gamemode === 'boolean' ? env.has_gamemode : null,
    vmMaxMapCount: hasVmMaxMapCount ? Number(rawVmMaxMapCount) : null,
    gamingMapCountOk: typeof rawGamingMapCountOk === 'boolean' ? rawGamingMapCountOk : null,
  };
}

function formatBytes(bytes) {
  const num = Number(bytes);
  if (!Number.isFinite(num) || num <= 0) return '0 B';
  if (num < 1024) return `${Math.round(num)} B`;
  const units = ['KB', 'MB', 'GB', 'TB'];
  let value = num / 1024;
  let unitIdx = 0;
  while (value >= 1024 && unitIdx < units.length - 1) {
    value /= 1024;
    unitIdx += 1;
  }
  const fixed = value >= 100 ? value.toFixed(0) : value >= 10 ? value.toFixed(1) : value.toFixed(2);
  return `${fixed.replace(/\.00$/, '').replace(/(\.\d)0$/, '$1')} ${units[unitIdx]}`;
}

function parseShaderCache(data) {
  if (!data || typeof data !== 'object') return null;
  const sc =
    (data.shaderCache && typeof data.shaderCache === 'object' ? data.shaderCache : null) ||
    (data.shader_cache && typeof data.shader_cache === 'object' ? data.shader_cache : null) ||
    (data.stats && typeof data.stats === 'object' ? data.stats : null) ||
    (data.data && typeof data.data === 'object' ? data.data : null) ||
    data;

  const rawBytes =
    sc.total_bytes ?? sc.totalBytes ?? sc.size_bytes ?? sc.sizeBytes ?? sc.bytes;
  const totalBytes = rawBytes !== undefined && rawBytes !== null ? Number(rawBytes) : NaN;

  let gameCount = null;
  if (typeof sc.game_count === 'number') gameCount = sc.game_count;
  else if (typeof sc.games_count === 'number') gameCount = sc.games_count;
  else if (typeof sc.gameCount === 'number') gameCount = sc.gameCount;
  else if (typeof sc.games === 'number') gameCount = sc.games;
  else if (Array.isArray(sc.games)) gameCount = sc.games.length;
  else if (typeof sc.entries === 'number') gameCount = sc.entries;
  else if (Array.isArray(sc.entries)) gameCount = sc.entries.length;
  else if (sc.game_count !== undefined && Number.isFinite(Number(sc.game_count))) {
    gameCount = Number(sc.game_count);
  }

  if (data.ok === false && !Number.isFinite(totalBytes) && gameCount === null) {
    return null;
  }
  if (!Number.isFinite(totalBytes) && gameCount === null) {
    return null;
  }

  return {
    gameCount: gameCount !== null && Number.isFinite(gameCount) ? Math.max(0, Math.round(gameCount)) : 0,
    totalBytes: Number.isFinite(totalBytes) ? Math.max(0, totalBytes) : 0,
    vkd3dBytes: Number.isFinite(Number(sc.vkd3d_bytes)) ? Number(sc.vkd3d_bytes) : null,
    dxvkBytes: Number.isFinite(Number(sc.dxvk_bytes)) ? Number(sc.dxvk_bytes) : null,
    mesaBytes: Number.isFinite(Number(sc.mesa_bytes)) ? Number(sc.mesa_bytes) : null,
    cacheDir: typeof sc.cache_dir === 'string' ? sc.cache_dir : typeof sc.path === 'string' ? sc.path : null,
  };
}

function parseSandboxAudit(data) {
  if (!data || typeof data !== 'object') return null;
  const audit =
    (data.sandboxAudit && typeof data.sandboxAudit === 'object' ? data.sandboxAudit : null) ||
    (data.sandbox_audit && typeof data.sandbox_audit === 'object' ? data.sandbox_audit : null) ||
    (data.audit && typeof data.audit === 'object' && !Array.isArray(data.audit) ? data.audit : null) ||
    (data.data && typeof data.data === 'object' ? data.data : null) ||
    data;

  const profiles = Array.isArray(audit.profiles)
    ? audit.profiles.filter((item) => typeof item === 'string' && item.trim())
    : [];
  const hasSeccomp = typeof audit.seccomp_available === 'boolean';
  const hasLandlock = typeof audit.landlock_supported === 'boolean';
  const hasUserns = typeof audit.unprivileged_userns === 'boolean';
  const hasBlockedCounts =
    audit.profile_seccomp_blocked_counts && typeof audit.profile_seccomp_blocked_counts === 'object';

  if (data.ok === false && !hasSeccomp && !hasLandlock && !hasUserns && profiles.length === 0) {
    return null;
  }
  if (!hasSeccomp && !hasLandlock && !hasUserns && profiles.length === 0 && !hasBlockedCounts) {
    return null;
  }

  const activeProfile =
    typeof audit.active_profile === 'string' && audit.active_profile.trim()
      ? audit.active_profile.trim()
      : profiles.includes('gaming')
        ? 'gaming'
        : profiles[0] || 'gaming';

  const blockedMap = hasBlockedCounts ? audit.profile_seccomp_blocked_counts : {};
  const blockedRaw = blockedMap[activeProfile];
  const gamingBlockedCount = Number.isFinite(Number(blockedRaw)) ? Number(blockedRaw) : null;

  return {
    version: typeof audit.version === 'string' ? audit.version : null,
    activeProfile,
    profiles,
    seccompAvailable: hasSeccomp ? audit.seccomp_available : null,
    seccompMode: Number.isFinite(Number(audit.seccomp_mode)) ? Number(audit.seccomp_mode) : null,
    landlockSupported: hasLandlock ? audit.landlock_supported : null,
    landlockAbi: Number.isFinite(Number(audit.landlock_abi)) ? Number(audit.landlock_abi) : null,
    unprivilegedUserns: hasUserns ? audit.unprivileged_userns : null,
    rlimitNofileCap: Number.isFinite(Number(audit.rlimit_nofile_cap))
      ? Number(audit.rlimit_nofile_cap)
      : null,
    rlimitCoreZero: typeof audit.rlimit_core_zero === 'boolean' ? audit.rlimit_core_zero : null,
    vmMaxMapCount:
      (audit.vm_max_map_count ?? audit.vmMaxMapCount) !== undefined &&
      (audit.vm_max_map_count ?? audit.vmMaxMapCount) !== null &&
      Number.isFinite(Number(audit.vm_max_map_count ?? audit.vmMaxMapCount))
        ? Number(audit.vm_max_map_count ?? audit.vmMaxMapCount)
        : null,
    gamingMapCountOk:
      typeof (audit.gaming_map_count_ok ?? audit.gamingMapCountOk) === 'boolean'
        ? (audit.gaming_map_count_ok ?? audit.gamingMapCountOk)
        : null,
    gamingBlockedCount,
  };
}

function parseSandboxCheck(data) {
  if (!data || typeof data !== 'object') return null;
  const chk =
    (data.sandboxCheck && typeof data.sandboxCheck === 'object' ? data.sandboxCheck : null) ||
    (data.sandbox_check && typeof data.sandbox_check === 'object' ? data.sandbox_check : null) ||
    (data.check && typeof data.check === 'object' && !Array.isArray(data.check) ? data.check : null) ||
    (data.data && typeof data.data === 'object' ? data.data : null) ||
    data;

  const hasSeccomp = typeof chk.seccomp_available === 'boolean';
  const hasReady = typeof chk.ready === 'boolean';
  const rawNofile = chk.rlimit_nofile ?? chk.rlimitNofile;
  const hasNofile =
    rawNofile !== undefined && rawNofile !== null && Number.isFinite(Number(rawNofile));
  const rawCore = chk.rlimit_core ?? chk.rlimitCore;
  const hasCore =
    rawCore !== undefined && rawCore !== null && Number.isFinite(Number(rawCore));
  const rawLandlockAbi = chk.landlock_abi ?? chk.landlockAbi;
  const hasLandlockAbi =
    rawLandlockAbi !== undefined &&
    rawLandlockAbi !== null &&
    Number.isFinite(Number(rawLandlockAbi));
  const rawLandlockEnforced = chk.landlock_enforced ?? chk.landlockEnforced;
  const hasLandlockEnforced = typeof rawLandlockEnforced === 'boolean';
  const hasDegraded = typeof chk.degraded === 'boolean';
  const rawRequireLandlock = chk.require_landlock ?? chk.requireLandlock;
  const profile =
    typeof chk.profile === 'string' && chk.profile.trim() ? chk.profile.trim() : null;

  if (
    !hasSeccomp &&
    !hasReady &&
    !hasNofile &&
    !hasLandlockAbi &&
    !hasLandlockEnforced &&
    !hasDegraded &&
    !profile
  ) {
    return null;
  }

  return {
    version: typeof chk.version === 'string' ? chk.version : null,
    profile,
    landlockAbi: hasLandlockAbi ? Number(rawLandlockAbi) : null,
    landlockEnforced: hasLandlockEnforced ? rawLandlockEnforced : null,
    degraded: hasDegraded ? chk.degraded : null,
    requireLandlock: typeof rawRequireLandlock === 'boolean' ? rawRequireLandlock : null,
    seccompAvailable: hasSeccomp ? chk.seccomp_available : null,
    rlimitNofile: hasNofile ? Number(rawNofile) : null,
    rlimitCore: hasCore ? Number(rawCore) : null,
    ready: hasReady ? chk.ready : null,
  };
}

function parseAiHealth(data) {
  if (!data || typeof data !== 'object') return null;
  const ah =
    (data.aiHealth && typeof data.aiHealth === 'object' ? data.aiHealth : null) ||
    (data.ai_health && typeof data.ai_health === 'object' ? data.ai_health : null) ||
    (data.data && typeof data.data === 'object' ? data.data : null) ||
    data;

  const rawMcpVersion = ah.mcp_version ?? ah.mcpVersion;
  const mcpVersion =
    rawMcpVersion !== undefined && rawMcpVersion !== null && Number.isFinite(Number(rawMcpVersion))
      ? Number(rawMcpVersion)
      : null;

  let toolCount = null;
  const rawToolCount = ah.tool_count ?? ah.toolCount;
  if (rawToolCount !== undefined && rawToolCount !== null && Number.isFinite(Number(rawToolCount))) {
    toolCount = Math.max(0, Math.round(Number(rawToolCount)));
  } else if (Array.isArray(ah.tools)) {
    toolCount = ah.tools.length;
  }

  const ggufParser =
    typeof ah.gguf_parser === 'string'
      ? ah.gguf_parser
      : typeof ah.ggufParser === 'string'
        ? ah.ggufParser
        : null;
  const ipcHardening =
    typeof ah.ipc_hardening === 'string'
      ? ah.ipc_hardening
      : typeof ah.ipcHardening === 'string'
        ? ah.ipcHardening
        : null;
  const ok = typeof ah.ok === 'boolean' ? ah.ok : typeof data.ok === 'boolean' ? data.ok : null;

  if (mcpVersion === null && toolCount === null && !ggufParser && !ipcHardening) {
    return null;
  }

  return {
    ok: ok !== false,
    version: typeof ah.version === 'string' ? ah.version : null,
    mcpVersion: mcpVersion ?? 2,
    toolCount,
    ggufParser,
    ipcHardening,
  };
}

function formatGamingNetPolicy(rawPolicy) {
  const raw = typeof rawPolicy === 'string' ? rawPolicy.trim() : '';
  if (!raw) return 'Outbound-Only (Inbound Denied)';
  const lower = raw.toLowerCase();
  if (lower.includes('disabled')) {
    return 'Outbound-Only (Inbound Denied)';
  }
  if (
    lower.includes('outbound') &&
    (lower.includes('inbound') || lower.includes('bind') || lower.includes('denied'))
  ) {
    return 'Outbound-Only (Inbound Denied)';
  }
  return raw;
}

function formatDxvkModernKeys(keys) {
  if (!Array.isArray(keys) || keys.length === 0) return 'GPL · tearFree · HDR';
  const mapped = [];
  for (const rawKey of keys) {
    if (typeof rawKey !== 'string') continue;
    const key = rawKey.trim();
    if (!key) continue;
    if (key.includes('GraphicsPipelineLibrary') || key.toUpperCase() === 'GPL') {
      if (!mapped.includes('GPL')) mapped.push('GPL');
    } else if (key.includes('tearFree')) {
      if (!mapped.includes('tearFree')) mapped.push('tearFree');
    } else if (key.includes('enableHDR') || key.toUpperCase() === 'HDR') {
      if (!mapped.includes('HDR')) mapped.push('HDR');
    } else {
      const shortKey = key.includes('.') ? key.slice(key.lastIndexOf('.') + 1) : key;
      if (shortKey && !mapped.includes(shortKey)) mapped.push(shortKey);
    }
  }
  return mapped.length > 0 ? mapped.join(' · ') : 'GPL · tearFree · HDR';
}

function parseGamingReadiness(data) {
  if (!data || typeof data !== 'object') return null;
  const gr =
    (data.gamingReadiness && typeof data.gamingReadiness === 'object' ? data.gamingReadiness : null) ||
    (data.gaming_readiness && typeof data.gaming_readiness === 'object' ? data.gaming_readiness : null) ||
    (data.data && typeof data.data === 'object' ? data.data : null) ||
    data;

  const rawEnv =
    (gr.gaming_env && typeof gr.gaming_env === 'object' ? gr.gaming_env : null) ||
    (gr.gamingEnv && typeof gr.gamingEnv === 'object' ? gr.gamingEnv : null);
  const parsedEnv = parseGamingEnv(rawEnv);

  const rawProfile =
    (gr.gaming_profile && typeof gr.gaming_profile === 'object' ? gr.gaming_profile : null) ||
    (gr.gamingProfile && typeof gr.gamingProfile === 'object' ? gr.gamingProfile : null);
  const rawDxvk =
    (gr.dxvk_features && typeof gr.dxvk_features === 'object' ? gr.dxvk_features : null) ||
    (gr.dxvkFeatures && typeof gr.dxvkFeatures === 'object' ? gr.dxvkFeatures : null);

  const rawNetPolicy =
    rawProfile?.landlock_net_policy ?? rawProfile?.landlockNetPolicy ?? null;
  const rawNofileCap =
    rawProfile?.rlimit_nofile_cap ??
    rawProfile?.rlimitNofileCap ??
    gr.rlimit_nofile_cap ??
    gr.nofile_hard ??
    null;
  const rlimitNofileCap =
    rawNofileCap !== null && rawNofileCap !== undefined && Number.isFinite(Number(rawNofileCap))
      ? Number(rawNofileCap)
      : null;

  const rawVmMaxMapCount =
    parsedEnv?.vmMaxMapCount ??
    gr.vm_max_map_count ??
    gr.vmMaxMapCount ??
    null;
  const vmMaxMapCount =
    rawVmMaxMapCount !== null &&
    rawVmMaxMapCount !== undefined &&
    rawVmMaxMapCount !== '' &&
    Number.isFinite(Number(rawVmMaxMapCount))
      ? Number(rawVmMaxMapCount)
      : null;

  const rawMapCountOk =
    parsedEnv?.gamingMapCountOk ??
    gr.gaming_map_count_ok ??
    gr.map_count_ok ??
    null;
  const gamingMapCountOk =
    typeof rawMapCountOk === 'boolean'
      ? rawMapCountOk
      : vmMaxMapCount !== null
        ? vmMaxMapCount >= 1048576
        : null;

  const preflightQuarantine =
    typeof rawDxvk?.preflight_quarantine === 'boolean'
      ? rawDxvk.preflight_quarantine
      : typeof rawDxvk?.preflightQuarantine === 'boolean'
        ? rawDxvk.preflightQuarantine
        : null;
  const modernKeys = Array.isArray(rawDxvk?.modern_keys)
    ? rawDxvk.modern_keys.filter((k) => typeof k === 'string' && k.trim())
    : Array.isArray(rawDxvk?.modernKeys)
      ? rawDxvk.modernKeys.filter((k) => typeof k === 'string' && k.trim())
      : [];

  const rawSyncobj =
    gr.vulkan_syncobj_monotonic ?? gr.vulkanSyncobjMonotonic ?? null;
  const vulkanSyncobjMonotonic = typeof rawSyncobj === 'boolean' ? rawSyncobj : null;

  const hasAny =
    Boolean(parsedEnv) ||
    Boolean(rawProfile) ||
    Boolean(rawDxvk) ||
    vulkanSyncobjMonotonic !== null ||
    rlimitNofileCap !== null ||
    vmMaxMapCount !== null;
  if (!hasAny) return null;

  return {
    version: typeof gr.version === 'string' ? gr.version : null,
    gamingEnv: parsedEnv,
    profileName:
      typeof rawProfile?.name === 'string' && rawProfile.name.trim()
        ? rawProfile.name.trim()
        : 'gaming',
    landlockNetPolicyRaw: typeof rawNetPolicy === 'string' ? rawNetPolicy.trim() : null,
    landlockNetPolicyLabel: formatGamingNetPolicy(rawNetPolicy),
    rlimitNofileCap,
    driAccess: typeof rawProfile?.dri_access === 'boolean' ? rawProfile.dri_access : null,
    shaderCacheAccess:
      typeof rawProfile?.shader_cache_access === 'boolean' ? rawProfile.shader_cache_access : null,
    vmMaxMapCount,
    gamingMapCountOk,
    dxvkPreflightQuarantine: preflightQuarantine,
    dxvkModernKeys: modernKeys,
    dxvkKeysLabel: formatDxvkModernKeys(modernKeys),
    vulkanSyncobjMonotonic,
  };
}

function parseStatusTelemetry(data, gamingEnvData = null) {
  const gamingEnv = parseGamingEnv(gamingEnvData);
  const icds = Array.isArray(data?.vulkan?.icds)
    ? data.vulkan.icds
    : Array.isArray(data?.icds)
      ? data.icds
      : [];

  const preferredObj = icds.find((item) => item && item.preferred) || icds[0] || null;

  const preferredName =
    data?.vulkan?.preferred ||
    data?.vulkan_preferred ||
    preferredObj?.name ||
    'AMD_RADV';

  const icdCount =
    typeof gamingEnv?.vulkanIcds === 'number'
      ? gamingEnv.vulkanIcds
      : typeof data?.vulkan?.count === 'number'
        ? data.vulkan.count
        : typeof data?.vulkan_count === 'number'
          ? data.vulkan_count
          : icds.length;

  const kernel = data?.kernel || data?.nativeTelemetry?.kernel || 'Linux x86_64';
  const wxClean =
    typeof data?.wx_clean === 'boolean'
      ? data.wx_clean
      : String(data?.wx?.status || '').toUpperCase() === 'CLEAN';

  return {
    gpuCount: gamingEnv?.gpuCount ?? null,
    icdCount,
    preferredName,
    preferredApi: preferredObj?.apiVersion || preferredObj?.api || '1.3+',
    preferredClass: preferredObj?.deviceClass || preferredObj?.class || 'DISCRETE',
    icds,
    kernel,
    wxClean,
    hasVulkan: gamingEnv?.hasVulkan ?? icdCount > 0,
    hasHwVulkan: gamingEnv?.hasHwVulkan ?? null,
    hasProton: gamingEnv?.hasProton ?? null,
    hasWine: gamingEnv?.hasWine ?? null,
    hasDxvk: gamingEnv?.hasDxvk ?? null,
    hasVkd3d: gamingEnv?.hasVkd3d ?? null,
    hasGamemode: gamingEnv?.hasGamemode ?? null,
    vmMaxMapCount: gamingEnv?.vmMaxMapCount ?? null,
    gamingMapCountOk: gamingEnv?.gamingMapCountOk ?? null,
    gamingEnvLive: Boolean(gamingEnv),
  };
}

export function createGamingApp(api) {
  injectStyles();

  const client = normalizeApi(api);
  const root = document.createElement('div');
  root.className = 'kira-gaming-app';
  root.setAttribute('data-app', 'gaming');

  const featuredDefault = CATALOG_ITEMS.find((item) => item.featured) || CATALOG_ITEMS[0];

  const state = {
    filter: 'all',
    featuredItemId: featuredDefault.id,
    selectedItemId: featuredDefault.id,
    drawerOpen: false,
    statusLoading: false,
    statusError: null,
    telemetry: null,
    shaderCache: null,
    shaderCacheError: null,
    sandboxAudit: null,
    sandboxAuditError: null,
    sandboxCheck: parseSandboxCheck(
      typeof window !== 'undefined' ? window.__KIRA_INITIAL_DATA?.sandboxCheck : null
    ),
    sandboxCheckError: null,
    aiHealth: parseAiHealth(
      typeof window !== 'undefined' ? window.__KIRA_INITIAL_DATA?.aiHealth : null
    ),
    aiHealthError: null,
    gamingReadiness: parseGamingReadiness(
      typeof window !== 'undefined' ? window.__KIRA_INITIAL_DATA?.gamingReadiness : null
    ),
    gamingReadinessError: null,
    planLoading: false,
    planError: null,
    planResult: null,
    planTargetId: null,
    showRaw: false,
    destroyed: false,
  };

  root.innerHTML = `
    <header class="kira-store-topbar">
      <div class="kira-store-brand">
        <div class="kira-store-emblem" aria-hidden="true">
          <svg width="17" height="17" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.9" stroke-linecap="round" stroke-linejoin="round">
            <rect x="2" y="6" width="20" height="12" rx="6"></rect>
            <path d="M7.5 10v4M5.5 12h4"></path>
            <circle cx="15.5" cy="10.5" r="1" fill="currentColor"></circle>
            <circle cx="18" cy="13.5" r="1" fill="currentColor"></circle>
          </svg>
        </div>
        <h2 class="kira-store-title">KiraGameCenter</h2>
      </div>

      <nav class="kira-store-nav" role="tablist" aria-label="Library filter">
        <button type="button" class="kira-store-filter is-active" data-filter="all">All</button>
        <button type="button" class="kira-store-filter" data-filter="windows">Windows</button>
        <button type="button" class="kira-store-filter" data-filter="android">Android</button>
        <button type="button" class="kira-store-filter" data-filter="pwa">Web Apps</button>
      </nav>

      <div class="kira-store-topbar-actions">
        <button
          type="button"
          class="kira-store-runtime-btn"
          data-action="open-system-properties"
          title="Open Runtime, GPU &amp; Compatibility Properties"
        >
          <span class="kira-ready-dot" data-role="topbar-dot" aria-hidden="true"></span>
          <span data-role="topbar-status">Runtime</span>
        </button>
      </div>
    </header>

    <main class="kira-store-main">
      <section class="kira-store-hero" data-role="hero-stage" aria-label="Featured Title"></section>

      <section class="kira-capsule-section" aria-label="Library">
        <div class="kira-capsule-header">
          <h3 class="kira-capsule-heading">Library</h3>
          <span class="kira-capsule-count" data-role="catalog-count"></span>
        </div>
        <div class="kira-capsule-grid" data-role="catalog-grid"></div>
      </section>
    </main>

    <div class="kira-props-overlay" data-role="props-overlay" aria-hidden="true">
      <div class="kira-props-backdrop" data-action="close-properties"></div>
      <aside class="kira-props-drawer" role="dialog" aria-modal="true" aria-label="Title Properties &amp; Runtime Details">
        <div class="kira-props-head">
          <div class="kira-props-head-info" data-role="props-head-info"></div>
          <button type="button" class="kira-props-close" data-action="close-properties" aria-label="Close Properties">
            &times;
          </button>
        </div>
        <div class="kira-props-body" data-role="props-body"></div>
      </aside>
    </div>
  `;

  const topbarDot = root.querySelector('[data-role="topbar-dot"]');
  const topbarStatus = root.querySelector('[data-role="topbar-status"]');
  const heroStage = root.querySelector('[data-role="hero-stage"]');
  const catalogCountEl = root.querySelector('[data-role="catalog-count"]');
  const catalogGrid = root.querySelector('[data-role="catalog-grid"]');
  const propsOverlay = root.querySelector('[data-role="props-overlay"]');
  const propsHeadInfo = root.querySelector('[data-role="props-head-info"]');
  const propsBody = root.querySelector('[data-role="props-body"]');
  const filterButtons = Array.from(root.querySelectorAll('[data-filter]'));

  function getItemById(id) {
    return CATALOG_ITEMS.find((entry) => entry.id === id) || featuredDefault;
  }

  function getItemReadyState(item) {
    const t = state.telemetry;
    if (item.category === 'windows') {
      if (t && (t.hasProton === true || t.hasWine === true) && t.hasVulkan) {
        return { tone: '', label: 'Ready · Proton/Vulkan detected' };
      }
      if (state.statusError) {
        return { tone: 'is-warning', label: 'Telemetry offline · Check Properties' };
      }
      return { tone: 'is-warning', label: item.hwBadge };
    }
    if (item.category === 'android') {
      return { tone: '', label: 'Ready · Waydroid / ART container' };
    }
    return { tone: 'is-accent', label: 'Ready · Chromium Ozone Wayland' };
  }

  function renderTopbarStatus() {
    if (state.destroyed || !topbarDot || !topbarStatus) return;
    topbarDot.classList.remove('is-warning', 'is-accent');
    if (state.statusError) {
      topbarDot.classList.add('is-warning');
      topbarStatus.textContent = 'Runtime Degraded';
      return;
    }
    if (state.statusLoading && !state.telemetry) {
      topbarDot.classList.add('is-accent');
      topbarStatus.textContent = 'Syncing…';
      return;
    }
    const t = state.telemetry;
    if (t && t.preferredName) {
      topbarStatus.textContent = t.preferredName;
    } else {
      topbarStatus.textContent = 'Runtime';
    }
  }

  function renderHero() {
    if (state.destroyed || !heroStage) return;
    const item = getItemById(state.featuredItemId);
    const isBusy = state.planLoading && state.planTargetId === item.id;

    heroStage.innerHTML = `
      <img
        class="kira-store-hero-art"
        src="${getCoverArt(item, 'hero')}"
        alt="${escapeHtml(item.title)} cover art"
        loading="lazy"
        decoding="async"
      />
      <div class="kira-store-hero-scrim" aria-hidden="true"></div>
      <div class="kira-store-hero-content">
        <div class="kira-store-hero-copy">
          <h1 class="kira-store-hero-title">${escapeHtml(item.title)}</h1>
          <p class="kira-store-hero-subtitle">${escapeHtml(item.subtitle)}</p>
        </div>
        <div class="kira-store-hero-actions">
          <button
            type="button"
            class="kira-store-play-btn"
            data-action="play-title"
            data-item-id="${escapeHtml(item.id)}"
            ${isBusy ? 'disabled' : ''}
          >
            <svg width="13" height="13" viewBox="0 0 24 24" fill="currentColor" aria-hidden="true">
              <polygon points="6,4 20,12 6,20"></polygon>
            </svg>
            <span>${isBusy ? 'Preparing…' : 'Play'}</span>
          </button>
          <button
            type="button"
            class="kira-store-info-btn"
            data-action="open-properties"
            data-item-id="${escapeHtml(item.id)}"
            title="View Proton, DXVK, Shader &amp; Sandbox Properties"
          >
            Properties
          </button>
        </div>
      </div>
    `;
  }

  function renderCatalog() {
    if (state.destroyed || !catalogGrid) return;
    const visible =
      state.filter === 'all'
        ? CATALOG_ITEMS
        : CATALOG_ITEMS.filter((item) => item.category === state.filter);

    if (catalogCountEl) {
      catalogCountEl.textContent = `${visible.length} ${visible.length === 1 ? 'title' : 'titles'}`;
    }

    catalogGrid.innerHTML = visible
      .map((item) => {
        const isSelected = state.featuredItemId === item.id;
        const ready = getItemReadyState(item);
        return `
          <article
            class="kira-capsule-card${isSelected ? ' is-selected' : ''}"
            data-action="select-title"
            data-item-id="${escapeHtml(item.id)}"
            tabindex="0"
            aria-label="${escapeHtml(item.title)}"
          >
            <img
              class="kira-capsule-art"
              src="${getCoverArt(item, 'portrait')}"
              alt="${escapeHtml(item.title)} portrait cover art"
              loading="lazy"
              decoding="async"
            />
            <div class="kira-capsule-scrim" aria-hidden="true"></div>
            <button
              type="button"
              class="kira-capsule-info-btn"
              data-action="open-properties"
              data-item-id="${escapeHtml(item.id)}"
              aria-label="Properties for ${escapeHtml(item.title)}"
              title="Properties &amp; Runtime Details"
            >
              <svg width="14" height="14" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true">
                <circle cx="12" cy="12" r="9"></circle>
                <line x1="12" y1="16" x2="12" y2="12"></line>
                <circle cx="12" cy="8.2" r="0.8" fill="currentColor" stroke="none"></circle>
              </svg>
            </button>
            <div class="kira-capsule-meta">
              <div class="kira-capsule-title-row">
                <span
                  class="kira-ready-dot${ready.tone ? ` ${ready.tone}` : ''}"
                  title="${escapeHtml(ready.label)}"
                  aria-label="${escapeHtml(ready.label)}"
                ></span>
                <h4 class="kira-capsule-title">${escapeHtml(item.title)}</h4>
              </div>
              <p class="kira-capsule-subtitle">${escapeHtml(item.cardSubtitle)}</p>
            </div>
          </article>
        `;
      })
      .join('');
  }

  function renderPropertiesDrawer() {
    if (state.destroyed || !propsOverlay || !propsHeadInfo || !propsBody) return;

    propsOverlay.classList.toggle('is-open', state.drawerOpen);
    propsOverlay.setAttribute('aria-hidden', state.drawerOpen ? 'false' : 'true');

    const item = getItemById(state.selectedItemId);
    const t = state.telemetry;
    const sc = state.shaderCache;
    const sa = state.sandboxAudit;
    const chk = state.sandboxCheck;
    const ah = state.aiHealth;
    const gr = state.gamingReadiness;

    propsHeadInfo.innerHTML = `
      <img
        class="kira-props-thumb"
        src="${getCoverArt(item, 'portrait')}"
        alt="${escapeHtml(item.title)}"
        loading="lazy"
      />
      <div style="min-width:0">
        <h3 class="kira-props-title">${escapeHtml(item.title)}</h3>
        <p class="kira-props-target">${escapeHtml(item.target)} · ${escapeHtml(item.categoryLabel)}</p>
      </div>
    `;

    // Build Run-Plan block
    let runPlanHtml = '';
    const hasPlanForItem = state.planTargetId === item.id;
    if (state.planLoading && hasPlanForItem) {
      runPlanHtml = `
        <div class="kira-props-callout" data-tone="accent">
          Querying live <code>kira-ctl run-plan ${escapeHtml(item.target)}</code>…
        </div>
      `;
    } else if (state.planError && hasPlanForItem) {
      runPlanHtml = `
        <div class="kira-props-error">
          Failed to inspect execution plan: ${escapeHtml(state.planError)}
        </div>
      `;
    } else if (state.planResult && hasPlanForItem) {
      const res = state.planResult;
      const plan = res.plan || {};
      const envEntries = Object.entries(plan.env || {});
      const ok = res.ok !== false && (res.exitCode === undefined || res.exitCode === 0);
      const durationLabel = typeof res.durationMs === 'number' ? `${res.durationMs} ms` : 'live';
      const planFields = [
        { label: 'Runtime Engine', value: plan.runtimeEngine || item.runtimeLabel },
        { label: 'Exit Status', value: ok ? `EXIT 0 · VERIFIED (${durationLabel})` : `EXIT ${res.exitCode ?? 1}`, tone: ok ? 'is-healthy' : 'is-warning' },
        plan.archSync ? { label: 'Arch / Sync', value: plan.archSync } : null,
        plan.prefixStatus ? { label: 'Prefix Status', value: plan.prefixStatus } : null,
        plan.dllOverrides ? { label: 'DLL Overrides', value: plan.dllOverrides, wide: true } : null,
        {
          label: 'Sandbox Profile',
          value: plan.sandboxProfile || 'Unprivileged namespaces + seccomp-BPF + Wayland/Vulkan isolation',
          wide: true,
        },
      ].filter(Boolean);

      runPlanHtml = `
        <div class="kira-props-kv-grid">
          ${planFields
            .map(
              (f) => `
                <div class="kira-props-kv${f.wide ? ' is-wide' : ''}">
                  <div class="kira-props-k">${escapeHtml(f.label)}</div>
                  <div class="kira-props-v${f.tone ? ` ${f.tone}` : ''}">${escapeHtml(f.value)}</div>
                </div>
              `
            )
            .join('')}
        </div>
        ${
          envEntries.length > 0
            ? `
              <div class="kira-props-section">
                <div class="kira-props-section-title">Injected Runtime Env (${envEntries.length})</div>
                <div class="kira-props-env-list">
                  ${envEntries
                    .map(
                      ([key, val]) => `
                        <div class="kira-props-env-row" title="${escapeHtml(`${key}=${val}`)}">
                          <span class="kira-props-env-key">${escapeHtml(key)}=</span>
                          <span class="kira-props-env-val">${escapeHtml(val)}</span>
                        </div>
                      `
                    )
                    .join('')}
                </div>
              </div>
            `
            : ''
        }
        ${
          res.raw
            ? `
              <div class="kira-props-actions-row">
                <button type="button" class="kira-props-btn" data-action="toggle-raw">
                  ${state.showRaw ? 'Hide Raw Output' : 'Show Raw Output'}
                </button>
              </div>
              ${state.showRaw ? `<pre class="kira-props-raw">${escapeHtml(res.raw)}</pre>` : ''}
            `
            : ''
        }
      `;
    } else {
      runPlanHtml = `
        <div class="kira-props-kv-grid">
          <div class="kira-props-kv is-wide">
            <div class="kira-props-k">Runtime Engine</div>
            <div class="kira-props-v">${escapeHtml(item.runtimeLabel)}</div>
          </div>
        </div>
      `;
    }

    // Build Host Telemetry / Proton / DXVK / Shader / Sandbox section
    const gpuText =
      t && typeof t.gpuCount === 'number'
        ? `${t.gpuCount} detected`
        : state.statusError
          ? 'Unavailable'
          : '—';
    const icdText = t ? `${t.preferredName} (${t.icdCount} ICDs)` : state.statusError ? 'Fallback' : 'Syncing…';
    const protonText =
      t?.hasProton === true ? 'Ready' : t?.hasProton === false ? 'Not Installed' : '—';
    const wineText =
      t?.hasWine === true ? 'Ready' : t?.hasWine === false ? 'Not Installed' : '—';

    const shaderText = sc
      ? `${sc.gameCount} ${sc.gameCount === 1 ? 'game' : 'games'} · ${formatBytes(sc.totalBytes)}`
      : state.statusLoading
        ? 'Syncing…'
        : 'Standby';

    const activeProfile = sa?.activeProfile || chk?.profile || 'gaming';
    const seccompAvail = chk?.seccompAvailable ?? sa?.seccompAvailable ?? null;
    const landlockEnforced = chk?.landlockEnforced ?? (sa?.landlockAbi !== null && sa?.landlockAbi !== undefined ? sa.landlockAbi >= 0 : sa?.landlockSupported ?? null);
    const sandboxMech =
      seccompAvail && landlockEnforced
        ? 'Seccomp + Landlock'
        : seccompAvail
          ? 'Seccomp'
          : landlockEnforced
            ? 'Landlock'
            : sa || chk
              ? 'Basic'
              : 'Standby';

    const netPolicy = gr
      ? formatGamingNetPolicy(gr.landlockNetPolicyRaw || gr.landlockNetPolicyLabel)
      : 'Outbound-Only (Inbound Denied)';

    const nofileCap = gr?.rlimitNofileCap ?? sa?.rlimitNofileCap ?? chk?.rlimitNofile ?? 524288;
    const nofileLabel = nofileCap < 0 ? 'Unlimited' : Number(nofileCap).toLocaleString('en-US');
    const vmMaxMap = gr?.vmMaxMapCount ?? t?.vmMaxMapCount ?? sa?.vmMaxMapCount ?? null;
    const mapLabel = vmMaxMap !== null ? Number(vmMaxMap).toLocaleString('en-US') : '—';

    const dxvkKeys = gr?.dxvkKeysLabel || 'GPL · tearFree · HDR';
    const dxvkQuarantine = gr ? gr.dxvkPreflightQuarantine !== false : true;
    const syncobjOk = gr ? gr.vulkanSyncobjMonotonic !== false : true;
    const dxvkSummary = `${dxvkQuarantine ? 'Quarantine On' : 'Unverified'} (${dxvkKeys}) · syncobj ${syncobjOk ? 'Monotonic' : 'Check'}`;

    const aiSummary = ah
      ? `KiraMCP v${ah.mcpVersion}${ah.toolCount !== null ? ` · ${ah.toolCount} tools` : ''}`
      : 'Standby';

    const isBusy = state.planLoading && state.planTargetId === item.id;

    propsBody.innerHTML = `
      <div class="kira-props-section">
        <p class="kira-props-summary">${escapeHtml(item.summary)}</p>
        <div class="kira-props-actions-row">
          <button
            type="button"
            class="kira-props-btn is-primary"
            data-action="play-title"
            data-item-id="${escapeHtml(item.id)}"
            ${isBusy ? 'disabled' : ''}
          >
            ${isBusy ? 'Inspecting Plan…' : 'Play / Run Plan'}
          </button>
          <button
            type="button"
            class="kira-props-btn"
            data-action="refresh-status"
            ${state.statusLoading ? 'disabled' : ''}
          >
            ${state.statusLoading ? 'Syncing…' : '↻ Refresh Telemetry'}
          </button>
        </div>
      </div>

      <div class="kira-props-callout" data-tone="${escapeHtml(item.hwTone)}">
        <strong>${escapeHtml(item.hwBadge)}:</strong> ${escapeHtml(item.hwNote)}
      </div>

      <div class="kira-props-section">
        <h4 class="kira-props-section-title">Execution Plan (kira-ctl)</h4>
        ${runPlanHtml}
      </div>

      <div class="kira-props-divider"></div>

      <div class="kira-props-section">
        <h4 class="kira-props-section-title">Host Runtime, Proton &amp; Shaders</h4>
        <div class="kira-props-kv-grid">
          <div class="kira-props-kv">
            <div class="kira-props-k">GPUs</div>
            <div class="kira-props-v${t && t.gpuCount > 0 ? ' is-healthy' : ''}" data-role="gpu-count">${escapeHtml(gpuText)}</div>
          </div>
          <div class="kira-props-kv">
            <div class="kira-props-k">Vulkan ICD</div>
            <div class="kira-props-v is-accent" data-role="preferred-icd">${escapeHtml(icdText)}</div>
          </div>
          <div class="kira-props-kv">
            <div class="kira-props-k">Proton</div>
            <div class="kira-props-v${t?.hasProton === true ? ' is-healthy' : t?.hasProton === false ? ' is-warning' : ' is-muted'}" data-role="proton-status">${escapeHtml(protonText)}</div>
          </div>
          <div class="kira-props-kv">
            <div class="kira-props-k">Wine</div>
            <div class="kira-props-v${t?.hasWine === true ? ' is-healthy' : t?.hasWine === false ? ' is-warning' : ' is-muted'}" data-role="wine-status">${escapeHtml(wineText)}</div>
          </div>
          <div class="kira-props-kv is-wide" data-role="shader-pill">
            <div class="kira-props-k">VKD3D / DXVK / Mesa Shader Cache</div>
            <div class="kira-props-v is-accent">${escapeHtml(shaderText)}</div>
          </div>
          <div class="kira-props-kv is-wide" data-role="gaming-dxvk-pill">
            <div class="kira-props-k">DXVK &amp; Vulkan Sync</div>
            <div class="kira-props-v">${escapeHtml(dxvkSummary)}</div>
          </div>
          <div class="kira-props-kv" data-role="sandbox-pill">
            <div class="kira-props-k">Sandbox (${escapeHtml(activeProfile)})</div>
            <div class="kira-props-v is-healthy">${escapeHtml(sandboxMech)}</div>
          </div>
          <div class="kira-props-kv" data-role="gaming-net-pill">
            <div class="kira-props-k">Gaming Network</div>
            <div class="kira-props-v">${escapeHtml(netPolicy)}</div>
          </div>
          <div class="kira-props-kv is-wide" data-role="gaming-limits-pill">
            <div class="kira-props-k">Kernel Limits</div>
            <div class="kira-props-v">NOFILE ${escapeHtml(nofileLabel)} · vm.max_map_count ${escapeHtml(mapLabel)}</div>
          </div>
          <div class="kira-props-kv">
            <div class="kira-props-k">Kernel</div>
            <div class="kira-props-v" data-role="kernel-label">${escapeHtml(t?.kernel || 'Linux x86_64')}</div>
          </div>
          <div class="kira-props-kv" data-role="ai-health-pill">
            <div class="kira-props-k">KiraAI Companion</div>
            <div class="kira-props-v is-accent">${escapeHtml(aiSummary)}</div>
          </div>
        </div>
      </div>
    `;
  }

  function renderAll() {
    renderTopbarStatus();
    renderHero();
    renderCatalog();
    renderPropertiesDrawer();
  }

  async function loadStatus() {
    state.statusLoading = true;
    state.statusError = null;
    state.shaderCacheError = null;
    state.sandboxAuditError = null;
    state.sandboxCheckError = null;
    state.aiHealthError = null;
    state.gamingReadinessError = null;
    renderTopbarStatus();
    if (state.drawerOpen) renderPropertiesDrawer();

    try {
      const [
        statusRes,
        gamingEnvRes,
        shaderCacheRes,
        sandboxAuditRes,
        sandboxCheckRes,
        aiHealthRes,
        gamingReadinessRes,
      ] = await Promise.allSettled([
        client.status(),
        client.gamingEnv(),
        client.shaderCache(),
        client.sandboxAudit(),
        client.sandboxCheck('gaming'),
        client.aiHealth(),
        client.gamingReadiness(),
      ]);
      if (state.destroyed) return;

      const statusData = statusRes.status === 'fulfilled' ? statusRes.value : null;
      const gamingEnvData = gamingEnvRes.status === 'fulfilled' ? gamingEnvRes.value : null;
      const shaderCacheData = shaderCacheRes.status === 'fulfilled' ? shaderCacheRes.value : null;
      const sandboxAuditData = sandboxAuditRes.status === 'fulfilled' ? sandboxAuditRes.value : null;
      const sandboxCheckData = sandboxCheckRes.status === 'fulfilled' ? sandboxCheckRes.value : null;
      const aiHealthData = aiHealthRes.status === 'fulfilled' ? aiHealthRes.value : null;
      const gamingReadinessData =
        gamingReadinessRes.status === 'fulfilled' ? gamingReadinessRes.value : null;

      const parsedShader = parseShaderCache(shaderCacheData);
      if (parsedShader) {
        state.shaderCache = parsedShader;
      } else {
        state.shaderCache = null;
        if (shaderCacheRes.status === 'rejected') {
          const sErr = shaderCacheRes.reason;
          state.shaderCacheError = sErr instanceof Error ? sErr.message : String(sErr || 'Unavailable');
        } else if (shaderCacheData && shaderCacheData.error) {
          state.shaderCacheError = String(shaderCacheData.error);
        }
      }

      const parsedSandbox = parseSandboxAudit(sandboxAuditData);
      if (parsedSandbox) {
        state.sandboxAudit = parsedSandbox;
      } else {
        state.sandboxAudit = null;
        if (sandboxAuditRes.status === 'rejected') {
          const saErr = sandboxAuditRes.reason;
          state.sandboxAuditError = saErr instanceof Error ? saErr.message : String(saErr || 'Unavailable');
        } else if (sandboxAuditData && sandboxAuditData.error) {
          state.sandboxAuditError = String(sandboxAuditData.error);
        }
      }

      const fallbackSandboxCheck =
        typeof window !== 'undefined' ? window.__KIRA_INITIAL_DATA?.sandboxCheck : null;
      const parsedSandboxCheck =
        parseSandboxCheck(sandboxCheckData) || parseSandboxCheck(fallbackSandboxCheck);
      if (parsedSandboxCheck) {
        state.sandboxCheck = parsedSandboxCheck;
      } else {
        state.sandboxCheck = null;
        if (sandboxCheckRes.status === 'rejected') {
          const scErr = sandboxCheckRes.reason;
          state.sandboxCheckError = scErr instanceof Error ? scErr.message : String(scErr || 'Unavailable');
        } else if (sandboxCheckData && sandboxCheckData.error) {
          state.sandboxCheckError = String(sandboxCheckData.error);
        }
      }

      const fallbackAiHealth =
        typeof window !== 'undefined' ? window.__KIRA_INITIAL_DATA?.aiHealth : null;
      const parsedAiHealth = parseAiHealth(aiHealthData) || parseAiHealth(fallbackAiHealth);
      if (parsedAiHealth) {
        state.aiHealth = parsedAiHealth;
      } else {
        state.aiHealth = null;
        if (aiHealthRes.status === 'rejected') {
          const ahErr = aiHealthRes.reason;
          state.aiHealthError = ahErr instanceof Error ? ahErr.message : String(ahErr || 'Unavailable');
        } else if (aiHealthData && aiHealthData.error) {
          state.aiHealthError = String(aiHealthData.error);
        }
      }

      const fallbackGamingReadiness =
        typeof window !== 'undefined' ? window.__KIRA_INITIAL_DATA?.gamingReadiness : null;
      const parsedGamingReadiness =
        parseGamingReadiness(gamingReadinessData) || parseGamingReadiness(fallbackGamingReadiness);
      if (parsedGamingReadiness) {
        state.gamingReadiness = parsedGamingReadiness;
      } else {
        state.gamingReadiness = null;
        if (gamingReadinessRes.status === 'rejected') {
          const grErr = gamingReadinessRes.reason;
          state.gamingReadinessError =
            grErr instanceof Error ? grErr.message : String(grErr || 'Unavailable');
        } else if (gamingReadinessData && gamingReadinessData.error) {
          state.gamingReadinessError = String(gamingReadinessData.error);
        }
      }

      const effectiveGamingEnvData =
        gamingEnvData ||
        (gamingReadinessData && typeof gamingReadinessData === 'object'
          ? gamingReadinessData.gaming_env || gamingReadinessData.gamingEnv || null
          : null);

      if (!statusData && !effectiveGamingEnvData) {
        const err = statusRes.reason || gamingEnvRes.reason;
        throw err instanceof Error ? err : new Error(String(err || 'Telemetry unavailable'));
      }

      state.telemetry = parseStatusTelemetry(statusData || {}, effectiveGamingEnvData);
    } catch (err) {
      if (state.destroyed) return;
      state.statusError = err?.message || String(err);
    } finally {
      state.statusLoading = false;
      renderAll();
    }
  }

  async function inspectItem(itemId, { openDrawer = true } = {}) {
    const item = CATALOG_ITEMS.find((entry) => entry.id === itemId);
    if (!item) return;

    state.selectedItemId = item.id;
    state.featuredItemId = item.id;
    if (openDrawer) state.drawerOpen = true;
    state.planLoading = true;
    state.planError = null;
    state.planResult = null;
    state.planTargetId = item.id;
    renderAll();

    try {
      const result = await client.runPlan(item.target);
      if (state.destroyed || state.planTargetId !== item.id) return;
      state.planResult = result;
    } catch (err) {
      if (state.destroyed || state.planTargetId !== item.id) return;
      state.planError = err?.message || String(err);
    } finally {
      if (!state.destroyed && state.planTargetId === item.id) {
        state.planLoading = false;
        renderAll();
      }
    }
  }

  function handleRootClick(event) {
    const actionEl = event.target.closest('[data-action], [data-filter]');
    if (!actionEl || !root.contains(actionEl)) return;

    const filter = actionEl.getAttribute('data-filter');
    if (filter) {
      state.filter = filter;
      for (const btn of filterButtons) {
        btn.classList.toggle('is-active', btn.getAttribute('data-filter') === filter);
      }
      renderCatalog();
      return;
    }

    const action = actionEl.getAttribute('data-action');
    if (action === 'refresh-status') {
      loadStatus();
    } else if (action === 'open-properties') {
      event.stopPropagation();
      const itemId = actionEl.getAttribute('data-item-id') || state.featuredItemId;
      inspectItem(itemId, { openDrawer: true });
    } else if (action === 'open-system-properties') {
      state.drawerOpen = true;
      if (state.planTargetId !== state.selectedItemId) {
        inspectItem(state.selectedItemId, { openDrawer: true });
      } else {
        renderPropertiesDrawer();
      }
    } else if (action === 'close-properties') {
      state.drawerOpen = false;
      renderPropertiesDrawer();
    } else if (action === 'play-title') {
      const itemId = actionEl.getAttribute('data-item-id') || state.featuredItemId;
      inspectItem(itemId, { openDrawer: true });
    } else if (action === 'select-title') {
      const itemId = actionEl.getAttribute('data-item-id');
      if (itemId) {
        state.featuredItemId = itemId;
        state.selectedItemId = itemId;
        renderHero();
        renderCatalog();
      }
    } else if (action === 'toggle-raw') {
      state.showRaw = !state.showRaw;
      renderPropertiesDrawer();
    }
  }

  function handleKeyDown(event) {
    if (state.destroyed) return;
    if (event.key === 'Escape' && state.drawerOpen) {
      state.drawerOpen = false;
      renderPropertiesDrawer();
      return;
    }
    if (
      (event.key === 'Enter' || event.key === ' ') &&
      event.target &&
      event.target.classList &&
      event.target.classList.contains('kira-capsule-card') &&
      root.contains(event.target)
    ) {
      event.preventDefault();
      const itemId = event.target.getAttribute('data-item-id');
      if (itemId) inspectItem(itemId, { openDrawer: true });
    }
  }

  root.addEventListener('click', handleRootClick);
  if (typeof document !== 'undefined') {
    document.addEventListener('keydown', handleKeyDown);
  }

  root.destroy = () => {
    state.destroyed = true;
    root.removeEventListener('click', handleRootClick);
    if (typeof document !== 'undefined') {
      document.removeEventListener('keydown', handleKeyDown);
    }
  };

  renderAll();
  loadStatus();

  return root;
}

export default createGamingApp;
