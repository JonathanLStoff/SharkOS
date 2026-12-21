class SharkOSControllerCard extends HTMLElement {
  setConfig(config) {
    this._config = config || {};
  }

  set hass(hass) {
    this._hass = hass;
    if (!this.shadowRoot) {
      this.attachShadow({ mode: 'open' });
      this._render();
    }
    this._updateState();
  }

  _call(service, data = {}) {
    if (!this._hass) return;
    this._hass.callService('sharkos', service, data);
    const log = this.shadowRoot.getElementById('log');
    if (log) log.textContent = `> sharkos.${service} ${JSON.stringify(data)}`;
  }

  _updateState() {
    if (!this._hass || !this.shadowRoot) return;
    const st = this._hass.states['sensor.sharkos_rf_multi_tool_status'] || this._hass.states['sensor.sharkos_status'];
    const sig = this._hass.states['sensor.sharkos_rf_multi_tool_last_signal'] || this._hass.states['sensor.sharkos_last_signal'];
    const statusEl = this.shadowRoot.getElementById('statusPill');
    const lastEl = this.shadowRoot.getElementById('lastSig');
    if (statusEl && st) statusEl.textContent = st.state.toUpperCase();
    if (lastEl && sig) lastEl.textContent = `Last: ${sig.state}`;
  }

  _render() {
    this.shadowRoot.innerHTML = `
      <style>
        :host { display: block; font-family: 'JetBrains Mono', monospace; }
        .card {
          background: #060d09; color: #eaf5ee; border: 1px solid rgba(0,255,102,0.32);
          border-radius: 16px; padding: 16px; display: flex; flex-direction: column; gap: 12px;
        }
        .hdr { display: flex; align-items: center; justify-content: space-between; }
        .title { font-size: 14px; font-weight: 800; color: #00ff66; letter-spacing: 0.08em; }
        .pill { font-size: 11px; padding: 3px 10px; border-radius: 999px; background: rgba(0,255,102,0.14); color: #00ff66; }
        .grid { display: grid; grid-template-columns: repeat(2, 1fr); gap: 8px; }
        .row { display: flex; gap: 8px; flex-wrap: wrap; }
        input, select {
          flex: 1; min-width: 90px; background: #0b1610; color: #eaf5ee;
          border: 1px solid rgba(0,255,102,0.22); border-radius: 8px; padding: 8px; font-family: inherit; font-size: 12px;
        }
        button {
          background: #102419; color: #eaf5ee; border: 1px solid rgba(0,255,102,0.28);
          border-radius: 10px; padding: 10px 12px; font-family: inherit; font-size: 12px; font-weight: 700; cursor: pointer;
        }
        button.primary { background: #00ff66; color: #04130a; border-color: #00ff66; }
        button.amber { background: rgba(255,159,28,0.16); color: #ff9f1c; border-color: rgba(255,159,28,0.5); }
        .log { background: #030705; border: 1px solid rgba(0,255,102,0.16); border-radius: 8px; padding: 8px; font-size: 11px; color: #34d399; }
      </style>
      <div class="card">
        <div class="hdr">
          <span class="title">▸ SHARKOS WEB CONTROLLER ( ^‿^ )</span>
          <span id="statusPill" class="pill">ONLINE</span>
        </div>
        <div id="lastSig" style="font-size:11px;color:#8ea997">Last: ready</div>
        <div class="grid">
          <button class="primary" id="bDiag">✓ Run Boot Diag</button>
          <button id="bBle">ᛒ BLE Scan</button>
          <button id="bWifi">⌘ Wi-Fi Scan</button>
          <button id="bNfc">◈ NFC Poll</button>
          <button class="amber" id="bSniff">● Record Sub-GHz</button>
          <button id="bIr">⏻ IR TV Power</button>
        </div>
        <div class="row">
          <input id="fFreq" type="number" step="0.01" value="433.92" placeholder="MHz" />
          <input id="fHex" type="text" value="534841524B3031" placeholder="Hex payload" />
          <button class="primary" id="bReplay">Repeat TX</button>
        </div>
        <div class="row">
          <input id="bName" type="text" value="SharkBeacon" placeholder="BLE Spoof Name" />
          <button class="amber" id="bSpoofOn">Spoof BLE</button>
          <button id="bSpoofOff">Stop</button>
        </div>
        <div id="log" class="log">&gt; Ready. Tap any SharkOS control above.</div>
      </div>
    `;
    const $ = (id) => this.shadowRoot.getElementById(id);
    $('bDiag').onclick = () => this._call('send_command', { command: 'diag.run' });
    $('bBle').onclick = () => this._call('send_command', { command: 'ble.scan.start' });
    $('bWifi').onclick = () => this._call('send_command', { command: 'wifi.sniffer.start' });
    $('bNfc').onclick = () => this._call('send_command', { command: 'nfc.poll.start' });
    $('bSniff').onclick = () => this._call('send_command', { command: 'subghz.record.start', params: { bottom_frequency_mhz: 430, top_frequency_mhz: 436, modulation: 'AUTO' } });
    $('bIr').onclick = () => this._call('ir_send', { preset: 'tv_power' });
    $('bReplay').onclick = () => this._call('subghz_replay', {
      frequency_mhz: parseFloat($('fFreq').value) || 433.92,
      modulation: '2-FSK',
      data: $('fHex').value.trim(),
      repeats: 3,
    });
    $('bSpoofOn').onclick = () => this._call('ble_emulate', { active: true, name: $('bName').value.trim() || 'SharkBeacon', spoof_mac: true });
    $('bSpoofOff').onclick = () => this._call('ble_emulate', { active: false });
  }

  getCardSize() { return 5; }
}

if (!customElements.get('sharkos-controller-card')) {
  customElements.define('sharkos-controller-card', SharkOSControllerCard);
}
window.customCards = window.customCards || [];
window.customCards.push({
  type: 'sharkos-controller-card',
  name: 'SharkOS Controller',
  description: 'Flipper-minimal SharkOS RF multi-tool controller (record, spoof, repeat).',
});
