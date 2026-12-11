<?php
// =====================================================================
// Bin simulator (login required). Two parts:
//  1. Real bin test: makes the ESP32 act as if it saw a fire (buzzer ON, lid
//     locked) or a gas leak (fan ON), so the circuit reacts too
//     (api/test_cmd.php). The fire ball drops only if the box is ticked.
//  2. Virtual bin: sends fake readings from the browser to the REAL
//     api/ingest.php, exactly like the ESP32 would - no hardware needed.
//     Only for DEMO bins: fake readings on a real bin would mix with the
//     ESP32's (that once turned a gas test into a false fire alarm).
// =====================================================================

require __DIR__ . '/../lib/auth.php';
require_login();

$bins = db_all($conn,
    'SELECT bin_id, name, device_token, empty_depth_cm, ball_space_cm, fill_pct, is_demo,
            last_temp_c, last_humidity, last_gas_raw, lid_opens
     FROM bins WHERE active = 1 ORDER BY bin_id');
$real_bins = array_values(array_filter($bins, fn($b) => !$b['is_demo']));   // real bin test
$demo_bins = array_values(array_filter($bins, fn($b) => (bool)$b['is_demo']));  // virtual bin
$sim_bins = array_map(fn($b) => [
    'bin_id' => $b['bin_id'],
    'name'   => $b['name'],
    'token'  => $b['device_token'],
    'depth'  => (float)$b['empty_depth_cm'],
    'space'  => (float)$b['ball_space_cm'],
    'fill'   => $b['fill_pct'] === null ? 20.0 : (float)$b['fill_pct'],
    // start from the bin's own latest values, so there is no sudden jump
    'temp'   => $b['last_temp_c'] === null ? 28.0 : (float)$b['last_temp_c'],
    'hum'    => $b['last_humidity'] === null ? 50.0 : (float)$b['last_humidity'],
    // clean air = well below the gas threshold (a last value above it would keep it in VAPOUR)
    'gas'    => min($b['last_gas_raw'] === null ? PHP_INT_MAX : (int)$b['last_gas_raw'],
                    (int)round(get_thresholds($conn, $b['bin_id'])['gas_raw'] * 0.25)),
    'gasLimit' => get_thresholds($conn, $b['bin_id'])['gas_raw'],
    'opens'  => (int)$b['lid_opens'],
    'full'   => get_thresholds($conn, $b['bin_id'])['full_pct'],
], $demo_bins);

$page_title = 'Smart Bin - Simulator';
$active     = 'sim';
require __DIR__ . '/../lib/header.php';
?>
<main>
  <section class="panel">
    <h2>Real bin test</h2>
    <?php if (!$real_bins): ?>
      <p class="flash err">No active real bin. Add one on the Settings page first.</p>
    <?php else: ?>
    <div class="row">
      <label>Bin
        <select id="tBin">
          <?php foreach ($real_bins as $b): ?>
            <option value="<?= e($b['bin_id']) ?>"><?= e($b['bin_id'] . ' ' . $b['name']) ?></option>
          <?php endforeach; ?>
        </select></label>
      <label>Run for
        <select id="tSeconds">
          <option value="15">15 s</option><option value="30" selected>30 s</option><option value="60">60 s</option>
        </select></label>
    </div>
    <label><input type="checkbox" id="tDrop">Drop the real fire ball in the fire test</label>
    <p>
      <button class="btn danger" data-test="FIRE">🔥 Test fire</button>
      <button class="btn warn" data-test="VAPOUR">⚠ Test gas leak</button>
      <button class="btn" data-test="STOP">■ Stop test</button>
    </p>
    <div id="tNote"></div>
    <div class="table-wrap"><table>
      <thead><tr><th>Test</th><th>Bin state</th><th>Fan</th><th>Buzzer</th><th>Lid</th><th>Fire ball</th><th>Last reading</th></tr></thead>
      <tbody><tr id="tLive"><td colspan="7" class="muted">Loading…</td></tr></tbody>
    </table></div>
    <?php endif; ?>
  </section>

  <section class="panel">
    <h2>Virtual bin <span class="chip DEMO">DEMO bins only</span></h2>
    <?php if (!$sim_bins): ?>
      <p class="flash err">The virtual bin works on demo bins only. Turn them on in
        <a href="../settings.php#demo">Settings → Demo bins</a>.</p>
    <?php else: ?>
    <p class="small muted">Fake readings for a demo bin (its automatic demo data pauses while you do this).
      Real bins are tested with the real bin test above.</p>
    <div class="row">
      <label>Bin
        <select id="bin">
          <?php foreach ($sim_bins as $i => $b): ?>
            <option value="<?= $i ?>"><?= e($b['bin_id'] . ' ' . $b['name']) ?></option>
          <?php endforeach; ?>
        </select></label>
      <label>Send every
        <select id="every">
          <option value="2">2 s</option><option value="5" selected>5 s</option><option value="10">10 s</option>
        </select></label>
      <label>Filling speed
        <select id="step">
          <option value="0.3">+0.3 %</option><option value="1" selected>+1 %</option><option value="3">+3 %</option>
        </select></label>
    </div>

    <h3 class="small muted">Scenario</h3>
    <p>
      <button class="btn primary" data-mode="normal">Normal</button>
      <button class="btn primary" data-mode="filling">Filling up</button>
      <button class="btn warn" data-mode="gas">Gas leak</button>
      <button class="btn danger" data-mode="fire">Fire</button>
      <button class="btn" data-mode="full">Bin full</button>
      <button class="btn" data-mode="fail">Sensor failure</button>
      <button class="btn" id="stop">■ Stop</button>
    </p>
    <h3 class="small muted">One-shot</h3>
    <p>
      <button class="btn" data-once="hand">Hand at the lid</button>
      <button class="btn" data-once="emptied">Bin emptied</button>
      <button class="btn" data-once="badtoken">Wrong token</button>
      <button class="btn" data-once="badvalue">Bad value (150 °C)</button>
      <button class="btn" id="backfill">Add 1 h of filling history</button>
    </p>
    <div id="backfillNote"></div>

    <div class="panel-head" style="margin-top:14px">
      <h3 style="margin:0">Now: <span id="modeName">stopped</span></h3>
      <span class="right small muted" id="simState"></span>
    </div>
    <div class="table-wrap"><table>
      <thead><tr><th>Time</th><th>Sent</th><th>HTTP</th><th>Reply</th></tr></thead>
      <tbody id="log"><tr class="empty"><td colspan="4">Nothing sent yet</td></tr></tbody>
    </table></div>
    <?php endif; ?>
  </section>
</main>

<script>
// Bins come from PHP (json_encode with HEX flags = safe inside <script>)
const BINS = <?= json_encode($sim_bins, JSON_HEX_TAG | JSON_HEX_AMP | JSON_HEX_APOS | JSON_HEX_QUOT) ?>;
const CSRF = <?= json_encode(csrf_token(), JSON_HEX_TAG | JSON_HEX_QUOT) ?>;
const INGEST = '../api/ingest.php';

let mode = null, timer = null, uptime = 3600;
// simulated sensor values per bin
const sim = BINS.map(b => ({ fill: b.fill, temp: b.temp, base: b.temp, hum: b.hum, gas: b.gas,
                                opens: b.opens, ball: 'ARMED', burning: 0 }));

function esc(v) { return String(v ?? '').replace(/[&<>"']/g, c => ({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[c])); }
function jitter(x) { return (Math.random() * 2 - 1) * x; }
function cur() { const s = document.getElementById('bin'); return s ? Number(s.value) : 0; }

// Build one reading like the ESP32 would send
function reading(kind) {
  const b = BINS[cur()], s = sim[cur()];
  let flame = false, fan = false, buzzer = false, state = 'NORMAL';
  // normal values = the bin's own latest values, so nothing jumps
  let temp = s.base + jitter(0.2), gas = Math.max(0, Math.round(s.gas + jitter(Math.min(20, s.gas * 0.1)))), hum = s.hum + jitter(1);

  if (kind === 'filling') s.fill = Math.min(100, s.fill + Number(document.getElementById('step').value));
  // gas leak: clearly above this bin's threshold, whatever it is set to
  if (kind === 'gas')  { gas = Math.min(4095, Math.round(Math.max(b.gasLimit * 1.4, b.gasLimit + 150) + jitter(30))); state = 'VAPOUR'; fan = true; }
  if (kind === 'fire') { s.temp = Math.min(68, s.temp + 4); temp = s.temp; flame = true; buzzer = true; state = 'FIRE'; }
  else s.temp = s.base;
  if (kind === 'full') s.fill = Math.max(s.fill, 97);
  if (kind === 'hand') s.opens++;

  const fill = Math.max(0, s.fill + jitter(0.3));
  let distance = Math.round((b.depth - (b.depth - b.space) * fill / 100) * 10) / 10;
  // lid and fire ball, like firmware 1.3.0 (the ball drops on the 2nd fire reading)
  s.burning = kind === 'fire' ? s.burning + 1 : 0;
  if (s.burning >= 2) s.ball = 'RELEASED';
  if (kind === 'normal') s.ball = 'ARMED';
  const isFull = s.fill >= b.full;
  const lid = kind === 'fire' ? 'LOCKED_FIRE' : isFull ? 'LOCKED_FULL' : kind === 'hand' ? 'OPEN_HAND' : 'CLOSED';
  if (kind === 'fail') { distance = null; temp = null; hum = null; }

  uptime += Number(document.getElementById('every').value);
  return {
    bin_id: b.bin_id, token: b.token,
    distance_cm: distance,
    gas_raw: gas, flame,
    temp_c: temp === null ? null : Math.round(temp * 10) / 10,
    humidity: hum === null ? null : Math.round(hum * 10) / 10,
    state, fan, buzzer, lid, ball: s.ball, hand_cm: kind === 'hand' ? 12 : -1, lid_opens: s.opens,
    uptime_s: uptime, rssi: -55 - Math.round(Math.random() * 10), fw: 'sim-1.3'
  };
}

async function send(body, label) {
  let code = 0, text = '';
  try {
    const res = await fetch(INGEST, { method: 'POST', headers: { 'Content-Type': 'application/json' },
                                      body: JSON.stringify(body) });
    code = res.status; text = await res.text();
  } catch (e) { text = 'network error: ' + e.message; }
  const log = document.getElementById('log');
  if (log.querySelector('.empty')) log.innerHTML = '';
  const short = `${label}: fill ${body.distance_cm === null ? 'null' : sim[cur()].fill.toFixed(1) + '%'}, `
              + `temp ${body.temp_c}, gas ${body.gas_raw}, ${body.state}, lid ${body.lid}, ball ${body.ball}`;
  const color = code === 200 ? 'var(--ok)' : 'var(--fire)';
  log.insertAdjacentHTML('afterbegin', `<tr><td>${new Date().toLocaleTimeString()}</td>
    <td class="small">${esc(short)}</td><td style="color:${color};font-weight:700">${code || '-'}</td>
    <td class="small mono">${esc(text.slice(0, 200))}</td></tr>`);
  while (log.rows.length > 40) log.deleteRow(-1);
  document.getElementById('simState').textContent = `simulated fill ${sim[cur()].fill.toFixed(1)}%`;
}

function start(m) {
  mode = m;
  document.getElementById('modeName').textContent = m;
  clearInterval(timer);
  const tick = () => send(reading(mode), mode);
  tick();
  timer = setInterval(tick, Number(document.getElementById('every').value) * 1000);
}

document.querySelectorAll('[data-mode]').forEach(b => b.onclick = () => start(b.dataset.mode));
if (document.getElementById('stop')) {           // only when the virtual bin section is shown
  document.getElementById('stop').onclick = () => {
    clearInterval(timer); mode = null;
    document.getElementById('modeName').textContent = 'stopped';
  };
  document.getElementById('every').onchange = () => { if (mode) start(mode); };
  document.getElementById('bin').onchange = () => { if (mode) start(mode); };
}

document.querySelectorAll('[data-once]').forEach(btn => btn.onclick = async () => {
  const kind = btn.dataset.once;
  if (kind === 'emptied') {
    // the server only believes an emptying after 3 low readings in a row
    sim[cur()].fill = 5;
    for (let i = 0; i < 3; i++) await send(reading('normal'), 'emptied ' + (i + 1) + '/3');
  } else if (kind === 'hand') {
    await send(reading('hand'), 'hand at the lid');
    setTimeout(() => send(reading(mode || 'normal'), 'hand left'), 4000);
  } else if (kind === 'badtoken') {
    const r = reading('normal'); r.token = 'wrong-token'; send(r, 'wrong token');
  } else if (kind === 'badvalue') {
    const r = reading('normal'); r.temp_c = 150; send(r, 'bad value');
  }
});

// ---------------------------------------------------------------------
// Real bin test: start / stop, and show what the bin is doing every 2 s
// ---------------------------------------------------------------------
function onOff(v) { return v === null ? '–' : (v ? '<span class="chip on">ON</span>' : 'off'); }
// 153525 -> "1 d 18 h ago"
function ago(sec) {
  if (sec === null) return 'never';
  if (sec < 60) return sec + ' s ago';
  const d = Math.floor(sec / 86400), h = Math.floor(sec % 86400 / 3600), m = Math.floor(sec % 3600 / 60);
  return (d ? d + ' d ' + h + ' h' : h ? h + ' h ' + m + ' min' : m + ' min') + ' ago';
}

document.querySelectorAll('[data-test]').forEach(btn => btn.onclick = async () => {
  const note = document.getElementById('tNote');
  const body = new URLSearchParams({ csrf: CSRF, bin_id: document.getElementById('tBin').value,
                                     mode: btn.dataset.test, seconds: document.getElementById('tSeconds').value,
                                     drop_ball: document.getElementById('tDrop').checked ? '1' : '0' });
  try {
    const res = await fetch('../api/test_cmd.php', { method: 'POST', body });
    const text = await res.text();
    let j = null; try { j = JSON.parse(text); } catch (e) {}
    if (!j || !j.ok) throw new Error(j ? j.error : text.slice(0, 200));
    note.className = 'flash ok';
    note.textContent = j.test
      ? `${j.test.mode === 'FIRE' ? 'Fire' : 'Gas leak'} test sent: the bin reacts within about 2 s and stops after ${j.test.seconds_left} s.${j.test.drop_ball ? ' It WILL drop the fire ball.' : ''}`
      : 'Test stopped: the bin goes back to normal within about 2 s.';
    document.getElementById('tDrop').checked = false;       // tick it again for every drop
  } catch (e) {
    note.className = 'flash err';
    note.textContent = 'Could not send the test: ' + e.message;
  }
  liveTest();
});

async function liveTest() {
  const row = document.getElementById('tLive');
  if (!row) return;
  try {
    const res = await fetch('../api/status.php', { cache: 'no-store' });
    const j = await res.json();
    const b = j.bins.find(x => x.bin_id === document.getElementById('tBin').value);
    if (!b) { row.innerHTML = '<td colspan="7" class="muted">Bin not found</td>'; return; }
    const test = b.test
      ? `<span class="chip TEST">TEST</span> ${b.test.mode === 'FIRE' ? 'fire' : 'gas leak'}, ${b.test.seconds_left} s left`
      : '<span class="muted">none</span>';
    row.innerHTML = `<td>${test}</td><td><span class="chip ${esc(b.state)}">${esc(b.state)}</span></td>
      <td>${onOff(b.fan)}</td><td>${onOff(b.buzzer)}</td>
      <td>${esc(b.lid_state ? b.lid_state.replace('_', ' ').toLowerCase() : '–')}</td><td>${esc(b.ball_state ? b.ball_state.toLowerCase() : '–')}</td>
      <td>${b.offline ? '<span class="chip OFFLINE">Offline</span> ' : ''}${esc(ago(b.seconds_ago))}</td>`;
    if (b.offline && b.test) {
      const note = document.getElementById('tNote');
      note.className = 'flash err';
      note.textContent = `${b.bin_id} is offline: the test only runs if the bin reconnects in the next ${b.test.seconds_left} s.`;
    }
  } catch (e) {
    row.innerHTML = '<td colspan="7" class="muted">Server not reachable</td>';
  }
}
if (document.getElementById('tLive')) {
  document.getElementById('tBin').onchange = liveTest;
  liveTest();
  setInterval(liveTest, 2000);
}

if (document.getElementById('backfill')) document.getElementById('backfill').onclick = async () => {
  const b = BINS[cur()];
  const body = new URLSearchParams({ csrf: CSRF, bin_id: b.bin_id, fill_now: sim[cur()].fill.toFixed(1) });
  const res = await fetch('sim_backfill.php', { method: 'POST', body });
  const j = await res.json();
  const note = document.getElementById('backfillNote');
  note.className = 'flash ' + (j.ok ? 'ok' : 'err');
  note.textContent = j.message || j.error;
  if (j.ok) send(reading(mode || 'normal'), 'after backfill');   // live reading recomputes the prediction
};
</script>
</body>
</html>
