#pragma once

// Bluetooth command keys used by SharkOS firmware.
// These string constants mirror the command keys exposed by the Android app
// (see `android/rust_ui/src/bt/commands.rs`). Use these when comparing
// incoming BLE command identifiers so the firmware and app stay in sync.

#ifndef COMMANDS_H
#define COMMANDS_H

// BLE scanner
static const char CMD_BLE_SCAN_START[] = "ble.scan.start";
static const char CMD_BLE_SCAN_STOP[]  = "ble.scan.stop";

// BLE emulator (advertise/impersonate a target BLE device).
// params: { name: string, service_uuid: string (optional),
//           manufacturer: hex-string (optional), mac: "AA:BB:.." (optional),
//           spoof_mac: bool (optional, default false) }
static const char CMD_BLE_EMULATE_START[] = "ble.emulate.start";
static const char CMD_BLE_EMULATE_STOP[]  = "ble.emulate.stop";
static const char CMD_BLE_BLAST[]         = "ble.blast";

// Multi-band RF & optical jammer / sweep detector
static const char CMD_JAMMER_DETECT_START[] = "jammer.detect.start";
static const char CMD_JAMMER_DETECT_STOP[]  = "jammer.detect.stop";
static const char CMD_JAMMER_DETECT_ONCE[]  = "jammer.detect.once";

// Wi‑Fi scan / sniffer
static const char CMD_WIFI_SCAN_START[]    = "wifi.scan.start";
static const char CMD_WIFI_SCAN_STOP[]     = "wifi.scan.stop";
// visual-only command used by the app; firmware handles it identically to
// a normal Wi‑Fi scan request.
static const char CMD_WIFI_CHANNEL_SCAN[]  = "wifi.channel.scan";
static const char CMD_WIFI_SNIFFER_START[] = "wifi.sniffer.start";
static const char CMD_WIFI_SNIFFER_STOP[]  = "wifi.sniffer.stop";

// Wi‑Fi promiscuous capture (Wireshark-like)
static const char CMD_WIFI_CAPTURE_START[] = "wifi.capture.start";
static const char CMD_WIFI_CAPTURE_STOP[]  = "wifi.capture.stop";

// nRF (2.4GHz)
static const char CMD_NRF_SCAN_START[] = "nrf.scan.start";
static const char CMD_NRF_SCAN_STOP[]  = "nrf.scan.stop";

// Sub‑GHz (CC1101/LoRa)
static const char CMD_SUBGHZ_READ_START[] = "subghz.read.start";
static const char CMD_SUBGHZ_READ_STOP[]  = "subghz.read.stop";
static const char CMD_SUBGHZ_SET_MOD_ONE[] = "subghz.set.mod.one"; // params: { modulation: string }
static const char CMD_SUBGHZ_SET_MOD_TWO[] = "subghz.set.mod.two"; // params: { modulation: string }
static const char CMD_SUBGHZ_SET_TOP_FREQ[] = "subghz.set.top.freq"; // params: { frequency: float }
static const char CMD_SUBGHZ_SET_BOT_FREQ[] = "subghz.set.bot.freq"; // params: { frequency: float }
static const char CMD_SUBGHZ_RECORD_START[] = "subghz.record.start";
static const char CMD_SUBGHZ_RECORD_STOP[]  = "subghz.record.stop";
static const char CMD_SUBGHZ_PLAYBACK_START[] = "subghz.playback.start";
static const char CMD_SUBGHZ_PLAYBACK_STOP[]  = "subghz.playback.stop";
static const char CMD_SUBGHZ_PACKET_SEND[] = "subghz.packet.send";
static const char CMD_SUBGHZ_DISRUPTOR_START[] = "subghz.disruptor.start";
static const char CMD_SUBGHZ_DISRUPTOR_STOP[]  = "subghz.disruptor.stop";
static const char CMD_SUBGHZ_SMART_DISRUPTOR_START[] = "subghz.smart.disruptor.start";
static const char CMD_SUBGHZ_SMART_DISRUPTOR_STOP[]  = "subghz.smart.disruptor.stop";
static const char CMD_SUBGHZ_TEST[]             = "subghz.test"; // connection self-test between radio1 and radio2

// Oscilloscope / ADC
static const char CMD_OSCILLOSCOPE_START[] = "oscilloscope.start";
static const char CMD_OSCILLOSCOPE_STOP[]  = "oscilloscope.stop";

// I2C scanner
static const char CMD_I2C_SCAN_ONCE[]  = "i2c.scan.once";
static const char CMD_I2C_SCAN_START[] = "i2c.scan.start";
static const char CMD_I2C_SCAN_STOP[]  = "i2c.scan.stop";

// NFC polling
static const char CMD_NFC_POLL_START[] = "nfc.poll.start";
static const char CMD_NFC_POLL_STOP[]  = "nfc.poll.stop";

// Sensor streaming (accelerometer / gyro)
static const char CMD_SENSOR_STREAM_START[] = "sensor.stream.start";
static const char CMD_SENSOR_STREAM_STOP[]  = "sensor.stream.stop";

// Cellular / LTE SDR cell-scan
static const char CMD_CELL_SCAN_START[]  = "cell.scan.start";
static const char CMD_CELL_SCAN_STOP[]   = "cell.scan.stop";
static const char CMD_CELL_SCAN_CONFIG[] = "cell.scan.config";
static const char CMD_CELL_SCAN_STATUS[] = "cell.scan.status";
static const char CMD_CELL_UPLINK_SCAN[] = "cell.uplink.scan";
static const char CMD_CELL_SELFTEST[]    = "cell.selftest";
static const char CMD_CELL_XTAL_GET[]    = "cell.xtal.get";
static const char CMD_CELL_LOCK_START[]  = "cell.lock.start";
static const char CMD_CELL_LOCK_STOP[]   = "cell.lock.stop";
static const char CMD_SPECTRUM_START[]   = "spectrum.start";
static const char CMD_SPECTRUM_STOP[]    = "spectrum.stop";
static const char CMD_TX_POWER_SET[]     = "tx.power.set";
static const char CMD_TX_POWER_GET[]     = "tx.power.get";

// SD / Files
static const char CMD_SD_INFO[]   = "sd.info";
static const char CMD_FILES_LIST[] = "files.list"; // optional param: path

// IR receive
static const char CMD_IR_RECV_START[] = "ir.recv.start";
static const char CMD_IR_RECV_STOP[]  = "ir.recv.stop";

// WiFi + MQTT device config (push SSID/password + broker settings to ESP32)
static const char CMD_WIFI_MQTT_CONFIG[] = "wifi.mqtt.config";

// Convenience / control
static const char CMD_LIST_PAIRED_DEVICES[] = "list.paired.devices";
static const char CMD_PAIR_SET[]             = "pair.set"; // params: { pin: string|int }
static const char CMD_BATTERY_INFO[]         = "battery.info";
static const char CMD_STATUS_INFO[]          = "status.info"; // one-shot status snapshot
static const char CMD_STATUS_REPORT_START[]  = "status.reporting.start";
static const char CMD_STATUS_REPORT_STOP[]   = "status.reporting.stop";
static const char CMD_DEVICE_STATUS[]        = "device.status"; // radio/device health check
static const char CMD_DIAG_RUN[]             = "diag.run";      // run full real-world hardware diag
static const char CMD_DIAG_GET[]             = "diag.get";      // return cached boot diag JSON
static const char CMD_SYS_INFO[]             = "sys.info";      // heap, PSRAM, flash, chip, uptime
static const char CMD_SYS_RESTART[]          = "sys.restart";   // clean ESP32 reboot
static const char CMD_SYS_STOP[]             = "sys.stop";      // stop any active background script/scan
static const char CMD_IR_SEND[]              = "ir.send";       // transmit IR frame
static const char CMD_IR_UNIVERSAL[]         = "ir.universal";  // universal remote preset
static const char CMD_NFC_WRITE[]            = "nfc.write";     // write NTAG/MIFARE text
static const char CMD_WAVE_START[]           = "wave.start";    // PWM/tone signal generator
static const char CMD_WAVE_STOP[]            = "wave.stop";     // stop signal generator
static const char CMD_GPIO_READ[]            = "gpio.read";     // read GPIO/button pin states
static const char CMD_BLE_GATT_EXPLORE[]     = "ble.gatt.explore";
static const char CMD_HID_SCRIPT[]           = "hid.script";
static const char CMD_NFC_EMULATE[]          = "nfc.emulate";
static const char CMD_NFC_P2P[]              = "nfc.p2p";
static const char CMD_DHT_READ[]             = "dht.read";
static const char CMD_GPS_READ[]             = "gps.read";
static const char CMD_GPIO_MONITOR_START[]   = "gpio.monitor.start";
static const char CMD_GPIO_MONITOR_STOP[]    = "gpio.monitor.stop";
static const char CMD_FILES_WRITE[]          = "files.write";
static const char CMD_FILES_READ[]           = "files.read";
static const char CMD_FILES_RENAME[]         = "files.rename";
static const char CMD_FILES_DELETE[]         = "files.delete";
static const char CMD_SD_FORMAT[]            = "sd.format";
static const char CMD_SD_FLASH[]             = "sd.flash";
static const char CMD_WIFI_BEACON_SEND[]     = "wifi.beacon.send";
static const char CMD_WIFI_SPOOFER_START[]   = "wifi.spoofer.start";
static const char CMD_WIFI_SPOOFER_STOP[]    = "wifi.spoofer.stop";
static const char CMD_FLIPPER_CONNECT[]      = "flipper.connect";
static const char CMD_FLIPPER_DISCONNECT[]   = "flipper.disconnect";
static const char CMD_SUBGHZ_AUTOLOCK_START[]= "subghz.autolock.start";
static const char CMD_SUBGHZ_AUTOLOCK_STOP[] = "subghz.autolock.stop";
static const char CMD_NFC_DUMP[]             = "nfc.dump";
static const char CMD_NFC_NDEF_WRITE[]       = "nfc.ndef.write";
static const char CMD_NFC_READER_DETECT[]    = "nfc.reader.detect";
static const char CMD_BLE_TRACK_START[]      = "ble.track.start";
static const char CMD_BLE_TRACK_STOP[]       = "ble.track.stop";
static const char CMD_COAX_BEACON_START[]    = "coax.beacon.start";
static const char CMD_COAX_BEACON_STOP[]     = "coax.beacon.stop";
static const char CMD_COAX_BEACON_CONFIG[]   = "coax.beacon.config";
static const char CMD_COAX_BEACON_STATUS[]   = "coax.beacon.status";
static const char CMD_SDR_TX_ARM[]           = "sdr.tx.arm";
static const char CMD_SDR_TX_DISARM[]        = "sdr.tx.disarm";
static const char CMD_SDR_TX_REPLAY[]        = "sdr.tx.replay";
static const char CMD_SDR_TX_TONE[]          = "sdr.tx.tone";
static const char CMD_SDR_TX_STOP[]          = "sdr.tx.stop";
static const char CMD_SDR_TX_STATUS[]        = "sdr.tx.status";

// Array of all command strings (useful for registration / validation)
static const char* const SHARKOS_BT_COMMANDS[] = {
    CMD_BLE_SCAN_START,
    CMD_BLE_SCAN_STOP,
    CMD_BLE_EMULATE_START,
    CMD_BLE_EMULATE_STOP,
    CMD_BLE_BLAST,
    CMD_JAMMER_DETECT_START,
    CMD_JAMMER_DETECT_STOP,
    CMD_JAMMER_DETECT_ONCE,
    CMD_WIFI_SCAN_START,
    CMD_WIFI_SCAN_STOP,
    CMD_WIFI_CHANNEL_SCAN,
    CMD_WIFI_SNIFFER_START,
    CMD_WIFI_SNIFFER_STOP,
    CMD_WIFI_CAPTURE_START,
    CMD_WIFI_CAPTURE_STOP,
    CMD_NRF_SCAN_START,
    CMD_NRF_SCAN_STOP,
    CMD_SUBGHZ_READ_START,
    CMD_SUBGHZ_READ_STOP,
    CMD_SUBGHZ_SET_MOD_ONE,
    CMD_SUBGHZ_SET_MOD_TWO,
    CMD_SUBGHZ_SET_TOP_FREQ,
    CMD_SUBGHZ_SET_BOT_FREQ,
    CMD_SUBGHZ_RECORD_START,
    CMD_SUBGHZ_RECORD_STOP,
    CMD_SUBGHZ_PLAYBACK_START,
    CMD_SUBGHZ_PLAYBACK_STOP,
    CMD_SUBGHZ_PACKET_SEND,
    CMD_SUBGHZ_DISRUPTOR_START,
    CMD_SUBGHZ_DISRUPTOR_STOP,
    CMD_SUBGHZ_SMART_DISRUPTOR_START,
    CMD_SUBGHZ_SMART_DISRUPTOR_STOP,
    CMD_SUBGHZ_TEST,
    CMD_OSCILLOSCOPE_START,
    CMD_OSCILLOSCOPE_STOP,
    CMD_I2C_SCAN_ONCE,
    CMD_I2C_SCAN_START,
    CMD_I2C_SCAN_STOP,
    CMD_NFC_POLL_START,
    CMD_NFC_POLL_STOP,
    CMD_SENSOR_STREAM_START,
    CMD_SENSOR_STREAM_STOP,
    CMD_CELL_SCAN_START,
    CMD_CELL_SCAN_STOP,
    CMD_SD_INFO,
    CMD_FILES_LIST,
    CMD_IR_RECV_START,
    CMD_IR_RECV_STOP,
    CMD_WIFI_MQTT_CONFIG,
    CMD_LIST_PAIRED_DEVICES,
    CMD_PAIR_SET,
    CMD_BATTERY_INFO,
    CMD_STATUS_INFO,
    CMD_STATUS_REPORT_START,
    CMD_STATUS_REPORT_STOP,
    CMD_DEVICE_STATUS,
    CMD_DIAG_RUN,
    CMD_DIAG_GET,
    CMD_SYS_INFO,
    CMD_SYS_RESTART,
    CMD_SYS_STOP,
    CMD_IR_SEND,
    CMD_IR_UNIVERSAL,
    CMD_NFC_WRITE,
    CMD_WAVE_START,
    CMD_WAVE_STOP,
    CMD_GPIO_READ,
    CMD_BLE_GATT_EXPLORE,
    CMD_HID_SCRIPT,
    CMD_NFC_EMULATE,
    CMD_NFC_P2P,
    CMD_DHT_READ,
    CMD_GPS_READ,
    CMD_GPIO_MONITOR_START,
    CMD_GPIO_MONITOR_STOP,
    CMD_FILES_WRITE,
    CMD_FILES_READ,
    CMD_FILES_RENAME,
    CMD_FILES_DELETE,
    CMD_SD_FORMAT,
    CMD_SD_FLASH,
    CMD_WIFI_BEACON_SEND,
    CMD_WIFI_SPOOFER_START,
    CMD_WIFI_SPOOFER_STOP,
    CMD_FLIPPER_CONNECT,
    CMD_FLIPPER_DISCONNECT,
    CMD_SUBGHZ_AUTOLOCK_START,
    CMD_SUBGHZ_AUTOLOCK_STOP,
    CMD_NFC_DUMP,
    CMD_NFC_NDEF_WRITE,
    CMD_NFC_READER_DETECT,
    CMD_BLE_TRACK_START,
    CMD_BLE_TRACK_STOP,
    CMD_COAX_BEACON_START,
    CMD_COAX_BEACON_STOP,
    CMD_COAX_BEACON_CONFIG,
    CMD_COAX_BEACON_STATUS,
    CMD_SDR_TX_ARM,
    CMD_SDR_TX_DISARM,
    CMD_SDR_TX_REPLAY,
    CMD_SDR_TX_TONE,
    CMD_SDR_TX_STOP,
    CMD_SDR_TX_STATUS
};

static const unsigned int SHARKOS_BT_COMMAND_COUNT = sizeof(SHARKOS_BT_COMMANDS) / sizeof(SHARKOS_BT_COMMANDS[0]);

#endif // COMMANDS_H
