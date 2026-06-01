// dashboard_v5.h
// PiezoRail Receiver v5.0 — Dashboard HTML
// Place in same folder as PiezoRail_Receiver_v5.ino

#pragma once

const char DASHBOARD_HTML[] PROGMEM = R"PIEZODASH(
<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>PiezoRail v5</title>
<script src="https://cdn.jsdelivr.net/npm/chart.js@4.4.0/dist/chart.umd.min.js"></script>
<style>
:root{--bg:#0e0f10;--card:#1a1b1e;--border:#2a2b30;--text:#e2e0d8;--muted:#555;
--teal:#1d9e75;--amber:#ef9f27;--red:#d85a30;--purple:#7f77dd;--green:#5dcaa5;
--blue:#4fa3e0;--cx:#d85a30;--cy:#1d9e75;--cz:#7f77dd}
*{box-sizing:border-box;margin:0;padding:0}
body{background:var(--bg);color:var(--text);font-family:system-ui,sans-serif;font-size:13px;-webkit-text-size-adjust:100%;
padding:env(safe-area-inset-top,0) env(safe-area-inset-right,0) env(safe-area-inset-bottom,0) env(safe-area-inset-left,0)}
.shell{max-width:1100px;margin:0 auto;padding:14px 18px max(28px,env(safe-area-inset-bottom,28px))}
.empty-state{display:none;text-align:center;padding:18px 14px;margin-bottom:10px;border:1px dashed var(--border);
border-radius:8px;color:var(--muted);font-size:12px;line-height:1.45}
.empty-state.on{display:block}
.hdr{display:flex;align-items:center;gap:8px;margin-bottom:10px;flex-wrap:wrap}
.node-row{display:flex;align-items:center;gap:10px;margin-bottom:12px;flex-wrap:wrap}
.node-select{min-height:40px;min-width:140px;padding:8px 12px;border-radius:8px;border:1px solid var(--border);
background:var(--card);color:var(--text);font-size:14px;touch-action:manipulation}
.dot.cloudon{background:var(--green)}
.dot.cloudoff{background:var(--muted)}
.hdr h1{font-size:11px;font-weight:600;letter-spacing:.08em;color:var(--teal);flex:1}
.dot{width:8px;height:8px;border-radius:50%;background:var(--muted);flex-shrink:0}
.dot.on{background:var(--teal);animation:pulse 1.4s infinite}
.dot.mqon{background:var(--blue)}
.dot.mqoff{background:var(--muted)}
@keyframes pulse{0%,100%{opacity:1}50%{opacity:.35}}
.badge{font-size:9px;padding:2px 6px;border-radius:10px;border:1px solid var(--border);color:var(--muted)}
.badge.ok{border-color:var(--blue);color:var(--blue)}
.grid{display:grid;gap:8px;margin-bottom:8px}
.g2{grid-template-columns:repeat(2,1fr)}
.g4{grid-template-columns:repeat(4,1fr)}
.card{background:var(--card);border:1px solid var(--border);border-radius:8px;padding:10px}
.full{grid-column:1/-1}
.lbl{font-size:9px;color:var(--muted);text-transform:uppercase;letter-spacing:.06em;margin-bottom:3px}
.big{font-size:22px;font-weight:500;font-variant-numeric:tabular-nums}
.unit{font-size:10px;color:var(--muted);margin-left:2px}
.bar-w{height:4px;background:var(--border);border-radius:3px;margin-top:5px;overflow:hidden}
.bar{height:100%;border-radius:3px;transition:width .3s,background .3s}
.sens-hdr{display:flex;align-items:center;gap:6px;margin-bottom:6px}
.sens-title{font-size:9px;color:var(--muted);text-transform:uppercase;letter-spacing:.06em;flex:1}
.sdot{width:6px;height:6px;border-radius:50%;background:var(--muted)}
.sdot.ok{background:var(--teal)}
.sdot.err{background:var(--red)}
.chips{display:flex;gap:5px;flex-wrap:wrap}
.chip{flex:1;min-width:60px;background:#111;border:1px solid var(--border);border-radius:5px;
padding:5px;text-align:center}
.chip .ca{font-size:8px;color:var(--muted);margin-bottom:1px}
.chip .cv{font-size:13px;font-weight:500;font-variant-numeric:tabular-nums}
.chip .cu{font-size:8px;color:var(--muted)}
.chip.cx{border-color:#3a2018}
.chip.cy{border-color:#0e2e23}
.chip.cz{border-color:#1a1a40}
.anom{display:none;background:#2a1007;border:1px solid var(--red);border-radius:8px;
padding:8px 12px;margin-bottom:8px;font-size:11px;color:var(--red)}
.anom.on{display:block}
.abits{display:flex;gap:5px;margin-top:4px;flex-wrap:wrap}
.abit{font-size:9px;padding:2px 6px;border-radius:8px;background:#111;
border:1px solid var(--border);color:var(--muted)}
.abit.hi{border-color:var(--red);color:var(--red)}
.ctabs{display:flex;gap:4px;margin-bottom:6px;flex-wrap:wrap}
.ctab{font-size:9px;padding:4px 10px;border-radius:5px;border:1px solid var(--border);
background:#111;color:var(--muted);cursor:pointer;letter-spacing:.04em;text-transform:uppercase}
.ctab.active{border-color:var(--teal);color:var(--teal);background:#0d1e18}
.cpanel{position:relative;height:160px;display:none}
.cpanel.show{display:block}
.stats-row{display:flex;gap:10px;font-size:10px;color:var(--muted);flex-wrap:wrap}
.sdot2{width:5px;height:5px;border-radius:50%;display:inline-block;margin-right:2px}
.green{background:var(--teal)}.ored{background:var(--red)}
.sd-r{display:flex;justify-content:space-between;align-items:center;margin-bottom:3px}
.sd-l{font-size:9px;color:var(--muted);text-transform:uppercase}
.sd-v{font-size:12px;font-weight:500;color:var(--green)}
.sd-e{color:var(--red)}
.dl{display:inline-block;margin:5px 4px 0 0;padding:3px 8px;border-radius:4px;
border:1px solid var(--green);color:var(--green);font-size:9px;text-decoration:none}
.dl:hover{background:rgba(93,202,165,.1)}
.footer{display:flex;gap:8px;font-size:9px;color:var(--muted);flex-wrap:wrap;
margin-top:8px;padding-top:8px;border-top:1px solid var(--border)}
.footer b{color:var(--text)}
canvas{width:100%!important;height:100%!important}
@media(max-width:480px){
.shell{padding:10px 12px 22px}
.g4{grid-template-columns:repeat(2,1fr)}
.ctab{padding:8px 12px;min-height:40px}
.big{font-size:18px}
.cpanel{height:140px}
}
</style>
</head>
<body>
<div class="shell">
<div class="hdr">
  <div id="liveDot" class="dot"></div>
  <h1>PIEZORAIL v5 &middot; N16R8</h1>
  <span style="font-size:10px;color:var(--muted)" id="stxt">Connecting...</span>
  <div id="mqttDot" class="dot mqoff" title="MQTT"></div>
  <span id="mqttTxt" class="badge">MQTT offline</span>
  <div id="cloudDot" class="dot cloudoff" title="Cloud HTTPS"></div>
  <span id="cloudTxt" class="badge">Cloud offline</span>
  <span id="nodeBadge" class="badge">Node --</span>
</div>
<div class="node-row">
  <span class="lbl" style="margin:0">Monitor node</span>
  <select id="nodeSelect" class="node-select" aria-label="Select node">
    <option value="">— waiting —</option>
  </select>
  <span id="nodeCount" class="badge">0 nodes</span>
</div>

<div id="emptyState" class="empty-state on">Waiting for telemetry from a rail node. Power the transmitter or check ESP-NOW channel/MAC.</div>

<div id="anomDiv" class="anom">
  <strong>!! ANOMALY</strong> &mdash; <span id="anomWhy"></span>
  <div class="abits">
    <span id="b0" class="abit">vibration</span>
    <span id="b1" class="abit">shock</span>
    <span id="b2" class="abit">thermal</span>
    <span id="b3" class="abit">vcap-low</span>
  </div>
</div>

<div class="grid g4" style="margin-bottom:8px">
  <div class="card">
    <div class="lbl">DS18B20 Temp</div>
    <div class="big" id="vTemp">&mdash;<span class="unit">&deg;C</span></div>
    <div class="bar-w"><div class="bar" id="tmpBar" style="background:var(--amber);width:0%"></div></div>
  </div>
  <div class="card">
    <div class="lbl">Supercap V</div>
    <div class="big" id="vVcap">&mdash;<span class="unit">V</span></div>
    <div class="bar-w"><div class="bar" id="vcapBar" style="background:var(--blue);width:0%"></div></div>
  </div>
  <div class="card">
    <div class="lbl">RSSI</div>
    <div class="big" id="vRssi">&mdash;<span class="unit">dBm</span></div>
  </div>
  <div class="card">
    <div class="lbl">Pkt Loss</div>
    <div class="big" id="vLoss">0.0<span class="unit">%</span></div>
  </div>
</div>

<div class="card" style="margin-bottom:8px">
  <div class="sens-hdr">
    <div id="mpuDot" class="sdot"></div>
    <div class="sens-title">MPU6050 &mdash; Accelerometer &amp; Gyroscope</div>
    <span style="font-size:9px;color:var(--muted)" id="mpuAmp">|a|: &mdash; g</span>
  </div>
  <div class="chips">
    <div class="chip cx"><div class="ca">aX</div><div class="cv" id="ax_m">&mdash;</div><div class="cu">g</div></div>
    <div class="chip cy"><div class="ca">aY</div><div class="cv" id="ay_m">&mdash;</div><div class="cu">g</div></div>
    <div class="chip cz"><div class="ca">aZ</div><div class="cv" id="az_m">&mdash;</div><div class="cu">g</div></div>
    <div class="chip cx" style="border-color:#3a1838"><div class="ca">gX</div><div class="cv" id="gx">&mdash;</div><div class="cu">&deg;/s</div></div>
    <div class="chip cy" style="border-color:#1a2e10"><div class="ca">gY</div><div class="cv" id="gy">&mdash;</div><div class="cu">&deg;/s</div></div>
    <div class="chip cz"><div class="ca">gZ</div><div class="cv" id="gz">&mdash;</div><div class="cu">&deg;/s</div></div>
  </div>
</div>

<div class="card" style="margin-bottom:8px">
  <div class="sens-hdr">
    <div id="adxlDot" class="sdot"></div>
    <div class="sens-title">ADXL345 &mdash; High-resolution Accelerometer</div>
    <span style="font-size:9px;color:var(--muted)" id="adxlAmp">|a|: &mdash; g</span>
  </div>
  <div class="chips">
    <div class="chip cx"><div class="ca">aX</div><div class="cv" id="ax_a">&mdash;</div><div class="cu">g</div></div>
    <div class="chip cy"><div class="ca">aY</div><div class="cv" id="ay_a">&mdash;</div><div class="cu">g</div></div>
    <div class="chip cz"><div class="ca">aZ</div><div class="cv" id="az_a">&mdash;</div><div class="cu">g</div></div>
  </div>
</div>

<div class="card" style="margin-bottom:8px">
  <div class="ctabs">
    <button class="ctab active" onclick="showTab(0)">DS18B20 Temp</button>
    <button class="ctab" onclick="showTab(1)">ADXL345 XYZ</button>
    <button class="ctab" onclick="showTab(2)">MPU Accel XYZ</button>
    <button class="ctab" onclick="showTab(3)">MPU Gyro XYZ</button>
  </div>
  <div id="cp0" class="cpanel show"><canvas id="cTemp"></canvas></div>
  <div id="cp1" class="cpanel"><canvas id="cAdxl"></canvas></div>
  <div id="cp2" class="cpanel"><canvas id="cMpuA"></canvas></div>
  <div id="cp3" class="cpanel"><canvas id="cMpuG"></canvas></div>
</div>

<div class="grid g2">
  <div class="card" style="background:#0a1a0e;border-color:var(--green)">
    <div class="lbl" style="color:var(--green);margin-bottom:6px">microSD &middot; Data Logger</div>
    <div class="sd-r"><span class="sd-l">Status</span><span class="sd-v" id="sdStatus">&mdash;</span></div>
    <div class="sd-r"><span class="sd-l">File</span><span style="font-size:9px;color:var(--green);font-family:monospace" id="sdFile">&mdash;</span></div>
    <div class="sd-r"><span class="sd-l">Rows</span><span class="sd-v" id="sdRows">0</span></div>
    <div class="sd-r"><span class="sd-l">Anomalies</span><span class="sd-v" id="sdAnomCnt">0</span></div>
    <div class="sd-r"><span class="sd-l">Used</span><span style="font-size:10px;color:var(--muted)" id="sdUsed">&mdash;</span></div>
    <div>
      <a class="dl" href="/download/log">&#11015; log.csv</a>
      <a class="dl" href="/download/anomaly">&#11015; anomaly.csv</a>
    </div>
  </div>
  <div class="card">
    <div class="lbl" style="margin-bottom:6px">Packet Stats</div>
    <div class="stats-row" style="margin-bottom:5px">
      <span><span class="sdot2 green"></span>Recv: <b id="vPkts">0</b></span>
      <span><span class="sdot2 ored"></span>Lost: <b id="vLost">0</b></span>
    </div>
    <div class="stats-row" style="margin-bottom:5px">
      <span>RSSI: <b id="vRssi2">&mdash;</b></span>
      <span>Ch: <b id="vChan">&mdash;</b></span>
    </div>
    <div class="stats-row" style="color:var(--green)">
      PSRAM: <b id="vPsram">&mdash;</b> &middot; Hist: <b id="vHist">&mdash;</b>
    </div>
  </div>
</div>

<div class="footer">
  <span>Node: <b id="fNode">&mdash;</b></span>
  <span>Boot: <b id="fBoot">&mdash;</b></span>
  <span>Sensors: <b id="fStatus">&mdash;</b></span>
  <span>WiFi ch: <b id="fChan">&mdash;</b></span>
  <span>Uptime: <b id="fTs">&mdash;</b></span>
  <span>Updated: <b id="fUpdated">&mdash;</b></span>
</div>
</div>

<script>
// ── Chart factory ─────────────────────────────────────────────────
function mkChart(id, datasets, yMin, yMax, yLabel) {
  return new Chart(document.getElementById(id).getContext('2d'), {
    type: 'line',
    data: { labels: [], datasets: datasets },
    options: {
      animation: false, responsive: true, maintainAspectRatio: false,
      scales: {
        x: { display: false },
        y: {
          min: yMin, max: yMax,
          ticks: { color: '#444', font: { size: 8 }, maxTicksLimit: 5 },
          grid: { color: '#1a1b1e' },
          title: { display: !!yLabel, text: yLabel, color: '#444', font: { size: 8 } }
        }
      },
      plugins: {
        legend: {
          display: true,
          position: 'top',
          labels: { color: '#666', font: { size: 9 }, boxWidth: 10, padding: 6 }
        }
      }
    }
  });
}

function ds(label, color, dash) {
  return {
    label: label, data: [], borderColor: color,
    borderWidth: 1.4, pointRadius: 0, tension: 0.3, fill: false,
    borderDash: dash || []
  };
}

const ctTemp = mkChart('cTemp',
  [ds('DS18B20 °C','#ef9f27')], 0, 100, '°C');

const ctAdxl = mkChart('cAdxl',
  [ds('X','#d85a30'), ds('Y','#1d9e75'), ds('Z','#7f77dd')],
  null, null, 'g');

const ctMpuA = mkChart('cMpuA',
  [ds('X','#d85a30'), ds('Y','#1d9e75'), ds('Z','#7f77dd')],
  -2.2, 2.2, 'g');

const ctMpuG = mkChart('cMpuG',
  [ds('X','#d85a30'), ds('Y','#1d9e75'), ds('Z','#7f77dd')],
  -260, 260, '°/s');

const allCharts = [ctTemp, ctAdxl, ctMpuA, ctMpuG];
let activeTab = 0;
const nodes = {};
let selectedNode = null;

function emptyHist() {
  return { temp:[], ax_m:[], ay_m:[], az_m:[], gx:[], gy:[], gz:[],
    ax_a:[], ay_a:[], az_a:[], last:null, seen:0 };
}
function ensureNode(id) {
  const k = String(id);
  if (!nodes[k]) nodes[k] = emptyHist();
  return nodes[k];
}
function padNode(id) { return String(id).padStart(4,'0'); }

function clearCharts() {
  allCharts.forEach(ch => {
    ch.data.labels = [];
    ch.data.datasets.forEach(d => { d.data = []; });
    ch.update('none');
  });
}

function rebuildChartsFromNode() {
  clearCharts();
  if (!selectedNode || !nodes[selectedNode]) return;
  const h = nodes[selectedNode];
  const n = h.temp.length;
  for (let i = 0; i < n; i++) {
    push(ctTemp,  [h.temp[i] <= -98 ? null : h.temp[i]]);
    push(ctAdxl,  [h.ax_a[i], h.ay_a[i], h.az_a[i]]);
    push(ctMpuA,  [h.ax_m[i], h.ay_m[i], h.az_m[i]]);
    push(ctMpuG,  [h.gx[i], h.gy[i], h.gz[i]]);
  }
}

function refreshEmptyState() {
  const on = !selectedNode || !nodes[selectedNode] || !nodes[selectedNode].last;
  const el = document.getElementById('emptyState');
  if (el) el.classList.toggle('on', on);
}

function updateNodeSelect() {
  const sel = document.getElementById('nodeSelect');
  const ids = Object.keys(nodes).sort((a,b) => Number(a) - Number(b));
  tx('nodeCount', ids.length + (ids.length === 1 ? ' node' : ' nodes'));
  const cur = selectedNode || '';
  sel.innerHTML = ids.length
    ? ids.map(id => `<option value="${id}"${id===cur?' selected':''}>Node ${padNode(id)}</option>`).join('')
    : '<option value="">— waiting —</option>';
  refreshEmptyState();
}

function selectNode(id) {
  if (!id || !nodes[id]) {
    selectedNode = null;
    refreshEmptyState();
    return;
  }
  selectedNode = id;
  rebuildChartsFromNode();
  if (nodes[id].last) applyTelemetry(nodes[id].last);
  tx('nodeBadge', 'Node '+padNode(id));
  refreshEmptyState();
}

function pushNodeHist(h, d) {
  const temp = parseFloat(d.temp);
  h.temp.push(temp);
  h.ax_m.push(parseFloat(d.ax_m)); h.ay_m.push(parseFloat(d.ay_m)); h.az_m.push(parseFloat(d.az_m));
  h.gx.push(parseFloat(d.gx)); h.gy.push(parseFloat(d.gy)); h.gz.push(parseFloat(d.gz));
  h.ax_a.push(parseFloat(d.ax_a)); h.ay_a.push(parseFloat(d.ay_a)); h.az_a.push(parseFloat(d.az_a));
  const trim = arr => { while (arr.length > MAX_PTS) arr.shift(); };
  ['temp','ax_m','ay_m','az_m','gx','gy','gz','ax_a','ay_a','az_a'].forEach(k => trim(h[k]));
  h.seen++;
}

// ── Tab switching ─────────────────────────────────────────────────
function showTab(i) {
  document.querySelectorAll('.ctab').forEach((t,j)=>t.classList.toggle('active',j===i));
  document.querySelectorAll('.cpanel').forEach((p,j)=>{
    p.classList.toggle('show', j===i);
    p.style.display = j===i ? 'block' : 'none';
  });
  allCharts[i].resize();
  activeTab = i;
}
// Init display state
document.querySelectorAll('.cpanel').forEach((p,j)=>{
  p.style.display = j===0 ? 'block' : 'none';
});

// ── Chart push helper ─────────────────────────────────────────────
const MAX_PTS = 80;
function push(chart, vals) {
  chart.data.labels.push('');
  vals.forEach((v,i)=>{
    chart.data.datasets[i].data.push(v !== null ? v : null);
  });
  if (chart.data.labels.length > MAX_PTS) {
    chart.data.labels.shift();
    chart.data.datasets.forEach(d=>d.data.shift());
  }
  chart.update('none');
}

// ── DOM helpers ───────────────────────────────────────────────────
function tx(id, val) {
  const el = document.getElementById(id);
  if (el) el.textContent = val;
}
function setBar(id, pct, color) {
  const el = document.getElementById(id);
  if (!el) return;
  el.style.width = Math.min(Math.max(pct,0),100)+'%';
  if (color) el.style.background = color;
}

// ── WebSocket ─────────────────────────────────────────────────────
let ws, lastPkt = 0;

function connect() {
  ws = new WebSocket('ws://'+location.hostname+'/ws');

  ws.onopen = () => {
    document.getElementById('liveDot').className = 'dot on';
    tx('stxt','Connected');
    fetch('/history').then(r=>r.json()).then(loadHistory).catch(()=>{});
    fetch('/sdstats').then(r=>r.json()).then(updateSD).catch(()=>{});
    fetch('/channel').then(r=>r.json()).then(j=>{
      tx('vChan', j.ch || '--');
      tx('fChan', j.ch || '--');
    }).catch(()=>{});
  };

  ws.onclose = () => {
    document.getElementById('liveDot').className = 'dot';
    tx('stxt','Reconnecting...');
    setTimeout(connect, 2000);
  };

  ws.onmessage = e => {
    let d;
    try { d = JSON.parse(e.data); } catch { return; }
    if (d.type === 'welcome') return;
    if (d.type === 'telemetry' && d.node !== undefined) {
      d = d;
    } else if (d.type === 'sensorData' && d.payload) {
      const p = d.payload;
      d = {
        node: p.node_id, boot: p.boot_count,
        ax_m: p.accel_mpu_g?.x, ay_m: p.accel_mpu_g?.y, az_m: p.accel_mpu_g?.z,
        gx: p.gyro_mpu_dps?.x, gy: p.gyro_mpu_dps?.y, gz: p.gyro_mpu_dps?.z,
        ax_a: p.accel_adxl_g?.x, ay_a: p.accel_adxl_g?.y, az_a: p.accel_adxl_g?.z,
        temp: p.temp_c, vcap: p.vcap_v, amp_m: p.amp_mpu_g, amp_a: p.amp_adxl_g,
        anom: p.anom, abits: p.abits, why: p.why, status: p.status
      };
    }
    if (d.node === undefined) return;
    lastPkt = Date.now();
    const id = String(d.node);
    const h = ensureNode(id);
    h.last = d;
    pushNodeHist(h, d);
    if (selectedNode === null) selectedNode = id;
    updateNodeSelect();
    if (id === selectedNode) {
      applyTelemetry(d);
      push(ctTemp,  [parseFloat(d.temp) <= -98 ? null : parseFloat(d.temp)]);
      push(ctAdxl,  [d.ax_a, d.ay_a, d.az_a]);
      push(ctMpuA,  [d.ax_m, d.ay_m, d.az_m]);
      push(ctMpuG,  [d.gx, d.gy, d.gz]);
    }
  };
}

document.getElementById('nodeSelect').addEventListener('change', e => selectNode(e.target.value));

function applyTelemetry(d) {
  refreshEmptyState();
  tx('nodeBadge', 'Node '+padNode(d.node));
  tx('fNode', padNode(d.node));
  tx('fBoot', d.boot||'--');
  tx('fTs', d.ts ? (Math.floor(d.ts/1000)+'s') : '--');
  tx('fUpdated', new Date().toLocaleTimeString());

  const st = d.status || 0;
  document.getElementById('mpuDot').className  = 'sdot '+(st&1?'ok':'err');
  document.getElementById('adxlDot').className = 'sdot '+(st&2?'ok':'err');
  tx('fStatus',
    (st&1?'MPU':'mpuX')+' '+(st&2?'ADXL':'adxlX')+' '+(st&4?'DS18':'ds18X'));

  const temp = parseFloat(d.temp);
  tx('vTemp', temp <= -98 ? 'N/A' : temp.toFixed(1));
  setBar('tmpBar', temp <= -98 ? 0 : temp/100*100,
         temp>=75 ? '#d85a30' : temp>=60 ? '#ef9f27' : '#1d9e75');

  const vcap = parseFloat(d.vcap);
  tx('vVcap', isNaN(vcap) ? '—' : vcap.toFixed(2));
  setBar('vcapBar', isNaN(vcap) ? 0 : vcap/5.0*100,
         vcap < 2.2 ? '#d85a30' : vcap < 3.0 ? '#ef9f27' : '#4fa3e0');

  tx('vRssi',  d.rssi ?? '—');
  tx('vRssi2', (d.rssi != null) ? d.rssi+'dBm' : '—');
  const total = (d.pkts||0) + (d.lost||0);
  tx('vLoss', total>0 ? (d.lost/total*100).toFixed(1) : '0.0');
  tx('vPkts', d.pkts||0);
  tx('vLost', d.lost||0);
  tx('vPsram', d.psram_kb ? d.psram_kb+'KB' : '—');
  tx('vHist',  d.hist_len||'—');

  const am = parseFloat(d.amp_m||0);
  tx('ax_m',  parseFloat(d.ax_m).toFixed(3));
  tx('ay_m',  parseFloat(d.ay_m).toFixed(3));
  tx('az_m',  parseFloat(d.az_m).toFixed(3));
  tx('gx',    parseFloat(d.gx).toFixed(1));
  tx('gy',    parseFloat(d.gy).toFixed(1));
  tx('gz',    parseFloat(d.gz).toFixed(1));
  tx('mpuAmp','|a|: '+am.toFixed(3)+' g');

  const aa = parseFloat(d.amp_a||0);
  tx('ax_a',   parseFloat(d.ax_a).toFixed(3));
  tx('ay_a',   parseFloat(d.ay_a).toFixed(3));
  tx('az_a',   parseFloat(d.az_a).toFixed(3));
  tx('adxlAmp','|a|: '+aa.toFixed(3)+' g');

  document.getElementById('anomDiv').className = 'anom'+(d.anom?' on':'');
  tx('anomWhy', d.why||'');
  const bits = d.abits||0;
  ['b0','b1','b2','b3'].forEach((id,i)=>{
    document.getElementById(id).className = 'abit'+(bits&(1<<i)?' hi':'');
  });

  document.getElementById('mqttDot').className = 'dot '+(d.mqtt_ok?'mqon':'mqoff');
  tx('mqttTxt', d.mqtt_ok ? 'MQTT online' : 'MQTT offline');
  document.getElementById('mqttTxt').className = 'badge'+(d.mqtt_ok?' ok':'');

  document.getElementById('cloudDot').className = 'dot '+(d.cloud_ok?'cloudon':'cloudoff');
  tx('cloudTxt', d.cloud_ok ? 'Cloud online' : 'Cloud offline');
  document.getElementById('cloudTxt').className = 'badge'+(d.cloud_ok?' ok':'');

  if (d.sd_ok !== undefined) {
    tx('sdStatus', d.sd_ok ? 'Ready' : 'No card');
    document.getElementById('sdStatus').className = 'sd-v'+(d.sd_ok?'':' sd-e');
    tx('sdRows',    d.logged||0);
    tx('sdAnomCnt', d.anom_cnt||0);
  }
}

// ── History load (on connect) ─────────────────────────────────────
function loadHistory(h) {
  if (!selectedNode) selectedNode = 'local';
  const node = ensureNode(selectedNode);
  const n = h.temp ? h.temp.length : 0;
  for (let i = 0; i < n; i++) {
    node.temp.push(h.temp[i]);
    node.ax_m.push(h.ax_m[i]); node.ay_m.push(h.ay_m[i]); node.az_m.push(h.az_m[i]);
    node.gx.push(h.gx[i]); node.gy.push(h.gy[i]); node.gz.push(h.gz[i]);
    node.ax_a.push(h.ax_a[i]); node.ay_a.push(h.ay_a[i]); node.az_a.push(h.az_a[i]);
  }
  rebuildChartsFromNode();
  updateNodeSelect();
}

// ── SD stats fetch ────────────────────────────────────────────────
function updateSD(s) {
  tx('sdStatus',  s.ready ? 'Ready' : 'No card');
  document.getElementById('sdStatus').className = 'sd-v'+(s.ready?'':' sd-e');
  tx('sdFile',    s.log_file||'--');
  tx('sdRows',    s.logged||0);
  tx('sdAnomCnt', s.anomalies||0);
  tx('sdUsed',    (s.used_mb||0)+'MB / '+(s.card_mb||0)+'MB');
  if (s.psram_kb) tx('vPsram', s.psram_kb+'KB');
  if (s.hist_max) tx('vHist',  'max '+s.hist_max);
}

connect();
</script>
</body>
</html>
)PIEZODASH";
