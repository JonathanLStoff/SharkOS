import { invoke } from '@tauri-apps/api/core';
import { listen } from '@tauri-apps/api/event';
import { open, save } from '@tauri-apps/plugin-dialog';
import { readTextFile, writeFile } from '@tauri-apps/plugin-fs';
import Chart from 'chart.js/auto';
import { loadIdentityAliases, resolveIdentity, setIdentityAlias, type IdentityKind } from './identity';

// ── State & Persistent Storage Keys ─────────────────────────────────────────
const SAVED_MAC_KEY = 'sharkos_saved_mac';
const SAVED_NAME_KEY = 'sharkos_saved_name';
const SAVED_NFC_KEY = 'sharkos_saved_nfc';
const SAVED_IR_KEY = 'sharkos_saved_ir';
const SAVED_BLE_PROFILES_KEY = 'sharkos_ble_profiles_v1';
const SAVED_QUICK_PROFILES_KEY = 'sharkos_quick_profiles_v1';

let selectedMac = localStorage.getItem(SAVED_MAC_KEY) || '';
let selectedName = localStorage.getItem(SAVED_NAME_KEY) || '';
let isConnected = false;

interface SnifferPkt {
  ts: number;
  freq: number;
  mod: string;
  rssi: number;
  len: number;
  data: string;
  module: number;
  timings?: number[];
  net?: string;
  snr?: number;
}
const snifferPackets: SnifferPkt[] = [];
let selectedPktIdx = -1;
let inspectorMode: 'hex' | 'bin' | 'txt' = 'hex';
let lastNfcDump: any = null;
const waterfallRows: number[][] = [];

interface WifiCapFrame {
  t: number;
  src: string;
  dst: string;
  proto: string;
  sub: number;
  len: number;
  rssi: number;
  ch: number;
  hex?: string;
  info?: string;
}
const wifiCapFrames: WifiCapFrame[] = [];
let selectedWcapIdx = -1;

interface GovMatch {
  cat: string; // police | fire | ems | flock | gov
  why: string; // which field matched, e.g. "SSID regex"
}
interface BleDiscoveredItem {
  name: string;
  addr: string;
  rssi: number;
  manuf: string;
  svc: string;
  raw: string;
  gov?: GovMatch;
}
let bleDiscoveredCache: BleDiscoveredItem[] = [];

const GOV_CAT_LABEL: Record<string, string> = {
  police: 'POLICE', fire: 'FIRE', ems: 'EMS', flock: 'FLOCK ALPR', gov: 'GOV',
};

function govBadge(gov?: GovMatch): HTMLSpanElement | null {
  if (!gov) return null;
  const b = document.createElement('span');
  b.className = `badge gov gov-${gov.cat}`;
  b.textContent = GOV_CAT_LABEL[gov.cat] || gov.cat.toUpperCase();
  b.title = `Matched by ${gov.why}`;
  return b;
}
let bleRecording = false;
let bleRssiThreshold = -75;
let blePendingAddItem: BleDiscoveredItem | null = null;
let bleSliderDebounce: number | null = null;

interface BleRemoteButton {
  id: string;
  label: string;
  raw_hex: string;
  manufacturer: string;
  service_uuid: string;
  name: string;
  mac: string;
  spoof_mac: boolean;
  goes?: number;
  duration_ms?: number;
}
interface BleRemoteProfile {
  profile: string;
  buttons: BleRemoteButton[];
}

interface QuickProfile {
  id: string;
  kind: 'ble' | 'subghz' | 'ir' | 'wifi' | 'wave';
  title: string;
  subtitle: string;
  action: string;
  params: Record<string, unknown>;
}

const JAM_SUB_LABELS = [
  '303.9', '310.0', '315.0', '318.0', '345.0',
  '390.0', '418.0', '433.1', '433.9', '434.8', '462.6',
  '868.0', '868.4', '902.5', '915.0', '927.5',
];
const jammerAlerts: string[] = [];

// ── Toast & Chompy Mascot ───────────────────────────────────────────────────
let toastTimer: number | null = null;
function toast(msg: string) {
  const el = document.getElementById('toast');
  if (!el) return;
  el.textContent = msg;
  el.classList.add('show');
  if (toastTimer) window.clearTimeout(toastTimer);
  toastTimer = window.setTimeout(() => el.classList.remove('show'), 2500);
}

const chompyQuips = [
  '( ^‿^ ) ready to sniff! tap a module below',
  '( ◕‿◕ )ﾉ BLE fan blaster & profiles ready!',
  '( ⌐■_■ ) all-band jammer guard armed',
  '( ◉‿◉ ) Matrix-shark online — zero bloat!',
  '( ★‿★ ) tip: tap Diag to check all radios',
];
let quipIdx = 0;

function setMascot(moodTag: string, speech: string, ok = false) {
  const tag = document.getElementById('mascotMoodTag');
  const sp = document.getElementById('mascotSpeech');
  const qs = document.getElementById('homeQuickStatus');
  if (tag) {
    tag.textContent = moodTag;
    tag.classList.toggle('ok', ok);
    tag.classList.toggle('fail', /FAIL|ERR/.test(moodTag));
  }
  if (sp) sp.textContent = speech;
  if (qs) qs.textContent = moodTag;
}

let offlineDismissed = false;

function updateConnectGate() {
  const gate = document.getElementById('connectGateModal');
  const bleModal = document.getElementById('bleModal');
  if (!gate) return;
  if (isConnected) {
    offlineDismissed = false;
    gate.classList.remove('open');
    return;
  }
  const picking = !!bleModal?.classList.contains('open');
  const show = !offlineDismissed && !picking;
  gate.classList.toggle('open', show);
  const txt = document.getElementById('connectGateText');
  if (txt) {
    txt.textContent = selectedMac
      ? `Disconnected from ${selectedName || 'SharkOS'} (${selectedMac}). Auto-reconnecting in the background...`
      : 'No SharkOS device connected yet. Tap Connect BLE to pair.';
  }
}

let bleLinkStats: { rssi?: number; mtu?: number; attempts?: number; transport?: string } = {};

function updateBlePill() {
  const pill = document.getElementById('blePillBtn');
  const lbl = document.getElementById('blePillLabel');
  const cfg = document.getElementById('cfgDeviceText');
  if (pill) pill.classList.toggle('connected', isConnected);
  if (lbl) {
    if (isConnected) {
      if (bleLinkStats.transport === 'wifi_tcp') {
        lbl.textContent = 'Wi-Fi TCP · OK';
      } else {
        const rssiTxt = bleLinkStats.rssi ? ` ${bleLinkStats.rssi}` : '';
        const mtuTxt = bleLinkStats.mtu ? `·${bleLinkStats.mtu}` : '';
        lbl.textContent = `BLE${rssiTxt}${mtuTxt}` || 'SharkOS · OK';
      }
    } else if (selectedMac && (bleLinkStats.attempts || 0) > 0) {
      lbl.textContent = `Retry #${bleLinkStats.attempts}`;
    } else {
      lbl.textContent = selectedMac ? (selectedName || selectedMac) : 'Connect BLE';
    }
  }
  if (cfg) {
    cfg.textContent = selectedMac
      ? `Selected: ${selectedName || 'SharkOS'} (${selectedMac})`
      : 'No SharkOS device selected — tap Choose Device';
  }
  updateConnectGate();
}

// ── Navigation ──────────────────────────────────────────────────────────────
let activeTab = 'home';
const activeSubByGroup: Record<string, string> = { tools: 'subghz' };
let wifiScanTimer: number | null = null;
let wifiScanStartMs = 0;

function stopWifiScanTimer() {
  if (wifiScanTimer !== null) {
    window.clearInterval(wifiScanTimer);
    wifiScanTimer = null;
  }
}

function stopEspBackgroundScripts() {
  stopWifiScanTimer();
  if (isConnected && selectedMac) {
    sendCmd('sys.stop', undefined, true);
  }
}

function openTab(tabName: string, subName?: string) {
  const changedTab = tabName !== activeTab;
  const changedSub = subName !== undefined && subName !== activeSubByGroup[tabName];
  if (changedTab || changedSub) stopEspBackgroundScripts();
  activeTab = tabName;
  document.querySelectorAll<HTMLElement>('.nav-btn').forEach((b) => {
    b.classList.toggle('active', b.dataset.tab === tabName);
  });
  document.querySelectorAll<HTMLElement>('.tab-pane').forEach((p) => {
    p.classList.toggle('active', p.id === `tab-${tabName}`);
  });
  if (subName) applySub(tabName, subName);
}

function applySub(group: string, subName: string) {
  activeSubByGroup[group] = subName;
  const strip = document.querySelector(`.pill-strip[data-pill-group="${group}"]`);
  if (!strip) return;
  strip.querySelectorAll<HTMLElement>('.seg-pill').forEach((b) => {
    b.classList.toggle('active', b.dataset.sub === subName);
  });
  const parent = document.getElementById(`tab-${group}`);
  parent?.querySelectorAll<HTMLElement>('.sub-pane').forEach((p) => {
    p.classList.toggle('active', p.id === `sub-${subName}`);
  });
}

function openSub(group: string, subName: string) {
  if (subName !== activeSubByGroup[group]) stopEspBackgroundScripts();
  applySub(group, subName);
  const pill = document.querySelector(`.pill-strip[data-pill-group="${group}"] .seg-pill[data-sub="${subName}"]`) as HTMLElement | null;
  pill?.scrollIntoView({ behavior: 'smooth', inline: 'center', block: 'nearest' });
}

// ── Send Action Helper ──────────────────────────────────────────────────────
// Activity bar: one line of command state, visible on every screen.
function setActivity(kind: 'idle' | 'sending' | 'sent' | 'failed', text: string) {
  const chip = document.getElementById('actChip');
  const txt = document.getElementById('actText');
  if (!chip || !txt) return;
  const map = { idle: ['IDLE', ''], sending: ['SENDING', 'trace'], sent: ['SENT', 'rx'], failed: ['FAILED', 'fail'] } as const;
  const [label, cls] = map[kind];
  chip.textContent = label;
  chip.className = `chip ${cls}`;
  txt.textContent = text;
}

let failRetry: (() => void) | null = null;
function showFailReceipt(action: string, params: Record<string, unknown> | undefined, reason: string) {
  document.getElementById('failTitle')!.textContent = `${action} didn't reach SharkOS`;
  document.getElementById('failReason')!.textContent = `${reason}. Nothing was transmitted.`;
  failRetry = () => { sendCmd(action, params); };
  document.getElementById('failReceipt')!.classList.remove('hidden');
}
function hideFailReceipt() {
  failRetry = null;
  document.getElementById('failReceipt')?.classList.add('hidden');
}

type CmdHistEntry = { ts: number; action: string; params?: Record<string, unknown>; ok: boolean; ms: number; error?: string };
const cmdHistory: CmdHistEntry[] = [];
const TX_RISK_RE = /(\.send$|\.blast$|disruptor\.start|sys\.restart|emulate\.start|tx\.)/i;

function recordCmdHistory(entry: CmdHistEntry) {
  cmdHistory.unshift(entry);
  if (cmdHistory.length > 20) cmdHistory.pop();
  if (document.getElementById('cmdHistoryModal')?.classList.contains('open')) renderCmdHistory();
}

function renderCmdHistory() {
  const list = document.getElementById('cmdHistoryList');
  if (!list) return;
  if (cmdHistory.length === 0) {
    list.innerHTML = '<div class="diag-detail">No commands sent yet.</div>';
    return;
  }
  list.innerHTML = '';
  for (const item of cmdHistory) {
    const isRisky = TX_RISK_RE.test(item.action);
    const row = document.createElement('div');
    row.className = 'list-row';
    row.style.flexDirection = 'column';
    row.style.alignItems = 'stretch';
    row.style.gap = '4px';
    const top = document.createElement('div');
    top.style.display = 'flex';
    top.style.justifyContent = 'space-between';
    top.style.alignItems = 'center';
    top.innerHTML = `<span class="list-title" style="font-size:12px">${item.action}</span>`
      + `<span class="badge ${item.ok ? 'ok' : (isRisky ? 'warn' : 'fail')}">${item.ok ? `${item.ms}ms` : 'ERR'}</span>`;
    const meta = document.createElement('div');
    meta.className = 'diag-detail';
    meta.style.fontFamily = 'var(--font-mono)';
    meta.style.fontSize = '10px';
    meta.style.wordBreak = 'break-all';
    const t = new Date(item.ts).toLocaleTimeString();
    meta.textContent = `${t}${item.params ? ' · ' + JSON.stringify(item.params).slice(0, 90) : ''}${item.error ? ' · ' + item.error : ''}`;
    const btns = document.createElement('div');
    btns.className = 'row';
    btns.style.gap = '6px';
    const copyBtn = document.createElement('button');
    copyBtn.type = 'button';
    copyBtn.className = 'btn sm ghost grow';
    copyBtn.textContent = 'Copy JSON';
    copyBtn.onclick = async () => {
      const payload = JSON.stringify({ command: item.action, params: item.params || {} });
      try { await navigator.clipboard.writeText(payload); toast('Command JSON copied'); } catch { toast('Copy failed'); }
    };
    const rerunBtn = document.createElement('button');
    rerunBtn.type = 'button';
    rerunBtn.className = `btn sm ${isRisky ? 'amber' : 'primary'} grow`;
    rerunBtn.textContent = isRisky ? 'Re-run TX' : 'Re-run';
    rerunBtn.onclick = async () => {
      document.getElementById('cmdHistoryModal')?.classList.remove('open');
      await sendCmd(item.action, item.params);
    };
    btns.appendChild(copyBtn);
    btns.appendChild(rerunBtn);
    row.appendChild(top);
    row.appendChild(meta);
    row.appendChild(btns);
    list.appendChild(row);
  }
}

function validateCommandParams(action: string, params?: Record<string, unknown>): string | null {
  if (!params) {
    if (action === 'subghz.packet.send') return 'Missing required field: data';
    if (action === 'tx.power.set') return 'Missing required fields: radio, value';
    return null;
  }
  if (action === 'subghz.packet.send') {
    const f = Number(params.frequency_mhz ?? (params.frequency_khz ? Number(params.frequency_khz) / 1000 : NaN));
    if (!Number.isFinite(f) || f < 300 || f > 928) return 'frequency_mhz must be 300–928 MHz';
    const data = String(params.data ?? '').replace(/\s+/g, '');
    if (!/^[0-9a-fA-F]{2,256}$/.test(data)) return 'data must be valid hex (2–256 chars)';
  }
  if (action === 'tx.power.set') {
    if (typeof params.radio !== 'string' || !params.radio.trim()) return 'Missing required field: radio';
    const v = Number(params.value);
    if (!Number.isFinite(v) || v < -30 || v > 22) return 'TX power value out of range (-30..22)';
  }
  if (params.low_mhz !== undefined && params.high_mhz !== undefined) {
    const lo = Number(params.low_mhz), hi = Number(params.high_mhz);
    if (!Number.isFinite(lo) || !Number.isFinite(hi) || lo <= 0 || hi < lo) return 'Invalid frequency range (low ≤ high)';
  }
  if (params.channel !== undefined) {
    const ch = Number(params.channel);
    if (!Number.isFinite(ch) || ch < 1 || ch > 165) return 'Channel must be 1–165';
  }
  return null;
}

async function sendCmd(action: string, params?: Record<string, unknown>, silent = false): Promise<string | null> {
  const schemaErr = validateCommandParams(action, params);
  if (schemaErr) {
    if (!silent) {
      setActivity('failed', `${action} · ${schemaErr}`);
      toast(schemaErr);
    }
    return null;
  }
  if (!selectedMac) {
    if (!silent) {
      setActivity('failed', `${action} · no device selected`);
      toast('Select a SharkOS BLE device first');
      openBleModal();
    }
    return null;
  }
  // The control the user just pressed shows Sending → Sent / Failed in place.
  const ae = document.activeElement;
  const btn = !silent && ae instanceof HTMLButtonElement && ae.classList.contains('btn') ? ae : null;
  if (!silent) setActivity('sending', action);
  if (btn) { btn.classList.remove('is-sent', 'is-failed'); btn.classList.add('is-sending'); }
  const t0 = performance.now();
  try {
    const res = await invoke<string>('run_action', {
      action,
      macaddy: selectedMac,
      params: params ? JSON.stringify(params) : null,
    });
    isConnected = true;
    updateBlePill();
    const ms = Math.round(performance.now() - t0);
    recordCmdHistory({ ts: Date.now(), action, params, ok: true, ms });
    if (!silent) { setActivity('sent', `${action} · accepted ${ms} ms`); hideFailReceipt(); }
    if (btn) {
      btn.classList.remove('is-sending');
      btn.classList.add('is-sent');
      window.setTimeout(() => btn.classList.remove('is-sent'), 1500);
    }
    return res;
  } catch (e) {
    const reason = String(e).slice(0, 60);
    recordCmdHistory({ ts: Date.now(), action, params, ok: false, ms: Math.round(performance.now() - t0), error: reason });
    if (!silent) {
      setActivity('failed', `${action} · ${reason}`);
      showFailReceipt(action, params, reason);
      toast(`BLE error: ${String(e).slice(0, 48)}`);
    }
    if (btn) {
      btn.classList.remove('is-sending');
      btn.classList.add('is-failed');
      window.setTimeout(() => btn.classList.remove('is-failed'), 3000);
    }
    return null;
  }
}

// ── Persistent Profiles Helpers (BLE Remotes + Universal Quick Profiles) ────
function loadBleProfiles(): BleRemoteProfile[] {
  try { return JSON.parse(localStorage.getItem(SAVED_BLE_PROFILES_KEY) || '[]'); }
  catch { return []; }
}
function saveBleProfiles(list: BleRemoteProfile[]) {
  localStorage.setItem(SAVED_BLE_PROFILES_KEY, JSON.stringify(list));
}
function loadQuickProfiles(): QuickProfile[] {
  try { return JSON.parse(localStorage.getItem(SAVED_QUICK_PROFILES_KEY) || '[]'); }
  catch { return []; }
}
function saveQuickProfiles(list: QuickProfile[]) {
  localStorage.setItem(SAVED_QUICK_PROFILES_KEY, JSON.stringify(list));
}

function addQuickProfile(item: Omit<QuickProfile, 'id'>) {
  const list = loadQuickProfiles();
  list.push({ ...item, id: `${Date.now()}_${Math.random().toString(36).slice(2, 6)}` });
  saveQuickProfiles(list.slice(-40));
  renderHomeProfiles();
}

function renderBleProfilesUI() {
  const profiles = loadBleProfiles();
  const sel = document.getElementById('bleProfSelect') as HTMLSelectElement | null;
  const nameIn = document.getElementById('bleProfName') as HTMLInputElement | null;
  const pad = document.getElementById('bleRemotePad');
  if (!sel || !pad) return;

  const prevSelected = sel.value || nameIn?.value || (profiles[0]?.profile ?? '');
  sel.innerHTML = '';
  if (profiles.length === 0) {
    const opt = document.createElement('option');
    opt.value = '';
    opt.textContent = '(No saved remotes yet)';
    sel.appendChild(opt);
    pad.innerHTML = '<div class="diag-detail" style="grid-column:1/-1">Scan or enter your fan remote hex above, name the button, and tap 💾 Save Button.</div>';
    return;
  }

  let activeProf = profiles.find((p) => p.profile === prevSelected) || profiles[0];
  profiles.forEach((p) => {
    const opt = document.createElement('option');
    opt.value = p.profile;
    opt.textContent = `${p.profile} (${p.buttons.length} btn)`;
    if (p.profile === activeProf.profile) opt.selected = true;
    sel.appendChild(opt);
  });
  if (nameIn && activeProf) nameIn.value = activeProf.profile;

  pad.innerHTML = '';
  activeProf.buttons.forEach((btn) => {
    const card = document.createElement('div');
    card.className = 'hub-card';
    card.style.position = 'relative';
    card.innerHTML = `
      <div class="hub-card-head">
        <div class="hub-icon c-amber">⚡</div>
        <button class="btn sm danger" data-del-btn="${btn.id}" style="min-width:36px;padding:0 8px" aria-label="Delete button">✕</button>
      </div>
      <div class="hub-title"></div>
      <div class="hub-desc"></div>
    `;
    const goes = btn.goes || 1;
    card.querySelector('.hub-title')!.textContent = btn.label;
    card.querySelector('.hub-desc')!.textContent = `${(btn.raw_hex || btn.manufacturer || btn.name || '').slice(0, 16)}… · ${goes}×`;
    card.onclick = (ev) => {
      const target = ev.target as HTMLElement;
      if (target.dataset.delBtn) {
        ev.stopPropagation();
        const all = loadBleProfiles();
        const pf = all.find((x) => x.profile === activeProf.profile);
        if (pf) {
          pf.buttons = pf.buttons.filter((b) => b.id !== btn.id);
          saveBleProfiles(all.filter((x) => x.buttons.length > 0));
          renderBleProfilesUI();
          renderHomeProfiles();
        }
        return;
      }
      toast(`⚡ Blasting ${activeProf.profile}: ${btn.label} (${goes}×)`);
      sendCmd('ble.blast', {
        raw_hex: btn.raw_hex,
        manufacturer: btn.manufacturer,
        service_uuid: btn.service_uuid,
        name: btn.name,
        mac: btn.mac,
        spoof_mac: btn.spoof_mac,
        goes,
        max_power: true,
      });
    };
    pad.appendChild(card);
  });
}

let txConfirmSend: (() => void) | null = null;
function confirmTransmit(title: string, rows: [string, string][], onSend: () => void) {
  document.getElementById('txConfirmTitle')!.textContent = title;
  const dl = document.getElementById('txConfirmRows')!;
  dl.innerHTML = '';
  rows.forEach(([k, v]) => {
    const dt = document.createElement('dt'); dt.textContent = k;
    const dd = document.createElement('dd'); dd.textContent = v;
    dl.append(dt, dd);
  });
  txConfirmSend = onSend;
  document.getElementById('txConfirmModal')!.classList.add('open');
}
function closeTxConfirm() {
  txConfirmSend = null;
  document.getElementById('txConfirmModal')!.classList.remove('open');
}

function renderHomeProfiles() {
  const el = document.getElementById('homeProfilesList');
  if (!el) return;
  const bleProfiles = loadBleProfiles();
  const quick = loadQuickProfiles();

  const rows: { badge: string; title: string; sub: string; onRun: () => void; onDel: () => void }[] = [];

  bleProfiles.forEach((pf) => {
    pf.buttons.forEach((b) => {
      const goes = b.goes || 1;
      rows.push({
        badge: 'BLE ⚡',
        title: `${pf.profile} · ${b.label}`,
        sub: `Raw ${(b.raw_hex || b.manufacturer || b.name).slice(0, 22)} (${goes}×)`,
        onRun: () => {
          toast(`⚡ Blasting ${pf.profile}: ${b.label} (${goes}×)`);
          sendCmd('ble.blast', {
            raw_hex: b.raw_hex,
            manufacturer: b.manufacturer,
            service_uuid: b.service_uuid,
            name: b.name,
            mac: b.mac,
            spoof_mac: b.spoof_mac,
            goes,
            max_power: true,
          });
        },
        onDel: () => {
          const all = loadBleProfiles();
          const target = all.find((x) => x.profile === pf.profile);
          if (target) {
            target.buttons = target.buttons.filter((x) => x.id !== b.id);
            saveBleProfiles(all.filter((x) => x.buttons.length > 0));
            renderBleProfilesUI();
            renderHomeProfiles();
          }
        },
      });
    });
  });

  quick.forEach((q) => {
    rows.push({
      badge: q.kind.toUpperCase(),
      title: q.title,
      sub: q.subtitle,
      onRun: () => {
        toast(`▶ Running profile: ${q.title}`);
        sendCmd(q.action, q.params);
      },
      onDel: () => {
        saveQuickProfiles(loadQuickProfiles().filter((x) => x.id !== q.id));
        renderHomeProfiles();
      },
    });
  });

  // Home › Pinned replays: first 4 saved profiles, 1 tap to run. Full list lives in Captures.
  const pinned = document.getElementById('homePinnedList');
  if (pinned) {
    pinned.innerHTML = rows.length ? '' : '<div class="diag-detail">Nothing saved yet. Save a signal from any tool and it shows up here.</div>';
    rows.slice(0, 4).forEach((r) => {
      const b = document.createElement('button');
      b.className = 'btn amber';
      b.textContent = r.title;
      b.onclick = () => confirmTransmit(`Replay “${r.title}”`, [['Kind', r.badge], ['Details', r.sub]], r.onRun);
      pinned.appendChild(b);
    });
  }

  if (rows.length === 0) {
    el.innerHTML = '<div class="diag-detail">Save BLE Fan Remote buttons, Sub-GHz TX, IR, Wi-Fi beacons, or Waves as profiles for 1-tap replay.</div>';
    return;
  }

  el.innerHTML = '';
  rows.forEach((r) => {
    const row = document.createElement('div');
    row.className = 'list-row';
    row.innerHTML = `
      <div class="list-main">
        <div class="list-title"></div>
        <div class="list-sub"></div>
      </div>
      <div class="row" style="gap:6px">
        <span class="badge pass">${r.badge}</span>
        <button class="btn sm danger" style="min-width:36px;padding:0 8px" aria-label="Delete profile">✕</button>
      </div>
    `;
    row.querySelector('.list-title')!.textContent = r.title;
    row.querySelector('.list-sub')!.textContent = r.sub;
    (row.querySelector('button') as HTMLButtonElement).onclick = (ev) => {
      ev.stopPropagation();
      r.onDel();
    };
    row.onclick = () => confirmTransmit(`Replay “${r.title}”`, [['Kind', r.badge], ['Details', r.sub]], r.onRun);
    el.appendChild(row);
  });
}

async function syncProfilesToEsp() {
  const bundle = JSON.stringify({
    ble: loadBleProfiles(),
    quick: loadQuickProfiles(),
  });
  toast('Syncing profiles to ESP32 FFat...');
  await sendCmd('files.write', { path: '/profiles.json', content: bundle });
}

async function loadProfilesFromEsp() {
  toast('Loading /profiles.json from ESP32...');
  await sendCmd('files.read', { path: '/profiles.json' });
}

// ── Charts ──────────────────────────────────────────────────────────────────
function makeBarChart(canvasId: string, color: string | string[], yMin = -115, yMax = -10, xTitle = '', yTitle = '') {
  const ctx = document.getElementById(canvasId) as HTMLCanvasElement | null;
  if (!ctx) return null;
  return new Chart(ctx, {
    type: 'bar',
    data: {
      labels: [],
      datasets: [{ data: [], backgroundColor: color as any, borderRadius: 3 }],
    },
    options: {
      responsive: true,
      maintainAspectRatio: false,
      animation: false,
      plugins: {
        legend: { display: false },
        tooltip: {
          callbacks: {
            label: (c: any) => {
              const raw = c.raw;
              const val = Array.isArray(raw) ? raw[1] : raw;
              const unit = yTitle === 'dBm' ? ' dBm' : (yTitle === 'Activity (%)' ? '%' : '');
              const prefix = c.dataset?.label ? `${c.dataset.label}: ` : '';
              return `${prefix}${val}${unit}`;
            },
          },
        },
      },
      scales: {
        x: {
          ticks: { color: '#73a088', font: { size: 9 }, maxTicksLimit: 9 },
          grid: { display: false },
          title: xTitle ? { display: true, text: xTitle, color: '#73a088', font: { size: 9 } } : { display: false },
        },
        y: {
          min: yMin,
          max: yMax,
          ticks: { color: '#73a088', font: { size: 9 } },
          grid: { color: 'rgba(34,255,128,0.08)' },
          title: yTitle ? { display: true, text: yTitle, color: '#73a088', font: { size: 9 } } : { display: false },
        },
      },
    },
  });
}

function makeDualSubghzChart(canvasId: string) {
  const ctx = document.getElementById(canvasId) as HTMLCanvasElement | null;
  if (!ctx) return null;
  return new Chart(ctx, {
    type: 'bar',
    data: {
      labels: [],
      datasets: [
        { label: 'Radio 1', data: [], backgroundColor: 'rgba(56, 189, 248, 0.50)', borderRadius: 2, grouped: false },
        { label: 'Radio 2', data: [], backgroundColor: 'rgba(251, 146, 60, 0.50)', borderRadius: 2, grouped: false },
      ],
    },
    options: {
      responsive: true,
      maintainAspectRatio: false,
      animation: false,
      plugins: {
        legend: { display: true, labels: { color: '#8fbaa2', boxWidth: 10, font: { size: 10 } } },
        tooltip: {
          callbacks: {
            label: (c: any) => {
              const raw = c.raw;
              const val = Array.isArray(raw) ? raw[1] : raw;
              return `${c.dataset.label}: ${val} dBm`;
            },
          },
        },
      },
      scales: {
        x: {
          ticks: { color: '#73a088', font: { size: 9 }, maxTicksLimit: 9 },
          grid: { display: false },
          title: { display: true, text: 'Freq (MHz)', color: '#73a088', font: { size: 9 } },
        },
        y: {
          min: -115,
          max: -10,
          ticks: { color: '#73a088', font: { size: 9 } },
          grid: { color: 'rgba(34,255,128,0.08)' },
          title: { display: true, text: 'dBm', color: '#73a088', font: { size: 9 } },
        },
      },
    },
  });
}

function makeLineChart(canvasId: string, color: string, yMin = 0, yMax = 4096) {
  const ctx = document.getElementById(canvasId) as HTMLCanvasElement | null;
  if (!ctx) return null;
  return new Chart(ctx, {
    type: 'line',
    data: {
      labels: [],
      datasets: [{ data: [], borderColor: color, borderWidth: 2, pointRadius: 0, tension: 0.25 }],
    },
    options: {
      responsive: true,
      maintainAspectRatio: false,
      animation: false,
      plugins: { legend: { display: false } },
      scales: {
        x: { display: false },
        y: { min: yMin, max: yMax, ticks: { color: '#73a088', font: { size: 9 } }, grid: { color: 'rgba(34,255,128,0.08)' } },
      },
    },
  });
}

let subghzChart: Chart | null = null;
let jammerChart: Chart | null = null;
let wifiChart: Chart | null = null;
let nrfChart: Chart | null = null;
let scopeChart: Chart | null = null;
let sensorChart: Chart | null = null;

const subghzPointsR1 = new Map<string, number>();
const subghzPointsR2 = new Map<string, number>();
const nrfBins = new Array<number>(126).fill(0);
const apPreviewItems: { ts: string; title: string; sub: string; badge: string }[] = [];
let inspectorRecords: any[] = [];
let selectedInspIdx = -1;

function renderApPreview() {
  const el = document.getElementById('apCapturePreview');
  if (!el) return;
  const last20 = apPreviewItems.slice(-20).reverse();
  if (last20.length === 0) {
    el.innerHTML = '<div class="diag-detail">AP join/auth/traffic preview (shows last 20 items). Note: ESP32-S3 has 2.4 GHz b/g/n silicon (no 5 GHz ac / Wi-Fi 6 ax).</div>';
    return;
  }
  el.innerHTML = '';
  last20.forEach((item) => {
    const row = document.createElement('div');
    row.className = 'list-row';
    row.innerHTML = `<div class="list-main"><div class="list-title"></div><div class="list-sub"></div></div><span class="badge pass"></span>`;
    row.querySelector('.list-title')!.textContent = item.title;
    row.querySelector('.list-sub')!.textContent = `${item.ts} · ${item.sub}`;
    row.querySelector('.badge')!.textContent = item.badge;
    el.appendChild(row);
  });
}

async function appendApCaptureLines(lines: string[]) {
  const toggle = document.getElementById('apCaptureToggle') as HTMLInputElement | null;
  const pathIn = document.getElementById('apCapturePath') as HTMLInputElement | null;
  if (!toggle?.checked || !pathIn?.value.trim() || lines.length === 0) return;
  try {
    const bytes = await invoke<number>('append_capture_log', { path: pathIn.value.trim(), lines });
    const badge = document.getElementById('apCaptureSizeBadge');
    if (badge) {
      const mb = bytes / (1024 * 1024);
      badge.className = mb >= 480 ? 'badge warn' : 'badge pass';
      badge.textContent = mb >= 1 ? `${mb.toFixed(1)} MB / 512 MB` : `${Math.round(bytes / 1024)} KB / 512 MB`;
    }
  } catch (e) {
    toast(`Capture file: ${String(e)}`);
    if (toggle) toggle.checked = false;
  }
}

function renderInspectorRecords() {
  const list = document.getElementById('inspList');
  const detail = document.getElementById('inspDetail');
  const badge = document.getElementById('inspStatsBadge');
  if (badge) badge.textContent = `${inspectorRecords.length} records`;
  if (!list) return;
  if (inspectorRecords.length === 0) {
    list.innerHTML = '<div class="diag-detail">No matching records in capture file.</div>';
    if (detail) detail.textContent = 'Tap any record above to inspect full details and hex/ASCII payload.';
    return;
  }
  list.innerHTML = '';
  inspectorRecords.slice().reverse().forEach((rec, revIdx) => {
    const idx = inspectorRecords.length - 1 - revIdx;
    const row = document.createElement('div');
    row.className = `list-row ${idx === selectedInspIdx ? 'selected' : ''}`;
    row.innerHTML = `<div class="list-main"><div class="list-title"></div><div class="list-sub"></div></div><span class="badge pass"></span>`;
    const title = rec.info || rec.type || rec.proto || 'Record';
    const sub = rec.mac ? `${rec.mac} ${rec.ip || ''}` : `${rec.src || ''} → ${rec.dst || ''}`;
    row.querySelector('.list-title')!.textContent = String(title);
    row.querySelector('.list-sub')!.textContent = sub.trim() || JSON.stringify(rec).slice(0, 48);
    row.querySelector('.badge')!.textContent = rec.ch ? `ch${rec.ch}` : (rec.proto || rec.type || 'LOG');
    row.onclick = () => {
      selectedInspIdx = idx;
      renderInspectorRecords();
      if (detail) {
        let txt = JSON.stringify(rec, null, 2);
        if (typeof rec.hex === 'string' && rec.hex.length >= 2) {
          const bytes: number[] = [];
          for (let i = 0; i + 1 < rec.hex.length; i += 2) bytes.push(parseInt(rec.hex.slice(i, i + 2), 16));
          const ascii = bytes.map((b) => (b >= 32 && b <= 126 ? String.fromCharCode(b) : '.')).join('');
          txt += `\n\nASCII:\n${ascii}`;
        }
        detail.textContent = txt;
      }
    };
    list.appendChild(row);
  });
}

// ── Renderers ───────────────────────────────────────────────────────────────
function addDiagCard(container: HTMLElement, name: string, detail: string, state: 'pass' | 'fail' | 'nc' | 'warn', badgeText: string) {
  const div = document.createElement('div');
  div.className = 'diag-item';
  div.innerHTML = `<div><div class="diag-name"></div><div class="diag-detail"></div></div><span class="badge ${state}"></span>`;
  div.querySelector('.diag-name')!.textContent = name;
  div.querySelector('.diag-detail')!.textContent = detail;
  div.querySelector('.badge')!.textContent = badgeText;
  container.appendChild(div);
}

function showBootDiag(obj: any) {
  (window as any).__lastBootDiag = obj;
  const banner = document.getElementById('diagBanner');
  const title = document.getElementById('diagTitle');
  const sub = document.getElementById('diagSubtitle');
  const badge = document.getElementById('diagOverallBadge');
  const cards = document.getElementById('diagCards');
  if (!cards) return;

  const pass = obj.overall === 'pass';
  if (banner) banner.className = `diag-banner ${pass ? '' : 'fail'}`;
  if (title) {
    title.textContent = pass ? 'BOOT DIAGNOSTICS PASSED' : 'BOOT DIAGNOSTICS FAILED';
    title.style.color = pass ? 'var(--green)' : '#ff6b6b';
  }
  if (sub) sub.textContent = `Live real-world hardware check · Mod: ${obj.cc_mod || '2-FSK'}`;
  if (badge) {
    badge.className = `badge ${pass ? 'pass' : 'fail'}`;
    badge.textContent = pass ? 'PASS' : 'FAIL';
  }

  cards.innerHTML = '';
  const st = (v: any): 'pass' | 'fail' | 'nc' => (v === 'nc' ? 'nc' : (v === 'pass' || v === 'ok' || v === 'tx_ok' || v === 'loopback' ? 'pass' : 'fail'));

  addDiagCard(cards, 'CC1101 1 → 2 RF', `RSSI ${obj.rssi_12 ?? '?'} dBm`, st(obj.cc1101_1to2), String(obj.cc1101_1to2 || '?').toUpperCase());
  addDiagCard(cards, 'CC1101 2 → 1 RF', `RSSI ${obj.rssi_21 ?? '?'} dBm`, st(obj.cc1101_2to1), String(obj.cc1101_2to1 || '?').toUpperCase());
  addDiagCard(cards, 'BLE Scan', `${obj.ble_cnt ?? 0} real devices found`, st(obj.ble_scan), String(obj.ble_scan || '?').toUpperCase());
  addDiagCard(cards, 'BLE Emulator', 'Adv start + SharkOS restore', st(obj.ble_emu), String(obj.ble_emu || '?').toUpperCase());
  addDiagCard(cards, 'Wi-Fi 2.4 GHz Scan', `${obj.wifi_cnt ?? 0} real APs found`, st(obj.wifi_scan), String(obj.wifi_scan || '?').toUpperCase());
  addDiagCard(cards, 'NFC (PN532)', 'Live FW & ISO14443A RF poll', st(obj.nfc), obj.nfc === 'pass' ? 'PASS' : 'N/C');
  addDiagCard(cards, 'LoRa (LLCC68)', obj.lora === 'pass' ? `RSSI ${obj.lora_rssi} dBm` : 'Optional / N/C', st(obj.lora), obj.lora === 'pass' ? 'PASS' : 'N/C');
  addDiagCard(cards, 'IR TX/RX', 'GPIO38 TX / GPIO39 RX', st(obj.ir), String(obj.ir || 'N/C').toUpperCase());
  addDiagCard(cards, 'nRF24 (2.4 GHz)', 'Optional SPI radio', st(obj.nrf24), obj.nrf24 === 'pass' ? 'PASS' : 'N/C');
  addDiagCard(cards, 'ADC (GPIO3)', `Raw avg ${obj.adc ?? '?'}`, 'pass', `${obj.adc ?? '-'}`);

  setMascot(pass ? 'DIAG OK' : 'DIAG FAIL', pass ? '( ★‿★ ) all core radios passed!' : '( ⊙_⊙ )! a radio test failed — check Diag', pass);
  isConnected = true;
  updateBlePill();
}

function showDeviceStatus(obj: any) {
  const cards = document.getElementById('diagCards');
  const title = document.getElementById('diagTitle');
  const sub = document.getElementById('diagSubtitle');
  const badge = document.getElementById('diagOverallBadge');
  if (!cards) return;

  if (title) title.textContent = 'DEVICE RADIO STATUS';
  if (sub) sub.textContent = `Uptime ${obj.uptime_sec ?? 0}s · Paired: ${obj.ble_paired ? 'Yes' : 'No'}`;
  if (badge) { badge.className = 'badge pass'; badge.textContent = 'LIVE'; }
  cards.innerHTML = '';

  const r = obj.radios || {};
  addDiagCard(cards, 'CC1101 #1', 'FSPI / 433 MHz', r.cc1101_1 === 'ok' ? 'pass' : 'fail', String(r.cc1101_1 || '?').toUpperCase());
  addDiagCard(cards, 'CC1101 #2', 'HSPI / 433 MHz', r.cc1101_2 === 'ok' ? 'pass' : 'fail', String(r.cc1101_2 || '?').toUpperCase());
  addDiagCard(cards, 'LoRa (LLCC68)', 'HSPI / 915 MHz', r.lora === 'ok' ? 'pass' : 'nc', r.lora === 'ok' ? 'OK' : 'N/C');
  addDiagCard(cards, 'NFC (PN532)', 'FSPI / 13.56 MHz', r.nfc === 'ok' ? 'pass' : 'nc', r.nfc === 'ok' ? 'OK' : 'N/C');
  addDiagCard(cards, 'nRF24', '2.4 GHz', r.nrf24 === 'ok' ? 'pass' : 'nc', r.nrf24 === 'ok' ? 'OK' : 'N/C');
  addDiagCard(cards, 'IR TX/RX', 'GPIO38 / GPIO39', r.ir === 'ok' ? 'pass' : 'nc', r.ir === 'ok' ? 'OK' : 'N/C');
  openTab('device');
}

function renderJammerReport(j: any) {
  const banner = document.getElementById('jammerBanner');
  const title = document.getElementById('jammerTitle');
  const detail = document.getElementById('jammerDetail');
  const modeBadge = document.getElementById('jammerModeBadge');
  const dutyBadge = document.getElementById('jammerDutyBadge');
  const grid = document.getElementById('jammerBandsGrid');
  const log = document.getElementById('jammerLog');

  const mode: string = j.mode || 'clear';
  const thresh: number = j.thresh ?? -62;
  const isAlert = mode === 'targeted' || mode === 'sweep';

  if (banner) banner.className = `diag-banner ${isAlert ? 'fail' : ''}`;
  if (title) {
    title.textContent = mode === 'sweep'
      ? '⚠ SWEEP / BARRAGE JAMMER DETECTED'
      : mode === 'targeted'
        ? '⚠ TARGETED JAMMER DETECTED'
        : 'SPECTRUM CLEAR — NO JAMMING';
    title.style.color = mode === 'sweep' || mode === 'targeted' ? 'var(--danger)' : 'var(--green)';
  }
  if (detail) detail.textContent = j.detail || '';
  if (modeBadge) {
    modeBadge.className = `badge ${mode === 'clear' ? 'pass' : (mode === 'sweep' ? 'warn' : 'fail')}`;
    modeBadge.textContent = mode.toUpperCase();
  }
  if (dutyBadge) {
    dutyBadge.className = `badge ${(j.sub_duty || 0) >= 60 ? 'fail' : 'pass'}`;
    dutyBadge.textContent = `${j.sub_duty ?? 0}% duty · ${j.sweep_hops ?? 0} hops`;
  }

  if (Array.isArray(j.bins) && jammerChart) {
    jammerChart.data.labels = JAM_SUB_LABELS;
    jammerChart.data.datasets[0].data = j.bins.map((v: number) => [-115, Math.max(-115, v)]) as any;
    jammerChart.data.datasets[0].backgroundColor = j.bins.map((v: number) =>
      v >= thresh ? 'rgba(239, 68, 68, 0.92)' : (v >= thresh - 10 ? 'rgba(255, 159, 28, 0.85)' : 'rgba(0, 255, 102, 0.75)')
    ) as any;
    jammerChart.update('none');
  }

  const b = j.bands || {};
  if (grid) {
    grid.innerHTML = '';
    const bandBadge = (dbm: number): ['pass' | 'fail' | 'warn', string] =>
      dbm >= thresh ? ['fail', `JAM ${dbm}dBm`] : (dbm >= thresh - 10 ? ['warn', `${dbm}dBm`] : ['pass', `${dbm}dBm`]);

    const [s315, t315] = bandBadge(b.sub315 ?? -105);
    addDiagCard(grid, '315 MHz ISM (303–345)', 'Garage / Fob / Security', s315, t315);

    const [s433, t433] = bandBadge(b.sub433 ?? -105);
    addDiagCard(grid, '433 MHz ISM (390–463)', `Duty ${j.sub_duty ?? 0}% · Remotes / GMRS`, s433, t433);

    const [s915, t915] = bandBadge(b.sub915 ?? -105);
    addDiagCard(grid, '868 / 915 MHz Sub-GHz', 'ISM / Telemetry / Drone link', s915, t915);

    if (b.lora !== undefined && b.lora > -125) {
      const [sL, tL] = bandBadge(b.lora);
      addDiagCard(grid, 'LoRa CSS (868–923 MHz)', 'LLCC68 ambient noise floor', sL, tL);
    } else {
      addDiagCard(grid, 'LoRa CSS (LLCC68)', 'Radio standby / N/C', 'nc', 'N/C');
    }

    const wifiJam = (b.wifi_deauth ?? 0) >= 4;
    addDiagCard(grid, 'Wi-Fi 2.4 GHz (Ch 1–13)', `Deauth frames: ${b.wifi_deauth ?? 0} · Peak ${b.wifi_peak ?? -95} dBm`, wifiJam ? 'fail' : 'pass', wifiJam ? 'DEAUTH!' : 'CLEAR');

    const bleJam = (b.ble_spam ?? 0) >= 6;
    addDiagCard(grid, 'BLE 2.4 GHz (Ch 37/38/39)', `Adv spam score: ${b.ble_spam ?? 0}`, bleJam ? 'fail' : 'pass', bleJam ? 'SPAM!' : 'CLEAR');

    if ((b.nrf_hot ?? -1) >= 0) {
      const nrfState = b.nrf_hot >= 16 ? 'warn' : (b.nrf_hot >= 4 ? 'fail' : 'pass');
      addDiagCard(grid, 'nRF24 Raw 2.4 GHz (126ch)', `${b.nrf_hot} ch > -64 dBm RPD`, nrfState, b.nrf_hot >= 4 ? `${b.nrf_hot} HOT` : 'CLEAR');
    } else {
      addDiagCard(grid, 'nRF24 Raw 2.4 GHz', 'Optional module N/C', 'nc', 'N/C');
    }

    const irJam = (b.ir_duty ?? 0) >= 75;
    const nfcJam = (b.nfc_ext ?? 0) === 1;
    addDiagCard(
      grid,
      'NFC 13.56 MHz & IR 38 kHz',
      `NFC ext field: ${nfcJam ? 'ACTIVE' : 'off'} · IR carrier: ${b.ir_duty ?? 0}%`,
      irJam || nfcJam ? 'fail' : 'pass',
      irJam ? 'IR JAM' : (nfcJam ? 'HF FIELD' : 'CLEAR')
    );
  }

  if (isAlert) {
    const line = `[${new Date().toLocaleTimeString()}] ${mode.toUpperCase()}: ${j.detail}`;
    jammerAlerts.push(line);
    if (jammerAlerts.length > 40) jammerAlerts.shift();
    if (log) log.textContent = jammerAlerts.slice().reverse().join('\n');
    setMascot(mode === 'sweep' ? 'SWEEP JAM!' : 'JAM ALERT!', `( ⊙_⊙ )! ${j.detail}`, false);
    toast(`⚠ ${j.detail}`);
  } else if (log && jammerAlerts.length === 0) {
    log.textContent = `[${new Date().toLocaleTimeString()}] CLEAR — ${j.detail}`;
  }
}

const OUI_TABLE: Record<string, string> = {
  'DC:A6:32': 'RaspberryPi', 'B8:27:EB': 'RaspberryPi', 'D8:3A:DD': 'RaspberryPi',
  '24:0A:C4': 'Espressif', '30:AE:A4': 'Espressif', '7C:9E:BD': 'Espressif', '1C:DB:D4': 'Espressif',
  '80:E1:26': 'Flipper/ST', '0C:FA:22': 'Flipper', 'D0:B5:C2': 'Apple',
  'F0:18:98': 'Apple', 'A4:83:E7': 'Apple', '3C:22:FB': 'Apple', '28:CF:E9': 'Apple',
  '3C:5A:B4': 'Google', '54:60:09': 'Google', 'DC:EF:CA': 'Google',
  'B0:70:2D': 'Samsung', 'CC:07:AB': 'Samsung', '50:85:69': 'Samsung',
  'C0:25:E9': 'TP-Link', '50:C7:BF': 'TP-Link', 'A4:2B:B0': 'TP-Link',
  'A0:04:60': 'Netgear', '20:4E:7F': 'Netgear', '48:F1:7F': 'Intel',
};

function lookupOui(mac: string): string {
  const id = resolveIdentity('wifi', mac);
  return id.vendor || (mac || '').toUpperCase().trim().slice(0, 8) || 'Unknown';
}

function classifyBleDevice(d: BleDiscoveredItem): string {
  const m = (d.manuf || '').toUpperCase();
  const s = (d.svc || '').toUpperCase();
  const n = (d.name || '').toUpperCase();
  if (n.includes('SHARKFAP') || s.includes('FE60')) return 'Flipper SharkFAP';
  if (m.startsWith('4C001219')) return 'AirTag';
  if (m.startsWith('4C0007')) return 'FindMy / Audio';
  if (m.startsWith('4C000215')) return 'iBeacon';
  if (s.includes('FEED')) return 'Tile Tracker';
  if (s.includes('FD5A')) return 'Samsung SmartTag';
  if (m.startsWith('060001')) return 'MS SwiftPair';
  return '';
}

function decodeSubGhzPacket(p: SnifferPkt): string {
  if (p.mod === 'LoRa' && p.data && p.data.length >= 10) {
    if (p.net === 'LoRaWAN') {
      const mhdr = parseInt(p.data.slice(0, 2), 16);
      const mtypes = ['JoinReq', 'JoinAcc', 'UnconfUp', 'UnconfDn', 'ConfUp', 'ConfDn', 'RFU', 'Prop'];
      const devAddr = p.data.slice(8, 10) + p.data.slice(6, 8) + p.data.slice(4, 6) + p.data.slice(2, 4);
      return `LoRaWAN ${(mtypes[(mhdr >> 5) & 7] || 'Frame')} DevAddr=${devAddr} SNR=${p.snr ?? '?'}`;
    }
    if (p.net === 'Meshtastic' && p.data.length >= 16) {
      return `Meshtastic To=${p.data.slice(0, 8)} From=${p.data.slice(8, 16)} SNR=${p.snr ?? '?'}`;
    }
    return `LoRa ${p.net || 'CSS'} SNR=${p.snr ?? '?'}`;
  }
  if (p.timings && p.timings.length >= 6) {
    const pos = p.timings.filter((v) => v > 0);
    const mn = pos.length ? Math.min(...pos) : 0;
    const mx = pos.length ? Math.max(...pos) : 0;
    const ratio = mn > 0 ? (mx / mn) : 0;
    if (mn >= 220 && mn <= 550 && ratio >= 2.3 && ratio <= 3.9) return `Princeton / EV1527 OOK (~${mn}us)`;
    if (mn >= 200 && mn <= 420 && ratio >= 1.7 && ratio <= 2.3) return `CAME / Nice FLO OOK (~${mn}us)`;
    return `Raw OOK (${p.timings.length} edges, ${mn}..${mx}us)`;
  }
  if (p.data && p.data.length >= 16 && p.len <= 10) return 'KeeLoq / Fixed 64-bit Frame';
  return `${p.mod} Carrier / Telemetry`;
}

function drawPulseWaveCanvas(timings: number[] | undefined, hex: string) {
  const cv = document.getElementById('pulseWaveCanvas') as HTMLCanvasElement | null;
  if (!cv) return;
  const w = cv.clientWidth || 300;
  const h = cv.clientHeight || 74;
  if (cv.width !== w) cv.width = w;
  if (cv.height !== h) cv.height = h;
  const ctx = cv.getContext('2d');
  if (!ctx) return;
  ctx.fillStyle = '#08120d';
  ctx.fillRect(0, 0, w, h);

  let pulses = timings && timings.length > 0 ? timings : [];
  if (pulses.length === 0 && hex) {
    // Reconstruct NRZ digital bit pulses from hex bytes so bytes visualize as waveform
    const synth: number[] = [];
    for (let i = 0; i < Math.min(hex.length, 16); i++) {
      const nib = parseInt(hex[i], 16) || 0;
      for (let b = 3; b >= 0; b--) {
        const bit = (nib >> b) & 1;
        synth.push(bit ? 400 : -400);
      }
    }
    pulses = synth;
  }
  if (pulses.length === 0) {
    ctx.fillStyle = '#4d7c5f';
    ctx.font = '11px monospace';
    ctx.fillText('No timing/pulse samples for this packet', 10, h / 2 + 4);
    return;
  }

  const totalDur = pulses.reduce((acc, v) => acc + Math.max(80, Math.abs(v)), 0) || 1;
  ctx.strokeStyle = '#3dff8f';
  ctx.lineWidth = 2;
  ctx.beginPath();
  let x = 4;
  const yHi = 14;
  const yLo = h - 14;
  let prevY = pulses[0] > 0 ? yHi : yLo;
  ctx.moveTo(x, prevY);
  for (const dur of pulses) {
    const y = dur > 0 ? yHi : yLo;
    if (y !== prevY) { ctx.lineTo(x, y); prevY = y; }
    x += (Math.max(80, Math.abs(dur)) / totalDur) * (w - 8);
    ctx.lineTo(x, y);
  }
  ctx.stroke();
}

function drawSubghzWaterfall(sortedKeys: string[], r1: Map<string, number>, r2: Map<string, number>) {
  const cv = document.getElementById('subghzWaterfallCanvas') as HTMLCanvasElement | null;
  if (!cv || sortedKeys.length === 0) return;
  const w = cv.clientWidth || 300;
  const h = cv.clientHeight || 82;
  if (cv.width !== w) cv.width = w;
  if (cv.height !== h) cv.height = h;
  const row = sortedKeys.map((k) => Math.max(r1.get(k) ?? -115, r2.get(k) ?? -115));
  waterfallRows.unshift(row);
  if (waterfallRows.length > 26) waterfallRows.length = 26;
  const ctx = cv.getContext('2d');
  if (!ctx) return;
  ctx.fillStyle = '#030806';
  ctx.fillRect(0, 0, w, h);
  const rh = Math.max(2, h / 26);
  const cw = Math.max(2, w / Math.max(1, row.length));
  waterfallRows.forEach((r, ri) => {
    const y = ri * rh;
    r.forEach((rssi, ci) => {
      const norm = Math.max(0, Math.min(1, (rssi + 110) / 70));
      const hue = Math.round(220 - norm * 220);
      ctx.fillStyle = `hsl(${hue}, 90%, ${Math.round(14 + norm * 44)}%)`;
      ctx.fillRect(ci * cw, y, Math.ceil(cw), Math.ceil(rh));
    });
  });
}

function renderWifiClientsAndEapol() {
  const list = document.getElementById('wifiClientsList');
  const badge = document.getElementById('wifiClientCountBadge');
  const eBadge = document.getElementById('wcapEapolBadge');
  const clients = new Map<string, { bssid: string; ch: number; rssi: number; eapol: boolean; count: number }>();
  let eapolHits = 0;

  for (const f of wifiCapFrames) {
    const isEapol = (f.hex || '').toUpperCase().includes('888E') || (f.info || '').includes('EAPOL');
    if (isEapol) eapolHits++;
    const src = (f.src || '').toUpperCase();
    if (!src || src === 'FF:FF:FF:FF:FF:FF' || src === '00:00:00:00:00:00') continue;
    const prev = clients.get(src);
    const dst = (f.dst || '').toUpperCase();
    const targetBssid = dst !== 'FF:FF:FF:FF:FF:FF' ? dst : (prev?.bssid || '(Probe Broadcast)');
    clients.set(src, {
      bssid: targetBssid,
      ch: f.ch || prev?.ch || 0,
      rssi: f.rssi ?? prev?.rssi ?? -90,
      eapol: Boolean(prev?.eapol || isEapol),
      count: (prev?.count || 0) + 1,
    });
  }
  if (eBadge) {
    eBadge.textContent = `${eapolHits} EAPOL`;
    eBadge.className = eapolHits > 0 ? 'badge warn' : 'badge nc';
  }
  if (badge) badge.textContent = `${clients.size} STAs`;
  if (!list) return;
  if (clients.size === 0) {
    list.innerHTML = '<div class="diag-detail">Capture frames or scan APs to resolve MAC vendors, client associations &amp; EAPOL/PMKID hits.</div>';
    return;
  }
  list.innerHTML = '';
  Array.from(clients.entries()).slice(-25).reverse().forEach(([sta, info]) => {
    const row = document.createElement('div');
    row.className = 'list-row';
    const vendor = lookupOui(sta);
    row.innerHTML = `<div class="list-main"><div class="list-title"></div><div class="list-sub"></div></div><span class="badge ${info.eapol ? 'warn' : 'pass'}"></span>`;
    row.querySelector('.list-title')!.textContent = `${sta} (${vendor})`;
    row.querySelector('.list-sub')!.textContent = `→ ${info.bssid} · ch${info.ch} · ${info.count} pkts`;
    row.querySelector('.badge')!.textContent = info.eapol ? 'EAPOL' : `${info.rssi}dBm`;
    list.appendChild(row);
  });
}

function openBleAddModal(item: BleDiscoveredItem) {
  blePendingAddItem = item;
  const modal = document.getElementById('bleAddBtnModal');
  const preview = document.getElementById('bleAddPktPreview');
  const remInput = document.getElementById('bleAddRemoteName') as HTMLInputElement | null;
  const btnInput = document.getElementById('bleAddButtonName') as HTMLInputElement | null;
  const profSel = document.getElementById('bleProfSelect') as HTMLSelectElement | null;
  const profName = document.getElementById('bleProfName') as HTMLInputElement | null;
  if (preview) {
    preview.textContent = `MAC: ${item.addr || 'unknown'} · ${item.rssi} dBm · RAW: ${item.raw || item.manuf || item.name || '(empty)'}`;
  }
  if (remInput) {
    remInput.value = (profSel?.value || profName?.value || 'My BLE Remote').trim() || 'My BLE Remote';
  }
  if (btnInput) {
    btnInput.value = '';
  }
  modal?.classList.add('open');
  window.setTimeout(() => btnInput?.focus(), 60);
}

function closeBleAddModal() {
  blePendingAddItem = null;
  document.getElementById('bleAddBtnModal')?.classList.remove('open');
}

function renderBleDeviceList() {
  const list = document.getElementById('bleList');
  const badge = document.getElementById('bleCountBadge');
  const filter = ((document.getElementById('bleFilterInput') as HTMLInputElement | null)?.value || '').trim().toUpperCase();
  const filtered = bleDiscoveredCache
    .filter((d) => d.rssi >= bleRssiThreshold)
    .filter((d) => !filter || `${d.name} ${d.addr} ${d.manuf} ${d.raw} ${d.svc}`.toUpperCase().includes(filter))
    .filter((d) => {
      if (bleIdFilter === 'all') return true;
      const id = resolveIdentity('ble', d.addr, { broadcastName: d.name, manufHex: d.manuf, fingerprint: classifyBleDevice(d) });
      if (bleIdFilter === 'named') return id.source === 'ALIAS' || id.source === 'BROADCAST' || id.source === 'MODEL';
      if (bleIdFilter === 'vendor') return id.source === 'VENDOR';
      if (bleIdFilter === 'random') return id.randomized;
      return true;
    })
    .sort((a, b) => b.rssi - a.rssi);

  if (badge) {
    badge.textContent = `${bleRecording ? 'REC · ' : ''}${filtered.length}/${bleDiscoveredCache.length} pkts`;
    badge.className = bleRecording ? 'badge warn' : (filtered.length > 0 ? 'badge pass' : 'badge nc');
  }
  if (!list) return;
  if (filtered.length === 0) {
    list.innerHTML = `<div class="diag-detail">No packets ≥ ${bleRssiThreshold} dBm yet. Tap ● Start Recording, hold your remote close, or lower the threshold slider.</div>`;
    return;
  }

  list.innerHTML = '';
  filtered.forEach((d) => {
    const row = document.createElement('div');
    row.className = 'list-row';
    const tracker = classifyBleDevice(d);
    const ident = resolveIdentity('ble', d.addr, { broadcastName: d.name, manufHex: d.manuf, fingerprint: tracker });
    const label = ident.name;
    const rawPreview = `[${ident.source}] ${ident.vendor !== 'Unknown' ? `${ident.vendor} · ` : ''}${tracker ? `[${tracker}] ` : ''}${d.gov ? `[match: ${d.gov.why}] ` : ''}${d.raw ? `RAW: ${d.raw.slice(0, 22)}${d.raw.length > 22 ? '…' : ''}` : (d.manuf || '')} · ${d.rssi}dBm`;
    row.innerHTML = `
      <div class="list-main">
        <div class="list-title"></div>
        <div class="list-sub"></div>
      </div>
      <div class="row" style="gap:5px;flex-shrink:0">
        <button class="btn sm amber" data-act="test" style="min-height:28px;padding:3px 8px">⚡ Test</button>
        <button class="btn sm primary" data-act="add" style="min-height:28px;padding:3px 8px">+ Add</button>
        <button class="btn sm danger" data-act="del" style="min-width:36px;padding:0 8px" title="Remove">✕</button>
      </div>
    `;
    row.querySelector('.list-title')!.textContent = `${label} (${d.addr})`;
    row.querySelector('.list-sub')!.textContent = rawPreview;
    const bleGov = govBadge(d.gov);
    if (bleGov) row.querySelector('.list-main')!.prepend(bleGov);

    (row.querySelector('[data-act="test"]') as HTMLButtonElement).onclick = (ev) => {
      ev.stopPropagation();
      toast(`⚡ Testing 1× @ MAX power (${d.raw ? `${d.raw.length / 2}B` : label})`);
      sendCmd('ble.blast', {
        raw_hex: d.raw || '',
        manufacturer: d.manuf || '',
        service_uuid: d.svc || '',
        name: d.name && d.name !== '(no name)' ? d.name : '',
        mac: d.addr || '',
        spoof_mac: false,
        goes: 1,
        max_power: true,
      });
    };

    (row.querySelector('[data-act="add"]') as HTMLButtonElement).onclick = (ev) => {
      ev.stopPropagation();
      openBleAddModal(d);
    };

    (row.querySelector('[data-act="del"]') as HTMLButtonElement).onclick = (ev) => {
      ev.stopPropagation();
      bleDiscoveredCache = bleDiscoveredCache.filter((x) => !(x.addr === d.addr && x.raw === d.raw));
      renderBleDeviceList();
    };

    row.onclick = () => {
      (document.getElementById('bleEmuRaw') as HTMLInputElement).value = d.raw || '';
      (document.getElementById('bleEmuName') as HTMLInputElement).value = d.name && d.name !== '(no name)' ? d.name : '';
      (document.getElementById('bleEmuManuf') as HTMLInputElement).value = d.manuf || '';
      (document.getElementById('bleEmuUuid') as HTMLInputElement).value = d.svc || '';
      (document.getElementById('bleEmuMac') as HTMLInputElement).value = d.addr || '';
      const gattEl = document.getElementById('bleGattMac') as HTMLInputElement | null;
      if (gattEl) gattEl.value = d.addr || '';
      toast('Loaded packet into Manual Blaster');
    };
    list.appendChild(row);
  });
}

function renderSnifferList() {
  const list = document.getElementById('snifferList');
  const badge = document.getElementById('snifferCountBadge');
  if (badge) badge.textContent = `${snifferPackets.length} pkts`;
  if (!list) return;
  if (snifferPackets.length === 0) {
    list.innerHTML = '<div class="diag-detail">Tap ● Sniff to capture packets. Tap any row to inspect &amp; replay.</div>';
    return;
  }
  list.innerHTML = '';
  snifferPackets.slice(-60).reverse().forEach((p, revIdx) => {
    const idx = snifferPackets.length - 1 - revIdx;
    const row = document.createElement('div');
    row.className = `list-row ${idx === selectedPktIdx ? 'selected' : ''}`;
    const guess = decodeSubGhzPacket(p);
    row.innerHTML = `<div class="list-main"><div class="list-title"></div><div class="list-sub"></div></div><span class="badge pass">${p.rssi} dBm</span>`;
    row.querySelector('.list-title')!.textContent = `${p.freq.toFixed(2)} MHz · ${p.net || p.mod} · ${p.len}B`;
    row.querySelector('.list-sub')!.textContent = `${guess} · ${p.data.slice(0, 24) || (p.timings?.length ? `${p.timings.length} pulses` : '(carrier)')}`;
    row.onclick = () => {
      selectedPktIdx = idx;
      renderSnifferList();
      renderInspector();
    };
    list.appendChild(row);
  });
}

function renderInspector() {
  const el = document.getElementById('snifferInspector');
  if (!el) return;
  const p = snifferPackets[selectedPktIdx];
  if (!p) {
    drawPulseWaveCanvas(undefined, '');
    el.textContent = 'Select a captured packet to inspect bytes.';
    return;
  }
  drawPulseWaveCanvas(p.timings, p.data);
  const bytes: number[] = [];
  for (let i = 0; i + 1 < p.data.length; i += 2) {
    bytes.push(parseInt(p.data.slice(i, i + 2), 16));
  }
  let body = '';
  if (inspectorMode === 'hex') {
    body = bytes.map((b) => b.toString(16).padStart(2, '0').toUpperCase()).join(' ') || '(empty)';
  } else if (inspectorMode === 'bin') {
    body = bytes.map((b) => b.toString(2).padStart(8, '0')).join(' ') || '(empty)';
  } else {
    body = bytes.map((b) => (b >= 32 && b <= 126 ? String.fromCharCode(b) : '.')).join('') || '(empty)';
  }
  const timingsLine = p.timings?.length ? `\nTimings (us): ${p.timings.join(', ')}` : '';
  el.textContent = `Freq: ${p.freq.toFixed(2)} MHz | Mod: ${p.net || p.mod} | RSSI: ${p.rssi} dBm | Len: ${p.len}B\nDecode: ${decodeSubGhzPacket(p)}${timingsLine}\n\n${body}`;
}

function renderWcapInspector() {
  const log = document.getElementById('wcapLog');
  if (!log) return;
  const f = wifiCapFrames[selectedWcapIdx];
  if (!f) {
    log.textContent = 'Select a captured frame above to inspect payload, SSID, and hex bytes.';
    return;
  }
  const hx = f.hex || '';
  const bytes: number[] = [];
  for (let i = 0; i + 1 < hx.length; i += 2) {
    bytes.push(parseInt(hx.slice(i, i + 2), 16));
  }
  const hexLines = bytes.map((b) => b.toString(16).padStart(2, '0').toUpperCase()).join(' ') || '(header only)';
  const ascii = bytes.map((b) => (b >= 32 && b <= 126 ? String.fromCharCode(b) : '.')).join('') || '';
  log.textContent =
    `${f.info || f.proto} | Ch ${f.ch} | ${f.rssi} dBm | ${f.len}B\n` +
    `Src: ${f.src} -> Dst: ${f.dst}\n` +
    `HEX (${bytes.length}B): ${hexLines}\n` +
    (ascii ? `TXT: ${ascii}` : '');
}

function renderWifiCaptureLog() {
  const filter = ((document.getElementById('wcapFilter') as HTMLInputElement)?.value || '').trim().toUpperCase();
  const listEl = document.getElementById('wcapList');
  const badge = document.getElementById('wcapCountBadge');
  const matched = filter
    ? wifiCapFrames.map((f, i) => ({ f, i })).filter(({ f }) => `${f.proto} ${f.info || ''} ${f.src} ${f.dst} CH${f.ch}`.toUpperCase().includes(filter))
    : wifiCapFrames.map((f, i) => ({ f, i }));
  if (badge) badge.textContent = `${matched.length} frames`;
  if (!listEl) return;
  if (matched.length === 0) {
    listEl.innerHTML = '<div class="diag-detail">No matching 802.11 frames yet.</div>';
    renderWcapInspector();
    return;
  }
  listEl.innerHTML = '';
  matched.slice(-30).reverse().forEach(({ f, i }) => {
    const row = document.createElement('div');
    row.className = `list-row ${i === selectedWcapIdx ? 'selected' : ''}`;
    row.innerHTML = `<div class="list-main"><div class="list-title"></div><div class="list-sub"></div></div><span class="badge pass"></span>`;
    row.querySelector('.list-title')!.textContent = `[ch${f.ch}] ${f.info || f.proto} (${f.len}B)`;
    row.querySelector('.list-sub')!.textContent = `${f.src} → ${f.dst}`;
    row.querySelector('.badge')!.textContent = `${f.rssi}dBm`;
    row.onclick = () => {
      selectedWcapIdx = i;
      renderWifiCaptureLog();
      renderWcapInspector();
    };
    listEl.appendChild(row);
  });
  renderWcapInspector();
  renderWifiClientsAndEapol();
}

function renderSavedNfc() {
  const el = document.getElementById('nfcSavedList');
  if (!el) return;
  const saved: { uid: string; ts: string }[] = JSON.parse(localStorage.getItem(SAVED_NFC_KEY) || '[]');
  if (saved.length === 0) {
    el.innerHTML = '<div class="diag-detail">Scanned tags save here automatically.</div>';
    return;
  }
  el.innerHTML = '';
  saved.slice(-20).reverse().forEach((t) => {
    const row = document.createElement('div');
    const nfcId = resolveIdentity('nfc', t.uid);
    row.className = 'list-row';
    row.innerHTML = `<div class="list-main"><div class="list-title">${nfcId.name}</div><div class="list-sub">${t.uid.toUpperCase()} · ${nfcId.vendor} [${nfcId.source}] · ${t.ts} · tap to load</div></div><span class="badge pass">LOAD</span>`;
    row.onclick = () => {
      (document.getElementById('nfcEmuText') as HTMLInputElement).value = t.uid.slice(0, 8).toUpperCase();
      toast(`Loaded ${t.uid.toUpperCase()}`);
    };
    el.appendChild(row);
  });
}

function renderSavedIr() {
  const el = document.getElementById('irSavedList');
  if (!el) return;
  const saved: { proto: string; addr: number; cmd: number; raw: string; ts: string }[] = JSON.parse(localStorage.getItem(SAVED_IR_KEY) || '[]');
  if (saved.length === 0) {
    el.innerHTML = '<div class="diag-detail">Learned IR codes save here — tap any row to repeat TX.</div>';
    return;
  }
  el.innerHTML = '';
  saved.slice(-20).reverse().forEach((s) => {
    const row = document.createElement('div');
    const irId = resolveIdentity('ir', `${s.proto}:${s.addr}`, { broadcastName: `${s.proto} · addr=${s.addr} cmd=${s.cmd}` });
    row.className = 'list-row';
    row.innerHTML = `<div class="list-main"><div class="list-title">${irId.name}</div><div class="list-sub">${s.raw} · ${s.ts} [${irId.source}]</div></div><span class="badge warn">REPEAT</span>`;
    row.onclick = () => {
      sendCmd('ir.send', { proto: s.proto, addr: s.addr, cmd: s.cmd });
      toast(`Repeated IR cmd=${s.cmd}`);
    };
    el.appendChild(row);
  });
}

// ── Incoming BLE / Radio Notification Router ────────────────────────────────
function handleIncomingPayload(raw: any) {
  let obj = raw;
  if (typeof raw === 'string') {
    const trimmed = raw.trim();
    if (!trimmed || trimmed.startsWith('PROTO:')) return;
    if (!trimmed.startsWith('{')) {
      isConnected = true;
      updateBlePill();
      if (trimmed.includes('paired:yes') || trimmed.includes('pair:ok')) {
        toast('SharkOS Paired — LED Green!');
        setMascot('PAIRED', '( ★‿★ ) authenticated with SharkOS!', true);
      } else if (trimmed.startsWith('ERROR:')) {
        toast(trimmed);
      } else {
        toast(`ESP32: ${trimmed}`);
      }
      return;
    }
    try { obj = JSON.parse(trimmed); } catch { return; }
  }
  if (!obj || typeof obj !== 'object') return;

  isConnected = true;
  updateBlePill();

  if (obj.err === 'radio_unavailable' || obj.err === 'invalid_param') {
    const label = obj.err === 'radio_unavailable'
      ? `Radio unavailable (${obj.radio || 'spi'}): ${obj.reason || 'busy'}`
      : `Invalid ${obj.field || 'param'}: ${obj.reason || 'rejected'}`;
    setActivity('failed', label);
    toast(label);
    return;
  }
  if (obj.sys_stop || obj.scan_stopped) {
    return;
  }
  if (obj.subghz_tx) {
    toast(obj.subghz_tx.ok ? 'Sub-GHz packet transmitted!' : `TX failed: ${obj.subghz_tx.err || 'err'}`);
    return;
  }
  if (obj.nrf_error) {
    toast(String(obj.nrf_error));
    return;
  }
  if (obj.sys_restart) {
    isConnected = false;
    updateBlePill();
    setMascot('REBOOTING', '( ⊙_⊙ ) ESP32 rebooting — reconnect in ~6s', false);
    toast('ESP32 Rebooting...');
    return;
  }
  if (obj.boot_diag) {
    showBootDiag(obj);
    return;
  }
  if (obj.cell) {
    upsertLteCell(obj.cell);
    return;
  }
  if (obj.cell_scan_summary) {
    clearRadioDarkCountdown();
    const sm = obj.cell_scan_summary;
    const el = document.getElementById('lteSummaryText');
    if (el) {
      el.textContent = sm.ok
        ? `Last window: ${sm.cells} cell(s), ${sm.points} pts, ${sm.seconds}s, xtal ${sm.xtal_ppb} ppb`
        : `Scan error: ${sm.error || 'failed'}`;
    }
    toast(sm.ok ? `LTE scan done: ${sm.cells} cell(s)` : `LTE scan failed: ${sm.error || 'error'}`);
    return;
  }
  if (obj.cell_scan_status) {
    const st = obj.cell_scan_status;
    if (st.phase === 'radio_dark') {
      startRadioDarkCountdown(Number(st.window_s) || 30);
    } else if (st.phase === 'idle') {
      clearRadioDarkCountdown();
    }
    const badge = document.getElementById('ltePhaseBadge');
    if (badge) {
      const ph = String(st.phase || 'idle').toUpperCase();
      badge.textContent = ph;
      badge.className = st.phase === 'radio_dark' ? 'badge warn' : (st.cells > 0 ? 'badge pass' : 'badge nc');
    }
    const el = document.getElementById('lteSummaryText');
    if (el) {
      el.textContent = `Phase: ${st.phase} · Buffered: ${st.cells} cell(s) · Window: ${st.window_s}s · Xtal: ${st.xtal_ppb} ppb`;
    }
    return;
  }
  if (obj.cell_scan) {
    const cs = obj.cell_scan;
    if (cs.started === false) {
      clearRadioDarkCountdown();
      toast(`LTE scan rejected: ${cs.error || 'error'}`);
    } else if (cs.started) {
      const winEl = document.getElementById('lteWindowInput') as HTMLInputElement | null;
      startRadioDarkCountdown(parseInt(winEl?.value || '30', 10) || 30);
      toast(`LTE scan started (${cs.scope}, BLE drops briefly)`);
    } else if (cs.stopping) toast('LTE scan stopping after current window');
    return;
  }
  if (obj.uplink_sweep) {
    renderLteUplink(obj.uplink_sweep);
    return;
  }
  if (obj.spectrum_summary) {
    const sp = obj.spectrum_summary;
    const badge = document.getElementById('sdrSpecBadge');
    const meta = document.getElementById('sdrSpecMeta');
    if (sp.error) {
      if (badge) { badge.textContent = 'ERR'; badge.className = 'badge fail'; }
      if (meta) meta.textContent = `Spectrum sweep error: ${sp.error}`;
      toast(`Spectrum error: ${sp.error}`);
    } else if (Array.isArray(sp.pts)) {
      if (badge) { badge.textContent = `PEAK ${sp.peak_mhz} MHz`; badge.className = 'badge pass'; }
      if (meta) meta.textContent = `Range ${sp.lo}–${sp.hi} MHz (step ${sp.step}) · peak ${sp.peak_db} dBFS @ ${sp.peak_mhz} MHz · floor ${sp.floor_db} dBFS (relative)`;
      renderLteUplink({ band: 0, lo: sp.lo, hi: sp.hi, peak_mhz: sp.peak_mhz, peak_db: sp.peak_db, floor_db: sp.floor_db, delta_db: Number((sp.peak_db - sp.floor_db).toFixed(1)), pts: sp.pts });
      toast(`Spectrum: peak ${sp.peak_mhz} MHz (${sp.peak_db} dBFS)`);
    }
    return;
  }
  if (obj.cell_xtal) {
    const el = document.getElementById('lteParityMeta');
    if (el) el.textContent = `Crystal: ${obj.cell_xtal.ppb} ppb (${obj.cell_xtal.stored ? 'stored in NVS' : 'uncalibrated'})`;
    toast(`Xtal: ${obj.cell_xtal.ppb} ppb`);
    return;
  }
  if (obj.cell_selftest) {
    toast('NoModem self-test started (~67s, BLE drops briefly)');
    return;
  }
  if (obj.cell_lock) {
    toast(obj.cell_lock.started ? `Lock meter started @ ${obj.cell_lock.mhz} MHz` : (obj.cell_lock.stopping ? 'Lock meter stopping' : `Lock error: ${obj.cell_lock.error}`));
    return;
  }
  if (obj.tx_power) {
    applyTxPowerUi(obj.tx_power);
    return;
  }
  if (obj.tx_power_error) {
    toast(`TX Power error: ${obj.tx_power_error}`);
    return;
  }
  if (obj.device_status) {
    showDeviceStatus(obj);
    return;
  }
  if (obj.jammer_detect) {
    renderJammerReport(obj.jammer_detect);
    return;
  }
  if (obj.ble_emulate) {
    const b = obj.ble_emulate;
    if (b.active) {
      toast(b.goes > 0 ? `⚡ Blasting BLE (${b.goes}×)` : 'BLE Emulation Active');
    } else {
      toast('BLE Restored to SharkOS');
    }
    return;
  }
  if (obj.disruptor_status) {
    const d = obj.disruptor_status;
    const active = !!(d.radio1 || d.radio2);
    const badge = document.getElementById('disruptorBadge');
    if (badge) {
      badge.className = active ? 'badge warn' : 'badge nc';
      badge.textContent = active ? `ON (${d.radio1 ? 'R1' : ''}${d.radio1 && d.radio2 ? '+' : ''}${d.radio2 ? 'R2' : ''})` : 'IDLE';
    }
    toast(active ? 'Disruptor active' : 'Disruptor stopped — radios idle');
    return;
  }
  if (obj.smart_disruptor_status) {
    const sd = obj.smart_disruptor_status;
    const active = !!sd.active;
    const badge = document.getElementById('smartDisruptorBadge');
    if (badge) {
      badge.className = active ? 'badge warn' : 'badge nc';
      badge.textContent = active ? 'SMART ON' : 'IDLE';
    }
    const info = document.getElementById('smartDisruptorInfo');
    if (info && typeof sd.saved_freq === 'number') {
      info.textContent = `Saved best freq: ${sd.saved_freq > 0 ? sd.saved_freq.toFixed(1) + ' MHz' : '—'}${sd.first_run ? ' (first run)' : ''}`;
    }
    toast(active ? 'Smart Disruptor active' : 'Smart Disruptor stopped');
    return;
  }
  if (obj.sdr_tx_status) {
    const tx = obj.sdr_tx_status;
    const badge = document.getElementById('sdrTxBadge');
    if (badge) {
      badge.className = tx.armed ? 'badge warn' : 'badge nc';
      badge.textContent = tx.armed ? 'ARMED' : (tx.build_enabled ? 'DISARMED' : 'LOCKED');
    }
    const meta = document.getElementById('sdrTxMeta');
    if (meta) {
      const allow = Array.isArray(tx.freq_allow) && tx.freq_allow.length ? tx.freq_allow.join(', ') : 'empty';
      meta.textContent = `build_enabled=${tx.build_enabled} · armed=${tx.armed} · allow=[${allow}] · caps=${tx.max_power_dbm}dBm/${tx.max_duration_s}s${tx.last_reject ? ` · last_reject=${tx.last_reject}` : ''}`;
    }
    return;
  }
  if (obj.sdr_tx_error) {
    const meta = document.getElementById('sdrTxMeta');
    if (meta) meta.textContent = `TX rejected: ${obj.sdr_tx_error}`;
    toast(`SDR TX rejected: ${obj.sdr_tx_error}`);
    return;
  }
  if (obj.subghz_test) {
    const pass = obj.overall === 'pass';
    toast(pass ? 'CC1101 Loopback PASSED!' : 'CC1101 Loopback FAILED');
    showBootDiag({
      boot_diag: true,
      overall: obj.overall,
      cc1101_1to2: obj.fsk_slow || obj.ask_slow || 'fail',
      cc1101_2to1: obj.fsk_fast || obj.ask_slow || 'fail',
      rssi_12: obj.rssi_delta ?? 0,
      rssi_21: obj.rssi_delta ?? 0,
      cc_mod: 'Loopback',
      ble_scan: 'nc',
      ble_emu: 'nc',
      wifi_scan: 'nc',
      lora: obj.lora || 'nc',
      nfc: 'nc',
      ir: 'nc',
      nrf24: 'nc',
    });
    openTab('device');
    return;
  }
  if (obj.sys_info) {
    const box = document.getElementById('sysInfoBox');
    if (box) {
      box.classList.remove('hidden');
      const s = obj.sys_info;
      box.textContent = `Chip: ${s.chip} @ ${s.freq_mhz} MHz | Flash: ${s.flash_mb} MB\nHeap Free: ${Math.round((s.heap_free || 0) / 1024)} KB / ${Math.round((s.heap_total || 0) / 1024)} KB\nPSRAM Free: ${Math.round((s.psram_free || 0) / 1024)} KB | Uptime: ${s.uptime_s}s`;
    }
    toast('System info updated');
    return;
  }
  if (obj.sniffer_packet) {
    const sp = obj.sniffer_packet;
    snifferPackets.push(sp);
    renderSnifferList();
    invoke('log_signal_external', {
      signalType: 'subghz',
      signalJson: JSON.stringify({
        frequency_mhz: sp.freq, modulation: sp.mod, rssi: sp.rssi,
        data_length: sp.len, raw_data: sp.data, module_id: sp.module,
      }),
    }).catch(() => {});
    return;
  }
  if (obj.type === 'radio-batch' && Array.isArray(obj.signals)) {
    let bestFreq = '';
    let bestRssi = -120;
    for (const s of obj.signals) {
      if (typeof s.frequency_mhz === 'number' && s.frequency_mhz > 0) {
        const key = s.frequency_mhz.toFixed(1);
        const modIdx = Number(s.module ?? obj.module ?? 0);
        if (modIdx === 1) subghzPointsR2.set(key, s.rssi);
        else subghzPointsR1.set(key, s.rssi);
        if (s.rssi > bestRssi) { bestRssi = s.rssi; bestFreq = key; }
      }
    }
    if (subghzChart) {
      const freqSet = new Set<string>([...subghzPointsR1.keys(), ...subghzPointsR2.keys()]);
      const sortedKeys = Array.from(freqSet).sort((a, b) => parseFloat(a) - parseFloat(b));
      subghzChart.data.labels = sortedKeys;
      subghzChart.data.datasets[0].data = sortedKeys.map((k) => {
        const v = subghzPointsR1.get(k);
        return v !== undefined ? [-115, Math.max(-115, v)] : null;
      }) as any;
      subghzChart.data.datasets[1].data = sortedKeys.map((k) => {
        const v = subghzPointsR2.get(k);
        return v !== undefined ? [-115, Math.max(-115, v)] : null;
      }) as any;
      subghzChart.update('none');
      drawSubghzWaterfall(sortedKeys, subghzPointsR1, subghzPointsR2);
    }
    const pb = document.getElementById('subghzPeakBadge');
    if (pb && bestFreq) { pb.className = 'badge pass'; pb.textContent = `${bestFreq}MHz ${bestRssi}dBm`; }
    if (bestFreq) {
      document.getElementById('subghzPeakFreq')!.textContent = Number(bestFreq).toFixed(3);
      document.getElementById('subghzPeakRssi')!.textContent = String(bestRssi);
    }
    return;
  }
  if (obj.ap_event) {
    const ev = obj.ap_event;
    const line = JSON.stringify({ ...ev, ts_wall: new Date().toISOString() });
    const title = ev.type === 'DNS_QUERY'
      ? `DNS -> ${ev.host || '?'}`
      : (ev.type === 'HTTP_REQ' ? `HTTP ${ev.req || ''}` : `${ev.type || 'AP'} ${ev.mac || ev.ip || ''}`).trim();
    const sub = ev.host && ev.type === 'HTTP_REQ' ? `Host: ${ev.host}` : (ev.aid ? `AID ${ev.aid}` : (ev.reason ? `Reason ${ev.reason}` : 'AP telemetry'));
    apPreviewItems.push({
      ts: new Date().toLocaleTimeString(),
      title,
      sub,
      badge: ev.type || 'AP',
    });
    if (apPreviewItems.length > 40) apPreviewItems.splice(0, apPreviewItems.length - 40);
    renderApPreview();
    appendApCaptureLines([line]);
    return;
  }
  if (obj.wifi_capture && Array.isArray(obj.wifi_capture.frames)) {
    const apLines: string[] = [];
    for (const f of obj.wifi_capture.frames) {
      wifiCapFrames.push(f);
      apPreviewItems.push({
        ts: new Date().toLocaleTimeString(),
        title: `[ch${f.ch}] ${f.info || f.proto} (${f.len}B)`,
        sub: `${f.src} → ${f.dst}`,
        badge: `${f.rssi}dBm`,
      });
      apLines.push(JSON.stringify({ ...f, ts_wall: new Date().toISOString() }));
    }
    if (wifiCapFrames.length > 500) wifiCapFrames.splice(0, wifiCapFrames.length - 500);
    if (apPreviewItems.length > 40) apPreviewItems.splice(0, apPreviewItems.length - 40);
    renderWifiCaptureLog();
    renderApPreview();
    appendApCaptureLines(apLines);
    return;
  }
  if (Array.isArray(obj.Networks)) {
    stopWifiScanTimer();
    const chSel = parseInt((document.getElementById('wifiChannelFilter') as HTMLSelectElement | null)?.value || '0', 10) || 0;
    const nets = [...obj.Networks]
      .filter((n: any) => chSel === 0 || Number(n.ch) === chSel)
      .sort((a: any, b: any) =>
        (Number(a.ch) || 99) - (Number(b.ch) || 99) || (Number(b.rssi) || -100) - (Number(a.rssi) || -100)
      );
    const list = document.getElementById('wifiList');
    const badge = document.getElementById('wifiCountBadge');
    const tBadge = document.getElementById('wifiScanTimeBadge');
    if (badge) badge.textContent = `${nets.length} APs`;
    if (tBadge && typeof obj.scan_ms === 'number') {
      tBadge.className = 'badge pass';
      tBadge.textContent = `${(obj.scan_ms / 1000).toFixed(1)}s`;
    }
    if (list) {
      list.innerHTML = '';
      if (nets.length === 0) {
        list.innerHTML = '<div class="diag-detail">0 APs found on this pass.</div>';
      }
      nets.forEach((n: any) => {
        const row = document.createElement('div');
        row.className = 'list-row';
        row.innerHTML = `<div class="list-main"><div class="list-title"></div><div class="list-sub"></div></div><span class="badge pass"></span>`;
        const apId = resolveIdentity('wifi', n.bssid || '', { broadcastName: n.ssid || '' });
        row.querySelector('.list-title')!.textContent = `Ch ${n.ch ?? '?'} · ${apId.name}`;
        row.querySelector('.list-sub')!.textContent = `${n.bssid || ''} · ${apId.vendor} [${apId.source}]${n.gov ? ` · match: ${n.gov.why}` : ''}`;
        row.onclick = () => openIdentitySheet('wifi', n.bssid || '', n.ssid || '', `Channel ${n.ch ?? '?'} · ${n.rssi} dBm${n.gov ? ` · GOV: ${n.gov.why}` : ''}`);
        row.querySelector('.badge')!.textContent = `${n.rssi} dBm`;
        const apGov = govBadge(n.gov);
        if (apGov) row.querySelector('.list-main')!.prepend(apGov);
        list.appendChild(row);
      });
    }
    if (wifiChart) {
      wifiChart.data.labels = nets.map((n: any) => `ch${n.ch ?? '?'} ${(n.ssid || 'hid').slice(0, 7)}`);
      wifiChart.data.datasets[0].data = nets.map((n: any) => [-100, Math.max(-100, n.rssi)]) as any;
      wifiChart.update('none');
    }
    updateMediatekApPicker(nets);
    toast(`Wi-Fi: ${nets.length} APs found`);
    return;
  }
  if (Array.isArray(obj.Devices)) {
    const incoming: BleDiscoveredItem[] = obj.Devices.map((d: any) => ({
      name: d.name || '(no name)',
      addr: d.addr || '',
      rssi: d.rssi ?? -99,
      manuf: d.manuf || '',
      svc: d.svc || '',
      raw: d.raw || '',
      gov: d.gov && d.gov.cat ? { cat: String(d.gov.cat), why: String(d.gov.why || '') } : undefined,
    }));
    incoming.forEach((item) => {
      const idx = bleDiscoveredCache.findIndex((x) => x.addr === item.addr && x.raw === item.raw);
      if (idx >= 0) {
        bleDiscoveredCache[idx].rssi = item.rssi;
        if (item.name && item.name !== '(no name)' && bleDiscoveredCache[idx].name === '(no name)') {
          bleDiscoveredCache[idx].name = item.name;
        }
      } else {
        bleDiscoveredCache.push(item);
      }
    });
    if (bleDiscoveredCache.length > 80) {
      bleDiscoveredCache = bleDiscoveredCache.slice(-80);
    }
    renderBleDeviceList();
    if (incoming.length > 0) toast(`Recorded ${incoming.length} BLE packet(s)`);
    return;
  }
  if (typeof obj.nrf_sweep === 'string') {
    const s: string = obj.nrf_sweep;
    for (let i = 0; i < 126 && i < s.length; i++) {
      nrfBins[i] = s.charAt(i) === '1' ? 100 : 0;
    }
    if (nrfChart) {
      nrfChart.data.labels = nrfBins.map((_, i) => String(2400 + i));
      nrfChart.data.datasets[0].data = [...nrfBins];
      nrfChart.update('none');
    }
    return;
  }
  if (typeof obj.channel === 'number' && obj.r1 !== undefined) {
    const ch = Math.max(0, Math.min(125, obj.channel));
    nrfBins[ch] = obj.r1 ? 100 : 0;
    if (nrfChart) {
      nrfChart.data.labels = nrfBins.map((_, i) => String(2400 + i));
      nrfChart.data.datasets[0].data = [...nrfBins];
      nrfChart.update('none');
    }
    return;
  }
  if (typeof obj.analog === 'number' && scopeChart) {
    const ds = scopeChart.data.datasets[0].data as number[];
    const lbls = scopeChart.data.labels as string[];
    ds.push(obj.analog);
    lbls.push('');
    if (ds.length > 50) { ds.shift(); lbls.shift(); }
    scopeChart.update('none');
    return;
  }
  if (obj.Response?.NfcData?.uid) {
    const uid = String(obj.Response.NfcData.uid);
    const kind = obj.Response.NfcData.type ? ` (${obj.Response.NfcData.type})` : '';
    const el = document.getElementById('nfcLog');
    if (el) el.textContent = `Tag / Phone detected!${kind}\nUID: ${uid.toUpperCase()}`;
    const saved = JSON.parse(localStorage.getItem(SAVED_NFC_KEY) || '[]');
    saved.push({ uid, ts: new Date().toLocaleTimeString() });
    localStorage.setItem(SAVED_NFC_KEY, JSON.stringify(saved.slice(-30)));
    renderSavedNfc();
    toast(`NFC${kind}: ${uid.toUpperCase()}`);
    return;
  }
  if (obj.ir_signal) {
    const ir = obj.ir_signal;
    const rawHex = `0x${Number(ir.raw || 0).toString(16).toUpperCase()}`;
    const el = document.getElementById('irLog');
    if (el) el.textContent = `Captured IR!\nProto=${ir.proto} Addr=${ir.addr} Cmd=${ir.cmd}\nRaw=${rawHex}`;
    const saved = JSON.parse(localStorage.getItem(SAVED_IR_KEY) || '[]');
    saved.push({ proto: 'NEC', addr: Number(ir.addr || 0), cmd: Number(ir.cmd || 0), raw: rawHex, ts: new Date().toLocaleTimeString() });
    localStorage.setItem(SAVED_IR_KEY, JSON.stringify(saved.slice(-25)));
    renderSavedIr();
    toast(`Recorded IR cmd=${ir.cmd}`);
    return;
  }
  if (obj.ir_send || obj.ir_universal) {
    toast('IR Signal Transmitted!');
    return;
  }
  if (obj.wave) {
    toast(obj.wave.active ? `Wave ${obj.wave.freq_hz} Hz Active` : 'Wave Stopped');
    return;
  }
  if (obj.i2c_scan) {
    const el = document.getElementById('gpioLog');
    if (el) el.textContent = `I2C Scan (${obj.i2c_scan.count} found): ${(obj.i2c_scan.devices || []).join(', ') || 'none'}`;
    toast(`I2C: ${obj.i2c_scan.count} device(s)`);
    return;
  }
  if (obj.gpio_read || obj.gpio_monitor || obj.dht || obj.gps) {
    const el = document.getElementById('gpioLog');
    if (el) el.textContent = JSON.stringify(obj.gpio_read || obj.gpio_monitor || obj.dht || obj.gps, null, 2);
    toast('GPIO / Sensor updated');
    return;
  }
  if (obj.gatt_explore || obj.hid_script) {
    const el = document.getElementById('bleGattLog');
    if (el) el.textContent = JSON.stringify(obj.gatt_explore || obj.hid_script, null, 2);
    toast(obj.gatt_explore ? 'GATT Explore complete' : 'HID Macro executed');
    return;
  }
  if (obj.autolock) {
    const al = obj.autolock;
    const ab = document.getElementById('autolockBadge');
    if (ab) {
      if (al.active === false) { ab.className = 'badge nc'; ab.textContent = 'IDLE'; }
      else if (al.locked) { ab.className = 'badge pass'; ab.textContent = `LOCK ${Number(al.freq).toFixed(2)}MHz`; }
      else { ab.className = 'badge warn'; ab.textContent = `${Number(al.freq || 0).toFixed(1)} ${al.rssi}dBm`; }
    }
    if (al.locked) {
      snifferPackets.push({
        ts: al.ts || Date.now(),
        freq: Number(al.freq) || 433.92,
        mod: al.mod || 'OOK',
        rssi: Number(al.rssi) || -60,
        len: Number(al.len) || 0,
        data: al.data || '',
        module: 1,
        timings: Array.isArray(al.timings) ? al.timings : undefined,
      });
      renderSnifferList();
      toast(`Auto-Lock: ${Number(al.freq).toFixed(2)} MHz (${al.rssi} dBm)`);
    }
    return;
  }
  if (obj.ble_track) {
    const bt = obj.ble_track;
    const rb = document.getElementById('bleRadarBadge');
    const log = document.getElementById('bleGattLog');
    if (rb) {
      if (bt.active === false) { rb.className = 'badge nc'; rb.textContent = 'IDLE'; }
      else if (bt.seen) {
        const prox = bt.rssi >= -55 ? 'CLOSE!' : (bt.rssi >= -72 ? 'NEAR' : 'FAR');
        rb.className = bt.rssi >= -55 ? 'badge pass' : 'badge warn';
        rb.textContent = `${prox} ${bt.rssi}dBm`;
      } else {
        rb.className = 'badge nc'; rb.textContent = 'SEARCH';
      }
    }
    if (log && bt.active !== false) {
      log.textContent = `[Geiger Radar] ${bt.mac || 'any'} ${bt.name ? `(${bt.name})` : ''}\nSeen: ${bt.seen ? 'YES' : 'NO'} | RSSI: ${bt.rssi} dBm`;
    }
    return;
  }
  if (obj.flipper) {
    const fb = document.getElementById('flipperBridgeBadge');
    if (fb) {
      fb.className = obj.flipper.connected ? 'badge pass' : 'badge nc';
      fb.textContent = obj.flipper.connected ? `CONNECTED (${obj.flipper.mac || 'SharkFAP'})` : 'IDLE';
    }
    toast(obj.flipper.connected ? 'Flipper Zero SharkFAP Connected!' : 'Flipper Zero disconnected');
    return;
  }
  if (obj.nfc_dump || obj.nfc_reader_detect || obj.nfc_ndef_write) {
    if (obj.nfc_dump) lastNfcDump = obj.nfc_dump;
    const el = document.getElementById('nfcLog');
    if (el) el.textContent = JSON.stringify(obj.nfc_dump || obj.nfc_reader_detect || obj.nfc_ndef_write, null, 2);
    toast(obj.nfc_dump ? 'NFC Dump / EMV complete' : (obj.nfc_reader_detect ? 'NFC Detective probe done' : 'NDEF Write complete'));
    return;
  }
  if (obj.nfc_write || obj.nfc_emulate || obj.nfc_p2p) {
    const el = document.getElementById('nfcLog');
    if (el) el.textContent = JSON.stringify(obj.nfc_write || obj.nfc_emulate || obj.nfc_p2p, null, 2);
    toast('NFC operation complete');
    return;
  }
  if (obj.wifi_beacon || obj.wifi_spoofer) {
    const el = document.getElementById('wcapLog');
    if (el) el.textContent = JSON.stringify(obj.wifi_beacon || obj.wifi_spoofer, null, 2);
    toast('Wi-Fi Beacon updated');
    return;
  }
  if (obj.files_read?.path === '/profiles.json' && obj.files_read?.ok && obj.files_read?.content) {
    try {
      const parsed = JSON.parse(obj.files_read.content);
      if (Array.isArray(parsed.ble)) saveBleProfiles(parsed.ble);
      if (Array.isArray(parsed.quick)) saveQuickProfiles(parsed.quick);
      renderBleProfilesUI();
      renderHomeProfiles();
      toast('Loaded profiles from ESP32!');
      return;
    } catch {
      toast('ESP32 profiles parse error');
    }
  }
  if (obj.sd_info || obj.files_list || obj.files_write || obj.files_read || obj.files_rename || obj.files_delete || obj.sd_format || obj.sd_flash) {
    const el = document.getElementById('sdLog');
    if (el) el.textContent = JSON.stringify(obj, null, 2);
    if (obj.files_write?.path === '/profiles.json' && obj.files_write?.ok) {
      toast(`Synced profiles to ESP32 (${obj.files_write.bytes}B)`);
    } else {
      toast('Storage command complete');
    }
  }
}

// ── BLE Modal & Auto-Connect ────────────────────────────────────────────────
function openBleModal() {
  document.getElementById('bleModal')?.classList.add('open');
  refreshBleDevices();
}

function closeBleModal() {
  document.getElementById('bleModal')?.classList.remove('open');
}

async function refreshBleDevices() {
  const sel = document.getElementById('deviceSelect') as HTMLSelectElement | null;
  const msg = document.getElementById('devicePickerMsg');
  if (!sel) return;
  if (msg) msg.textContent = 'Scanning bonded Bluetooth devices...';
  try {
    const devices = await invoke<string[][]>('trigger_bluetooth_connection_screen', { macaddy: selectedMac });
    sel.innerHTML = '';
    if (!devices || devices.length === 0) {
      const opt = document.createElement('option');
      opt.value = '';
      opt.textContent = 'No bonded BLE devices found';
      sel.appendChild(opt);
      if (msg) msg.textContent = 'Pair SharkOS in Android Bluetooth settings or grant permissions first.';
      return;
    }
    devices.forEach((d) => {
      const [name, mac] = d;
      const opt = document.createElement('option');
      opt.value = mac;
      opt.dataset.name = name || 'SharkOS';
      opt.textContent = `${name || 'Unknown'} (${mac})`;
      if (mac === selectedMac || (name && name.toLowerCase().includes('shark'))) opt.selected = true;
      sel.appendChild(opt);
    });
    if (msg) msg.textContent = `Found ${devices.length} bonded device(s).`;
  } catch (e) {
    if (msg) msg.textContent = `BT query: ${String(e)}`;
  }
}

async function autoConnectBondedShark() {
  try {
    // Always re-resolve SharkOS by name — the ESP32's BLE MAC can change across firmware
    // (Bluedroid uses base+1, NimBLE uses base+2), so a stale saved MAC silently breaks connect.
    // Matching by name self-heals the saved MAC whenever the device's address shifts.
    const devices = await invoke<string[][]>('trigger_bluetooth_connection_screen', { macaddy: '', quiet: true });
    const shark = (devices || []).find(([name]) => (name || '').toLowerCase().includes('shark'));
    if (shark && shark[1] && shark[1] !== selectedMac) {
      selectedMac = shark[1];
      selectedName = shark[0] || 'SharkOS';
      localStorage.setItem(SAVED_MAC_KEY, selectedMac);
      localStorage.setItem(SAVED_NAME_KEY, selectedName);
      updateBlePill();
    }
    if (selectedMac) {
      // Authenticate PIN 6942 (clears boot blink -> steady green LED & pushes boot_diag)
      await sendCmd('pair.set', { pin: '6942' }, true);
    }
  } catch {
    // User can manually pick via Connect BLE pill
  }
}

// ── Init Wiring ─────────────────────────────────────────────────────────────
let isLoggingError = false;
const ERR_LOG_KEY = 'sharkos.errorRing.v1';

function readAppErrorLog(): Array<{ ts: number; source: string; message: string; stack: string; tab: string }> {
  try {
    const bridge = (window as any).AndroidBridge;
    if (bridge && typeof bridge.getErrorLog === 'function') {
      const parsed = JSON.parse(bridge.getErrorLog() || '[]');
      return Array.isArray(parsed) ? parsed : [];
    }
    const local = JSON.parse(localStorage.getItem(ERR_LOG_KEY) || '[]');
    return Array.isArray(local) ? local : [];
  } catch {
    return [];
  }
}

function recordAppError(source: string, message: string, stack = '') {
  if (isLoggingError) return;
  isLoggingError = true;
  try {
    const tab = activeTab + (activeSubByGroup[activeTab] ? `/${activeSubByGroup[activeTab]}` : '');
    const bridge = (window as any).AndroidBridge;
    if (bridge && typeof bridge.logError === 'function') {
      bridge.logError(source, String(message || 'Unknown error'), String(stack || ''), tab);
    } else {
      const arr = readAppErrorLog();
      arr.push({ ts: Date.now(), source, message: String(message || 'Unknown error').slice(0, 400), stack: String(stack || '').slice(0, 1024), tab });
      while (arr.length > 200) arr.shift();
      localStorage.setItem(ERR_LOG_KEY, JSON.stringify(arr));
    }
    renderAppErrorLog();
  } catch {
    // never recurse or throw inside error boundary
  } finally {
    isLoggingError = false;
  }
}

function renderAppErrorLog() {
  const badge = document.getElementById('errLogBadge');
  const box = document.getElementById('errLogBox');
  const entries = readAppErrorLog();
  if (badge) {
    badge.textContent = String(entries.length);
    badge.className = entries.length > 0 ? 'badge warn' : 'badge nc';
  }
  if (box) {
    if (entries.length === 0) {
      box.textContent = 'No errors recorded.';
      return;
    }
    box.textContent = entries.slice().reverse().slice(0, 50).map((e) => {
      const t = new Date(e.ts).toLocaleTimeString();
      return `[${t}] (${e.source}${e.tab ? ' · ' + e.tab : ''}) ${e.message}${e.stack ? '\n  ' + e.stack.split('\n')[0] : ''}`;
    }).join('\n');
  }
}

window.addEventListener('error', (ev) => {
  recordAppError('js:error', ev.message || 'Script error', ev.error?.stack || `${ev.filename}:${ev.lineno}`);
});
window.addEventListener('unhandledrejection', (ev) => {
  const r: any = ev.reason;
  recordAppError('js:promise', r?.message || String(r), r?.stack || '');
});

window.addEventListener('DOMContentLoaded', async () => {
  updateBlePill();
  renderAppErrorLog();
  window.addEventListener('ble-link-stats', (ev: Event) => {
    const d = (ev as CustomEvent).detail;
    if (d && typeof d === 'object') {
      bleLinkStats = d;
      updateBlePill();
    }
  });
  const exportChartSnapshot = (chart: Chart | null, label: string) => {
    if (!chart) { toast('No chart data yet'); return; }
    const labels = (chart.data.labels || []) as any[];
    const datasets = (chart.data.datasets || []) as any[];
    const lines = ['label,' + datasets.map((d, i) => d.label || `series_${i}`).join(',')];
    const maxLen = Math.max(labels.length, ...datasets.map((d) => (d.data || []).length));
    for (let i = 0; i < maxLen; i++) {
      const row = [String(labels[i] ?? i).replace(/,/g, ' ')];
      for (const ds of datasets) row.push(String(ds.data?.[i] ?? ''));
      lines.push(row.join(','));
    }
    const csv = lines.join('\n');
    const stamp = new Date().toISOString().replace(/[:.]/g, '-').slice(0, 19);
    const fname = `sharkos-${label}-${stamp}.csv`;
    try {
      const blob = new Blob([csv], { type: 'text/csv' });
      const url = URL.createObjectURL(blob);
      const a = document.createElement('a');
      a.href = url;
      a.download = fname;
      document.body.appendChild(a);
      a.click();
      a.remove();
      URL.revokeObjectURL(url);
    } catch {}
    navigator.clipboard?.writeText(csv).catch(() => {});
    toast(`Saved ${fname} (${maxLen} pts)`);
  };
  const wireChartSaveBtns = () => {
    const targets: Array<[string, string, () => Chart | null]> = [
      ['subghzChart', 'subghz', () => subghzChart],
      ['wifiChart', 'wifi', () => wifiChart],
      ['nrfChart', 'spectrum', () => nrfChart],
      ['scopeChart', 'scope', () => scopeChart],
      ['sensorChart', 'accel', () => sensorChart],
    ];
    for (const [canvasId, label, getChart] of targets) {
      const box = document.getElementById(canvasId)?.closest('.card');
      const title = box?.querySelector('.card-title');
      if (!title || title.querySelector('.chart-save-btn')) continue;
      const btn = document.createElement('button');
      btn.type = 'button';
      btn.className = 'btn sm ghost chart-save-btn';
      btn.textContent = 'Save';
      btn.style.marginLeft = '6px';
      btn.onclick = (e) => { e.stopPropagation(); exportChartSnapshot(getChart(), label); };
      title.appendChild(btn);
    }
  };
  wireChartSaveBtns();
  const openCmdHistory = () => {
    renderCmdHistory();
    document.getElementById('cmdHistoryModal')?.classList.add('open');
  };
  document.getElementById('actText')?.addEventListener('click', openCmdHistory);
  document.getElementById('actChip')?.addEventListener('click', openCmdHistory);
  document.getElementById('cmdHistCloseBtn')?.addEventListener('click', () => {
    document.getElementById('cmdHistoryModal')?.classList.remove('open');
  });
  document.getElementById('cmdHistClearBtn')?.addEventListener('click', () => {
    cmdHistory.length = 0;
    renderCmdHistory();
    toast('Command history cleared');
  });
  document.getElementById('cmdHistoryModal')?.addEventListener('click', (e) => {
    if ((e.target as HTMLElement)?.id === 'cmdHistoryModal') {
      document.getElementById('cmdHistoryModal')?.classList.remove('open');
    }
  });
  const quickJumpTargets: Array<{ label: string; keys: string; tab: string; sub?: string; el?: string }> = [
    { label: 'Sub-GHz Spectrum & TX', keys: 'subghz 315 433 868 915 lora spectrum cc1101', tab: 'tools', sub: 'subghz' },
    { label: 'Sniffer & SQLite DB', keys: 'sniffer packet sqlite db subghz replay', tab: 'tools', sub: 'sniffer' },
    { label: 'Wi-Fi Scanner', keys: 'wifi ap channel scan pcap capture', tab: 'tools', sub: 'wifi' },
    { label: 'Wi-Fi Vulnerabilities (CVE)', keys: 'wifi vulns mediatek cve 2024 20017', tab: 'tools', sub: 'wifi' },
    { label: 'Bluetooth Remotes & Scan', keys: 'ble bluetooth remote emulate fan blast', tab: 'tools', sub: 'ble' },
    { label: 'NFC Tag Reader/Writer', keys: 'nfc pn532 rfid iso14443', tab: 'tools', sub: 'nfc' },
    { label: 'IR Blaster & Learn', keys: 'ir infrared remote blaster', tab: 'tools', sub: 'ir' },
    { label: 'LTE SDR & Uplink Sweep', keys: 'lte sdr nomodem cell tower uplink spectrum', tab: 'tools', sub: 'lte' },
    { label: 'GPIO & Oscilloscope', keys: 'gpio scope adc wave generator i2c dht11 gps', tab: 'tools', sub: 'gpio' },
    { label: 'Phone Cell Info (Offline)', keys: 'cell info nr5g lte telephony offline', tab: 'tools', sub: 'gpio', el: 'cell-scan-output' },
    { label: 'Phone Accelerometer (Offline)', keys: 'sensor accel accelerometer chart offline', tab: 'tools', sub: 'gpio', el: 'sensorChart' },
    { label: 'RF & Crypto Algorithms', keys: 'algo crypto crc entropy aes rc4', tab: 'tools', sub: 'algo' },
    { label: 'File Inspector', keys: 'file inspector hex', tab: 'tools', sub: 'files' },
    { label: 'Apps & SD Card', keys: 'apps sd card storage', tab: 'tools', sub: 'apps' },
    { label: 'Saved Captures & Profiles', keys: 'captures profiles replay sync esp', tab: 'captures' },
    { label: 'TX Power Control (NVS)', keys: 'tx power dbm cc1101 lora wifi ble nrf24', tab: 'device' },
    { label: 'App Error Log & Diag Bundle', keys: 'error log crash diag bundle export', tab: 'device', el: 'errLogBox' },
  ];
  const renderQuickJump = (q: string) => {
    const box = document.getElementById('quickJumpResults');
    if (!box) return;
    const term = q.trim().toLowerCase();
    const hits = term
      ? quickJumpTargets.filter((t) => (t.label + ' ' + t.keys).toLowerCase().includes(term))
      : quickJumpTargets;
    box.innerHTML = '';
    if (hits.length === 0) {
      box.innerHTML = '<div class="diag-detail">No matching tools.</div>';
      return;
    }
    for (const h of hits) {
      const btn = document.createElement('button');
      btn.type = 'button';
      btn.className = 'list-row';
      btn.style.width = '100%';
      btn.style.textAlign = 'left';
      btn.innerHTML = `<div class="list-main"><div class="list-title">${h.label}</div><div class="diag-detail">${h.tab}${h.sub ? ' / ' + h.sub : ''}</div></div><span class="badge nc">GO</span>`;
      btn.onclick = () => {
        document.getElementById('quickJumpModal')?.classList.remove('open');
        openTab(h.tab, h.sub);
        if (h.el) {
          window.setTimeout(() => document.getElementById(h.el!)?.scrollIntoView({ behavior: 'smooth', block: 'center' }), 150);
        }
      };
      box.appendChild(btn);
    }
  };
  document.getElementById('quickJumpBtn')?.addEventListener('click', () => {
    const inp = document.getElementById('quickJumpInput') as HTMLInputElement | null;
    if (inp) inp.value = '';
    renderQuickJump('');
    document.getElementById('quickJumpModal')?.classList.add('open');
    window.setTimeout(() => inp?.focus(), 80);
  });
  document.getElementById('quickJumpInput')?.addEventListener('input', (e) => {
    renderQuickJump((e.target as HTMLInputElement).value);
  });
  document.getElementById('quickJumpCloseBtn')?.addEventListener('click', () => {
    document.getElementById('quickJumpModal')?.classList.remove('open');
  });
  document.getElementById('quickJumpModal')?.addEventListener('click', (e) => {
    if ((e.target as HTMLElement)?.id === 'quickJumpModal') {
      document.getElementById('quickJumpModal')?.classList.remove('open');
    }
  });
  // Home one-tap Quick Presets + recent custom frequencies
  const RECENT_FREQS_KEY = 'sharkos.recentFreqs';
  type RecentFreq = { label: string; low: string; high: string; tab: string; sub: string };
  const loadRecentFreqs = (): RecentFreq[] => {
    try { const a = JSON.parse(localStorage.getItem(RECENT_FREQS_KEY) || '[]'); return Array.isArray(a) ? a : []; }
    catch { return []; }
  };
  const saveRecentFreq = (low: string, high: string, sub: string) => {
    const l = low.trim(), h = high.trim();
    if (!l || !h || Number.isNaN(Number(l)) || Number.isNaN(Number(h))) return;
    const label = `${l}-${h} MHz`;
    const list = loadRecentFreqs().filter((x) => x.label !== label);
    list.unshift({ label, low: l, high: h, tab: 'tools', sub });
    if (list.length > 5) list.pop();
    localStorage.setItem(RECENT_FREQS_KEY, JSON.stringify(list));
    renderHomeQuickBar();
  };
  const renderHomeQuickBar = () => {
    const bar = document.getElementById('homeQuickBar');
    if (!bar) return;
    bar.innerHTML = '';
    const builtins: Array<{ label: string; run: () => void }> = [
      { label: '433 Sniff', run: () => {
        openTab('tools', 'sniffer');
        const lo = document.getElementById('sniffLowMhz') as HTMLInputElement | null;
        const hi = document.getElementById('sniffHighMhz') as HTMLInputElement | null;
        if (lo) lo.value = '430';
        if (hi) hi.value = '436';
      }},
      { label: '915 LoRa', run: () => openTab('tools', 'subghz') },
      { label: '2.4G Spec', run: () => openTab('tools', 'lte') },
      { label: 'Wi-Fi APs', run: () => openTab('tools', 'wifi') },
      { label: 'Phone Cell', run: () => {
        openTab('tools', 'gpio');
        window.setTimeout(() => document.getElementById('cellScanBtn')?.click(), 120);
      }},
    ];
    for (const b of builtins) {
      const p = document.createElement('button');
      p.type = 'button';
      p.className = 'seg-pill';
      p.textContent = b.label;
      p.onclick = b.run;
      bar.appendChild(p);
    }
    for (const r of loadRecentFreqs()) {
      const p = document.createElement('button');
      p.type = 'button';
      p.className = 'seg-pill';
      p.style.borderColor = 'var(--green)';
      p.textContent = r.label;
      p.onclick = () => {
        openTab(r.tab, r.sub);
        if (r.sub === 'sniffer') {
          const lo = document.getElementById('sniffLowMhz') as HTMLInputElement | null;
          const hi = document.getElementById('sniffHighMhz') as HTMLInputElement | null;
          if (lo) lo.value = r.low;
          if (hi) hi.value = r.high;
        }
      };
      bar.appendChild(p);
    }
  };
  document.getElementById('sniffStartBtn')?.addEventListener('click', () => {
    const lo = (document.getElementById('sniffLowMhz') as HTMLInputElement | null)?.value || '';
    const hi = (document.getElementById('sniffHighMhz') as HTMLInputElement | null)?.value || '';
    saveRecentFreq(lo, hi, 'sniffer');
  });
  renderHomeQuickBar();
  document.getElementById('errLogRefreshBtn')?.addEventListener('click', renderAppErrorLog);
  const keepAliveToggle = document.getElementById('bleKeepAliveToggle') as HTMLInputElement | null;
  if (keepAliveToggle) {
    keepAliveToggle.checked = localStorage.getItem('sharkos.bleKeepAlive') === '1';
    if (keepAliveToggle.checked) {
      try { (window as any).AndroidBridge?.setBleKeepAlive?.(true); } catch {}
    }
    keepAliveToggle.addEventListener('change', () => {
      const on = keepAliveToggle.checked;
      localStorage.setItem('sharkos.bleKeepAlive', on ? '1' : '0');
      try { (window as any).AndroidBridge?.setBleKeepAlive?.(on); } catch {}
      toast(on ? 'Background BLE keep-alive ON' : 'Background BLE keep-alive OFF');
    });
  }
  const wifiFailoverToggle = document.getElementById('wifiFailoverToggle') as HTMLInputElement | null;
  if (wifiFailoverToggle) {
    wifiFailoverToggle.checked = localStorage.getItem('sharkos.wifiFailover') === '1';
    try { (window as any).AndroidBridge?.setWifiFailover?.(wifiFailoverToggle.checked); } catch {}
    wifiFailoverToggle.addEventListener('change', () => {
      const on = wifiFailoverToggle.checked;
      localStorage.setItem('sharkos.wifiFailover', on ? '1' : '0');
      try { (window as any).AndroidBridge?.setWifiFailover?.(on); } catch {}
      toast(on ? 'Wi-Fi TCP failover ON (192.168.4.1:5555)' : 'Wi-Fi TCP failover OFF');
    });
  }
  document.getElementById('errLogCopyBtn')?.addEventListener('click', async () => {
    const text = JSON.stringify(readAppErrorLog(), null, 2);
    try { await navigator.clipboard.writeText(text); toast('Error log copied'); }
    catch { toast('Copy failed'); }
  });
  document.getElementById('errLogClearBtn')?.addEventListener('click', () => {
    try {
      const bridge = (window as any).AndroidBridge;
      if (bridge && typeof bridge.clearErrorLog === 'function') bridge.clearErrorLog();
      localStorage.removeItem(ERR_LOG_KEY);
      renderAppErrorLog();
      toast('Error log cleared');
    } catch { toast('Clear failed'); }
  });
  document.getElementById('diagBundleExportBtn')?.addEventListener('click', async () => {
    try {
      const bridge = (window as any).AndroidBridge;
      const bleStats = bridge && typeof bridge.getBleStats === 'function'
        ? JSON.parse(bridge.getBleStats())
        : { connected: isConnected };
      const maskedMac = selectedMac ? selectedMac.replace(/^([0-9A-Fa-f]{2}:){4}/, '**:**:**:**:') : null;
      const bundle = {
        meta: {
          exported_at: new Date().toISOString(),
          viewport: `${window.innerWidth}x${window.innerHeight}`,
          active_tab: activeTab,
          connected: isConnected,
          device_mac_masked: maskedMac,
        },
        ble_stats: bleStats,
        esp_boot_diag: (window as any).__lastBootDiag || null,
        error_log: readAppErrorLog(),
      };
      const json = JSON.stringify(bundle, null, 2);
      const stamp = new Date().toISOString().replace(/[:.]/g, '-').slice(0, 19);
      const fname = `sharkos-diag-${stamp}.json`;
      try {
        const blob = new Blob([json], { type: 'application/json' });
        const url = URL.createObjectURL(blob);
        const a = document.createElement('a');
        a.href = url;
        a.download = fname;
        document.body.appendChild(a);
        a.click();
        a.remove();
        URL.revokeObjectURL(url);
      } catch {}
      try { await navigator.clipboard.writeText(json); } catch {}
      toast(`Diag bundle ready: ${fname} (${json.length} B, copied)`);
    } catch (e) {
      toast(`Bundle export failed: ${String(e)}`);
    }
  });
  renderSavedNfc();
  renderSavedIr();
  renderBleProfilesUI();
  renderHomeProfiles();

  subghzChart = makeDualSubghzChart('subghzChart');
  jammerChart = makeBarChart('jammerChart', 'rgba(0, 255, 102, 0.78)', -115, -15, 'Freq (MHz)', 'dBm');
  wifiChart = makeBarChart('wifiChart', 'rgba(251, 113, 133, 0.85)', -100, -20, 'Channel / SSID', 'dBm');
  nrfChart = makeBarChart('nrfChart', 'rgba(0, 255, 102, 0.8)', 0, 100, 'Frequency (MHz)', 'Activity (%)');
  scopeChart = makeLineChart('scopeChart', '#3dff8f', 0, 4096);
  sensorChart = makeLineChart('sensorChart', '#38bdf8', 0, 20);

  // Local Android accelerometer updates (from MainActivity.kt SensorManager)
  const handleSensorUpdate = (d: any) => {
    if (!d || typeof d.x !== 'number') return;
    const x = Number(d.x), y = Number(d.y), z = Number(d.z);
    const mag = Math.sqrt(x * x + y * y + z * z);
    const ro = document.getElementById('sensorReadout');
    if (ro) {
      ro.textContent = `X:${x.toFixed(1)} Y:${y.toFixed(1)} Z:${z.toFixed(1)}`;
      ro.classList.add('ok');
    }
    if (sensorChart) {
      const ds = sensorChart.data.datasets[0].data as number[];
      const labels = sensorChart.data.labels as string[];
      if (labels.length === 0) {
        for (let i = 0; i < 40; i++) { labels.push(''); ds.push(0); }
      }
      ds.push(Number(mag.toFixed(2)));
      if (ds.length > 40) ds.shift();
      sensorChart.update('none');
    }
  };
  listen<any>('sensor-update', (ev) => handleSensorUpdate(ev.payload)).catch(() => {});
  window.addEventListener('sensor-update', (ev: Event) => handleSensorUpdate((ev as CustomEvent).detail));

  // Listen for BLE notifications (both Tauri event & MainActivity.kt window event)
  listen<any>('radio-signal', (ev) => handleIncomingPayload(ev.payload)).catch(() => {});
  window.addEventListener('radio-signal', (ev: Event) => handleIncomingPayload((ev as CustomEvent).detail));
  listen<any>('cell-scan-result', (ev) => {
    const el = document.getElementById('gpioLog');
    if (el) el.textContent = `Cell Scan: ${JSON.stringify(ev.payload)}`;
  }).catch(() => {});

  // Tabs & Sub-pills
  document.querySelectorAll<HTMLElement>('.nav-btn').forEach((b) => {
    b.onclick = () => openTab(b.dataset.tab || 'home');
  });
  document.querySelectorAll<HTMLElement>('.hub-card[data-jump-tab]').forEach((c) => {
    c.onclick = () => openTab(c.dataset.jumpTab || 'home', c.dataset.jumpSub || undefined);
  });
  document.querySelectorAll<HTMLElement>('.pill-strip').forEach((strip) => {
    const group = strip.dataset.pillGroup || '';
    strip.querySelectorAll<HTMLElement>('.seg-pill').forEach((p) => {
      p.onclick = () => openSub(group, p.dataset.sub || '');
    });
  });

  // Mascot tap reaction
  document.getElementById('mascotCard')!.onclick = () => {
    quipIdx = (quipIdx + 1) % chompyQuips.length;
    setMascot(isConnected ? 'ONLINE' : 'READY', chompyQuips[quipIdx], isConnected);
  };

  // Home & BLE ESP32 profile sync buttons
  document.getElementById('homeSyncEspBtn')!.onclick = syncProfilesToEsp;
  document.getElementById('homeLoadEspBtn')!.onclick = loadProfilesFromEsp;
  document.getElementById('bleSyncEspBtn')!.onclick = syncProfilesToEsp;
  document.getElementById('bleLoadEspBtn')!.onclick = loadProfilesFromEsp;

  // BLE Modal
  document.getElementById('blePillBtn')!.onclick = openBleModal;
  document.getElementById('cfgPickDeviceBtn')!.onclick = openBleModal;
  document.getElementById('bleModalClose')!.onclick = closeBleModal;
  document.getElementById('refreshDeviceBtn')!.onclick = refreshBleDevices;
  document.getElementById('saveDeviceBtn')!.onclick = async () => {
    const sel = document.getElementById('deviceSelect') as HTMLSelectElement;
    if (!sel.value) { toast('Pick a device first'); return; }
    selectedMac = sel.value;
    selectedName = sel.selectedOptions[0]?.dataset.name || 'SharkOS';
    localStorage.setItem(SAVED_MAC_KEY, selectedMac);
    localStorage.setItem(SAVED_NAME_KEY, selectedName);
    updateBlePill();
    closeBleModal();
    toast(`Connecting & pairing ${selectedName}...`);
    await sendCmd('pair.set', { pin: '6942' });
    await sendCmd('diag.get');
  };
  document.getElementById('cfgPermsBtn')!.onclick = async () => {
    try { await invoke('request_permissions'); toast('Bluetooth permissions requested'); }
    catch (e) { toast(String(e)); }
  };
  document.getElementById('cfgPairPinBtn')!.onclick = async () => {
    toast('Sending PIN 6942...');
    await sendCmd('pair.set', { pin: '6942' });
  };
  document.getElementById('cfgFlipperConnBtn')!.onclick = () => {
    toast('Scanning & connecting Flipper (SharkFAP)...');
    sendCmd('flipper.connect', { scan_sec: 2 });
  };
  document.getElementById('cfgFlipperDiscBtn')!.onclick = () => sendCmd('flipper.disconnect');

  // Sub-GHz presets & controls
  document.querySelectorAll<HTMLElement>('[data-freq-preset]').forEach((btn) => {
    btn.onclick = () => {
      const [lo, hi] = (btn.dataset.freqPreset || '420,445').split(',');
      (document.getElementById('subghzBotFreq') as HTMLInputElement).value = lo;
      (document.getElementById('subghzTopFreq') as HTMLInputElement).value = hi;
      if (Number(lo) > 850) (document.getElementById('subghzMod1') as HTMLSelectElement).value = 'LoRa';
      document.querySelectorAll('[data-freq-preset]').forEach((b) => b.classList.toggle('active', b === btn));
      toast(`Range set ${lo}–${hi} MHz`);
    };
  });
  document.getElementById('subghzStartBtn')!.onclick = async () => {
    subghzPointsR1.clear();
    subghzPointsR2.clear();
    const bot = parseFloat((document.getElementById('subghzBotFreq') as HTMLInputElement).value) || 420;
    const top = parseFloat((document.getElementById('subghzTopFreq') as HTMLInputElement).value) || 445;
    const m1 = (document.getElementById('subghzMod1') as HTMLSelectElement).value;
    const m2 = (document.getElementById('subghzMod2') as HTMLSelectElement).value;
    toast(`Scanning ${bot}–${top} MHz...`);
    setMascot('SCANNING', `( ◉‿◉ )⚡ scanning ${bot}–${top} MHz (${m1}/${m2})`, true);
    await sendCmd('subghz.read.start', { bottom_frequency_mhz: bot, top_frequency_mhz: top, modulation_one: m1, modulation_two: m2 });
  };
  document.getElementById('subghzStopBtn')!.onclick = async () => {
    await sendCmd('subghz.read.stop');
    setMascot('READY', '( ^‿^ ) Sub-GHz scan stopped', isConnected);
  };
  document.getElementById('subghzClearBtn')!.onclick = () => {
    subghzPointsR1.clear();
    subghzPointsR2.clear();
    waterfallRows.length = 0;
    if (subghzChart) {
      subghzChart.data.labels = [];
      subghzChart.data.datasets[0].data = [];
      subghzChart.data.datasets[1].data = [];
      subghzChart.update('none');
    }
    const cv = document.getElementById('subghzWaterfallCanvas') as HTMLCanvasElement | null;
    const ctx = cv?.getContext('2d');
    if (cv && ctx) ctx.clearRect(0, 0, cv.width, cv.height);
    const pb = document.getElementById('subghzPeakBadge');
    if (pb) { pb.className = 'badge nc'; pb.textContent = 'IDLE'; }
    document.getElementById('subghzPeakFreq')!.textContent = '---.---';
    document.getElementById('subghzPeakRssi')!.textContent = '--';
  };
  document.getElementById('autolockStartBtn')!.onclick = () => {
    const ab = document.getElementById('autolockBadge');
    if (ab) { ab.className = 'badge warn'; ab.textContent = 'LOCKING'; }
    toast('Starting ISM Auto-Lock Analyzer...');
    sendCmd('subghz.autolock.start', { thresh_dbm: -75 });
  };
  document.getElementById('autolockStopBtn')!.onclick = () => {
    sendCmd('subghz.autolock.stop');
    const ab = document.getElementById('autolockBadge');
    if (ab) { ab.className = 'badge nc'; ab.textContent = 'IDLE'; }
  };
  document.getElementById('subghzLoopbackBtn')!.onclick = async () => {
    toast('Running CC1101 loopback...');
    await sendCmd('subghz.test');
  };
  document.getElementById('txSendBtn')!.onclick = async () => {
    const freq = parseFloat((document.getElementById('txFreqInput') as HTMLInputElement).value) || 433.92;
    const mod = (document.getElementById('txModSelect') as HTMLSelectElement).value;
    const hex = (document.getElementById('txHexInput') as HTMLInputElement).value.replace(/\s+/g, '');
    toast(`TX ${hex.length / 2}B @ ${freq} MHz`);
    await sendCmd('subghz.packet.send', { frequency_mhz: freq, modulation: mod, data: hex });
  };
  document.getElementById('txSaveProfBtn')!.onclick = () => {
    const freq = parseFloat((document.getElementById('txFreqInput') as HTMLInputElement).value) || 433.92;
    const mod = (document.getElementById('txModSelect') as HTMLSelectElement).value;
    const hex = (document.getElementById('txHexInput') as HTMLInputElement).value.replace(/\s+/g, '');
    const lbl = ((document.getElementById('txProfLabel') as HTMLInputElement).value || '').trim() || `SubGHz ${freq}MHz`;
    addQuickProfile({
      kind: 'subghz',
      title: lbl,
      subtitle: `${freq} MHz · ${mod} · ${hex.slice(0, 18)}`,
      action: 'subghz.packet.send',
      params: { frequency_mhz: freq, modulation: mod, data: hex },
    });
    toast(`Saved profile "${lbl}"`);
  };

  // Sub-GHz Disruptor & Smart Disruptor
  const DISR_PRESETS: Record<string, [number, number, number, number]> = {
    '433': [433.0, 434.8, 314.5, 315.5],
    '315': [314.5, 315.5, 433.0, 434.8],
    '868': [868.0, 868.6, 433.0, 434.8],
    '915': [902.0, 928.0, 433.0, 434.8],
  };
  document.getElementById('disruptorPreset')?.addEventListener('change', (e) => {
    const p = DISR_PRESETS[(e.target as HTMLSelectElement).value];
    if (!p) return;
    (document.getElementById('disrR1Start') as HTMLInputElement).value = p[0].toFixed(2);
    (document.getElementById('disrR1Stop') as HTMLInputElement).value = p[1].toFixed(2);
    (document.getElementById('disrR2Start') as HTMLInputElement).value = p[2].toFixed(2);
    (document.getElementById('disrR2Stop') as HTMLInputElement).value = p[3].toFixed(2);
  });
  document.getElementById('disruptorStartBtn')?.addEventListener('click', async () => {
    const mod = (document.getElementById('disruptorMod') as HTMLSelectElement).value;
    await sendCmd('subghz.disruptor.start', {
      radio1: {
        start_freq: parseFloat((document.getElementById('disrR1Start') as HTMLInputElement).value) || 433.0,
        stop_freq: parseFloat((document.getElementById('disrR1Stop') as HTMLInputElement).value) || 434.8,
        mod,
        power: (document.getElementById('disrR1Power') as HTMLSelectElement).value,
      },
      radio2: {
        start_freq: parseFloat((document.getElementById('disrR2Start') as HTMLInputElement).value) || 314.5,
        stop_freq: parseFloat((document.getElementById('disrR2Stop') as HTMLInputElement).value) || 315.5,
        mod,
        power: (document.getElementById('disrR2Power') as HTMLSelectElement).value,
      },
    });
  });
  document.getElementById('disruptorStopBtn')?.addEventListener('click', () => sendCmd('subghz.disruptor.stop'));
  document.getElementById('smartDisruptorStartBtn')?.addEventListener('click', async () => {
    const power = (document.getElementById('smartDisrPower') as HTMLSelectElement).value;
    await sendCmd('subghz.smart.disruptor.start', {
      start_freq: parseFloat((document.getElementById('smartDisrStart') as HTMLInputElement).value) || 423.0,
      stop_freq: parseFloat((document.getElementById('smartDisrStop') as HTMLInputElement).value) || 443.0,
      duration: parseInt((document.getElementById('smartDisrDur') as HTMLInputElement).value, 10) || 10,
      unit: 'sec',
      rssi_floor: parseInt((document.getElementById('smartDisrRssi') as HTMLInputElement).value, 10) || -50,
      radio1: { power },
    });
  });
  document.getElementById('smartDisruptorStopBtn')?.addEventListener('click', () => sendCmd('subghz.smart.disruptor.stop'));

  // SDR Transmit (Interlocked, collapsed by default, disarms on collapse)
  let sdrTxCountdown: number | null = null;
  const clearSdrTxTimer = () => { if (sdrTxCountdown) { window.clearInterval(sdrTxCountdown); sdrTxCountdown = null; } };
  const startSdrTxCountdown = (durS: number) => {
    clearSdrTxTimer();
    let rem = Math.max(1, Math.min(5, durS));
    const badge = document.getElementById('sdrTxBadge');
    if (badge) badge.textContent = `TX ${rem}s`;
    sdrTxCountdown = window.setInterval(() => {
      rem--;
      if (rem <= 0) { clearSdrTxTimer(); sendCmd('sdr.tx.status'); }
      else if (badge) badge.textContent = `TX ${rem}s`;
    }, 1000);
  };
  document.getElementById('sdrTxSection')?.addEventListener('toggle', (e) => {
    if (!(e.target as HTMLDetailsElement).open) { clearSdrTxTimer(); sendCmd('sdr.tx.disarm'); }
  });
  document.getElementById('sdrTxArmBtn')?.addEventListener('click', async () => {
    const token = (document.getElementById('sdrTxToken') as HTMLInputElement).value.trim();
    const allow = (document.getElementById('sdrTxAllow') as HTMLInputElement).value
      .split(',').map((s) => parseFloat(s.trim())).filter((n) => Number.isFinite(n) && n > 0);
    await sendCmd('sdr.tx.arm', { token, freq_allow: allow });
  });
  document.getElementById('sdrTxDisarmBtn')?.addEventListener('click', () => { clearSdrTxTimer(); sendCmd('sdr.tx.disarm'); });
  document.getElementById('sdrTxStatusBtn')?.addEventListener('click', () => sendCmd('sdr.tx.status'));
  document.getElementById('sdrTxToneBtn')?.addEventListener('click', async () => {
    const freq = parseFloat((document.getElementById('sdrTxFreq') as HTMLInputElement).value) || 0;
    const power = Math.min(0, parseInt((document.getElementById('sdrTxPower') as HTMLInputElement).value, 10) || -10);
    const duration_s = Math.min(5, Math.max(1, parseInt((document.getElementById('sdrTxDur') as HTMLInputElement).value, 10) || 1));
    await sendCmd('sdr.tx.tone', { freq, power, duration_s });
    startSdrTxCountdown(duration_s);
  });
  document.getElementById('sdrTxReplayBtn')?.addEventListener('click', async () => {
    const capture_id = (document.getElementById('sdrTxCaptureId') as HTMLInputElement).value.trim();
    const freq = parseFloat((document.getElementById('sdrTxFreq') as HTMLInputElement).value) || 0;
    const power = Math.min(0, parseInt((document.getElementById('sdrTxPower') as HTMLInputElement).value, 10) || -10);
    const duration_s = Math.min(5, Math.max(1, parseInt((document.getElementById('sdrTxDur') as HTMLInputElement).value, 10) || 1));
    await sendCmd('sdr.tx.replay', { capture_id, freq, power, duration_s });
    startSdrTxCountdown(duration_s);
  });
  document.getElementById('sdrTxStopBtn')?.addEventListener('click', () => { clearSdrTxTimer(); sendCmd('sdr.tx.stop'); });

  // All-Band Jammer & Sweep Detector
  const getJamThresh = () => parseInt((document.getElementById('jammerThreshInput') as HTMLInputElement).value, 10) || -62;
  document.getElementById('jammerStartBtn')!.onclick = async () => {
    const mb = document.getElementById('jammerModeBadge');
    if (mb) { mb.className = 'badge warn'; mb.textContent = 'SCAN'; }
    toast('Armed All-Band Jammer & Sweep Guard');
    setMascot('GUARD ON', '( ⌐■_■ )🛡 watching all RF & optical bands...', true);
    await sendCmd('jammer.detect.start', { thresh_dbm: getJamThresh(), recalibrate: false });
  };
  document.getElementById('jammerOnceBtn')!.onclick = async () => {
    const mb = document.getElementById('jammerModeBadge');
    if (mb) { mb.className = 'badge warn'; mb.textContent = 'CHECK'; }
    toast('Checking all bands for jammers...');
    await sendCmd('jammer.detect.once', { thresh_dbm: getJamThresh(), recalibrate: false });
  };
  document.getElementById('jammerCalBtn')!.onclick = async () => {
    toast('Calibrating ambient RF noise floor...');
    await sendCmd('jammer.detect.once', { thresh_dbm: getJamThresh(), recalibrate: true });
  };
  document.getElementById('jammerStopBtn')!.onclick = async () => {
    await sendCmd('jammer.detect.stop');
    const mb = document.getElementById('jammerModeBadge');
    if (mb) { mb.className = 'badge nc'; mb.textContent = 'IDLE'; }
    setMascot('READY', '( ^‿^ ) jammer guard paused', isConnected);
  };
  document.getElementById('jammerClearLogBtn')!.onclick = () => {
    jammerAlerts.length = 0;
    document.getElementById('jammerLog')!.textContent = 'Alert log cleared.';
  };

  // Sniffer
  document.getElementById('sniffStartBtn')!.onclick = async () => {
    toast('Starting Sub-GHz Sniffer...');
    await sendCmd('subghz.record.start', {
      bottom_frequency_mhz: parseFloat((document.getElementById('sniffLow') as HTMLInputElement).value) || 430,
      top_frequency_mhz: parseFloat((document.getElementById('sniffHigh') as HTMLInputElement).value) || 436,
      rssi_threshold: parseInt((document.getElementById('sniffRssi') as HTMLInputElement).value, 10) || -80,
      modulation: (document.getElementById('sniffMod') as HTMLSelectElement).value,
    });
    setMascot('SNIFFING', '( ◉‿◉ ) chomping Sub-GHz packets!', true);
  };
  document.getElementById('sniffStopBtn')!.onclick = () => sendCmd('subghz.record.stop');
  // One segmented control per tool: shows only the cards tagged with the chosen data-seg.
  document.querySelectorAll<HTMLElement>('.tool-seg').forEach((strip) => {
    const pane = strip.closest('.sub-pane');
    const show = (key: string) => {
      strip.querySelectorAll<HTMLElement>('[data-seg-btn]').forEach((b) => b.classList.toggle('active', b.dataset.segBtn === key));
      pane?.querySelectorAll<HTMLElement>('[data-seg]').forEach((c) => c.classList.toggle('seg-hidden', c.dataset.seg !== key));
    };
    strip.querySelectorAll<HTMLElement>('[data-seg-btn]').forEach((b) => { b.onclick = () => show(b.dataset.segBtn || ''); });
    show(strip.querySelector<HTMLElement>('[data-seg-btn].active')?.dataset.segBtn || '');
  });
  document.getElementById('txConfirmCancel')!.onclick = closeTxConfirm;
  document.getElementById('txConfirmSend')!.onclick = () => { const go = txConfirmSend; closeTxConfirm(); go?.(); };
  document.getElementById('failRetry')!.onclick = () => { const r = failRetry; hideFailReceipt(); r?.(); };
  document.getElementById('failPick')!.onclick = () => { hideFailReceipt(); openBleModal(); };
  document.getElementById('failDismiss')!.onclick = hideFailReceipt;
  document.getElementById('actStop')!.onclick = () => {
    stopWifiScanTimer();
    setActivity('sending', 'sys.stop');
    sendCmd('sys.stop');
  };
  document.getElementById('sniffClearBtn')!.onclick = () => { snifferPackets.length = 0; selectedPktIdx = -1; renderSnifferList(); renderInspector(); };
  document.getElementById('sniffImportSubBtn')!.onclick = async () => {
    try {
      const picked = await open({ multiple: false, filters: [{ name: 'Flipper SubGHz', extensions: ['sub', 'txt'] }] }).catch(() => null);
      if (typeof picked !== 'string' || !picked) return;
      const txt = await readTextFile(picked);
      let freqHz = 433920000;
      let mod = 'OOK';
      const timings: number[] = [];
      let hexData = '';
      for (const line of txt.split(/\r?\n/)) {
        const ln = line.trim();
        if (ln.startsWith('Frequency:')) freqHz = parseInt(ln.slice(10).trim(), 10) || 433920000;
        else if (ln.startsWith('Preset:')) { if (ln.includes('2FSK') || ln.includes('FSK')) mod = '2-FSK'; }
        else if (ln.startsWith('RAW_Data:')) {
          ln.slice(9).trim().split(/\s+/).forEach((v) => { const n = parseInt(v, 10); if (!Number.isNaN(n)) timings.push(n); });
        } else if (ln.startsWith('Key:')) {
          hexData = ln.slice(4).replace(/[^0-9A-Fa-f]/g, '').toUpperCase();
        }
      }
      if (!hexData && timings.length > 0) {
        hexData = timings.slice(0, 16).map((v) => (v > 0 ? 'F' : '0')).join('').slice(0, 16);
      }
      snifferPackets.push({
        ts: Date.now(),
        freq: freqHz / 1e6,
        mod,
        rssi: -50,
        len: Math.floor(hexData.length / 2),
        data: hexData,
        module: 0,
        timings: timings.slice(0, 64),
      });
      selectedPktIdx = snifferPackets.length - 1;
      renderSnifferList();
      renderInspector();
      toast(`Imported .sub (${(freqHz / 1e6).toFixed(2)} MHz)`);
    } catch (e) { toast(`Import .sub error: ${String(e)}`); }
  };
  document.getElementById('sniffExportSubBtn')!.onclick = async () => {
    const p = snifferPackets[selectedPktIdx];
    if (!p) { toast('Select a packet to export as .sub first'); return; }
    try {
      const chosen = await save({ defaultPath: `sharkos_${p.freq.toFixed(2)}.sub`, filters: [{ name: 'Flipper SubGHz', extensions: ['sub'] }] });
      if (!chosen) return;
      const lines = [
        'Filetype: Flipper SubGhz Key File',
        'Version: 1',
        `Frequency: ${Math.round(p.freq * 1e6)}`,
        `Preset: ${p.mod === '2-FSK' ? 'FuriHalSubGhzPreset2FSKDev238Async' : 'FuriHalSubGhzPresetOok650Async'}`,
        p.timings?.length ? 'Protocol: RAW' : 'Protocol: Princeton',
      ];
      if (p.timings?.length) lines.push(`RAW_Data: ${p.timings.join(' ')}`);
      else lines.push(`Key: ${(p.data || '534841524B').padEnd(16, '0').match(/.{1,2}/g)?.join(' ') || '00'}`);
      await writeFile(chosen, new TextEncoder().encode(lines.join('\n') + '\n'));
      toast('Saved Flipper .sub file!');
    } catch (e) { toast(`Export .sub error: ${String(e)}`); }
  };
  document.getElementById('sniffSaveDbBtn')!.onclick = async () => {
    try {
      const stats = await invoke<{ total_count: number }>('sniffer_session_append', {
        entries: snifferPackets.map((p) => ({
          timestamp_ms: Math.round(p.ts),
          freq: p.freq,
          mod_name: p.mod || 'ASK',
          rssi: Math.round(p.rssi),
          len: Math.round(p.len),
          data: p.data || '',
          module: Math.round(p.module ?? 1),
        })),
      });
      toast(`Saved ${snifferPackets.length} pkts (DB total: ${stats.total_count})`);
    } catch (e) { toast(`DB save err: ${String(e)}`); }
  };
  document.getElementById('sniffLoadDbBtn')?.addEventListener('click', async () => {
    try {
      const page = await invoke<{ rows: Array<{ timestamp_ms: number; freq: number; mod_name: string; rssi: number; len: number; data: string; module: number }>; total_count: number }>('sniffer_session_page', {
        offset: 0, limit: 200, minRssi: -130, minLen: 0,
      });
      snifferPackets.length = 0;
      for (const r of page.rows) {
        snifferPackets.push({ ts: r.timestamp_ms, freq: r.freq, mod: r.mod_name, rssi: r.rssi, len: r.len, data: r.data, module: r.module });
      }
      selectedPktIdx = snifferPackets.length > 0 ? 0 : -1;
      renderSnifferList();
      renderInspector();
      toast(`Loaded ${page.rows.length}/${page.total_count} pkts from SQLite`);
    } catch (e) { toast(`DB load err: ${String(e)}`); }
  });
  document.querySelectorAll<HTMLElement>('[data-insp-mode]').forEach((b) => {
    b.onclick = () => { inspectorMode = (b.dataset.inspMode as any) || 'hex'; renderInspector(); };
  });
  document.getElementById('sniffReplayBtn')!.onclick = async () => {
    const p = snifferPackets[selectedPktIdx];
    if (!p || !p.data) { toast('Select a packet with payload first'); return; }
    const count = parseInt((document.getElementById('sniffRepeatCnt') as HTMLSelectElement)?.value || '1', 10) || 1;
    for (let i = 0; i < count; i++) {
      await sendCmd('subghz.packet.send', { frequency_mhz: p.freq, modulation: p.mod, data: p.data });
      if (i + 1 < count) await new Promise((r) => setTimeout(r, 150));
    }
    toast(`Repeated ${count}× @ ${p.freq.toFixed(2)} MHz`);
  };

  // Wi-Fi + PCAP + REST + WPA/TLS
  document.getElementById('wifiScanBtn')!.onclick = () => {
    stopWifiScanTimer();
    wifiScanStartMs = Date.now();
    const tBadge = document.getElementById('wifiScanTimeBadge');
    if (tBadge) { tBadge.className = 'badge warn'; tBadge.textContent = '0.0s'; }
    wifiScanTimer = window.setInterval(() => {
      if (tBadge) tBadge.textContent = `${((Date.now() - wifiScanStartMs) / 1000).toFixed(1)}s`;
    }, 100);
    toast('Scanning Wi-Fi APs...');
    sendCmd('wifi.sniffer.start');
  };
  document.getElementById('wifiStopBtn')!.onclick = () => {
    stopWifiScanTimer();
    sendCmd('wifi.sniffer.stop');
  };
  document.getElementById('wifiClearBtn')!.onclick = () => {
    stopWifiScanTimer();
    const list = document.getElementById('wifiList');
    const badge = document.getElementById('wifiCountBadge');
    const tBadge = document.getElementById('wifiScanTimeBadge');
    if (list) list.innerHTML = '';
    if (badge) badge.textContent = '0 APs';
    if (tBadge) { tBadge.className = 'badge nc'; tBadge.textContent = '0.0s'; }
    if (wifiChart) {
      wifiChart.data.labels = [];
      wifiChart.data.datasets[0].data = [];
      wifiChart.update('none');
    }
  };
  document.getElementById('wcapStartBtn')!.onclick = () => { toast('Starting 802.11 capture...'); sendCmd('wifi.capture.start'); };
  document.getElementById('wcapStopBtn')!.onclick = () => sendCmd('wifi.capture.stop');
  document.getElementById('wcapClearBtn')!.onclick = () => {
    wifiCapFrames.length = 0;
    selectedWcapIdx = -1;
    renderWifiCaptureLog();
  };
  document.getElementById('wcapInspectCheckBtn')!.onclick = async () => {
    const f = wifiCapFrames[selectedWcapIdx];
    if (!f || !f.hex) {
      toast('Select a captured frame with hex payload first');
      return;
    }
    const log = document.getElementById('wcapLog')!;
    try {
      const wpa = await invoke<string>('analyze_wifi_frames', { mode: 'wpa', hexFrames: [f.hex] });
      const tls = await invoke<string>('analyze_wifi_frames', { mode: 'tls', hexFrames: [f.hex] });
      renderWcapInspector();
      log.textContent += `\n\n[Packet Check]\nWPA: ${wpa}\nTLS: ${tls}`;
    } catch (e) {
      toast(String(e));
    }
  };
  document.getElementById('wcapFilter')!.oninput = renderWifiCaptureLog;
  document.getElementById('wcapExportBtn')!.onclick = async () => {
    if (wifiCapFrames.length === 0) {
      toast('No captured frames to save yet');
      return;
    }
    try {
      const chosen = await save({
        defaultPath: `sharkos_wifi_${Date.now()}.pcap`,
        filters: [{ name: 'PCAP Capture', extensions: ['pcap'] }],
      });
      if (!chosen) {
        toast('Save cancelled');
        return;
      }
      if (chosen.startsWith('content://')) {
        const bytes = await invoke<number[]>('export_wifi_pcap_bytes', { frames: wifiCapFrames });
        await writeFile(chosen, new Uint8Array(bytes));
        const msg = `Saved ${wifiCapFrames.length} frames (${bytes.length} bytes) -> ${chosen}`;
        toast(msg);
        document.getElementById('wcapLog')!.textContent = msg;
      } else {
        const msg = await invoke<string>('export_wifi_pcap', { frames: wifiCapFrames, customPath: chosen });
        toast(msg);
        document.getElementById('wcapLog')!.textContent = msg;
      }
    } catch (e) {
      toast(`PCAP save error: ${String(e)}`);
    }
  };
  document.getElementById('restSendBtn')!.onclick = async () => {
    const method = (document.getElementById('restMethod') as HTMLSelectElement).value;
    const url = (document.getElementById('restUrl') as HTMLInputElement).value;
    const out = document.getElementById('restOutput')!;
    out.textContent = `Sending ${method} ${url}...`;
    try {
      out.textContent = await invoke<string>('send_http_request', { method, url, body: '' });
    } catch (e) { out.textContent = `Error: ${String(e)}`; }
  };
  document.getElementById('wpaCheckBtn')!.onclick = async () => {
    const hex = (document.getElementById('wpaHexInput') as HTMLInputElement).value;
    const out = document.getElementById('restOutput')!;
    try { out.textContent = await invoke<string>('analyze_wifi_frames', { mode: 'wpa', hexFrames: [hex] }); }
    catch (e) { out.textContent = String(e); }
  };
  document.getElementById('tlsCheckBtn')!.onclick = async () => {
    const hex = (document.getElementById('wpaHexInput') as HTMLInputElement).value;
    const out = document.getElementById('restOutput')!;
    try { out.textContent = await invoke<string>('analyze_wifi_frames', { mode: 'tls', hexFrames: [hex] }); }
    catch (e) { out.textContent = String(e); }
  };
  document.getElementById('apCapturePickBtn')!.onclick = async () => {
    try {
      const def = await invoke<string>('default_capture_path').catch(() => 'sharkos_ap_capture.ndjson');
      const pathIn = document.getElementById('apCapturePath') as HTMLInputElement;
      const inspIn = document.getElementById('inspFilePath') as HTMLInputElement | null;
      const chosen = await save({
        defaultPath: pathIn.value.trim() || def,
        filters: [{ name: 'Capture Log', extensions: ['ndjson', 'jsonl', 'log'] }],
      }).catch(() => null);
      const finalPath = (chosen && !chosen.startsWith('content://')) ? chosen : (pathIn.value.trim() || def);
      pathIn.value = finalPath;
      if (inspIn && !inspIn.value.trim()) inspIn.value = finalPath;
      toast(`Capture path set: ${finalPath}`);
    } catch (e) {
      toast(String(e));
    }
  };
  document.getElementById('wifiBeaconSendBtn')!.onclick = () => sendCmd('wifi.beacon.send', {
    ssid: (document.getElementById('wifiBeaconSsid') as HTMLInputElement).value,
    channel: parseInt((document.getElementById('wifiBeaconCh') as HTMLInputElement).value, 10) || 6,
  });
  document.getElementById('wifiSpoofStartBtn')!.onclick = async () => {
    const ssid = (document.getElementById('wifiBeaconSsid') as HTMLInputElement).value.trim() || 'SharkOS-AP';
    const ch = parseInt((document.getElementById('wifiBeaconCh') as HTMLInputElement).value, 10) || 6;
    const sec = (document.getElementById('wifiApSec') as HTMLSelectElement).value;
    const tech = (document.getElementById('wifiApTech') as HTMLSelectElement).value;
    const password = (document.getElementById('wifiApPass') as HTMLInputElement).value;
    const recToggle = (document.getElementById('apCaptureToggle') as HTMLInputElement).checked;
    const captiveToggle = (document.getElementById('apCaptiveToggle') as HTMLInputElement).checked;
    const capPath = (document.getElementById('apCapturePath') as HTMLInputElement).value.trim();
    if (recToggle && !capPath) {
      toast('Set capture file path before recording!');
      return;
    }
    apPreviewItems.length = 0;
    renderApPreview();
    toast(`Starting AP "${ssid}" (${sec}, ${tech})...`);
    await sendCmd('wifi.spoofer.start', {
      ssid,
      password,
      security: sec,
      tech,
      channel: ch,
      joinable: !ssid.includes(','),
      record: recToggle,
      captive: captiveToggle,
    });
  };
  document.getElementById('wifiSpoofStopBtn')!.onclick = () => sendCmd('wifi.spoofer.stop');

  // Tools / Capture File Inspector
  const loadInspectorFile = async () => {
    const p = ((document.getElementById('inspFilePath') as HTMLInputElement).value || '').trim();
    const filter = ((document.getElementById('inspFilterInput') as HTMLInputElement).value || '').trim();
    if (!p) { toast('Enter or browse a capture file path first'); return; }
    try {
      if (p.startsWith('content://')) {
        const txt = await readTextFile(p);
        const needle = filter.toUpperCase();
        const lines = txt.split(/\r?\n/).filter((l) => l.trim().length > 0);
        inspectorRecords = lines
          .filter((l) => !needle || l.toUpperCase().includes(needle))
          .slice(-200)
          .map((l) => { try { return JSON.parse(l); } catch { return { raw: l }; } });
        selectedInspIdx = -1;
        renderInspectorRecords();
        toast(`Loaded ${inspectorRecords.length} record(s)`);
      } else {
        const raw = await invoke<string>('read_capture_log', { path: p, filter: filter || null, limit: 250 });
        const parsed = JSON.parse(raw);
        inspectorRecords = Array.isArray(parsed.matches) ? parsed.matches : [];
        selectedInspIdx = -1;
        renderInspectorRecords();
        const badge = document.getElementById('inspStatsBadge');
        if (badge) badge.textContent = `${inspectorRecords.length} / ${parsed.total_lines ?? 0} (${Math.round((parsed.file_size || 0) / 1024)} KB)`;
        toast(`Loaded ${inspectorRecords.length} record(s)`);
      }
    } catch (e) {
      toast(`Load error: ${String(e)}`);
    }
  };
  document.getElementById('inspBrowseBtn')!.onclick = async () => {
    try {
      const def = await invoke<string>('default_capture_path').catch(() => '');
      const apPath = (document.getElementById('apCapturePath') as HTMLInputElement | null)?.value.trim() || '';
      const picked = await open({ multiple: false, directory: false }).catch(() => null);
      const pathEl = document.getElementById('inspFilePath') as HTMLInputElement;
      if (typeof picked === 'string' && picked) pathEl.value = picked;
      else if (!pathEl.value.trim()) pathEl.value = apPath || def;
    } catch (e) { toast(String(e)); }
  };
  document.getElementById('inspLoadBtn')!.onclick = loadInspectorFile;
  document.getElementById('inspFilterInput')!.oninput = loadInspectorFile;
  document.getElementById('wifiSaveProfBtn')!.onclick = () => {
    const ssid = (document.getElementById('wifiBeaconSsid') as HTMLInputElement).value || 'SharkOS-Test';
    const ch = parseInt((document.getElementById('wifiBeaconCh') as HTMLInputElement).value, 10) || 6;
    addQuickProfile({
      kind: 'wifi',
      title: `Beacon: ${ssid}`,
      subtitle: `Channel ${ch} · 802.11 Beacon`,
      action: 'wifi.beacon.send',
      params: { ssid, channel: ch },
    });
    toast(`Saved beacon profile "${ssid}"`);
  };

  // BLE Remote Maker: Record toggle, RSSI threshold slider, Add Button modal, & Export
  const updateBleRecordBtn = () => {
    const btn = document.getElementById('bleScanStartBtn') as HTMLButtonElement | null;
    if (btn) {
      if (bleRecording) {
        btn.textContent = '■ Stop Recording';
        btn.className = 'btn danger grow';
      } else {
        btn.textContent = '● Start Recording';
        btn.className = 'btn primary grow';
      }
    }
    renderBleDeviceList();
  };
  document.getElementById('bleFilterInput')!.oninput = renderBleDeviceList;
  const rssiSlider = document.getElementById('bleRssiSlider') as HTMLInputElement | null;
  const rssiVal = document.getElementById('bleRssiVal');
  if (rssiSlider) {
    bleRssiThreshold = parseInt(rssiSlider.value, 10) || -75;
    if (rssiVal) rssiVal.textContent = `${bleRssiThreshold} dBm`;
    rssiSlider.oninput = () => {
      bleRssiThreshold = parseInt(rssiSlider.value, 10) || -75;
      if (rssiVal) rssiVal.textContent = `${bleRssiThreshold} dBm`;
      renderBleDeviceList();
      if (bleRecording) {
        if (bleSliderDebounce !== null) window.clearTimeout(bleSliderDebounce);
        bleSliderDebounce = window.setTimeout(() => {
          sendCmd('ble.scan.start', { rssi_threshold: bleRssiThreshold }, true);
        }, 350);
      }
    };
  }
  document.getElementById('bleScanStartBtn')!.onclick = () => {
    if (bleRecording) {
      bleRecording = false;
      updateBleRecordBtn();
      sendCmd('ble.scan.stop');
      toast('Stopped BLE recording');
      return;
    }
    bleRecording = true;
    updateBleRecordBtn();
    const list = document.getElementById('bleList');
    if (list && bleDiscoveredCache.length === 0) {
      list.innerHTML = `<div class="diag-detail">Recording BLE packets ≥ ${bleRssiThreshold} dBm — press your remote buttons now!</div>`;
    }
    toast(`Recording BLE ≥ ${bleRssiThreshold} dBm...`);
    sendCmd('ble.scan.start', { rssi_threshold: bleRssiThreshold });
  };
  document.getElementById('bleScanStopBtn')!.onclick = () => {
    bleRecording = false;
    updateBleRecordBtn();
    sendCmd('ble.scan.stop');
  };
  document.getElementById('bleClearBtn')!.onclick = () => {
    bleDiscoveredCache = [];
    renderBleDeviceList();
  };

  // Add Button Modal handlers
  document.getElementById('bleAddModalClose')!.onclick = closeBleAddModal;
  document.getElementById('bleAddCancelBtn')!.onclick = closeBleAddModal;
  document.getElementById('bleAddConfirmBtn')!.onclick = () => {
    if (!blePendingAddItem) { closeBleAddModal(); return; }
    const remName = ((document.getElementById('bleAddRemoteName') as HTMLInputElement).value || '').trim() || 'My BLE Remote';
    const btnLabel = ((document.getElementById('bleAddButtonName') as HTMLInputElement).value || '').trim();
    if (!btnLabel) {
      toast('Enter a button name first');
      return;
    }
    const d = blePendingAddItem;
    const all = loadBleProfiles();
    let pf = all.find((p) => p.profile.toLowerCase() === remName.toLowerCase());
    if (!pf) {
      pf = { profile: remName, buttons: [] };
      all.push(pf);
    }
    const existing = pf.buttons.findIndex((b) => b.label.toLowerCase() === btnLabel.toLowerCase());
    const entry: BleRemoteButton = {
      id: `${Date.now()}_${Math.random().toString(36).slice(2, 6)}`,
      label: btnLabel,
      raw_hex: d.raw || '',
      manufacturer: d.manuf || '',
      service_uuid: d.svc || '',
      name: d.name && d.name !== '(no name)' ? d.name : '',
      mac: d.addr || '',
      spoof_mac: false,
      goes: 1,
    };
    if (existing >= 0) pf.buttons[existing] = entry;
    else pf.buttons.push(entry);
    saveBleProfiles(all);
    const sel = document.getElementById('bleProfSelect') as HTMLSelectElement | null;
    if (sel) sel.value = pf.profile;
    const profNameIn = document.getElementById('bleProfName') as HTMLInputElement | null;
    if (profNameIn) profNameIn.value = pf.profile;
    renderBleProfilesUI();
    renderHomeProfiles();
    closeBleAddModal();
    toast(`Added "${btnLabel}" to ${pf.profile}`);
  };

  // Export Remote (JSON & CSV)
  const getActiveBleProfile = (): BleRemoteProfile | null => {
    const all = loadBleProfiles();
    if (all.length === 0) return null;
    const selVal = (document.getElementById('bleProfSelect') as HTMLSelectElement | null)?.value || '';
    return all.find((p) => p.profile === selVal) || all[0];
  };
  const safeSlug = (s: string) => s.toLowerCase().replace(/[^a-z0-9]+/g, '_').replace(/^_|_$/g, '') || 'ble_remote';

  document.getElementById('bleExportJsonBtn')!.onclick = async () => {
    const pf = getActiveBleProfile();
    if (!pf || pf.buttons.length === 0) {
      toast('Add at least one button to a remote before exporting');
      return;
    }
    try {
      const chosen = await save({
        defaultPath: `${safeSlug(pf.profile)}.ble.json`,
        filters: [{ name: 'BLE Remote JSON', extensions: ['json'] }],
      });
      if (!chosen) return;
      const payload = {
        format: 'sharkos-ble-remote-v1',
        remote: pf.profile,
        exported_at: new Date().toISOString(),
        buttons: pf.buttons.map((b) => ({
          label: b.label,
          mac: b.mac || '',
          raw_hex: b.raw_hex || '',
          manufacturer: b.manufacturer || '',
          service_uuid: b.service_uuid || '',
          name: b.name || '',
          spoof_mac: !!b.spoof_mac,
          goes: b.goes || 1,
          max_power: true,
        })),
      };
      await writeFile(chosen, new TextEncoder().encode(JSON.stringify(payload, null, 2) + '\n'));
      toast(`Exported ${pf.buttons.length} button(s) to JSON`);
    } catch (e) {
      toast(`Export JSON error: ${String(e)}`);
    }
  };

  document.getElementById('bleExportCsvBtn')!.onclick = async () => {
    const pf = getActiveBleProfile();
    if (!pf || pf.buttons.length === 0) {
      toast('Add at least one button to a remote before exporting');
      return;
    }
    try {
      const chosen = await save({
        defaultPath: `${safeSlug(pf.profile)}.csv`,
        filters: [{ name: 'CSV Table', extensions: ['csv'] }],
      });
      if (!chosen) return;
      const esc = (v: string) => `"${String(v ?? '').replace(/"/g, '""')}"`;
      const lines = [
        'remote,button_label,mac,raw_hex,manufacturer,service_uuid,name,spoof_mac,goes',
        ...pf.buttons.map((b) => [
          esc(pf.profile),
          esc(b.label),
          esc(b.mac || ''),
          esc(b.raw_hex || ''),
          esc(b.manufacturer || ''),
          esc(b.service_uuid || ''),
          esc(b.name || ''),
          b.spoof_mac ? 'true' : 'false',
          String(b.goes || 1),
        ].join(',')),
      ];
      await writeFile(chosen, new TextEncoder().encode(lines.join('\n') + '\n'));
      toast(`Exported ${pf.buttons.length} button(s) to CSV`);
    } catch (e) {
      toast(`Export CSV error: ${String(e)}`);
    }
  };

  const collectBleForm = () => {
    const raw_hex = (document.getElementById('bleEmuRaw') as HTMLInputElement).value.replace(/\s+/g, '');
    const name = (document.getElementById('bleEmuName') as HTMLInputElement).value.trim();
    const service_uuid = (document.getElementById('bleEmuUuid') as HTMLInputElement).value.trim();
    const manufacturer = (document.getElementById('bleEmuManuf') as HTMLInputElement).value.replace(/\s+/g, '');
    const mac = (document.getElementById('bleEmuMac') as HTMLInputElement).value.trim();
    const spoof_mac = (document.getElementById('bleEmuSpoof') as HTMLInputElement).checked;
    const goes = Math.max(1, parseInt((document.getElementById('bleEmuGoes') as HTMLInputElement).value, 10) || 1);
    return { raw_hex, name, service_uuid, manufacturer, mac, spoof_mac, goes };
  };

  document.getElementById('bleBlastBtn')!.onclick = () => {
    const f = collectBleForm();
    if (!f.raw_hex && !f.manufacturer && !f.name && !f.service_uuid) {
      toast('Scan a remote or enter Raw Adv Hex / Name first');
      return;
    }
    toast(`⚡ Blasting BLE (${f.goes}× @ MAX)...`);
    return sendCmd('ble.blast', { ...f, max_power: true });
  };
  document.getElementById('bleEmuStartBtn')!.onclick = () => {
    const f = collectBleForm();
    toast('Starting continuous BLE broadcast...');
    return sendCmd('ble.emulate.start', { ...f, goes: 0, duration_ms: 0 });
  };
  document.getElementById('bleEmuStopBtn')!.onclick = () => sendCmd('ble.emulate.stop');

  document.getElementById('bleProfSelect')!.onchange = (ev) => {
    const val = (ev.target as HTMLSelectElement).value;
    if (val) (document.getElementById('bleProfName') as HTMLInputElement).value = val;
    renderBleProfilesUI();
  };
  document.getElementById('bleSaveBtnProf')!.onclick = () => {
    const profName = ((document.getElementById('bleProfName') as HTMLInputElement).value || '').trim() || 'My Remote';
    const btnLabel = ((document.getElementById('bleProfBtnLabel') as HTMLInputElement).value || '').trim() || 'Button';
    const f = collectBleForm();
    if (!f.raw_hex && !f.manufacturer && !f.name && !f.service_uuid) {
      toast('Capture or enter a BLE blast payload before saving');
      return;
    }
    const all = loadBleProfiles();
    let pf = all.find((p) => p.profile.toLowerCase() === profName.toLowerCase());
    if (!pf) {
      pf = { profile: profName, buttons: [] };
      all.push(pf);
    }
    const existing = pf.buttons.findIndex((b) => b.label.toLowerCase() === btnLabel.toLowerCase());
    const entry: BleRemoteButton = {
      id: `${Date.now()}_${Math.random().toString(36).slice(2, 6)}`,
      label: btnLabel,
      ...f,
    };
    if (existing >= 0) pf.buttons[existing] = entry;
    else pf.buttons.push(entry);
    saveBleProfiles(all);
    const sel = document.getElementById('bleProfSelect') as HTMLSelectElement;
    sel.value = pf.profile;
    renderBleProfilesUI();
    renderHomeProfiles();
    toast(`Saved "${btnLabel}" to ${pf.profile}`);
  };
  document.getElementById('bleDelProfBtn')!.onclick = () => {
    const sel = document.getElementById('bleProfSelect') as HTMLSelectElement;
    if (!sel.value) return;
    saveBleProfiles(loadBleProfiles().filter((p) => p.profile !== sel.value));
    renderBleProfilesUI();
    renderHomeProfiles();
    toast(`Deleted remote "${sel.value}"`);
  };

  const closeBleRenameModal = () => {
    document.getElementById('bleRenameModal')?.classList.remove('open');
  };
  document.getElementById('bleRenameProfBtn')!.onclick = () => {
    const sel = document.getElementById('bleProfSelect') as HTMLSelectElement;
    if (!sel.value) { toast('No remote selected to rename'); return; }
    const input = document.getElementById('bleRenameInput') as HTMLInputElement;
    input.value = sel.value;
    document.getElementById('bleRenameModal')?.classList.add('open');
    window.setTimeout(() => { input.focus(); input.select(); }, 60);
  };
  document.getElementById('bleRenameModalClose')!.onclick = closeBleRenameModal;
  document.getElementById('bleRenameCancelBtn')!.onclick = closeBleRenameModal;
  document.getElementById('bleRenameConfirmBtn')!.onclick = () => {
    const sel = document.getElementById('bleProfSelect') as HTMLSelectElement;
    const oldName = sel.value;
    const newName = ((document.getElementById('bleRenameInput') as HTMLInputElement).value || '').trim();
    if (!oldName) { closeBleRenameModal(); return; }
    if (!newName) { toast('Enter a remote name'); return; }
    if (newName === oldName) { closeBleRenameModal(); return; }
    const all = loadBleProfiles();
    if (all.some((p) => p.profile.toLowerCase() === newName.toLowerCase() && p.profile !== oldName)) {
      toast(`Remote "${newName}" already exists`);
      return;
    }
    const target = all.find((p) => p.profile === oldName);
    if (target) {
      target.profile = newName;
      saveBleProfiles(all);
      const profNameIn = document.getElementById('bleProfName') as HTMLInputElement | null;
      if (profNameIn) profNameIn.value = newName;
      sel.value = newName;
      renderBleProfilesUI();
      const selAfter = document.getElementById('bleProfSelect') as HTMLSelectElement | null;
      if (selAfter) selAfter.value = newName;
      renderBleProfilesUI();
      renderHomeProfiles();
      toast(`Renamed remote to "${newName}"`);
    }
    closeBleRenameModal();
  };

  document.getElementById('bleGattBtn')!.onclick = () => {
    toast('Exploring target GATT & reading chars...');
    sendCmd('ble.gatt.explore', { mac: (document.getElementById('bleGattMac') as HTMLInputElement).value.trim() });
  };
  document.getElementById('bleTrackStartBtn')!.onclick = () => {
    const mac = (document.getElementById('bleGattMac') as HTMLInputElement).value.trim();
    const rb = document.getElementById('bleRadarBadge');
    if (rb) { rb.className = 'badge warn'; rb.textContent = 'TRACK'; }
    toast(mac ? `Tracking ${mac}...` : 'Tracking nearest BLE RSSI...');
    sendCmd('ble.track.start', { mac });
  };
  document.getElementById('bleTrackStopBtn')!.onclick = () => {
    sendCmd('ble.track.stop');
    const rb = document.getElementById('bleRadarBadge');
    if (rb) { rb.className = 'badge nc'; rb.textContent = 'IDLE'; }
  };
  document.getElementById('hidScriptBtn')!.onclick = () => {
    toast('Running HID script...');
    sendCmd('hid.script', { script: (document.getElementById('hidScriptInput') as HTMLInputElement).value });
  };
  document.getElementById('nrfStartBtn')!.onclick = () => { toast('Starting nRF24 scan...'); sendCmd('nrf.scan.start'); };
  document.getElementById('nrfStopBtn')!.onclick = () => sendCmd('nrf.scan.stop');
  document.getElementById('nrfClearBtn')!.onclick = () => {
    nrfBins.fill(0);
    if (nrfChart) {
      nrfChart.data.labels = nrfBins.map((_, i) => String(2400 + i));
      nrfChart.data.datasets[0].data = [...nrfBins];
      nrfChart.update('none');
    }
  };

  // Tools: NFC / IR / GPIO
  document.getElementById('nfcStartBtn')!.onclick = () => { toast('Polling A/B/F & Apple ECP...'); sendCmd('nfc.poll.start'); };
  document.getElementById('nfcDumpBtn')!.onclick = () => { toast('Dumping Tag / Inspecting EMV...'); sendCmd('nfc.dump'); };
  document.getElementById('nfcReaderBtn')!.onclick = () => { toast('Probing for 13.56 MHz Reader...'); sendCmd('nfc.reader.detect'); };
  document.getElementById('nfcStopBtn')!.onclick = () => sendCmd('nfc.poll.stop');
  document.getElementById('nfcWriteBtn')!.onclick = () => {
    const kind = (document.getElementById('nfcNdefKind') as HTMLSelectElement).value;
    const val = (document.getElementById('nfcWriteText') as HTMLInputElement).value.trim();
    const pass = (document.getElementById('nfcNdefPass') as HTMLInputElement).value;
    toast(`Writing NDEF (${kind}) to NTAG...`);
    sendCmd('nfc.ndef.write', { kind, text: val, url: val, ssid: val, pass });
  };
  document.getElementById('nfcExportBtn')!.onclick = async () => {
    if (!lastNfcDump || !lastNfcDump.uid) { toast('Run Dump/EMV on a tag first'); return; }
    try {
      const uidFmt = String(lastNfcDump.uid).toUpperCase().match(/.{1,2}/g)?.join(' ') || lastNfcDump.uid;
      const chosen = await save({ defaultPath: `sharkos_${lastNfcDump.uid}.nfc`, filters: [{ name: 'Flipper NFC', extensions: ['nfc'] }] });
      if (!chosen) return;
      const lines = [
        'Filetype: Flipper NFC device',
        'Version: 4',
        `Device type: ${String(lastNfcDump.kind || 'NTAG2xx').includes('NTAG') ? 'NTAG2xx' : 'ISO14443-3A'}`,
        `UID: ${uidFmt}`,
        'ATQA: 00 44',
        'SAK: 00',
      ];
      if (Array.isArray(lastNfcDump.pages)) {
        lines.push(`Pages total: ${lastNfcDump.pages.length}`);
        lastNfcDump.pages.forEach((p: string, idx: number) => {
          lines.push(`Page ${idx}: ${(p.match(/.{1,2}/g) || []).join(' ')}`);
        });
      }
      await writeFile(chosen, new TextEncoder().encode(lines.join('\n') + '\n'));
      toast('Saved Flipper .nfc file!');
    } catch (e) { toast(`Export .nfc error: ${String(e)}`); }
  };
  document.getElementById('nfcEmulateBtn')!.onclick = () => { toast('Emulating NFC UID...'); sendCmd('nfc.emulate', { uid: (document.getElementById('nfcEmuText') as HTMLInputElement).value }); };
  document.getElementById('nfcP2pBtn')!.onclick = () => { toast('Probing NFC P2P...'); sendCmd('nfc.p2p', { text: (document.getElementById('nfcEmuText') as HTMLInputElement).value }); };
  document.getElementById('nfcClearSavedBtn')!.onclick = () => { localStorage.removeItem(SAVED_NFC_KEY); renderSavedNfc(); };

  document.querySelectorAll<HTMLElement>('[data-ir-preset]').forEach((b) => {
    b.onclick = () => { toast(`Sending IR ${b.dataset.irPreset}...`); sendCmd('ir.universal', { preset: b.dataset.irPreset }); };
  });
  document.getElementById('irSendBtn')!.onclick = () => {
    const [a, c] = (document.getElementById('irCmdInput') as HTMLInputElement).value.split(',').map((n) => parseInt(n.trim(), 10) || 0);
    const proto = (document.getElementById('irProto') as HTMLSelectElement).value;
    toast(`Sending ${proto} IR...`);
    return sendCmd('ir.send', { proto, addr: a, cmd: c });
  };
  document.getElementById('irSaveProfBtn')!.onclick = () => {
    const [a, c] = (document.getElementById('irCmdInput') as HTMLInputElement).value.split(',').map((n) => parseInt(n.trim(), 10) || 0);
    const proto = (document.getElementById('irProto') as HTMLSelectElement).value;
    addQuickProfile({
      kind: 'ir',
      title: `IR ${proto} (${a},${c})`,
      subtitle: `Protocol ${proto} · Addr ${a} Cmd ${c}`,
      action: 'ir.send',
      params: { proto, addr: a, cmd: c },
    });
    toast(`Saved IR profile (${proto} ${a},${c})`);
  };
  document.getElementById('irLearnStartBtn')!.onclick = () => { toast('IR Learn active — press remote'); sendCmd('ir.recv.start'); };
  document.getElementById('irLearnStopBtn')!.onclick = () => sendCmd('ir.recv.stop');
  document.getElementById('irClearSavedBtn')!.onclick = () => { localStorage.removeItem(SAVED_IR_KEY); renderSavedIr(); };

  document.getElementById('scopeStartBtn')!.onclick = () => { toast('Streaming ADC GPIO3...'); sendCmd('oscilloscope.start'); };
  document.getElementById('scopeStopBtn')!.onclick = () => sendCmd('oscilloscope.stop');
  document.getElementById('waveStartBtn')!.onclick = () => {
    const f = parseInt((document.getElementById('waveFreqInput') as HTMLInputElement).value, 10) || 1000;
    toast(`Starting ${f} Hz wave...`);
    sendCmd('wave.start', { freq_hz: f });
  };
  document.getElementById('waveStopBtn')!.onclick = () => sendCmd('wave.stop');
  document.getElementById('waveSaveProfBtn')!.onclick = () => {
    const f = parseInt((document.getElementById('waveFreqInput') as HTMLInputElement).value, 10) || 1000;
    addQuickProfile({
      kind: 'wave',
      title: `Wave ${f} Hz`,
      subtitle: `GPIO47 50% duty square wave`,
      action: 'wave.start',
      params: { freq_hz: f },
    });
    toast(`Saved Wave ${f} Hz profile`);
  };
  document.getElementById('i2cScanBtn')!.onclick = () => { toast('Scanning I2C bus...'); sendCmd('i2c.scan.once'); };
  document.getElementById('gpioReadBtn')!.onclick = () => { toast('Reading GPIOs...'); sendCmd('gpio.read'); };
  document.getElementById('dhtReadBtn')!.onclick = () => { toast('Reading DHT11...'); sendCmd('dht.read'); };
  document.getElementById('gpsReadBtn')!.onclick = () => { toast('Polling UART1 GPS...'); sendCmd('gps.read'); };
  document.getElementById('gpioMonStartBtn')!.onclick = () => { toast('GPIO Edge Monitor started'); sendCmd('gpio.monitor.start'); };
  document.getElementById('gpioMonStopBtn')!.onclick = () => sendCmd('gpio.monitor.stop');
  document.getElementById('cellScanBtn')!.onclick = async () => {
    const out = document.getElementById('cell-scan-output');
    if (out) out.textContent = 'Scanning Android TelephonyManager...';
    try {
      const raw = await invoke<string>('cell_scan_start');
      const parsed = typeof raw === 'string' ? JSON.parse(raw) : raw;
      if (parsed && parsed.ok) {
        const lines: string[] = [];
        lines.push(`${parsed.operator || 'Carrier'} · ${parsed.count ?? 0} cell(s)`);
        for (const c of (parsed.cells || []).slice(0, 8)) {
          const reg = c.registered ? ' [REG]' : '';
          lines.push(`${c.type || 'CELL'}${reg} ${c.mcc}-${c.mnc} CID:${c.cid} PCI:${c.pci ?? '-'} TAC:${c.tac ?? '-'} ARFCN:${c.earfcn ?? '-'} ${c.signal_dbm} dBm`);
        }
        const text = lines.join('\n') || 'No cell info returned.';
        if (out) out.textContent = text;
        toast(`Found ${parsed.count ?? 0} cell(s)`);
      } else {
        const msg = parsed?.error === 'permission_required'
          ? `Permission requested: ${(parsed.missing || []).join(', ')}. Grant & tap Cell Info again.`
          : `Cell scan error: ${parsed?.error || raw}`;
        if (out) out.textContent = msg;
        toast(msg);
      }
    } catch (e) {
      if (out) out.textContent = `Cell scan error: ${String(e)}`;
      toast(String(e));
    }
  };
  document.getElementById('sensorStartBtn')?.addEventListener('click', async () => {
    try {
      await invoke('start_sensor_listener');
      const ro = document.getElementById('sensorReadout');
      if (ro) { ro.textContent = 'LIVE'; ro.classList.add('ok'); }
      toast('Accelerometer stream started');
    } catch (e) { toast(String(e)); }
  });
  document.getElementById('sensorStopBtn')?.addEventListener('click', async () => {
    try {
      await invoke('stop_sensor_listener');
      const ro = document.getElementById('sensorReadout');
      if (ro) { ro.textContent = 'STOPPED'; ro.classList.remove('ok'); }
      toast('Accelerometer stream stopped');
    } catch (e) { toast(String(e)); }
  });

  // Tools: RF & Crypto Algorithms
  document.getElementById('algoRunBtn')!.onclick = async () => {
    const name = (document.getElementById('algoSelect') as HTMLSelectElement).value;
    const hex = (document.getElementById('algoHex') as HTMLInputElement).value;
    const text = (document.getElementById('algoText') as HTMLInputElement).value;
    const key = (document.getElementById('algoKey') as HTMLInputElement).value;
    const out = document.getElementById('algoOutput')!;
    try {
      const res = await invoke<string>('run_algorithm', {
        name,
        params: JSON.stringify({ hex, text, key, shift: parseInt(key, 10) || 3 }),
      });
      out.textContent = `${name}:\n${res}`;
      toast(`Ran ${name}`);
    } catch (e) { out.textContent = `Error: ${String(e)}`; }
  };

  // Tools: Mini-Apps (Pomodoro, Password Gen, SD)
  let pomoSec = 25 * 60;
  let pomoBreak = false;
  let pomoTimer: number | null = null;
  const renderPomo = () => {
    const m = Math.floor(pomoSec / 60).toString().padStart(2, '0');
    const s = (pomoSec % 60).toString().padStart(2, '0');
    document.getElementById('pomoDisplay')!.textContent = `${m}:${s}`;
  };
  document.getElementById('pomoToggleBtn')!.onclick = (e) => {
    const btn = e.target as HTMLButtonElement;
    if (pomoTimer) {
      window.clearInterval(pomoTimer); pomoTimer = null; btn.textContent = '▶ Start';
    } else {
      btn.textContent = '⏸ Pause';
      setMascot('FOCUS', '( ⌐■_■ ) Pomodoro running — stay locked in!', true);
      pomoTimer = window.setInterval(() => {
        if (pomoSec > 0) { pomoSec--; renderPomo(); }
        else { window.clearInterval(pomoTimer!); pomoTimer = null; toast('Timer complete!'); }
      }, 1000);
    }
  };
  document.getElementById('pomoResetBtn')!.onclick = () => {
    if (pomoTimer) { window.clearInterval(pomoTimer); pomoTimer = null; }
    document.getElementById('pomoToggleBtn')!.textContent = '▶ Start';
    pomoSec = (pomoBreak ? 5 : 25) * 60;
    renderPomo();
  };
  document.getElementById('pomoModeBtn')!.onclick = (e) => {
    pomoBreak = !pomoBreak;
    pomoSec = (pomoBreak ? 5 : 25) * 60;
    (e.target as HTMLButtonElement).textContent = pomoBreak ? '25m Focus' : '5m Break';
    const ph = document.getElementById('pomoPhase')!;
    ph.textContent = pomoBreak ? 'BREAK' : 'FOCUS';
    ph.className = `badge ${pomoBreak ? 'warn' : 'pass'}`;
    renderPomo();
  };

  const genPass = () => {
    const len = Math.max(8, Math.min(64, parseInt((document.getElementById('passLen') as HTMLInputElement).value, 10) || 20));
    const alphabet = 'ABCDEFGHJKLMNPQRSTUVWXYZabcdefghijkmnopqrstuvwxyz23456789!@#$%&*_-';
    const buf = new Uint32Array(len);
    crypto.getRandomValues(buf);
    const pw = Array.from(buf, (n) => alphabet[n % alphabet.length]).join('');
    document.getElementById('passDisplay')!.textContent = pw;
  };
  document.getElementById('passGenBtn')!.onclick = genPass;
  document.getElementById('passCopyBtn')!.onclick = async () => {
    const pw = document.getElementById('passDisplay')!.textContent || '';
    try { await navigator.clipboard.writeText(pw); toast('Password copied'); } catch { toast('Generated'); }
  };
  genPass();

  document.getElementById('sdInfoBtn')!.onclick = () => { toast('Reading FFat stats...'); sendCmd('sd.info'); };
  document.getElementById('filesListBtn')!.onclick = () => { toast('Listing /...'); sendCmd('files.list', { path: '/' }); };
  document.getElementById('fileWriteBtn')!.onclick = () => sendCmd('files.write', {
    path: (document.getElementById('filePathInput') as HTMLInputElement).value,
    content: (document.getElementById('fileContentInput') as HTMLInputElement).value,
  });
  document.getElementById('fileReadBtn')!.onclick = () => sendCmd('files.read', {
    path: (document.getElementById('filePathInput') as HTMLInputElement).value,
  });
  document.getElementById('fileRenameBtn')!.onclick = () => sendCmd('files.rename', {
    from: (document.getElementById('filePathInput') as HTMLInputElement).value,
    to: (document.getElementById('fileRenameInput') as HTMLInputElement).value,
  });
  document.getElementById('fileDeleteBtn')!.onclick = () => sendCmd('files.delete', {
    path: (document.getElementById('filePathInput') as HTMLInputElement).value,
  });
  document.getElementById('sdFormatBtn')!.onclick = () => {
    if (window.confirm('Format ESP32 FFat storage partition?')) sendCmd('sd.format', { confirm: true });
  };
  document.getElementById('sdFlashBtn')!.onclick = () => {
    const p = (document.getElementById('filePathInput') as HTMLInputElement).value;
    if (window.confirm(`Flash firmware image ${p}?`)) sendCmd('sd.flash', { path: p, confirm: true });
  };

  // Diagnostics controls
  document.getElementById('diagRunBtn')!.onclick = async () => {
    toast('Running real-world hardware diag (~10s)...');
    setMascot('TESTING', '( ◉_◉ ) running real radio diagnostics...');
    await sendCmd('diag.run');
  };
  document.getElementById('diagStatusBtn')!.onclick = () => { toast('Checking radio health...'); sendCmd('device.status'); };
  document.getElementById('sysInfoBtn')!.onclick = () => { toast('Fetching ESP32 sys info...'); sendCmd('sys.info'); };
  document.getElementById('sysRestartBtn')!.onclick = () => { toast('Rebooting ESP32...'); sendCmd('sys.restart'); };

  // Config: PostgreSQL & MQTT
  document.getElementById('pg-save')!.onclick = async () => {
    const badge = document.getElementById('pgBadge')!;
    try {
      const msg = await invoke<string>('set_pg_settings', {
        host: (document.getElementById('pg-host') as HTMLInputElement).value,
        port: parseInt((document.getElementById('pg-port') as HTMLInputElement).value, 10) || 5432,
        database: (document.getElementById('pg-database') as HTMLInputElement).value,
        username: (document.getElementById('pg-username') as HTMLInputElement).value,
        password: (document.getElementById('pg-password') as HTMLInputElement).value,
      });
      badge.className = 'badge pass'; badge.textContent = 'OK';
      toast(msg);
    } catch (e) { badge.className = 'badge fail'; badge.textContent = 'ERR'; toast(String(e)); }
  };

  document.getElementById('mqtt-save')!.onclick = async () => {
    const badge = document.getElementById('mqttBadge')!;
    const ssid = (document.getElementById('mqtt-wifi-ssid') as HTMLInputElement).value;
    const wpwd = (document.getElementById('mqtt-wifi-password') as HTMLInputElement).value;
    const host = (document.getElementById('mqtt-host') as HTMLInputElement).value;
    const port = parseInt((document.getElementById('mqtt-port') as HTMLInputElement).value, 10) || 1883;
    const user = (document.getElementById('mqtt-username') as HTMLInputElement).value;
    const pass = (document.getElementById('mqtt-password') as HTMLInputElement).value;
    const cid = (document.getElementById('mqtt-client-id') as HTMLInputElement).value;
    try {
      const msg = await invoke<string>('set_mqtt_settings', { host, port, username: user, password: pass, clientId: cid });
      badge.className = 'badge pass'; badge.textContent = 'OK';
      toast(msg);
      if (ssid && selectedMac) {
        await sendCmd('wifi.mqtt.config', { ssid, wifi_password: wpwd, mqtt_host: host, mqtt_port: port, mqtt_username: user, mqtt_password: pass });
      }
    } catch (e) { badge.className = 'badge fail'; badge.textContent = 'ERR'; toast(String(e)); }
  };

  // Auto-discover & authenticate bonded SharkOS device on app launch
  initLteSdrUi();
  initTxPowerUi();
  initMediatekCheckUi();
  initCapturesQuickJump();
  initIdentityUi();
  initCustomFreqPresets();
  (window as any).__onSharkBleState = (ok: boolean) => {
    isConnected = !!ok;
    if (!ok) offlineDismissed = false;
    updateBlePill();
  };
  document.getElementById('connectGateBtn')?.addEventListener('click', () => {
    document.getElementById('connectGateModal')?.classList.remove('open');
    openBleModal();
  });
  document.getElementById('connectGateOfflineBtn')?.addEventListener('click', () => {
    offlineDismissed = true;
    document.getElementById('connectGateModal')?.classList.remove('open');
  });
  updateConnectGate();
  autoConnectBondedShark();
});

// ==================== LTE SDR (NoModem) UI ====================
const lteCellsMap = new Map<string, any>();
const lteSelectedBands = new Set<number>([30]);

function upsertLteCell(c: any) {
  const key = `${c.band}:${c.mhz}:${c.pci}`;
  lteCellsMap.set(key, c);
  renderLteCells();
}

function renderLteCells() {
  const list = document.getElementById('lteCellsList');
  if (!list) return;
  const cells = Array.from(lteCellsMap.values()).sort((a, b) => (b.signal_db ?? -999) - (a.signal_db ?? -999));
  if (cells.length === 0) {
    list.innerHTML = '<div class="diag-detail">No LTE cells buffered yet. Tap Scan Towers (B30 ★ verified on silicon).</div>';
    return;
  }
  list.innerHTML = '';
  cells.forEach((c) => {
    const row = document.createElement('div');
    row.className = 'diag-row';
    const plmn = Array.isArray(c.plmn) ? c.plmn.join(', ') : '';
    const extra = [plmn && `PLMN ${plmn}`, c.tac != null && `TAC ${c.tac}`, c.cell_id != null && `CID ${c.cell_id}`]
      .filter(Boolean).join(' · ');
    const lteKey = `B${c.band}:${c.pci}`;
    const lteId = resolveIdentity('lte', lteKey, { broadcastName: `B${c.band} · ${Number(c.mhz).toFixed(1)} MHz · PCI ${c.pci}` });
    row.innerHTML = `
      <div>
        <div class="diag-name">${lteId.name}</div>
        <div class="diag-detail">${c.duplex || 'FDD'} ${c.cp || 'normal'} · SNR ${Number(c.snr_db ?? 0).toFixed(1)} dB${extra ? ' · ' + extra : ''}</div>
      </div>
      <span class="badge pass">${Number(c.signal_db ?? 0).toFixed(1)} dB</span>
    `;
    row.onclick = () => openIdentitySheet('lte', lteKey, lteId.name, `${c.duplex || 'FDD'} ${c.cp || 'normal'} · SNR ${Number(c.snr_db ?? 0).toFixed(1)} dB${extra ? ' · ' + extra : ''}`);
    list.appendChild(row);
  });
}

function renderLteUplink(u: any) {
  const badge = document.getElementById('lteUplinkBadge');
  const meta = document.getElementById('lteUplinkMeta');
  if (u.error) {
    if (badge) { badge.className = 'badge fail'; badge.textContent = 'ERR'; }
    if (meta) meta.textContent = `Uplink sweep error: ${u.error}`;
    toast(`Uplink sweep failed: ${u.error}`);
    return;
  }
  if (u.started) {
    if (badge) { badge.className = 'badge warn'; badge.textContent = 'SWEEPING'; }
    toast(`Uplink sweep started (B${u.band})`);
    return;
  }
  const pts: [number, number][] = Array.isArray(u.pts) ? u.pts : [];
  if (badge) {
    badge.className = (u.delta_db ?? 0) >= 6 ? 'badge pass' : 'badge nc';
    badge.textContent = `PK ${Number(u.peak_db ?? -99).toFixed(1)} dB`;
  }
  if (meta) {
    meta.textContent = `B${u.band} UL (${u.lo}–${u.hi} MHz) · Peak ${u.peak_mhz} MHz @ ${u.peak_db} dBFS · Floor ${u.floor_db} dBFS · Δ +${u.delta_db} dB`;
  }
  const canvas = document.getElementById('lteUplinkChart') as HTMLCanvasElement | null;
  if (!canvas || pts.length === 0) return;
  const rect = canvas.parentElement?.getBoundingClientRect();
  canvas.width = Math.max(240, Math.floor((rect?.width || 300) - 8));
  canvas.height = Math.max(120, Math.floor((rect?.height || 140) - 8));
  const ctx = canvas.getContext('2d');
  if (!ctx) return;
  const w = canvas.width, h = canvas.height;
  ctx.clearRect(0, 0, w, h);
  const minDb = Math.min(-65, ...pts.map((p) => p[1] - 4));
  const maxDb = Math.max(-10, ...pts.map((p) => p[1] + 4));
  const barW = Math.max(2, (w - 16) / pts.length - 2);
  pts.forEach(([mhz, db], idx) => {
    const norm = Math.max(0, Math.min(1, (db - minDb) / (maxDb - minDb)));
    const bh = norm * (h - 24);
    const x = 8 + idx * ((w - 16) / pts.length);
    const y = h - 18 - bh;
    ctx.fillStyle = mhz === u.peak_mhz ? '#3dff8f' : '#4fd8ff';
    ctx.fillRect(x, y, barW, bh);
  });
  ctx.fillStyle = '#9ca3af';
  ctx.font = '10px monospace';
  ctx.fillText(`${pts[0][0]} MHz`, 8, h - 4);
  ctx.fillText(`${pts[pts.length - 1][0]} MHz`, w - 58, h - 4);
}

function initLteSdrUi() {
  const bandStrip = document.getElementById('lteBandStrip');
  bandStrip?.querySelectorAll<HTMLButtonElement>('[data-lte-band]').forEach((btn) => {
    btn.onclick = () => {
      const b = parseInt(btn.dataset.lteBand || '30', 10);
      const scope = (document.getElementById('lteScopeSelect') as HTMLSelectElement)?.value || 'single';
      if (scope === 'single') {
        lteSelectedBands.clear();
        lteSelectedBands.add(b);
      } else {
        if (lteSelectedBands.has(b) && lteSelectedBands.size > 1) lteSelectedBands.delete(b);
        else lteSelectedBands.add(b);
      }
      bandStrip.querySelectorAll<HTMLButtonElement>('[data-lte-band]').forEach((other) => {
        const ob = parseInt(other.dataset.lteBand || '0', 10);
        other.className = lteSelectedBands.has(ob) ? 'btn sm primary' : 'btn sm ghost';
      });
    };
  });

  const startBtn = document.getElementById('lteStartBtn');
  if (startBtn) startBtn.onclick = () => {
    const scope = (document.getElementById('lteScopeSelect') as HTMLSelectElement)?.value || 'single';
    const windowS = Math.max(5, Math.min(120, parseInt((document.getElementById('lteWindowInput') as HTMLInputElement)?.value || '30', 10) || 30));
    const cycle = !!(document.getElementById('lteCycleCheck') as HTMLInputElement)?.checked;
    const bands = Array.from(lteSelectedBands);
    startRadioDarkCountdown(windowS);
    sendCmd('cell.scan.start', { scope, bands, window_s: windowS, cycle, gap_s: 0 });
  };
  const stopBtn = document.getElementById('lteStopBtn');
  if (stopBtn) stopBtn.onclick = () => sendCmd('cell.scan.stop');
  const statusBtn = document.getElementById('lteStatusBtn');
  if (statusBtn) statusBtn.onclick = () => sendCmd('cell.scan.status');
  const ulBtn = document.getElementById('lteUplinkBtn');
  if (ulBtn) ulBtn.onclick = () => {
    const band = parseInt((document.getElementById('lteUplinkBand') as HTMLSelectElement)?.value || '30', 10) || 30;
    const badge = document.getElementById('lteUplinkBadge');
    if (badge) { badge.textContent = 'SWEEPING'; badge.className = 'badge warn'; }
    sendCmd('cell.uplink.scan', { band });
  };
  const stBtn = document.getElementById('lteSelftestBtn');
  if (stBtn) stBtn.onclick = () => sendCmd('cell.selftest');
  const xtBtn = document.getElementById('lteXtalBtn');
  if (xtBtn) xtBtn.onclick = () => sendCmd('cell.xtal.get');
  const lkStart = document.getElementById('lteLockStartBtn');
  if (lkStart) lkStart.onclick = () => {
    const mhz = parseFloat((document.getElementById('lteLockMhz') as HTMLInputElement)?.value || '2354.9') || 2354.9;
    sendCmd('cell.lock.start', { mhz, window_s: 20 });
  };
  const lkStop = document.getElementById('lteLockStopBtn');
  if (lkStop) lkStop.onclick = () => sendCmd('cell.lock.stop');
  const spStart = document.getElementById('sdrSpecStartBtn');
  if (spStart) spStart.onclick = () => {
    const f_start = parseInt((document.getElementById('sdrSpecStart') as HTMLInputElement)?.value || '2400', 10) || 2400;
    const f_stop = parseInt((document.getElementById('sdrSpecStop') as HTMLInputElement)?.value || '2484', 10) || 2484;
    const step = parseInt((document.getElementById('sdrSpecStep') as HTMLInputElement)?.value || '4', 10) || 4;
    const badge = document.getElementById('sdrSpecBadge');
    if (badge) { badge.textContent = 'SWEEPING'; badge.className = 'badge warn'; }
    startRadioDarkCountdown(18);
    sendCmd('spectrum.start', { f_start, f_stop, step });
  };
  const spStop = document.getElementById('sdrSpecStopBtn');
  if (spStop) spStop.onclick = () => sendCmd('spectrum.stop');
}

// ==================== Radio-Dark Expected-Drop Banner ====================
let radioDarkTimer: number | null = null;
let radioDarkEndMs = 0;

function setLteActionButtonsDisabled(disabled: boolean) {
  ['lteStartBtn', 'lteUplinkBtn', 'lteSelftestBtn', 'lteLockStartBtn'].forEach((id) => {
    const b = document.getElementById(id) as HTMLButtonElement | null;
    if (b) b.disabled = disabled;
  });
}

function clearRadioDarkCountdown() {
  if (radioDarkTimer !== null) {
    window.clearInterval(radioDarkTimer);
    radioDarkTimer = null;
  }
  radioDarkEndMs = 0;
  setLteActionButtonsDisabled(false);
}

function startRadioDarkCountdown(windowS: number) {
  clearRadioDarkCountdown();
  radioDarkEndMs = Date.now() + Math.max(5, windowS) * 1000;
  setLteActionButtonsDisabled(true);
  const tick = () => {
    const remS = Math.round((radioDarkEndMs - Date.now()) / 1000);
    const badge = document.getElementById('ltePhaseBadge');
    const el = document.getElementById('lteSummaryText');
    if (remS >= 0) {
      if (badge) { badge.textContent = `SCANNING ${remS}s`; badge.className = 'badge warn'; }
      if (el) el.textContent = `Radio-dark window active (${remS}s left) — BLE drop is expected; prior results stay visible.`;
    } else if (remS >= -20) {
      if (badge) { badge.textContent = 'RECONNECTING'; badge.className = 'badge warn'; }
      if (el) el.textContent = `Waiting for SharkOS BLE restore (${20 + remS}s margin left)...`;
    } else {
      clearRadioDarkCountdown();
      if (badge) { badge.textContent = 'TIMEOUT'; badge.className = 'badge fail'; }
      if (el) el.textContent = 'SharkOS did not come back — check board power and tap Reconnect.';
      toast('⚠ SharkOS BLE restore timed out');
    }
  };
  tick();
  radioDarkTimer = window.setInterval(tick, 1000);
}

// ==================== Device Identity Sheet & Filter Chips ====================
let bleIdFilter: 'all' | 'named' | 'vendor' | 'random' = 'all';
let idModalAddr = '';

function openIdentitySheet(kind: IdentityKind, address: string, broadcastName: string, evidence: string) {
  idModalAddr = address;
  const info = resolveIdentity(kind, address, { broadcastName });
  const title = document.getElementById('idModalTitle');
  const meta = document.getElementById('idModalMeta');
  const inp = document.getElementById('idAliasInput') as HTMLInputElement | null;
  if (title) title.textContent = `${info.name} [${info.source}]`;
  if (meta) {
    meta.textContent =
      `Kind: ${kind.toUpperCase()}\n` +
      `Address: ${address || '(none)'}${info.randomized ? ' (Randomized/Private)' : ' (Public)'}\n` +
      `Vendor: ${info.vendor}\n` +
      `Source: ${info.source}\n` +
      `Evidence: ${evidence}`;
  }
  if (inp) inp.value = info.source === 'ALIAS' ? info.name : '';
  document.getElementById('identityModal')?.classList.add('open');
}

function initIdentityUi() {
  const modal = document.getElementById('identityModal');
  const close = () => modal?.classList.remove('open');
  const closeBtn = document.getElementById('idModalClose');
  if (closeBtn) closeBtn.onclick = close;
  const saveBtn = document.getElementById('idAliasSaveBtn');
  if (saveBtn) saveBtn.onclick = () => {
    const val = ((document.getElementById('idAliasInput') as HTMLInputElement | null)?.value || '').trim();
    setIdentityAlias(idModalAddr, val);
    renderBleDeviceList();
    toast(val ? `Saved alias: ${val}` : 'Alias cleared');
    close();
  };
  const clearBtn = document.getElementById('idAliasClearBtn');
  if (clearBtn) clearBtn.onclick = () => {
    setIdentityAlias(idModalAddr, '');
    renderBleDeviceList();
    toast('Alias cleared');
    close();
  };
  const exportBtn = document.getElementById('idAliasExportBtn');
  if (exportBtn) exportBtn.onclick = () => {
    const json = JSON.stringify(loadIdentityAliases(), null, 2);
    navigator.clipboard?.writeText(json).catch(() => {});
    const meta = document.getElementById('idModalMeta');
    if (meta) meta.textContent = `Aliases JSON (copied if permitted):\n${json}`;
    toast('Aliases JSON ready');
  };
  document.querySelectorAll<HTMLButtonElement>('#bleIdChips [data-id-filter]').forEach((btn) => {
    btn.onclick = () => {
      bleIdFilter = (btn.dataset.idFilter as typeof bleIdFilter) || 'all';
      document.querySelectorAll<HTMLButtonElement>('#bleIdChips [data-id-filter]').forEach((b) => {
        b.className = b === btn ? 'btn sm primary' : 'btn sm ghost';
      });
      renderBleDeviceList();
    };
  });
}

// ==================== Custom Scan Frequency Presets ====================
function initCustomFreqPresets() {
  const customBtn = document.getElementById('subghzCustomPresetBtn');
  const customRow = document.getElementById('subghzCustomRow');
  const customLo = document.getElementById('subghzCustomLo') as HTMLInputElement | null;
  const customHi = document.getElementById('subghzCustomHi') as HTMLInputElement | null;
  const botEl = document.getElementById('subghzBotFreq') as HTMLInputElement | null;
  const topEl = document.getElementById('subghzTopFreq') as HTMLInputElement | null;
  const applyCustom = () => {
    const lo = parseFloat(customLo?.value || '420');
    const hi = parseFloat(customHi?.value || '445');
    if (Number.isNaN(lo) || Number.isNaN(hi) || hi <= lo) {
      toast('Enter valid Low < High MHz');
      return;
    }
    if (botEl) botEl.value = lo.toFixed(1);
    if (topEl) topEl.value = hi.toFixed(1);
    toast(`Sub-GHz range: ${lo.toFixed(1)}–${hi.toFixed(1)} MHz`);
  };
  if (customBtn && customRow) {
    customBtn.onclick = () => {
      const showing = customRow.style.display !== 'none';
      customRow.style.display = showing ? 'none' : 'flex';
      if (!showing && customLo && customHi && botEl && topEl) {
        customLo.value = botEl.value;
        customHi.value = topEl.value;
        customLo.focus();
      }
      document.querySelectorAll('[data-freq-preset]').forEach((b) => b.classList.remove('active'));
      customBtn.classList.toggle('active', !showing);
    };
  }
  document.getElementById('subghzCustomApplyBtn')?.addEventListener('click', applyCustom);

  document.querySelectorAll<HTMLButtonElement>('[data-sniff-preset]').forEach((btn) => {
    btn.onclick = () => {
      const val = btn.dataset.sniffPreset || '';
      const loEl = document.getElementById('sniffLow') as HTMLInputElement | null;
      const hiEl = document.getElementById('sniffHigh') as HTMLInputElement | null;
      document.querySelectorAll('[data-sniff-preset]').forEach((b) => b.classList.remove('active'));
      btn.classList.add('active');
      if (val === 'custom') { loEl?.focus(); return; }
      const [lo, hi] = val.split(',');
      if (loEl && lo) loEl.value = lo;
      if (hiEl && hi) hiEl.value = hi;
      toast(`Sniffer range: ${lo}–${hi} MHz`);
    };
  });

  document.querySelectorAll<HTMLButtonElement>('[data-spec-preset]').forEach((btn) => {
    btn.onclick = () => {
      const val = btn.dataset.specPreset || '';
      const sEl = document.getElementById('sdrSpecStart') as HTMLInputElement | null;
      const eEl = document.getElementById('sdrSpecStop') as HTMLInputElement | null;
      const stEl = document.getElementById('sdrSpecStep') as HTMLInputElement | null;
      document.querySelectorAll('[data-spec-preset]').forEach((b) => b.classList.remove('active'));
      btn.classList.add('active');
      if (val === 'custom') { sEl?.focus(); return; }
      const [lo, hi, st] = val.split(',');
      if (sEl && lo) sEl.value = lo;
      if (eEl && hi) eEl.value = hi;
      if (stEl && st) stEl.value = st;
      toast(`Spectrum range: ${lo}–${hi} MHz (step ${st})`);
    };
  });
}

// ==================== TX Power Control UI ====================
const TXP_RADIOS = ['cc1101_1', 'cc1101_2', 'lora', 'wifi', 'ble', 'nrf24'] as const;

function txpLabel(radio: string, val: number): string {
  return radio === 'nrf24' ? `Lvl ${val}` : `${val} dBm`;
}

function applyTxPowerUi(txp: Record<string, number>) {
  TXP_RADIOS.forEach((r) => {
    if (typeof txp[r] !== 'number') return;
    const inp = document.getElementById(`txp-${r}`) as HTMLInputElement | null;
    const lbl = document.getElementById(`txp-val-${r}`);
    if (inp) inp.value = String(txp[r]);
    if (lbl) lbl.textContent = txpLabel(r, txp[r]);
  });
}

function initTxPowerUi() {
  const refresh = document.getElementById('txpRefreshBtn');
  if (refresh) refresh.onclick = () => sendCmd('tx.power.get');
  TXP_RADIOS.forEach((r) => {
    const inp = document.getElementById(`txp-${r}`) as HTMLInputElement | null;
    const lbl = document.getElementById(`txp-val-${r}`);
    if (!inp) return;
    inp.oninput = () => {
      if (lbl) lbl.textContent = txpLabel(r, parseInt(inp.value, 10) || 0);
    };
    inp.onchange = () => {
      const value = parseInt(inp.value, 10);
      sendCmd('tx.power.set', { radio: r, value });
      toast(`TX Power ${r} → ${txpLabel(r, value)}`);
    };
  });
}

// ==================== Captures Quick-Jump (DS 2.0) ====================
function initCapturesQuickJump() {
  const bind = (id: string, sub: string) => {
    const btn = document.getElementById(id);
    if (btn) btn.onclick = () => openTab('tools', sub);
  };
  bind('capJumpJammerBtn', 'jammer');
  bind('capJumpWifiApBtn', 'wifi');
  bind('capJumpIrBtn', 'ir');
  bind('capJumpNfcBtn', 'nfc');
}

// ==================== MediaTek Passive Exposure Check ====================
interface MtkLiveAp { ssid: string; bssid: string; ch?: number; rssi?: number; }
interface MtkCheckResult {
  ts: string;
  ssid: string;
  bssid: string;
  fw: string;
  vendor: string;
  cve2024_20017: 'exposed' | 'not exposed' | 'unknown';
  pw_bypass: 'exposed' | 'not exposed' | 'unknown';
  evidence: string;
}

const MTK_OUIS: Array<{ pfx: string; vendor: string; note: string }> = [
  { pfx: '00:0C:E7', vendor: 'MediaTek', note: 'MediaTek Inc. OUI' },
  { pfx: '00:17:C4', vendor: 'MediaTek/Ralink', note: 'Ralink/MediaTek OUI' },
  { pfx: '7C:8B:CA', vendor: 'TP-Link', note: 'TP-Link OUI (verify SoC)' },
  { pfx: '50:D4:F7', vendor: 'TP-Link', note: 'TP-Link OUI (verify SoC)' },
  { pfx: 'B0:BE:76', vendor: 'TP-Link', note: 'TP-Link OUI (verify SoC)' },
  { pfx: '04:D4:C4', vendor: 'ASUS', note: 'ASUS OUI (verify SoC)' },
  { pfx: '2C:FD:A1', vendor: 'ASUS', note: 'ASUS OUI (verify SoC)' },
  { pfx: '64:09:80', vendor: 'Xiaomi', note: 'Xiaomi OUI (verify SoC)' },
  { pfx: '94:83:C4', vendor: 'GL.iNet', note: 'GL.iNet OUI (verify SoC)' },
  { pfx: 'D4:6E:0E', vendor: 'TP-Link/Cudy', note: 'Shared vendor OUI (verify SoC)' },
];

let mtkLiveAps: MtkLiveAp[] = [];

function updateMediatekApPicker(nets: any[]) {
  mtkLiveAps = nets.map((n: any) => ({
    ssid: String(n.ssid || '(hidden)'),
    bssid: String(n.bssid || ''),
    ch: n.ch,
    rssi: n.rssi,
  }));
  const sel = document.getElementById('mtkApSelect') as HTMLSelectElement | null;
  if (!sel) return;
  sel.innerHTML = '';
  if (mtkLiveAps.length === 0) {
    sel.innerHTML = '<option value="">— No live APs found —</option>';
    return;
  }
  mtkLiveAps.forEach((ap, i) => {
    const opt = document.createElement('option');
    opt.value = String(i);
    opt.textContent = `${ap.ssid} · ${ap.bssid} (${ap.rssi ?? '?'} dBm)`;
    sel.appendChild(opt);
  });
}

function loadMtkHistory(): MtkCheckResult[] {
  try {
    const raw = localStorage.getItem('sharkos_mtk_results');
    const arr = raw ? JSON.parse(raw) : [];
    return Array.isArray(arr) ? arr : [];
  } catch { return []; }
}

function renderMtkHistory() {
  const list = document.getElementById('mtkHistoryList');
  if (!list) return;
  const items = loadMtkHistory().slice(0, 8);
  if (items.length === 0) { list.innerHTML = ''; return; }
  list.innerHTML = '';
  items.forEach((r) => {
    const row = document.createElement('div');
    row.className = 'list-row';
    row.innerHTML = `<div class="list-main"><div class="list-title"></div><div class="list-sub"></div></div><span class="badge nc"></span>`;
    row.querySelector('.list-title')!.textContent = `${r.ssid} (${r.bssid})`;
    row.querySelector('.list-sub')!.textContent = `${r.ts} · ${r.vendor}${r.fw ? ` · fw ${r.fw}` : ''} · CVE-2024-20017: ${r.cve2024_20017} · Bypass: ${r.pw_bypass}`;
    row.querySelector('.badge')!.textContent = r.cve2024_20017 === 'unknown' ? 'CHK' : r.cve2024_20017.toUpperCase();
    list.appendChild(row);
  });
}

function initMediatekCheckUi() {
  renderMtkHistory();
  const openBtn = document.getElementById('vulnMtkOpenBtn');
  const panel = document.getElementById('mtkVulnPanel');
  if (openBtn && panel) {
    openBtn.onclick = () => {
      const showing = panel.style.display !== 'none';
      panel.style.display = showing ? 'none' : 'block';
      openBtn.textContent = showing ? 'Open' : 'Hide';
      if (!showing) panel.scrollIntoView({ behavior: 'smooth', block: 'nearest' });
    };
  }
  const refresh = document.getElementById('mtkRefreshBtn');
  if (refresh) {
    refresh.onclick = () => {
      sendCmd('wifi.sniffer.start');
      toast('Refreshing live Wi-Fi AP list...');
    };
  }
  const btn = document.getElementById('mtkCheckBtn');
  if (!btn) return;
  btn.onclick = () => {
    const auth = document.getElementById('mtkAuthCheck') as HTMLInputElement | null;
    const out = document.getElementById('mtkResultBox');
    const badge = document.getElementById('mtkStatusBadge');
    if (!auth?.checked) {
      if (out) out.textContent = 'Blocked: confirm you own or have written permission to test this network first.';
      if (badge) { badge.className = 'badge warn'; badge.textContent = 'AUTH'; }
      return;
    }
    const sel = document.getElementById('mtkApSelect') as HTMLSelectElement | null;
    const idx = parseInt(sel?.value ?? '-1', 10);
    const ap = mtkLiveAps[idx];
    if (!ap) {
      if (out) out.textContent = 'Pick a live AP first (tap ↻ Scan).';
      return;
    }
    const fw = ((document.getElementById('mtkFwInput') as HTMLInputElement | null)?.value || '').trim();
    const bssidUp = ap.bssid.toUpperCase();
    const ssidLo = ap.ssid.toLowerCase();
    const hit = MTK_OUIS.find((m) => bssidUp.startsWith(m.pfx));
    const ssidVendor = /tp-link|archer|deco/.test(ssidLo) ? 'TP-Link'
      : /asus|rt-ax|rt-be/.test(ssidLo) ? 'ASUS'
      : /xiaomi|redmi|miwifi/.test(ssidLo) ? 'Xiaomi'
      : /gl-|glinet/.test(ssidLo) ? 'GL.iNet'
      : /cudy/.test(ssidLo) ? 'Cudy' : '';
    const vendor = hit ? hit.vendor : (ssidVendor || 'Unknown');
    const evidence = [
      hit ? `OUI ${hit.pfx} (${hit.note})` : `OUI ${bssidUp.slice(0, 8)} (not in MTK/target table)`,
      ssidVendor ? `SSID pattern (${ssidVendor})` : 'no target SSID pattern',
      fw ? `manual FW=${fw}` : 'no FW version supplied',
    ].join('; ');

    const isMtkDirect = hit?.vendor.includes('MediaTek') ?? false;
    const cveStatus: MtkCheckResult['cve2024_20017'] = isMtkDirect ? 'unknown' : (vendor === 'Unknown' ? 'unknown' : 'unknown');
    const bypassStatus: MtkCheckResult['pw_bypass'] = (hit || ssidVendor) ? 'unknown' : 'unknown';

    const rec: MtkCheckResult = {
      ts: new Date().toISOString().slice(0, 19).replace('T', ' '),
      ssid: ap.ssid,
      bssid: ap.bssid,
      fw,
      vendor,
      cve2024_20017: cveStatus,
      pw_bypass: bypassStatus,
      evidence,
    };
    const hist = [rec, ...loadMtkHistory()].slice(0, 20);
    localStorage.setItem('sharkos_mtk_results', JSON.stringify(hist));
    renderMtkHistory();
    if (badge) { badge.className = isMtkDirect || ssidVendor ? 'badge warn' : 'badge nc'; badge.textContent = vendor.toUpperCase(); }
    if (out) {
      out.textContent =
        `AP: ${ap.ssid} (${ap.bssid})\n` +
        `Vendor/Chipset: ${vendor}\n` +
        `Evidence: ${evidence}\n` +
        `1) CVE-2024-20017 (wappd OOB write): ${cveStatus} — compare FW against vendor MT7622/MT7915 advisory.\n` +
        `2) MediaTek password-bypass report (SEPARATE, unconfirmed CVE): ${bypassStatus} — passive check only; no exploit frames sent.`;
    }
  };
}
