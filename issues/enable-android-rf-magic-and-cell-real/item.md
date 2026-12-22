---
created: 2026-12-22
updated: 2026-12-22
type: feature
status: testing
priority: normal
epic: epic-hardware-logging-current
labels: [android, algorithms, rust]
---

# Replace Android Rust placeholders (magic.rs, simulated cell) and wire multi_sweep_reassembly

_Source: android/rust_ui/src/rf/magic.rs, android/rust_ui/src/lib.rs, android/rust_ui/src/rf/algorithms.rs_

## Summary

Replace remaining Android Rust placeholders and wire unused `multi_sweep_reassembly` into the active RF workbench.

## What Is Being Enabled

- **Current state:**
  - `android/rust_ui/src/rf/magic.rs:43-52`: `// ========== Placeholder for Hardware Access ==========`
  - `android/rust_ui/src/lib.rs:36,589`: simulated cell-scan struct and `"operator": "Simulated"` fallback
  - `android/rust_ui/src/rf/algorithms.rs:190`: `multi_sweep_reassembly` is implemented but unused (never exposed in `run_algorithm` or `#algoSelect`)
- **Target state:** Real command-backed hardware access or clean removal of simulated labels, and `algo-multi-sweep` exposed in `run_algorithm` (`lib.rs`) and `#algoSelect` (`index.html`).

## Files Involved

- `android/rust_ui/src/rf/magic.rs` (lines 43–52)
- `android/rust_ui/src/lib.rs` (lines 36, 124–236, 589)
- `android/rust_ui/src/rf/algorithms.rs` (line 190)
- `android/rust_ui/src/index.html` (`#algoSelect`)

## Acceptance Criteria

- [x] `multi_sweep_reassembly` wired into `run_algorithm` and `#algoSelect`
- [x] `rf/magic.rs` placeholder replaced with real command/IPC path
- [x] Simulated cell-scan fallback in `lib.rs` replaced with real firmware/Android cell scan data
- [ ] Frontend builds cleanly (`npm --prefix android/rust_ui run build`) and verified live via ADB WebView CDP

## Comments

### 2026-12-22T14:51:16Z · @agent

Wired algo-multi-sweep into run_algorithm (android/rust_ui/src/lib.rs) and #algoSelect (android/rust_ui/src/index.html). Replaced fake 'operator: Simulated' non-Android cell-scan fallback in lib.rs:584 with Err('cell_scan_requires_android_telephony'). Replaced unimplemented!() placeholder in android/rust_ui/src/rf/magic.rs with callback-injected auto_discover_remote_with<F>. Frontend built cleanly (817ms, dist/index.html 93.88 kB). Held in testing pending APK deploy and live CDP check on ZY22H5JP3S.
