# PiezoRail Dashboard — SHIE 2026 Judging Improvements — Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Add a touch-first "Self-Powered Story" centerpiece, trust-signal chips, a more luminous visual treatment, kiosk auto-loop/idle-return, and impact framing to the public dashboard for SHIE 2026 judging.

**Architecture:** All changes are **additive edits to the single file `piezorail_dashboard_v5.html`**. A shared `storyBeatsHTML()` function feeds both a new in-dashboard `#page-story` section and the kiosk loop (which gets the story prepended). A `PIEZO` config object holds validated figures so numbers are defined once. No existing logic (monitor charts, cloud polling, map, 3D, FFT, reports) is rewritten.

**Tech Stack:** Vanilla JS + CSS in one HTML file. No build, no test runner. Verification = `node --check` on the extracted `<script>` + manual browser checks on a touchscreen (landscape). Git used for per-task checkpoints.

**Reference spec:** `docs/superpowers/specs/2026-06-01-dashboard-shie-judging-design.md`

**Validated figures (do not alter, do not invent others):**
- Peak power per unit: **568 mW**
- Harvest per active node: **3.6 Wh/day**
- Target network: **6,000 km**
- CO₂ avoided: **>1,300 t/year** (Indonesia grid average emission factor)
- Field correlation: **r = 0.87 (30-day)**
- Any aggregate derived from these must be labelled **"projected"**.

---

## Conventions for every task

- **Syntax check** = extract the main script and run Node:
  ```bash
  cd /home/Raditya/Downloads/PIEZORAIL
  S=$(grep -n "^<script>" piezorail_dashboard_v5.html | tail -1 | cut -d: -f1)
  E=$(grep -n "^</script>" piezorail_dashboard_v5.html | tail -1 | cut -d: -f1)
  sed -n "$((S+1)),$((E-1))p" piezorail_dashboard_v5.html > /tmp/dash.js
  node --check /tmp/dash.js && echo "SYNTAX OK" || echo "SYNTAX FAIL"
  ```
- **Manual check** = open `piezorail_dashboard_v5.html` (or the running booth laptop) and confirm the stated behavior.
- Edits use **exact-string anchors** that exist in the file today.

---

## Task 0: Initialize git for checkpointing

**Files:**
- Create: `.gitignore`

- [ ] **Step 1: Confirm not already a repo**

Run: `cd /home/Raditya/Downloads/PIEZORAIL && git rev-parse --is-inside-work-tree 2>/dev/null || echo "NOT A REPO"`
Expected: `NOT A REPO`

- [ ] **Step 2: Create `.gitignore`**

Create `/home/Raditya/Downloads/PIEZORAIL/.gitignore`:
```
.superpowers/
.remember/
*.log
```

- [ ] **Step 3: Init + baseline commit on a feature branch**

```bash
cd /home/Raditya/Downloads/PIEZORAIL
git init
git add -A
git commit -m "chore: baseline before SHIE judging dashboard improvements"
git checkout -b feat/shie-judging-dashboard
```
Expected: branch `feat/shie-judging-dashboard` created.

---

## Task 1: Validated-figures config + impact formatter

**Files:**
- Modify: `piezorail_dashboard_v5.html` (main `<script>`, just after the `state` object literal closes)

- [ ] **Step 1: Find the anchor**

Run: `grep -n "sparkData: { power: \[\], energy: \[\], sensors: \[\], trains: \[\] }," piezorail_dashboard_v5.html`
Expected: one line inside the `state = {…}` object. We insert AFTER the state object's closing. To locate it:
Run: `grep -n "selectedSegment: null" piezorail_dashboard_v5.html`
Expected: the `segHistory: {}, selectedSegment: null,` line we added earlier.

- [ ] **Step 2: Insert the config block**

Anchor (exact existing line):
```
  segHistory: {}, selectedSegment: null,   // per-segment rolling history + overlay selection
```
Insert immediately ABOVE that line (still inside `state`)? No — insert OUTSIDE state. Instead, add a standalone const right after the `state = { … };` declaration. Use this anchor that ends the state object (search for the first `};` after `psram` or the spark line). Simplest reliable anchor — the line:
```
  sparkData: { power: [], energy: [], sensors: [], trains: [] },
```
Add the config as a **separate top-level const** by inserting it before the `function init() {` line. Anchor:
```
function init() {
  initSensors();
```
Replace with:
```
// Validated PiezoRail figures — single source of truth for impact framing.
// Only these may be shown as measured; derived aggregates are labelled "projected".
const PIEZO = {
  peakPerUnitMw: 568,        // validated
  harvestPerNodeWhDay: 3.6,  // validated
  networkKm: 6000,           // target network length
  co2TonsPerYear: 1300,      // ">" — Indonesia grid average emission factor
  correlation: 0.87,         // r, 30-day field validation
  validationDays: 30
};
// Compact number formatter (1300 -> "1,300").
function fmtNum(n) { return Math.round(n).toLocaleString('en-US'); }

function init() {
  initSensors();
```

- [ ] **Step 3: Syntax check**

Run the Syntax check from Conventions.
Expected: `SYNTAX OK`

- [ ] **Step 4: Commit**

```bash
git add piezorail_dashboard_v5.html
git commit -m "feat(dashboard): add validated PIEZO figures config + number formatter"
```

---

## Task 2: Visual foundation ("more shade of light") + SHIE style block

**Files:**
- Modify: `piezorail_dashboard_v5.html` (add one dedicated `<style>` before `</head>`)

- [ ] **Step 1: Insert the style block before `</head>`**

Anchor (exact, unique): `</head>`
Insert this block immediately BEFORE `</head>`:
```html
<style id="shie-2026">
/* ---- "More shade of light": luminous depth on the dark theme ---- */
:root {
  --lift-1: linear-gradient(180deg, rgba(255,255,255,0.045), rgba(255,255,255,0) 60%);
  --glow-amber: 0 0 0 1px rgba(255,181,71,0.18), 0 10px 30px rgba(255,181,71,0.10);
  --glow-electric: 0 0 0 1px rgba(124,248,255,0.18), 0 10px 30px rgba(124,248,255,0.10);
}
.lit { background-image: var(--lift-1); }
/* ---- Trust-signal chips ---- */
.trust-row { display: flex; gap: 8px; flex-wrap: wrap; margin-top: 10px; }
.trust-chip { display: inline-flex; align-items: center; gap: 6px; font-family: var(--font-mono);
  font-size: 11px; font-weight: 600; color: var(--text-secondary); background: var(--bg-elevated);
  border: 1px solid var(--border-default); border-radius: var(--radius-pill); padding: 5px 11px;
  background-image: var(--lift-1); }
.trust-chip b { color: var(--accent-lime); }
.trust-chip::before { content: '✓'; color: var(--accent-green); font-weight: 700; }
/* ---- Touch-first: minimum tap targets ---- */
@media (pointer: coarse) {
  .nav-tab, .mode-tab, .btn, .tab-btn, .scope-btn, .overlay-btn,
  .seg-table tbody tr td { min-height: 44px; }
  .nav-tab, .mode-tab, .btn, .tab-btn { display: inline-flex; align-items: center; }
}
/* ---- Story view ---- */
#page-story { max-width: 1200px; margin-left: auto; margin-right: auto; }
.story-head { display: flex; justify-content: space-between; align-items: center; gap: 12px; flex-wrap: wrap; margin-bottom: 16px; }
.story-title { font-family: var(--font-display); font-size: 30px; font-weight: 800; letter-spacing: -0.03em; line-height: 1.05; }
.story-live { font-family: var(--font-mono); font-size: 10px; font-weight: 700; letter-spacing: 0.1em; color: var(--bg-primary); background: var(--accent-amber); padding: 5px 11px; border-radius: var(--radius-pill); }
.story-cta { padding: 11px 18px; min-height: 44px; background: var(--accent-electric); color: var(--bg-primary); border: none; border-radius: var(--radius-pill); font-family: var(--font-sans); font-weight: 700; font-size: 14px; cursor: pointer; box-shadow: var(--glow-electric); }
.beats { position: relative; }
.beat-track { display: flex; transition: transform 0.45s var(--ease-out); }
.beat { min-width: 100%; box-sizing: border-box; padding: 4px; }
/* Inside the kiosk slide, beats sit side-by-side instead of one-per-view. */
.kiosk-slide .beat-track { flex-wrap: wrap; }
.kiosk-slide .beat { min-width: 0; flex: 1 1 220px; }
.beat-card { border-radius: var(--radius-lg); border: 1px solid var(--border-default); background: var(--bg-secondary); background-image: var(--lift-1); padding: 22px; min-height: 230px; }
.beat-card.b1 { box-shadow: 0 0 0 1px rgba(255,93,122,0.18); }
.beat-card.b2 { box-shadow: var(--glow-amber); }
.beat-card.b3 { box-shadow: var(--glow-electric); }
.beat-kicker { font-family: var(--font-mono); font-size: 11px; font-weight: 700; letter-spacing: 0.1em; }
.beat-card.b1 .beat-kicker { color: var(--accent-red); }
.beat-card.b2 .beat-kicker { color: var(--accent-amber); }
.beat-card.b3 .beat-kicker { color: var(--accent-electric); }
.beat-h { font-family: var(--font-display); font-size: 22px; font-weight: 700; margin: 8px 0 10px; }
.beat-body { color: var(--text-secondary); font-size: 14px; line-height: 1.6; }
.beat-flow { font-family: var(--font-mono); font-size: 26px; color: var(--accent-electric); text-align: center; margin: 14px 0; }
.beat-nav { display: flex; align-items: center; justify-content: center; gap: 14px; margin: 14px 0; }
.beat-arrow { width: 44px; height: 44px; border-radius: 50%; border: 1px solid var(--border-strong); background: var(--bg-elevated); color: var(--text-primary); font-size: 18px; cursor: pointer; }
.beat-dots { display: flex; gap: 8px; }
.beat-dot { width: 10px; height: 10px; border-radius: 50%; background: var(--border-strong); cursor: pointer; }
.beat-dot.active { background: var(--accent-amber); transform: scale(1.3); }
.impact-strip { display: grid; grid-template-columns: 2fr 1fr; gap: 12px; margin-top: 10px; }
.impact-card { border-radius: var(--radius-lg); border: 1px solid var(--border-default); background: var(--bg-elevated); background-image: var(--lift-1); padding: 16px 18px; }
.impact-label { font-family: var(--font-mono); font-size: 10px; letter-spacing: 0.1em; color: var(--text-muted); text-transform: uppercase; }
.impact-big { font-family: var(--font-display); font-weight: 800; font-size: 34px; line-height: 1.05; margin: 4px 0; }
.impact-amber { color: var(--accent-amber); text-shadow: 0 0 22px rgba(255,181,71,0.25); }
.impact-electric { color: var(--accent-electric); text-shadow: 0 0 22px rgba(124,248,255,0.25); }
.impact-sub { font-family: var(--font-mono); font-size: 11px; color: var(--accent-green); }
.impact-proj { color: var(--text-muted); }
@media (max-width: 720px) { .impact-strip { grid-template-columns: 1fr; } .beat-track { /* stacked fallback ok */ } }
</style>
</head>
```

- [ ] **Step 2: Syntax check** (CSS-only change, but run it to be safe)

Run the Syntax check.
Expected: `SYNTAX OK`

- [ ] **Step 3: Manual check**

Open the file. The page still loads unchanged (no story markup yet). No console errors.

- [ ] **Step 4: Commit**

```bash
git add piezorail_dashboard_v5.html
git commit -m "feat(dashboard): add SHIE style block — luminous depth, trust chips, story+touch styles"
```

---

## Task 3: Trust-chip row near the live cloud feed

**Files:**
- Modify: `piezorail_dashboard_v5.html` (inside `#cloudLive`, after the head row)

- [ ] **Step 1: Insert chips after the cloud-live head**

Anchor (exact existing block):
```
      <span class="cloud-seen" id="cloudPollSeen">polling /api/latest.php · every 2 s</span>
    </div>
```
Replace with:
```
      <span class="cloud-seen" id="cloudPollSeen">polling /api/latest.php · every 2 s</span>
    </div>
    <div class="trust-row" aria-label="validation">
      <span class="trust-chip">Field-validated <b>r=0.87</b></span>
      <span class="trust-chip">30-day correlation</span>
      <span class="trust-chip"><b>568 mW</b>/unit peak</span>
      <span class="trust-chip">Dual-IMU + thermal</span>
    </div>
```

- [ ] **Step 2: Syntax check** → `SYNTAX OK`

- [ ] **Step 3: Manual check**

Open the dashboard. Under the "Live Cloud Feed" title row, four ✓ trust chips appear, lit with subtle depth.

- [ ] **Step 4: Commit**

```bash
git add piezorail_dashboard_v5.html
git commit -m "feat(dashboard): trust-signal chips on live cloud feed"
```

---

## Task 4: Shared story-beats content function

**Files:**
- Modify: `piezorail_dashboard_v5.html` (main `<script>`, near the kiosk section so it's reusable by both page + kiosk)

- [ ] **Step 1: Insert `storyBeatsHTML()` before `const kiosk =`**

Anchor (exact existing line):
```
const kiosk = { active: false, slide: 0, auto: true, intervalId: null, progressId: null, timeLeft: 12, slideDuration: 12 };
```
Insert ABOVE it:
```
// Shared "Self-Powered Story" beat content — reused by #page-story and the kiosk.
function storyBeatsHTML() {
  return [
    { cls: 'b1', kicker: '① THE PROBLEM', h: 'Rail faults stay invisible',
      body: 'Structural monitoring needs power and wiring along remote track — so most rail goes unmonitored, and early-stage faults are missed.',
      extra: '<div class="beat-flow">🚆 ⚠️</div>' },
    { cls: 'b2', kicker: '② THE INNOVATION', h: 'Vibration → power',
      body: 'A PZT piezo transducer + LTC3588 harvests train vibration into a 1F supercap — up to <b>' + PIEZO.peakPerUnitMw + ' mW</b>/unit. The node runs on <b style="color:var(--accent-green)">zero grid power</b>.',
      extra: '<div class="beat-flow">〰️ → ⚡ → 🔋</div>' },
    { cls: 'b3', kicker: '③ THE PROOF', h: 'Live + validated',
      body: 'Dual-IMU + thermal sensing, on-device anomaly thresholds and FFT — streaming live to this dashboard, field-validated at <b>r=' + PIEZO.correlation + '</b> over ' + PIEZO.validationDays + ' days.',
      extra: '<div class="trust-row" style="justify-content:center">' +
             '<span class="trust-chip">r=' + PIEZO.correlation + '</span>' +
             '<span class="trust-chip">' + PIEZO.validationDays + '-day</span></div>' }
  ].map(b =>
    '<div class="beat"><div class="beat-card ' + b.cls + '">' +
      '<div class="beat-kicker">' + b.kicker + '</div>' +
      '<div class="beat-h">' + b.h + '</div>' + b.extra +
      '<div class="beat-body">' + b.body + '</div>' +
    '</div></div>'
  ).join('');
}
// Impact strip content (validated figures + one clearly-labelled live demo number).
function impactStripHTML() {
  const live = activeNodeCount();
  return '' +
    '<div class="impact-card">' +
      '<div class="impact-label">Harvest per active node</div>' +
      '<div class="impact-big impact-amber">' + PIEZO.harvestPerNodeWhDay.toFixed(1) +
        '<span style="font-size:14px;color:var(--accent-electric)"> Wh/day</span></div>' +
      '<div class="impact-sub impact-proj">projected across ' + fmtNum(PIEZO.networkKm) +
        ' km network · &gt;' + fmtNum(PIEZO.co2TonsPerYear) + ' t CO₂/yr avoided (Indonesia grid factor)</div>' +
    '</div>' +
    '<div class="impact-card">' +
      '<div class="impact-label">Self-powered nodes</div>' +
      '<div class="impact-big impact-electric">' + live + '/8</div>' +
      '<div class="impact-sub">● off-grid</div>' +
    '</div>';
}
// Number of nodes contributing (real data if present, else simulated active sensors).
function activeNodeCount() {
  const real = state.sensors.filter(s => s.hasRealData).length;
  if (real > 0) return real;
  return state.sensors.filter(s => s.status === 'active' || s.status === 'warning').length;
}

const kiosk = { active: false, slide: 0, auto: true, intervalId: null, progressId: null, timeLeft: 12, slideDuration: 12 };
```

- [ ] **Step 2: Syntax check** → `SYNTAX OK`

- [ ] **Step 3: Commit**

```bash
git add piezorail_dashboard_v5.html
git commit -m "feat(dashboard): shared story-beats + impact-strip content builders"
```

---

## Task 5: Story page section + nav tab + routing + renderStory

**Files:**
- Modify: `piezorail_dashboard_v5.html` (nav tabs, page markup, `goPage`, add `renderStory`)

- [ ] **Step 1: Add the "Story" nav tab (first tab)**

Anchor (exact):
```
      <button class="nav-tab active" data-page="dashboard" data-i18n="nav_dashboard">Dashboard</button>
```
Replace with:
```
      <button class="nav-tab" data-page="story">Story</button>
      <button class="nav-tab active" data-page="dashboard" data-i18n="nav_dashboard">Dashboard</button>
```

- [ ] **Step 2: Add the `#page-story` section before `#page-dashboard`**

Anchor (exact):
```
  <div class="page active" id="page-dashboard">
```
Replace with:
```
  <div class="page" id="page-story">
    <div class="story-head">
      <div class="story-title">PiezoRail — Self-Powered Rail Health Monitoring</div>
      <div style="display:flex;align-items:center;gap:10px">
        <span class="story-live">● LIVE DEMO</span>
        <button class="story-cta" onclick="goPage('dashboard')">Explore live dashboard →</button>
      </div>
    </div>
    <div class="beats">
      <div class="beat-track" id="beatTrack"></div>
      <div class="beat-nav">
        <button class="beat-arrow" onclick="storyGo(-1)" aria-label="Previous">‹</button>
        <div class="beat-dots" id="beatDots"></div>
        <button class="beat-arrow" onclick="storyGo(1)" aria-label="Next">›</button>
      </div>
    </div>
    <div class="impact-strip" id="impactStrip"></div>
    <div class="trust-row" style="margin-top:12px">
      <span class="trust-chip">Field-validated <b>r=0.87</b></span>
      <span class="trust-chip">30-day correlation</span>
      <span class="trust-chip"><b>568 mW</b>/unit peak</span>
      <span class="trust-chip">Dual-IMU + thermal</span>
    </div>
  </div>

  <div class="page active" id="page-dashboard">
```

- [ ] **Step 3: Add routing in `goPage`**

Anchor (exact):
```
  if (name === 'dashboard') renderDashboard();
  else if (name === 'monitor') renderMonitor();
```
Replace with:
```
  if (name === 'dashboard') renderDashboard();
  else if (name === 'story') renderStory();
  else if (name === 'monitor') renderMonitor();
```

- [ ] **Step 4: Exclude `story` from the map relocation in `goPage`**

Anchor (exact):
```
  if (mapSection && name !== 'settings') {
```
Replace with:
```
  if (mapSection && name !== 'settings' && name !== 'story') {
```

- [ ] **Step 5: Add `renderStory()` and story-beat state — insert before `function storyBeatsHTML()`**

Anchor (exact):
```
// Shared "Self-Powered Story" beat content — reused by #page-story and the kiosk.
function storyBeatsHTML() {
```
Replace with:
```
let storyBeat = 0;
function renderStory() {
  const track = document.getElementById('beatTrack');
  const dots  = document.getElementById('beatDots');
  const strip = document.getElementById('impactStrip');
  if (!track) return;
  track.innerHTML = storyBeatsHTML();
  const n = track.children.length;
  if (storyBeat >= n) storyBeat = 0;
  track.style.transform = 'translateX(' + (-storyBeat * 100) + '%)';
  dots.innerHTML = Array.from({ length: n }, (_, i) =>
    '<div class="beat-dot' + (i === storyBeat ? ' active' : '') + '" onclick="storyGoTo(' + i + ')"></div>').join('');
  strip.innerHTML = impactStripHTML();
}
function storyGoTo(i) {
  const track = document.getElementById('beatTrack');
  if (!track) return;
  const n = track.children.length || 3;
  storyBeat = (i + n) % n;
  track.style.transform = 'translateX(' + (-storyBeat * 100) + '%)';
  document.querySelectorAll('#beatDots .beat-dot').forEach((d, j) => d.classList.toggle('active', j === storyBeat));
}
function storyGo(dir) { storyGoTo(storyBeat + dir); }

// Shared "Self-Powered Story" beat content — reused by #page-story and the kiosk.
function storyBeatsHTML() {
```

- [ ] **Step 6: Syntax check** → `SYNTAX OK`

- [ ] **Step 7: Manual check**

Open the dashboard, tap the **Story** nav tab. The 3 beats render (Problem/Innovation/Proof), dots show beat 1 active, the impact strip shows **3.6 Wh/day**, **/8 nodes**, the projected line (6,000 km · >1,300 t CO₂), and trust chips. The **"Explore live dashboard →"** button switches to the Dashboard tab. Arrows ‹ › and dots change beats.

- [ ] **Step 8: Commit**

```bash
git add piezorail_dashboard_v5.html
git commit -m "feat(dashboard): Self-Powered Story section, nav tab, routing, renderStory"
```

---

## Task 6: Touch swipe for story beats

**Files:**
- Modify: `piezorail_dashboard_v5.html` (add swipe handlers; wire from `renderStory`)

- [ ] **Step 1: Add swipe binding — insert after `function storyGo(dir)` line**

Anchor (exact):
```
function storyGo(dir) { storyGoTo(storyBeat + dir); }
```
Replace with:
```
function storyGo(dir) { storyGoTo(storyBeat + dir); }
let _storyTouchX = null, _storySwipeBound = false;
function bindStorySwipe() {
  if (_storySwipeBound) return;
  const beats = document.querySelector('#page-story .beats');
  if (!beats) return;
  beats.addEventListener('touchstart', e => { _storyTouchX = e.changedTouches[0].clientX; }, { passive: true });
  beats.addEventListener('touchend', e => {
    if (_storyTouchX === null) return;
    const dx = e.changedTouches[0].clientX - _storyTouchX;
    if (Math.abs(dx) > 40) storyGo(dx < 0 ? 1 : -1);
    _storyTouchX = null;
  }, { passive: true });
  _storySwipeBound = true;
}
```

- [ ] **Step 2: Call `bindStorySwipe()` from `renderStory` (end of function)**

Anchor (exact):
```
  strip.innerHTML = impactStripHTML();
}
function storyGoTo(i) {
```
Replace with:
```
  strip.innerHTML = impactStripHTML();
  bindStorySwipe();
}
function storyGoTo(i) {
```

- [ ] **Step 3: Syntax check** → `SYNTAX OK`

- [ ] **Step 4: Manual check**

On a touchscreen (or browser touch emulation), open Story and swipe left/right over the beats — they advance/retreat. Binding attaches once (no duplicate listeners on repeat visits).

- [ ] **Step 5: Commit**

```bash
git add piezorail_dashboard_v5.html
git commit -m "feat(dashboard): touch swipe between story beats"
```

---

## Task 7: Kiosk opens on the Story beats

**Files:**
- Modify: `piezorail_dashboard_v5.html` (`buildKioskSlides` return array — prepend story slides)

- [ ] **Step 1: Prepend story slides to the kiosk**

Anchor (exact):
```
function buildKioskSlides() {
  return [
    {
      name: '📍 Overview',
```
Replace with:
```
function buildKioskSlides() {
  return [
    {
      name: '🎬 Self-Powered Story',
      render: () => `
        <div class="kiosk-slide-title">PiezoRail — Self-Powered Rail Health Monitoring</div>
        <div class="beats"><div class="beat-track" style="transform:none;flex-wrap:wrap;gap:14px">${storyBeatsHTML()}</div></div>
        <div class="impact-strip" style="margin-top:16px">${impactStripHTML()}</div>`
    },
    {
      name: '📍 Overview',
```

(The story beats render side-by-side in the kiosk slide via the existing `.beat`/`.beat-card` styles; no swipe needed in kiosk — it's a static showcase slide that leads the loop.)

- [ ] **Step 2: Syntax check** → `SYNTAX OK`

- [ ] **Step 3: Manual check**

Click the 📺 kiosk FAB (bottom-left). The kiosk opens on the **Self-Powered Story** slide first (3 beats + impact strip), then auto-advances to Overview, Live Power, Track Status, FFT, Energy Impact. Dots count increased by one.

- [ ] **Step 4: Commit**

```bash
git add piezorail_dashboard_v5.html
git commit -m "feat(kiosk): lead the loop with the Self-Powered Story slide"
```

---

## Task 8: Idle auto-return to kiosk

**Files:**
- Modify: `piezorail_dashboard_v5.html` (add idle watcher; call from `init`)

- [ ] **Step 1: Add the idle watcher — insert before `function init() {`**

Anchor (exact):
```
// Validated PiezoRail figures — single source of truth for impact framing.
```
Replace with:
```
// Booth idle watcher — after inactivity, auto-return to the kiosk loop so the
// stand resets itself between judges. Any interaction (during normal use)
// resets the timer; while kiosk is active the timer is paused.
const IDLE_MS = 90000;  // 90s
let _idleTimer = null;
function resetIdleTimer() {
  if (_idleTimer) clearTimeout(_idleTimer);
  _idleTimer = setTimeout(() => { if (!kiosk.active) enterKiosk(); }, IDLE_MS);
}
function initIdleKiosk() {
  ['click', 'keydown', 'touchstart', 'mousemove', 'wheel'].forEach(ev =>
    document.addEventListener(ev, resetIdleTimer, { passive: true }));
  resetIdleTimer();
}

// Validated PiezoRail figures — single source of truth for impact framing.
```

- [ ] **Step 2: Call `initIdleKiosk()` at end of `init()`**

Anchor (exact):
```
  startSimulation();
  buildTrackTies();
  renderDashboard();
  // Cloud polling is started at the BOOT block (after its const/state setup).
}
```
Replace with:
```
  startSimulation();
  buildTrackTies();
  renderDashboard();
  initIdleKiosk();
  // Cloud polling is started at the BOOT block (after its const/state setup).
}
```

- [ ] **Step 3: Syntax check** → `SYNTAX OK`

- [ ] **Step 4: Manual check**

Temporarily set `IDLE_MS = 5000`, reload, don't touch anything → kiosk opens after 5s. Interacting resets the countdown; while in kiosk it does not re-trigger. **Restore `IDLE_MS = 90000`** before committing.

- [ ] **Step 5: Commit**

```bash
git add piezorail_dashboard_v5.html
git commit -m "feat(kiosk): idle auto-return to kiosk after 90s of inactivity"
```

---

## Task 9: Touch-first polish — convert hover-only metric tooltips to tap

**Files:**
- Modify: `piezorail_dashboard_v5.html` (Monitor cloud-node metric labels use `title=` hover hints; add tap-to-toast)

- [ ] **Step 1: Add a reusable tap-explain helper — insert before `function init() {`**

Anchor (exact):
```
// Booth idle watcher — after inactivity, auto-return to the kiosk loop so the
```
Replace with:
```
// Tap a metric label to show its meaning as a toast (touch has no hover).
function explain(text) { if (typeof showToast === 'function') showToast('ⓘ ' + text); }

// Booth idle watcher — after inactivity, auto-return to the kiosk loop so the
```

- [ ] **Step 2: Make the cloud-node metric labels tappable**

Anchor (exact, in `renderCloudNodes`):
```
          <div class="cnode-metric"><div class="ml" title="amp_mpu — lateral vibration magnitude √(ax²+ay²) from the MPU6050, in g">Vibration</div>
```
Replace the three `.ml` label divs in that template so each also responds to tap. Change the Vibration label to:
```
          <div class="cnode-metric"><div class="ml" title="amp_mpu — lateral vibration magnitude √(ax²+ay²) from the MPU6050, in g" onclick="explain('Vibration: lateral magnitude √(ax²+ay²) from the MPU6050, in g')">Vibration</div>
```
Then the Temp label — anchor:
```
<div class="ml" title="Rail temperature from the DS18B20 sensor, in °C">Temp</div>
```
Replace with:
```
<div class="ml" title="Rail temperature from the DS18B20 sensor, in °C" onclick="explain('Temp: rail temperature from the DS18B20 sensor, in °C')">Temp</div>
```
Then the RSSI label — anchor:
```
<div class="ml" title="ESP-NOW radio signal strength at the receiver, in dBm">RSSI</div>
```
Replace with:
```
<div class="ml" title="ESP-NOW radio signal strength at the receiver, in dBm" onclick="explain('RSSI: ESP-NOW radio signal strength at the receiver, in dBm')">RSSI</div>
```

- [ ] **Step 3: Add a tap cursor for `.ml` — append to the `#shie-2026` style block (before its `</style>`)**

Anchor (exact, inside the Task 2 block):
```
@media (max-width: 720px) { .impact-strip { grid-template-columns: 1fr; } .beat-track { /* stacked fallback ok */ } }
</style>
```
Replace with:
```
@media (max-width: 720px) { .impact-strip { grid-template-columns: 1fr; } .beat-track { /* stacked fallback ok */ } }
.cnode-metric .ml { cursor: help; }
</style>
```

- [ ] **Step 4: Syntax check** → `SYNTAX OK`

- [ ] **Step 5: Manual check**

On the cloud-feed node cards, tapping **Vibration / Temp / RSSI** shows an info toast (works without hover). Desktop hover tooltips still work too.

- [ ] **Step 6: Commit**

```bash
git add piezorail_dashboard_v5.html
git commit -m "feat(dashboard): tap-to-explain metric labels for touch (no hover dependence)"
```

---

## Task 10: Final verification pass

**Files:** none (verification only)

- [ ] **Step 1: Syntax check** → `SYNTAX OK`

- [ ] **Step 2: Full manual checklist** (open the file; confirm each)
  - Story tab: 3 beats swipe/tap; dots; "Explore live dashboard →" works.
  - Impact strip shows 3.6 Wh/day, /8 nodes, projected line (6,000 km · >1,300 t CO₂), trust chips.
  - Cloud feed shows trust chips; tapping Vibration/Temp/RSSI toasts.
  - Kiosk (📺) opens on the Story slide, then cycles all slides; ESC/✕ exits.
  - Idle 90s with no interaction → kiosk opens automatically.
  - Existing pages unbroken: Dashboard (map at bottom), Monitor (per-segment click overlay + average still work), Sensors, Reports, Waveform, 3D Track.
  - Visuals: panels read as "lit" (subtle gradients/glows), dark theme + amber/electric palette intact.
  - All on-screen text is English.

- [ ] **Step 3: Final commit + branch ready**

```bash
git add -A
git commit -m "chore: SHIE judging dashboard improvements complete" || echo "nothing to commit"
git log --oneline -12
```

---

## Self-Review (author checklist — already applied)

- **Spec coverage:** Story view (T4–6), trust chips (T2–3,5), luminous depth (T2), kiosk lead + idle return (T7–8), impact framing/validated figures (T1,4–5), touch-first (T2 sizing, T6 swipe, T9 tap-explain). All spec §5 components mapped.
- **Placeholders:** none — every step has exact anchors + full code.
- **Type/name consistency:** `storyBeatsHTML`, `impactStripHTML`, `activeNodeCount`, `renderStory`, `storyGo/storyGoTo`, `bindStorySwipe`, `PIEZO`, `fmtNum`, `explain`, `resetIdleTimer/initIdleKiosk` — defined before use; `goPage` 'story' case matches nav `data-page="story"`.
- **Reliability:** additive only; existing functions untouched except 3 surgical `goPage`/`init` insertions.
