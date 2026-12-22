#pragma once

// Headered raw I/Q capture metadata format aligned with esp_sdr (@iq-capture-replay).
// Captures are bounded in PSRAM (4 MB default cap) to prevent heap/PSRAM exhaustion.
#include <stdint.h>

static constexpr uint32_t kSharkosIqMagic = 0x53495131U; // "SIQ1"
static constexpr uint32_t kSharkosIqMaxPsramBytes = 4U * 1024U * 1024U; // 4 MB cap

enum SharkosIqFormat : uint16_t {
  SHARKOS_IQ_SC8  = 1, // interleaved int8_t I, Q
  SHARKOS_IQ_SC16 = 2, // interleaved int16_t I, Q
  SHARKOS_IQ_TX10 = 3, // esp_sdr packed uint32_t (I[9:0], Q[19:10])
};

#pragma pack(push, 1)
struct SharkosIqHeader {
  uint32_t magic;       // kSharkosIqMagic
  uint16_t version;     // 1
  uint16_t format;      // SharkosIqFormat
  uint32_t center_khz;  // center frequency in kHz
  uint32_t sample_hz;   // sample rate in Hz
  int16_t  gain_db;     // RX/TX gain setting
  uint16_t reserved;
  uint32_t byte_len;    // payload length in bytes (<= kSharkosIqMaxPsramBytes)
};
#pragma pack(pop)
