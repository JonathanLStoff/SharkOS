#include "sdr_tx.h"

extern "C" {
#include <esp_sdr/esp_sdr.h>
#include <esp_sdr/esp_sdr_tx.h>
}

#include <Arduino.h>
#include <math.h>
#include <string.h>

static uint32_t g_txCarrierMhz = 2412U;
static int      g_txGainIdx = 0;
static bool     g_txSessionOpen = false;
static volatile bool g_txAbortReq = false;

extern "C" int sharkos_sdr_tx_tune(uint32_t mhz, int gain_index) {
  if (gain_index < 0) gain_index = 0;
  if (gain_index > 17) gain_index = 17;
  g_txCarrierMhz = mhz;
  g_txGainIdx = gain_index;
  int rc = esp_sdr_tx_set_gain(g_txGainIdx);
  Serial.printf("[SDR-TX] tune freq=%luMHz gain_step=%d rc=%d\n",
                (unsigned long)g_txCarrierMhz, g_txGainIdx, rc);
  return rc;
}

extern "C" int sharkos_sdr_tx_play_iq(const uint32_t *words, size_t word_count, uint32_t duration_ms) {
  if (!esp_sdr_ready) {
    Serial.println("[SDR-TX] esp_sdr not initialized");
    return -EAGAIN;
  }
  g_txAbortReq = false;

  int rc = esp_sdr_tx_loop_begin_on(ESP_SDR_RATE_40MSPS, g_txCarrierMhz);
  if (rc != 0) {
    Serial.printf("[SDR-TX] loop_begin_on(%lu) failed rc=%d\n",
                  (unsigned long)g_txCarrierMhz, rc);
    return rc;
  }
  g_txSessionOpen = true;

  size_t bankCap = 0;
  esp_sdr_tx_cpu_own();
  uint32_t *buf = esp_sdr_tx_loop_buf(0, &bankCap);
  if (!buf || bankCap < ESP_SDR_SAMPLES_MIN) {
    esp_sdr_tx_loop_end();
    g_txSessionOpen = false;
    return -ENOMEM;
  }

  size_t n = 0;
  if (words && word_count >= ESP_SDR_SAMPLES_MIN) {
    n = (word_count > bankCap) ? bankCap : word_count;
    if (n > ESP_SDR_SAMPLES_MAX) n = ESP_SDR_SAMPLES_MAX;
    memcpy(buf, words, n * sizeof(uint32_t));
  } else {
    // Generate a clean 1 MHz complex CW tone at 40 MS/s (40 samples/cycle)
    n = (bankCap > 4000U) ? 4000U : bankCap;
    const float omega = (float)(ESP_SDR_TAU / 40.0);
    for (size_t k = 0; k < n; k++) {
      int16_t iv = (int16_t)lroundf(256.0f * cosf(omega * (float)k));
      int16_t qv = (int16_t)lroundf(256.0f * sinf(omega * (float)k));
      buf[k] = esp_sdr_tx_word(iv, qv);
    }
  }

  uint32_t startMs = millis();
  uint32_t bursts = 0;
  int lastRc = 0;
  do {
    lastRc = esp_sdr_tx_fire_bank2(n);
    if (lastRc != 0) break;
    bursts++;
    if (g_txAbortReq) break;
  } while (duration_ms > 0 && (millis() - startMs) < duration_ms);

  esp_sdr_tx_loop_end();
  g_txSessionOpen = false;

  Serial.printf("[SDR-TX] done freq=%luMHz samples=%u bursts=%lu dur=%lums rc=%d\n",
                (unsigned long)g_txCarrierMhz,
                (unsigned)n,
                (unsigned long)bursts,
                (unsigned long)(millis() - startMs),
                lastRc);
  return lastRc;
}

extern "C" void sharkos_sdr_tx_stop(void) {
  g_txAbortReq = true;
  if (g_txSessionOpen) {
    esp_sdr_tx_loop_end();
    g_txSessionOpen = false;
  }
}
