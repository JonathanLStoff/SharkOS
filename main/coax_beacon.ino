#include "globals.h"
#include <ArduinoJson.h>

extern ELECHOUSE_CC1101 cc1101_driver_1;
extern ELECHOUSE_CC1101 cc1101_driver_2;
extern bool radioOk_cc1101_1;
extern bool radioOk_cc1101_2;

// Coax Cable Tracer Coded Beacon state
// Transmits a repeating 8-bit ID pattern (0xD2 = 11010010, 60ms/bit, 480ms/frame)
// so the Flipper A7 matched-filter correlator only triggers on THIS exact cable
// even at weak signal levels (~25 mV), rejecting random metal, DC ground, and noise.
bool                 g_coaxActive       = false;
int                  g_coaxRadio        = 1;        // 1 = CC1101 #1 (FSPI), 2 = CC1101 #2 (HSPI)
float                g_coaxFreqMhz      = 433.92f;  // Default 433.92 MHz
int                  g_coaxPowerDbm     = 10;       // Default +10 dBm (CC1101 max)
uint16_t             g_coaxOnMs         = 60;       // 60 ms per bit
uint16_t             g_coaxOffMs        = 60;       // 60 ms per bit
static const uint8_t kCoaxIdPattern     = 0xD2;     // 11010010 (balanced, asymmetric)
static uint8_t       g_coaxBitIdx       = 0;
static bool          g_coaxTxOn         = false;
static unsigned long g_coaxLastToggleMs = 0;

static ELECHOUSE_CC1101& coaxActiveDriver() {
  return (g_coaxRadio == 2) ? cc1101_driver_2 : cc1101_driver_1;
}

static ELECHOUSE_CC1101& coaxIdleDriver() {
  return (g_coaxRadio == 2) ? cc1101_driver_1 : cc1101_driver_2;
}

static void coaxDeassertPeerCS() {
  digitalWrite(PN532SS_PIN, HIGH);
  digitalWrite(CSN1_PIN, HIGH);
  digitalWrite(LORA_NSS, HIGH);
}

static int coaxClampPower(int p) {
  if (p <= -30) return -30;
  if (p <= -20) return -20;
  if (p <= -15) return -15;
  if (p <= -10) return -10;
  if (p <= 0)   return 0;
  if (p <= 5)   return 5;
  if (p <= 7)   return 7;
  return 10;
}

String coaxBeaconStatusJson() {
  JsonDocument doc;
  JsonObject cb = doc["coax_beacon"].to<JsonObject>();
  cb["active"] = g_coaxActive;
  cb["radio"] = g_coaxRadio;
  cb["freq_mhz"] = g_coaxFreqMhz;
  cb["power_dbm"] = g_coaxPowerDbm;
  cb["on_ms"] = g_coaxOnMs;
  cb["off_ms"] = g_coaxOffMs;
  cb["r1_ok"] = radioOk_cc1101_1;
  cb["r2_ok"] = radioOk_cc1101_2;
  String out;
  serializeJson(doc, out);
  return out;
}

void coaxBeaconStop() {
  if (g_coaxActive || g_coaxTxOn) {
    coaxDeassertPeerCS();
    cc1101_driver_1.SpiStrobe(CC1101_SIDLE);
    cc1101_driver_2.SpiStrobe(CC1101_SIDLE);
    Serial.println("[CoaxBeacon] Stopped");
  }
  g_coaxActive = false;
  g_coaxTxOn = false;
}

bool coaxBeaconStart(int radio, float freqMhz, int powerDbm, uint16_t onMs, uint16_t offMs) {
  coaxBeaconStop();

  g_coaxRadio = (radio == 2) ? 2 : 1;
  if (freqMhz >= 300.0f && freqMhz <= 928.0f) {
    g_coaxFreqMhz = freqMhz;
  }
  g_coaxPowerDbm = coaxClampPower(powerDbm);
  if (onMs >= 20 && onMs <= 2000) g_coaxOnMs = onMs;
  if (offMs >= 20 && offMs <= 2000) g_coaxOffMs = offMs;

  coaxDeassertPeerCS();
  delay(2);

  // Keep non-selected CC1101 safely idle
  ELECHOUSE_CC1101& idleDrv = coaxIdleDriver();
  idleDrv.SpiStrobe(CC1101_SIDLE);

  // Configure selected CC1101 (SRES + RegConfigSettings per CC1101 rule)
  ELECHOUSE_CC1101& drv = coaxActiveDriver();
  drv.SpiStrobe(CC1101_SIDLE);
  drv.SpiStrobe(CC1101_SRES);
  delay(2);
  drv.RegConfigSettings();

  // Async unmodulated carrier mode: 2-FSK + PKTCTRL0=0x32 (async serial, infinite)
  // SetTx() outputs a clean carrier at g_coaxFreqMhz; SIDLE turns it cleanly off.
  drv.setModulation(0);
  drv.setMHZ(g_coaxFreqMhz);
  drv.setPA(g_coaxPowerDbm);
  drv.SpiWriteReg(CC1101_PKTCTRL0, 0x32);
  drv.SpiWriteReg(CC1101_MDMCFG2, 0x00); // 2-FSK, no sync word

  g_coaxActive = true;
  g_coaxBitIdx = 0;
  g_coaxTxOn = ((kCoaxIdPattern & 0x80) != 0);
  g_coaxLastToggleMs = millis();
  if (g_coaxTxOn) drv.SetTx();
  else drv.SpiStrobe(CC1101_SIDLE);

  Serial.printf("[CoaxBeacon] START radio=#%d freq=%.2f MHz pwr=%d dBm id=0x%02X bit=%u ms\n",
                g_coaxRadio, g_coaxFreqMhz, g_coaxPowerDbm, kCoaxIdPattern, g_coaxOnMs);
  return true;
}

void coaxBeaconTick() {
  if (!g_coaxActive) return;
  unsigned long now = millis();
  if (now - g_coaxLastToggleMs < g_coaxOnMs) return;
  g_coaxLastToggleMs = now;

  g_coaxBitIdx = (g_coaxBitIdx + 1) & 0x07;
  bool wantTx = ((kCoaxIdPattern >> (7 - g_coaxBitIdx)) & 0x01) != 0;
  if (wantTx != g_coaxTxOn) {
    ELECHOUSE_CC1101& drv = coaxActiveDriver();
    coaxDeassertPeerCS();
    if (wantTx) drv.SetTx();
    else drv.SpiStrobe(CC1101_SIDLE);
    g_coaxTxOn = wantTx;
  }
}
