---
created: 2026-12-21
updated: 2026-12-21
type: feature
status: testing
priority: normal
labels: [android, ui]
---

# Implement Design System 2.0 (Phosphor) for Android app + HA card

## Summary

Adopt **Design System 2.0** ("Phosphor") for the Android companion app and the Home Assistant card. Source canvas: https://claude.ai/artifact/5QL8w6crq9cTUwy4XtwpUZ (Foundations + Android app pages). Reference: `docs/DESIGN.md`. Replaces Design System 1.0 (`android-design-system`).

## Acceptance Criteria

- [x] Phosphor color tokens (scope-black, surfaces, phosphor/amber/fault/trace, ink, line) in `android/rust_ui/src/styles.css`
- [x] Type roles: Space Grotesk display, Inter body, JetBrains Mono data/readout/label caps
- [x] Buttons per DS 2.0: 48px, solid primary / amber (TX only) / danger, outline ghost, plus lifecycle states `.is-sending` / `.is-sent` / `.is-failed`
- [x] Status chips (`.chip.rx/.tx/.fail/.trace`) and receipts (`.receipt.trace/.ok/.fail`)
- [x] Frontend build passes (`cd android/rust_ui && npm run build`)
- [x] Wire command lifecycle states into `main.ts` send path (Sending → Sent · ack ms / Failed · reason)
- [x] Persistent activity bar with STOP above the nav on every screen
- [x] 4-tab navigation (Home / Tools / Captures / Device) replacing Home / Radio / Tools / Diag / Config; check the Feature coverage page before removing any control
- [x] Sub-GHz screen matched to canvas (readout, band chips, Advanced fold, Send card)
- [x] Transmit confirm sheet for replays (Home pinned + Captures)
- [x] Failure receipt with Retry / Choose device
- [x] Every tool has a title + plain-words line; amber only on buttons that emit RF/IR
- [x] Wi-Fi (Networks/Capture/Clients/Analyze/Broadcast) and Bluetooth (Remotes/Emulate/Explore) segmented controls
- [x] NFC split into Read / Write / Emulate (Emulate has its own UID field `#nfcEmuText`; saved tags load into it)
- [ ] Device identity screen (tracked in `device-identity-resolver`)
- [x] Bundle fonts locally (currently loaded from Google Fonts; offline falls back to system fonts)
- [ ] Home Assistant `sharkos-card` light palette

## Comments

### 2026-12-21T19:02:04Z · @Claude

Done this pass: fonts bundled via @fontsource (Google Fonts link removed); activity bar with STOP above nav; sendCmd drives Sending/Sent/Failed on the pressed button and the activity bar. 'Sent' means the BLE write was accepted, not an ESP reply. Remaining: 4-tab nav, tool screens, HA card (sharkos-card is not in this repo).

### 2026-12-21T19:08:58Z · @claude

Audit of prior pass + 4-tab nav. Fixed: activity bar broke landscape rail layout (now wrapped in .content-col); silent background sendCmd calls no longer flip the focused button's state; fonts trimmed to latin subsets (42 -> 9 woff2); gov-flock badge moved off amber (amber = TX only); .badge.fail leftover #f87171 -> --danger. Nav: Radio+Tools merged into one Tools tab (13 tool pills), Diag+Config merged into Device, new Captures tab holds saved profiles + Sync/Load ESP, Home gets Pinned replays (first 4, tap to replay). Build + strict tsc clean; not run on a phone.

### 2026-12-21T19:16:13Z · @claude

Sub-GHz rebuilt to canvas (strongest-signal readout #subghzPeakFreq/#subghzPeakRssi, band chips with active state, Advanced fold holds range/mod/loopback/auto-lock). Tool headers on all 13 tools. Amber pass: 9 emitters -> amber, 15 non-emitters -> ghost. Failure receipt (#failReceipt) shows on any user-triggered sendCmd error with Retry/Choose device. Transmit confirm sheet (#txConfirmModal) gates Home pinned + Captures replays. Build + strict tsc clean; HTML balance + id check clean. Not run on a phone.

### 2026-12-21T19:38:42Z · @claude

NFC split into Read/Write/Emulate. Emulate + P2P now read their own field #nfcEmuText (was the Write field, which is hidden on another segment); saved-tag tap loads into it; Save .NFC moved to Read (it exports the last dump). Android side of DS 2.0 is implemented -> status testing. Still open: Device identity (own ticket device-identity-resolver, needs Rust registries + firmware fields) and HA card palette (card code not in this repo).

### 2026-12-21T20:10:23Z · @claude

On-device test (Motorola one 5G, adb + CDP). Portrait audit of all 24 screens: no sideways overflow, no clipped buttons, all tap targets >= 36px. Clicked 134 buttons: 110 sent, 0 JS errors; 3 LTE stop/status failures are ESP radio-dark during cell scan (failure receipt showed correctly). Fixes: manifest forced landscape -> portrait; DIAG FAIL tag amber -> red; in-progress badges amber -> cyan; sliders accent green; dBm label case; delete buttons 36px; launch no longer opens Android Bluetooth settings (quiet device lookup in trigger_bluetooth_connection_screen).
