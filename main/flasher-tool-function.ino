#include "globals.h"
#include <SD.h>
#include <Update.h>

#ifndef SD_CS
#define SD_CS 42
#endif

#define SD_MAX_FILES 50
static String sdFiles[SD_MAX_FILES];
int fileCount = 0;
int topIndex = 0;
bool confirmFlash = false;

static void sdDeassertPeers() {
  digitalWrite(CC1101_1_CS, HIGH);
  digitalWrite(PN532SS_PIN, HIGH);
  digitalWrite(CSN1_PIN, HIGH);
  digitalWrite(CSN2_PIN, HIGH);
}

static bool sdTryMount() {
  pinMode(SD_CS, OUTPUT);
  digitalWrite(SD_CS, HIGH);
  sdDeassertPeers();
  if (SD.begin(SD_CS)) return true;
  digitalWrite(SD_CS, HIGH);
  return false;
}

void flasherloop() {
  // Interactive loop driven remotely via files.list / sd.info / sd.format / sd.flash
}

void readSDfiles() {
  fileCount = 0;
  bool useSD = sdTryMount();
  File root = useSD ? SD.open("/") : (ensureStorageMounted() ? FFat.open("/") : File());
  if (!root) {
    digitalWrite(SD_CS, HIGH);
    return;
  }
  while (fileCount < SD_MAX_FILES) {
    File entry = root.openNextFile();
    if (!entry) break;
    if (!entry.isDirectory()) {
      sdFiles[fileCount++] = String(entry.name());
    }
    entry.close();
  }
  root.close();
  if (useSD) SD.end();
  digitalWrite(SD_CS, HIGH);
}

void flashBinary(String path) {
  if (path.length() && !path.startsWith("/")) path = "/" + path;
  if (!path.endsWith(".bin")) {
    Serial.printf("flashBinary: invalid extension %s\n", path.c_str());
    return;
  }
  bool useSD = sdTryMount();
  File updateBin = useSD ? SD.open(path) : (ensureStorageMounted() ? FFat.open(path) : File());
  if (!updateBin || updateBin.isDirectory()) {
    if (updateBin) updateBin.close();
    if (useSD) SD.end();
    digitalWrite(SD_CS, HIGH);
    Serial.printf("flashBinary: file not found %s\n", path.c_str());
    return;
  }
  size_t updateSize = updateBin.size();
  if (updateSize == 0 || !Update.begin(updateSize)) {
    updateBin.close();
    if (useSD) SD.end();
    digitalWrite(SD_CS, HIGH);
    Serial.printf("flashBinary: Update.begin failed (size=%u)\n", (unsigned)updateSize);
    return;
  }
  size_t written = Update.writeStream(updateBin);
  updateBin.close();
  if (useSD) SD.end();
  digitalWrite(SD_CS, HIGH);
  if (written == updateSize && Update.end(true)) {
    Serial.printf("flashBinary: OK (%u bytes) — rebooting\n", (unsigned)written);
    delay(500);
    ESP.restart();
  } else {
    Serial.printf("flashBinary: failed (written=%u/%u)\n", (unsigned)written, (unsigned)updateSize);
  }
}
