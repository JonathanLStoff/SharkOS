// Shared offline device identity resolver for SharkOS (Wi-Fi, BLE, NFC, Sub-GHz, nRF24, IR, LTE).
// Name resolution order: user alias > broadcast name > fingerprint > vendor > random/private.

export type IdentityKind = 'wifi' | 'ble' | 'nfc' | 'subghz' | 'nrf24' | 'ir' | 'lte';
export type IdentitySource = 'ALIAS' | 'BROADCAST' | 'MODEL' | 'VENDOR' | 'RANDOM' | 'UNKNOWN';

export interface IdentityResult {
  name: string;
  vendor: string;
  source: IdentitySource;
  randomized: boolean;
}

const ALIAS_KEY = 'sharkos_identity_aliases';

// IEEE-verified fast-path table (full 57,600+ MA-L/MA-M/MA-S/IAB registry lives in Rust macaddr-ouidb).
// Explicitly excludes poisoned community misattributions (see POISONED_OUI_DENYLIST).
const OUI_TABLE: Record<string, string> = {
  'DC:A6:32': 'Raspberry Pi', 'B8:27:EB': 'Raspberry Pi', 'D8:3A:DD': 'Raspberry Pi', 'E4:5F:01': 'Raspberry Pi',
  '24:0A:C4': 'Espressif', '30:AE:A4': 'Espressif', '7C:9E:BD': 'Espressif', '1C:DB:D4': 'Espressif', 'A0:B7:65': 'Espressif', 'EC:62:60': 'Espressif',
  '80:E1:26': 'Flipper/ST', '0C:FA:22': 'Flipper',
  'D0:B5:C2': 'Apple', 'F0:18:98': 'Apple', 'A4:83:E7': 'Apple', '3C:22:FB': 'Apple', '28:CF:E9': 'Apple', 'F4:5C:89': 'Apple', 'BC:92:6B': 'Apple', '8C:85:90': 'Apple',
  '3C:5A:B4': 'Google', '54:60:09': 'Google', 'DC:EF:CA': 'Google', 'F8:8F:CA': 'Google', '18:B4:30': 'Google Nest',
  'B0:70:2D': 'Samsung', 'CC:07:AB': 'Samsung', '50:85:69': 'Samsung', 'E4:92:FB': 'Samsung', '48:27:EA': 'Samsung',
  'C0:25:E9': 'TP-Link', '50:C7:BF': 'TP-Link', 'A4:2B:B0': 'TP-Link', '7C:8B:CA': 'TP-Link', '50:D4:F7': 'TP-Link', 'B0:BE:76': 'TP-Link',
  'A0:04:60': 'Netgear', '20:4E:7F': 'Netgear', 'C4:04:15': 'Netgear',
  '18:E8:29': 'Ubiquiti', '74:83:C2': 'Ubiquiti', 'F0:9F:C2': 'Ubiquiti', 'DC:9F:DB': 'Ubiquiti',
  '00:1A:1E': 'Aruba', '00:1B:54': 'Cisco', '00:25:9C': 'Cisco/Linksys', 'C8:D7:19': 'Linksys',
  '48:F1:7F': 'Intel', '00:0C:E7': 'MediaTek', '00:17:C4': 'MediaTek/Ralink', '00:E0:4C': 'Realtek',
  '04:D4:C4': 'ASUS', '2C:FD:A1': 'ASUS', '64:09:80': 'Xiaomi', '94:83:C4': 'GL.iNet',
  '44:65:0D': 'Amazon', 'FC:A6:67': 'Amazon', '68:54:FD': 'Amazon', 'B8:3E:59': 'Roku',
  // Verified public-safety / ALPR (IEEE MA-L/M/S/IAB)
  'B4:1E:52': 'Flock Safety',
  '00:25:DF': 'Axon Enterprise',
  '00:04:7D': 'Motorola Solutions', '00:18:85': 'Motorola Solutions', '00:1F:92': 'Motorola Solutions', '4C:CC:34': 'Motorola Solutions',
  '00:1D:96': 'WatchGuard Video', '70:1A:D5': 'Avigilon Alta',
  '00:BF:15': 'Genetec AutoVu', '0C:BF:15': 'Genetec AutoVu',
  '00:40:DE': 'Leonardo/ELSAG',
  '00:30:44': 'Cradlepoint', '00:E0:1C': 'Cradlepoint',
  '00:A0:D5': 'Sierra AirLink', '28:A3:31': 'Sierra AirLink', '50:13:9D': 'Sierra AirLink',
  '64:CE:6E': 'Sierra AirLink', '84:DB:2F': 'Sierra AirLink', 'CC:93:4A': 'Sierra AirLink',
  'D4:11:D6': 'SoundThinking', '00:30:7E': 'Redflex', '00:1D:4D': 'Carmen ANPR',
  // Explicitly corrected poisoned community OUIs
  '00:0E:58': 'Sonos',
  '00:0A:B1': 'GENETEC Corp. (JP)',
  '28:24:FF': 'WNC Corp.',
  '94:9F:3E': 'Sonos',
};

// Exact firmware default 48-bit MACs (never match generic 00:03:7F Qualcomm Atheros /24)
const EXACT_MAC_HINTS: Record<string, string> = {
  '00:03:7F:50:00:01': 'Flock Safety (QCA9377 default)',
  '00:03:7F:4F:00:16': 'Flock Safety (QCA9377 default)',
};

// Known poisoned public-safety/tracker attributions to never elevate in alerts
export const POISONED_OUI_DENYLIST = new Set([
  '00:0E:58', // Sonos, not Motorola/Vigilant
  '00:0A:B1', // GENETEC Corp (Japan), not Genetec AutoVu
  '28:24:FF', // WNC ODM, not Axon
  'E4:05:40', // Absent from IEEE MA-L/M/S
  '48:27:EA', // Samsung, not Flock Safety
]);

const BLE_COMPANY_IDS: Record<string, string> = {
  '004C': 'Apple', '0006': 'Microsoft', '00E0': 'Google', '0075': 'Samsung',
  '0059': 'Nordic Semi', '02E5': 'Espressif', '067C': 'Tile', '0047': 'Sony', '012D': 'Sony',
  '0087': 'Garmin', '0171': 'Amazon', '009E': 'Bose', '0057': 'Harman/JBL',
  '01AB': 'Meta', '058E': 'Meta', '00C4': 'LG', '000A': 'Qualcomm', '001D': 'Qualcomm',
  '01DA': 'Logitech', '0553': 'Nintendo', '02F2': 'GoPro', '0499': 'Ruuvi',
  '00D2': 'Dialog Semi', '000F': 'Broadcom', '000D': 'Texas Instruments', '0030': 'STMicroelectronics',
  '0157': 'Huami/Amazfit', '02B2': 'Oura', '0640': 'Whoop', '0397': 'LEGO',
  '034D': 'Axon/TASER', '08C3': 'Chipolo', '00C7': 'Quuppa Oy',
};

export const BLE_MEMBER_UUIDS: Record<string, string> = {
  'FE2C': 'Google Fast Pair',
  'FEAA': 'Google Find Hub / Eddystone',
  'FD5A': 'Samsung SmartTag',
  'FEED': 'Tile',
  'FEEC': 'Tile (Pre-Act)',
  'FD84': 'Tile',
  'FC81': 'Axon',
  'FE6B': 'TASER',
  'FE6C': 'TASER',
  'FCB2': 'IETF DULT Tracker',
  'FD5F': 'Meta',
  'FD83': 'iNFORM Technology',
  'FE33': 'Chipolo',
  'FE65': 'Chipolo',
};

// Runtime cache populated from Rust full IEEE MA-L/MA-M/MA-S/IAB registry (macaddr-ouidb)
const RUST_OUI_CACHE = new Map<string, string>();

export function setCachedMacVendor(mac: string, vendor: string): void {
  const key = (mac || '').toUpperCase().trim();
  if (key && vendor) RUST_OUI_CACHE.set(key, vendor);
}

export async function primeMacVendors(
  macs: string[],
  invokeFn: <T>(cmd: string, args?: Record<string, unknown>) => Promise<T>
): Promise<number> {
  const todo = macs
    .map((m) => (m || '').toUpperCase().trim())
    .filter((m) => m.length >= 8 && !isRandomMac(m) && !RUST_OUI_CACHE.has(m));
  if (todo.length === 0) return 0;
  try {
    const res = await invokeFn<Record<string, string>>('resolve_mac_vendors_batch', { macs: todo });
    let count = 0;
    for (const [k, v] of Object.entries(res || {})) {
      if (v) { RUST_OUI_CACHE.set(k.toUpperCase(), v); count += 1; }
    }
    return count;
  } catch {
    return 0;
  }
}

const NFC_MFR_CODES: Record<string, string> = {
  '04': 'NXP Semiconductors', '02': 'STMicroelectronics', '05': 'Infineon',
  '07': 'Texas Instruments', '08': 'Fujitsu', '09': 'Matsushita', '16': 'Broadcom',
};

export function loadIdentityAliases(): Record<string, string> {
  try {
    const raw = localStorage.getItem(ALIAS_KEY);
    const parsed = raw ? JSON.parse(raw) : {};
    return parsed && typeof parsed === 'object' ? parsed : {};
  } catch {
    return {};
  }
}

export function setIdentityAlias(address: string, alias: string): void {
  const key = (address || '').toUpperCase().trim();
  if (!key) return;
  const map = loadIdentityAliases();
  const clean = alias.trim();
  if (clean) map[key] = clean;
  else delete map[key];
  localStorage.setItem(ALIAS_KEY, JSON.stringify(map));
}

export function isRandomMac(mac: string): boolean {
  const b0 = parseInt((mac || '').trim().slice(0, 2), 16);
  return !Number.isNaN(b0) && (b0 & 0x02) !== 0;
}

export function lookupBleCompany(manufHex: string): string {
  const h = (manufHex || '').toUpperCase().replace(/[^0-9A-F]/g, '');
  if (h.length < 4) return '';
  // BLE manufacturer data starts with little-endian uint16 company ID
  const le = `${h.slice(2, 4)}${h.slice(0, 2)}`;
  const be = h.slice(0, 4);
  return BLE_COMPANY_IDS[le] || BLE_COMPANY_IDS[be] || '';
}

export function lookupNfcVendor(uidHex: string): string {
  const h = (uidHex || '').toUpperCase().replace(/[^0-9A-F]/g, '');
  return h.length >= 2 ? (NFC_MFR_CODES[h.slice(0, 2)] || '') : '';
}

export function resolveIdentity(
  kind: IdentityKind,
  address: string,
  opts?: { broadcastName?: string; manufHex?: string; fingerprint?: string }
): IdentityResult {
  const addrKey = (address || '').toUpperCase().trim();
  const alias = addrKey ? loadIdentityAliases()[addrKey] : '';
  const rand = (kind === 'wifi' || kind === 'ble') && isRandomMac(addrKey);
  const exactHint = EXACT_MAC_HINTS[addrKey] || '';
  const rustVendor = !rand ? (RUST_OUI_CACHE.get(addrKey) || '') : '';
  const ouiVendor = !rand && addrKey.length >= 8 ? (OUI_TABLE[addrKey.slice(0, 8)] || '') : '';
  const bleVendor = kind === 'ble' ? lookupBleCompany(opts?.manufHex || '') : '';
  const nfcVendor = kind === 'nfc' ? lookupNfcVendor(addrKey) : '';
  const vendor = bleVendor || nfcVendor || exactHint || rustVendor || ouiVendor || (rand ? 'Randomized / Private' : '');

  if (alias) {
    return { name: alias, vendor: vendor || 'Unknown', source: 'ALIAS', randomized: rand };
  }
  const bcast = (opts?.broadcastName || '').trim();
  if (bcast && bcast !== '(no name)' && bcast !== '(hidden)') {
    return { name: bcast, vendor: vendor || 'Unknown', source: 'BROADCAST', randomized: rand };
  }
  const fp = (opts?.fingerprint || '').trim();
  if (fp) {
    return { name: fp, vendor: vendor || 'Unknown', source: 'MODEL', randomized: rand };
  }
  if (vendor && !rand) {
    return { name: `Unknown · ${vendor}`, vendor, source: 'VENDOR', randomized: false };
  }
  if (rand) {
    const shortId = addrKey.replace(/:/g, '').slice(-4) || '----';
    return { name: `Random Device · ${shortId}`, vendor: 'Randomized / Private', source: 'RANDOM', randomized: true };
  }
  return { name: addrKey || 'Unknown', vendor: 'Unknown', source: 'UNKNOWN', randomized: false };
}
