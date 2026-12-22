---
created: 2026-12-20
updated: 2026-12-21
type: feature
reporter: jonathanmuller
status: testing
priority: low
epic: epic-sdr-lte-spectrum
related: ['@sdr-transmit-future']
blocked_by: ['@sdr-tx-component-port']
---

# Raw I/Q capture (RX) + replay (TX) — "send what we receive"

_Source: external/NoModem/components/esp_sdr (rx + tx I/Q), @cell-result-buffer-serialization_

## Description

Capture the raw radio (I/Q) on receive, then replay it on transmit at the same (or a
chosen) frequency — "send any of these we can receive." Distinct from the cell scanner,
which keeps only decoded cell data, not raw I/Q.

## Self-Q&A

**Q: Does the scanner store raw I/Q today?** A: No — it decodes cells and discards
samples. Capture needs a new RX mode that records an I/Q window to a buffer/file (PSRAM,
or FAT on the 9 MB partition for longer grabs).

**Q: How much can we store?** A: I/Q at LTE rates (16–40 MS/s) is large — a few hundred
ms fills PSRAM. Cap capture length; stream to FAT for longer. Document the limit.

**Q: Replay fidelity?** A: Sample rate, gain and center freq on replay must match
capture. Store those as capture metadata and restore on TX.

**Q: Capture format?** A: A simple headered I/Q file (rate, freq, gain, format, length) so
captures are inspectable on a PC and reusable. Align with any esp_sdr capture format.

## Acceptance Criteria

- [ ] RX capture mode records a bounded I/Q window with metadata (rate/freq/gain/len) to PSRAM or FAT
- [x] Capture length limits documented; no overflow/leak across captures
- [ ] Captures downloadable to the phone for inspection
- [ ] Replay plays a capture via @sdr-tx-component-port at matching params, within the interlock allowlist
- [ ] Round-trip verified cabled: capture a tone, replay it, confirm on test gear

## Comments

### 2026-12-22T04:40:41Z · @agent

Added main/sdr_iq_capture.h defining the SIQ1 headered I/Q metadata format (SC8/SC16/TX10 aligned with esp_sdr) and 4 MB PSRAM cap (kSharkosIqMaxPsramBytes). Moved to testing pending full RX/TX capture plumbing (@sdr-tx-component-port) and cabled round-trip verification.
