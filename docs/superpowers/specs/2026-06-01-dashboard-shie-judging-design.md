# PiezoRail Dashboard — SHIE 2026 Judging Improvements (Design)

**Date:** 2026-06-01
**Author:** Radit / Team Perzolex (with Claude)
**Target event:** SHIE 2026, Shanghai — June 10–13, 2026
**File touched:** `piezorail_dashboard_v5.html` (public dashboard, single-file)

---

## 1. Context & Goal

The public dashboard will be shown at the SHIE 2026 booth on a **touchscreen laptop**, used in
**mode D**: an **idle kiosk loop** that a presenter takes over for a **guided demo**, and that
**judges may also tap** themselves.

Judging priorities (from the team):

1. **Primary — Real-world impact (C):** judges should feel this solves a real problem at scale.
2. **Secondary — Novelty / wow (A):** self-powered rail monitoring via piezo harvesting.
3. **At-risk — Technical credibility (B):** the team worries non-technical judges won't grasp that
   the data/engineering is rigorous. The design must make credibility *glanceable*, not buried in
   raw numbers.

## 2. Constraints

- **Touch-first:** ≥44px tap targets; no hover-only reveals; swipe/tap navigation.
- **Reliability over ambition (~9 days to event):** all changes are **additive**. No rewrite of the
  working monitor charts, cloud polling, 3D track, FFT, or reports logic.
- **Single-file HTML** preserved; **same palette and fonts** (amber `#ffb547` + electric `#7cf8ff`,
  Bricolage Grotesque / Geist Mono). Dark theme kept, but with **more luminous depth** (see §8).
- **All text in English.**
- **Data source:** demo mode is the primary booth source; one live node optional. The Story view and
  impact figures must render correctly with or without live data.

## 3. Validated figures (source of truth)

Only these may be shown as measured/validated. Any aggregate derived from them is labelled
**"projected."**

| Figure | Value | Status |
|---|---|---|
| Peak power per unit | **568 mW** | validated |
| Field correlation | **r = 0.87 (30-day)** | validated |
| Harvest per active node | **3.6 Wh/day** | validated |
| Target rail network | **6,000 km** | validated/target |
| CO₂ avoided | **> 1,300 t/year** (Indonesia grid avg emission factor) | validated basis |

> Note: the older "0.5 kWh/km/day" figure from CLAUDE.md is **not** shown alongside the per-node
> 3.6 Wh/day figure to avoid an apparent contradiction; per-node harvest is the headline unit.

## 4. Chosen direction

**"Self-Powered Story"** — a new narrative centerpiece that opens the kiosk loop and leads the
guided demo. Directions A ("Living Energy" counter) and C ("Network Impact Map") are **absorbed as
elements inside it** rather than competing views.

## 5. Components

### 5.1 Story View (new section)
A new page/section `#page-story` (also reachable as the kiosk opener), landscape, touch-first.

- **Header:** title + "● LIVE DEMO" pill + a prominent **"Explore live dashboard →"** CTA that
  jumps to the interactive Dashboard.
- **Three beats** (swipeable on touch, tap dots/arrows; auto-advance in kiosk):
  - **① The Problem** — rail faults stay invisible; monitoring needs power + wiring along remote
    track, so most rail goes unmonitored.
  - **② The Innovation** — vibration → power. Animated PZT → LTC3588 → supercap flow; "568 mW/unit,
    **zero grid power**."
  - **③ The Proof** — dual-IMU + thermal sensing, anomaly thresholds, FFT, streaming live to this
    dashboard; validation chips (r=0.87, 30-day). This beat is the accessible answer to the
    "credibility won't land" worry.
- **Impact strip** (absorbs A + C): a live-ticking **per-node harvest counter (3.6 Wh/day)** scaling
  to the **6,000 km** network and **>1,300 t CO₂/yr**, plus a **self-powered nodes** tile (e.g. 8/8,
  "100% off-grid"). Any network total beyond the validated per-node/CO₂ figures is labelled
  "projected."

### 5.2 Touch-first polish (foundation, scope "A")
- Enforce ≥44px tap targets on nav tabs, mode tabs, segment rows, map/scope controls.
- Convert hover-only reveals to tap: per-segment metric tooltips (Monitor), any `title`-only hints,
  scenario hover-brighten. Provide a visible tap affordance.
- Swipe/tap between Story beats and (optionally) kiosk slides.

### 5.3 Trust-signal chip system (fixes at-risk "B")
- A small, reusable **credibility chip** style (✓ icon + short claim) used consistently:
  `✓ Field-validated r=0.87`, `✓ 30-day correlation`, `✓ 568 mW/unit peak`, `✓ Dual-IMU + thermal`.
- Placed where judges look: Story Proof beat, impact strip, and near the live cloud feed.

### 5.4 Kiosk integration
- Kiosk auto-loop **opens on the Story beats**, then continues into the existing slides.
- **Any tap exits** kiosk into the interactive dashboard (guided/self mode).
- **Idle timer** (e.g. ~60–90s of no interaction) **auto-returns to kiosk**, so the booth resets
  itself between judges. Reuses the existing kiosk engine; no new framework.

### 5.5 Impact framing across the dashboard
- Reframe key raw stat numbers into impact units (per-node Wh/day, self-powered node count, network
  projection, CO₂) on the Story view and, where natural, the existing stat cards — without removing
  the underlying technical readouts.

## 6. Data flow

- Story view + impact strip read from existing `state` (sensor aggregates, `hasRealData`, cloud feed)
  using the established demo/real-mode model. In demo mode the counters animate from realistic
  values; in real mode they reflect live nodes. No new data pipeline.
- Validated constants (§3) live in one small config object so figures are defined once and reused.

## 7. Reliability & non-goals

- **Additive only.** New `#page-story` section + nav entry; reused kiosk engine; CSS/markup chips and
  reframed labels. Existing Monitor/Sensors/Reports/Waveform/3D/Map logic untouched.
- **Non-goals:** no new backend, no firmware change, no Three.js version change, no palette/font
  change, no removal of existing panels or features.

## 8. Visual refinement — "more shade of light"

Add luminous depth to the dark theme (no palette change):
- Lighter **elevated surface tints** (raise `--bg-elevated` usage) and subtle top-lit gradients on
  hero/impact panels.
- Soft **accent glows** (amber/electric) on the Story beats, impact counters, and trust chips.
- Gentle elevation/shadow + hairline highlights so panels read as lit, not flat-black.
- Tuned live during implementation against the touchscreen.

## 9. Verification (manual + checks)

- `node --check` on the extracted `<script>` passes.
- Existing pages (Dashboard, Monitor, Sensors, Reports, Waveform, 3D Track) still render and the
  per-segment overlay, cloud polling, and map relocation still work.
- Story view: 3 beats swipe/tap on touch; "Explore live dashboard →" navigates correctly.
- Kiosk: idle loop opens on Story; tap exits; idle timer returns to kiosk.
- All shown figures match §3; derived aggregates are labelled "projected."
- Looks correct on the booth touchscreen resolution (landscape).

## 10. Open items

- None blocking. Final per-beat copy and exact glow/shade values tuned during build on the actual
  touchscreen.
