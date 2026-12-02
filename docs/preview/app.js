(() => {
  'use strict';

  const $ = (id) => document.getElementById(id);
  const setText = (id, value) => {
    const el = $(id);
    if (el) el.textContent = value;
  };
  const setArc = (id, value, max) => {
    const el = $(id);
    if (!el) return;
    const c = 2 * Math.PI * 50;
    const ratio = Math.max(0, Math.min(1, Number(value) / max));
    el.style.strokeDashoffset = String(c * (1 - ratio));
  };

  const live = {
    rpm: 1726,
    speed: 48,
    coolant: 87,
    tps: 12,
    map: 35,
    iat: 32,
    battery: 12.4,
    fuel: 50,
    load: 18,
    timing: 12,
    stft: -2.3,
    ltft: 1.6,
    maf: 4.2,
    runtime: 312,
    distanceMil: 0,
  };

  let mil = true;
  let stored = [{ code: 'P0133', desc: 'Oxygen sensor slow response (bank 1, sensor 1)' }];
  let pending = [];
  let permanent = [];
  const history = [];

  const pidNames = {
    0x01: 'MIL/readiness', 0x04: 'Load', 0x05: 'Coolant',
    0x06: 'STFT', 0x07: 'LTFT', 0x0B: 'MAP', 0x0C: 'RPM',
    0x0D: 'Speed', 0x0E: 'Timing', 0x0F: 'IAT', 0x10: 'MAF',
    0x11: 'TPS', 0x1F: 'Runtime', 0x21: 'Distance MIL',
    0x2F: 'Fuel level', 0x33: 'Baro', 0x42: 'Voltage',
    0x46: 'Ambient', 0x49: 'Accel D', 0x4A: 'Accel E', 0x5C: 'Oil temp',
  };
  const pids = [0x01, 0x04, 0x05, 0x06, 0x07, 0x0B, 0x0C, 0x0D, 0x0E,
                0x0F, 0x10, 0x11, 0x1F, 0x21, 0x2F, 0x33, 0x42, 0x46,
                0x49, 0x4A, 0x5C];

  function renderPids() {
    setText('pidCount', String(pids.length));
    const list = $('pidList');
    if (!list) return;
    list.innerHTML = '';
    for (const id of pids) {
      const chip = document.createElement('span');
      chip.className = 'pid-chip';
      chip.textContent = `0x${id.toString(16).toUpperCase().padStart(2, '0')} `;
      const name = document.createElement('span');
      name.textContent = pidNames[id] || 'PID';
      chip.appendChild(name);
      list.appendChild(chip);
    }
  }

  function renderDtcList(id, items) {
    const list = $(id);
    if (!list) return;
    list.innerHTML = '';
    if (!items.length) {
      const empty = document.createElement('li');
      empty.className = 'empty';
      empty.textContent = 'No codes';
      list.appendChild(empty);
      return;
    }
    for (const dtc of items) {
      const li = document.createElement('li');
      const code = document.createElement('div');
      code.className = 'code';
      code.textContent = dtc.code;
      const desc = document.createElement('div');
      desc.className = 'desc';
      desc.textContent = dtc.desc;
      li.appendChild(code);
      li.appendChild(desc);
      list.appendChild(li);
    }
  }

  function appendLog(text, cls = '') {
    const consoleEl = $('console');
    if (!consoleEl) return;
    const line = document.createElement('div');
    line.className = `line ${cls}`.trim();
    line.textContent = text;
    consoleEl.appendChild(line);
    consoleEl.scrollTop = consoleEl.scrollHeight;
  }

  function updateView() {
    setText('rpm', Math.round(live.rpm));
    setText('speed', Math.round(live.speed));
    setArc('rpmArc', live.rpm, 8000);
    setArc('speedArc', live.speed, 180);

    setText('coolant', Math.round(live.coolant));
    setText('tps', Math.round(live.tps));
    setText('map', Math.round(live.map));
    setText('iat', Math.round(live.iat));
    setText('battery', live.battery.toFixed(1));
    setText('fuel', Math.round(live.fuel));

    setText('load', `${Math.round(live.load)} %`);
    setText('timing', `${live.timing.toFixed(1)} \u00B0`);
    setText('stft', `${live.stft.toFixed(1)} %`);
    setText('ltft', `${live.ltft.toFixed(1)} %`);
    setText('maf', `${live.maf.toFixed(2)} g/s`);
    setText('map2', `${Math.round(live.map)} kPa`);
    setText('iat2', `${Math.round(live.iat)} \u00B0C`);
    setText('coolant2', `${Math.round(live.coolant)} \u00B0C`);
    setText('tps2', `${Math.round(live.tps)} %`);
    setText('battery2', `${live.battery.toFixed(1)} V`);
    setText('runtime', `${live.runtime} s`);
    setText('distanceMil', `${live.distanceMil} km`);

    setText('mil', mil ? 'ON' : 'off');
    setText('dtcCount', String(stored.length + pending.length));
    setText('latency', '42 ms');
    setText('protocol', 'ISO 9141-2');
    setText('uptime', '5m 12s');
    setText('lastError', '');

    setText('ready0', '0x07');
    setText('ready1', '0x65');
    setText('ready2', '0x00');

    setText('storedCount', String(stored.length));
    setText('pendingCount', String(pending.length));
    setText('permanentCount', String(permanent.length));
    renderDtcList('storedList', stored);
    renderDtcList('pendingList', pending);
    renderDtcList('permanentList', permanent);

    setText('diagState', 'ready');
    setText('diagAttempts', '1');
    setText('diagKeywords', '08 08');
    setText('diagSource', '0x10');
    setText('diagAp', 'FitKLine-1A2B');
    setText('diagFw', '0.1.0');
    setText('apSsid', 'FitKLine-1A2B');
    setText('clientCount', '1');
    setText('fwVersion', '0.1.0');
    setText('footerStatus', 'ECU connected');
  }

  function drawChart() {
    const canvas = $('chart');
    if (!canvas) return;
    const ctx = canvas.getContext('2d');
    const width = canvas.width;
    const height = canvas.height;
    const pad = { left: 42, right: 18, top: 18, bottom: 26 };
    const plotW = width - pad.left - pad.right;
    const plotH = height - pad.top - pad.bottom;

    ctx.clearRect(0, 0, width, height);
    ctx.fillStyle = getComputedStyle(document.body).getPropertyValue('--bg-soft').trim() || '#111923';
    ctx.fillRect(0, 0, width, height);

    ctx.strokeStyle = 'rgba(140, 160, 180, .18)';
    ctx.fillStyle = 'rgba(140, 160, 180, .75)';
    ctx.font = '11px ui-monospace, monospace';
    for (let i = 0; i <= 4; i++) {
      const y = pad.top + (plotH * i) / 4;
      ctx.beginPath();
      ctx.moveTo(pad.left, y);
      ctx.lineTo(width - pad.right, y);
      ctx.stroke();
      ctx.fillText(`${100 - i * 25}%`, 6, y + 4);
    }

    const series = [
      { key: 'rpm', color: '#38d39f', max: 8000 },
      { key: 'speed', color: '#4aa8ff', max: 180 },
      { key: 'coolant', color: '#ffc857', max: 120 },
      { key: 'tps', color: '#ff7ab6', max: 100 },
      { key: 'map', color: '#a78bfa', max: 120 },
    ];

    let legendX = pad.left + 4;
    for (const s of series) {
      ctx.strokeStyle = s.color;
      ctx.lineWidth = 2;
      ctx.beginPath();
      history.forEach((sample, index) => {
        const x = pad.left + (plotW * index) / Math.max(1, history.length - 1);
        const normalized = Math.max(0, Math.min(1, sample[s.key] / s.max));
        const y = pad.top + plotH * (1 - normalized);
        if (index === 0) ctx.moveTo(x, y);
        else ctx.lineTo(x, y);
      });
      ctx.stroke();

      ctx.fillStyle = s.color;
      ctx.fillRect(legendX, 4, 10, 3);
      ctx.fillText(s.key.toUpperCase(), legendX + 15, 10);
      legendX += 78;
    }
  }

  function seedHistory() {
    for (let i = 0; i < 90; i++) {
      history.push({
        rpm: 1500 + 300 * Math.sin(i / 7),
        speed: 48,
        coolant: 87,
        tps: 12 + 4 * Math.sin(i / 5),
        map: 35 + 5 * Math.sin(i / 9),
      });
    }
  }

  function bindTabs() {
    document.querySelectorAll('.tab').forEach((btn) => {
      btn.addEventListener('click', () => {
        document.querySelectorAll('.tab').forEach((b) => b.classList.remove('active'));
        document.querySelectorAll('.tab-panel').forEach((p) => p.classList.remove('active'));
        btn.classList.add('active');
        $(`tab-${btn.dataset.tab}`)?.classList.add('active');
        if (btn.dataset.tab === 'graphs') drawChart();
      });
    });
  }

  function bindButtons() {
    $('btnInit')?.addEventListener('click', () => appendLog('Reinit requested', 'warn'));
    $('btnScan')?.addEventListener('click', () => appendLog(`Supported PIDs (${pids.length}): ${pids.map((p) => p.toString(16).toUpperCase().padStart(2, '0')).join(' ')}`));
    $('btnReadDtcs')?.addEventListener('click', () => appendLog('Reading DTCs...'));
    $('btnReadDtcs2')?.addEventListener('click', () => appendLog('Reading DTCs...'));
    $('btnClearLog')?.addEventListener('click', () => {
      const el = $('console');
      if (el) el.innerHTML = '';
    });

    $('btnClearDtcs')?.addEventListener('click', () => {
      $('clearConfirm').value = '';
      $('btnConfirmClear').disabled = true;
      $('modalClear').classList.remove('hidden');
    });
    $('btnCancelClear')?.addEventListener('click', () => $('modalClear').classList.add('hidden'));
    $('clearConfirm')?.addEventListener('input', () => {
      $('btnConfirmClear').disabled =
        $('clearConfirm').value.trim().toUpperCase() !== 'CLEAR';
    });
    $('btnConfirmClear')?.addEventListener('click', () => {
      if ($('clearConfirm').value.trim().toUpperCase() !== 'CLEAR') return;
      stored = [];
      pending = [];
      permanent = [];
      mil = false;
      $('modalClear').classList.add('hidden');
      appendLog('DTCs cleared; readiness monitors were reset', 'ok');
      updateView();
    });

    $('btnRaw')?.addEventListener('click', () => {
      setText('rawTx', $('rawInput').value.trim());
      setText('rawRx', '48 6B 10 41 0C 1A F8 22');
      appendLog(`RAW TX ${$('rawInput').value.trim()}`);
      appendLog('RAW RX 48 6B 10 41 0C 1A F8 22', 'ok');
    });

    $('btnPauseGraph')?.addEventListener('click', () => {
      const btn = $('btnPauseGraph');
      btn.textContent = btn.textContent === 'Pause' ? 'Resume' : 'Pause';
    });

    $('pollRange')?.addEventListener('input', () => {
      setText('pollValue', `${$('pollRange').value} ms`);
    });

    $('themeSelect')?.addEventListener('change', () => {
      document.documentElement.dataset.theme = $('themeSelect').value;
      drawChart();
    });

    $('btnReboot')?.addEventListener('click', () => {
      if (confirm('Reboot the ESP32? This is only a preview.')) {
        appendLog('Reboot requested (preview)', 'warn');
      }
    });
  }

  function startLive() {
    let phase = 0;
    setInterval(() => {
      phase += 0.12;
      live.rpm = 1650 + 180 * Math.sin(phase) + 40 * Math.sin(phase * 3.1);
      live.tps = 12 + 4 * Math.sin(phase * 0.7);
      live.map = 35 + 3 * Math.sin(phase * 0.9);
      history.push({ ...live });
      if (history.length > 90) history.shift();
      updateView();
      if ($('tab-graphs')?.classList.contains('active')) drawChart();
    }, 700);
  }

  document.documentElement.dataset.theme = 'dark';
  setText('statusBadge', 'ready');
  $('statusBadge')?.classList.add('ready');
  setText('connText', 'ECU ok');
  $('connDot')?.classList.add('online');
  setText('rawTx', '68 6A F1 01 0C D0');
  setText('rawRx', '48 6B 10 41 0C 1A F8 22');

  renderPids();
  seedHistory();
  bindTabs();
  bindButtons();
  updateView();
  drawChart();

  appendLog('[SYS] K-Line task ready: RX=16 TX=17 @ 10400 baud');
  appendLog('[KLINE] slow init: 0x33 @ 5 baud');
  appendLog('[KLINE] sync OK, keywords 08 08');
  appendLog('[KLINE] handshake echoed', 'ok');
  appendLog('[KLINE] Supported PIDs (21): 01 04 05 06 07 0B 0C 0D 0E 0F 10 11 1F 21 2F 33 42 46 49 4A 5C', '');
  appendLog('[KLINE] session ready', 'ok');
  appendLog('[KLINE] Stored DTCs: 1', 'warn');

  startLive();
})();
