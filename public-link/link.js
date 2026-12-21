// =====================================================================
// Smart Bin - public link for our group (start-public-link.bat)
//
//   phone -> Cloudflare -> cloudflared -> this gatekeeper -> XAMPP
//
// 1. A gatekeeper on 127.0.0.1:8090 passes on ONLY the Smart Bin pages listed
//    below. phpMyAdmin, .git, config files and everything else answer 404.
//    (XAMPP trusts requests from this laptop, and tunnel visitors would look
//    like this laptop, so the tunnel must never go straight to XAMPP.)
// 2. Wrong passwords: 5 tries per visitor in 10 minutes, 30 for everybody.
// 3. cloudflared opens a free "quick tunnel": a NEW address at every start.
// 4. The QR code opens in the browser. Closing this window ends the link.
// =====================================================================
const fs = require('fs');
const os = require('os');
const path = require('path');
const http = require('http');
const { spawn } = require('child_process');

const PORT = 8090;
const APP = '/smart_bin/';
const WINDOW_MS = 10 * 60 * 1000, MAX_PER_VISITOR = 5, MAX_ALL = 30, MAX_BODY = 100 * 1024;

const PAGES = new Set(['', 'index.php', 'login.php', 'logout.php', 'settings.php',
  'tools/simulator.php', 'tools/sim_backfill.php',
  'api/status.php', 'api/history.php', 'api/alerts.php', 'api/ack.php', 'api/bin_cmd.php',
  'api/test_cmd.php', 'api/wa_qr.php', 'api/ingest.php']);   // ingest: the Simulator's virtual bin
const ASSET = /^assets\/(?:[a-z0-9_-]+\/)*[a-z0-9_.-]+\.(?:js|css|png)$/i;

function allowed(p) {
  if (!p.startsWith(APP)) return false;
  const rest = p.slice(APP.length);
  return PAGES.has(rest) || (ASSET.test(rest) && !rest.includes('..'));
}

// ---------- wrong password limit ----------
let wrong = [];                                  // { who, t }
function loginBlocked(who) {
  const from = Date.now() - WINDOW_MS;
  wrong = wrong.filter(w => w.t > from);
  return wrong.length >= MAX_ALL || wrong.filter(w => w.who === who).length >= MAX_PER_VISITOR;
}

function plain(res, code, text, more = {}) {
  res.writeHead(code, { 'Content-Type': 'text/plain; charset=utf-8', 'Cache-Control': 'no-store', ...more });
  res.end(text);
}

// ---------- gatekeeper ----------
const DROP = ['connection', 'keep-alive', 'transfer-encoding', 'upgrade', 'proxy-connection'];
const gate = http.createServer((req, res) => {
  const p = req.url.split('?')[0];
  if (p === '/' || p === '/smart_bin') return plain(res, 302, '', { Location: APP });
  if (!allowed(p)) return plain(res, 404, 'Not found');
  if (!['GET', 'HEAD', 'POST'].includes(req.method)) return plain(res, 405, 'Not allowed');

  const who = String(req.headers['cf-connecting-ip'] || 'local');
  const isLogin = req.method === 'POST' && p === APP + 'login.php';
  if (isLogin && loginBlocked(who)) return plain(res, 429, 'Too many wrong passwords. Try again in 10 minutes.');
  const attempt = isLogin ? { who, t: Date.now() } : null;
  if (attempt) wrong.push(attempt);              // counted now (tries sent together too), removed if it was right

  const chunks = []; let size = 0;
  req.on('error', () => {});
  req.on('data', c => { size += c.length; if (size <= MAX_BODY) chunks.push(c); });
  req.on('end', () => {
    if (size > MAX_BODY) return plain(res, 413, 'Too large');
    const body = Buffer.concat(chunks);
    const headers = { ...req.headers, host: 'localhost' };
    DROP.forEach(h => delete headers[h]);
    if (body.length) headers['content-length'] = String(body.length); else delete headers['content-length'];

    const up = http.request({ host: '127.0.0.1', port: 80, method: req.method, path: req.url, headers, timeout: 60000 }, r => {
      if (attempt && r.statusCode === 302) wrong = wrong.filter(w => w !== attempt);   // right password
      const h = { ...r.headers };
      DROP.forEach(k => delete h[k]);
      delete h['x-powered-by']; delete h.server;
      if (h['set-cookie']) h['set-cookie'] = h['set-cookie'].map(c => /;\s*secure/i.test(c) ? c : c + '; Secure');
      h['x-robots-tag'] = 'noindex';
      h['x-frame-options'] = 'SAMEORIGIN';
      res.writeHead(r.statusCode, h);
      r.on('error', () => res.destroy());
      r.pipe(res);
    });
    up.on('timeout', () => up.destroy());
    up.on('error', () => { if (!res.headersSent) plain(res, 502, 'XAMPP is not answering. Start Apache on the laptop.'); else res.destroy(); });
    up.end(body);
  });
});

// ---------- QR page (a local file, not on the website) ----------
async function showQr(url) {
  let QR;
  try { QR = require('../wa-gateway/node_modules/qrcode'); }
  catch (e) { console.log('No QR code: run start-wa-gateway.bat once, it installs the QR package.'); return; }
  const img = await QR.toDataURL(url, { width: 420, margin: 2 });
  const file = path.join(os.tmpdir(), 'smartbin-link.html');
  fs.writeFileSync(file, `<!DOCTYPE html><meta charset="utf-8"><title>Smart Bin link</title>
<body style="font:18px system-ui,sans-serif;text-align:center;margin:40px;color:#1f2933;background:#fff">
<h1>Smart Bin</h1><img src="${img}" alt="QR code"><p><a href="${url}">${url}</a></p>
<p>Works while the black window stays open. A new start gives a new code.</p></body>`);
  if (!process.env.NO_OPEN) spawn('cmd', ['/c', 'start', '', file], { stdio: 'ignore' });
}

// ---------- start ----------
function findCloudflared() {
  const inPath = (process.env.PATH || '').split(path.delimiter).map(d => path.join(d, 'cloudflared.exe'));
  return ['C:\\cloudflared\\cloudflared.exe', 'C:\\Program Files (x86)\\cloudflared\\cloudflared.exe', ...inPath]
    .find(f => fs.existsSync(f));
}
function stop(msg) { console.log('\n' + msg); process.exit(1); }

const exe = findCloudflared();
if (!exe) stop('cloudflared.exe not found. Expected: C:\\cloudflared\\cloudflared.exe');

gate.on('error', e => stop(e.code === 'EADDRINUSE' ? 'The link is already running in another window.' : e.message));
gate.listen(PORT, '127.0.0.1', () => {
  http.get({ host: '127.0.0.1', port: 80, path: APP + 'login.php', timeout: 10000 }, r => {
    r.resume();
    if (r.statusCode !== 200) stop(`The website answers ${r.statusCode}. Are Apache and MySQL started in XAMPP?`);
    openTunnel();
  }).on('error', () => stop('XAMPP is not running. Start Apache and MySQL first.'));
});

function openTunnel() {
  console.log('Opening the public link, please wait...');
  const cf = spawn(exe, ['tunnel', '--no-autoupdate', '--url', `http://127.0.0.1:${PORT}`], { stdio: ['ignore', 'ignore', 'pipe'] });
  let url = null, shown = false, text = '';
  cf.stderr.on('data', d => {
    text = (text + d).slice(-8000);
    const m = text.match(/https:\/\/(?!api\.)[a-z0-9-]+\.trycloudflare\.com/);
    if (m) url = m[0];
    if (url && !shown && text.includes('Registered tunnel connection')) {
      shown = true;
      setTimeout(() => {                         // give the new address a moment to appear on the internet
        console.log(`\n  ${url}\n\nKeep this window open. Close it to end the link.`);
        showQr(url).catch(e => console.log('QR page failed:', e.message));
      }, 5000);
    }
  });
  cf.on('error', e => stop('cloudflared did not start: ' + e.message));
  cf.on('exit', () => stop('The link has ended.' + (shown ? '' : ' No internet, or this network blocks Cloudflare.\n' + text.slice(-600))));
  const end = () => { cf.kill(); process.exit(0); };
  ['SIGINT', 'SIGTERM', 'SIGHUP', 'SIGBREAK'].forEach(s => process.on(s, end));
  process.on('exit', () => cf.kill());
}
