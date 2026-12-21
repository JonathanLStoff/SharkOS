// Wi-Fi capture export (standard libpcap IEEE 802.11), EAPOL handshake
// detection, TLS ClientHello SNI metadata parsing, and AES-128-CBC TLS helper.

use aes::cipher::{
    generic_array::{typenum::U16, GenericArray},
    BlockDecrypt, KeyInit,
};
use aes::Aes128;
use serde::{Deserialize, Serialize};

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct WifiCapturedFrame {
    pub t: u64,
    pub src: String,
    pub dst: String,
    pub proto: String,
    pub sub: u8,
    pub len: u16,
    pub rssi: i8,
    pub ch: u8,
    #[serde(default)]
    pub hex: Option<String>,
    #[serde(default)]
    pub info: Option<String>,
}

fn parse_mac(mac: &str) -> [u8; 6] {
    let mut out = [0u8; 6];
    for (i, part) in mac.split(':').take(6).enumerate() {
        out[i] = u8::from_str_radix(part, 16).unwrap_or(0);
    }
    out
}

/// Use real captured 802.11 bytes when present, otherwise synthesize a 24-byte header.
pub fn frame_meta_to_80211(f: &WifiCapturedFrame) -> Vec<u8> {
    if let Some(ref hx) = f.hex {
        let bytes: Vec<u8> = (0..hx.len())
            .step_by(2)
            .filter_map(|i| hx.get(i..i + 2).and_then(|s| u8::from_str_radix(s, 16).ok()))
            .collect();
        if bytes.len() >= 16 {
            return bytes;
        }
    }
    let ftype: u8 = match f.proto.as_str() {
        "MGMT" => 0,
        "CTRL" => 1,
        "DATA" => 2,
        _ => 0,
    };
    let fc0 = ((f.sub & 0x0F) << 4) | ((ftype & 0x03) << 2);
    let mut pkt = Vec::with_capacity(24);
    pkt.push(fc0);
    pkt.push(0x00);
    pkt.extend_from_slice(&[0x00, 0x00]); // duration
    pkt.extend_from_slice(&parse_mac(&f.dst)); // addr1
    pkt.extend_from_slice(&parse_mac(&f.src)); // addr2
    pkt.extend_from_slice(&parse_mac(&f.dst)); // addr3 (BSSID fallback)
    pkt.extend_from_slice(&[0x00, 0x00]); // seq ctrl
    pkt
}

/// Build a standard little-endian libpcap binary buffer (LINKTYPE_IEEE802_11 = 105).
pub fn export_pcap(frames: &[Vec<u8>]) -> Result<Vec<u8>, &'static str> {
    let mut buf = Vec::with_capacity(24 + frames.len() * 48);
    // Global header (24 bytes)
    buf.extend_from_slice(&0xA1B2C3D4u32.to_le_bytes()); // magic
    buf.extend_from_slice(&2u16.to_le_bytes());           // version_major
    buf.extend_from_slice(&4u16.to_le_bytes());           // version_minor
    buf.extend_from_slice(&0i32.to_le_bytes());           // thiszone
    buf.extend_from_slice(&0u32.to_le_bytes());           // sigfigs
    buf.extend_from_slice(&65535u32.to_le_bytes());       // snaplen
    buf.extend_from_slice(&105u32.to_le_bytes());         // network = IEEE 802.11

    let base_sec = std::time::SystemTime::now()
        .duration_since(std::time::UNIX_EPOCH)
        .unwrap_or_default()
        .as_secs() as u32;

    for (idx, pkt) in frames.iter().enumerate() {
        let len = pkt.len() as u32;
        buf.extend_from_slice(&base_sec.to_le_bytes());
        buf.extend_from_slice(&((idx as u32) * 1000).to_le_bytes());
        buf.extend_from_slice(&len.to_le_bytes());
        buf.extend_from_slice(&len.to_le_bytes());
        buf.extend_from_slice(pkt);
    }
    Ok(buf)
}

/// Detect IEEE 802.1X EAPOL (EtherType 0x888E) frames indicative of a WPA 4-way handshake.
pub fn detect_wpa_handshake(frames: &[Vec<u8>]) -> Result<String, &'static str> {
    let mut eapol_hits = 0usize;
    let mut messages = Vec::new();
    for (idx, frame) in frames.iter().enumerate() {
        if let Some(pos) = frame.windows(2).position(|w| w == [0x88, 0x8E]) {
            eapol_hits += 1;
            let key_info = if pos + 9 < frame.len() {
                ((frame[pos + 7] as u16) << 8) | (frame[pos + 8] as u16)
            } else {
                0
            };
            let ack = (key_info & 0x0080) != 0;
            let mic = (key_info & 0x0100) != 0;
            let install = (key_info & 0x0040) != 0;
            let msg = match (ack, mic, install) {
                (true, false, false) => "M1",
                (false, true, false) => "M2/M4",
                (true, true, true) => "M3",
                _ => "EAPOL",
            };
            messages.push(format!("#{idx}:{msg}"));
        }
    }
    Ok(serde_json::json!({
        "detected": eapol_hits > 0,
        "eapol_frames": eapol_hits,
        "messages": messages,
    })
    .to_string())
}

/// Parse TLS ClientHello records to extract TLS version, SNI hostname, and cipher suite count.
pub fn collect_tls_metadata(frames: &[Vec<u8>]) -> Result<String, &'static str> {
    let mut flows = Vec::new();
    for data in frames {
        let mut i = 0usize;
        while i + 9 < data.len() {
            // TLS Handshake record (0x16), TLS 1.x (0x03 0x00..0x04), Handshake ClientHello (0x01)
            if data[i] == 0x16 && data[i + 1] == 0x03 && data[i + 5] == 0x01 {
                let ver_minor = data[i + 2];
                let version = match ver_minor {
                    0 => "SSL 3.0",
                    1 => "TLS 1.0",
                    2 => "TLS 1.1",
                    3 => "TLS 1.2/1.3",
                    _ => "TLS",
                };
                // Search for SNI extension (0x00 0x00) followed by host_name (type 0x00)
                let mut sni = String::from("(none)");
                let end = (i + 5 + (((data[i + 3] as usize) << 8) | data[i + 4] as usize)).min(data.len());
                let slice = &data[i..end];
                if let Some(p) = slice.windows(5).position(|w| {
                    w[0] == 0x00 && w[1] == 0x00 && w[4] == 0x00 && w[3] > 3 && w[3] < 64
                }) {
                    if p + 9 < slice.len() {
                        let name_len = ((slice[p + 7] as usize) << 8) | (slice[p + 8] as usize);
                        if name_len > 2 && p + 9 + name_len <= slice.len() {
                            if let Ok(host) = std::str::from_utf8(&slice[p + 9..p + 9 + name_len]) {
                                if host.contains('.') {
                                    sni = host.to_string();
                                }
                            }
                        }
                    }
                }
                flows.push(serde_json::json!({
                    "version": version,
                    "sni": sni,
                    "record_len": end - i,
                }));
                i = end;
            } else {
                i += 1;
            }
        }
    }
    Ok(serde_json::json!({ "flows": flows }).to_string())
}

/// AES-128-CBC decryption of TLS application-data (0x17) records.
pub fn decrypt_https_packets(data: &[u8], key: &[u8]) -> Vec<u8> {
    if key.len() != 16 {
        return data.to_vec();
    }
    let mut out = Vec::with_capacity(data.len());
    let mut i = 0;
    while i + 5 <= data.len() {
        let rec_type = data[i];
        let len = ((data[i + 3] as usize) << 8) | (data[i + 4] as usize);
        if i + 5 + len > data.len() {
            out.extend_from_slice(&data[i..]);
            break;
        }
        if rec_type == 0x17 && len >= 16 {
            let iv = &data[i + 5..i + 21];
            let ciphertext = &data[i + 21..i + 5 + len];
            let cipher = Aes128::new(GenericArray::from_slice(key));
            let mut prev: GenericArray<u8, U16> = GenericArray::clone_from_slice(iv);
            let mut decrypted = Vec::with_capacity(ciphertext.len());
            for chunk in ciphertext.chunks(16) {
                if chunk.len() < 16 {
                    decrypted.extend_from_slice(chunk);
                    break;
                }
                let mut block: GenericArray<u8, U16> = GenericArray::clone_from_slice(chunk);
                cipher.decrypt_block(&mut block);
                for j in 0..16 {
                    block[j] ^= prev[j];
                }
                prev = GenericArray::clone_from_slice(chunk);
                decrypted.extend_from_slice(&block);
            }
            if let Some(&pad) = decrypted.last() {
                let pad = pad as usize;
                if pad > 0 && pad <= decrypted.len() && decrypted[decrypted.len() - pad..].iter().all(|&b| b == pad as u8) {
                    decrypted.truncate(decrypted.len() - pad);
                }
            }
            out.extend_from_slice(&decrypted);
        } else {
            out.extend_from_slice(&data[i..i + 5 + len]);
        }
        i += 5 + len;
    }
    out
}
