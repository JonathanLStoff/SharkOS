---
created: 2026-11-27
updated: 2026-11-28
type: feature
status: done
priority: low
epic: epic-planned-sd-system-apps
labels: [planned, algorithms, android]
closed: 2026-11-28
---

# Replace stubbed RF & crypto algorithms in algorithms.rs with real implementations

_Source: android/rust_ui/src/rf/algorithms.rs_

## Summary

Replace pass-through/toy stubs in `android/rust_ui/src/rf/algorithms.rs` with real implementations: `fec_recovery_attempt`, `aes128_ecb_decrypt`, `aes256_cbc_decrypt`, `des_decrypt`, `triple_des_decrypt`, `blowfish_decrypt`, `rc4_decrypt`, `chacha20_decrypt`, plus improved `protocol_fingerprint` and `blind_rate_estimate`.

## Acceptance Criteria

- [x] All cipher functions use vetted Rust crypto crates and pass standard known-answer vectors
- [x] FEC recovery implements real error correction (e.g., Hamming/Reed-Solomon/Manchester checks)
- [x] Protocol fingerprint and blind rate estimator use real RF framing heuristics
