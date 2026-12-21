#include "sdr_cell_buffer.h"
#include <algorithm>
#include <esp_heap_caps.h>
#include <string.h>

struct BufferedCell {
  struct cell data;
  int32_t xtal_ppb;
  uint32_t updated_ms;
  bool valid;
};

static BufferedCell *g_cells = nullptr;
static int g_cell_count = 0;

void sdr_cell_buf_init() {
  if (g_cells) return;
  size_t bytes = sizeof(BufferedCell) * SDR_CELL_BUF_CAP;
  g_cells = (BufferedCell *)heap_caps_calloc(SDR_CELL_BUF_CAP, sizeof(BufferedCell),
                                             MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  if (!g_cells) {
    g_cells = (BufferedCell *)calloc(SDR_CELL_BUF_CAP, sizeof(BufferedCell));
  }
  if (g_cells) {
    memset(g_cells, 0, bytes);
    g_cell_count = 0;
  }
}

void sdr_cell_buf_clear() {
  if (!g_cells) return;
  memset(g_cells, 0, sizeof(BufferedCell) * SDR_CELL_BUF_CAP);
  g_cell_count = 0;
}

void sdr_cell_buf_upsert(const struct cell &c, int32_t xtal_ppb) {
  if (!g_cells) sdr_cell_buf_init();
  if (!g_cells) return;

  // Dedupe on (band, khz, pci): update in place.
  for (int i = 0; i < SDR_CELL_BUF_CAP; i++) {
    if (g_cells[i].valid &&
        g_cells[i].data.band == c.band &&
        g_cells[i].data.khz == c.khz &&
        g_cells[i].data.pci == c.pci) {
      g_cells[i].data = c;
      g_cells[i].xtal_ppb = xtal_ppb;
      g_cells[i].updated_ms = millis();
      return;
    }
  }

  // Find empty slot or oldest slot (newest-wins when full).
  int slot = -1;
  uint32_t oldest_ms = UINT32_MAX;
  int oldest_idx = 0;
  for (int i = 0; i < SDR_CELL_BUF_CAP; i++) {
    if (!g_cells[i].valid) {
      slot = i;
      break;
    }
    if (g_cells[i].updated_ms < oldest_ms) {
      oldest_ms = g_cells[i].updated_ms;
      oldest_idx = i;
    }
  }
  if (slot < 0) {
    slot = oldest_idx;
  } else {
    g_cell_count++;
  }
  g_cells[slot].data = c;
  g_cells[slot].xtal_ppb = xtal_ppb;
  g_cells[slot].updated_ms = millis();
  g_cells[slot].valid = true;
}

int sdr_cell_buf_count() {
  return g_cell_count;
}

String sdr_cell_to_json(const struct cell &c, int32_t xtal_ppb) {
  const char *duplex = (c.layout == CS_TDD_NORMAL || c.layout == CS_TDD_EXT) ? "TDD" : "FDD";
  const char *cp = (c.layout == CS_FDD_EXT || c.layout == CS_TDD_EXT) ? "ext" : "normal";
  int32_t eff_ppb = c.nprb > 0 ? c.ppb : xtal_ppb;

  String s;
  s.reserve(280);
  s += "{\"cell\":{\"mhz\":";
  s += String((double)c.khz / 1000.0, 1);
  s += ",\"band\":";
  s += c.band;
  s += ",\"pci\":";
  s += c.pci;
  s += ",\"duplex\":\"";
  s += duplex;
  s += "\",\"cp\":\"";
  s += cp;
  s += "\",\"signal_db\":";
  s += String(c.signal_db, 1);
  s += ",\"snr_db\":";
  s += String(c.snr_db, 1);
  s += ",\"prb\":";
  s += c.nprb;
  s += ",\"ports\":";
  s += c.ports;
  s += ",\"offset_hz\":";
  s += (long)c.cfo_hz;
  s += ",\"xtal_ppb\":";
  s += (long)eff_ppb;

  if (c.sib1) {
    s += ",\"plmn\":[";
    for (int i = 0; i < c.si.nplmn && i < 6; i++) {
      if (i > 0) s += ',';
      char pbuf[16];
      if (c.si.plmn[i].mnc_digits == 3) {
        snprintf(pbuf, sizeof(pbuf), "\"%03d-%03d\"", c.si.plmn[i].mcc, c.si.plmn[i].mnc);
      } else {
        snprintf(pbuf, sizeof(pbuf), "\"%03d-%02d\"", c.si.plmn[i].mcc, c.si.plmn[i].mnc);
      }
      s += pbuf;
    }
    s += "],\"tac\":";
    s += c.si.tac;
    s += ",\"cell_id\":";
    s += c.si.cell_id;
    s += ",\"barred\":";
    s += c.si.barred ? "true" : "false";
  }
  s += "}}";
  return s;
}

String sdr_summary_to_json(const SdrScanSummary &summary) {
  String s;
  s.reserve(180);
  s += "{\"cell_scan_summary\":{\"cells\":";
  s += summary.cells;
  s += ",\"points\":";
  s += summary.points;
  s += ",\"seconds\":";
  s += summary.seconds;
  s += ",\"xtal_ppb\":";
  s += (long)summary.xtal_ppb;
  s += ",\"bands\":[";
  for (int i = 0; i < summary.num_bands; i++) {
    if (i > 0) s += ',';
    s += summary.bands[i];
  }
  s += "],\"ok\":";
  s += summary.ok ? "true" : "false";
  if (summary.error[0]) {
    s += ",\"error\":\"";
    s += summary.error;
    s += "\"";
  }
  s += "}}";
  return s;
}

void sdr_cell_buf_flush(const SdrScanSummary &summary, void (*notifyFn)(const char *)) {
  if (!notifyFn) return;
  if (g_cells && g_cell_count > 0) {
    int indices[SDR_CELL_BUF_CAP];
    int n = 0;
    for (int i = 0; i < SDR_CELL_BUF_CAP; i++) {
      if (g_cells[i].valid) indices[n++] = i;
    }
    // Strongest signal_db first.
    std::sort(indices, indices + n, [](int a, int b) {
      return g_cells[a].data.signal_db > g_cells[b].data.signal_db;
    });
    for (int i = 0; i < n; i++) {
      String j = sdr_cell_to_json(g_cells[indices[i]].data, g_cells[indices[i]].xtal_ppb);
      notifyFn(j.c_str());
    }
  }
  String sumJson = sdr_summary_to_json(summary);
  notifyFn(sumJson.c_str());
}
