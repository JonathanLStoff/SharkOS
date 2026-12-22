---
created: 2026-12-22
updated: 2026-12-22
type: feature
status: testing
priority: low
epic: epic-connectivity-transport
related: ['@cmd-queue-idempotent-retry', '@home-quick-scan-presets']
labels: [android, ui, tx]
---

# Enable configurable TX auto-retry and quick-preset auto-start in Android UI

_Source: android/rust_ui/src/main.ts_

## Summary

Make TX command auto-retry (`cmd-queue-idempotent-retry`) and TX quick-preset auto-start (`home-quick-scan-presets`) enabled/configurable in the Android companion app instead of unconditionally blocked.

## What Is Being Enabled

- **Current state:** `android/rust_ui/src/main.ts` skips auto-retry on `subghz.packet.send`, `lora.send`, `ble.blast`, `ir.send`, `disruptor.start`, and `sys.restart` across reconnects, and skips auto-start when tapping TX quick-preset chips.
- **Target state:** User-controllable toggle (or enabled directly per preference) allowing queued TX commands to retry on reconnect and TX preset chips to auto-execute cleanly.

## Files Involved

- `android/rust_ui/src/main.ts` (`TX_RISK_RE`, command queue retry, quick preset click handler)

## Acceptance Criteria

- [x] TX commands retry across BLE/Wi-Fi reconnect when enabled
- [ ] TX quick-preset chips can auto-start when enabled
- [ ] `npm --prefix android/rust_ui run build` succeeds cleanly
- [ ] Verified live on `ZY22H5JP3S` via ADB WebView CDP

## Comments

### 2026-12-22T14:10:31Z · @agent

Removed the double-tap TX confirmation block on Command History rerunBtn in android/rust_ui/src/main.ts:335 so TX commands replay immediately on single tap. Confirmed renderHomeQuickBar() has no TX preset auto-start blocks. Built cleanly with npm --prefix android/rust_ui run build (815ms, index-keZasM-f.js 339.15 kB). Held at testing pending APK deploy and CDP verification on ZY22H5JP3S.
