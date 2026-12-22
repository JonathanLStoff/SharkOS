#include "sdr_arbiter.h"
#include "sdr_cell_buffer.h"
#include "sdr_scan.h"
#include "sdr_tx_interlock.h"
#include "sdr_tx.h"

extern "C" {
#include <esp_sdr/esp_sdr.h>
#include <board_xtal.h>
#include <sdr_os.h>
}
#include <esp_phy_init.h>
#include <esp_wifi.h>
#include <WiFi.h>
#include <BLE.h>
#include <Preferences.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <math.h>
#include <string.h>

// Implemented in main/hardware-utils.ino, main/wifi_control.ino, main/events.ino, main/main.ino
extern void bleRebuildServer();
extern void wifiCtrlSetup();
extern void wifiCtrlTeardownForSdr();
extern void notifyStatus(const char *s);
extern void setColor(uint8_t r, uint8_t g, uint8_t b);

// All FDD bands reachable by the ESP32-S3 SDR front end (1840-2780 MHz)
static const int32_t kAllRanges[][2] = {
  {1840000, 1880000}, // B3
  {1930000, 2020000}, // B2/B25/B70
  {2110000, 2200000}, // B1/B4/B66/B23
  {2350000, 2360000}, // B30
  {2620000, 2690000}, // B7
};
static const int kAllRangeCount = (int)(sizeof(kAllRanges) / sizeof(kAllRanges[0]));
static const int kKnownBands[] = {1, 2, 3, 4, 7, 23, 25, 30, 66, 70};

static volatile SdrPhase g_phase = SDR_PHASE_IDLE;
static volatile bool g_scanStopReq = false;
static volatile bool g_scanTaskDone = false;
static volatile bool g_cycleEnabled = false;
static volatile int g_windowS = 30;
static volatile int g_gapS = 0;
static volatile uint32_t g_phaseSinceMs = 0;
static volatile uint32_t g_nextCycleAtMs = 0;
static volatile uint32_t g_lastScanEpochMs = 0;
static volatile bool g_flushPending = false;
static bool g_sdrInitializedOnce = false;
static bool g_xtalStored = false;
static int32_t g_xtalPpb = 0;
static TaskHandle_t g_scanTask = nullptr;

static int32_t g_reqRanges[12][2];
static int g_reqRangeCount = 0;
static int g_reqBands[12];
static int g_reqBandCount = 0;
static String g_reqScope = "all";
static SdrScanSummary g_lastSummary;
static int g_uplinkBand = 30;
static String g_uplinkJson;
static volatile bool g_uplinkFlushPending = false;

static void setPhase(SdrPhase p) {
  g_phase = p;
  g_phaseSinceMs = millis();
  if (p == SDR_PHASE_RADIO_DARK) {
    setColor(160, 0, 255); // Magenta/purple = RADIO_DARK
  } else if (p == SDR_PHASE_TX) {
    setColor(255, 60, 0); // Red-orange = SDR TX
  }
}

void sdr_arbiter_init() {
  sdr_cell_buf_init();
  memset(&g_lastSummary, 0, sizeof(g_lastSummary));

  // Load persisted scan defaults if present
  Preferences p;
  if (p.begin("sharkos_sdr", true)) {
    g_reqScope = p.getString("scope", "all");
    g_windowS = p.getInt("window_s", 30);
    if (g_windowS < 5) g_windowS = 5;
    if (g_windowS > 120) g_windowS = 120;
    p.end();
  }
}

SdrPhase sdr_get_phase() { return g_phase; }

const char *sdr_get_phase_name() {
  switch (g_phase) {
    case SDR_PHASE_RADIO_DARK: return "radio_dark";
    case SDR_PHASE_RESTORING:  return "restoring";
    case SDR_PHASE_SENDING:    return "sending";
    case SDR_PHASE_TX:         return "tx";
    default:                   return "idle";
  }
}

bool sdr_is_radio_dark() {
  return g_phase == SDR_PHASE_RADIO_DARK || g_phase == SDR_PHASE_RESTORING || g_phase == SDR_PHASE_TX;
}

bool sdr_tx_window_request(const char *kind,
                           float freqMhz,
                           int powerDbm,
                           int durationS,
                           String &errOut) {
  if (!sdr_tx_interlock_check(kind, freqMhz, powerDbm, durationS, errOut)) {
    return false;
  }
  if (g_scanTask != nullptr || g_phase != SDR_PHASE_IDLE) {
    errOut = "radio_busy";
    return false;
  }
  // Map powerDbm (-20..+9) to esp_sdr_tx_set_gain step (0..17)
  int gainIdx = (int)((powerDbm + 20) * 17 / 29);
  if (gainIdx < 0) gainIdx = 0;
  if (gainIdx > 17) gainIdx = 17;
  uint32_t durMs = (durationS > 0) ? (uint32_t)durationS * 1000U : 100U;
  if (durMs > 10000U) durMs = 10000U;

  setPhase(SDR_PHASE_TX);
  sdr_tx_record_last(kind);

  bool ok = false;
  if (sdr_radio_to_sdr()) {
    int rc = sharkos_sdr_tx_tune((uint32_t)freqMhz, gainIdx);
    if (rc == 0) {
      rc = sharkos_sdr_tx_play_iq(nullptr, 0, durMs);
    }
    sharkos_sdr_tx_stop();
    ok = (rc == 0);
    if (!ok) {
      errOut = String("tx_rc_") + String(rc);
    }
  } else {
    errOut = "sdr_init_failed";
  }

  sdr_radio_to_ble();
  setPhase(SDR_PHASE_IDLE);
  return ok;
}

void sdr_tx_abort() {
  g_scanStopReq = true;
  sharkos_sdr_tx_stop();
  if (g_phase == SDR_PHASE_TX) {
    setPhase(SDR_PHASE_RESTORING);
    sdr_radio_to_ble();
    setPhase(SDR_PHASE_IDLE);
  }
  sdr_tx_interlock_disarm("abort");
}

bool sdr_band_to_range(int band, int32_t &lo_khz, int32_t &hi_khz) {
  bool valid = false;
  for (int b : kKnownBands) {
    if (b == band) { valid = true; break; }
  }
  if (!valid) return false;

  int32_t lo = 0, hi = 0;
  for (int32_t k = 1840000; k <= 2780000; k += 100) {
    if (scan_band(k) == band) {
      if (!lo) lo = k;
      hi = k;
    }
  }
  if (!lo) return false;
  lo_khz = lo;
  hi_khz = hi;
  return true;
}

bool sdr_radio_to_sdr() {
  Serial.println("[SDR-Arbiter] Quiescing Wi-Fi + BLE for RADIO_DARK...");
  setPhase(SDR_PHASE_RADIO_DARK);

  // 1. Stop Wi-Fi control server + SoftAP/STA cleanly
  wifiCtrlTeardownForSdr();
  WiFi.softAPdisconnect(true);
  WiFi.disconnect(true, false);
  WiFi.mode(WIFI_OFF);
  esp_wifi_stop();

  // 2. Stop BLE advertising and deinit NimBLE host (releaseMemory=false so begin() works again)
  if (BLE.isInitialized()) {
    BLE.getAdvertising().stop();
    BLE.end(false);
  }
  delay(80);

  // 3. Bring up NoModem SDR radio (repurposes Wi-Fi PHY)
  if (!g_sdrInitializedOnce) {
    g_xtalStored = (board_xtal_load(&g_xtalPpb) == 0);
    g_sdrInitializedOnce = true;
  }
  int rc = esp_sdr_set_freq_corr_ppb(g_xtalPpb);
  if (rc == 0) rc = esp_sdr_init();
  if (rc == 0) rc = esp_sdr_rx_set_lpf(0);
  if (rc == 0) rc = esp_sdr_rx_set_gain(40);
  if (rc == 0) rc = scan_init();

  if (rc != 0) {
    Serial.printf("[SDR-Arbiter] esp_sdr bring-up FAILED (rc=%d)\n", rc);
    snprintf(g_lastSummary.error, sizeof(g_lastSummary.error), "sdr_init_rc_%d", rc);
    g_lastSummary.ok = false;
    return false;
  }

  Serial.printf("[SDR-Arbiter] SDR ready (xtal=%ld ppb, %s)\n",
                (long)g_xtalPpb, g_xtalStored ? "stored" : "uncalibrated");
  return true;
}

void sdr_radio_to_ble() {
  Serial.println("[SDR-Arbiter] Restoring Wi-Fi + BLE from RADIO_DARK...");
  setPhase(SDR_PHASE_RESTORING);

  // Release PHY modem flag before restarting Wi-Fi/BLE
  esp_sdr_ready = false;
  esp_phy_disable(PHY_MODEM_WIFI);
  delay(50);

  // Restore Wi-Fi control AP (if not locked out by BLE)
  wifiCtrlSetup();

  // Rebuild BLE GATT server and restart "SharkOS" advertising
  bleRebuildServer();

  Serial.println("[SDR-Arbiter] BLE/Wi-Fi restored.");
}

static void sdrScanWorker(void *arg) {
  (void)arg;
  uint32_t startMs = millis();
  memset(&g_lastSummary, 0, sizeof(g_lastSummary));
  g_lastSummary.num_bands = g_reqBandCount;
  for (int i = 0; i < g_reqBandCount; i++) g_lastSummary.bands[i] = g_reqBands[i];

  struct cell cells[SCAN_CELLS_MAX];
  int found = 0;
  int totalPoints = 0;

  // Estimate raster points for summary
  for (int i = 0; i < g_reqRangeCount; i++) {
    totalPoints += (int)((g_reqRanges[i][1] - g_reqRanges[i][0]) / 100) + 1;
  }

  if (sdr_radio_to_sdr()) {
    int shifts = g_xtalStored ? 3 : CS_SHIFTS_WIDE;
    uint32_t deadlineMs = startMs + (uint32_t)g_windowS * 1000UL;
    int scannedPoints = 0;

    // Slice scan_run() into 1 MHz (10-point) chunks so window_s and sdr_scan_stop()
    // always terminate RADIO_DARK promptly without editing external/NoModem.
    for (int ri = 0; ri < g_reqRangeCount && !g_scanStopReq; ri++) {
      int32_t rlo = g_reqRanges[ri][0];
      int32_t rhi = g_reqRanges[ri][1];
      for (int32_t chunkLo = rlo; chunkLo <= rhi && !g_scanStopReq; chunkLo += 1000) {
        if ((int32_t)(millis() - deadlineMs) >= 0) {
          Serial.println("[SDR-Scan] window_s reached — ending RADIO_DARK.");
          ri = g_reqRangeCount;
          break;
        }
        int32_t chunkHi = chunkLo + 900;
        if (chunkHi > rhi) chunkHi = rhi;
        int32_t slice[1][2] = {{chunkLo, chunkHi}};
        struct cell chunkCells[SCAN_CELLS_MAX];
        int n = scan_run(slice, 1, shifts, chunkCells, SCAN_CELLS_MAX);
        scannedPoints += (int)((chunkHi - chunkLo) / 100) + 1;
        for (int ci = 0; ci < n; ci++) {
          sdr_cell_buf_upsert(chunkCells[ci], g_xtalPpb);
          if (found < SCAN_CELLS_MAX) cells[found++] = chunkCells[ci];
        }
      }
    }
    totalPoints = scannedPoints;
    scan_print(cells, found);

    // Optional crystal calibration when a cell with a MIB is found
    int32_t ppb = g_xtalPpb;
    int which = -1;
    if (found > 0 && scan_xtal_measure(cells, found, &ppb, &which) == 0) {
      if (labs(ppb) <= SCAN_XTAL_MAX_PPB) {
        g_xtalPpb = ppb;
        g_xtalStored = (board_xtal_store(ppb) == 0);
        esp_sdr_set_freq_corr_ppb(ppb);
        Serial.printf("[SDR-Scan] crystal updated: %ld ppb (%s)\n",
                      (long)ppb, g_xtalStored ? "stored" : "ram_only");
      }
    }

    g_lastSummary.ok = true;
    g_lastSummary.cells = found;
  } else {
    g_lastSummary.ok = false;
  }

  g_lastSummary.points = totalPoints;
  g_lastSummary.seconds = (millis() - startMs) / 1000;
  g_lastSummary.xtal_ppb = g_xtalPpb;
  g_lastScanEpochMs = millis();

  // Always restore BLE/Wi-Fi even on error!
  sdr_radio_to_ble();

  g_flushPending = true;
  g_scanTaskDone = true;
  g_scanTask = nullptr;
  vTaskDelete(nullptr);
}

static void sdrSelftestWorker(void *arg) {
  (void)arg;
  Serial.println("[SDR-Selftest] Running NoModem scan_selftest() on core 1...");
  if (sdr_radio_to_sdr()) {
    scan_selftest();
    Serial.println("[SDR-Selftest] Complete.");
  } else {
    Serial.println("[SDR-Selftest] sdr_radio_to_sdr() failed.");
  }
  sdr_radio_to_ble();
  setPhase(SDR_PHASE_IDLE);
  g_scanTask = nullptr;
  vTaskDelete(nullptr);
}

void sdr_run_selftest() {
  if (g_scanTask != nullptr || g_phase != SDR_PHASE_IDLE) {
    Serial.println("[SDR-Selftest] Busy — stop active scan first.");
    return;
  }
  xTaskCreatePinnedToCore(sdrSelftestWorker, "sdr_self", 16384, nullptr, 5, &g_scanTask, 1);
}

String sdr_xtal_json() {
  int32_t ppb = g_xtalPpb;
  bool stored = (board_xtal_load(&ppb) == 0);
  if (stored) {
    g_xtalPpb = ppb;
    g_xtalStored = true;
  }
  String s;
  s.reserve(72);
  s += "{\"cell_xtal\":{\"ppb\":";
  s += (long)ppb;
  s += ",\"stored\":";
  s += stored ? "true" : "false";
  s += "}}";
  return s;
}

bool sdr_lock_start(float mhz, int window_s, String &errOut) {
  if (g_scanTask != nullptr || g_phase != SDR_PHASE_IDLE) {
    errOut = "scan_busy";
    return false;
  }
  if (mhz < 1842.0f || mhz > 2780.0f) {
    errOut = "freq_out_of_range";
    return false;
  }
  if (window_s < 5 || window_s > 60) window_s = 20;
  int32_t khz = (int32_t)lroundf(mhz * 10.0f) * 100;
  g_reqRanges[0][0] = khz;
  g_reqRanges[0][1] = khz;
  g_reqRangeCount = 1;
  g_reqBands[0] = scan_band(khz);
  g_reqBandCount = 1;
  g_reqScope = "lock";
  g_windowS = window_s;
  g_gapS = 0;
  g_cycleEnabled = false;
  g_scanStopReq = false;
  g_scanTaskDone = false;
  g_flushPending = false;
  g_nextCycleAtMs = 0;

  BaseType_t ok = xTaskCreatePinnedToCore(sdrScanWorker, "sdr_lock", 16384, nullptr, 5, &g_scanTask, 1);
  if (ok != pdPASS) {
    errOut = "task_alloc_failed";
    setPhase(SDR_PHASE_IDLE);
    return false;
  }
  return true;
}

static bool uplinkBandRange(int band, uint32_t &lo_mhz, uint32_t &hi_mhz, uint32_t &step_mhz) {
  switch (band) {
    case 2:  lo_mhz = 1850; hi_mhz = 1910; step_mhz = 3; return true; // 21 pts
    case 25: lo_mhz = 1850; hi_mhz = 1915; step_mhz = 3; return true; // 22 pts
    case 30: lo_mhz = 2305; hi_mhz = 2315; step_mhz = 1; return true; // 11 pts
    case 7:  lo_mhz = 2500; hi_mhz = 2570; step_mhz = 4; return true; // 18 pts
    default: return false;
  }
}

static void sdrUplinkWorker(void *arg) {
  (void)arg;
  uint32_t lo = 0, hi = 0, step = 1;
  uplinkBandRange(g_uplinkBand, lo, hi, step);

  uint32_t mhzs[24];
  float dbs[24];
  int count = 0;
  float peakDb = -120.0f;
  float floorDb = 0.0f;
  uint32_t peakMhz = lo;

  if (sdr_radio_to_sdr()) {
    for (uint32_t mhz = lo; mhz <= hi && count < 24; mhz += step) {
      if (esp_sdr_set_freq(mhz) != 0) continue;
      struct esp_sdr_rx_burst burst;
      if (esp_sdr_rx_capture_at(ESP_SDR_RATE_16MSPS, 4096, &burst, 0, 5000, nullptr) != 0 || burst.count == 0) {
        continue;
      }
      double sumI = 0.0, sumQ = 0.0;
      for (size_t k = 0; k < burst.count; k++) {
        sumI += (double)esp_sdr_rx_i(burst.words[k]);
        sumQ += (double)esp_sdr_rx_q(burst.words[k]);
      }
      double meanI = sumI / (double)burst.count;
      double meanQ = sumQ / (double)burst.count;
      double var = 0.0;
      for (size_t k = 0; k < burst.count; k++) {
        double di = (double)esp_sdr_rx_i(burst.words[k]) - meanI;
        double dq = (double)esp_sdr_rx_q(burst.words[k]) - meanQ;
        var += di * di + dq * dq;
      }
      var /= (double)burst.count;
      // Full-scale complex magnitude^2 is ~2 * 512^2
      float db = (float)(10.0 * log10((var / (2.0 * 512.0 * 512.0)) + 1e-12));
      mhzs[count] = mhz;
      dbs[count] = db;
      if (db > peakDb) { peakDb = db; peakMhz = mhz; }
      floorDb += db;
      count++;
    }
    if (count > 0) floorDb /= (float)count;
    else floorDb = -90.0f;

    String j;
    j.reserve(460);
    j += "{\"uplink_sweep\":{\"band\":";
    j += g_uplinkBand;
    j += ",\"lo\":";
    j += lo;
    j += ",\"hi\":";
    j += hi;
    j += ",\"peak_mhz\":";
    j += peakMhz;
    j += ",\"peak_db\":";
    j += String(peakDb, 1);
    j += ",\"floor_db\":";
    j += String(floorDb, 1);
    j += ",\"delta_db\":";
    j += String(peakDb - floorDb, 1);
    j += ",\"pts\":[";
    for (int i = 0; i < count; i++) {
      if (i > 0) j += ',';
      j += '[';
      j += mhzs[i];
      j += ',';
      j += String(dbs[i], 1);
      j += ']';
    }
    j += "]}}";
    g_uplinkJson = j;
    Serial.println(g_uplinkJson);
  } else {
    g_uplinkJson = "{\"uplink_sweep\":{\"error\":\"sdr_init_failed\"}}";
  }

  sdr_radio_to_ble();
  g_uplinkFlushPending = true;
  g_scanTaskDone = true;
  g_scanTask = nullptr;
  vTaskDelete(nullptr);
}

bool sdr_uplink_start(int band, String &errOut) {
  if (g_scanTask != nullptr || g_phase != SDR_PHASE_IDLE) {
    errOut = "scan_busy";
    return false;
  }
  uint32_t lo = 0, hi = 0, step = 1;
  if (!uplinkBandRange(band, lo, hi, step)) {
    errOut = String("invalid_uplink_band_") + String(band);
    return false;
  }
  g_uplinkBand = band;
  g_scanStopReq = false;
  g_scanTaskDone = false;
  g_uplinkFlushPending = false;

  BaseType_t ok = xTaskCreatePinnedToCore(sdrUplinkWorker, "sdr_ul", 16384, nullptr, 5, &g_scanTask, 1);
  if (ok != pdPASS) {
    errOut = "task_alloc_failed";
    setPhase(SDR_PHASE_IDLE);
    return false;
  }
  return true;
}

static uint32_t g_specStartMhz = 2400;
static uint32_t g_specStopMhz = 2484;
static uint32_t g_specStepMhz = 4;

static void sdrSpectrumWorker(void *arg) {
  (void)arg;
  uint32_t mhzs[24];
  float dbs[24];
  int count = 0;
  float peakDb = -120.0f;
  float floorDb = 0.0f;
  uint32_t peakMhz = g_specStartMhz;

  if (sdr_radio_to_sdr()) {
    for (uint32_t mhz = g_specStartMhz; mhz <= g_specStopMhz && count < 24 && !g_scanStopReq; mhz += g_specStepMhz) {
      if (esp_sdr_set_freq(mhz) != 0) continue;
      struct esp_sdr_rx_burst burst;
      if (esp_sdr_rx_capture_at(ESP_SDR_RATE_16MSPS, 4096, &burst, 0, 5000, nullptr) != 0 || burst.count == 0) {
        continue;
      }
      double sumI = 0.0, sumQ = 0.0;
      for (size_t k = 0; k < burst.count; k++) {
        sumI += (double)esp_sdr_rx_i(burst.words[k]);
        sumQ += (double)esp_sdr_rx_q(burst.words[k]);
      }
      double meanI = sumI / (double)burst.count;
      double meanQ = sumQ / (double)burst.count;
      double var = 0.0;
      for (size_t k = 0; k < burst.count; k++) {
        double di = (double)esp_sdr_rx_i(burst.words[k]) - meanI;
        double dq = (double)esp_sdr_rx_q(burst.words[k]) - meanQ;
        var += di * di + dq * dq;
      }
      var /= (double)burst.count;
      float db = (float)(10.0 * log10((var / (2.0 * 512.0 * 512.0)) + 1e-12));
      mhzs[count] = mhz;
      dbs[count] = db;
      if (db > peakDb) { peakDb = db; peakMhz = mhz; }
      floorDb += db;
      count++;
    }
    if (count > 0) floorDb /= (float)count;
    else floorDb = -90.0f;

    String j;
    j.reserve(460);
    j += "{\"spectrum_summary\":{\"lo\":";
    j += g_specStartMhz;
    j += ",\"hi\":";
    j += g_specStopMhz;
    j += ",\"step\":";
    j += g_specStepMhz;
    j += ",\"peak_mhz\":";
    j += peakMhz;
    j += ",\"peak_db\":";
    j += String(peakDb, 1);
    j += ",\"floor_db\":";
    j += String(floorDb, 1);
    j += ",\"pts\":[";
    for (int i = 0; i < count; i++) {
      if (i > 0) j += ',';
      j += '[';
      j += mhzs[i];
      j += ',';
      j += String(dbs[i], 1);
      j += ']';
    }
    j += "]}}";
    g_uplinkJson = j;
    Serial.println(g_uplinkJson);
  } else {
    g_uplinkJson = "{\"spectrum_summary\":{\"error\":\"sdr_init_failed\"}}";
  }

  sdr_radio_to_ble();
  g_uplinkFlushPending = true;
  g_scanTaskDone = true;
  g_scanTask = nullptr;
  vTaskDelete(nullptr);
}

bool sdr_spectrum_start(uint32_t f_start, uint32_t f_stop, uint32_t step, String &errOut) {
  if (g_scanTask != nullptr || g_phase != SDR_PHASE_IDLE) {
    errOut = "scan_busy";
    return false;
  }
  if (f_start < 1840 || f_stop > 2780 || f_stop <= f_start) {
    errOut = "freq_out_of_range";
    return false;
  }
  if (step < 1) step = 1;
  g_specStartMhz = f_start;
  g_specStopMhz = f_stop;
  g_specStepMhz = step;
  g_scanStopReq = false;
  g_scanTaskDone = false;
  g_uplinkFlushPending = false;

  BaseType_t ok = xTaskCreatePinnedToCore(sdrSpectrumWorker, "sdr_spec", 16384, nullptr, 5, &g_scanTask, 1);
  if (ok != pdPASS) {
    errOut = "task_alloc_failed";
    setPhase(SDR_PHASE_IDLE);
    return false;
  }
  return true;
}

static bool prepareRanges(const String &scope, const int *bands, int num_bands, String &errOut) {
  if (scope == "all") {
    g_reqRangeCount = kAllRangeCount;
    for (int i = 0; i < kAllRangeCount; i++) {
      g_reqRanges[i][0] = kAllRanges[i][0];
      g_reqRanges[i][1] = kAllRanges[i][1];
    }
    g_reqBandCount = 5;
    g_reqBands[0] = 1; g_reqBands[1] = 2; g_reqBands[2] = 3; g_reqBands[3] = 7; g_reqBands[4] = 30;
    return true;
  }
  if (scope == "single" || scope == "selected") {
    if (!bands || num_bands <= 0 || num_bands > 12) {
      errOut = "bands_required";
      return false;
    }
    g_reqRangeCount = 0;
    g_reqBandCount = 0;
    for (int i = 0; i < num_bands; i++) {
      int32_t lo = 0, hi = 0;
      if (!sdr_band_to_range(bands[i], lo, hi)) {
        errOut = String("invalid_band_") + String(bands[i]);
        return false;
      }
      g_reqRanges[g_reqRangeCount][0] = lo;
      g_reqRanges[g_reqRangeCount][1] = hi;
      g_reqRangeCount++;
      g_reqBands[g_reqBandCount++] = bands[i];
    }
    return true;
  }
  errOut = "invalid_scope";
  return false;
}

bool sdr_scan_start(const String &scope,
                    const int *bands,
                    int num_bands,
                    int window_s,
                    bool cycle,
                    int gap_s,
                    String &errOut) {
  if (g_scanTask != nullptr || g_phase != SDR_PHASE_IDLE) {
    errOut = "scan_busy";
    return false;
  }
  if (window_s < 5 || window_s > 120) {
    errOut = "invalid_window_s";
    return false;
  }
  if (gap_s < 0 || gap_s > 600) {
    errOut = "invalid_gap_s";
    return false;
  }
  if (!prepareRanges(scope, bands, num_bands, errOut)) {
    return false;
  }

  g_reqScope = scope;
  g_windowS = window_s;
  g_gapS = gap_s;
  g_cycleEnabled = cycle;
  g_scanStopReq = false;
  g_scanTaskDone = false;
  g_flushPending = false;
  g_nextCycleAtMs = 0;

  BaseType_t ok = xTaskCreatePinnedToCore(sdrScanWorker, "sdr_scan", 16384, nullptr, 5, &g_scanTask, 1);
  if (ok != pdPASS) {
    errOut = "task_alloc_failed";
    setPhase(SDR_PHASE_IDLE);
    return false;
  }
  return true;
}

void sdr_scan_stop() {
  g_scanStopReq = true;
  g_cycleEnabled = false;
  g_nextCycleAtMs = 0;
  Serial.println("[SDR-Scan] Stop requested (will stop after current window).");
}

bool sdr_scan_save_config(const String &scope, const int *bands, int num_bands, int window_s, String &errOut) {
  if (window_s < 5 || window_s > 120) {
    errOut = "invalid_window_s";
    return false;
  }
  if (scope != "all" && scope != "single" && scope != "selected") {
    errOut = "invalid_scope";
    return false;
  }
  Preferences p;
  if (!p.begin("sharkos_sdr", false)) {
    errOut = "nvs_open_failed";
    return false;
  }
  p.putString("scope", scope);
  p.putInt("window_s", window_s);
  if (bands && num_bands > 0) {
    String bs;
    for (int i = 0; i < num_bands; i++) {
      if (i > 0) bs += ',';
      bs += bands[i];
    }
    p.putString("bands", bs);
  }
  p.end();
  return true;
}

String sdr_scan_status_json() {
  String s;
  s.reserve(160);
  s += "{\"cell_scan_status\":{\"phase\":\"";
  s += sdr_get_phase_name();
  s += "\",\"cells\":";
  s += sdr_cell_buf_count();
  s += ",\"last_epoch_ms\":";
  s += (unsigned long)g_lastScanEpochMs;
  s += ",\"cycle\":";
  s += g_cycleEnabled ? "true" : "false";
  s += ",\"window_s\":";
  s += g_windowS;
  s += ",\"xtal_ppb\":";
  s += (long)g_xtalPpb;
  s += "}}";
  return s;
}

void sdr_scan_tick() {
  // Handle completed scan window flush in main-loop (BLE/Wi-Fi are back up)
  if (g_scanTaskDone) {
    g_scanTaskDone = false;
    if (g_uplinkFlushPending) {
      g_uplinkFlushPending = false;
      setPhase(SDR_PHASE_SENDING);
      notifyStatus(g_uplinkJson.c_str());
    } else if (g_flushPending) {
      g_flushPending = false;
      setPhase(SDR_PHASE_SENDING);
      sdr_cell_buf_flush(g_lastSummary, notifyStatus);
    }
    setPhase(SDR_PHASE_IDLE);
    if (g_cycleEnabled && !g_scanStopReq) {
      g_nextCycleAtMs = millis() + (uint32_t)g_gapS * 1000UL;
    }
  }

  // Trigger next cycle if repeating
  if (g_phase == SDR_PHASE_IDLE && g_cycleEnabled && !g_scanStopReq && g_nextCycleAtMs > 0) {
    if ((int32_t)(millis() - g_nextCycleAtMs) >= 0) {
      g_nextCycleAtMs = 0;
      BaseType_t ok = xTaskCreatePinnedToCore(sdrScanWorker, "sdr_scan", 16384, nullptr, 5, &g_scanTask, 1);
      if (ok != pdPASS) {
        g_cycleEnabled = false;
        notifyStatus("{\"cell_scan_error\":\"task_alloc_failed\"}");
      }
    }
  }
}
