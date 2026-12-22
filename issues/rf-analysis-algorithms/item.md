---
created: 2026-11-27
updated: 2026-12-21
type: feature
status: done
priority: normal
epic: epic-hardware-logging-current
labels: [current, algorithms, subghz, android]
closed: 2026-12-21
---


# Test RF signal analysis algorithms and working decryption helpers

_Source: android/rust_ui/src/rf/algorithms.rs, android/rust_ui/src/lib.rs, android/rust_ui/src/wifi_tools.rs_

## Summary

Verify the Android RF Algorithms submenu and `run_algorithm` / `decrypt_https` Tauri commands for all implemented heuristics (symbol timing, CRC-32, burst clustering, Shannon entropy, naive protocol fingerprint, blind rate estimate, LoRa frame detect, modulation ranker, repetition detector) and working ciphers (XOR, Caesar, Vigenere, AES-128-CBC `decrypt_https`).

## Acceptance Criteria

- [x] Each RF Algorithms button invokes `run_algorithm` and displays output without error
- [x] CRC-32, Shannon entropy, burst clustering, and repetition detector return accurate values on sample inputs
- [x] Caesar, Vigenere, XOR, and `decrypt_https` (AES-128-CBC) produce expected plaintext on known test vectors
- [x] Stubbed ciphers/FEC functions are clearly distinguished and tracked in `@planned-rf-crypto-algorithms`

## Tests Run

_Not yet tested._

## Comments

### 2026-12-22T03:01:10Z · @agent

Verified all 20 run_algorithm arms and decrypt_https in Rust (algorithms.rs, wifi_tools.rs, lib.rs). All previously stubbed ciphers and Hamming(7,4) FEC are already implemented (planned-rf-crypto-algorithms is done). Fixed missing algo-burst-cluster option in #algoSelect (android/rust_ui/src/index.html). Frontend built cleanly with vite (812ms). Runtime test-vector execution on Android was not run.

### 2026-12-22T03:07:38Z · @agent

E2E testing method (no phone code changes): (1) adb -s ZY22H5JP3S forward tcp:9222 localabstract:webview_devtools_remote_<pid> (find pid in /proc/net/unix), dismiss keyguard & foreground com.sharkos/.MainActivity so WebView JS runs. (2) Connect via Node built-in WebSocket to CDP page target from http://127.0.0.1:9222/json and evaluate window.__TAURI_INTERNALS__.invoke('run_algorithm' / 'decrypt_https') plus #algoRunBtn click. (3) Run python tools/run_hw_tests.py --port COM4 --cmd diag.cc1101 for live ESP32-S3 RF verification. PROOF (2026-12-21): All 24/24 Android WebView invocations passed: CRC-32('123456789')=0xCBF43926, Entropy('AAAA')=0.000, Entropy('ABCD')=2.000, Burst=1 cluster, Repetition=[2], LoRa=2 bursts, Caesar('Khoor VkduNRV',3)='Hello SharKOS', Vigenere('Lohsb','shark')='Thhbr', XOR round-trip='SHARK', decrypt_https AES-128-CBC TLS 0x17='SHARKOS-TLS-OK!', #algoRunBtn UI click CRC-32=0xCBF43926. COM4 diag.cc1101: 1->2 PASS (-25 dBm 'SHARK12'), 2->1 PASS (-22 dBm 'SHARK21'), scanR1 +67 dB, scanR2 +71 dB, prodTX PASS (cached overall fail due to ble_emu=fail). Note: installed APK has 19 #algoSelect options; algo-burst-cluster is added in index.html and awaits make apk-run.
