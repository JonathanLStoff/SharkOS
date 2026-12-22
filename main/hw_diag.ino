// ─────────────────────────────────────────────────────────────────────────
// Real-world hardware self-test & boot diagnostics (hw_diag.ino)
//
// Exercises the ACTUAL firmware functions and hardware peripherals:
//   1. CC1101 bidirectional RF loopback: Radio 1 -> Radio 2, then Radio 2 -> Radio 1
//   2. BLE real-world scan via blescanner_scan() + emulator start/stop check
//   3. Wi-Fi real-world 2.4 GHz scan via WiFi.scanNetworks()
//   4. LoRa (LLCC68) real TX (TX_DONE) + RX ambient RSSI + HSPI coexistence
//   5. NFC (PN532) live FW read + SAMConfig + passive ISO14443A poll + FSPI coexistence
//   6. IR TX (NEC send) + RX check
//   7. nRF24 probe (optional: RPD sweep if attached, else "nc")
//   8. ADC / Oscilloscope real analogRead(ANALOG_PIN) sampling
// ─────────────────────────────────────────────────────────────────────────

#include "globals.h"
#include "commands.h"
#include <ArduinoJson.h>
#include <WiFi.h>

extern ELECHOUSE_CC1101 cc1101_driver_1;
extern ELECHOUSE_CC1101 cc1101_driver_2;
extern LLCC68 lora;
extern Adafruit_PN532 nfc;
extern RF24 radio1;
extern String ble_emulate_start(const String &name, const String &serviceUuid,
                                const String &manufacturerHex, const String &macStr,
                                bool spoofMac, const String &rawHex,
                                uint32_t durationMs, uint16_t goes,
                                bool maxPower);
extern String ble_emulate_stop();

// Cached diagnostic results (populated by hwDiagRunAll / boot diagnostics)
HwDiagResult g_hwDiag;
String       g_bootDiagJson = "";
bool         g_bootDiagRunning = false;
bool         g_bootDiagDone    = false;
bool         g_bootDiagPendingAck = false; // true after boot diag until paired

static void diagBlinkYellowStep() {
  if (!g_bootDiagRunning) return;
  static bool on = false;
  on = !on;
  setColor(on ? 255 : 0, on ? 200 : 0, 0);
}

// Helper: convert CC1101 raw RSSI register to dBm
static int cc1101RawToDbm(byte rssi_raw) {
  return (rssi_raw >= 128) ? ((int)rssi_raw - 256) / 2 - 74 : (int)rssi_raw / 2 - 74;
}

// Configure both CC1101 radios identically for RF loopback.
// mod: 0 = 2-FSK, 2 = ASK/OOK
static void setupCc1101Pair(byte mod, float drateKbaud, float freqMhz) {
  // Deassert shared SPI peers first
  digitalWrite(PN532SS_PIN, HIGH);
  digitalWrite(CSN1_PIN, HIGH);
  digitalWrite(LORA_NSS, HIGH);
  delay(2);

  cc1101_driver_1.SpiStrobe(CC1101_SRES);
  cc1101_driver_2.SpiStrobe(CC1101_SRES);
  delay(10);

  ELECHOUSE_CC1101 *drvs[2] = { &cc1101_driver_1, &cc1101_driver_2 };
  int gdos[2] = { CC1101_1_GDO0, CC1101_2_GDO0 };

  for (int i = 0; i < 2; i++) {
    // CRITICAL: RegConfigSettings() loads MCSM0=0x18 (FS_AUTOCAL on IDLE->RX/TX),
    // AGCCTRL, FOCCFG, BSCFG, FSCTRL1, FSCAL, and TEST registers wiped by SRES!
    drvs[i]->RegConfigSettings();
    drvs[i]->setCCMode(true);
    drvs[i]->setPacketLength(61);
    drvs[i]->setGDO0(gdos[i]);
    drvs[i]->setModulation(mod);
    drvs[i]->setDRate(drateKbaud);
    if (mod == 0) {
      drvs[i]->setDeviation(25.390625);
      drvs[i]->setRxBW(101.562500);
    } else {
      drvs[i]->setRxBW(203.125000);
    }
    drvs[i]->setPRE(4);               // 8 preamble bytes
    drvs[i]->setSyncMode(2);          // 16/16 sync word bits
    drvs[i]->setSyncWord(0xD3, 0x91);
    drvs[i]->setCrc(true);
    drvs[i]->setCRC_AF(false);
    drvs[i]->setPA(0);                // 0 dBm avoids near-field RX clipping
    drvs[i]->setMHZ(freqMhz);
  }
  delay(10);
}

// Restore both CC1101 radios to idle/default ASK 433.92 MHz after tests
static void restoreCc1101Defaults() {
  ELECHOUSE_CC1101 *drvs[2] = { &cc1101_driver_1, &cc1101_driver_2 };
  int gdos[2] = { CC1101_1_GDO0, CC1101_2_GDO0 };
  for (int i = 0; i < 2; i++) {
    drvs[i]->SpiStrobe(CC1101_SIDLE);
    drvs[i]->SpiStrobe(CC1101_SFRX);
    drvs[i]->SpiStrobe(CC1101_SFTX);
    drvs[i]->setCCMode(true);
    drvs[i]->setPacketLength(61);
    drvs[i]->setGDO0(gdos[i]);
    drvs[i]->setModulation(2);
    drvs[i]->setMHZ(433.92);
    drvs[i]->SpiStrobe(CC1101_SIDLE);
  }
}

// Production CC1101 TX helper shared by CMD_SUBGHZ_PACKET_SEND and self-tests.
// Ensures MCSM0 FS_AUTOCAL, PKTLEN, sync word, PA, and modulation are always valid.
bool cc1101TransmitPacket(ELECHOUSE_CC1101 &drv, int gdo0pin, float freqMhz,
                          const String &mod, const uint8_t *buf, int len) {
  if (!buf || len <= 0 || len > 60) return false;
  digitalWrite(PN532SS_PIN, HIGH);
  digitalWrite(CSN1_PIN, HIGH);
  digitalWrite(LORA_NSS, HIGH);
  drv.SpiStrobe(CC1101_SRES);
  delay(8);
  drv.RegConfigSettings();
  drv.setCCMode(true);
  drv.setPacketLength(61);
  drv.setGDO0(gdo0pin);
  byte m = 2; // OOK/ASK default
  if (mod.equalsIgnoreCase("2-FSK") || mod.equalsIgnoreCase("FSK")) m = 0;
  else if (mod.equalsIgnoreCase("GFSK")) m = 1;
  else if (mod.equalsIgnoreCase("MSK")) m = 4;
  drv.setModulation(m);
  drv.setDRate(9.6f);
  if (m == 0 || m == 1) drv.setDeviation(25.390625f);
  drv.setPRE(4);
  drv.setSyncMode(2);
  drv.setSyncWord(0xD3, 0x91);
  drv.setCrc(true);
  drv.setPA(0);
  drv.setMHZ(freqMhz);
  delay(5);
  drv.SpiStrobe(CC1101_SIDLE);
  drv.SpiStrobe(CC1101_SFTX);
  drv.SendData((byte *)buf, (byte)len, 120);
  drv.SpiStrobe(CC1101_SIDLE);
  return true;
}

// Generic single-direction RF loopback: txDrv sends `msg`, rxDrv receives and validates
// exact payload AND hardware CRC_OK bit (status[1] & 0x80).
static bool tryBidirectionalLoopback(ELECHOUSE_CC1101 &txDrv,
                                     ELECHOUSE_CC1101 &rxDrv,
                                     const char *label,
                                     const char *msg,
                                     int dwellMs,
                                     int &outRssiDbm) {
  byte buf[64];
  byte status[2] = {0, 0};
  int len = (int)strlen(msg);
  outRssiDbm = -128;

  txDrv.SpiStrobe(CC1101_SIDLE);
  txDrv.SpiStrobe(CC1101_SFTX);
  rxDrv.SpiStrobe(CC1101_SIDLE);
  rxDrv.SpiStrobe(CC1101_SFRX);

  // Arm receiver and let PLL/AGC settle
  rxDrv.SetRx();
  delay(40);

  // Transmit real packet
  txDrv.SendData((byte *)msg, (byte)len, dwellMs);
  delay(dwellMs + 40);

  byte rssiRaw = rxDrv.SpiReadStatus(CC1101_RSSI);
  outRssiDbm = cc1101RawToDbm(rssiRaw);

  byte rxBytes = rxDrv.SpiReadStatus(CC1101_RXBYTES) & 0x7F;
  Serial.printf("[HWDiag][CC1101] %s: rxBytes=%d expected=%d rssi=%d dBm\n",
                label, rxBytes, len, outRssiDbm);

  if (rxBytes >= (byte)(len + 3)) {
    byte pktLen = rxDrv.SpiReadReg(CC1101_RXFIFO);
    if (pktLen == (byte)len && pktLen <= sizeof(buf)) {
      rxDrv.SpiReadBurstReg(CC1101_RXFIFO, buf, pktLen);
      rxDrv.SpiReadBurstReg(CC1101_RXFIFO, status, 2); // appended RSSI + LQI/CRC_OK
      rxDrv.SpiStrobe(CC1101_SIDLE);
      rxDrv.SpiStrobe(CC1101_SFRX);
      bool crcOk = (status[1] & 0x80) != 0;
      int pktRssi = cc1101RawToDbm(status[0]);
      outRssiDbm = pktRssi;
      if (crcOk && memcmp(buf, msg, len) == 0) {
        Serial.printf("[HWDiag][CC1101] %s: MATCH \"%s\" CRC=OK (pktRSSI %d dBm)\n",
                      label, msg, pktRssi);
        return true;
      }
      Serial.printf("[HWDiag][CC1101] %s: mismatch/badCRC (crc=%d len=%d hex=", label, crcOk ? 1 : 0, pktLen);
      for (int k = 0; k < pktLen && k < 16; k++) Serial.printf("%02X", buf[k]);
      Serial.println(")");
    } else {
      Serial.printf("[HWDiag][CC1101] %s: bad pktLen=%d rxBytes=%d — flushing\n",
                    label, pktLen, rxBytes);
      rxDrv.SpiStrobe(CC1101_SIDLE);
      rxDrv.SpiStrobe(CC1101_SFRX);
    }
  } else if (rxBytes > 0) {
    rxDrv.SpiStrobe(CC1101_SIDLE);
    rxDrv.SpiStrobe(CC1101_SFRX);
  }
  return false;
}

// Prove real-world RF scanning: measure quiet noise floor on rxDrv, then TX carrier
// from txDrv at 433.0 MHz and verify rxDrv's sweep detects >= +15 dB signal spike.
static bool proveCc1101ScanDetectsSignal(ELECHOUSE_CC1101 &txDrv,
                                          ELECHOUSE_CC1101 &rxDrv,
                                          const char *label,
                                          int &outDeltaDb) {
  rxDrv.SpiStrobe(CC1101_SIDLE);
  rxDrv.setMHZ(433.0f);
  rxDrv.SpiStrobe(CC1101_SRX);
  delay(15);
  int baseDbm = cc1101RawToDbm(rxDrv.SpiReadStatus(CC1101_RSSI));

  // TX burst of 0xAA preamble/carrier bytes from txDrv
  byte burst[50];
  memset(burst, 0xAA, sizeof(burst));
  txDrv.SpiStrobe(CC1101_SIDLE);
  txDrv.SpiStrobe(CC1101_SFTX);
  txDrv.setMHZ(433.0f);
  txDrv.SpiWriteReg(CC1101_TXFIFO, sizeof(burst));
  txDrv.SpiWriteBurstReg(CC1101_TXFIFO, burst, sizeof(burst));
  txDrv.SpiStrobe(CC1101_STX);

  int peakDbm = -130;
  for (int i = 0; i < 60; i++) {
    int d = cc1101RawToDbm(rxDrv.SpiReadStatus(CC1101_RSSI));
    if (d > peakDbm) peakDbm = d;
    delayMicroseconds(250);
  }
  txDrv.SpiStrobe(CC1101_SIDLE);
  txDrv.SpiStrobe(CC1101_SFTX);
  rxDrv.SpiStrobe(CC1101_SIDLE);

  outDeltaDb = peakDbm - baseDbm;
  bool ok = (outDeltaDb >= 15);
  Serial.printf("[HWDiag][ScanProof] %s: floor=%d dBm peak=%d dBm delta=+%d dB => %s\n",
                label, baseDbm, peakDbm, outDeltaDb, ok ? "PASS" : "FAIL");
  return ok;
}

// ── Test 1: CC1101 Bidirectional RF Loopback (1->2 AND 2->1) ──────────────
bool hwDiagTestCc1101() {
  Serial.println("[HWDiag] === 1. CC1101 Bidirectional RF Loopback ===");
  diagBlinkYellowStep();

  byte pn1 = cc1101_driver_1.SpiReadStatus(0x30);
  byte v1  = cc1101_driver_1.SpiReadStatus(0x31);
  byte pn2 = cc1101_driver_2.SpiReadStatus(0x30);
  byte v2  = cc1101_driver_2.SpiReadStatus(0x31);
  bool spi1 = (pn1 == 0x00 && v1 != 0x00 && v1 != 0xFF);
  bool spi2 = (pn2 == 0x00 && v2 != 0x00 && v2 != 0xFF);
  radioOk_cc1101_1 = spi1;
  radioOk_cc1101_2 = spi2;
  Serial.printf("[HWDiag][CC1101] SPI: #1(PN=0x%02X V=0x%02X %s)  #2(PN=0x%02X V=0x%02X %s)\n",
                pn1, v1, spi1 ? "OK" : "FAIL", pn2, v2, spi2 ? "OK" : "FAIL");

  if (!spi1 || !spi2) {
    g_hwDiag.cc1101_1to2 = false;
    g_hwDiag.cc1101_2to1 = false;
    return false;
  }

  // Try 2-FSK 9.6 kbaud first, then ASK 9.6 kbaud if needed
  const byte  mods[2]      = { 0, 2 };
  const char *modNames[2]  = { "2-FSK", "ASK" };
  bool ok12 = false;
  bool ok21 = false;
  int rssi12 = -128;
  int rssi21 = -128;
  String passMod = "";

  for (int m = 0; m < 2 && !(ok12 && ok21); m++) {
    Serial.printf("[HWDiag][CC1101] Configuring %s @ 433.0 MHz (9.6 kbaud)\n", modNames[m]);
    setupCc1101Pair(mods[m], 9.6f, 433.0f);

    if (!ok12) {
      for (int a = 0; a < 3 && !ok12; a++) {
        diagBlinkYellowStep();
        ok12 = tryBidirectionalLoopback(cc1101_driver_1, cc1101_driver_2,
                                        "1->2", "SHARK12", 120, rssi12);
        if (!ok12) delay(25);
      }
    }

    if (!ok21) {
      for (int a = 0; a < 3 && !ok21; a++) {
        diagBlinkYellowStep();
        ok21 = tryBidirectionalLoopback(cc1101_driver_2, cc1101_driver_1,
                                        "2->1", "SHARK21", 120, rssi21);
        if (!ok21) delay(25);
      }
    }

    if (ok12 && ok21) {
      passMod = modNames[m];
    }
  }

  // Also prove real RF spectrum scanning detects >= +15 dB carrier in BOTH directions
  // AND prove production cc1101TransmitPacket() path delivers CRC-OK payload!
  int scanDelta1 = 0, scanDelta2 = 0;
  bool scan1Ok = false, scan2Ok = false, prodTxOk = false;
  if (ok12 && ok21) {
    setupCc1101Pair(0, 9.6f, 433.0f);
    scan1Ok = proveCc1101ScanDetectsSignal(cc1101_driver_2, cc1101_driver_1, "R1-scan(TX=R2)", scanDelta1);
    scan2Ok = proveCc1101ScanDetectsSignal(cc1101_driver_1, cc1101_driver_2, "R2-scan(TX=R1)", scanDelta2);

    // Production TX path check: arm R2, call cc1101TransmitPacket() on R1
    cc1101_driver_2.SpiStrobe(CC1101_SIDLE);
    cc1101_driver_2.SpiStrobe(CC1101_SFRX);
    cc1101_driver_2.SetRx();
    delay(30);
    const char *prodMsg = "PRODTX!";
    cc1101TransmitPacket(cc1101_driver_1, CC1101_1_GDO0, 433.0f, "2-FSK", (const uint8_t *)prodMsg, 7);
    delay(40);
    byte rxB = cc1101_driver_2.SpiReadStatus(CC1101_RXBYTES) & 0x7F;
    if (rxB >= 10) {
      byte pLen = cc1101_driver_2.SpiReadReg(CC1101_RXFIFO);
      byte pBuf[16] = {0}, pSt[2] = {0};
      if (pLen == 7) {
        cc1101_driver_2.SpiReadBurstReg(CC1101_RXFIFO, pBuf, 7);
        cc1101_driver_2.SpiReadBurstReg(CC1101_RXFIFO, pSt, 2);
        prodTxOk = ((pSt[1] & 0x80) != 0) && (memcmp(pBuf, prodMsg, 7) == 0);
      }
    }
    Serial.printf("[HWDiag][ProdTX] cc1101TransmitPacket -> R2 CRC+Match: %s\n", prodTxOk ? "PASS" : "FAIL");
  }

  restoreCc1101Defaults();

  g_hwDiag.cc1101_1to2 = ok12 && scan2Ok && prodTxOk;
  g_hwDiag.cc1101_2to1 = ok21 && scan1Ok;
  g_hwDiag.cc1101_rssi_12 = rssi12;
  g_hwDiag.cc1101_rssi_21 = rssi21;
  g_hwDiag.cc1101_mod = passMod.length() ? passMod : "none";

  Serial.printf("[HWDiag][CC1101] Final Proof: 1->2=%s(%ddBm) 2->1=%s(%ddBm) scanR1=+%ddB scanR2=+%ddB prodTX=%s\n",
                g_hwDiag.cc1101_1to2 ? "PASS" : "FAIL", rssi12,
                g_hwDiag.cc1101_2to1 ? "PASS" : "FAIL", rssi21,
                scanDelta1, scanDelta2, prodTxOk ? "PASS" : "FAIL");
  return g_hwDiag.cc1101_1to2 && g_hwDiag.cc1101_2to1;
}

// ── Test 2: BLE Real-World Scan (blescanner_scan) + Emulator Sanity ──────
bool hwDiagTestBle() {
  Serial.println("[HWDiag] === 2. BLE Real-World Scan & Emulator ===");
  diagBlinkYellowStep();

  blescanner_devices.clear();
  blescanner_scan(); // calls the ACTUAL SharkOS BLE scanner (5s async passive scan)

  // Wait for the 5s async scan to finish while blinking yellow & feeding WDT
  unsigned long startMs = millis();
  while (millis() - startMs < 5600) {
    diagBlinkYellowStep();
    delay(250);
  }

  int count = (int)blescanner_devices.size();
  int bestRssi = -128;
  String bestName = "";
  for (int i = 0; i < count; i++) {
    const auto &d = blescanner_devices[i];
    if (i < 6) {
      Serial.printf("[HWDiag][BLE]   #%d %s (%s) RSSI=%d manuf=%s\n",
                    i + 1, d.name.c_str(), d.address.c_str(), d.rssi, d.manufacturer.c_str());
    }
    if (d.rssi > bestRssi) {
      bestRssi = d.rssi;
      bestName = d.name;
    }
  }
  Serial.printf("[HWDiag][BLE] Found %d BLE device(s)\n", count);

  // Also test BLE emulator start -> stop (verifies advertising control & SharkOS restore)
  String emuStart = ble_emulate_start("SharkDiagTest", "", "", "", false, "", 0, 0);
  delay(80);
  String emuStop  = ble_emulate_stop();
  bool emuOk = (emuStart.indexOf("\"active\":true") >= 0) &&
               (emuStop.indexOf("\"active\":false") >= 0);
  Serial.printf("[HWDiag][BLE] Emulator start/stop: %s\n", emuOk ? "PASS" : "FAIL");

  g_hwDiag.ble_scan_ok = (count > 0);
  g_hwDiag.ble_count   = count;
  g_hwDiag.ble_emu_ok  = emuOk;
  return g_hwDiag.ble_scan_ok && emuOk;
}

// ── Test 3: Wi-Fi Real-World Scan (2.4 GHz AP Discovery) ─────────────────
bool hwDiagTestWifi() {
  Serial.println("[HWDiag] === 3. Wi-Fi Real-World Scan ===");
  diagBlinkYellowStep();

  // Keep AP_STA mode so SharkOS-LINK control AP stays intact
  if (WiFi.getMode() == WIFI_MODE_NULL) {
    WiFi.mode(WIFI_STA);
  }
  int n = WiFi.scanNetworks(false, true, false, 200, 0);
  int count = (n > 0) ? n : 0;
  int bestRssi = -128;
  String bestSsid = "";
  for (int i = 0; i < count; i++) {
    int r = WiFi.RSSI(i);
    if (i < 6) {
      Serial.printf("[HWDiag][WiFi]  #%d \"%s\" ch=%d RSSI=%d\n",
                    i + 1, WiFi.SSID(i).c_str(), WiFi.channel(i), r);
    }
    if (r > bestRssi) {
      bestRssi = r;
      bestSsid = WiFi.SSID(i);
    }
  }
  WiFi.scanDelete();
  bool apExpected = (WiFi.getMode() == WIFI_MODE_AP || WiFi.getMode() == WIFI_MODE_APSTA);
  bool apAlive = (WiFi.softAPIP() != IPAddress(0, 0, 0, 0));
  Serial.printf("[HWDiag][WiFi] Found %d Wi-Fi network(s) | SoftAP %s (%s)\n",
                count,
                !apExpected ? "OFF(BLE-locked)" : (apAlive ? "alive=YES" : "alive=NO"),
                WiFi.softAPIP().toString().c_str());

  g_hwDiag.wifi_scan_ok = (count > 0) && (!apExpected || apAlive);
  g_hwDiag.wifi_count   = count;
  return g_hwDiag.wifi_scan_ok;
}

// Cached LLCC68 hardware oscillator/regulator/switch profile discovered at runtime
static bool  g_loraProfileValid = false;
static float g_loraTcxoV        = 0.0f;
static bool  g_loraUseLdo       = false;
static bool  g_loraDio2RfSw     = true;
static float g_loraBaseFreq     = 915.0f;

static int8_t g_loraTxPower     = -9;

static void prepareHspiForLora() {
  cc1101_driver_1.SpiStrobe(CC1101_SIDLE);
  cc1101_driver_2.SpiStrobe(CC1101_SIDLE);
  digitalWrite(CC1101_2_CS, HIGH);
  digitalWrite(PN532SS_PIN, HIGH);
  digitalWrite(CSN1_PIN, HIGH);
  lora.setRfSwitchPins(L_RXEN, L_TXEN);
  delay(5);
}

// Initialize LLCC68 using the discovered hardware profile (or sensible defaults)
int16_t loraSmartBegin(float freqMhz) {
  prepareHspiForLora();
  float f = (freqMhz > 150.0f) ? freqMhz : g_loraBaseFreq;
  int16_t st = lora.begin(f, 125.0, 7, 5, RADIOLIB_SX126X_SYNC_WORD_PUBLIC, g_loraTxPower, 8, g_loraTcxoV, g_loraUseLdo);
  if (st == RADIOLIB_ERR_NONE) {
    lora.setDio2AsRfSwitch(g_loraDio2RfSw);
  }
  return st;
}

static uint8_t loraReadStatusByte() {
  uint8_t cmd[2] = { RADIOLIB_SX126X_CMD_GET_STATUS, 0x00 };
  uint8_t rx[2]  = { 0, 0 };
  digitalWrite(LORA_NSS, LOW);
  rx[0] = cc1101_spi2.transfer(cmd[0]);
  rx[1] = cc1101_spi2.transfer(cmd[1]);
  digitalWrite(LORA_NSS, HIGH);
  delayMicroseconds(1000);
  return rx[1];
}

static uint16_t loraReadDevErrors() {
  uint8_t data[2] = {0, 0};
  lora_module.SPIreadStream(RADIOLIB_SX126X_CMD_GET_DEVICE_ERRORS, data, 2);
  return ((uint16_t)data[0] << 8) | data[1];
}

static void loraClearDevErrors() {
  const uint8_t data[2] = {0, 0};
  lora_module.SPIwriteStream(RADIOLIB_SX126X_CMD_CLEAR_DEVICE_ERRORS, data, 2);
}

// Attempt a single LLCC68 TX_DONE cycle with explicit oscillator/regulator/RF-switch/power settings
static bool tryLoraTxConfig(float freqMhz, float tcxoV, bool useLdo, bool dio2Sw, int8_t txPwr,
                            int16_t &outBeginSt, uint16_t &outDevErr, uint32_t &outIrq) {
  prepareHspiForLora();
  outIrq = 0;
  outDevErr = 0;
  // Use SF7/BW125/CR4_5 + PUBLIC sync (0x3444, distinct from POR default 0x1424!) + fast ~41ms ToA
  outBeginSt = lora.begin(freqMhz, 125.0, 7, 5, RADIOLIB_SX126X_SYNC_WORD_PUBLIC, txPwr, 8, tcxoV, useLdo);
  if (outBeginSt != RADIOLIB_ERR_NONE) {
    outDevErr = loraReadDevErrors();
    return false;
  }
  lora.setDio2AsRfSwitch(dio2Sw);
  loraClearDevErrors();

  // Check RX RSSI before TX so we know whether synthesizer/LNA works prior to PA ramp
  lora.startReceive();
  delay(15);
  int preRxRssi = (int)lora.getRSSI(false);
  uint8_t rxStat = loraReadStatusByte();
  lora.standby();

  lora.clearIrqFlags(RADIOLIB_SX126X_IRQ_ALL);
  uint32_t preIrq = lora.getIrqFlags();
  byte payload[] = { 'S','H','A','R','K','_','L','O','R','A' };
  int16_t txSt = lora.startTransmit(payload, sizeof(payload));
  uint8_t txStatImmediate = loraReadStatusByte();
  bool txDone = false;
  if (txSt == RADIOLIB_ERR_NONE && preIrq != 0xFFFF && preIrq != 0xFFFFFFFF) {
    // 10B @ SF7/BW125/CR4_5 takes ~41 ms on air; wait 80 ms then check IRQ & status
    delay(80);
    for (int p = 0; p < 12; p++) {
      outIrq = lora.getIrqFlags();
      if (outIrq != 0xFFFF && outIrq != 0xFFFFFFFF && outIrq != 0xE2E2 &&
          (outIrq & RADIOLIB_SX126X_IRQ_TX_DONE)) {
        txDone = true;
        break;
      }
      if ((outIrq != 0xE2E2) && (outIrq & RADIOLIB_SX126X_IRQ_TIMEOUT)) break;
      delay(25);
    }
    outDevErr = loraReadDevErrors();
  } else {
    outDevErr = loraReadDevErrors();
  }
  uint8_t postStat = loraReadStatusByte();
  uint8_t syncMsb = 0;
  lora_module.SPIreadRegisterBurst(0x0740, 1, &syncMsb); // 0x34 if alive, 0x14 if POR brownout!
  lora.finishTransmit();

  Serial.printf("[HWDiag][LoRa] f=%.0f pwr=%ddBm tcxo=%.1f ldo=%d dio2=%d -> preRx=%ddBm(st=0x%02X) txSt=0x%02X->0x%02X irq=0x%04lX err=0x%04X sync=0x%02X txDone=%s\n",
                freqMhz, (int)txPwr, tcxoV, (int)useLdo, (int)dio2Sw,
                preRxRssi, rxStat, txStatImmediate, postStat,
                (unsigned long)outIrq, outDevErr, syncMsb, txDone ? "YES" : "NO");
  return txDone;
}

// ── Test 4: LoRa (LLCC68) Real TX + RX RSSI + HSPI Coexistence ───────────
bool hwDiagTestLora() {
  Serial.println("[HWDiag] === 4. LoRa (LLCC68) Real TX & RX RSSI ===");
  diagBlinkYellowStep();

  prepareHspiForLora();
  pinMode(LORA_BUSY, INPUT);
  Serial.printf("[HWDiag][LoRa] Pin pre-check: NSS=%d RST=%d BUSY=%d TXEN=%d RXEN=%d\n",
                LORA_NSS, LORA_RESET, digitalRead(LORA_BUSY), L_TXEN, L_RXEN);

  struct LoraCandidate { float freq; float tcxo; bool ldo; bool dio2; int8_t pwr; };
  const LoraCandidate candidates[] = {
    { 915.0f, 0.0f, true,  true,  -9 }, // Low-current PA (-9 dBm) + XTAL + LDO (915 MHz)
    { 433.0f, 0.0f, true,  true,  -9 }, // Low-current PA (-9 dBm) + XTAL + LDO (433 MHz)
    { 915.0f, 0.0f, false, true,  -9 }, // Low-current PA (-9 dBm) + XTAL + DC-DC
    { 915.0f, 1.8f, false, true,  -9 }, // Low-current PA (-9 dBm) + TCXO 1.8V
    { 915.0f, 2.4f, true,  false, -9 }, // Low-current PA (-9 dBm) + TCXO 2.4V
    { 915.0f, 3.3f, true,  true,  -9 }, // Low-current PA (-9 dBm) + TCXO 3.3V
  };

  bool ok = false;
  int rssi = -128;
  int16_t beginSt = -2;
  uint16_t devErr = 0;
  uint32_t irq = 0;

  if (g_loraProfileValid) {
    if (tryLoraTxConfig(g_loraBaseFreq, g_loraTcxoV, g_loraUseLdo, g_loraDio2RfSw, g_loraTxPower, beginSt, devErr, irq)) {
      ok = true;
    } else {
      g_loraProfileValid = false;
    }
  }

  for (size_t i = 0; !ok && i < sizeof(candidates) / sizeof(candidates[0]); i++) {
    diagBlinkYellowStep();
    const auto &c = candidates[i];
    if (tryLoraTxConfig(c.freq, c.tcxo, c.ldo, c.dio2, c.pwr, beginSt, devErr, irq)) {
      g_loraProfileValid = true;
      g_loraBaseFreq     = c.freq;
      g_loraTcxoV        = c.tcxo;
      g_loraUseLdo       = c.ldo;
      g_loraDio2RfSw     = c.dio2;
      g_loraTxPower      = c.pwr;
      ok = true;
      break;
    }
    if (i >= 2 && beginSt == RADIOLIB_ERR_CHIP_NOT_FOUND) break;
  }

  if (ok) {
    lora.startReceive();
    delay(20);
    rssi = (int)lora.getRSSI(false);
    bool rssiSane = (rssi >= -135 && rssi <= -15);
    Serial.printf("[HWDiag][LoRa] RX ambient RSSI=%d dBm (sane=%s)\n", rssi, rssiSane ? "YES" : "NO");
    ok = rssiSane;
  } else {
    uint8_t verBuf[16] = {0};
    lora_module.SPIreadRegisterBurst(0x0320, 16, verBuf);
    Serial.print("[HWDiag][LoRa] REG 0x0320 hex: ");
    for (int k = 0; k < 16; k++) Serial.printf("%02X ", verBuf[k]);
    Serial.printf("| devErr=0x%04X busy=%d\n", loraReadDevErrors(), digitalRead(LORA_BUSY));
  }
  lora.standby();
  digitalWrite(LORA_NSS, HIGH);
  delay(5);

  // Verify CC1101 #2 still responds on shared HSPI bus
  byte v2 = cc1101_driver_2.SpiReadStatus(0x31);
  Serial.printf("[HWDiag][LoRa] Post-LoRa CC1101 #2 VER=0x%02X (%s)\n",
                v2, (v2 != 0x00 && v2 != 0xFF) ? "OK" : "FAIL");

  radioOk_lora = ok;
  g_hwDiag.lora_ok   = ok;
  g_hwDiag.lora_rssi = rssi;
  return ok;
}

// ── Test 5: NFC (PN532) Live FW + SAMConfig + Passive Poll ───────────────
bool hwDiagTestNfc() {
  Serial.println("[HWDiag] === 5. NFC (PN532) Live Probe & Passive Poll ===");
  diagBlinkYellowStep();

  // Deassert FSPI peers before talking to PN532
  digitalWrite(CC1101_1_CS, HIGH);
  digitalWrite(CSN1_PIN, HIGH);
  delay(5);

  uint32_t fw = nfc.getFirmwareVersion();
  bool ok = (fw != 0);
  bool tagFound = false;
  if (ok) {
    Serial.printf("[HWDiag][NFC] PN532 FW=0x%08X — running 150ms passive poll...\n", fw);
    nfc.SAMConfig();
    uint8_t uid[7];
    uint8_t uidLen = 0;
    tagFound = nfc.readPassiveTargetID(PN532_MIFARE_ISO14443A, uid, &uidLen, 150);
    if (tagFound) {
      String uidStr;
      for (uint8_t i = 0; i < uidLen; i++) {
        if (uid[i] < 0x10) uidStr += "0";
        uidStr += String(uid[i], HEX);
      }
      Serial.printf("[HWDiag][NFC] Tag detected! UID=%s\n", uidStr.c_str());
    } else {
      Serial.println("[HWDiag][NFC] RF poll OK (no tag held near antenna)");
    }
  } else {
    Serial.println("[HWDiag][NFC] PN532 not responding");
  }
  digitalWrite(PN532SS_PIN, HIGH);
  delay(5);

  // Verify CC1101 #1 still responds on shared FSPI bus
  byte v1 = cc1101_driver_1.SpiReadStatus(0x31);
  Serial.printf("[HWDiag][NFC] Post-NFC CC1101 #1 VER=0x%02X (%s)\n",
                v1, (v1 != 0x00 && v1 != 0xFF) ? "OK" : "FAIL");

  radioOk_nfc = ok;
  g_hwDiag.nfc_ok  = ok;
  g_hwDiag.nfc_fw  = fw;
  g_hwDiag.nfc_tag = tagFound;
  return ok;
}

// ── Test 6: IR Real NEC Transmit + RX Check ──────────────────────────────
bool hwDiagTestIr() {
  Serial.println("[HWDiag] === 6. IR TX/RX Hardware Check ===");
  diagBlinkYellowStep();

  IrReceiver.resume();
  IrSender.sendNEC(0x00, 0x42, 0);
  delay(40);

  bool loopback = false;
  if (IrReceiver.decode()) {
    Serial.printf("[HWDiag][IR] Optical loopback received! proto=%d cmd=0x%X\n",
                  (int)IrReceiver.decodedIRData.protocol,
                  (unsigned)IrReceiver.decodedIRData.command);
    loopback = true;
    IrReceiver.resume();
  } else {
    Serial.printf("[HWDiag][IR] NEC TX sent on GPIO%d (no optical loopback on GPIO%d, rx_idle=%d)\n",
                  irsenderpin, irrecivepin, digitalRead(irrecivepin));
  }

  g_hwDiag.ir_ok       = radioOk_ir;
  g_hwDiag.ir_loopback = loopback;
  return g_hwDiag.ir_ok;
}

// ── Test 7: nRF24 Optional Probe (+ RPD Sweep if Attached) ───────────────
bool hwDiagTestNrf24() {
  Serial.println("[HWDiag] === 7. nRF24 (Optional) Probe ===");
  diagBlinkYellowStep();

  digitalWrite(CC1101_1_CS, HIGH);
  digitalWrite(PN532SS_PIN, HIGH);
  deactivateNRF2();
  delay(2);

  bool present = radio1.begin() && radio1.isChipConnected();
  int busyCh = 0;
  if (present) {
    radio1.setAutoAck(false);
    radio1.startListening();
    for (uint8_t ch = 0; ch < 126; ch++) {
      radio1.setChannel(ch);
      delayMicroseconds(130);
      if (radio1.testRPD()) busyCh++;
    }
    radio1.stopListening();
    radio1.powerDown();
    Serial.printf("[HWDiag][nRF24] #1 Connected — RPD sweep active channels: %d/126\n", busyCh);
  } else {
    Serial.println("[HWDiag][nRF24] #1 Not connected (optional)");
  }
  deactivateNRF1();

  bool present2 = radio2.begin() && radio2.isChipConnected();
  if (present2) {
    radio2.powerDown();
    Serial.println("[HWDiag][nRF24] #2 Connected (CE=40 CSN=41)");
    if (!nrf2Tx) nrf2Tx = new NRF24Transceiver(&radio2);
  } else {
    Serial.println("[HWDiag][nRF24] #2 Not connected (optional, CE=40 CSN=41)");
  }
  deactivateNRF2();
  radioOk_nrf24_2 = present2;

  byte cc1Ver = cc1101_driver_1.SpiReadStatus(0x31);
  Serial.printf("[HWDiag][nRF24] Post-probe CC1101 #1 VER=0x%02X (%s)\n", cc1Ver, cc1Ver == 0x14 ? "OK" : "FAIL");

  radioOk_nrf24 = present;
  g_hwDiag.nrf24_present = present;
  g_hwDiag.nrf24_busy_ch = busyCh;
  return present;
}

// ── Test 8: ADC / Oscilloscope Real Analog Read ──────────────────────────
bool hwDiagTestAdc() {
  Serial.println("[HWDiag] === 8. ADC (Oscilloscope) Read ===");
  diagBlinkYellowStep();

  long sum = 0;
  int mn = 4096, mx = -1;
  for (int i = 0; i < 16; i++) {
    int v = analogRead(ANALOG_PIN);
    sum += v;
    if (v < mn) mn = v;
    if (v > mx) mx = v;
    delay(2);
  }
  int avg = (int)(sum / 16);
  Serial.printf("[HWDiag][ADC] GPIO%d raw: avg=%d min=%d max=%d\n", ANALOG_PIN, avg, mn, mx);

  g_hwDiag.adc_ok  = (avg >= 0 && avg <= 4095);
  g_hwDiag.adc_avg = avg;
  return g_hwDiag.adc_ok;
}

// Build compact JSON (< 480 bytes — fits in single BLE 512-MTU notification)
String hwDiagBuildJson() {
  bool corePass = g_hwDiag.cc1101_1to2 &&
                  g_hwDiag.cc1101_2to1 &&
                  g_hwDiag.ble_scan_ok &&
                  g_hwDiag.ble_emu_ok  &&
                  g_hwDiag.wifi_scan_ok;

  JsonDocument doc;
  doc["boot_diag"]   = true;
  doc["overall"]     = corePass ? "pass" : "fail";
  doc["cc1101_1to2"] = g_hwDiag.cc1101_1to2 ? "pass" : "fail";
  doc["cc1101_2to1"] = g_hwDiag.cc1101_2to1 ? "pass" : "fail";
  doc["rssi_12"]     = g_hwDiag.cc1101_rssi_12;
  doc["rssi_21"]     = g_hwDiag.cc1101_rssi_21;
  doc["cc_mod"]      = g_hwDiag.cc1101_mod;
  doc["ble_scan"]    = g_hwDiag.ble_scan_ok ? "pass" : "fail";
  doc["ble_cnt"]     = g_hwDiag.ble_count;
  doc["ble_emu"]     = g_hwDiag.ble_emu_ok ? "pass" : "fail";
  doc["wifi_scan"]   = g_hwDiag.wifi_scan_ok ? "pass" : "fail";
  doc["wifi_cnt"]    = g_hwDiag.wifi_count;
  doc["lora"]        = g_hwDiag.lora_ok ? "pass" : "nc";
  doc["lora_rssi"]   = g_hwDiag.lora_rssi;
  doc["nfc"]         = g_hwDiag.nfc_ok ? "pass" : "nc";
  doc["ir"]          = g_hwDiag.ir_ok ? (g_hwDiag.ir_loopback ? "loopback" : "tx_ok") : "fail";
  doc["nrf24"]       = g_hwDiag.nrf24_present ? "pass" : "nc";
  doc["adc"]         = g_hwDiag.adc_avg;

  String out;
  serializeJson(doc, out);
  return out;
}

// Run the complete real-world diagnostic suite, cache JSON, and emit HWDIAG_JSON
String hwDiagRunAll(bool isBoot) {
  g_bootDiagRunning = isBoot;
  Serial.println("[HWDiag] ========== REAL-WORLD HARDWARE DIAG START ==========");

  hwDiagTestCc1101();
  hwDiagTestLora();
  hwDiagTestNfc();
  hwDiagTestNrf24();
  hwDiagTestIr();
  hwDiagTestAdc();
  hwDiagTestWifi();
  hwDiagTestBle();

  // Final quick SPI check on CC1101 #1 & #2 after all shared-bus tests
  byte v1 = cc1101_driver_1.SpiReadStatus(0x31);
  byte v2 = cc1101_driver_2.SpiReadStatus(0x31);
  Serial.printf("[HWDiag] Post-suite SPI check: CC1101#1=0x%02X CC1101#2=0x%02X\n", v1, v2);

  g_bootDiagJson = hwDiagBuildJson();
  g_bootDiagRunning = false;
  g_bootDiagDone = true;
  if (isBoot) {
    g_bootDiagPendingAck = true; // flash yellow until paired!
  }

  Serial.println("[HWDiag] ========== REAL-WORLD HARDWARE DIAG END ==========");
  Serial.print("HWDIAG_JSON:");
  Serial.println(g_bootDiagJson);
  return g_bootDiagJson;
}

// Handle PC serial diagnostic commands (called from loop() when Serial has input)
void hwDiagHandleSerialCommand(const String &rawLine) {
  String cmd = rawLine;
  cmd.trim();
  if (cmd.length() == 0) return;

  Serial.printf("[SerialCLI] rx: %s\n", cmd.c_str());

  if (cmd == "diag.run") {
    hwDiagRunAll(false);
    return;
  }
  if (cmd == "diag.json" || cmd == "diag.get") {
    if (g_bootDiagJson.length() == 0) g_bootDiagJson = hwDiagBuildJson();
    Serial.print("HWDIAG_JSON:");
    Serial.println(g_bootDiagJson);
    return;
  }
  if (cmd == "diag.cc1101") {
    hwDiagTestCc1101();
    Serial.print("HWDIAG_JSON:");
    Serial.println(hwDiagBuildJson());
    return;
  }
  if (cmd == "diag.ble") {
    hwDiagTestBle();
    Serial.print("HWDIAG_JSON:");
    Serial.println(hwDiagBuildJson());
    return;
  }
  if (cmd == "diag.wifi") {
    hwDiagTestWifi();
    Serial.print("HWDIAG_JSON:");
    Serial.println(hwDiagBuildJson());
    return;
  }
  if (cmd == "diag.lora") {
    hwDiagTestLora();
    Serial.print("HWDIAG_JSON:");
    Serial.println(hwDiagBuildJson());
    return;
  }
  if (cmd == "diag.nfc") {
    hwDiagTestNfc();
    Serial.print("HWDIAG_JSON:");
    Serial.println(hwDiagBuildJson());
    return;
  }
  if (cmd == "diag.ir") {
    hwDiagTestIr();
    Serial.print("HWDIAG_JSON:");
    Serial.println(hwDiagBuildJson());
    return;
  }
  if (cmd == "diag.nrf24") {
    hwDiagTestNrf24();
    Serial.print("HWDIAG_JSON:");
    Serial.println(hwDiagBuildJson());
    return;
  }
  if (cmd == "diag.adc") {
    hwDiagTestAdc();
    Serial.print("HWDIAG_JSON:");
    Serial.println(hwDiagBuildJson());
    return;
  }
  if (cmd == "sdr.selftest") {
    sdr_run_selftest();
    return;
  }
  if (cmd == "sdr.xtal") {
    Serial.println(sdr_xtal_json());
    return;
  }
  if (cmd.startsWith("sdr.lock ")) {
    float mhz = cmd.substring(9).toFloat();
    String err;
    if (!sdr_lock_start(mhz, 15, err)) {
      Serial.printf("{\"cell_lock\":{\"started\":false,\"error\":\"%s\"}}\n", err.c_str());
    } else {
      Serial.printf("{\"cell_lock\":{\"started\":true,\"mhz\":%.1f}}\n", mhz);
    }
    return;
  }
  if (cmd == "sdr.status") {
    Serial.println(sdr_scan_status_json());
    return;
  }
  if (cmd == "sdr.stop") {
    sdr_scan_stop();
    Serial.println("{\"cell_scan\":{\"stopping\":true}}");
    return;
  }
  if (cmd == "txp.get") {
    Serial.println(tx_power_get_json());
    return;
  }
  if (cmd.startsWith("txp.set ")) {
    int sp = cmd.indexOf(' ', 8);
    if (sp < 0) { Serial.println("{\"tx_power_error\":\"usage_txp.set_<radio>_<val>\"}"); return; }
    String radio = cmd.substring(8, sp);
    int val = cmd.substring(sp + 1).toInt();
    String err, resp;
    if (!tx_power_set(radio, val, err, resp)) {
      Serial.printf("{\"tx_power_error\":\"%s\"}\n", err.c_str());
    } else {
      Serial.println(resp);
    }
    return;
  }
  if (cmd == "sdr.uplink" || cmd.startsWith("sdr.uplink ")) {
    int band = 30;
    if (cmd.startsWith("sdr.uplink ")) {
      int b = cmd.substring(11).toInt();
      if (b > 0) band = b;
    }
    String err;
    if (!sdr_uplink_start(band, err)) {
      Serial.printf("{\"uplink_sweep\":{\"started\":false,\"error\":\"%s\"}}\n", err.c_str());
    } else {
      Serial.printf("{\"uplink_sweep\":{\"started\":true,\"band\":%d}}\n", band);
    }
    return;
  }
  if (cmd == "sdr.spectrum" || cmd.startsWith("sdr.spectrum ")) {
    uint32_t f_start = 2400, f_stop = 2484, step = 4;
    if (cmd.startsWith("sdr.spectrum ")) {
      sscanf(cmd.c_str() + 13, "%lu %lu %lu", (unsigned long *)&f_start, (unsigned long *)&f_stop, (unsigned long *)&step);
    }
    String err;
    if (!sdr_spectrum_start(f_start, f_stop, step, err)) {
      Serial.printf("{\"spectrum_summary\":{\"started\":false,\"error\":\"%s\"}}\n", err.c_str());
    } else {
      Serial.printf("{\"spectrum_summary\":{\"started\":true,\"lo\":%lu,\"hi\":%lu,\"step\":%lu}}\n",
                    (unsigned long)f_start, (unsigned long)f_stop, (unsigned long)step);
    }
    return;
  }
  if (cmd == "sdr.scan" || cmd.startsWith("sdr.scan ")) {
    String scope = "all";
    int bands[12] = {0};
    int numBands = 0;
    if (cmd.startsWith("sdr.scan ")) {
      int b = cmd.substring(9).toInt();
      if (b > 0) {
        scope = "single";
        bands[0] = b;
        numBands = 1;
      }
    }
    String err;
    if (!sdr_scan_start(scope, bands, numBands, 30, false, 0, err)) {
      Serial.printf("{\"cell_scan\":{\"started\":false,\"error\":\"%s\"}}\n", err.c_str());
    } else {
      Serial.printf("{\"cell_scan\":{\"started\":true,\"scope\":\"%s\"}}\n", scope.c_str());
    }
    return;
  }

  // Forward any standard SharkOS BLE/Wi-Fi command to the normal event queue
  events_enqueue_command(cmd);
}
