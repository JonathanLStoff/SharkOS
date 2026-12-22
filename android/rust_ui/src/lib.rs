#![cfg_attr(
    all(not(debug_assertions), target_os = "windows"),
    windows_subsystem = "windows"
)]
use jni::objects::JObject;
use jni::JNIEnv;
use log::{info, error};
use serde::de;
use std::thread;
use std::time::Duration;
use tauri::Emitter;
use tauri::Manager;
use tauri_plugin_log::{Target, TargetKind};

mod bt;
use crate::bt::ensure_device_available;

// radio/algorithm helpers
mod rf {
    pub mod algorithms;
}

mod wifi_tools;
mod recorder_store;
mod pg_logger;
mod mqtt_publisher;
// Placeholder for sensor data structure
#[derive(Clone, serde::Serialize)]
struct SensorData {
    x: f32,
    y: f32,
    z: f32,
    timestamp: u64,
}

// Cell-scan result (simulated). Will be emitted to the frontend as `cell-scan-result` events.
#[derive(Clone, serde::Serialize)]
struct CellScanResult {
    mcc: u16,
    mnc: u16,
    cid: u64,
    signal_dbm: i32,
    timestamp: u64,
}

/// Helper: obtain JNIEnv + Activity JObject from tao's Android context.
/// Tauri 2 / tao stores the VM+activity in its own CONTEXTS map; ndk-context is never
/// populated by this stack, so we go directly to tao.
fn get_jni_and_activity() -> Result<(jni::JavaVM, JObject<'static>), jni::errors::Error> {
    #[cfg(target_os = "android")]
    {
        let ctx = tauri::tao::platform::android::prelude::main_android_context()
            .ok_or(jni::errors::Error::JniCall(jni::errors::JniError::Unknown))?;
        let vm = unsafe { jni::JavaVM::from_raw(ctx.java_vm.cast()) }?;
        let activity = unsafe { JObject::from_raw(ctx.context_jobject.cast()) };
        return Ok((vm, activity));
    }
    #[cfg(not(target_os = "android"))]
    Err(jni::errors::Error::JniCall(jni::errors::JniError::Unknown))
}
#[tauri::command]
fn run_action(action: &str, macaddy: &str, params: Option<String>) -> Result<String, String> {
    info!("[run_action] Received action: {} mac={} params={:?}", action, macaddy, params);

    // If params were provided, parse to JSON Value and forward to sender.
    let params_json = match params {
        Some(s) => match serde_json::from_str(&s) {
            Ok(v) => Some(v),
            Err(e) => {
                error!("[run_action] invalid params JSON: {:?}", e);
                return Err(format!("invalid_params_json:{:?}", e));
            }
        },
        None => None,
    };

    match crate::bt::sender::send_action(action, macaddy, params_json) {
        Ok(r) => Ok(r),
        Err(e) => Err(e),
    }
}

fn parse_hex_bytes(s: &str) -> Vec<u8> {
    let clean: String = s.chars().filter(|c| c.is_ascii_hexdigit()).collect();
    (0..clean.len() / 2)
        .filter_map(|i| u8::from_str_radix(&clean[i * 2..i * 2 + 2], 16).ok())
        .collect()
}

fn to_hex_string(bytes: &[u8]) -> String {
    bytes.iter().map(|b| format!("{:02X}", b)).collect::<Vec<_>>().join(" ")
}

// Execute real RF analysis & cryptographic algorithms implemented in Rust
#[tauri::command]
fn run_algorithm(name: &str, params: Option<String>) -> Result<String, String> {
    use crate::rf::algorithms;
    info!("[run_algorithm] {} params={:?}", name, params);
    let v: serde_json::Value = params
        .as_deref()
        .and_then(|s| serde_json::from_str(s).ok())
        .unwrap_or(serde_json::json!({}));

    let hex_str = v["hex"].as_str().unwrap_or("");
    let text_str = v["text"].as_str().unwrap_or("");
    let key_str = v["key"].as_str().unwrap_or("");
    let iv_str = v["iv"].as_str().unwrap_or("");
    let shift = v["shift"].as_u64().unwrap_or(3) as u8;

    let bytes = if !hex_str.is_empty() {
        parse_hex_bytes(hex_str)
    } else if !text_str.is_empty() {
        text_str.as_bytes().to_vec()
    } else {
        vec![0xD3, 0x91, 0x53, 0x48, 0x41, 0x52, 0x4B]
    };

    let samples: Vec<f32> = if let Some(arr) = v["samples"].as_array() {
        arr.iter().filter_map(|x| x.as_f64().map(|f| f as f32)).collect()
    } else {
        bytes.iter().map(|&b| ((b as f32) - 128.0) / 128.0).collect()
    };

    let result: Result<String, &'static str> = match name {
        "algo-symbol-timing" => algorithms::symbol_timing_estimator(&samples)
            .map(|r| format!("{:.4} crossings/sample ({} samples)", r, samples.len())),
        "algo-crc-recovery" => algorithms::crc_recovery_stub(&[bytes.clone()])
            .map(|c| format!("CRC-32: 0x{}", c.to_uppercase())),
        "algo-burst-cluster" => {
            let ts: Vec<u64> = (0..bytes.len() as u64).map(|i| i * 35).collect();
            algorithms::burst_clustering(&ts, &[]).map(|n| format!("{} burst cluster(s)", n))
        }
        "algo-entropy" => algorithms::payload_entropy(&bytes)
            .map(|e| format!("{:.3} bits/byte (len={})", e, bytes.len())),
        "algo-fingerprint" => algorithms::protocol_fingerprint(&bytes),
        "algo-fec-recover" => algorithms::fec_recovery_attempt(&bytes)
            .map(|out| format!("Recovered ({}B): {}", out.len(), to_hex_string(&out))),
        "algo-blind-rate" => algorithms::blind_rate_estimate(&samples)
            .map(|rates| format!("Candidate sym/sample: {:?}", rates)),
        "algo-lora-detect" => algorithms::detect_lora_frames(&samples)
            .map(|n| format!("{} LoRa preamble burst(s)", n)),
        "algo-mod-ranker" => algorithms::modulation_ranker(&samples)
            .map(|r| r.iter().map(|(m, s)| format!("{}:{:.2}", m, s)).collect::<Vec<_>>().join("  ")),
        "algo-repeater-detector" => {
            let chunks: Vec<Vec<u8>> = bytes.chunks(4).map(|c| c.to_vec()).collect();
            algorithms::repetition_detector(&[], &chunks)
                .map(|idxs| format!("Repeated 4B block indices: {:?}", idxs))
        }
        "algo-multi-sweep" => {
            let chunks: Vec<Vec<u8>> = bytes.chunks(4).map(|c| c.to_vec()).collect();
            algorithms::multi_sweep_reassembly(chunks)
                .map(|out| format!("Reassembled ({}B): {}", out.len(), to_hex_string(&out)))
        }
        "algo-aes128" => {
            let mut key = [0u8; 16];
            let kb = if key_str.len() == 32 { parse_hex_bytes(key_str) } else { key_str.as_bytes().to_vec() };
            for (i, b) in kb.into_iter().take(16).enumerate() { key[i] = b; }
            let mut padded = bytes.clone();
            while padded.len() % 16 != 0 { padded.push(0); }
            algorithms::aes128_ecb_decrypt(&key, &padded).map(|out| {
                format!("HEX: {} | TXT: {}", to_hex_string(&out), String::from_utf8_lossy(&out))
            })
        }
        "algo-aes256" => {
            let mut key = [0u8; 32];
            let mut iv = [0u8; 16];
            let kb = if key_str.len() == 64 { parse_hex_bytes(key_str) } else { key_str.as_bytes().to_vec() };
            let ib = if iv_str.len() == 32 { parse_hex_bytes(iv_str) } else { iv_str.as_bytes().to_vec() };
            for (i, b) in kb.into_iter().take(32).enumerate() { key[i] = b; }
            for (i, b) in ib.into_iter().take(16).enumerate() { iv[i] = b; }
            let mut padded = bytes.clone();
            while padded.len() % 16 != 0 { padded.push(0); }
            algorithms::aes256_cbc_decrypt(&key, &iv, &padded).map(|out| {
                format!("HEX: {} | TXT: {}", to_hex_string(&out), String::from_utf8_lossy(&out))
            })
        }
        "algo-rc4" => {
            let kb = if key_str.is_empty() { b"shark".to_vec() } else { key_str.as_bytes().to_vec() };
            let out = algorithms::rc4_decrypt(&kb, &bytes);
            Ok(format!("HEX: {} | TXT: {}", to_hex_string(&out), String::from_utf8_lossy(&out)))
        }
        "algo-chacha20" => {
            let mut key = [0u8; 32];
            let mut nonce = [0u8; 12];
            for (i, b) in key_str.bytes().take(32).enumerate() { key[i] = b; }
            for (i, b) in iv_str.bytes().take(12).enumerate() { nonce[i] = b; }
            let out = algorithms::chacha20_decrypt(&key, &nonce, &bytes);
            Ok(format!("HEX: {} | TXT: {}", to_hex_string(&out), String::from_utf8_lossy(&out)))
        }
        "algo-xor" => {
            let kb = if key_str.is_empty() { vec![0xAA] } else { key_str.as_bytes().to_vec() };
            let out = algorithms::xor_cipher(&kb, &bytes);
            Ok(format!("HEX: {} | TXT: {}", to_hex_string(&out), String::from_utf8_lossy(&out)))
        }
        "algo-des" => {
            let mut key = [0u8; 8];
            let kb = if key_str.len() == 16 && key_str.chars().all(|c| c.is_ascii_hexdigit()) {
                parse_hex_bytes(key_str)
            } else {
                key_str.as_bytes().to_vec()
            };
            for (i, b) in kb.into_iter().take(8).enumerate() { key[i] = b; }
            let mut padded = bytes.clone();
            while padded.is_empty() || padded.len() % 8 != 0 { padded.push(0); }
            algorithms::des_decrypt(&key, &padded).map(|out| {
                format!("HEX: {} | TXT: {}", to_hex_string(&out), String::from_utf8_lossy(&out))
            })
        }
        "algo-3des" => {
            let mut key = [0u8; 24];
            let kb = if key_str.len() == 48 && key_str.chars().all(|c| c.is_ascii_hexdigit()) {
                parse_hex_bytes(key_str)
            } else {
                key_str.as_bytes().to_vec()
            };
            for (i, b) in kb.into_iter().take(24).enumerate() { key[i] = b; }
            let mut padded = bytes.clone();
            while padded.is_empty() || padded.len() % 8 != 0 { padded.push(0); }
            algorithms::triple_des_decrypt(&key, &padded).map(|out| {
                format!("HEX: {} | TXT: {}", to_hex_string(&out), String::from_utf8_lossy(&out))
            })
        }
        "algo-blowfish" => {
            let kb = if key_str.is_empty() { b"shark".to_vec() } else { key_str.as_bytes().to_vec() };
            let mut padded = bytes.clone();
            while padded.is_empty() || padded.len() % 8 != 0 { padded.push(0); }
            algorithms::blowfish_decrypt(&kb, &padded).map(|out| {
                format!("HEX: {} | TXT: {}", to_hex_string(&out), String::from_utf8_lossy(&out))
            })
        }
        "algo-caesar" => {
            let src = if text_str.is_empty() { "Khoor VkduNRV" } else { text_str };
            Ok(algorithms::caesar_cipher_decrypt(src, shift))
        }
        "algo-vigenere" => {
            let src = if text_str.is_empty() { "Lohsb" } else { text_str };
            let k = if key_str.is_empty() { "shark" } else { key_str };
            Ok(algorithms::vigenere_cipher_decrypt(src, k))
        }
        _ => Err("unknown_algorithm"),
    };
    result.map_err(|e| e.to_string())
}

#[tauri::command]
fn export_wifi_pcap(app: tauri::AppHandle, frames: Vec<wifi_tools::WifiCapturedFrame>, custom_path: Option<String>) -> Result<String, String> {
    let raw_frames: Vec<Vec<u8>> = frames.iter().map(wifi_tools::frame_meta_to_80211).collect();
    let pcap = wifi_tools::export_pcap(&raw_frames).map_err(|e| e.to_string())?;
    let path = if let Some(p) = custom_path.filter(|s| !s.trim().is_empty()) {
        std::path::PathBuf::from(p)
    } else {
        let dir = app.path().app_cache_dir().map_err(|e| e.to_string())?;
        std::fs::create_dir_all(&dir).map_err(|e| e.to_string())?;
        let ts = std::time::SystemTime::now()
            .duration_since(std::time::UNIX_EPOCH)
            .unwrap_or_default()
            .as_secs();
        dir.join(format!("sharkos_wifi_{}.pcap", ts))
    };
    if let Some(parent) = path.parent() {
        let _ = std::fs::create_dir_all(parent);
    }
    std::fs::write(&path, &pcap).map_err(|e| e.to_string())?;
    Ok(format!("Saved {} frames ({} bytes) -> {}", raw_frames.len(), pcap.len(), path.display()))
}

#[tauri::command]
fn export_wifi_pcap_bytes(frames: Vec<wifi_tools::WifiCapturedFrame>) -> Result<Vec<u8>, String> {
    let raw_frames: Vec<Vec<u8>> = frames.iter().map(wifi_tools::frame_meta_to_80211).collect();
    wifi_tools::export_pcap(&raw_frames).map_err(|e| e.to_string())
}

const MAX_CAPTURE_LOG_BYTES: u64 = 512 * 1024 * 1024;

#[tauri::command]
fn append_capture_log(path: String, lines: Vec<String>) -> Result<u64, String> {
    use std::io::Write;
    let trimmed = path.trim();
    if trimmed.is_empty() {
        return Err("Capture file path is required before recording".into());
    }
    let p = std::path::Path::new(trimmed);
    if let Some(parent) = p.parent() {
        if !parent.as_os_str().is_empty() {
            std::fs::create_dir_all(parent).map_err(|e| e.to_string())?;
        }
    }
    let cur_size = std::fs::metadata(p).map(|m| m.len()).unwrap_or(0);
    if cur_size >= MAX_CAPTURE_LOG_BYTES {
        return Err(format!("512 MB file size limit reached ({} bytes)", cur_size));
    }
    let mut file = std::fs::OpenOptions::new()
        .create(true)
        .append(true)
        .open(p)
        .map_err(|e| e.to_string())?;
    let mut written = cur_size;
    for line in lines {
        let need = line.len() as u64 + 1;
        if written + need > MAX_CAPTURE_LOG_BYTES {
            return Err("512 MB file size limit reached".into());
        }
        writeln!(file, "{}", line).map_err(|e| e.to_string())?;
        written += need;
    }
    Ok(written)
}

#[tauri::command]
fn default_capture_path(app: tauri::AppHandle) -> Result<String, String> {
    let dir = app.path().app_data_dir().map_err(|e| e.to_string())?;
    std::fs::create_dir_all(&dir).map_err(|e| e.to_string())?;
    Ok(dir.join("sharkos_ap_capture.ndjson").display().to_string())
}

#[tauri::command]
fn read_capture_log(path: String, filter: Option<String>, limit: Option<usize>) -> Result<String, String> {
    use std::io::{BufRead, BufReader};
    let trimmed = path.trim();
    if trimmed.is_empty() {
        return Err("Provide a capture file path".into());
    }
    let p = std::path::Path::new(trimmed);
    let file_size = std::fs::metadata(p).map_err(|e| e.to_string())?.len();
    let f = std::fs::File::open(p).map_err(|e| e.to_string())?;
    let reader = BufReader::new(f);
    let needle = filter.unwrap_or_default().trim().to_uppercase();
    let max_items = limit.unwrap_or(200).clamp(1, 1000);
    let mut total_lines = 0usize;
    let mut matches: Vec<serde_json::Value> = Vec::new();
    for line_res in reader.lines() {
        let line = match line_res {
            Ok(l) => l,
            Err(_) => continue,
        };
        if line.trim().is_empty() {
            continue;
        }
        total_lines += 1;
        if !needle.is_empty() && !line.to_uppercase().contains(&needle) {
            continue;
        }
        let val = serde_json::from_str::<serde_json::Value>(&line)
            .unwrap_or_else(|_| serde_json::json!({ "raw": line }));
        if matches.len() >= max_items {
            matches.remove(0);
        }
        matches.push(val);
    }
    Ok(serde_json::json!({
        "file_size": file_size,
        "total_lines": total_lines,
        "matches": matches,
    })
    .to_string())
}

#[tauri::command]
fn analyze_wifi_frames(mode: &str, hex_frames: Vec<String>) -> Result<String, String> {
    let raw: Vec<Vec<u8>> = hex_frames.iter().map(|h| parse_hex_bytes(h)).collect();
    match mode {
        "wpa" => wifi_tools::detect_wpa_handshake(&raw).map_err(|e| e.to_string()),
        "tls" => wifi_tools::collect_tls_metadata(&raw).map_err(|e| e.to_string()),
        _ => Err("unknown_mode".into()),
    }
}

/// Lightweight HTTP/1.1 REST request helper (plain TCP, no external crate needed).
#[tauri::command]
async fn send_http_request(method: String, url: String, body: String) -> Result<String, String> {
    use tokio::io::{AsyncReadExt, AsyncWriteExt};
    let clean = url.trim().trim_start_matches("http://");
    let (host_port, path) = match clean.find('/') {
        Some(idx) => (&clean[..idx], &clean[idx..]),
        None => (clean, "/"),
    };
    let addr = if host_port.contains(':') {
        host_port.to_string()
    } else {
        format!("{}:80", host_port)
    };
    let start = std::time::Instant::now();
    let mut stream = tokio::time::timeout(Duration::from_secs(5), tokio::net::TcpStream::connect(&addr))
        .await
        .map_err(|_| format!("Timeout connecting to {}", addr))?
        .map_err(|e| format!("Connect error: {}", e))?;

    let req = format!(
        "{} {} HTTP/1.1\r\nHost: {}\r\nUser-Agent: SharkOS/1.0\r\nConnection: close\r\nContent-Length: {}\r\n\r\n{}",
        method.to_uppercase(),
        path,
        host_port,
        body.len(),
        body
    );
    stream.write_all(req.as_bytes()).await.map_err(|e| e.to_string())?;
    let mut resp = Vec::new();
    let _ = tokio::time::timeout(Duration::from_secs(5), stream.read_to_end(&mut resp)).await;
    let ms = start.elapsed().as_millis();
    let text = String::from_utf8_lossy(&resp);
    let preview: String = text.chars().take(1500).collect();
    Ok(format!("{} ms · {} bytes\n\n{}", ms, resp.len(), preview))
}

// HTTPS decryption helper command
#[tauri::command]
fn decrypt_https(data_b64: &str, key_b64: &str) -> Result<String, String> {
    // data and key are base64 encoded strings from the frontend
    let data = base64::decode(data_b64).map_err(|e| format!("data decode: {:?}", e))?;
    let key = base64::decode(key_b64).map_err(|e| format!("key decode: {:?}", e))?;
    let out = crate::wifi_tools::decrypt_https_packets(&data, &key);
    Ok(base64::encode(out))
}

#[tauri::command]
fn trigger_bluetooth_connection_screen(macaddy: &str, quiet: Option<bool>) -> Vec<Vec<String>> {
    info!(
        "[trigger_bluetooth_connection_screen] Requesting Bluetooth connection for MAC: {}",
        macaddy
    );
    let (vm, activity) = match get_jni_and_activity() {
        Ok(pair) => pair,
        Err(e) => {
            error!("[trigger_bluetooth_connection_screen] Failed to get JNI/activity: {:?}", e);
            return Vec::new();
        }
    };
    let mut env = vm.attach_current_thread().unwrap();
    info!("[trigger_bluetooth_connection_screen] got env and activity");

    // Request runtime BT permissions first (Android 12+)
    match bt::request_bt_permissions(&mut env, &activity) {
        Ok(true) => info!("[trigger_bluetooth_connection_screen] BT permissions already granted"),
        Ok(false) => {
            info!("[trigger_bluetooth_connection_screen] BT permissions requested – user must grant, then retry");
            return Vec::new(); // return early; front-end should retry after grant
        }
        Err(e) => {
            error!("[trigger_bluetooth_connection_screen] Permission check failed: {:?}", e);
            // continue anyway – maybe older Android
        }
    }

    let mac_opt = if macaddy.is_empty() { None } else { Some(macaddy) };
    let mut output = Vec::new();
    match ensure_device_available(&mut env, &activity, mac_opt, quiet.unwrap_or(false)) {
        Ok(devices) => {
            for device in devices {
                info!("Device: {} - {}", device.name, device.address);
                output.push(vec![
                    device.name,
                    device.address,
                    device.vendor.unwrap_or_else(|| "Unknown".to_string()),
                    device.bonded.to_string(),
                ]);
            }
            output
        }
        Err(e) => {
            error!("Error in Bluetooth connection flow: {:?}", e);
            if env.exception_check().unwrap_or(false) {
                env.exception_describe().ok();
                env.exception_clear().ok();
            }
            Vec::new()
        }
    }
}
// Command macro to start listening
#[tauri::command]
fn start_sensor_listener(window: tauri::Window) -> Result<bool, String> {
    #[cfg(target_os = "android")]
    {
        let _ = window;
        let (vm, activity) = get_jni_and_activity().map_err(|e| format!("JNI init: {:?}", e))?;
        let mut env = vm.attach_current_thread().map_err(|e| format!("attach: {:?}", e))?;
        let ok = env
            .call_method(&activity, "startSensorListener", "()Z", &[])
            .map_err(|e| {
                if env.exception_check().unwrap_or(false) {
                    env.exception_describe().ok();
                    env.exception_clear().ok();
                }
                format!("startSensorListener call failed: {:?}", e)
            })?
            .z()
            .map_err(|e| format!("startSensorListener bool: {:?}", e))?;
        if ok {
            return Ok(true);
        }
        return Err("Accelerometer unavailable".to_string());
    }

    #[cfg(not(target_os = "android"))]
    {
        let window_clone = window.clone();
        thread::spawn(move || {
            let mut x: f32 = 0.0;
            loop {
                x += 0.1_f32;
                let data = SensorData {
                    x: x.sin(),
                    y: (x * 0.5_f32).cos(),
                    z: 9.81,
                    timestamp: std::time::SystemTime::now()
                        .duration_since(std::time::UNIX_EPOCH)
                        .unwrap_or_default()
                        .as_millis() as u64,
                };
                if window_clone.emit("sensor-update", &data).is_err() {
                    break;
                }
                thread::sleep(Duration::from_millis(100));
            }
        });
        Ok(true)
    }
}

#[tauri::command]
fn stop_sensor_listener() -> Result<bool, String> {
    #[cfg(target_os = "android")]
    {
        let (vm, activity) = get_jni_and_activity().map_err(|e| format!("JNI init: {:?}", e))?;
        let mut env = vm.attach_current_thread().map_err(|e| format!("attach: {:?}", e))?;
        let ok = env
            .call_method(&activity, "stopSensorListener", "()Z", &[])
            .map_err(|e| {
                if env.exception_check().unwrap_or(false) {
                    env.exception_describe().ok();
                    env.exception_clear().ok();
                }
                format!("stopSensorListener call failed: {:?}", e)
            })?
            .z()
            .map_err(|e| format!("stopSensorListener bool: {:?}", e))?;
        return Ok(ok);
    }

    #[cfg(not(target_os = "android"))]
    Ok(true)
}

#[tauri::command]
fn cell_scan_start(window: tauri::Window) -> Result<String, String> {
    #[cfg(target_os = "android")]
    {
        let (vm, activity) = get_jni_and_activity().map_err(|e| format!("JNI init: {:?}", e))?;
        let mut env = vm.attach_current_thread().map_err(|e| format!("attach: {:?}", e))?;
        let jstr = env
            .call_method(&activity, "cellScanStart", "()Ljava/lang/String;", &[])
            .map_err(|e| {
                if env.exception_check().unwrap_or(false) {
                    env.exception_describe().ok();
                    env.exception_clear().ok();
                }
                format!("cellScanStart call failed: {:?}", e)
            })?
            .l()
            .map_err(|e| format!("cellScanStart obj: {:?}", e))?;
        let json_str: String = env
            .get_string(&jni::objects::JString::from(jstr))
            .map_err(|e| format!("cellScanStart string: {:?}", e))?
            .into();

        if let Ok(parsed) = serde_json::from_str::<serde_json::Value>(&json_str) {
            if parsed.get("ok").and_then(|v| v.as_bool()).unwrap_or(false) {
                if let Some(cells) = parsed.get("cells").and_then(|v| v.as_array()) {
                    for c in cells {
                        let res = CellScanResult {
                            mcc: c.get("mcc").and_then(|v| v.as_u64()).unwrap_or(0) as u16,
                            mnc: c.get("mnc").and_then(|v| v.as_u64()).unwrap_or(0) as u16,
                            cid: c.get("cid").and_then(|v| v.as_u64()).unwrap_or(0),
                            signal_dbm: c.get("signal_dbm").and_then(|v| v.as_i64()).unwrap_or(-999) as i32,
                            timestamp: c.get("timestamp").and_then(|v| v.as_u64()).unwrap_or(0),
                        };
                        let _ = window.emit("cell-scan-result", &res);
                    }
                }
                let _ = window.emit("cell-scan-status", &"ok");
            } else {
                let err_msg = parsed.get("error").and_then(|v| v.as_str()).unwrap_or("error");
                let _ = window.emit("cell-scan-status", &err_msg);
            }
        }
        return Ok(json_str);
    }

    #[cfg(not(target_os = "android"))]
    {
        let _ = window.emit("cell-scan-status", &"unavailable");
        Err("cell_scan_requires_android_telephony".to_string())
    }
}

#[tauri::command]
fn request_permissions() -> Result<bool, String> {
    info!("[request_permissions] Requesting all BT permissions via JNI");
    let (vm, activity) = get_jni_and_activity().map_err(|e| format!("JNI init: {:?}", e))?;
    let mut env = vm.attach_current_thread().map_err(|e| format!("attach: {:?}", e))?;
    bt::request_bt_permissions(&mut env, &activity).map_err(|e| format!("perm req: {:?}", e))
}

#[tauri::command]
fn resolve_mac_vendor(mac: String) -> Option<serde_json::Value> {
    use std::str::FromStr;
    let parsed = macaddr_ouidb::MacAddress::from_str(mac.trim()).ok()?;
    let db = macaddr_ouidb::oui_db();
    let entry = db.lookup_mac(parsed)?;
    Some(serde_json::json!({
        "vendor": entry.name(),
        "region": entry.country_or_region_code(),
        "prefix": entry.prefix_hex(),
        "universal": parsed.is_universal(),
    }))
}

#[tauri::command]
fn resolve_mac_vendors_batch(macs: Vec<String>) -> std::collections::HashMap<String, String> {
    use std::str::FromStr;
    let db = macaddr_ouidb::oui_db();
    let mut out = std::collections::HashMap::new();
    for raw in macs {
        let key = raw.trim().to_uppercase();
        if key.is_empty() {
            continue;
        }
        if let Ok(parsed) = macaddr_ouidb::MacAddress::from_str(&key) {
            if parsed.is_universal() {
                if let Some(entry) = db.lookup_mac(parsed) {
                    out.insert(key, entry.name().to_string());
                }
            }
        }
    }
    out
}

#[tauri::command]
fn sniffer_session_append(entries: Vec<recorder_store::SnifferPacketInput>) -> Result<recorder_store::SnifferSessionStats, String> {
    recorder_store::append_packets(entries)
}

#[tauri::command]
fn sniffer_session_page(offset: i64, limit: i64, min_rssi: i64, min_len: i64) -> Result<recorder_store::SnifferPage, String> {
    recorder_store::page_packets(offset, limit, min_rssi, min_len)
}

#[tauri::command]
fn sniffer_session_get(id: i64) -> Result<Option<recorder_store::SnifferRecord>, String> {
    recorder_store::get_packet(id)
}

#[tauri::command]
fn sniffer_session_clear() -> Result<(), String> {
    recorder_store::clear_packets()
}

#[tauri::command]
fn sniffer_session_export_csv(path: &str, min_rssi: i64, min_len: i64) -> Result<recorder_store::SnifferSessionStats, String> {
    recorder_store::export_packets_csv(path, min_rssi, min_len)
}

#[tauri::command]
fn sniffer_session_stats() -> Result<recorder_store::SnifferSessionStats, String> {
    recorder_store::session_stats()
}

/// Connect to a PostgreSQL server and create the three signal tables.
/// Called from the Settings menu when the user saves PG credentials.
#[tauri::command]
async fn set_pg_settings(
    host: String,
    port: u16,
    database: String,
    username: String,
    password: String,
) -> Result<String, String> {
    pg_logger::connect(&host, port, &database, &username, &password).await?;
    Ok(format!("Connected to PostgreSQL at {host}:{port}/{database}"))
}

/// Connect to an MQTT broker.
/// Called from the Settings menu when the user saves MQTT credentials.
#[tauri::command]
async fn set_mqtt_settings(
    host: String,
    port: u16,
    username: String,
    password: String,
    client_id: String,
) -> Result<String, String> {
    let user = if username.is_empty() { None } else { Some(username.as_str()) };
    let pass = if password.is_empty() { None } else { Some(password.as_str()) };
    let cid = if client_id.is_empty() { "sharkos" } else { &client_id };
    mqtt_publisher::connect(&host, port, cid, user, pass).await?;
    Ok(format!("Connected to MQTT broker at {host}:{port}"))
}

/// Log a captured signal to PostgreSQL and publish it to MQTT.
/// `signal_type` is one of "wifi", "subghz", or "bluetooth".
/// `signal_json` is a JSON string whose fields depend on the type:
///   wifi     – frequency_mhz, channel, rssi, ssid, extra, payload_b64
///   subghz   – frequency_mhz, modulation, rssi, data_length, raw_data, module_id
///   bluetooth– frequency_mhz, channel, rssi, device_name, extra, payload_b64
#[tauri::command]
async fn log_signal_external(signal_type: String, signal_json: String) -> Result<(), String> {
    // Parse JSON – if it fails just silently drop (non-critical path)
    let v: serde_json::Value = match serde_json::from_str(&signal_json) {
        Ok(v) => v,
        Err(_) => return Ok(()),
    };

    let freq      = v["frequency_mhz"].as_f64().unwrap_or(0.0);
    let rssi      = v["rssi"].as_i64().unwrap_or(0) as i32;

    match signal_type.as_str() {
        "wifi" => {
            let channel     = v["channel"].as_i64().unwrap_or(0) as i32;
            let ssid        = v["ssid"].as_str().unwrap_or("");
            let extra       = v["extra"].as_str().unwrap_or("");
            let payload_b64 = v["payload_b64"].as_str().unwrap_or("");
            let _ = pg_logger::log_wifi(freq, channel, rssi, ssid, extra, payload_b64).await;
            let _ = mqtt_publisher::publish("sharkos/wifi/packets", &signal_json).await;
        }
        "subghz" => {
            let modulation  = v["modulation"].as_str().unwrap_or("unknown");
            let data_length = v["data_length"].as_i64().unwrap_or(0) as i32;
            let raw_data    = v["raw_data"].as_str().unwrap_or("");
            let module_id   = v["module_id"].as_i64().unwrap_or(0) as i32;
            let _ = pg_logger::log_subghz(freq, modulation, rssi, data_length, raw_data, module_id).await;
            let _ = mqtt_publisher::publish("sharkos/subghz/packets", &signal_json).await;
        }
        "bluetooth" => {
            let channel     = v["channel"].as_i64().unwrap_or(0) as i32;
            let device_name = v["device_name"].as_str().unwrap_or("");
            let extra       = v["extra"].as_str().unwrap_or("");
            let payload_b64 = v["payload_b64"].as_str().unwrap_or("");
            let _ = pg_logger::log_bluetooth(freq, channel, rssi, device_name, extra, payload_b64).await;
            let _ = mqtt_publisher::publish("sharkos/bluetooth/packets", &signal_json).await;
        }
        _ => {}
    }
    Ok(())
}

#[cfg_attr(mobile, tauri::mobile_entry_point)]
pub fn run() {
    // Ensure the global BT command table is populated at startup
    crate::bt::commands::init_bt_commands();

    info!("Starting Rust UI application");
    tauri::Builder::default()
        .setup(|app| {
            // initialize BT listener on startup so it can accept appended signals
            crate::bt::listener::init(&app.handle());
            match app.path().app_cache_dir() {
                Ok(cache_dir) => {
                    let recorder_dir = cache_dir.join("sniffer-session");
                    if let Err(err) = crate::recorder_store::init_session_store(recorder_dir) {
                        error!("failed to initialize recorder store: {}", err);
                    }
                }
                Err(err) => {
                    error!("failed to resolve app cache dir for recorder store: {}", err);
                }
            }
            Ok(())
        })
        .plugin(tauri_plugin_dialog::init())
        .plugin(tauri_plugin_fs::init())
        .plugin(
            tauri_plugin_log::Builder::new()
                .level(tauri_plugin_log::log::LevelFilter::Info)
                .build(),
        )
        .plugin(tauri_plugin_shell::init())
        .invoke_handler(tauri::generate_handler![
            start_sensor_listener,
            stop_sensor_listener,
            cell_scan_start,
            resolve_mac_vendor,
            resolve_mac_vendors_batch,
            trigger_bluetooth_connection_screen,
            request_permissions,
            run_action,
            run_algorithm,
            export_wifi_pcap,
            export_wifi_pcap_bytes,
            append_capture_log,
            read_capture_log,
            default_capture_path,
            analyze_wifi_frames,
            send_http_request,
            decrypt_https,
            sniffer_session_append,
            sniffer_session_page,
            sniffer_session_get,
            sniffer_session_clear,
            sniffer_session_export_csv,
            sniffer_session_stats,
            crate::bt::listener::bt_listener_append,
            set_pg_settings,
            set_mqtt_settings,
            log_signal_external,
        ])
        .run(tauri::generate_context!())
        .expect("error while running tauri application");
}
