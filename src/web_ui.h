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
    --amber: #f59e0b;
  }
  * { box-sizing: border-box; -webkit-tap-highlight-color: transparent; user-select: none; }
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
    padding: 14px 16px 18px;
    display: flex; flex-direction: column; justify-content: space-between; gap: 12px;
  }
  header {
    display: flex; align-items: center; justify-content: space-between;
    background: var(--panel); border: 1px solid var(--panel-border);
    border-radius: 14px; padding: 10px 14px;
  }
  .brand { display: flex; align-items: center; gap: 10px; }
  .dot {
    width: 10px; height: 10px; border-radius: 50%;
    background: var(--red); box-shadow: 0 0 10px var(--red);
    transition: background .2s, box-shadow .2s;
  }
  .dot.ok { background: var(--green); box-shadow: 0 0 10px var(--green); }
  .title { font-weight: 700; font-size: 1rem; letter-spacing: 0.4px; }
  .sub { font-size: 0.72rem; color: var(--muted); }
  .badge {
    font-size: 0.72rem; font-weight: 700; letter-spacing: 0.6px;
    padding: 4px 10px; border-radius: 999px;
    background: #1b263b; color: var(--accent); border: 1px solid #293956;
  }
  .badge.fallen { color: #fecaca; background: #450a0a; border-color: #7f1d1d; }
  .badge.hold { color: #bbf7d0; background: #052e16; border-color: #166534; }
  .badge.move { color: #fde68a; background: #451a03; border-color: #92400e; }

  .stats {
    display: grid; grid-template-columns: repeat(3, 1fr); gap: 8px;
  }
  .stat {
    background: var(--panel); border: 1px solid var(--panel-border);
    border-radius: 12px; padding: 8px 10px; text-align: center;
  }
  .stat-label { font-size: 0.68rem; color: var(--muted); text-transform: uppercase; letter-spacing: 0.6px; }
  .stat-val { font-size: 1.05rem; font-weight: 700; font-variant-numeric: tabular-nums; margin-top: 2px; }

  .dpad-wrap {
    flex: 1; display: flex; align-items: center; justify-content: center;
  }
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

  .controls {
    display: grid; grid-template-columns: repeat(3, 1fr); gap: 8px;
  }
  .pill-btn {
    background: var(--panel); border: 1px solid var(--panel-border);
    color: var(--text); border-radius: 12px; padding: 11px 8px;
    font-size: 0.74rem; font-weight: 700; letter-spacing: 0.3px;
    cursor: pointer; text-align: center; transition: border-color .15s, background .15s;
  }
  .pill-btn.on { border-color: #166534; background: #0b2919; color: #86efac; }
  .pill-btn.warn { border-color: #991b1b; background: #2d0e12; color: #fca5a5; }
  .pill-btn:active { transform: scale(0.96); }
</style>
</head>
<body>
<div class="app">
  <header>
    <div class="brand">
      <div id="wsDot" class="dot"></div>
      <div>
        <div class="title">BaBot Controller</div>
        <div id="wsText" class="sub">Connecting...</div>
      </div>
    </div>
    <div id="stateBadge" class="badge">INIT</div>
  </header>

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
</div>

<script>
(() => {
  let ws = null;
  let activeCmd = null;
  let hbTimer = null;
  let holdEnabled = true;
  let motorsArmed = true;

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

  function send(msg) {
    if (ws && ws.readyState === WebSocket.OPEN) {
      ws.send(msg);
    }
  }

  function connect() {
    ws = new WebSocket(`ws://${location.hostname}:81/`);
    ws.onopen = () => {
      wsDot.classList.add('ok');
      wsText.textContent = 'Connected (Wi-Fi)';
    };
    ws.onclose = () => {
      wsDot.classList.remove('ok');
      wsText.textContent = 'Reconnecting...';
      stopDrive();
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

  window.addEventListener('keydown', e => {
    if (e.repeat) return;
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
