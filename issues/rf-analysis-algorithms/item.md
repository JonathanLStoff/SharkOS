---
created: 2026-11-27
updated: 2026-12-20
type: feature
status: open
priority: normal
epic: epic-hardware-logging-current
labels: [current, algorithms, subghz, android]
---

# Test RF signal analysis algorithms and working decryption helpers

_Source: android/rust_ui/src/rf/algorithms.rs, android/rust_ui/src/lib.rs, android/rust_ui/src/wifi_tools.rs_

## Summary

Verify the Android RF Algorithms submenu and `run_algorithm` / `decrypt_https` Tauri commands for all implemented heuristics (symbol timing, CRC-32, burst clustering, Shannon entropy, naive protocol fingerprint, blind rate estimate, LoRa frame detect, modulation ranker, repetition detector) and working ciphers (XOR, Caesar, Vigenere, AES-128-CBC `decrypt_https`).

## Acceptance Criteria

- [ ] Each RF Algorithms button invokes `run_algorithm` and displays output without error
- [ ] CRC-32, Shannon entropy, burst clustering, and repetition detector return accurate values on sample inputs
- [ ] Caesar, Vigenere, XOR, and `decrypt_https` (AES-128-CBC) produce expected plaintext on known test vectors
- [ ] Stubbed ciphers/FEC functions are clearly distinguished and tracked in `@planned-rf-crypto-algorithms`

## Tests Run

_Not yet tested._
