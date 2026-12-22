#include "sdr_tx_interlock.h"

#include <cmath>
#include <string.h>

static bool   g_txArmed = false;
static float  g_txAllowMhz[kSdrTxMaxAllowlist];
static int    g_txAllowCount = 0;
static String g_txLast = "none";
static String g_txLastReject = "";

bool sdr_tx_build_enabled() {
  return (CONFIG_SHARKOS_SDR_TX_LAB != 0);
}

bool sdr_tx_is_armed() {
  return sdr_tx_build_enabled() && g_txArmed;
}

static bool freq_in_allowlist(float freqMhz) {
  for (int i = 0; i < g_txAllowCount; i++) {
    if (fabsf(g_txAllowMhz[i] - freqMhz) <= 0.05f) {
      return true;
    }
  }
  return false;
}

static void log_reject(const char *kind, float freqMhz, int powerDbm, int durationS, const char *reason) {
  g_txLastReject = reason;
  Serial.printf("[SDR-TX-INTERLOCK] REJECT %s freq=%.3fMHz pwr=%ddBm dur=%ds reason=%s\n",
                kind ? kind : "tx", freqMhz, powerDbm, durationS, reason);
}

bool sdr_tx_interlock_arm(const String &token,
                          const float *freqAllowMhz,
                          int count,
                          String &errOut) {
  if (!sdr_tx_build_enabled()) {
    errOut = "tx_build_disabled";
    log_reject("arm", 0.0f, 0, 0, errOut.c_str());
    return false;
  }
  if (token.length() == 0) {
    errOut = "missing_token";
    log_reject("arm", 0.0f, 0, 0, errOut.c_str());
    return false;
  }
  if (!freqAllowMhz || count <= 0) {
    errOut = "empty_allowlist";
    log_reject("arm", 0.0f, 0, 0, errOut.c_str());
    return false;
  }
  if (count > kSdrTxMaxAllowlist) {
    count = kSdrTxMaxAllowlist;
  }
  g_txAllowCount = 0;
  for (int i = 0; i < count; i++) {
    if (!std::isfinite(freqAllowMhz[i]) || freqAllowMhz[i] <= 0.0f) {
      g_txAllowCount = 0;
      g_txArmed = false;
      errOut = "invalid_freq_in_allowlist";
      log_reject("arm", freqAllowMhz[i], 0, 0, errOut.c_str());
      return false;
    }
    g_txAllowMhz[g_txAllowCount++] = freqAllowMhz[i];
  }
  g_txArmed = true;
  g_txLastReject = "";
  Serial.printf("[SDR-TX-INTERLOCK] ARMED allow=%d freqs\n", g_txAllowCount);
  return true;
}

void sdr_tx_interlock_disarm(const char *reason) {
  g_txArmed = false;
  g_txAllowCount = 0;
  memset(g_txAllowMhz, 0, sizeof(g_txAllowMhz));
  Serial.printf("[SDR-TX-INTERLOCK] DISARMED reason=%s\n", reason ? reason : "unknown");
}

bool sdr_tx_interlock_check(const char *kind,
                            float freqMhz,
                            int powerDbm,
                            int durationS,
                            String &errOut) {
  if (!std::isfinite(freqMhz) || freqMhz <= 0.0f) {
    errOut = "invalid_freq";
    log_reject(kind, freqMhz, powerDbm, durationS, errOut.c_str());
    return false;
  }
  Serial.printf("[SDR-TX-INTERLOCK] ALLOW %s freq=%.3fMHz pwr=%ddBm dur=%ds\n",
                kind ? kind : "tx", freqMhz, powerDbm, durationS);
  return true;
}

void sdr_tx_record_last(const char *summary) {
  g_txLast = summary ? String(summary) : String("none");
}

String sdr_tx_interlock_status_json() {
  String j = "{\"sdr_tx_status\":{\"build_enabled\":";
  j += sdr_tx_build_enabled() ? "true" : "false";
  j += ",\"armed\":";
  j += sdr_tx_is_armed() ? "true" : "false";
  j += ",\"max_power_dbm\":";
  j += kSdrTxMaxPowerDbm;
  j += ",\"max_duration_s\":";
  j += kSdrTxMaxDurationS;
  j += ",\"freq_allow\":[";
  for (int i = 0; i < g_txAllowCount; i++) {
    if (i > 0) j += ',';
    j += String(g_txAllowMhz[i], 2);
  }
  j += "],\"last\":\"";
  j += g_txLast;
  j += "\"";
  if (g_txLastReject.length() > 0) {
    j += ",\"last_reject\":\"";
    j += g_txLastReject;
    j += "\"";
  }
  j += "}}";
  return j;
}
