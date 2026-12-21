/*

    ███████╗██╗  ██╗ █████╗ ██████╗ ██╗  ██╗ ██████╗ ███████╗
    ██╔════╝██║  ██║██╔══██╗██╔══██╗██║ ██╔╝██╔═══██╗██╔════╝
    ███████╗███████║███████║██████╔╝█████╔╝ ██║   ██║███████╗
    ╚════██║██╔══██║██╔══██║██╔══██╗██╔═██╗ ██║   ██║╚════██║
    ███████║██║  ██║██║  ██║██║  ██║██║  ██╗╚██████╔╝███████║
    ╚══════╝╚═╝  ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝ ╚═════╝ ╚══════╝


              — CREATED BY Jonathan Stoff —

   - SHARKOS IS A FLIPPER ZERO REPLICA 'OPEN SOURCE' -
              
             ......... DEVELOPERS ........
                    {Jonathan Stoff} 
              
              """ MULTI TOOL DEVICE """

              <FOR>

              [*PENTESTERS & EMBED ENGINEERS 
              HOBBYIST , CYBER SECURITY EXPERTS*]

               #-FEATURES:

               1-WIFI ATTACKS
               2-BLE ATTACKS
               3-BAD USB
               4-NFC
               5-INFRARED
               6-SUB-GHZ
               7-GPIO
               8-APPS
               9-SETTINGS
               10-FILES   

    Process =>  - Bluetooth wait for connection and pairing (with timeout to auto-enable pairing mode)
                - Event queue for incoming BLE commands (with validation and pairing checks)
                - Execute commands from the queue, including starting/stopping background tasks (scans) and dispatching to handlers
                  - Wait for data from the commands that gather data and send it back to connected device
                  - Handle ongoing tasks (non-blocking)
                  - Wait for next BLE command for commands that require multiple steps (e.g. pairing, or multi-part commands)
                - Ensure main loop remains responsive and non-blocking, even when handling complex commands or background tasks
                - Max of one active background task (e.g. scan) at a time, with new tasks stopping previous ones

*/

#include "Arduino.h"
#include "globals.h"

#if defined(ARDUINO_ARCH_ESP32)
#include <esp_system.h>
#endif



extern bool paired;
extern bool pairingMode;
extern volatile bool anyConnected;
extern BLECharacteristic pStatusChar;

unsigned long bootMillis;

static bool crashDetected = false;
static bool pairingBlinkOn = false;
static unsigned long pairingBlinkMillis = 0;
static bool diagBlinkOn = false;
static unsigned long diagBlinkMillis = 0;
static bool bootDiagSentThisConn = false;
static unsigned long bleNotifEnabledAtMs = 0;

// Command/LED transient state (persistent `firstCommandReceived` becomes
// true after the first *valid* BLE command is received).
bool firstCommandReceived = false;          // visible via globals.h
static uint8_t cmdLedState = 0;             // 0 = none, 1 = yellow, 2 = red
static unsigned long cmdLedUntilMs = 0;     // transient override expiry (ms)

#include "events.h"
#include "sdr_arbiter.h"
#include "tx_power.h"

static void setStatusLed(uint8_t r, uint8_t g, uint8_t b) {
#if defined(ARDUINO_ARCH_ESP32) && defined(RGB_BUILTIN)
  // YD-ESP32-S3 onboard WS2812 on GPIO 48 uses NEO_GRB color order;
  // scale brightness to 25% and swap R<->G so green/yellow/red/blue are true.
  neopixelWrite(RGB_BUILTIN, g / 4, r / 4, b / 4);
#else
  (void)r;
  (void)g;
  (void)b;
#endif
}

// Simple public helper used elsewhere in codebase
void setColor(uint8_t r, uint8_t g, uint8_t b) { setStatusLed(r, g, b); }

static bool wasCrashReset() {
#if defined(ARDUINO_ARCH_ESP32)
  esp_reset_reason_t reason = esp_reset_reason();
  return reason == ESP_RST_PANIC || reason == ESP_RST_WDT || reason == ESP_RST_TASK_WDT || reason == ESP_RST_INT_WDT;
#else
  return false;
#endif
}

// Called by events code to indicate a successful/known command was received.
void indicate_command_success() {
  firstCommandReceived = true;           // persistently show green from now on
  cmdLedState = 1;                       // yellow flash
  cmdLedUntilMs = millis() + 500;       // 500 ms transient
}

// Called by events code to indicate an unknown/invalid command was received.
void indicate_command_failure() {
  // treat failure as a transient red flash; still mark that a command was seen
  firstCommandReceived = true;
  cmdLedState = 2;                       // red flash
  cmdLedUntilMs = millis() + 500;       // 500 ms transient
}

static void updateStatusLed() {
  unsigned long now = millis();

  // Crash always highest priority
  if (crashDetected) {
    setStatusLed(255, 0, 0);
    return;
  }

  // Transient command LED (flashes) override other states while active
  if (cmdLedUntilMs != 0 && now <= cmdLedUntilMs) {
    if (cmdLedState == 1) {         // yellow
      setStatusLed(255, 200, 0);
      return;
    }
    if (cmdLedState == 2) {         // red
      setStatusLed(255, 0, 0);
      return;
    }
  }

  // A WiFi control client connecting counts as "connected" — show steady green,
  // the same indication as a paired BLE (Android) client.
  if (g_wifiClientConnected) {
    g_bootDiagPendingAck = false;
    setStatusLed(0, 128, 0);
    return;
  }

  // Once paired AND connected over BLE, clear boot-diag yellow blink and
  // switch to the normal steady green color.
  if (paired && anyConnected) {
    g_bootDiagPendingAck = false;
    setStatusLed(0, 128, 0);
    return;
  }

  // While waiting to pair/connect after boot diagnostics, flash yellow on the LED
  if (g_bootDiagPendingAck) {
    if ((now - diagBlinkMillis) >= 400) {
      diagBlinkMillis = now;
      diagBlinkOn = !diagBlinkOn;
    }
    setStatusLed(diagBlinkOn ? 255 : 0, diagBlinkOn ? 200 : 0, 0);
    return;
  }

  // After first valid command, show steady green to indicate 'active' state
  if (firstCommandReceived) {
    setStatusLed(0, 128, 0);
    return;
  }

  // Pairing mode (only shown before firstCommandReceived)
  if (pairingMode) {
    if ((now - pairingBlinkMillis) >= 400) {
      pairingBlinkMillis = now;
      pairingBlinkOn = !pairingBlinkOn;
    }
    setStatusLed(0, 0, pairingBlinkOn ? 255 : 0);
    return;
  }

  // Fall back to idle blue
  setStatusLed(0, 0, 255);
}

void setup() {
  Serial.begin(115200);
  Serial.println("SharkOS starting (headless BLE mode)");
  delay(4500);  // Allow USB CDC to enumerate before any heavy init
  Serial.println("SharkOS passed the delay");

  crashDetected = wasCrashReset();
  if (crashDetected) {
    Serial.println("WARNING: Previous boot crashed (WDT/panic detected)");
  }

  // Initialize device (was previously setup) — deviceSetup starts BLE advertising
  deviceSetup();
  Serial.println("main.setup: deviceSetup() returned");

  // Run boot-time radio test on all radios (CC1101x2, LoRa, NFC, nRF24).
  // If any radio fails, LED turns red for 3 seconds.
  bootRadioTest();

  // Ensure advertising is active so previously-paired clients can connect
  BLE.getAdvertising().start(0);  // v4: 0 = advertise indefinitely

  // Initialize BLE command/event subsystem
  events_init();

  // Initialize NoModem SDR radio arbiter & PSRAM cell buffer
  sdr_arbiter_init();

  // Load persisted TX power levels from NVS and apply safe hardware defaults
  tx_power_init();

  // Bring up the hidden WiFi control AP + TCP command server (second control
  // transport alongside BLE). Runs until a client pairs on either transport.
  wifiCtrlSetup();

  // Run full real-world boot diagnostics (CC1101 1->2 & 2->1 RF loopback,
  // LoRa, NFC, IR, ADC, Wi-Fi scan, BLE scan + emulator). Flashes yellow
  // during boot diag and continues flashing yellow until paired.
  hwDiagRunAll(true);

  // Boot time reference
  bootMillis = millis();

  // If already paired, pairingMode remains false and commands accepted
  if (paired) {
    Serial.println("Already paired (auth found)");
  }

  // Apply initial LED state
  updateStatusLed();
}

// Poll BLE characteristic (safe no-op if characteristic is null).
// This ensures commands are picked up even if a client writes without
// triggering a callback in some edge cases.
static void pollBluetoothCommands() {
  if (!pCmdChar) return;
  static String lastVal;
  String v = bleReadValue(pCmdChar);
  if (v.length() > 0 && v != lastVal) {
    lastVal = v;
    bluetooth_receive_command(v);
  }
}

// Poll USB Serial for newline-terminated PC test/diagnostic commands
static void pollSerialCommands() {
  static String serialLineBuf;
  while (Serial.available()) {
    char c = (char)Serial.read();
    if (c == '\n') {
      serialLineBuf.trim();
      if (serialLineBuf.length() > 0) {
        hwDiagHandleSerialCommand(serialLineBuf);
      }
      serialLineBuf = "";
    } else if (c != '\r') {
      if (serialLineBuf.length() < 512) serialLineBuf += c;
    }
  }
}

void loop() {
  // Accept PC serial commands (diag.run, diag.cc1101, sdr.selftest, sdr.scan, etc.)
  pollSerialCommands();

  // Pump NoModem SDR arbiter / cycle scheduler (flush results after restore)
  sdr_scan_tick();
  if (sdr_is_radio_dark()) {
    delay(50);
    return;
  }
  // If connected + paired — exit pairing mode and accept commands.
  if (paired && anyConnected && pairingMode) {
    pairingMode = false;
    Serial.println("Connected + paired — exiting pairing mode");
  }

  // Push cached boot diagnostics automatically once the Bluetooth phone
  // connects and subscribes to pStatusChar notifications (after MTU + CCCD).
  if (!anyConnected) {
    bootDiagSentThisConn = false;
    bleNotifEnabledAtMs = 0;
  } else if (!bootDiagSentThisConn && g_bootDiagDone && g_bootDiagJson.length() > 0 &&
             g_statusNotifyOn) {
    if (bleNotifEnabledAtMs == 0) {
      bleNotifEnabledAtMs = millis();
    } else if (millis() - bleNotifEnabledAtMs >= 300) {
      Serial.println("[HWDiag] Pushing cached boot diag to Bluetooth phone...");
      g_bootDiagPendingAck = false;
      notifyStatus(g_bootDiagJson.c_str());
      bootDiagSentThisConn = true;
    }
  }

  // After 5 seconds: if device has NEVER been paired, enable pairing mode so
  // the app can authenticate. If already paired (NVS), stay in silent reconnect
  // mode so a rebooted board never forces the user to re-pair.
  if (!pairingMode && !paired && (millis() - bootMillis) > 5000 &&
      g_activeTransport != XPORT_WIFI && !g_wifiClientConnected) {
    pairingMode = true;
    Serial.println("Pairing mode enabled (waiting for auth)");
    if (pStatusChar) {
      pStatusChar.setValue(String("pairing:ready"));
      pStatusChar.notify();
    }
  }

  // If connected and paired — listen for BLE commands (both callback and polling)
  if (paired && anyConnected) {
    pollBluetoothCommands();
  }

  // Pump the WiFi control transport (accept client, read command lines)
  wifiCtrlLoop();

  // Auto-restore SharkOS BLE advertising when a timed BLE blast finishes
  ble_emulate_tick();

  // Pump Flipper Zero BLE Central bridge (RX queue & auto-discovery)
  flipperBleTick();

  // Pump Coax Cable Tracer pulsed beacon (non-blocking 100ms ON/OFF)
  coaxBeaconTick();

  // Process one queued BLE event (non-blocking)
  events_process_one();

  // Handle ongoing tasks
  handleOngoingTasks();

  // Update onboard RGB LED status
  updateStatusLed();

  // Periodically log which radios are not working (every 30 seconds)
  {
    static unsigned long lastRadioLogMs = 0;
    if (millis() - lastRadioLogMs > 30000) {
      lastRadioLogMs = millis();
      // Only log CC1101 failures (required hardware).
      // LoRa/NFC/nRF24 are optional and typically not connected on this board.
      if (!radioOk_cc1101_1 || !radioOk_cc1101_2) {
        Serial.print("[RadioStatus] REQUIRED radio failure:");
        if (!radioOk_cc1101_1) Serial.print(" CC1101_1");
        if (!radioOk_cc1101_2) Serial.print(" CC1101_2");
        Serial.println();
      }
    }
  }

  // Main loop idle
  delay(200);
}

