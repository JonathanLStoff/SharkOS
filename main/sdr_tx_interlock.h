#pragma once

#include <Arduino.h>

// Build-time gate: enabled by default per user request.
#ifndef CONFIG_SHARKOS_SDR_TX_LAB
#define CONFIG_SHARKOS_SDR_TX_LAB 1
#endif

static constexpr int kSdrTxMaxAllowlist = 16;
static constexpr int kSdrTxMaxPowerDbm  = 0;
static constexpr int kSdrTxMaxDurationS = 5;

bool sdr_tx_build_enabled();
bool sdr_tx_is_armed();

// Arm a TX session with an explicit frequency allowlist (MHz).
// Rejects in non-TX builds, empty allowlist, or invalid frequencies.
bool sdr_tx_interlock_arm(const String &token,
                          const float *freqAllowMhz,
                          int count,
                          String &errOut);

// Disarm immediately and clear the session allowlist.
void sdr_tx_interlock_disarm(const char *reason = "command");

// Check whether a TX request passes every interlock layer.
// Always logs rejections with an explicit reason.
bool sdr_tx_interlock_check(const char *kind,
                            float freqMhz,
                            int powerDbm,
                            int durationS,
                            String &errOut);

void sdr_tx_record_last(const char *summary);
String sdr_tx_interlock_status_json();
