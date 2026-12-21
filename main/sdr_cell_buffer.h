#pragma once

#include <Arduino.h>
#include "sdr_scan.h"

#define SDR_CELL_BUF_CAP 64

struct SdrScanSummary {
  int cells;
  int points;
  uint32_t seconds;
  int32_t xtal_ppb;
  int bands[12];
  int num_bands;
  bool ok;
  char error[48];
};

// Initialize PSRAM-backed cell buffer (safe to repeat).
void sdr_cell_buf_init();

// Clear all buffered cells.
void sdr_cell_buf_clear();

// Insert or update a cell (deduped on band, khz, pci).
void sdr_cell_buf_upsert(const struct cell &c, int32_t xtal_ppb);

// Number of unique cells currently buffered.
int sdr_cell_buf_count();

// Flush buffered cells (strongest signal_db first) via notifyFn, then summary.
void sdr_cell_buf_flush(const SdrScanSummary &summary, void (*notifyFn)(const char *));

// Build a single cell JSON object matching NoModem's field names.
String sdr_cell_to_json(const struct cell &c, int32_t xtal_ppb);

// Build summary JSON object.
String sdr_summary_to_json(const SdrScanSummary &summary);
