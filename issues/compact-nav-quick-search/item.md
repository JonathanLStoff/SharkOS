---
created: 2026-12-21
updated: 2026-12-21
type: feature
status: done
priority: normal
epic: epic-planned-wifi-ble-tools
labels: [qol, android, ui]
closed: 2026-12-21
---

# Compact sub-pill nav and quick tool search filter

_Source: android/rust_ui/src/index.html, android/rust_ui/src/main.ts, android/rust_ui/src/styles.css_

## Summary

Add a lightweight quick-jump search button (`🔍`) on the **Tools** tab header and compact edge-fade indicators on horizontal sub-pill strips so users can jump straight to any module (`GPIO`, `LTE`, `Algo`, `Vulns`, `Cell`, `Scope`, `TX Power`) without blind horizontal scrolling.

## Motivation

Screenshot audits showed several Tools sub-pills (`GPIO & scope`, `RF & crypto`, `File inspector`, `Apps & SD`) and Wi-Fi sub-tabs (`Broadcast`) sit off-screen to the right with no obvious scroll cue, making tools hard to discover and slow to reach.

## Implementation Plan

1. Add subtle CSS right/left gradient edge fades on `.pill-strip` and `.tool-seg` so overflow is immediately obvious.
2. Add a small `🔍` button in the Tools header (or top-bar) opening a quick-jump modal with fuzzy filtering over all tabs, sub-tabs, and major actions (e.g. typing `cell`, `scope`, `cve`, `power`, `db`).
3. Selecting a result immediately navigates to that tab/sub-tab, scrolls the active pill into view (`scrollIntoView({ inline: 'center' })`), and highlights the target card briefly.
4. Keep keyboard auto-focus and instant Esc/backdrop dismiss.

## Edge Cases & Risks

- Ensure edge fades use `pointer-events: none` so pills remain cleanly tappable at the screen edges.
- Works 100% offline with zero ESP32 dependency.

## Acceptance Criteria

- [ ] `.pill-strip` and `.tool-seg` visibly indicate horizontal overflow with clean edge fades
- [ ] Active sub-pill automatically centers itself in view when jumped to from Home or search
- [ ] Quick-jump search finds `gpio`, `cell`, `vulns`, `sniffer`, `tx power`, and `algo` in `<= 2` keystrokes
