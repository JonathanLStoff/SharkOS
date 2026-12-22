#pragma once

#include <Arduino.h>

enum SdrPhase {
  SDR_PHASE_IDLE = 0,
  SDR_PHASE_RADIO_DARK = 1,
  SDR_PHASE_RESTORING = 2,
  SDR_PHASE_SENDING = 3,
  SDR_PHASE_TX = 4,
};

// Public arbiter + cycle-scheduler API called from events.ino / hw_diag.ino / main.ino.
void sdr_arbiter_init();
bool sdr_radio_to_sdr();
void sdr_radio_to_ble();
SdrPhase sdr_get_phase();
const char *sdr_get_phase_name();

// Validate a band against NoModem's reachable FDD bands (1840-2780 MHz).
bool sdr_band_to_range(int band, int32_t &lo_khz, int32_t &hi_khz);

// Start a single-shot or repeating cell scan. Returns false + errOut on invalid params or busy.
bool sdr_scan_start(const String &scope,
                    const int *bands,
                    int num_bands,
                    int window_s,
                    bool cycle,
                    int gap_s,
                    String &errOut);

// Request stop at the end of the current window.
void sdr_scan_stop();

// Sweep an LTE uplink band (2, 7, 25, or 30) measuring real raw I/Q RMS power (dBFS).
bool sdr_uplink_start(int band, String &errOut);

// Sweep any tunable SDR range (default 2400-2484 MHz Wi-Fi/BT) measuring relative dBFS.
bool sdr_spectrum_start(uint32_t f_start, uint32_t f_stop, uint32_t step, String &errOut);

// Run NoModem's synthetic PSS/SSS cell-search self-test on core 1 (no radio needed).
void sdr_run_selftest();

// Return stored crystal correction JSON for cell.xtal.get.
String sdr_xtal_json();

// Start a bounded single-frequency signal meter window (reuses radio arbiter + window_s).
bool sdr_lock_start(float mhz, int window_s, String &errOut);

// Save/load default scan config in NVS.
bool sdr_scan_save_config(const String &scope, const int *bands, int num_bands, int window_s, String &errOut);

// Return JSON status for cell.scan.status.
String sdr_scan_status_json();

// Main-loop tick: handles cycle scheduling, watchdog, and post-restore BLE flush.
void sdr_scan_tick();

// Request an exclusive SDR TX window (must pass sdr_tx_interlock_check first).
bool sdr_tx_window_request(const char *kind,
                           float freqMhz,
                           int powerDbm,
                           int durationS,
                           String &errOut);

// Immediately abort any active TX window and disarm.
void sdr_tx_abort();

// Whether the arbiter is currently in RADIO_DARK (for RGB LED override).
bool sdr_is_radio_dark();
