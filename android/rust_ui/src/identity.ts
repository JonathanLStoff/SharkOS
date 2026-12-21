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

const OUI_TABLE: Record<string, string> = {
  'DC:A6:32': 'Raspberry Pi', 'B8:27:EB': 'Raspberry Pi', 'D8:3A:DD': 'Raspberry Pi', 'E4:5F:01': 'Raspberry Pi',
  '24:0A:C4': 'Espressif', '30:AE:A4': 'Espressif', '7C:9E:BD': 'Espressif', '1C:DB:D4': 'Espressif', 'A0:B7:65': 'Espressif', 'EC:62:60': 'Espressif',
  '80:E1:26': 'Flipper/ST', '0C:FA:22': 'Flipper',
  'D0:B5:C2': 'Apple', 'F0:18:98': 'Apple', 'A4:83:E7': 'Apple', '3C:22:FB': 'Apple', '28:CF:E9': 'Apple', 'F4:5C:89': 'Apple', 'BC:92:6B': 'Apple', '8C:85:90': 'Apple',
  '3C:5A:B4': 'Google', '54:60:09': 'Google', 'DC:EF:CA': 'Google', 'F8:8F:CA': 'Google', '18:B4:30': 'Google Nest',
  'B0:70:2D': 'Samsung', 'CC:07:AB': 'Samsung', '50:85:69': 'Samsung', 'E4:92:FB': 'Samsung',
  'C0:25:E9': 'TP-Link', '50:C7:BF': 'TP-Link', 'A4:2B:B0': 'TP-Link', '7C:8B:CA': 'TP-Link', '50:D4:F7': 'TP-Link', 'B0:BE:76': 'TP-Link',
  'A0:04:60': 'Netgear', '20:4E:7F': 'Netgear', 'C4:04:15': 'Netgear',
  '18:E8:29': 'Ubiquiti', '74:83:C2': 'Ubiquiti', 'F0:9F:C2': 'Ubiquiti', 'DC:9F:DB': 'Ubiquiti',
  '00:1A:1E': 'Aruba', '00:1B:54': 'Cisco', '00:25:9C': 'Cisco/Linksys', 'C8:D7:19': 'Linksys',
  '48:F1:7F': 'Intel', '00:0C:E7': 'MediaTek', '00:17:C4': 'MediaTek/Ralink', '00:E0:4C': 'Realtek',
  '04:D4:C4': 'ASUS', '2C:FD:A1': 'ASUS', '64:09:80': 'Xiaomi', '94:83:C4': 'GL.iNet',
  '44:65:0D': 'Amazon', 'FC:A6:67': 'Amazon', '68:54:FD': 'Amazon', 'B8:3E:59': 'Roku', '94:9F:3E': 'Sonos',
  '74:3E:2B': 'Flock/ALPR', 'B4:8A:0A': 'Flock/ALPR', '58:8E:81': 'Flock/ALPR', '48:E7:29': 'Flock/ALPR', 'E8:6B:EA': 'Flock/ALPR',
  '00:04:E2': 'Cradlepoint', '00:0A:E4': 'Motorola', '00:1A:A0': 'Dell/Police MDT', '00:24:8D': 'Axon/Law Enf.',
};

const BLE_COMPANY_IDS: Record<string, string> = {
  '004C': 'Apple', '0006': 'Microsoft', '00E0': 'Google', '0075': 'Samsung',
  '0059': 'Nordic Semi', '02E5': 'Espressif', '015D': 'Tile', '0047': 'Sony', '012D': 'Sony',
  '0087': 'Garmin', '0171': 'Amazon', '009E': 'Bose', '0057': 'Harman/JBL',
  '01AB': 'Meta', '058E': 'Meta', '00C4': 'LG', '000A': 'Qualcomm', '001D': 'Qualcomm',
  '01DA': 'Logitech', '0553': 'Nintendo', '02F2': 'GoPro', '0499': 'Ruuvi',
  '00D2': 'Dialog Semi', '000F': 'Broadcom', '000D': 'Texas Instruments', '0030': 'STMicroelectronics',
  '0157': 'Huami/Amazfit', '02B2': 'Oura', '0640': 'Whoop', '0397': 'LEGO',
};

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
  const ouiVendor = !rand && addrKey.length >= 8 ? (OUI_TABLE[addrKey.slice(0, 8)] || '') : '';
  const bleVendor = kind === 'ble' ? lookupBleCompany(opts?.manufHex || '') : '';
  const nfcVendor = kind === 'nfc' ? lookupNfcVendor(addrKey) : '';
  const vendor = bleVendor || nfcVendor || ouiVendor || (rand ? 'Randomized / Private' : '');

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
