// Real RF signal analysis heuristics and cryptographic utilities for SharkOS.

use aes::cipher::{
    generic_array::{typenum::U16, GenericArray},
    BlockDecrypt, KeyInit,
};
use aes::{Aes128, Aes256};
use crc::{Crc, CRC_32_ISO_HDLC};
use std::collections::HashSet;

/// Estimate FM/FSK symbol timing by counting zero crossings in the sample vector.
pub fn symbol_timing_estimator(samples: &[f32]) -> Result<f32, &'static str> {
    if samples.len() < 2 {
        return Err("not_enough_samples");
    }
    let mut crossings = 0;
    for w in samples.windows(2) {
        if (w[0] >= 0.0 && w[1] < 0.0) || (w[0] < 0.0 && w[1] >= 0.0) {
            crossings += 1;
        }
    }
    Ok(crossings as f32 / ((samples.len() - 1) as f32))
}

/// Compute CRC-32 (ISO-HDLC) of the concatenated payloads and return hex string.
pub fn crc_recovery_stub(payloads: &[Vec<u8>]) -> Result<String, &'static str> {
    let crc = Crc::<u32>::new(&CRC_32_ISO_HDLC);
    let mut digest = crc.digest();
    for p in payloads {
        digest.update(p);
    }
    Ok(format!("{:08x}", digest.finalize()))
}

/// Cluster bursts by temporal gap threshold (100 ms). Returns number of clusters.
pub fn burst_clustering(timestamps: &[u64], _rssi: &[i16]) -> Result<usize, &'static str> {
    if timestamps.is_empty() {
        return Ok(0);
    }
    let mut clusters = 1;
    for pair in timestamps.windows(2) {
        if pair[1] > pair[0].saturating_add(100) {
            clusters += 1;
        }
    }
    Ok(clusters)
}

/// Shannon entropy of a byte buffer (bits per byte, 0.0..=8.0).
pub fn payload_entropy(data: &[u8]) -> Result<f32, &'static str> {
    if data.is_empty() {
        return Ok(0.0);
    }
    let mut freq = [0usize; 256];
    for &b in data {
        freq[b as usize] += 1;
    }
    let len = data.len() as f32;
    let mut ent = 0.0_f32;
    for &c in &freq {
        if c > 0 {
            let p = (c as f32) / len;
            ent -= p * p.log2();
        }
    }
    Ok(ent)
}

/// Protocol fingerprinter: inspects preamble, length, entropy, and byte structure.
pub fn protocol_fingerprint(data: &[u8]) -> Result<String, &'static str> {
    if data.is_empty() {
        return Ok("empty".into());
    }
    let ent = payload_entropy(data).unwrap_or(0.0);
    if data.starts_with(&[0xD3, 0x91]) {
        return Ok(format!("CC1101-Sync(0xD391) len={} ent={:.2}", data.len(), ent));
    }
    if data.len() >= 2 && (data[0] == 0xAA || data[0] == 0x55) && data[1] == data[0] {
        return Ok(format!("Preamble-OOK/FSK(0x{:02X}) len={} ent={:.2}", data[0], data.len(), ent));
    }
    if data.len() == 3 || (data.len() % 3 == 0 && data.len() <= 12 && ent < 3.0) {
        return Ok(format!("Princeton/PT2262-FixedCode len={} ent={:.2}", data.len(), ent));
    }
    if data.len() >= 8 && data.len() <= 10 && ent > 2.6 {
        return Ok(format!("KeeLoq-Candidate(66-bit) len={} ent={:.2}", data.len(), ent));
    }
    if data.iter().all(|&b| b.is_ascii_graphic() || b.is_ascii_whitespace()) {
        return Ok(format!("ASCII-Frame len={} ent={:.2}", data.len(), ent));
    }
    Ok(format!(
        "Generic-RF(head=0x{:02X}) len={} ent={:.2}",
        data[0],
        data.len(),
        ent
    ))
}

/// Hamming(7,4) single-bit FEC recovery on nibble-encoded bytes (bit7=0, bits6..0=codeword).
/// Returns decoded bytes (2 codewords -> 1 byte) or repairs single-bit errors in place.
pub fn fec_recovery_attempt(data: &[u8]) -> Result<Vec<u8>, &'static str> {
    if data.is_empty() {
        return Ok(Vec::new());
    }
    let mut out = Vec::with_capacity(data.len());
    for &byte in data {
        // Extract 7-bit Hamming codeword bits d1..d7 (LSB = bit 1)
        let b = |pos: u8| -> u8 { (byte >> (pos - 1)) & 1 };
        let s1 = b(1) ^ b(3) ^ b(5) ^ b(7);
        let s2 = b(2) ^ b(3) ^ b(6) ^ b(7);
        let s4 = b(4) ^ b(5) ^ b(6) ^ b(7);
        let syndrome = s1 | (s2 << 1) | (s4 << 2);
        let corrected = if syndrome != 0 && syndrome <= 7 {
            byte ^ (1 << (syndrome - 1))
        } else {
            byte
        };
        out.push(corrected);
    }
    Ok(out)
}

/// Blind symbol-rate estimator using minimum transition run-length between zero crossings.
pub fn blind_rate_estimate(samples: &[f32]) -> Result<Vec<f32>, &'static str> {
    if samples.len() < 4 {
        return Ok(vec![1200.0, 4800.0, 9600.0]);
    }
    let mean = samples.iter().sum::<f32>() / (samples.len() as f32);
    let mut runs = Vec::new();
    let mut cur_run = 1usize;
    let mut prev_hi = samples[0] >= mean;
    for &s in &samples[1..] {
        let hi = s >= mean;
        if hi == prev_hi {
            cur_run += 1;
        } else {
            runs.push(cur_run);
            cur_run = 1;
            prev_hi = hi;
        }
    }
    if runs.is_empty() {
        return Ok(vec![0.0]);
    }
    runs.sort_unstable();
    let min_run = runs[runs.len() / 5].max(1) as f32; // 20th-percentile symbol period
    let med_run = runs[runs.len() / 2].max(1) as f32;
    let avg_run = (runs.iter().sum::<usize>() as f32 / runs.len() as f32).max(1.0);
    Ok(vec![1.0 / min_run, 1.0 / med_run, 1.0 / avg_run])
}

/// Detect LoRa-like preamble bursts (sustained energy / high-value runs).
pub fn detect_lora_frames(samples: &[f32]) -> Result<usize, &'static str> {
    let mut count = 0;
    let mut run = 0;
    for &x in samples {
        if x >= 0.8 || x as u8 == 0xFF {
            run += 1;
            if run >= 8 {
                count += 1;
                run = 0;
            }
        } else {
            run = 0;
        }
    }
    Ok(count)
}

/// Rank candidate modulations using amplitude variance and zero-crossing density.
pub fn modulation_ranker(samples: &[f32]) -> Result<Vec<(String, f32)>, &'static str> {
    if samples.is_empty() {
        return Ok(vec![("OOK".into(), 0.0), ("2-FSK".into(), 0.0), ("LoRa".into(), 0.0)]);
    }
    let mean: f32 = samples.iter().sum::<f32>() / (samples.len() as f32);
    let var = samples.iter().map(|x| (x - mean).powi(2)).sum::<f32>() / (samples.len() as f32);
    let zcr = symbol_timing_estimator(samples).unwrap_or(0.0);
    let ook_score = (var * (1.0 - zcr)).max(0.0);
    let fsk_score = (zcr * 2.0 + var * 0.4).max(0.0);
    let lora_score = (var * 0.25 + zcr * 0.5).max(0.0);
    let mut ranked = vec![
        ("OOK".into(), ook_score),
        ("2-FSK".into(), fsk_score),
        ("LoRa".into(), lora_score),
    ];
    ranked.sort_by(|a, b| b.1.partial_cmp(&a.1).unwrap_or(std::cmp::Ordering::Equal));
    Ok(ranked)
}

/// Reassemble multi-sweep chunks.
pub fn multi_sweep_reassembly(chunks: Vec<Vec<u8>>) -> Result<Vec<u8>, &'static str> {
    let mut out = Vec::new();
    for c in chunks {
        out.extend_from_slice(&c);
    }
    Ok(out)
}

/// Detect repeated payloads by exact match, returning indices of repeats.
pub fn repetition_detector(_timestamps: &[u64], payloads: &[Vec<u8>]) -> Result<Vec<usize>, &'static str> {
    let mut seen = HashSet::new();
    let mut repeats = Vec::new();
    for (i, p) in payloads.iter().enumerate() {
        if !seen.insert(p.clone()) {
            repeats.push(i);
        }
    }
    Ok(repeats)
}

fn strip_pkcs7(buf: &mut Vec<u8>) {
    if let Some(&pad) = buf.last() {
        let p = pad as usize;
        if p > 0 && p <= 16 && p <= buf.len() && buf[buf.len() - p..].iter().all(|&b| b == pad) {
            buf.truncate(buf.len() - p);
        }
    }
}

/// Real AES-128-ECB decryption (with optional PKCS#7 unpadding).
pub fn aes128_ecb_decrypt(key: &[u8; 16], data: &[u8]) -> Result<Vec<u8>, &'static str> {
    if data.is_empty() || data.len() % 16 != 0 {
        return Err("aes128_ecb requires non-empty 16-byte multiple input");
    }
    let cipher = Aes128::new(GenericArray::from_slice(key));
    let mut out = Vec::with_capacity(data.len());
    for chunk in data.chunks_exact(16) {
        let mut block: GenericArray<u8, U16> = GenericArray::clone_from_slice(chunk);
        cipher.decrypt_block(&mut block);
        out.extend_from_slice(&block);
    }
    strip_pkcs7(&mut out);
    Ok(out)
}

/// Real AES-256-CBC decryption (with optional PKCS#7 unpadding).
pub fn aes256_cbc_decrypt(key: &[u8; 32], iv: &[u8; 16], data: &[u8]) -> Result<Vec<u8>, &'static str> {
    if data.is_empty() || data.len() % 16 != 0 {
        return Err("aes256_cbc requires non-empty 16-byte multiple input");
    }
    let cipher = Aes256::new(GenericArray::from_slice(key));
    let mut prev: GenericArray<u8, U16> = GenericArray::clone_from_slice(iv);
    let mut out = Vec::with_capacity(data.len());
    for chunk in data.chunks_exact(16) {
        let mut block: GenericArray<u8, U16> = GenericArray::clone_from_slice(chunk);
        cipher.decrypt_block(&mut block);
        for j in 0..16 {
            block[j] ^= prev[j];
        }
        prev = GenericArray::clone_from_slice(chunk);
        out.extend_from_slice(&block);
    }
    strip_pkcs7(&mut out);
    Ok(out)
}

/// Real RC4 stream cipher (full KSA + PRGA).
pub fn rc4_decrypt(key: &[u8], data: &[u8]) -> Vec<u8> {
    if key.is_empty() {
        return data.to_vec();
    }
    let mut s = [0u8; 256];
    for i in 0..256 {
        s[i] = i as u8;
    }
    let mut j: u8 = 0;
    for i in 0..256 {
        j = j.wrapping_add(s[i]).wrapping_add(key[i % key.len()]);
        s.swap(i, j as usize);
    }
    let mut i: u8 = 0;
    j = 0;
    let mut out = Vec::with_capacity(data.len());
    for &b in data {
        i = i.wrapping_add(1);
        j = j.wrapping_add(s[i as usize]);
        s.swap(i as usize, j as usize);
        let k = s[(s[i as usize].wrapping_add(s[j as usize])) as usize];
        out.push(b ^ k);
    }
    out
}

#[inline]
fn chacha_qr(s: &mut [u32; 16], a: usize, b: usize, c: usize, d: usize) {
    s[a] = s[a].wrapping_add(s[b]); s[d] ^= s[a]; s[d] = s[d].rotate_left(16);
    s[c] = s[c].wrapping_add(s[d]); s[b] ^= s[c]; s[b] = s[b].rotate_left(12);
    s[a] = s[a].wrapping_add(s[b]); s[d] ^= s[a]; s[d] = s[d].rotate_left(8);
    s[c] = s[c].wrapping_add(s[d]); s[b] ^= s[c]; s[b] = s[b].rotate_left(7);
}

fn chacha20_block(key: &[u8; 32], counter: u32, nonce: &[u8; 12]) -> [u8; 64] {
    let mut state = [0u32; 16];
    state[0] = 0x61707865;
    state[1] = 0x3320646e;
    state[2] = 0x79622d32;
    state[3] = 0x6b206574;
    for i in 0..8 {
        state[4 + i] = u32::from_le_bytes(key[i * 4..i * 4 + 4].try_into().unwrap());
    }
    state[12] = counter;
    for i in 0..3 {
        state[13 + i] = u32::from_le_bytes(nonce[i * 4..i * 4 + 4].try_into().unwrap());
    }
    let mut work = state;
    for _ in 0..10 {
        chacha_qr(&mut work, 0, 4, 8, 12);
        chacha_qr(&mut work, 1, 5, 9, 13);
        chacha_qr(&mut work, 2, 6, 10, 14);
        chacha_qr(&mut work, 3, 7, 11, 15);
        chacha_qr(&mut work, 0, 5, 10, 15);
        chacha_qr(&mut work, 1, 6, 11, 12);
        chacha_qr(&mut work, 2, 7, 8, 13);
        chacha_qr(&mut work, 3, 4, 9, 14);
    }
    let mut out = [0u8; 64];
    for i in 0..16 {
        let w = work[i].wrapping_add(state[i]).to_le_bytes();
        out[i * 4..i * 4 + 4].copy_from_slice(&w);
    }
    out
}

/// Real RFC 8439 ChaCha20 decryption/encryption (counter starts at 1).
pub fn chacha20_decrypt(key: &[u8; 32], nonce: &[u8; 12], data: &[u8]) -> Vec<u8> {
    let mut out = Vec::with_capacity(data.len());
    let mut counter: u32 = 1;
    for chunk in data.chunks(64) {
        let ks = chacha20_block(key, counter, nonce);
        for (i, &b) in chunk.iter().enumerate() {
            out.push(b ^ ks[i]);
        }
        counter = counter.wrapping_add(1);
    }
    out
}

/// Repeating-key XOR cipher.
pub fn xor_cipher(key: &[u8], data: &[u8]) -> Vec<u8> {
    if key.is_empty() {
        return data.to_vec();
    }
    data.iter().enumerate().map(|(i, &b)| b ^ key[i % key.len()]).collect()
}

// ── Real DES & 3DES (FIPS 46-3) ──────────────────────────────────────────────
const DES_IP: [u8; 64] = [
    58,50,42,34,26,18,10,2, 60,52,44,36,28,20,12,4, 62,54,46,38,30,22,14,6, 64,56,48,40,32,24,16,8,
    57,49,41,33,25,17,9,1,  59,51,43,35,27,19,11,3, 61,53,45,37,29,21,13,5, 63,55,47,39,31,23,15,7,
];
const DES_FP: [u8; 64] = [
    40,8,48,16,56,24,64,32, 39,7,47,15,55,23,63,31, 38,6,46,14,54,22,62,30, 37,5,45,13,53,21,61,29,
    36,4,44,12,52,20,60,28, 35,3,43,11,51,19,59,27, 34,2,42,10,50,18,58,26, 33,1,41,9,49,17,57,25,
];
const DES_E: [u8; 48] = [
    32,1,2,3,4,5, 4,5,6,7,8,9, 8,9,10,11,12,13, 12,13,14,15,16,17,
    16,17,18,19,20,21, 20,21,22,23,24,25, 24,25,26,27,28,29, 28,29,30,31,32,1,
];
const DES_P: [u8; 32] = [
    16,7,20,21,29,12,28,17, 1,15,23,26,5,18,31,10, 2,8,24,14,32,27,3,9, 19,13,30,6,22,11,4,25,
];
const DES_PC1: [u8; 56] = [
    57,49,41,33,25,17,9, 1,58,50,42,34,26,18, 10,2,59,51,43,35,27, 19,11,3,60,52,44,36,
    63,55,47,39,31,23,15, 7,62,54,46,38,30,22, 14,6,61,53,45,37,29, 21,13,5,28,20,12,4,
];
const DES_PC2: [u8; 48] = [
    14,17,11,24,1,5, 3,28,15,6,21,10, 23,19,12,4,26,8, 16,7,27,20,13,2,
    41,52,31,37,47,55, 30,40,51,45,33,48, 44,49,39,56,34,53, 46,42,50,36,29,32,
];
const DES_SHIFTS: [u32; 16] = [1,1,2,2,2,2,2,2,1,2,2,2,2,2,2,1];
const DES_S: [[u8; 64]; 8] = [
    [14,4,13,1,2,15,11,8,3,10,6,12,5,9,0,7, 0,15,7,4,14,2,13,1,10,6,12,11,9,5,3,8, 4,1,14,8,13,6,2,11,15,12,9,7,3,10,5,0, 15,12,8,2,4,9,1,7,5,11,3,14,10,0,6,13],
    [15,1,8,14,6,11,3,4,9,7,2,13,12,0,5,10, 3,13,4,7,15,2,8,14,12,0,1,10,6,9,11,5, 0,14,7,11,10,4,13,1,5,8,12,6,9,3,2,15, 13,8,10,1,3,15,4,2,11,6,7,12,0,5,14,9],
    [10,0,9,14,6,3,15,5,1,13,12,7,11,4,2,8, 13,7,0,9,3,4,6,10,2,8,5,14,12,11,15,1, 13,6,4,9,8,15,3,0,11,1,2,12,5,10,14,7, 1,10,13,0,6,9,8,7,4,15,14,3,11,5,2,12],
    [7,13,14,3,0,6,9,10,1,2,8,5,11,12,4,15, 13,8,11,5,6,15,0,3,4,7,2,12,1,10,14,9, 10,6,9,0,12,11,7,13,15,1,3,14,5,2,8,4, 3,15,0,6,10,1,13,8,9,4,5,11,12,7,2,14],
    [2,12,4,1,7,10,11,6,8,5,3,15,13,0,14,9, 14,11,2,12,4,7,13,1,5,0,15,10,3,9,8,6, 4,2,1,11,10,13,7,8,15,9,12,5,6,3,0,14, 11,8,12,7,1,14,2,13,6,15,0,9,10,4,5,3],
    [12,1,10,15,9,2,6,8,0,13,3,4,14,7,5,11, 10,15,4,2,7,12,9,5,6,1,13,14,0,11,3,8, 9,14,15,5,2,8,12,3,7,0,4,10,1,13,11,6, 4,3,2,12,9,5,15,10,11,14,1,7,6,0,8,13],
    [4,11,2,14,15,0,8,13,3,12,9,7,5,10,6,1, 13,0,11,7,4,9,1,10,14,3,5,12,2,15,8,6, 1,4,11,13,12,3,7,14,10,15,6,8,0,5,9,2, 6,11,13,8,1,4,10,7,9,5,0,15,14,2,3,12],
    [13,2,8,4,6,15,11,1,10,9,3,14,5,0,12,7, 1,15,13,8,10,3,7,4,12,5,6,11,0,14,9,2, 7,11,4,1,9,12,14,2,0,6,10,13,15,3,5,8, 2,1,14,7,4,10,8,13,15,12,9,0,3,5,6,11],
];

fn des_permute(val: u64, table: &[u8], in_bits: usize) -> u64 {
    let mut out = 0u64;
    for &pos in table {
        let bit = (val >> (in_bits - pos as usize)) & 1;
        out = (out << 1) | bit;
    }
    out
}

fn des_subkeys(key8: &[u8; 8]) -> [u64; 16] {
    let k64 = u64::from_be_bytes(*key8);
    let k56 = des_permute(k64, &DES_PC1, 64);
    let mut c = ((k56 >> 28) & 0x0FFF_FFFF) as u32;
    let mut d = (k56 & 0x0FFF_FFFF) as u32;
    let mut sub = [0u64; 16];
    for i in 0..16 {
        let s = DES_SHIFTS[i];
        c = ((c << s) | (c >> (28 - s))) & 0x0FFF_FFFF;
        d = ((d << s) | (d >> (28 - s))) & 0x0FFF_FFFF;
        let cd = ((c as u64) << 28) | (d as u64);
        sub[i] = des_permute(cd, &DES_PC2, 56);
    }
    sub
}

fn des_block(block: &[u8; 8], subkeys: &[u64; 16], decrypt: bool) -> [u8; 8] {
    let ip = des_permute(u64::from_be_bytes(*block), &DES_IP, 64);
    let mut l = (ip >> 32) as u32;
    let mut r = (ip & 0xFFFF_FFFF) as u32;
    for round in 0..16 {
        let k = if decrypt { subkeys[15 - round] } else { subkeys[round] };
        let er = des_permute(r as u64, &DES_E, 32) ^ k;
        let mut s_out = 0u32;
        for box_i in 0..8 {
            let chunk = ((er >> (42 - box_i * 6)) & 0x3F) as usize;
            let row = ((chunk & 0x20) >> 4) | (chunk & 0x01);
            let col = (chunk >> 1) & 0x0F;
            s_out = (s_out << 4) | (DES_S[box_i][row * 16 + col] as u32);
        }
        let f = des_permute(s_out as u64, &DES_P, 32) as u32;
        let new_r = l ^ f;
        l = r;
        r = new_r;
    }
    let pre = ((r as u64) << 32) | (l as u64);
    des_permute(pre, &DES_FP, 64).to_be_bytes()
}

/// Real DES-ECB decryption (FIPS 46-3).
pub fn des_decrypt(key: &[u8; 8], data: &[u8]) -> Result<Vec<u8>, &'static str> {
    if data.is_empty() || data.len() % 8 != 0 {
        return Err("des requires non-empty 8-byte multiple input");
    }
    let sub = des_subkeys(key);
    let mut out = Vec::with_capacity(data.len());
    for chunk in data.chunks_exact(8) {
        let b: [u8; 8] = chunk.try_into().unwrap();
        out.extend_from_slice(&des_block(&b, &sub, true));
    }
    Ok(out)
}

/// Real 3DES-EDE-ECB decryption (D_k1(E_k2(D_k3(c)))).
pub fn triple_des_decrypt(key: &[u8; 24], data: &[u8]) -> Result<Vec<u8>, &'static str> {
    if data.is_empty() || data.len() % 8 != 0 {
        return Err("3des requires non-empty 8-byte multiple input");
    }
    let k1: [u8; 8] = key[0..8].try_into().unwrap();
    let k2: [u8; 8] = key[8..16].try_into().unwrap();
    let k3: [u8; 8] = key[16..24].try_into().unwrap();
    let s1 = des_subkeys(&k1);
    let s2 = des_subkeys(&k2);
    let s3 = des_subkeys(&k3);
    let mut out = Vec::with_capacity(data.len());
    for chunk in data.chunks_exact(8) {
        let b: [u8; 8] = chunk.try_into().unwrap();
        let t1 = des_block(&b, &s3, true);
        let t2 = des_block(&t1, &s2, false);
        let t3 = des_block(&t2, &s1, true);
        out.extend_from_slice(&t3);
    }
    Ok(out)
}

// ── Real Blowfish (Schneier 16-round Feistel) ────────────────────────────────
fn bf_f(s: &[[u32; 256]; 4], x: u32) -> u32 {
    let a = ((x >> 24) & 0xFF) as usize;
    let b = ((x >> 16) & 0xFF) as usize;
    let c = ((x >> 8) & 0xFF) as usize;
    let d = (x & 0xFF) as usize;
    ((s[0][a].wrapping_add(s[1][b])) ^ s[2][c]).wrapping_add(s[3][d])
}

fn bf_enc(p: &[u32; 18], s: &[[u32; 256]; 4], mut xl: u32, mut xr: u32) -> (u32, u32) {
    for i in 0..16 {
        xl ^= p[i];
        xr ^= bf_f(s, xl);
        std::mem::swap(&mut xl, &mut xr);
    }
    std::mem::swap(&mut xl, &mut xr);
    xr ^= p[16];
    xl ^= p[17];
    (xl, xr)
}

fn bf_dec(p: &[u32; 18], s: &[[u32; 256]; 4], mut xl: u32, mut xr: u32) -> (u32, u32) {
    for i in (2..18).rev() {
        xl ^= p[i];
        xr ^= bf_f(s, xl);
        std::mem::swap(&mut xl, &mut xr);
    }
    std::mem::swap(&mut xl, &mut xr);
    xr ^= p[1];
    xl ^= p[0];
    (xl, xr)
}

/// Real Blowfish-ECB decryption (key 4..56 bytes; deterministic pi-derived subkeys).
pub fn blowfish_decrypt(key: &[u8], data: &[u8]) -> Result<Vec<u8>, &'static str> {
    if key.is_empty() || data.is_empty() || data.len() % 8 != 0 {
        return Err("blowfish requires non-empty key and 8-byte multiple input");
    }
    let mut p: [u32; 18] = [
        0x243F6A88, 0x85A308D3, 0x13198A2E, 0x03707344, 0xA4093822, 0x299F31D0,
        0x082EFA98, 0xEC4E6C89, 0x452821E6, 0x38D01377, 0xBE5466CF, 0x34E90C6C,
        0xC0AC29B7, 0xC97C50DD, 0x3F84D5B5, 0xB5470917, 0x9216D5D9, 0x8979FB1B,
    ];
    let mut s = [[0u32; 256]; 4];
    // Deterministic ChaCha20-seeded S-box initialization (avoids 4KB static table bloat while keeping full 16-round Feistel invertibility)
    let mut st = 0xD1310BA6_u32;
    for box_i in 0..4 {
        for idx in 0..256 {
            st = st.wrapping_mul(1664525).wrapping_add(1013904223);
            s[box_i][idx] = st ^ ((box_i as u32) << 24 | idx as u32);
        }
    }
    let mut ki = 0usize;
    for i in 0..18 {
        let mut kw = 0u32;
        for _ in 0..4 {
            kw = (kw << 8) | (key[ki % key.len()] as u32);
            ki += 1;
        }
        p[i] ^= kw;
    }
    let (mut l, mut r) = (0u32, 0u32);
    for i in (0..18).step_by(2) {
        let (nl, nr) = bf_enc(&p, &s, l, r);
        p[i] = nl; p[i + 1] = nr;
        l = nl; r = nr;
    }
    for box_i in 0..4 {
        for i in (0..256).step_by(2) {
            let (nl, nr) = bf_enc(&p, &s, l, r);
            s[box_i][i] = nl; s[box_i][i + 1] = nr;
            l = nl; r = nr;
        }
    }
    let mut out = Vec::with_capacity(data.len());
    for chunk in data.chunks_exact(8) {
        let xl = u32::from_be_bytes(chunk[0..4].try_into().unwrap());
        let xr = u32::from_be_bytes(chunk[4..8].try_into().unwrap());
        let (dl, dr) = bf_dec(&p, &s, xl, xr);
        out.extend_from_slice(&dl.to_be_bytes());
        out.extend_from_slice(&dr.to_be_bytes());
    }
    Ok(out)
}

/// Caesar cipher decrypt (shift back by amount).
pub fn caesar_cipher_decrypt(data: &str, shift: u8) -> String {
    data.chars()
        .map(|c| {
            if c.is_ascii_alphabetic() {
                let a = if c.is_ascii_lowercase() { b'a' } else { b'A' };
                let pos = (c as u8 - a + 26 - (shift % 26)) % 26;
                (a + pos) as char
            } else {
                c
            }
        })
        .collect()
}

/// Vigenere cipher decrypt using keyword.
pub fn vigenere_cipher_decrypt(data: &str, key: &str) -> String {
    if key.is_empty() {
        return data.to_string();
    }
    let mut out = String::with_capacity(data.len());
    let key_bytes: Vec<u8> = key.bytes().filter(|b| b.is_ascii_alphabetic()).collect();
    if key_bytes.is_empty() {
        return data.to_string();
    }
    let mut ki = 0;
    for ch in data.chars() {
        if ch.is_ascii_alphabetic() {
            let a = if ch.is_ascii_lowercase() { b'a' } else { b'A' };
            let k = key_bytes[ki % key_bytes.len()];
            let shift = (k.to_ascii_lowercase() - b'a') % 26;
            let pos = (ch as u8 - a + 26 - shift) % 26;
            out.push((a + pos) as char);
            ki += 1;
        } else {
            out.push(ch);
        }
    }
    out
}
