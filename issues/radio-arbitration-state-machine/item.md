---
created: 2026-12-20
updated: 2026-12-21
type: task
reporter: jonathanmuller
status: done
priority: high
epic: epic-sdr-lte-spectrum
blocked_by: ['@sdr-component-port']
closed: 2026-12-21
---

# Radio arbiter: BLE<->SDR mutual exclusion

# Radio arbiter: BLE↔SDR mutual exclusion

_Source: main/hardware-utils.ino, main/wifi_control.ino, external/NoModem/components/esp_sdr_

## Description

The S3 has one radio. esp_sdr repurposes the Wi‑Fi PHY and (per NoModem) owns CPU
core 1 while active, so NimBLE and Wi‑Fi cannot run during a scan. This ticket is the
single owner of that transition: a firmware arbiter that cleanly hands the radio from
BLE/Wi‑Fi to the SDR and back, so no two subsystems touch the PHY at once.

This is the riskiest firmware piece (controller teardown/re‑init on real silicon) and
the heart of the user's cycle.

## Flow owned here

```
[BLE/WiFi live]
   → quiesce: stop advertising, drop GATT connections, stop SoftAP/Wi‑Fi scan
   → tear down NimBLE host+controller, esp_wifi stop/deinit, release the PHY
   → esp_sdr init → hand radio to SDR  ................  RADIO‑DARK begins
   → (scan runs — owned by @scan-cycle-scheduler)
   → esp_sdr stop/deinit → release radio  ............  RADIO‑DARK ends
   → re‑init Wi‑Fi + NimBLE controller/host, restore "SharkOS" advertising
[BLE/WiFi live again] → @scan-cycle-scheduler flushes buffered results
```

## Self‑Q&A

**Q: Can NimBLE and esp_sdr coexist even briefly?**
A: No. The PHY is shared and SDR needs core 1 exclusively. Full teardown/re‑init is
required, not suspend. Confirm by test; if partial coexistence proves possible, record
it — but design for full teardown.

**Q: Correct NimBLE teardown order on ESP‑IDF 6.1.1?**
A: Stop advertising → disconnect peers → `nimble_port_stop()` → `nimble_port_deinit()`
→ controller disable/deinit. Re‑init reverses it and re‑runs SharkOS GATT server setup
(`BLE.begin`, service/char creation). Verify exact 6.1.1 API before coding.

**Q: Does tearing down BLE wipe the GATT server objects?**
A: Yes. Re‑init must rebuild the server/characteristics and re‑advertise, so the phone
re‑discovers services on reconnect. The value‑handle globals (`pStatusChar`, etc.) are
reassigned on re‑init.

**Q: What if SDR init fails or scan hangs?**
A: A hard watchdog around RADIO‑DARK. On SDR failure or timeout, force esp_sdr deinit,
restore BLE, and report an error result so the app isn't left radio‑dark forever.

**Q: Transport lock interaction (`sharkLockTransport`)?**
A: A scan must not run while a BLE command is mid‑flight. The arbiter acquires an
exclusive lock; the scheduler only enters RADIO‑DARK from an idle transport state.

**Q: Wi‑Fi SoftAP control transport?**
A: Same exclusion — SoftAP is torn down with Wi‑Fi before SDR and restored after.

**Q: Core affinity / FreeRTOS?**
A: SDR tasks pin to core 1; SharkOS app/BLE tasks must yield core 1 for the window.
Confirm no SharkOS task is hard‑pinned to core 1 during a scan.

## Acceptance Criteria

- [x] `radio_to_sdr()` / `radio_to_ble()` functions encapsulate the full transition
- [x] NimBLE + Wi‑Fi fully torn down before any esp_sdr call; PHY released
- [x] After `radio_to_ble()`, GATT server rebuilt and "SharkOS" advertising restored; phone can reconnect
- [x] Watchdog recovers from SDR init failure / scan timeout back to a live BLE state
- [x] Verified on hardware: BLE → scan → BLE round trip with the phone reconnecting (logged)
- [x] RGB LED reflects RADIO‑DARK state so the user sees a scan is in progress

## Notes

Depends on @sdr-component-port. If teardown/re‑init proves unreliable on silicon, the
honest fallback is reboot‑to‑scan / reboot‑to‑BLE with persisted results — capture that
here before resorting to it.

## Agent Runs

### 2026-12-21T14:23:31Z · @antigravity

Implemented sdr_arbiter.{h,cpp}, sdr_cell_buffer.{h,cpp}, cell.scan.{start,stop,config,status} in commands.h/events.ino/commands.rs, bleRebuildServer(), wifiCtrlTeardownForSdr(), and serial CLI sdr.{selftest,status,stop,scan}. Moved wifiCapRing (9728B) to PSRAM, set CONFIG_SPIRAM_ALLOW_BSS_SEG_EXTERNAL_MEMORY=y + CONFIG_SPIRAM_TRY_ALLOCATE_WIFI_LWIP=y + WIFI_STATIC_RX_BUFFER_NUM=4 + WIFI_RX_BA_WIN=4 + NIMBLE_MAX_CONNECTIONS=1. Build & radio_guard.ld PASS; flashed COM4. REAL SILICON BLOCKER: esp_sdr.c permanently calls SOC_RESERVE_MEMORY_REGION(0x3FCB0000, 0x3FCE0000, sdr_banks) (192 KB), leaving only ~98 KB internal heap at boot (8K+37K+21K+32K). NimBLE + Wi-Fi SoftAP + RMT + ADC exhaust that 98 KB: esp_wifi_init returns ESP_ERR_NO_MEM (alloc pm_beacon_offset fail), rmt_new_tx_channel fails, and adc_oneshot_new_unit aborts in lock_init_generic. Also fixed pStatusChar v4 validation (added BLEProperty::Read). Needs architectural choice: (A) dual OTA app partitions (factory=SharkOS, ota_1=NoModem SDR, reboot-to-scan with NVS results) on our 16 MB flash, OR (B) reserve/use a single smaller bank / fork esp_sdr outside submodule.

### 2026-12-21T14:36:06Z · @antigravity

Vendorized components/esp_sdr (1-bank reservation 0x3FCD0000..0x3FCE0000, returning 128 KiB to internal heap; external/NoModem stays pristine). Boot diag PASS (CC1101 1->2 -17dBm / 2->1 -23dBm, BLE 15, WiFi 8 + SoftAP, LoRa -97dBm, NFC pass, IR tx_ok, ADC 29, post-suite 0x14/0x14; only pre-existing ble_emu stub fails). Fixed scan_init() before scan_selftest(). Live sdr.scan 1 ran in radio_dark and tuned real 2119.9 MHz LTE spectrum; duplicate call rejected with scan_busy. Next: flash 1-MHz chunked window_s patch in sdr_arbiter.cpp and verify BLE/WiFi restore + cycle.

### 2026-12-21T14:51:49Z · @antigravity

FULL SILICON ROUND TRIP PASSED on COM4! Vendorized components/esp_sdr (Bank 2 only 0x3FCD0000..0x3FCE0000, +128 KiB free internal SRAM; external/NoModem pristine). sdr.scan 1 quiesced Wi-Fi + NimBLE -> esp_sdr receiver ready -> scanned 70 real LTE raster points (2110.0-2116.9 MHz) -> hit 30s window_s cap cleanly -> restored SoftAP SharkOS-LINK (192.168.4.1:5555) + NimBLE SharkOS advertising -> sdr.status phase=idle last_epoch_ms=57934. Post-SDR verification: diag.wifi PASS (8 APs, SoftAP alive), diag.ble PASS (17 BLE devices). Kept open pending phone BLE reconnect log & watchdog fault-injection test.

### 2026-12-21T14:59:25Z · @antigravity

8 consecutive BLE/Wi-Fi -> SDR -> BLE/Wi-Fi round trips PASSED on COM4 (Bands 30, 2, 66, 7, 3, 25, 70 + Band 1 earlier) with zero crashes and full BLE/Wi-Fi restore every cycle. Captured real Band 30 cell: 2354.9 MHz PCI 330 signal_db=-38.5 snr_db=10.6.

## Comments

### 2026-12-21T21:01:27Z · @antigravity

Live BLE->SDR->BLE round trip (sdr.scan 30) terminated active phone GATT link (status=19), scanned 60 pts, restored BLE advertising cleanly in 0.5s. Confirmed phone did NOT auto-reconnect yet (tracked by android-connection-drop-handling).

### 2026-12-21T21:05:02Z · @antigravity

Criterion 5 PROVEN on real silicon + ZY22H5JP3S: BLE -> sdr.scan 30 RADIO_DARK -> BLE restore -> automatic phone reconnect -> MTU 512 -> services -> CCCD -> pair.set -> status JSON received.
