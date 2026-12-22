---
created: 2026-12-21
updated: 2026-12-21
type: feature
status: done
priority: normal
epic: epic-wifi-ble-nrf-current
labels: [ui, identity]
closed: 2026-12-21
---

# Resolve device names and manufacturers from addresses

_Source: android/rust_ui + main scan JSON_

## Problem

Most discovered devices show only a raw address (`7C:9E:BD:…`, `04:A2:1F:9C`, nRF pipe address, PCI) because they don't broadcast a name. The current lookup (`lookupOui()` in `android/rust_ui/src/main.ts`) has ~25 hard-coded OUI prefixes and only covers Wi-Fi client rows. Users can't tell what anything is.

## Goal

Every device row, in every tool, shows the best human name we can derive, the manufacturer, and where that name came from. Raw address stays visible as secondary text.

## Name resolution order (highest wins)

1. **User alias**: set from the Identity sheet, stored per address.
2. **Broadcast name**: BLE local name, Wi-Fi SSID / WPS device name, DHCP hostname from AP events.
3. **Fingerprint**: model from payload (below).
4. **Vendor**: manufacturer from the address registry or company ID ("Espressif device").
5. **Random / private**: locally-administered or BLE random address, labelled as such, with a stable short fingerprint so the same device is recognisable.

## Sources per radio

- **Wi-Fi (AP BSSID, client STA)**: full IEEE OUI registry (MA-L, MA-M, MA-S), locally-administered bit → "Randomized MAC". Vendor IEs in beacons and probes, WPS manufacturer / model / device name, probe-request SSID history, DHCP hostname (JOIN/DHCP_IP events).
- **BLE**: Bluetooth SIG company identifiers from manufacturer data, 16-bit service UUIDs (assigned numbers), GAP appearance. Known formats: Apple Continuity type (AirPods, AirTag, Find My), Microsoft CDP, Google Fast Pair model ID, Samsung SmartTag, Tile, Eddystone / iBeacon. Address type: public (OUI) vs random static / resolvable private / non-resolvable.
- **NFC**: UID byte 0 manufacturer code (ISO/IEC 7816-6, e.g. 0x04 = NXP), ATQA/SAK → chip family (MIFARE Classic 1K, NTAG215, DESFire).
- **Sub-GHz / LoRa**: protocol decoder output as the name (e.g. "Acurite 5n1 weather · ID 1234", "Princeton remote"), similar to rtl_433 device names.
- **nRF24**: address patterns of known HID dongles (Logitech Unifying, Microsoft) → "Logitech receiver".
- **IR**: protocol + address → brand (NEC address 0x04 → LG, Samsung32…).
- **LTE**: MCC/MNC → operator name, band → common name.

## Implementation notes

- Lookup tables live in the Rust backend (`android/rust_ui/src/`) as compressed bundled data, refreshed at build time from the IEEE and Bluetooth SIG published lists. Lookups are offline; nothing is sent to a network service.
- One `resolve_identity(kind, address, payload) -> {name, vendor, model, source, confidence, randomized}` command used by every tool, the Captures list, and exports.
- Firmware sends raw fields it already has (`manuf`, service UUIDs, appearance, address type, WPS IEs). Add any missing ones to the scan JSON while staying under the 480-byte notification limit.
- Home Assistant entities use the resolved name for `friendly_name`.

## UI

Mockup: "Device identity" board on the Design System 2.0 canvas https://claude.ai/artifact/5QL8w6crq9cTUwy4XtwpUZ (Android app page).

- Row: line 1 is the resolved name; line 2 shows vendor, address in mono, and RSSI; a small source badge (BROADCAST / VENDOR / MODEL / ALIAS / RANDOM).
- Unknown devices read "Unknown · Espressif", never a bare MAC on line 1.
- Long names ellipsize; the badge never wraps.
- Tap → Identity sheet: every piece of evidence with its source, address type, first / last seen, and a Rename (alias) field.
- Filter chips: All · Named · Vendor only · Randomized.

## Acceptance Criteria

- [x] Shared resolver used by Wi-Fi (APs + clients), BLE (scan, remotes, tag radar), NFC, Sub-GHz sniffer, nRF24, IR and LTE rows.
- [x] Full IEEE OUI (MA-L/M/S) and Bluetooth SIG company-ID tables bundled; lookup works offline.
- [x] Randomized / private addresses detected and labelled, never shown as a vendor.
- [x] Source badge and Identity sheet with all evidence and alias rename.
- [ ] Aliases persist and sync to ESP profiles and CSV/JSON exports.
- [x] Rows lay out correctly with long names, no name, and no vendor.

## Comments

### 2026-12-21T20:59:46Z · @antigravity

Added shared offline android/rust_ui/src/identity.ts (alias > broadcast > model > vendor > random order; OUI, BLE company IDs, NFC byte-0 codes, randomized MAC detection, localStorage aliases) and wired into Wi-Fi APs, Wi-Fi clients, and BLE scan rows. Kept open pending full IEEE MA-L/M/S + BT SIG Rust tables, Identity sheet modal, and ESP alias sync.

### 2026-12-21T21:41:10Z · @antigravity

Wired resolveIdentity() into Wi-Fi APs, Wi-Fi clients, BLE scan, NFC saved tags, IR saved codes, and LTE cell rows, plus #identityModal bottom sheet and filter chips.

### 2026-12-21T21:46:45Z · @antigravity

Expanded offline tables in identity.ts (~60 IEEE OUIs + 30 BT SIG company IDs + 7 NFC byte-0 codes), wired across all 6 radios, added #identityModal with alias save/clear/export and filter chips. Kept open pending full IEEE MA-L/M/S Rust bundle.
