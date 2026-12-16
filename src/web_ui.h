#pragma once
#include <pgmspace.h>

const char INDEX_HTML[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1.0, maximum-scale=1.0, user-scalable=no, viewport-fit=cover">
<title>BaBot Control</title>
<style>
  :root {
    --bg: #0a0e17;
    --panel: #121a28;
    --panel-border: #1f2c42;
    --text: #e8eef7;
    --muted: #8494ad;
    --accent: #38bdf8;
    --accent-glow: rgba(56, 189, 248, 0.28);
    --green: #22c55e;
    --red: #ef4444;
    --red-glow: rgba(239, 68, 68, 0.35);
  }
  * { box-sizing: border-box; -webkit-tap-highlight-color: transparent; user-select: none; }
  input { user-select: text; -webkit-user-select: text; }
  html, body {
    margin: 0; padding: 0; width: 100%; height: 100dvh;
    background: radial-gradient(circle at top, #131d31 0%, var(--bg) 70%);
    color: var(--text);
    font-family: -apple-system, BlinkMacSystemFont, "Segoe UI", Roboto, sans-serif;
    overflow: hidden;
    touch-action: manipulation;
  }
  .app {
    width: 100%; height: 100dvh; margin: 0 auto;
    padding: max(8px, env(safe-area-inset-top)) max(12px, env(safe-area-inset-right)) max(8px, env(safe-area-inset-bottom)) max(12px, env(safe-area-inset-left));
    display: flex; flex-direction: column; gap: 8px;
  }

  /* Compact Landscape Top Bar */
  .topbar {
    display: flex; align-items: center; justify-content: space-between; gap: 12px;
    background: var(--panel); border: 1px solid var(--panel-border);
    border-radius: 12px; padding: 7px 12px; flex-shrink: 0;
  }
  .brand { display: flex; align-items: center; gap: 9px; }
  .dot {
    width: 10px; height: 10px; border-radius: 50%;
    background: var(--red); box-shadow: 0 0 10px var(--red);
    transition: background .2s, box-shadow .2s;
  }
  .dot.ok { background: var(--green); box-shadow: 0 0 10px var(--green); }
  .title { font-weight: 700; font-size: 0.95rem; letter-spacing: 0.4px; }
  .sub { font-size: 0.68rem; color: var(--muted); }

  .tabs {
    display: grid; grid-template-columns: 1fr 1fr; gap: 4px;
    background: #0b101b; border: 1px solid var(--panel-border);
    border-radius: 10px; padding: 3px; width: 230px;
  }
  .tab-btn {
    border: none; background: transparent; color: var(--muted);
    padding: 6px 10px; border-radius: 7px;
    font-size: 0.78rem; font-weight: 700; letter-spacing: 0.3px;
    cursor: pointer; transition: background .15s, color .15s;
  }
  .tab-btn.active {
    background: #1e2d47; color: #fff;
    box-shadow: inset 0 1px 0 rgba(255,255,255,0.08);
  }

  .badge {
    font-size: 0.72rem; font-weight: 700; letter-spacing: 0.6px;
    padding: 4px 11px; border-radius: 999px;
    background: #1b263b; color: var(--accent); border: 1px solid #293956;
  }
  .badge.fallen { color: #fecaca; background: #450a0a; border-color: #7f1d1d; }
  .badge.hold { color: #bbf7d0; background: #052e16; border-color: #166534; }
  .badge.move { color: #fde68a; background: #451a03; border-color: #92400e; }

  .view { flex: 1; display: none; min-height: 0; }
  .view.active { display: flex; }

  /* Control View (Landscape 2-Column) */
  #ctrlView {
    flex-direction: row; align-items: stretch; justify-content: space-between; gap: 14px;
  }
  .dpad-panel {
    flex: 0 0 auto;
    background: var(--panel); border: 1px solid var(--panel-border);
    border-radius: 16px; padding: 12px 16px;
    display: flex; align-items: center; justify-content: center;
  }
  .dpad {
    display: grid;
    grid-template-columns: repeat(3, clamp(54px, 19dvh, 92px));
    grid-template-rows: repeat(3, clamp(54px, 19dvh, 92px));
    gap: clamp(6px, 1.8dvh, 12px);
  }
  .btn-dir {
    border: 1px solid #283854;
    background: linear-gradient(160deg, #1b273d, #111927);
    color: var(--text);
    border-radius: 16px;
    display: flex; flex-direction: column; align-items: center; justify-content: center;
    gap: 3px;
    font-size: 0.68rem; font-weight: 700; letter-spacing: 0.5px;
    box-shadow: 0 6px 16px rgba(0, 0, 0, 0.35), inset 0 1px 0 rgba(255,255,255,0.06);
    cursor: pointer; transition: transform .08s, border-color .12s, box-shadow .12s, background .12s;
  }
  .btn-dir svg { width: 24px; height: 24px; fill: currentColor; }
  .btn-dir.active, .btn-dir:active {
    transform: scale(0.94);
    border-color: var(--accent);
    background: linear-gradient(160deg, #1a3352, #12233a);
    box-shadow: 0 0 20px var(--accent-glow), inset 0 1px 0 rgba(255,255,255,0.12);
    color: #fff;
  }
  .btn-stop {
    border: 1px solid #991b1b;
    background: radial-gradient(circle at top, #ef4444, #b91c1c);
    color: #fff;
    border-radius: 50%;
    display: flex; flex-direction: column; align-items: center; justify-content: center;
    gap: 2px;
    font-size: 0.72rem; font-weight: 800; letter-spacing: 0.7px;
    box-shadow: 0 6px 20px var(--red-glow), inset 0 2px 4px rgba(255,255,255,0.22);
    cursor: pointer; transition: transform .08s, filter .12s;
  }
  .btn-stop:active { transform: scale(0.92); filter: brightness(1.1); }
  .btn-stop svg { width: 20px; height: 20px; fill: currentColor; }

  .up    { grid-column: 2; grid-row: 1; }
  .left  { grid-column: 1; grid-row: 2; }
  .stop  { grid-column: 2; grid-row: 2; }
  .right { grid-column: 3; grid-row: 2; }
  .down  { grid-column: 2; grid-row: 3; }

  .right-panel {
    flex: 1; display: flex; flex-direction: column; justify-content: space-between; gap: 10px;
    min-width: 0;
  }
  .stats { display: grid; grid-template-columns: repeat(3, 1fr); gap: 8px; }
  .stat {
    background: var(--panel); border: 1px solid var(--panel-border);
    border-radius: 12px; padding: 10px 8px; text-align: center;
  }
  .stat-label { font-size: 0.66rem; color: var(--muted); text-transform: uppercase; letter-spacing: 0.6px; }
  .stat-val { font-size: 1.2rem; font-weight: 700; font-variant-numeric: tabular-nums; margin-top: 3px; }

  .controls {
    flex: 1;
    display: grid; grid-template-columns: 1fr 1fr; grid-template-rows: 1fr 1fr; gap: 10px;
  }
  .pill-btn {
    background: var(--panel); border: 1px solid var(--panel-border);
    color: var(--text); border-radius: 14px; padding: 10px;
    font-size: 0.82rem; font-weight: 700; letter-spacing: 0.4px;
    cursor: pointer; display: flex; flex-direction: column; align-items: center; justify-content: center; gap: 4px;
    transition: border-color .15s, background .15s;
  }
  .pill-sub { font-size: 0.66rem; font-weight: 500; color: var(--muted); }
  .pill-btn.on { border-color: #166534; background: #0b2919; color: #86efac; }
  .pill-btn.warn { border-color: #991b1b; background: #2d0e12; color: #fca5a5; }
  .pill-btn.wide { grid-column: 1 / -1; }
  .pill-btn:active { transform: scale(0.97); }

  /* Configuration View (Landscape 2-Column Grid) */
  #cfgView { flex-direction: column; gap: 10px; }
  .cfg-scroll {
    flex: 1; overflow-y: auto;
    display: grid; grid-template-columns: repeat(2, 1fr); gap: 10px;
    align-content: start;
  }
  .cfg-card {
    background: var(--panel); border: 1px solid var(--panel-border);
    border-radius: 14px; padding: 10px 12px;
  }
  .sec-title {
    font-size: 0.7rem; font-weight: 700; text-transform: uppercase;
    letter-spacing: 0.8px; color: var(--muted); margin: 0 0 8px;
  }
  .cfg-row {
    display: grid; grid-template-columns: 74px 32px 1fr 32px; gap: 6px;
    align-items: center; margin-bottom: 7px;
  }
  .cfg-row:last-child { margin-bottom: 0; }
  .cfg-label { font-size: 0.76rem; font-weight: 700; color: var(--accent); }
  .step-btn {
    height: 32px; border-radius: 8px; border: 1px solid #293956;
    background: #182336; color: var(--text); font-size: 1rem; font-weight: 700; cursor: pointer;
  }
  .step-btn:active { background: #23334d; }
  .cfg-input {
    width: 100%; height: 32px; border-radius: 8px;
    border: 1px solid #293956; background: #0a0f1a; color: var(--text);
    text-align: center; font-size: 0.86rem; font-weight: 700; font-variant-numeric: tabular-nums;
  }
  .cfg-actions {
    display: flex; align-items: center; justify-content: flex-end; gap: 12px; flex-shrink: 0;
  }
  .cfg-status { font-size: 0.78rem; font-weight: 700; color: var(--green); min-width: 72px; text-align: right; }
  .apply-btn {
    height: 38px; padding: 0 24px; border-radius: 10px; border: 1px solid #0284c7;
    background: linear-gradient(160deg, #0ea5e9, #0369a1);
    color: #fff; font-size: 0.84rem; font-weight: 700; letter-spacing: 0.4px; cursor: pointer;
  }
  .apply-btn:active { transform: scale(0.97); }

  /* Auto-adapt when phone is held in Portrait vs Landscape */
  @media (orientation: portrait) {
    #ctrlView { flex-direction: column; gap: 10px; }
    .dpad {
      grid-template-columns: repeat(3, clamp(72px, 22vw, 96px));
      grid-template-rows: repeat(3, clamp(72px, 22vw, 96px));
      gap: 10px;
    }
    .right-panel { flex: 1; }
    .controls { grid-template-columns: 1fr 1fr; grid-template-rows: auto auto; }
    .cfg-scroll { grid-template-columns: 1fr; }
    .tabs { width: 175px; }
  }
</style>
</head>
<body>
<div class="app">
  <header class="topbar">
    <div class="brand">
      <div id="wsDot" class="dot"></div>
      <div>
        <div class="title">BaBot</div>
        <div id="wsText" class="sub">Connecting...</div>
      </div>
    </div>

    <nav class="tabs">
      <button id="tabCtrl" class="tab-btn active">Control</button>
      <button id="tabCfg" class="tab-btn">Configuration</button>
    </nav>

    <div id="stateBadge" class="badge">INIT</div>
  </header>

  <!-- Control Page -->
  <section id="ctrlView" class="view active">
    <div class="dpad-panel">
      <div class="dpad">
        <button class="btn-dir up" data-cmd="F">
          <svg viewBox="0 0 24 24"><path d="M12 4l-8 8h5v8h6v-8h5z"/></svg>
          FWD
        </button>
        <button class="btn-dir left" data-cmd="L">
          <svg viewBox="0 0 24 24"><path d="M4 12l8-8v5h8v6h-8v5z"/></svg>
          LEFT
        </button>
        <button id="stopBtn" class="btn-stop stop">
          <svg viewBox="0 0 24 24"><rect x="6" y="6" width="12" height="12" rx="2"/></svg>
          STOP
        </button>
        <button class="btn-dir right" data-cmd="R">
          <svg viewBox="0 0 24 24"><path d="M20 12l-8 8v-5H4v-6h8V4z"/></svg>
          RIGHT
        </button>
        <button class="btn-dir down" data-cmd="B">
          <svg viewBox="0 0 24 24"><path d="M12 20l8-8h-5V4H9v8H4z"/></svg>
          BACK
        </button>
      </div>
    </div>

    <div class="right-panel">
      <div class="stats">
        <div class="stat">
          <div class="stat-label">Tilt</div>
          <div id="angVal" class="stat-val">0.0°</div>
        </div>
        <div class="stat">
          <div class="stat-label">Speed</div>
          <div id="rpmVal" class="stat-val">0.0</div>
        </div>
        <div class="stat">
          <div class="stat-label">Pos Steps</div>
          <div id="posVal" class="stat-val">0</div>
        </div>
      </div>

      <div class="controls">
        <button id="armBtn" class="pill-btn on">
          <span>MOTORS: ON</span>
          <span class="pill-sub">Enable / Emergency Stop</span>
        </button>
        <button id="holdBtn" class="pill-btn on">
          <span>CASCADE HOLD: ON</span>
          <span class="pill-sub">Balance in Place</span>
        </button>
        <button id="zeroBtn" class="pill-btn wide">
          <span>ZERO UPRIGHT ANGLE</span>
          <span class="pill-sub">Set current tilt &amp; position as 0°</span>
        </button>
      </div>
    </div>
  </section>

  <!-- Configuration Page -->
  <section id="cfgView" class="view">
    <div class="cfg-scroll">
      <div class="cfg-card">
        <div class="sec-title">Balance PID</div>
        <div class="cfg-row">
          <span class="cfg-label">Kp</span>
          <button class="step-btn" data-target="kpIn" data-step="-0.2" data-dec="2">−</button>
          <input id="kpIn" class="cfg-input" type="number" step="0.1" value="3.00">
          <button class="step-btn" data-target="kpIn" data-step="0.2" data-dec="2">+</button>
        </div>
        <div class="cfg-row">
          <span class="cfg-label">Ki</span>
          <button class="step-btn" data-target="kiIn" data-step="-0.1" data-dec="2">−</button>
          <input id="kiIn" class="cfg-input" type="number" step="0.05" value="0.00">
          <button class="step-btn" data-target="kiIn" data-step="0.1" data-dec="2">+</button>
        </div>
        <div class="cfg-row">
          <span class="cfg-label">Kd</span>
          <button class="step-btn" data-target="kdIn" data-step="-0.02" data-dec="3">−</button>
          <input id="kdIn" class="cfg-input" type="number" step="0.01" value="0.120">
          <button class="step-btn" data-target="kdIn" data-step="0.02" data-dec="3">+</button>
        </div>
        <div class="cfg-row">
          <span class="cfg-label">Target (°)</span>
          <button class="step-btn" data-target="taIn" data-step="-0.2" data-dec="2" data-neg="1">−</button>
          <input id="taIn" class="cfg-input" type="number" step="0.1" value="0.00">
          <button class="step-btn" data-target="taIn" data-step="0.2" data-dec="2" data-neg="1">+</button>
        </div>
      </div>

      <div class="cfg-card">
        <div class="sec-title">Cascade Position-Hold</div>
        <div class="cfg-row">
          <span class="cfg-label">Pos Kp</span>
          <button class="step-btn" data-target="pkIn" data-step="-0.0005" data-dec="4">−</button>
          <input id="pkIn" class="cfg-input" type="number" step="0.0005" value="0.0025">
          <button class="step-btn" data-target="pkIn" data-step="0.0005" data-dec="4">+</button>
        </div>
        <div class="cfg-row">
          <span class="cfg-label">Pos Kd</span>
          <button class="step-btn" data-target="pdIn" data-step="-0.0005" data-dec="4">−</button>
          <input id="pdIn" class="cfg-input" type="number" step="0.0005" value="0.0015">
          <button class="step-btn" data-target="pdIn" data-step="0.0005" data-dec="4">+</button>
        </div>

        <div class="sec-title" style="margin-top: 12px;">Drive &amp; Speed Limits</div>
        <div class="cfg-row">
          <span class="cfg-label">Max RPM</span>
          <button class="step-btn" data-target="mrIn" data-step="-5" data-dec="1">−</button>
          <input id="mrIn" class="cfg-input" type="number" step="5" value="60.0">
          <button class="step-btn" data-target="mrIn" data-step="5" data-dec="1">+</button>
        </div>
        <div class="cfg-row">
          <span class="cfg-label">Lean (°)</span>
          <button class="step-btn" data-target="dlIn" data-step="-0.5" data-dec="1">−</button>
          <input id="dlIn" class="cfg-input" type="number" step="0.5" value="2.0">
          <button class="step-btn" data-target="dlIn" data-step="0.5" data-dec="1">+</button>
        </div>
        <div class="cfg-row">
          <span class="cfg-label">Turn RPM</span>
          <button class="step-btn" data-target="trIn" data-step="-2" data-dec="1">−</button>
          <input id="trIn" class="cfg-input" type="number" step="1" value="15.0">
          <button class="step-btn" data-target="trIn" data-step="2" data-dec="1">+</button>
        </div>
      </div>
    </div>

    <div class="cfg-actions">
      <div id="cfgStatus" class="cfg-status"></div>
      <button id="applyCfgBtn" class="apply-btn">Apply Configuration</button>
    </div>
  </section>
</div>

<script>
(() => {
  let ws = null;
  let activeCmd = null;
  let hbTimer = null;
  let holdEnabled = true;
  let motorsArmed = true;
  let cfgSyncedOnce = false;
  let onCfgPage = false;

  const wsDot = document.getElementById('wsDot');
  const wsText = document.getElementById('wsText');
  const stateBadge = document.getElementById('stateBadge');
  const angVal = document.getElementById('angVal');
  const rpmVal = document.getElementById('rpmVal');
  const posVal = document.getElementById('posVal');
  const holdBtn = document.getElementById('holdBtn');
  const armBtn = document.getElementById('armBtn');
  const stopBtn = document.getElementById('stopBtn');
  const zeroBtn = document.getElementById('zeroBtn');

  const tabCtrl = document.getElementById('tabCtrl');
  const tabCfg = document.getElementById('tabCfg');
  const ctrlView = document.getElementById('ctrlView');
  const cfgView = document.getElementById('cfgView');
  const applyCfgBtn = document.getElementById('applyCfgBtn');
  const cfgStatus = document.getElementById('cfgStatus');

  const kpIn = document.getElementById('kpIn');
  const kiIn = document.getElementById('kiIn');
  const kdIn = document.getElementById('kdIn');
  const taIn = document.getElementById('taIn');
  const pkIn = document.getElementById('pkIn');
  const pdIn = document.getElementById('pdIn');
  const mrIn = document.getElementById('mrIn');
  const dlIn = document.getElementById('dlIn');
  const trIn = document.getElementById('trIn');

  function send(msg) {
    if (ws && ws.readyState === WebSocket.OPEN) ws.send(msg);
  }

  function showTab(cfg) {
    onCfgPage = cfg;
    if (cfg) stopDrive(true);
    tabCtrl.classList.toggle('active', !cfg);
    tabCfg.classList.toggle('active', cfg);
    ctrlView.classList.toggle('active', !cfg);
    cfgView.classList.toggle('active', cfg);
    if (cfg) {
      cfgSyncedOnce = false;
      cfgStatus.textContent = '';
    }
  }

  tabCtrl.addEventListener('click', () => showTab(false));
  tabCfg.addEventListener('click', () => showTab(true));

  function connect() {
    ws = new WebSocket(`ws://${location.hostname}:81/`);
    ws.onopen = () => {
      wsDot.classList.add('ok');
      wsText.textContent = 'Connected (Wi-Fi)';
    };
    ws.onclose = () => {
      wsDot.classList.remove('ok');
      wsText.textContent = 'Reconnecting...';
      cfgSyncedOnce = false;
      stopDrive(false);
      setTimeout(connect, 1000);
    };
    ws.onmessage = (ev) => {
      try {
        const d = JSON.parse(ev.data);
        angVal.textContent = d.a.toFixed(1) + '°';
        rpmVal.textContent = d.r.toFixed(1);
        posVal.textContent = d.p;
        holdEnabled = !!d.h;
        motorsArmed = !!d.m;

        holdBtn.firstElementChild.textContent = holdEnabled ? 'CASCADE HOLD: ON' : 'CASCADE HOLD: OFF';
        holdBtn.className = 'pill-btn ' + (holdEnabled ? 'on' : '');
        armBtn.firstElementChild.textContent = motorsArmed ? 'MOTORS: ON' : 'MOTORS: OFF';
        armBtn.className = 'pill-btn ' + (motorsArmed ? 'on' : 'warn');

        stateBadge.textContent = d.s;
        stateBadge.className = 'badge ' +
          (d.s === 'FALLEN' ? 'fallen' : (d.s === 'HOLD' ? 'hold' : (d.s === 'MOVE' ? 'move' : '')));

        if (!cfgSyncedOnce && typeof d.kp === 'number') {
          kpIn.value = d.kp.toFixed(2);
          kiIn.value = d.ki.toFixed(2);
          kdIn.value = d.kd.toFixed(3);
          taIn.value = d.ta.toFixed(2);
          pkIn.value = d.pk.toFixed(4);
          pdIn.value = d.pd.toFixed(4);
          mrIn.value = d.mr.toFixed(1);
          dlIn.value = d.dl.toFixed(1);
          trIn.value = d.tr.toFixed(1);
          cfgSyncedOnce = true;
        }
      } catch (_) {}
    };
  }

  function startDrive(cmd, el) {
    if (activeCmd === cmd) return;
    stopDrive(false);
    activeCmd = cmd;
    if (el) el.classList.add('active');
    send(cmd);
    hbTimer = setInterval(() => send(activeCmd), 100);
  }

  function stopDrive(sendStop = true) {
    if (hbTimer) { clearInterval(hbTimer); hbTimer = null; }
    document.querySelectorAll('.btn-dir.active').forEach(b => b.classList.remove('active'));
    activeCmd = null;
    if (sendStop) send('S');
  }

  document.querySelectorAll('.btn-dir').forEach(btn => {
    const cmd = btn.dataset.cmd;
    btn.addEventListener('pointerdown', e => { e.preventDefault(); startDrive(cmd, btn); });
    btn.addEventListener('pointerup', e => { e.preventDefault(); stopDrive(true); });
    btn.addEventListener('pointercancel', () => stopDrive(true));
    btn.addEventListener('pointerleave', () => { if (activeCmd === cmd) stopDrive(true); });
  });

  stopBtn.addEventListener('pointerdown', e => { e.preventDefault(); stopDrive(true); });
  holdBtn.addEventListener('click', () => send(holdEnabled ? 'HOLD_OFF' : 'HOLD_ON'));
  armBtn.addEventListener('click', () => send(motorsArmed ? 'DISARM' : 'ARM'));
  zeroBtn.addEventListener('click', () => send('ZERO'));

  document.querySelectorAll('.step-btn').forEach(btn => {
    btn.addEventListener('click', () => {
      const inp = document.getElementById(btn.dataset.target);
      const step = parseFloat(btn.dataset.step);
      const dec = parseInt(btn.dataset.dec || '2', 10);
      const allowNeg = btn.dataset.neg === '1';
      let next = (parseFloat(inp.value) || 0) + step;
      if (!allowNeg) next = Math.max(0, next);
      inp.value = next.toFixed(dec);
    });
  });

  applyCfgBtn.addEventListener('click', () => {
    const vals = [
      Math.max(0, parseFloat(kpIn.value) || 0).toFixed(3),
      Math.max(0, parseFloat(kiIn.value) || 0).toFixed(3),
      Math.max(0, parseFloat(kdIn.value) || 0).toFixed(3),
      (parseFloat(taIn.value) || 0).toFixed(2),
      Math.max(0, parseFloat(pkIn.value) || 0).toFixed(4),
      Math.max(0, parseFloat(pdIn.value) || 0).toFixed(4),
      Math.max(5, Math.min(200, parseFloat(mrIn.value) || 60)).toFixed(1),
      Math.max(0.2, Math.min(10, parseFloat(dlIn.value) || 2)).toFixed(1),
      Math.max(1, Math.min(60, parseFloat(trIn.value) || 15)).toFixed(1)
    ];
    send('CFG:' + vals.join(','));
    cfgStatus.textContent = 'Applied!';
    setTimeout(() => { cfgStatus.textContent = ''; }, 1500);
  });

  window.addEventListener('keydown', e => {
    if (onCfgPage || e.repeat) return;
    const k = e.key.toLowerCase();
    if (k === 'w' || k === 'arrowup') startDrive('F', document.querySelector('.up'));
    else if (k === 's' || k === 'arrowdown') startDrive('B', document.querySelector('.down'));
    else if (k === 'a' || k === 'arrowleft') startDrive('L', document.querySelector('.left'));
    else if (k === 'd' || k === 'arrowright') startDrive('R', document.querySelector('.right'));
    else if (k === ' ') stopDrive(true);
  });
  window.addEventListener('keyup', e => {
    const k = e.key.toLowerCase();
    if (['w','a','s','d','arrowup','arrowdown','arrowleft','arrowright'].includes(k)) stopDrive(true);
  });

  connect();
})();
</script>
</body>
</html>
)rawliteral";
