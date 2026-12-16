#pragma once
#include <pgmspace.h>

const char INDEX_HTML[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1.0, maximum-scale=1.0, user-scalable=no">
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
    margin: 0; padding: 0; height: 100%;
    background: radial-gradient(circle at top, #131d31 0%, var(--bg) 65%);
    color: var(--text);
    font-family: -apple-system, BlinkMacSystemFont, "Segoe UI", Roboto, sans-serif;
    overflow: hidden;
    touch-action: manipulation;
  }
  .app {
    max-width: 440px; height: 100%; margin: 0 auto;
    padding: 12px 16px 16px;
    display: flex; flex-direction: column; gap: 10px;
  }
  header {
    display: flex; align-items: center; justify-content: space-between;
    background: var(--panel); border: 1px solid var(--panel-border);
    border-radius: 14px; padding: 9px 14px;
  }
  .brand { display: flex; align-items: center; gap: 10px; }
  .dot {
    width: 10px; height: 10px; border-radius: 50%;
    background: var(--red); box-shadow: 0 0 10px var(--red);
    transition: background .2s, box-shadow .2s;
  }
  .dot.ok { background: var(--green); box-shadow: 0 0 10px var(--green); }
  .title { font-weight: 700; font-size: 0.98rem; letter-spacing: 0.4px; }
  .sub { font-size: 0.7rem; color: var(--muted); }
  .badge {
    font-size: 0.72rem; font-weight: 700; letter-spacing: 0.6px;
    padding: 4px 10px; border-radius: 999px;
    background: #1b263b; color: var(--accent); border: 1px solid #293956;
  }
  .badge.fallen { color: #fecaca; background: #450a0a; border-color: #7f1d1d; }
  .badge.hold { color: #bbf7d0; background: #052e16; border-color: #166534; }
  .badge.move { color: #fde68a; background: #451a03; border-color: #92400e; }

  .tabs {
    display: grid; grid-template-columns: 1fr 1fr; gap: 6px;
    background: var(--panel); border: 1px solid var(--panel-border);
    border-radius: 12px; padding: 4px;
  }
  .tab-btn {
    border: none; background: transparent; color: var(--muted);
    padding: 8px 10px; border-radius: 9px;
    font-size: 0.8rem; font-weight: 700; letter-spacing: 0.4px;
    cursor: pointer; transition: background .15s, color .15s;
  }
  .tab-btn.active {
    background: #1e2d47; color: #fff;
    box-shadow: inset 0 1px 0 rgba(255,255,255,0.08);
  }

  .view { flex: 1; display: none; flex-direction: column; min-height: 0; }
  .view.active { display: flex; }

  /* Control View */
  #ctrlView { justify-content: space-between; gap: 10px; }
  .stats { display: grid; grid-template-columns: repeat(3, 1fr); gap: 8px; }
  .stat {
    background: var(--panel); border: 1px solid var(--panel-border);
    border-radius: 12px; padding: 8px 10px; text-align: center;
  }
  .stat-label { font-size: 0.68rem; color: var(--muted); text-transform: uppercase; letter-spacing: 0.6px; }
  .stat-val { font-size: 1.05rem; font-weight: 700; font-variant-numeric: tabular-nums; margin-top: 2px; }

  .dpad-wrap { flex: 1; display: flex; align-items: center; justify-content: center; }
  .dpad {
    display: grid;
    grid-template-columns: repeat(3, 92px);
    grid-template-rows: repeat(3, 92px);
    gap: 12px;
  }
  .btn-dir {
    border: 1px solid #283854;
    background: linear-gradient(160deg, #1b273d, #111927);
    color: var(--text);
    border-radius: 20px;
    display: flex; flex-direction: column; align-items: center; justify-content: center;
    gap: 4px;
    font-size: 0.72rem; font-weight: 700; letter-spacing: 0.6px;
    box-shadow: 0 8px 20px rgba(0, 0, 0, 0.35), inset 0 1px 0 rgba(255,255,255,0.06);
    cursor: pointer; transition: transform .08s, border-color .12s, box-shadow .12s, background .12s;
  }
  .btn-dir svg { width: 28px; height: 28px; fill: currentColor; }
  .btn-dir.active, .btn-dir:active {
    transform: scale(0.94);
    border-color: var(--accent);
    background: linear-gradient(160deg, #1a3352, #12233a);
    box-shadow: 0 0 22px var(--accent-glow), inset 0 1px 0 rgba(255,255,255,0.12);
    color: #fff;
  }

  .btn-stop {
    border: 1px solid #991b1b;
    background: radial-gradient(circle at top, #ef4444, #b91c1c);
    color: #fff;
    border-radius: 50%;
    display: flex; flex-direction: column; align-items: center; justify-content: center;
    gap: 2px;
    font-size: 0.78rem; font-weight: 800; letter-spacing: 0.8px;
    box-shadow: 0 8px 24px var(--red-glow), inset 0 2px 4px rgba(255,255,255,0.22);
    cursor: pointer; transition: transform .08s, filter .12s;
  }
  .btn-stop:active { transform: scale(0.92); filter: brightness(1.1); }
  .btn-stop svg { width: 22px; height: 22px; fill: currentColor; }

  .up    { grid-column: 2; grid-row: 1; }
  .left  { grid-column: 1; grid-row: 2; }
  .stop  { grid-column: 2; grid-row: 2; }
  .right { grid-column: 3; grid-row: 2; }
  .down  { grid-column: 2; grid-row: 3; }

  .controls { display: grid; grid-template-columns: repeat(3, 1fr); gap: 8px; }
  .pill-btn {
    background: var(--panel); border: 1px solid var(--panel-border);
    color: var(--text); border-radius: 12px; padding: 11px 8px;
    font-size: 0.74rem; font-weight: 700; letter-spacing: 0.3px;
    cursor: pointer; text-align: center; transition: border-color .15s, background .15s;
  }
  .pill-btn.on { border-color: #166534; background: #0b2919; color: #86efac; }
  .pill-btn.warn { border-color: #991b1b; background: #2d0e12; color: #fca5a5; }
  .pill-btn:active { transform: scale(0.96); }

  /* Configuration View */
  #cfgView { gap: 10px; }
  .cfg-scroll {
    flex: 1; overflow-y: auto;
    background: var(--panel); border: 1px solid var(--panel-border);
    border-radius: 14px; padding: 12px 14px;
  }
  .sec-title {
    font-size: 0.7rem; font-weight: 700; text-transform: uppercase;
    letter-spacing: 0.8px; color: var(--muted); margin: 10px 0 7px;
  }
  .sec-title:first-child { margin-top: 2px; }
  .cfg-row {
    display: grid; grid-template-columns: 80px 36px 1fr 36px; gap: 7px;
    align-items: center; margin-bottom: 8px;
  }
  .cfg-label { font-size: 0.8rem; font-weight: 700; color: var(--accent); }
  .step-btn {
    height: 36px; border-radius: 9px; border: 1px solid #293956;
    background: #182336; color: var(--text); font-size: 1.05rem; font-weight: 700; cursor: pointer;
  }
  .step-btn:active { background: #23334d; }
  .cfg-input {
    width: 100%; height: 36px; border-radius: 9px;
    border: 1px solid #293956; background: #0a0f1a; color: var(--text);
    text-align: center; font-size: 0.9rem; font-weight: 700; font-variant-numeric: tabular-nums;
  }
  .cfg-actions {
    display: flex; align-items: center; justify-content: space-between; gap: 10px;
  }
  .cfg-status { font-size: 0.78rem; font-weight: 700; color: var(--green); min-width: 68px; text-align: center; }
  .apply-btn {
    flex: 1; height: 44px; border-radius: 12px; border: 1px solid #0284c7;
    background: linear-gradient(160deg, #0ea5e9, #0369a1);
    color: #fff; font-size: 0.88rem; font-weight: 700; letter-spacing: 0.4px; cursor: pointer;
  }
  .apply-btn:active { transform: scale(0.97); }
</style>
</head>
<body>
<div class="app">
  <header>
    <div class="brand">
      <div id="wsDot" class="dot"></div>
      <div>
        <div class="title">BaBot</div>
        <div id="wsText" class="sub">Connecting...</div>
      </div>
    </div>
    <div id="stateBadge" class="badge">INIT</div>
  </header>

  <nav class="tabs">
    <button id="tabCtrl" class="tab-btn active">Control</button>
    <button id="tabCfg" class="tab-btn">Configuration</button>
  </nav>

  <!-- Control Page -->
  <section id="ctrlView" class="view active">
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

    <div class="dpad-wrap">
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

    <div class="controls">
      <button id="holdBtn" class="pill-btn on">HOLD: ON</button>
      <button id="armBtn" class="pill-btn on">MOTORS: ON</button>
      <button id="zeroBtn" class="pill-btn">ZERO ANGLE</button>
    </div>
  </section>

  <!-- Configuration Page -->
  <section id="cfgView" class="view">
    <div class="cfg-scroll">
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

      <div class="sec-title">Drive &amp; Speed Limits</div>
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

        holdBtn.textContent = holdEnabled ? 'HOLD: ON' : 'HOLD: OFF';
        holdBtn.className = 'pill-btn ' + (holdEnabled ? 'on' : '');
        armBtn.textContent = motorsArmed ? 'MOTORS: ON' : 'MOTORS: OFF';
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
