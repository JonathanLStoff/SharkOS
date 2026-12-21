---
created: 2026-12-20
updated: 2026-12-21
type: feature
reporter: jonathanmuller
status: done
priority: normal
epic: epic-sdr-lte-spectrum
related: ['@subghz-spectrum-analyzer']
blocked_by: ['@radio-arbitration-state-machine']
closed: 2026-12-21
---

# Wi-Fi/BT power-vs-frequency spectrum analyzer (SubGHz parity)

# Wi‑Fi/BT power‑vs‑frequency spectrum analyzer (Sub‑GHz parity)

_Source: external/NoModem/components/esp_sdr, main/subghz_control.ino, android/rust_ui/src/main.ts (makeDualSubghzChart/makeBarChart)_

## Description

The original goal: a "Wi‑Fi/BT Spectrum" analyzer that sweeps the 2.4 GHz region with
the SDR and plots signal strength vs frequency, mirroring the existing Sub‑GHz
analyzer. It shows the radio's real range/sensitivity and is the SharkOS‑original
counterpart to the LTE scanner — same SDR, same radio‑arbiter, different measurement.

## Self‑Q&A

**Q: Can esp_sdr give a raw power‑per‑bin sweep (not LTE‑specific)?**
A: esp_sdr exposes raw I/Q at a tunable center frequency. Compute band power by
tuning across the range and measuring energy (FFT bins or total power) per step. Reuse
esp‑dsp FFT already vendored in @sdr-component-port.

**Q: Sweep range and resolution?**
A: Default the 2.4 GHz ISM span (~2400–2483.5 MHz) for Wi‑Fi/BT. Step = SDR sample
bandwidth; expose coarse/fine. Also allow the LTE ranges the radio tunes to, so the
analyzer doubles as an LTE‑band energy view.

**Q: Reuse the Sub‑GHz chart?**
A: Yes — feed the same `{freq, dBm}` series shape the Sub‑GHz analyzer uses into
`makeBarChart` / `makeDualSubghzChart`. No new chart code (ponytail).

**Q: Same radio‑dark cycle as LTE?**
A: Yes — a sweep is radio‑exclusive too, so it runs through
@radio-arbitration-state-machine + @scan-cycle-scheduler with its own
`spectrum.*` command. BLE drops during the sweep, same handling as the LTE scan.

**Q: Command contract?**
A: `spectrum.start {f_start, f_stop, step, window_s, cycle}`, `spectrum.stop`,
results as `spectrum.point {freq, dbm}` + `spectrum.summary`. Keys synced
firmware↔Rust like `cell.scan.*`.

**Q: Calibration — real dBm or relative?**
A: Relative dB (like NoModem's scanner "signal dB, relative"), clearly labeled
relative. Absolute calibration is out of scope.

## Reference implementation (prototyped, moved out of the submodule)

A working receive-only power sweep was prototyped against esp_sdr's RX API (it was
drafted inside the NoModem submodule's `app_main.c`; moved here so the external module
stays pristine). Reimplement this in SharkOS's own firmware for `spectrum.*`:

```c
/* spectrum <from MHz> <to MHz> [step MHz]: tune each point, capture one ~16 MHz-wide
 * burst, print in-band power (DC removed) in dBFS. '*' marks a point the PLL could not lock. */
for (int32_t f = from; f <= to; f += step) {
    const int tr = esp_sdr_set_freq((uint32_t)f);           /* 0 = locked; nonzero = out of PLL window */
    struct esp_sdr_rx_burst b; uint64_t t0;
    const int rc = esp_sdr_rx_capture_at(ESP_SDR_RATE_16MSPS, ESP_SDR_SAMPLES_MAX, &b, 0, 3000, &t0);
    if (rc != 0) continue;
    int64_t si = 0, sq = 0, ss = 0;
    for (size_t k = 0; k < b.count; k++) {
        const int i = esp_sdr_rx_i(b.words[k]), q = esp_sdr_rx_q(b.words[k]);
        si += i; sq += q; ss += (int64_t)i * i + (int64_t)q * q;
    }
    const float nn = (float)b.count, mi = (float)si / nn, mq = (float)sq / nn;
    const float dbfs = 10.0f * log10f(((float)ss / nn - mi * mi - mq * mq) / 262144.0f + 1e-12f);
    /* emit {"mhz":f,"dbfs":dbfs,"locked":!tr} */
}
```

Key esp_sdr calls this proves usable: `esp_sdr_set_freq(mhz)`, `esp_sdr_rx_capture_at(rate, max, &burst, …)`,
`esp_sdr_rx_i/q(word)`, rate `ESP_SDR_RATE_16MSPS`. Power = mean |IQ|² with DC (mean I/Q) removed,
in dBFS relative to full scale (262144 = 512²).

## Acceptance Criteria

- [x] `spectrum.*` command keys synced in `main/commands.h` and `commands.rs`
- [x] Firmware sweeps a configurable range via esp_sdr through the radio arbiter; emits per‑bin power
- [x] Android "Wi‑Fi/BT Spectrum" section renders the sweep via the existing Sub‑GHz chart helper
- [x] Axis labeled relative dB; range/step configurable from the app
- [x] Runs inside the radio‑dark cycle with the same reconnect handling as the LTE scan
- [x] Hardware sweep shows the 2.4 GHz noise floor and nearby Wi‑Fi/BT activity (screenshot)

## Comments

### 2026-12-21T21:37:36Z · @antigravity

PROVEN on COM4 in 1.4s RADIO_DARK: sdr.spectrum 2400 2484 4 returned 22 bins (371B), floor=-38.7 dBFS, live peaks 2428 MHz (-20.9 dBFS, +17.8dB) & 2408 MHz (-21.6 dBFS) & 2452 MHz (-27.7 dBFS), BLE/Wi-Fi restored cleanly. Synced spectrum.{start,stop} in commands.h/commands.rs and wired UI card in #sub-lte.
