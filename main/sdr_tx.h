#pragma once

// Thin extern "C" SDR TX API aligned with external/NoModem esp_sdr_tx.h.
// Strictly gated behind CONFIG_SHARKOS_SDR_TX_LAB (0 by default) so default
// builds emit zero esp_sdr_tx symbols.
#include "sdr_tx_interlock.h"

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// Configure TX carrier frequency (MHz) and gain step (0..17) if interlock permits.
int sharkos_sdr_tx_tune(uint32_t mhz, int gain_index);

// Play a bounded pre-packed I/Q word buffer (I in bits 9:0, Q in bits 19:10).
int sharkos_sdr_tx_play_iq(const uint32_t *words, size_t word_count, uint32_t duration_ms);

// Stop any active TX playback immediately and restore RX / idle.
void sharkos_sdr_tx_stop(void);

#ifdef __cplusplus
}
#endif
