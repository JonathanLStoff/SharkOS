use std::collections::HashMap;
use std::sync::OnceLock;

/// Global, read-only map of Bluetooth control commands the host can send to the
/// embedded device. Populated once at startup and exposed as `BT_COMMANDS`.
///
/// Each entry maps a short command key to a human-readable description and
/// the parameters the device-side implementation accepts. Keys focus on
/// long-running data-gathering/scan routines (start/stop) and one-shot
/// information queries used by the UI.
pub static BT_COMMANDS: OnceLock<HashMap<String, String>> = OnceLock::new();

fn make_bt_command_map() -> HashMap<String, String> {
    let mut m = HashMap::new();

    // BLE scanner (based on main/blescanner.ino)
    m.insert(
        "ble.scan.start".into(),
        "Start BLE advertisement scan. Params: { duration_seconds: int (default 5), active: bool (default true), name_filter: string (optional), rssi_threshold: int (optional) }".into(),
    );
    m.insert(
        "ble.scan.stop".into(),
        "Stop BLE scanning immediately. No params.".into(),
    );

    // Wi‑Fi network scanner (based on wifi-scanning.ino)
    m.insert(
        "wifi.scan.start".into(),
        "Start Wi‑Fi network scan. Params: { duration_seconds: int (device-dependent), channel: int (optional), passive: bool (optional), ssid_filter: string (optional) }".into(),
    );
    m.insert(
        "wifi.scan.stop".into(),
        "Stop any ongoing Wi‑Fi scan. No params.".into(),
    );
    // channel-scanning is just a visual variant of a normal Wi‑Fi scan; the
    // firmware treats it identically but the UI plots results by channel/freq.
    m.insert(
        "wifi.channel.scan".into(),
        "Start Wi‑Fi channel scan (same as wifi.scan.start). No extra params.".into(),
    );

    // Wi‑Fi packet sniffer / promiscuous mode (based on packet-analyzer.ino)
    m.insert(
        "wifi.sniffer.start".into(),
        "Start Wi‑Fi promiscuous packet capture. Params: { channel: int | 'hop', hop_interval_ms: int (if hop), filter: ['mgmt','data','ctrl'] (optional), max_packets: int (optional) }".into(),
    );
    m.insert(
        "wifi.sniffer.stop".into(),
        "Stop Wi‑Fi packet sniffer and flush/send collected data. No params.".into(),
    );

    // Wi‑Fi Wireshark-style capture (promiscuous frame metadata)
    m.insert(
        "wifi.capture.start".into(),
        "Start Wireshark-like frame capture. Streams frame metadata (src, dst, proto, len) over BLE. Params: { channel: int (1-13, default 1), filter: string (optional) }".into(),
    );
    m.insert(
        "wifi.capture.stop".into(),
        "Stop Wireshark capture. No params.".into(),
    );

    // nRF (2.4GHz) scanner / analyzer (based on nrf-scanner.ino / nrf-tools.ino)
    m.insert(
        "nrf.scan.start".into(),
        "Start nRF/2.4GHz channel scan. Params: { channel_start: int, channel_end: int, samples_per_channel: int (optional), dwell_ms: int (optional) }".into(),
    );
    m.insert(
        "nrf.scan.stop".into(),
        "Stop nRF scanning and return aggregated results. No params.".into(),
    );

    // Sub‑GHz receiver / CC1101 read (based on subghz_control.ino)
    m.insert(
        "subghz.read.start".into(),
        "Start sub‑GHz receiver (CC1101/LoRa). Params: { frequency_khz: int, modulation: string (eg. 'OOK','FSK','LoRa'), bandwidth_khz: int (optional), sample_rate: int (optional) }".into(),
    );
    m.insert(
        "subghz.read.stop".into(),
        "Stop sub‑GHz receiver. No params.".into(),
    );

    // Additional sub‑GHz UI actions (record/playback/packet send/disruptor)
    m.insert(
        "subghz.record.start".into(),
        "Begin recording raw sub‑GHz samples to local buffer. Params: { duration_ms: int (optional) }".into(),
    );
    m.insert(
        "subghz.record.stop".into(),
        "Stop recording and save buffer. No params.".into(),
    );
    m.insert(
        "subghz.playback.start".into(),
        "Play back a recorded sub‑GHz sample. Params: { id: int (recording id), repeats: int (optional) }".into(),
    );
    m.insert(
        "subghz.playback.stop".into(),
        "Stop playback. No params.".into(),
    );
    m.insert(
        "subghz.packet.send".into(),
        "Send a custom sub‑GHz packet. Params: { frequency_khz: int, modulation: string, payload: string }".into(),
    );
    m.insert(
        "subghz.disruptor.start".into(),
        "Start continuous noise/jamming on given frequency. Params: { radio1: { freq: number, mod: string, power: 0|1|2 }, radio2: { freq: number, mod: string, power: 0|1|2 } | null }. Response: { disruptor_status: { radio1: bool, radio2: bool } }".into(),
    );
    m.insert(
        "subghz.disruptor.stop".into(),
        "Stop disruptor. No params.".into(),
    );
    m.insert(
        "subghz.smart.disruptor.start".into(),
        "Start smart disruptor: first run uses both radios to scan range and saves best freq to NVS; subsequent runs use radio1 to disrupt saved freq while radio2 spectrum-scans and streams results. Params: { duration: int, unit: 'sec'|'min', rssi_floor: int, start_freq: float (default 400), stop_freq: float (default 450), radio1: { power: 0|1|2 }, radio2: { power: 0|1|2 } }. Response: { smart_disruptor_status: { radio1: bool, radio2: bool, detected: int, first_run: bool, best_freq: float } }".into(),
    );
    m.insert(
        "subghz.smart.disruptor.stop".into(),
        "Stop smart disruptor. No params.".into(),
    );
    m.insert(
        "subghz.test".into(),
        "Perform self-test between CC1101 radio1 and radio2 at 433MHz. No params.".into(),
    );
    m.insert(
        "device.status".into(),
        "Get device/radio health status. No params. Returns JSON with radio status, BLE state, uptime.".into(),
    );

    // Oscilloscope / analog sampling (based on oscilloscope.ino)
    m.insert(
        "oscilloscope.start".into(),
        "Start ADC sampling stream. Params: { pin: int (ADC pin), sample_rate_hz: int, buffer_size: int (samples), trigger: object (optional) }".into(),
    );
    m.insert(
        "oscilloscope.stop".into(),
        "Stop ADC sampling/oscilloscope stream. No params.".into(),
    );

    // I2C periodic scanner (based on i2c-scanner.ino)
    m.insert(
        "i2c.scan.once".into(),
        "Perform a single I2C bus scan. Params: { sda_pin: int (optional), scl_pin: int (optional), address_start: int (optional), address_end: int (optional) }".into(),
    );
    m.insert(
        "i2c.scan.start".into(),
        "Begin periodic I2C scanning. Params: { interval_ms: int, address_range: [start,end] (optional) }".into(),
    );
    m.insert(
        "i2c.scan.stop".into(),
        "Stop periodic I2C scanning. No params.".into(),
    );

    // NFC polling (based on nfc-menu.ino)
    m.insert(
        "nfc.poll.start".into(),
        "Start polling for NFC tags. Params: { poll_interval_ms: int (optional) }".into(),
    );
    m.insert(
        "nfc.poll.stop".into(),
        "Stop NFC polling. No params.".into(),
    );

    // Sensor (accelerometer/gyroscope) streaming (matches 'start_sensor_listener' command)
    m.insert(
        "sensor.stream.start".into(),
        "Start sensor (accelerometer/gyro) streaming to host. Params: { sample_rate_hz: int (optional), sensors: ['accel','gyro','mag'] (optional) }".into(),
    );
    m.insert(
        "sensor.stream.stop".into(),
        "Stop sensor streaming. No params.".into(),
    );

    // Cell / cellular scan (if device supports it) — keep generic
    m.insert(
        "cell.scan.start".into(),
        "Start on-device NoModem LTE SDR cell scan. Params: { scope: 'single'|'selected'|'all', bands: [int], window_s: int (5-120, default 30), cycle: bool (default false), gap_s: int (0-600, default 0) }".into(),
    );
    m.insert(
        "cell.scan.stop".into(),
        "Stop LTE SDR cell scan cycle at the end of the current window. No params.".into(),
    );
    m.insert(
        "cell.scan.config".into(),
        "Persist default LTE SDR cell scan settings in NVS. Params: { scope: 'single'|'selected'|'all', bands: [int], window_s: int }".into(),
    );
    m.insert(
        "cell.scan.status".into(),
        "Query LTE SDR cell scan phase, buffered cell count, last scan epoch, and crystal correction. No params.".into(),
    );
    m.insert(
        "cell.uplink.scan".into(),
        "Sweep an LTE uplink band (2, 7, 25, or 30) via raw I/Q RMS power to detect nearby uplink bursts. Params: { band: int (default 30) }".into(),
    );
    m.insert(
        "cell.selftest".into(),
        "Run NoModem synthetic LTE cell-search self-test (30 cells + 10 noise bursts) on core 1 through the radio arbiter. No params.".into(),
    );
    m.insert(
        "cell.xtal.get".into(),
        "Read stored board crystal frequency correction (ppb) from NVS. No params.".into(),
    );
    m.insert(
        "cell.lock.start".into(),
        "Start bounded LTE cell signal meter on a target frequency. Params: { mhz: float, pci: int (optional), window_s: int (default 20) }".into(),
    );
    m.insert(
        "cell.lock.stop".into(),
        "Stop active LTE signal meter at the end of the current burst. No params.".into(),
    );
    m.insert(
        "spectrum.start".into(),
        "Run raw SDR power-vs-frequency sweep (relative dBFS) through the radio arbiter. Params: { f_start: int (default 2400), f_stop: int (default 2484), step: int (default 4) }".into(),
    );
    m.insert(
        "spectrum.stop".into(),
        "Stop active SDR spectrum sweep. No params.".into(),
    );
    m.insert(
        "tx.power.set".into(),
        "Set and persist TX power for a radio. Params: { radio: 'cc1101_1'|'cc1101_2'|'lora'|'wifi'|'ble'|'nrf24', value: int }".into(),
    );
    m.insert(
        "tx.power.get".into(),
        "Get persisted TX power levels for all radios. No params.".into(),
    );
    m.insert(
        "coax.beacon.start".into(),
        "Start coax beacon transmit mode. Params: optional config.".into(),
    );
    m.insert(
        "coax.beacon.stop".into(),
        "Stop coax beacon transmit mode. No params.".into(),
    );
    m.insert(
        "coax.beacon.config".into(),
        "Configure coax beacon parameters.".into(),
    );
    m.insert(
        "coax.beacon.status".into(),
        "Query coax beacon status. No params.".into(),
    );

    // SD / filesystem info and listings (based on files-menu.ino / sd-info.ino)
    m.insert(
        "sd.info".into(),
        "Return SD card stats once. No params.".into(),
    );
    m.insert(
        "files.list".into(),
        "Return a listing of files on SD (path param optional). Params: { path: string (optional) }".into(),
    );

    // IR receive (one-shot or continuous capture)
    m.insert(
        "ir.recv.start".into(),
        "Begin IR receive/capture mode. Params: { timeout_ms: int (optional) }".into(),
    );
    m.insert(
        "ir.recv.stop".into(),
        "Stop IR receive/capture. No params.".into(),
    );

    // Convenience / control commands
    m.insert(
        "list.paired.devices".into(),
        "Return list of currently paired/bonded Bluetooth devices. No params.".into(),
    );
    m.insert(
        "battery.info".into(),
        "Return current battery percentage / state. No params.".into(),
    );
    m.insert(
        "status.info".into(),
        "Return a single status snapshot (battery, uptime, connected modules). No params.".into(),
    );
    m.insert(
        "status.reporting.start".into(),
        "Begin periodic status reporting (battery, uptime, memory). Params: { interval_ms: int (default 5000) }".into(),
    );
    m.insert(
        "status.reporting.stop".into(),
        "Stop periodic status reporting. No params.".into(),
    );
    m.insert(
        "wifi.mqtt.config".into(),
        "Push WiFi + MQTT broker credentials to the ESP32. Params: { ssid, wifi_password, mqtt_host, mqtt_port, mqtt_username, mqtt_password }".into(),
    );
    m.insert("diag.run".into(), "Run full real-world hardware diagnostics.".into());
    m.insert("diag.get".into(), "Return cached boot diagnostics JSON.".into());
    m.insert("sys.info".into(), "Return heap, PSRAM, flash, chip, and uptime telemetry.".into());
    m.insert("sys.restart".into(), "Reboot the ESP32-S3 cleanly.".into());
    m.insert("sys.stop".into(), "Stop any active background scan, spoofer, or generator.".into());
    m.insert("ir.send".into(), "Transmit an IR frame. Params: { proto, addr, cmd }".into());
    m.insert("ir.universal".into(), "Send universal TV power/mute/volume IR preset. Params: { preset }".into());
    m.insert("nfc.write".into(), "Write text/hex payload to NTAG/MIFARE tag. Params: { text }".into());
    m.insert("wave.start".into(), "Start PWM/tone signal generator on WAVE_OUT_PIN. Params: { freq_hz }".into());
    m.insert("wave.stop".into(), "Stop signal generator output.".into());
    m.insert("gpio.read".into(), "Read GPIO/button pin states.".into());
    m.insert("ble.emulate.start".into(), "Start BLE device advertisement emulation.".into());
    m.insert("ble.emulate.stop".into(), "Stop BLE emulation and restore SharkOS advertisement.".into());
    m.insert("ble.blast".into(), "Transmit raw connectionless BLE advertisement blast (e.g. fan/light remote).".into());
    m.insert("jammer.detect.start".into(), "Start continuous multi-band RF & optical jammer/sweep detector.".into());
    m.insert("jammer.detect.stop".into(), "Stop continuous jammer detector.".into());
    m.insert("jammer.detect.once".into(), "Run single-pass multi-band jammer/sweep check.".into());
    m.insert("ble.gatt.explore".into(), "Connect to target BLE MAC and list GATT services/characteristics.".into());
    m.insert("hid.script".into(), "Run USB/BLE HID macro or DuckyScript.".into());
    m.insert("nfc.emulate".into(), "Emulate ISO14443A UID using PN532 target mode.".into());
    m.insert("nfc.p2p".into(), "Send/receive PN532 NFC P2P DEP message.".into());
    m.insert("dht.read".into(), "Read DHT11 temperature & humidity on configured GPIO.".into());
    m.insert("gps.read".into(), "Read NMEA GPS fix/lat/lon/alt over UART1.".into());
    m.insert("gpio.monitor.start".into(), "Start live GPIO button/pin edge monitor.".into());
    m.insert("gpio.monitor.stop".into(), "Stop live GPIO button monitor.".into());
    m.insert("files.write".into(), "Write text file to ESP32 storage.".into());
    m.insert("files.read".into(), "Read text file from ESP32 storage.".into());
    m.insert("files.rename".into(), "Rename file on ESP32 storage.".into());
    m.insert("files.delete".into(), "Delete file on ESP32 storage.".into());
    m.insert("sd.format".into(), "Format storage partition (requires confirm:true).".into());
    m.insert("sd.flash".into(), "Flash .bin firmware from storage via OTA Update (requires confirm:true).".into());
    m.insert("pair.set".into(), "Authenticate BLE session with 4-digit PIN. Params: { pin }".into());
    m.insert("subghz.set.mod.one".into(), "Set Radio 1 modulation. Params: { modulation }".into());
    m.insert("subghz.set.mod.two".into(), "Set Radio 2 modulation. Params: { modulation }".into());
    m.insert("subghz.set.top.freq".into(), "Set top sweep frequency MHz. Params: { frequency }".into());
    m.insert("subghz.set.bot.freq".into(), "Set bottom sweep frequency MHz. Params: { frequency }".into());
    m.insert("wifi.beacon.send".into(), "Transmit IEEE 802.11 custom SSID test beacon frame.".into());
    m.insert("wifi.spoofer.start".into(), "Start periodic Wi-Fi SSID beacon broadcaster.".into());
    m.insert("wifi.spoofer.stop".into(), "Stop periodic Wi-Fi SSID beacon broadcaster.".into());
    m.insert("flipper.connect".into(), "Connect ESP32 BLE Central to Flipper Zero SharkFAP app.".into());
    m.insert("flipper.disconnect".into(), "Disconnect Flipper Zero SharkFAP BLE link.".into());
    m.insert("subghz.autolock.start".into(), "Start Auto-Lock frequency analyzer & signal capture.".into());
    m.insert("subghz.autolock.stop".into(), "Stop Auto-Lock frequency analyzer.".into());
    m.insert("nfc.dump".into(), "Dump MIFARE/NTAG sectors/pages and EMV contactless PPSE/AID.".into());
    m.insert("nfc.ndef.write".into(), "Write Text, URL, Wi-Fi, or vCard NDEF TLV record to NTAG.".into());
    m.insert("nfc.reader.detect".into(), "Probe for nearby 13.56 MHz NFC reader field & APDUs.".into());
    m.insert("ble.track.start".into(), "Start live RSSI Geiger/Radar tracker for target BLE MAC.".into());
    m.insert("ble.track.stop".into(), "Stop BLE RSSI Geiger/Radar tracker.".into());
    m.insert("sdr.tx.arm".into(), "Arm SDR TX session with explicit frequency allowlist. Params: { token, freq_allow: [float] }".into());
    m.insert("sdr.tx.disarm".into(), "Disarm SDR TX session and clear allowlist. No params.".into());
    m.insert("sdr.tx.replay".into(), "Replay stored I/Q capture through TX interlock. Params: { capture_id, freq, power, duration_s }".into());
    m.insert("sdr.tx.tone".into(), "Emit bounded test tone through TX interlock. Params: { freq, power, duration_s }".into());
    m.insert("sdr.tx.stop".into(), "Abort any active SDR TX window immediately. No params.".into());
    m.insert("sdr.tx.status".into(), "Query SDR TX interlock state, allowlist, caps, and last TX/reject. No params.".into());

    m
}

/// Initialize the global `BT_COMMANDS` map. Safe to call multiple times.
pub fn init_bt_commands() -> &'static HashMap<String, String> {
    BT_COMMANDS.get_or_init(make_bt_command_map)
}

/// Getter for the global commands map (returns a static reference).
pub fn bt_command_map() -> &'static HashMap<String, String> {
    init_bt_commands()
}
