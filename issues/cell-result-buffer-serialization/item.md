---
created: 2026-12-20
updated: 2026-12-21
type: task
reporter: jonathanmuller
status: done
priority: normal
epic: epic-sdr-lte-spectrum
blocked_by: ['@scan-cycle-scheduler']
closed: 2026-12-21
---

# Cell-result buffer + chunked BLE serialization

# Cell‑result buffer + chunked BLE serialization

_Source: main/subghz_control.ino (notifyStatus chunking), external/NoModem/apps/cell_scan/scan.c_

## Description

Capture the scanner's per‑cell findings into a buffer that survives the radio‑dark
window, then serialize them to the BLE status‑notify format once BT is back. The
scanner already emits a rich JSON object per cell; this ticket owns capturing and
replaying it, not computing it.

## Source JSON (from NoModem, preserve fields)

```json
{"mhz":2140.0,"band":1,"pci":37,"duplex":"FDD","cp":"normal","signal_db":-47.8,
 "snr_db":9.6,"prb":50,"ports":2,"offset_hz":-35,"xtal_ppb":9636,
 "plmn":["001-01","999-99"],"tac":4321,"cell_id":26113,"barred":false}
```

Wrap each as a `cell.scan.result` event; end the window with a `cell.scan.summary`.

## Self‑Q&A

**Q: Capture mechanism during radio‑dark?**
A: The scanner calls a C result callback (from @sdr-component-port's `sdr_scan.h`).
The callback appends the JSON into the buffer. No BLE touched here — BLE is down.

**Q: Buffer storage and size?**
A: PSRAM‑backed ring/vector. A full survey finds only a handful of cells (README shows
~4), so a few KB is plenty; cap at e.g. 64 cells and newest‑wins to stay bounded.

**Q: Dedupe?**
A: Key on (band, mhz, pci). On a continuous cycle, update the existing entry (refresh
signal/snr/epoch) rather than duplicating, so the phone sees a stable cell list.

**Q: Chunking over BLE?**
A: Reuse the existing `notifyStatus` path (≤180 B single packet, else `CHK:i/chunks:`
framing). One cell per notify fits comfortably under the 480 B single‑packet budget;
no need to batch multiple cells per packet.

**Q: Ordering / flush?**
A: Flush strongest‑signal first (most useful), then summary last so the app knows the
window is complete.

**Q: Privacy?**
A: README warns a scan reveals location (cell id + TAC + operator). Pass fields through
as‑is to the phone (local link), but note in @android-lte-scan-ui that exported/shared
scans should offer to redact cell_id/TAC/PLMN.

## Acceptance Criteria

- [x] C result callback appends each cell's JSON to a bounded PSRAM buffer during radio‑dark
- [x] Dedupe on (band, mhz, pci); continuous cycles update in place
- [x] On restore, each cell flushed as a `cell.scan.result` notify (chunked if needed), strongest first
- [x] `cell.scan.summary` sent last with cells/points/seconds/xtal
- [x] Buffer bounded (cap + newest‑wins); no leak across many cycles (heap stable, logged)
- [x] All NoModem fields preserved verbatim in the forwarded JSON

## Agent Runs

### 2026-12-21T14:59:25Z · @antigravity

REAL LIVE LTE CELL CAPTURED ON COM4! Band 30 sweep found: {"mhz":2354.9,"band":30,"pci":330,"duplex":"FDD","cp":"normal","signal_db":-38.5,"snr_db":10.6}. Persisted across 7 subsequent RADIO_DARK cycles in PSRAM buffer: final sdr.status reported {"phase":"idle","cells":1,"last_epoch_ms":556621,"cycle":false,"window_s":30,"xtal_ppb":0}.
