(() => {
  'use strict';

  const $ = (id) => document.getElementById(id);
  const GAUGE_C = 2 * Math.PI * 50;
  const MAX_HISTORY = 180;

  let ws = null;
  let reconnectTimer = null;
  let paused = false;
  let lastState = null;
  let lastDtc = null;
  const history = [];

  const series = {
    rpm:     { label: 'RPM',       color: '#38d39f', max: 8000 },
    speed:   { label: 'Speed',     color: '#4aa8ff', max: 180  },
    coolant: { label: 'Coolant',   color: '#ffc857', max: 120  },
    tps:     { label: 'TPS',       color: '#ff7ab6', max: 100  },
    map:     { label: 'MAP',       color: '#a78bfa', max: 120  },
  };

  const pidNames = {
    0x01: 'MIL/readiness', 0x04: 'Load', 0x05: 'Coolant',
    0x06: 'STFT', 0x07: 'LTFT', 0x0B: 'MAP', 0x0C: 'RPM',
    0x0D: 'Speed', 0x0E: 'Timing', 0x0F: 'IAT', 0x10: 'MAF',
    0x11: 'TPS', 0x1F: 'Runtime', 0x21: 'Distance MIL',
    0x2F: 'Fuel level', 0x33: 'Baro', 0x42: 'Voltage',
    0x46: 'Ambient', 0x49: 'Accel D', 0x4A: 'Accel E', 0x5C: 'Oil temp',
  };

  function fmt(value, digits = 0) {
    if (value === null || value === undefined || Number.isNaN(Number(value))) return '--';
    return Number(value).toFixed(digits);
  }

  function setText(id, value) {
    const el = $(id);
    if (el) el.textContent = value;
  }

  function formatUptime(ms) {
    if (!ms) return '--';
    const total = Math.floor(ms / 1000);
    const h = Math.floor(total / 3600);
    const m = Math.floor((total % 3600) / 60);
    const s = total % 60;
    return h > 0 ? `${h}h ${m}m` : `${m}m ${s}s`;
  }

  function setArc(id, value, max) {
    const el = $(id);
    if (!el) return;
    const ratio = Math.max(0, Math.min(1, Number(value) / max));
    el.style.strokeDashoffset = String(GAUGE_C * (1 - ratio));
  }

  function connect() {
    if (ws && (ws.readyState === WebSocket.OPEN || ws.readyState === WebSocket.CONNECTING)) return;

    const scheme = location.protocol === 'https:' ? 'wss' : 'ws';
    ws = new WebSocket(`${scheme}://${location.host}/ws`);

    ws.onopen = () => {
      setText('connText', 'connected');
      $('connDot')?.classList.add('online');
      appendLog('WebSocket connected', 'ok');
    };

    ws.onclose = () => {
      setText('connText', 'offline');
      $('connDot')?.classList.remove('online');
      setText('statusBadge', 'offline');
      $('statusBadge')?.classList.remove('ready', 'error');
      clearTimeout(reconnectTimer);
      reconnectTimer = setTimeout(connect, 2000);
    };

    ws.onerror = () => {
      try { ws.close(); } catch (_) { /* ignore */ }
    };

    ws.onmessage = (event) => {
      let msg;
      try { msg = JSON.parse(event.data); } catch (_) { return; }
      if (msg.type === 'state') updateState(msg);
      else if (msg.type === 'dtcs') updateDtcs(msg);
      else if (msg.type === 'logs') updateLogs(msg);
      else if (msg.type === 'raw') updateRaw(msg);
    };
  }

  function send(payload) {
    if (!ws || ws.readyState !== WebSocket.OPEN) {
      appendLog('WebSocket disconnected', 'err');
      return;
    }
    ws.send(JSON.stringify(payload));
  }

  function updateState(msg) {
    lastState = msg;
    const st = msg.status || {};
    const live = msg.live || {};

    const connected = !!st.connected;
    setText('statusBadge', st.state || '--');
    const badge = $('statusBadge');
    if (badge) {
      badge.classList.toggle('ready', st.state === 'ready');
      badge.classList.toggle('error', st.state === 'error');
    }
    setText('connText', connected ? 'ECU ok' : (ws?.readyState === WebSocket.OPEN ? 'ECU waiting' : 'offline'));
    $('connDot')?.classList.toggle('online', connected || ws?.readyState === WebSocket.OPEN);
    setText('footerStatus', connected ? 'ECU connected' : 'waiting for ECU');

    setText('rpm', fmt(live.rpm));
    setText('speed', fmt(live.speed));
    setArc('rpmArc', live.rpm, 8000);
    setArc('speedArc', live.speed, 180);

    setText('coolant', fmt(live.coolant));
    setText('tps', fmt(live.tps));
    setText('map', fmt(live.map));
    setText('iat', fmt(live.iat));
    setText('battery', fmt(live.battery, 1));
    setText('fuel', fmt(live.fuel));

    setText('load', `${fmt(live.load)} %`);
    setText('timing', `${fmt(live.timing, 1)} \u00B0`);
    setText('stft', `${fmt(live.stft, 1)} %`);
    setText('ltft', `${fmt(live.ltft, 1)} %`);
    setText('maf', `${fmt(live.maf, 2)} g/s`);
    setText('map2', `${fmt(live.map)} kPa`);
    setText('iat2', `${fmt(live.iat)} \u00B0C`);
    setText('coolant2', `${fmt(live.coolant)} \u00B0C`);
    setText('tps2', `${fmt(live.tps)} %`);
    setText('battery2', `${fmt(live.battery, 1)} V`);
    setText('runtime', `${fmt(live.runtime)} s`);
    setText('distanceMil', `${fmt(live.distanceMil)} km`);

    setText('mil', live.mil ? 'ON' : 'off');
    setText('dtcCount', fmt(live.dtcCount));
    setText('latency', `${fmt(st.latency)} ms`);
    setText('protocol', st.protocol || 'ISO 9141-2');
    setText('uptime', formatUptime(st.uptime));
    setText('lastError', st.error || '');

    const readiness = live.readiness || [];
    setText('ready0', readinessLabel(readiness[0]));
    setText('ready1', readinessLabel(readiness[1]));
    setText('ready2', readinessLabel(readiness[2]));

    renderPids(st.pids || []);

    setText('diagState', st.state || '--');
    setText('diagAttempts', st.initAttempts ?? '--');
    setText('diagKeywords', st.kw1 || st.kw2 ? `${Number(st.kw1).toString(16).padStart(2, '0')} ${Number(st.kw2).toString(16).padStart(2, '0')}` : '--');
    setText('diagSource', st.source ? `0x${Number(st.source).toString(16).toUpperCase()}` : '--');
    setText('diagAp', st.ap || '--');
    setText('diagFw', st.fw || '--');
    setText('apSsid', st.ap || '--');
    setText('fwVersion', st.fw || '--');
    setText('clientCount', st.clients ?? '--');

    const poll = Number(st.pollMs);
    if (poll && Number($('pollRange')?.value) !== poll) {
      $('pollRange').value = String(poll);
      setText('pollValue', `${poll} ms`);
    }

    if (!paused && live.valid) {
      history.push({
        rpm: Number(live.rpm) || 0,
        speed: Number(live.speed) || 0,
        coolant: Number(live.coolant) || 0,
        tps: Number(live.tps) || 0,
        map: Number(live.map) || 0,
      });
      if (history.length > MAX_HISTORY) history.shift();
      if ($('tab-graphs')?.classList.contains('active')) drawChart();
    }
  }

  function readinessLabel(byte) {
    if (byte === undefined || byte === null) return '--';
    const value = Number(byte);
    if (!value) return 'not supported';
    // Byte-level detail varies by model; show the raw value.
    return `0x${value.toString(16).toUpperCase().padStart(2, '0')}`;
  }

  function renderPids(pids) {
    const list = $('pidList');
    const count = $('pidCount');
    if (count) count.textContent = String(pids.length);
    if (!list) return;
    list.innerHTML = '';
    if (!pids.length) {
      const empty = document.createElement('span');
      empty.className = 'muted';
      empty.textContent = 'none discovered yet';
      list.appendChild(empty);
      return;
    }
    for (const raw of pids) {
      const id = Number(raw);
      const chip = document.createElement('span');
      chip.className = 'pid-chip';
      const name = pidNames[id] || `PID 0x${id.toString(16).toUpperCase().padStart(2, '0')}`;
      chip.innerHTML = `0x${id.toString(16).toUpperCase().padStart(2, '0')} <span>${name}</span>`;
      list.appendChild(chip);
    }
  }

  function updateDtcs(msg) {
    lastDtc = msg;
    const stored = msg.stored || [];
    const pending = msg.pending || [];
    const permanent = msg.permanent || [];

    renderDtcList('storedList', stored);
    renderDtcList('pendingList', pending);
    renderDtcList('permanentList', permanent);

    setText('storedCount', stored.length);
    setText('pendingCount', pending.length);
    setText('permanentCount', permanent.length);
  }

  function renderDtcList(id, list) {
    const ul = $(id);
    if (!ul) return;
    ul.innerHTML = '';
    if (!list.length) {
      const li = document.createElement('li');
      li.className = 'empty';
      li.textContent = 'No codes';
      ul.appendChild(li);
      return;
    }
    for (const dtc of list) {
      const li = document.createElement('li');
      const code = document.createElement('div');
      code.className = 'code';
      code.textContent = dtc.code;
      const desc = document.createElement('div');
      desc.className = 'desc';
      desc.textContent = dtc.desc || 'Consult the manual';
      li.appendChild(code);
      li.appendChild(desc);
      ul.appendChild(li);
    }
  }

  function updateLogs(msg) {
    for (const item of msg.items || []) {
      appendLog(`[${item.seq}] ${item.msg}`, item.level >= 2 ? 'warn' : '');
    }
  }

  function appendLog(text, cls = '') {
    const consoleEl = $('console');
    if (!consoleEl) return;
    const line = document.createElement('div');
    line.className = `line ${cls}`.trim();
    line.textContent = text;
    consoleEl.appendChild(line);
    while (consoleEl.childElementCount > 200) {
      consoleEl.removeChild(consoleEl.firstChild);
    }
    consoleEl.scrollTop = consoleEl.scrollHeight;
  }

  function updateRaw(msg) {
    setText('rawTx', msg.tx || '--');
    setText('rawRx', msg.rx || '--');
    if (msg.tx) appendLog(`RAW TX ${msg.tx}`, '');
    if (msg.rx) appendLog(`RAW RX ${msg.rx}`, msg.rx.startsWith('ERRO') ? 'err' : 'ok');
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
    ctx.lineWidth = 1;
    for (let i = 0; i <= 4; i++) {
      const y = pad.top + (plotH * i) / 4;
      ctx.beginPath();
      ctx.moveTo(pad.left, y);
      ctx.lineTo(width - pad.right, y);
      ctx.stroke();
      ctx.fillText(`${100 - i * 25}%`, 6, y + 4);
    }

    if (history.length < 2) {
      ctx.fillStyle = 'rgba(140, 160, 180, .8)';
      ctx.fillText('waiting for data...', pad.left + 12, pad.top + 22);
      return;
    }

    const selected = [...document.querySelectorAll('input[data-series]:checked')]
      .map((el) => el.dataset.series);

    let legendX = pad.left + 4;
    for (const key of selected) {
      const cfg = series[key];
      if (!cfg) continue;

      ctx.strokeStyle = cfg.color;
      ctx.lineWidth = 2;
      ctx.beginPath();
      history.forEach((sample, index) => {
        const x = pad.left + (plotW * index) / (MAX_HISTORY - 1);
        const normalized = Math.max(0, Math.min(1, Number(sample[key]) / cfg.max));
        const y = pad.top + plotH * (1 - normalized);
        if (index === 0) ctx.moveTo(x, y);
        else ctx.lineTo(x, y);
      });
      ctx.stroke();

      ctx.fillStyle = cfg.color;
      ctx.fillRect(legendX, 4, 10, 3);
      ctx.fillText(cfg.label, legendX + 15, 10);
      legendX += 78;
    }
  }

  function openClearModal() {
    $('clearConfirm').value = '';
    $('btnConfirmClear').disabled = true;
    $('modalClear').classList.remove('hidden');
    $('clearConfirm').focus();
  }

  function closeClearModal() {
    $('modalClear').classList.add('hidden');
  }

  function setupTabs() {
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

  function setupTheme() {
    const saved = localStorage.getItem('kline-theme') || 'dark';
    document.documentElement.dataset.theme = saved;
    const select = $('themeSelect');
    if (select) {
      select.value = saved;
      select.addEventListener('change', () => {
        document.documentElement.dataset.theme = select.value;
        localStorage.setItem('kline-theme', select.value);
        drawChart();
      });
    }
  }

  function setupControls() {
    $('btnReadDtcs')?.addEventListener('click', () => send({ cmd: 'readDtcs' }));
    $('btnReadDtcs2')?.addEventListener('click', () => send({ cmd: 'readDtcs' }));
    $('btnClearDtcs')?.addEventListener('click', openClearModal);
    $('btnCancelClear')?.addEventListener('click', closeClearModal);
    $('btnConfirmClear')?.addEventListener('click', () => {
      if ($('clearConfirm').value.trim().toUpperCase() !== 'CLEAR') return;
      send({ cmd: 'clearDtcs', confirm: 'CLEAR' });
      closeClearModal();
    });
    $('clearConfirm')?.addEventListener('input', () => {
      $('btnConfirmClear').disabled =
        $('clearConfirm').value.trim().toUpperCase() !== 'CLEAR';
    });

    $('btnInit')?.addEventListener('click', () => {
      appendLog('Reinit requested', 'warn');
      send({ cmd: 'init' });
    });
    $('btnScan')?.addEventListener('click', () => {
      appendLog('PID scan requested', '');
      send({ cmd: 'scanPids' });
    });
    $('btnClearLog')?.addEventListener('click', () => {
      const consoleEl = $('console');
      if (consoleEl) consoleEl.innerHTML = '';
    });

    $('btnRaw')?.addEventListener('click', () => {
      const hex = $('rawInput').value.trim();
      if (hex) send({ cmd: 'raw', hex });
    });
    $('rawInput')?.addEventListener('keydown', (event) => {
      if (event.key === 'Enter') $('btnRaw').click();
    });

    $('btnPauseGraph')?.addEventListener('click', () => {
      paused = !paused;
      $('btnPauseGraph').textContent = paused ? 'Resume' : 'Pause';
    });

    $('pollRange')?.addEventListener('input', () => {
      setText('pollValue', `${$('pollRange').value} ms`);
    });
    $('pollRange')?.addEventListener('change', () => {
      send({ cmd: 'setPoll', ms: Number($('pollRange').value) });
    });

    $('btnReboot')?.addEventListener('click', () => {
      if (confirm('Reboot the ESP32? The dashboard will disconnect for a few seconds.')) {
        send({ cmd: 'reboot' });
      }
    });

    document.querySelectorAll('input[data-series]').forEach((el) => {
      el.addEventListener('change', drawChart);
    });
  }

  setupTabs();
  setupTheme();
  setupControls();
  connect();
})();
