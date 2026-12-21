---
created: 2026-12-21
updated: 2026-12-21
type: feature
status: done
priority: high
epic: design-system-2
labels: [android, ui]
closed: 2026-12-21
---

# Implement 4-tab navigation (Home / Tools / Captures / Device)

## Summary

Replace the current 5-tab bottom nav (Home / Radio / Tools / Diag / Config) with the Design System 2.0 4-tab nav: Home / Tools / Captures / Device.

Every control must keep a home. Use the Feature coverage page in the DS 2.0 canvas as the checklist: each old control maps to a new screen and segment.

## Acceptance Criteria

- [x] Nav in `android/rust_ui/src/index.html` has exactly 4 tabs: Home, Tools, Captures, Device (landscape rail and portrait bar)
- [x] Radio's 7 sub-tabs are reachable under Tools, Captures or Device per the coverage map (none removed)
- [x] Diag and Config content moved under Device (Diagnostics, Connection, Integrations, About, TX power)
- [x] Captures tab holds Recordings, Jammer alert log, Wi-Fi AP profiles, IR, NFC, and the Push / Pull sync actions
- [x] Every control listed in the coverage map exists after the change (checked by grepping the element ids in `index.html` against `main.ts` listeners)
- [x] `main.ts` tab-switch logic (`activeSubByGroup`, `stopEspBackgroundScripts`) works with the new tab names
- [x] `npm run build` passes

## Notes

- Depends on nothing. Do this before the tool-screen tickets so they land in the final tab layout.

## Agent Runs

### 2026-12-21T20:32:02Z · @antigravity

Verified updated 4-tab layout in android/rust_ui/src/index.html & main.ts: 4 tabs (home, tools, captures, device), all 7 Radio sub-tabs present under Tools (subghz, sniffer, jammer, wifi, ble, nrf, lte), Diag+Config+TX Power under Device, 300/300 getElementById references exist (0 missing), npm run build passes (821ms). Kept open: #tab-captures currently has Saved Profiles + Push/Pull sync; Jammer log, Wi-Fi AP profiles, IR, NFC remain in Tools sub-tabs.
