// ─────────────────────────────────────────────────────────────────────────
// All-Band RF Jammer & Frequency-Sweep Detector (jammer_detect.ino)
//
// Passive RF spectrum & interference monitor across EVERY SharkOS
// radio and frequency band:
//   1. Sub-GHz 315 MHz ISM (303.8–345.0 MHz, CC1101)
//   2. Sub-GHz 433 MHz ISM (390.0–462.6 MHz, CC1101)
//   3. Sub-GHz 868/915 MHz ISM (868.0–927.5 MHz, CC1101)
//   4. LoRa CSS 868/915 MHz (LLCC68 ambient RSSI across 4 channels)
//   5. Wi-Fi 2.4 GHz (2412–2472 MHz, Ch 1–13 congestion + Deauth flood counter)
//   6. BLE 2.4 GHz (2402/2426/2480 MHz adv flood / spam density)
//   7. nRF24 2.4 GHz raw carrier sweep (2400–2525 MHz, 126 x 1 MHz RPD bins)
//   8. NFC 13.56 MHz external RF field (PN532) + IR 38 kHz optical saturation
//
// Distinguishes:
//   - "clear"    : normal noise floor or brief legitimate packet bursts (<40% duty)
//   - "targeted" : continuous high-duty carrier/noise pinned to 1–2 frequencies
//   - "sweep"    : broadband barrage (>=3 bins simultaneously hot) OR a sweeping
//                  jammer hopping across >=3 distinct frequencies over recent passes
// ─────────────────────────────────────────────────────────────────────────

#include "globals.h"
#include <ArduinoJson.h>
#include <SPI.h>
#include <WiFi.h>

extern ELECHOUSE_CC1101 cc1101_driver_1;
extern ELECHOUSE_CC1101 cc1101_driver_2;
extern LLCC68 lora;
extern Adafruit_PN532 nfc;
extern RF24 radio1;
extern bool radioOk_cc1101_1;
extern bool radioOk_cc1101_2;
extern bool radioOk_lora;
extern bool radioOk_nfc;
extern bool radioOk_nrf24;

// Updated passively by Wi-Fi promiscuous callback when active
volatile uint32_t g_wifiDeauthCount = 0;
volatile uint32_t g_wifiMgmtBurst   = 0;

static const int JAM_SUBGHZ_BINS = 16;
static const float kJamSubGhzMhz[JAM_SUBGHZ_BINS] = {
  // 315 MHz band (0..4)
  303.87f, 310.00f, 315.00f, 318.00f, 345.00f,
  // 433 MHz band (5..10)
  390.00f, 418.00f, 433.05f, 433.92f, 434.78f, 462.56f,
  // 868 / 915 MHz band (11..15)
  868.00f, 868.35f, 902.50f, 915.00f, 927.50f
};

static int8_t  g_jamBaseSub[JAM_SUBGHZ_BINS] = {0};
static bool    g_jamCalibrated = false;

// Rolling 6-pass history of peak hot bin index (-1 if none) to catch sweeping jammers
static const int JAM_HIST_LEN = 6;
static int8_t  g_jamHotBinHist[JAM_HIST_LEN] = {-1, -1, -1, -1, -1, -1};
static uint8_t g_jamHistPos = 0;
static uint8_t g_jamTargetedStreak = 0;
static unsigned long g_jamFirstSeenMs = 0;

static int jamRawToDbm(byte raw) {
  return (raw >= 128) ? ((int)raw - 256) / 2 - 74 : (int)raw / 2 - 74;
}

static void jamPrepCc1101Rx(ELECHOUSE_CC1101 &drv) {
  digitalWrite(PN532SS_PIN, HIGH);
  digitalWrite(CSN1_PIN, HIGH);
  digitalWrite(LORA_NSS, HIGH);
  drv.SpiStrobe(CC1101_SIDLE);
  drv.RegConfigSettings();
  drv.setCCMode(0);
  drv.setModulation(2);   // Wide OOK/ASK envelope energy detector
  drv.setRxBW(325.0f);    // 325 kHz RX filter bandwidth catches wide & slightly offset jammers
  drv.SpiWriteReg(CC1101_MCSM0, 0x18); // FS_AUTOCAL on IDLE->RX
}

static int jamReadCc1101BinDbm(ELECHOUSE_CC1101 &drv, float mhz) {
  drv.SpiStrobe(CC1101_SIDLE);
  drv.setMHZ(mhz);
  drv.SpiStrobe(CC1101_SRX);
  delayMicroseconds(1350);
  int dbm = jamRawToDbm(drv.SpiReadStatus(CC1101_RSSI));
  drv.SpiStrobe(CC1101_SIDLE);
  return dbm;
}

// Check PN532 hardware external 13.56 MHz RF field detector (GetGeneralStatus 0x04)
static bool jamCheckNfcExternalField() {
  if (!radioOk_nfc) return false;
  digitalWrite(CC1101_1_CS, HIGH);
  digitalWrite(CSN1_PIN, HIGH);
  // Turn off our own RF field first so any detected field is external
  uint8_t rfOff[] = { 0x32, 0x01, 0x00 };
  nfc.sendCommandCheckAck(rfOff, sizeof(rfOff), 18);
  uint8_t getStat[] = { 0x04 }; // PN532_COMMAND_GETGENERALSTATUS
  if (!nfc.sendCommandCheckAck(getStat, sizeof(getStat), 18)) {
    digitalWrite(PN532SS_PIN, HIGH);
    return false;
  }
  delayMicroseconds(800);
  uint8_t rx[12] = {0};
  SPI.beginTransaction(SPISettings(1000000, LSBFIRST, SPI_MODE0));
  digitalWrite(PN532SS_PIN, LOW);
  delayMicroseconds(50);
  SPI.transfer(0x03); // PN532_SPI_DATAREAD
  for (int i = 0; i < 11; i++) rx[i] = SPI.transfer(0x00);
  digitalWrite(PN532SS_PIN, HIGH);
  SPI.endTransaction();
  // Frame: [00 00 FF len lcs D5 05 err Field nbTg ...] -> rx[8] is External Field (0 or 1)
  return (rx[5] == 0xD5 && rx[6] == 0x05 && rx[8] == 0x01);
}

void jammerDetectResetBaseline() {
  g_jamCalibrated = false;
  for (int i = 0; i < JAM_HIST_LEN; i++) g_jamHotBinHist[i] = -1;
  g_jamTargetedStreak = 0;
  g_jamFirstSeenMs = 0;
}

String jammerDetectScanOnce(int threshDbm, bool recalibrate, bool verifyFullSecond) {
  if (threshDbm > -25 || threshDbm < -98) threshDbm = -62;
  if (recalibrate) jammerDetectResetBaseline();

  int subDbm[JAM_SUBGHZ_BINS];
  for (int i = 0; i < JAM_SUBGHZ_BINS; i++) subDbm[i] = -110;

  // ── 1–3. Sub-GHz Dual-CC1101 Sweep (315 / 433 / 868 / 915 MHz) ──────────
  bool useR1 = radioOk_cc1101_1;
  bool useR2 = radioOk_cc1101_2;
  if (useR1) jamPrepCc1101Rx(cc1101_driver_1);
  if (useR2) jamPrepCc1101Rx(cc1101_driver_2);

  if (useR1 && useR2) {
    // Split 16 bins across both radios in parallel!
    for (int i = 0; i < 8; i++) {
      int b1 = i;
      int b2 = i + 8;
      cc1101_driver_1.SpiStrobe(CC1101_SIDLE);
      cc1101_driver_2.SpiStrobe(CC1101_SIDLE);
      cc1101_driver_1.setMHZ(kJamSubGhzMhz[b1]);
      cc1101_driver_2.setMHZ(kJamSubGhzMhz[b2]);
      cc1101_driver_1.SpiStrobe(CC1101_SRX);
      cc1101_driver_2.SpiStrobe(CC1101_SRX);
      delayMicroseconds(1400);
      subDbm[b1] = jamRawToDbm(cc1101_driver_1.SpiReadStatus(CC1101_RSSI));
      subDbm[b2] = jamRawToDbm(cc1101_driver_2.SpiReadStatus(CC1101_RSSI));
      cc1101_driver_1.SpiStrobe(CC1101_SIDLE);
      cc1101_driver_2.SpiStrobe(CC1101_SIDLE);
    }
  } else if (useR1 || useR2) {
    ELECHOUSE_CC1101 &drv = useR1 ? cc1101_driver_1 : cc1101_driver_2;
    for (int i = 0; i < JAM_SUBGHZ_BINS; i++) {
      subDbm[i] = jamReadCc1101BinDbm(drv, kJamSubGhzMhz[i]);
    }
  }
  digitalWrite(CC1101_1_CS, HIGH);
  digitalWrite(CC1101_2_CS, HIGH);

  if (!g_jamCalibrated) {
    for (int i = 0; i < JAM_SUBGHZ_BINS; i++) {
      // Cap initial baseline at -78 dBm so calibrating DURING an active jammer still catches it!
      g_jamBaseSub[i] = (subDbm[i] > -78) ? -88 : (int8_t)subDbm[i];
    }
    g_jamCalibrated = true;
  }

  int hotSubCount = 0;
  int peakSubIdx = 0;
  int peakSubDbm = -120;
  int peak315 = -120, peak433 = -120, peak915 = -120;
  for (int i = 0; i < JAM_SUBGHZ_BINS; i++) {
    int d = subDbm[i];
    if (i <= 4 && d > peak315) peak315 = d;
    else if (i <= 10 && d > peak433) peak433 = d;
    else if (i >= 11 && d > peak915) peak915 = d;

    if (d > peakSubDbm) { peakSubDbm = d; peakSubIdx = i; }
    bool above = (d >= threshDbm) || (d >= (int)g_jamBaseSub[i] + 22 && d >= threshDbm - 8);
    if (above) hotSubCount++;
  }

  // Measure duty-cycle persistence on the hottest Sub-GHz channel (8 rapid dwells over ~10 ms)
  int subDutyPct = 0;
  if ((useR1 || useR2) && peakSubDbm >= threshDbm - 8) {
    ELECHOUSE_CC1101 &pDrv = useR1 ? cc1101_driver_1 : cc1101_driver_2;
    pDrv.SpiStrobe(CC1101_SIDLE);
    pDrv.setMHZ(kJamSubGhzMhz[peakSubIdx]);
    pDrv.SpiStrobe(CC1101_SRX);
    delayMicroseconds(1200);
    int hits = 0;
    int gate = (threshDbm - 4 < (int)g_jamBaseSub[peakSubIdx] + 18) ? threshDbm - 4 : ((int)g_jamBaseSub[peakSubIdx] + 18);
    for (int s = 0; s < 8; s++) {
      int r = jamRawToDbm(pDrv.SpiReadStatus(CC1101_RSSI));
      if (r >= gate) hits++;
      delayMicroseconds(900);
    }
    pDrv.SpiStrobe(CC1101_SIDLE);
    digitalWrite(CC1101_1_CS, HIGH);
    digitalWrite(CC1101_2_CS, HIGH);
    subDutyPct = (hits * 100) / 8;
  }

  // ── 4. LoRa 868 / 915 MHz CSS Ambient Noise Check (LLCC68 on HSPI) ───────
  int loraPeakDbm = -120;
  int loraHotBins = 0;
  float loraPeakMhz = 915.0f;
  if (radioOk_lora) {
    static const float kLoraCh[4] = { 868.1f, 903.9f, 915.0f, 923.3f };
    digitalWrite(CC1101_2_CS, HIGH);
    digitalWrite(L_TXEN, LOW);
    digitalWrite(L_RXEN, HIGH);
    for (int c = 0; c < 4; c++) {
      lora.setFrequency(kLoraCh[c]);
      lora.startReceive();
      delay(3);
      int r = (int)lora.getRSSI(false);
      if (r < -125 || r > 0) r = -110;
      if (r > loraPeakDbm) { loraPeakDbm = r; loraPeakMhz = kLoraCh[c]; }
      if (r >= threshDbm) loraHotBins++;
    }
    lora.standby();
    digitalWrite(L_RXEN, LOW);
    digitalWrite(LORA_NSS, HIGH);
  }

  // ── 5. nRF24 2.4 GHz Raw 126-Channel Carrier Sweep (2400–2525 MHz) ───────
  int nrfHotCh = 0;
  int nrfPeakCh = -1;
  int nrfPeakHits = 0;
  if (radioOk_nrf24) {
    digitalWrite(CC1101_1_CS, HIGH);
    digitalWrite(PN532SS_PIN, HIGH);
    radio1.startListening();
    for (uint8_t ch = 0; ch < 126; ch += 2) {
      int h = 0;
      for (int k = 0; k < 3; k++) {
        radio1.setChannel(ch);
        delayMicroseconds(130);
        if (radio1.testRPD()) h++;
      }
      if (h >= 2) nrfHotCh++;
      if (h > nrfPeakHits) { nrfPeakHits = h; nrfPeakCh = ch; }
    }
    radio1.stopListening();
    digitalWrite(CSN1_PIN, HIGH);
  }

  // ── 6. Wi-Fi 2.4 GHz Deauth / Congestion Snapshot ────────────────────────
  uint32_t deauthDelta = g_wifiDeauthCount;
  g_wifiDeauthCount = 0;
  uint32_t mgmtDelta = g_wifiMgmtBurst;
  g_wifiMgmtBurst = 0;
  // Also check current AP/STA RSSI & cached Wi-Fi scan density without blocking BLE
  int wifiStrongAps = 0;
  int wifiPeakDbm = -95;
  int nScan = WiFi.scanComplete();
  for (int i = 0; i < nScan; i++) {
    int wr = WiFi.RSSI(i);
    if (wr > wifiPeakDbm) wifiPeakDbm = wr;
    if (wr >= -32) wifiStrongAps++;
  }
  bool wifiJammed = (deauthDelta >= 4) || (mgmtDelta >= 140);

  // ── 7. BLE 2.4 GHz Adv Spam / Saturation Check ───────────────────────────
  int bleSpamScore = 0;
  int bleHotCount = 0;
  for (size_t i = 0; i < blescanner_devices.size(); i++) {
    if (blescanner_devices[i].rssi >= -30) bleHotCount++;
    const String &m = blescanner_devices[i].manufacturer;
    // Detect classic BLE proximity spam bursts (Apple Continuity 4C00, FastPair, SwiftPair 0600)
    if (m.startsWith("4C0007") || m.startsWith("4C000F") || m.startsWith("060003")) bleSpamScore++;
  }
  bool bleJammed = (bleSpamScore >= 6) || (blescanner_devices.size() >= 38 && bleHotCount >= 8);

  // ── 8. IR 38 kHz Optical Saturation & NFC 13.56 MHz External Field ───────
  static bool g_irEverHigh = false;
  int irLowHits = 0;
  for (int i = 0; i < 32; i++) {
    int v = digitalRead(irrecivepin);
    if (v == HIGH) g_irEverHigh = true;
    else irLowHits++;
    delayMicroseconds(110);
  }
  int irDutyPct = g_irEverHigh ? ((irLowHits * 100) / 32) : 0;
  bool irJammed = g_irEverHigh && (irDutyPct >= 75); // Active-LOW IR receiver pinned low by continuous 38kHz carrier
  bool nfcExtField = jamCheckNfcExternalField();

  // ── Rolling Sweep History & Threat Classification ────────────────────────
  int curHotBin = (hotSubCount > 0 && subDutyPct >= 50) ? peakSubIdx : -1;
  g_jamHotBinHist[g_jamHistPos % JAM_HIST_LEN] = (int8_t)curHotBin;
  g_jamHistPos++;

  // Count distinct hot Sub-GHz bins seen across the rolling 6-pass window
  int distinctHistBins = 0;
  float minSweepMhz = 9999.0f, maxSweepMhz = 0.0f;
  for (int i = 0; i < JAM_HIST_LEN; i++) {
    int b = g_jamHotBinHist[i];
    if (b < 0) continue;
    bool seenBefore = false;
    for (int j = 0; j < i; j++) {
      if (g_jamHotBinHist[j] == b) { seenBefore = true; break; }
    }
    if (!seenBefore) {
      distinctHistBins++;
      if (kJamSubGhzMhz[b] < minSweepMhz) minSweepMhz = kJamSubGhzMhz[b];
      if (kJamSubGhzMhz[b] > maxSweepMhz) maxSweepMhz = kJamSubGhzMhz[b];
    }
  }

  int jammedDomains = 0;
  if (hotSubCount > 0 && subDutyPct >= 50) jammedDomains++;
  if (loraHotBins > 0) jammedDomains++;
  if (nrfHotCh >= 3) jammedDomains++;
  if (wifiJammed) jammedDomains++;
  if (bleJammed) jammedDomains++;
  if (irJammed) jammedDomains++;
  if (nfcExtField) jammedDomains++;

  const char *mode = "clear";
  String detail = "All monitored RF & optical bands nominal";
  float targetMhz = 0.0f;

  bool isSweep = (hotSubCount >= 3 && subDutyPct >= 50) ||
                 (distinctHistBins >= 3) ||
                 (loraHotBins >= 3) ||
                 (nrfHotCh >= 8) ||
                 (jammedDomains >= 2);

  bool isTargeted = !isSweep && (
                    (hotSubCount >= 1 && subDutyPct >= 62) ||
                    (loraHotBins >= 1) ||
                    (nrfHotCh >= 2) ||
                    wifiJammed || bleJammed || irJammed || nfcExtField);

  // Require signal persistence > 1.0s before reporting any positive jammer alert
  bool rawDetected = isSweep || isTargeted;
  if (!rawDetected) {
    g_jamFirstSeenMs = 0;
  } else {
    if (g_jamFirstSeenMs == 0) g_jamFirstSeenMs = millis();
    if (verifyFullSecond && (millis() - g_jamFirstSeenMs) <= 1050) {
      // Hold/re-sample over > 1.05s for single-shot 1x Check
      bool persisted = true;
      for (int chk = 0; chk < 5; chk++) {
        delay(220);
        if (hotSubCount >= 1 && (useR1 || useR2)) {
          ELECHOUSE_CC1101 &pDrv = useR1 ? cc1101_driver_1 : cc1101_driver_2;
          jamPrepCc1101Rx(pDrv);
          int r = jamReadCc1101BinDbm(pDrv, kJamSubGhzMhz[peakSubIdx]);
          digitalWrite(CC1101_1_CS, HIGH);
          digitalWrite(CC1101_2_CS, HIGH);
          if (r < threshDbm - 4) { persisted = false; break; }
        } else if (loraHotBins >= 1 && radioOk_lora) {
          digitalWrite(CC1101_2_CS, HIGH);
          digitalWrite(L_TXEN, LOW);
          digitalWrite(L_RXEN, HIGH);
          lora.setFrequency(loraPeakMhz);
          lora.startReceive();
          delay(3);
          int r = (int)lora.getRSSI(false);
          lora.standby();
          digitalWrite(L_RXEN, LOW);
          digitalWrite(LORA_NSS, HIGH);
          if (r < threshDbm - 4) { persisted = false; break; }
        } else if (irJammed) {
          if (digitalRead(irrecivepin) != LOW) { persisted = false; break; }
        } else if (nfcExtField) {
          if (!jamCheckNfcExternalField()) { persisted = false; break; }
        }
      }
      if (!persisted) {
        isSweep = false;
        isTargeted = false;
        g_jamFirstSeenMs = 0;
        detail = "Transient signal (<1.0s) — cleared";
      }
    } else if ((millis() - g_jamFirstSeenMs) <= 1000) {
      // Continuous guard: wait for signal to remain active past 1.0s
      isSweep = false;
      isTargeted = false;
      detail = "Candidate signal (<1.0s) — verifying persistence...";
    }
  }

  if (isSweep) {
    mode = "sweep";
    g_jamTargetedStreak = 0;
    if (nrfHotCh >= 8) {
      detail = String("2.4 GHz Barrage/Sweep (") + String(nrfHotCh * 2) + " ch hot)";
      targetMhz = 2400.0f + (nrfPeakCh >= 0 ? nrfPeakCh : 40);
    } else if (distinctHistBins >= 3) {
      detail = String("Frequency-Sweep ") + String(minSweepMhz, 1) + "–" + String(maxSweepMhz, 1) + " MHz (" + String(distinctHistBins) + " hops)";
      targetMhz = kJamSubGhzMhz[peakSubIdx];
    } else if (jammedDomains >= 2) {
      detail = String("Multi-Band Jamming (") + String(jammedDomains) + " radio domains active)";
      targetMhz = kJamSubGhzMhz[peakSubIdx];
    } else {
      detail = String("Broadband Sub-GHz (") + String(hotSubCount) + " bins >= " + String(threshDbm) + " dBm)";
      targetMhz = kJamSubGhzMhz[peakSubIdx];
    }
    setColor(255, 0, 180); // Magenta alert flash
  } else if (isTargeted) {
    g_jamTargetedStreak++;
    mode = "targeted";
    if (hotSubCount >= 1 && subDutyPct >= 62) {
      targetMhz = kJamSubGhzMhz[peakSubIdx];
      detail = String("Targeted Carrier @ ") + String(targetMhz, 2) + " MHz (" + String(peakSubDbm) + " dBm, " + String(subDutyPct) + "% duty)";
    } else if (loraHotBins >= 1) {
      targetMhz = loraPeakMhz;
      detail = String("Targeted LoRa Noise @ ") + String(loraPeakMhz, 1) + " MHz (" + String(loraPeakDbm) + " dBm)";
    } else if (nrfHotCh >= 2) {
      targetMhz = 2400.0f + nrfPeakCh;
      detail = String("Targeted 2.4 GHz Carrier @ ") + String((int)targetMhz) + " MHz";
    } else if (wifiJammed) {
      targetMhz = 2437.0f;
      detail = String("Wi-Fi 802.11 Deauth/Mgmt Flood (") + String(deauthDelta) + " deauth frames)";
    } else if (bleJammed) {
      targetMhz = 2426.0f;
      detail = String("BLE 2.4 GHz Adv Spam/Flood (score ") + String(bleSpamScore) + ")";
    } else if (irJammed) {
      targetMhz = 0.038f;
      detail = String("IR 38 kHz Optical Jammer (") + String(irDutyPct) + "% carrier saturation)";
    } else if (nfcExtField) {
      targetMhz = 13.56f;
      detail = "External 13.56 MHz HF Carrier Field Active";
    }
    setColor(255, 40, 0); // Red-orange alert flash
  } else {
    g_jamTargetedStreak = 0;
    if (hotSubCount >= 1 && subDutyPct > 0 && subDutyPct < 62) {
      detail = String("Brief packet burst @ ") + String(kJamSubGhzMhz[peakSubIdx], 2) + " MHz (" + String(subDutyPct) + "% duty — not a jammer)";
    }
  }

  JsonDocument doc;
  JsonObject j = doc["jammer_detect"].to<JsonObject>();
  j["mode"]       = mode; // "clear" | "targeted" | "sweep"
  j["detail"]     = detail;
  j["target_mhz"] = serialized(String(targetMhz, 2));
  j["thresh"]     = threshDbm;
  j["sub_duty"]   = subDutyPct;
  j["hot_bins"]   = hotSubCount;
  j["sweep_hops"] = distinctHistBins;

  JsonObject bands = j["bands"].to<JsonObject>();
  bands["sub315"] = peak315;
  bands["sub433"] = peak433;
  bands["sub915"] = peak915;
  bands["lora"]   = radioOk_lora ? loraPeakDbm : -127;
  bands["wifi_deauth"] = (int)deauthDelta;
  bands["wifi_peak"]   = wifiPeakDbm;
  bands["ble_spam"]    = bleSpamScore;
  bands["nrf_hot"]     = radioOk_nrf24 ? (nrfHotCh * 2) : -1;
  bands["ir_duty"]     = irDutyPct;
  bands["nfc_ext"]     = nfcExtField ? 1 : 0;

  JsonArray binsArr = j["bins"].to<JsonArray>();
  for (int i = 0; i < JAM_SUBGHZ_BINS; i++) {
    binsArr.add(subDbm[i]);
  }

  String out;
  serializeJson(doc, out);
  return out;
}
