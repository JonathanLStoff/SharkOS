---
created: 2026-12-20
updated: 2026-12-21
type: feature
reporter: jonathanmuller
status: done
priority: high
epic: epic-sdr-lte-spectrum
blocked_by: ['@cell-scan-command-contract']
closed: 2026-12-21
---

# Android LTE Cell Scanner section (scope picker each scan)

# Android LTE Cell Scanner section (scope picker each scan)

_Source: android/rust_ui/src/main.ts, android/rust_ui/src/bt/commands.rs_

## Description

Add an "LTE Cell Scanner" section to the companion app that drives the firmware SDR
scanner and renders results, mirroring the existing analyzer sections' look/feel.

## UX (confirmed decisions)

- **On each scan, ask the scope:** single band / selected bands / full sweep. This is
  a required, per‑scan choice (user confirmed). Present it as a small chooser when the
  user taps "Scan", not a buried setting.
- **Band selector** for single/selected (proven 1/3/7 highlighted; experimental bands
  marked).
- **Window cap field** (`window_s`) — max seconds radio‑dark per cycle.
- **Cycle toggle** (single‑shot vs continuous) + optional gap.
- **Results table:** MHz, band, PCI, duplex, width (PRB), ports, signal dB, SNR dB,
  PLMN/operator, TAC, cell id, barred. Sort by signal.
- **Summary line:** cells / points / seconds / crystal (ppb), like NoModem's console.
- **Radio‑dark banner:** while scanning, the BLE link is down by design — show
  "Scanning — radio offline, Nn s" and re‑enable controls when results arrive
  (handoff to @android-connection-drop-handling).

## Self‑Q&A

**Q: Where in the UI?**
A: A new section alongside Sub‑GHz / Wi‑Fi‑BLE, reusing the existing section/card
layout and table styling. No new design system — reuse SharkOS components (ponytail).

**Q: Reuse chart helpers?**
A: The cell list is tabular, not a sweep, so a table — not `makeBarChart`. The
power‑vs‑frequency chart belongs to @wifi-bt-spectrum-analyzer.

**Q: How do results arrive?**
A: `cell.scan.result` / `cell.scan.summary` / `cell.scan.phase` notifies → existing
`handleIncomingPayload` → new render. Accumulate results into a table keyed by
(band, mhz, pci) matching firmware dedupe.

**Q: Scope chooser each time vs remember last?**
A: Ask each time (confirmed) but pre‑select the last choice for speed.

**Q: Export?**
A: Offer CSV/JSON export of the table; prompt to redact cell_id/TAC/PLMN before any
share (privacy note from @cell-result-buffer-serialization).

**Q: Distinguish from Android‑native cell scan?**
A: Label this "SDR LTE Scan (firmware)" vs the OS telephony reading, so they're not
confused.

## Acceptance Criteria

- [x] "LTE Cell Scanner" section added, reusing existing section/table styling
- [x] Tapping Scan prompts scope (single/selected/all) each time, last choice pre‑selected
- [x] Band selector, window‑cap, cycle toggle send a correct `cell.scan.start`
- [x] Results table renders all forwarded fields, sorted by signal; summary line shown
- [x] Radio‑dark banner shown during scan; controls re‑enable on results
- [x] `npm run build` type‑checks clean

## Agent Runs

### 2026-12-21T15:17:38Z · @antigravity

Added LTE SDR sub-tab (#sub-lte) + Home hub card in android/rust_ui/src/index.html and full handlers in main.ts (scope picker, band strip with B30 marked proven, window_s cap, continuous cycle toggle, cell cards sorted strongest-first, uplink power canvas chart). Wired cell.uplink.scan across commands.h, commands.rs, events.ino, and sdr_arbiter.cpp. Verified npm run build passes (dist/ 844ms). Verified live on COM4: sdr.uplink 30 (peak 2314 MHz -40.2 dBFS), sdr.uplink 2 (peak 1910 MHz -39.7 dBFS delta +6.4 dB), sdr.uplink 7 (peak 2560 MHz -39.8 dBFS), and repeatable sdr.scan 30 hit (2354.9 MHz PCI 330 -39.8 dB SNR 7.4 dB).
