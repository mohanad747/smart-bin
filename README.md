# Smart Bin: IoT smart community waste bin

IoT-based smart community waste bin with predictive collection dispatch and automatic
fire-safety response. Diploma project (CSNW2203, UTAS Muscat, Fall 2026).

An ESP32 bin unit measures the fill level (HC-SR04), flammable vapour (MQ-2), flame (IR sensor)
and temperature/humidity (DHT22). It reacts to hazards **on its own** (fan vents vapour; on fire the
fan stops, the buzzer sounds, the lid locks and a fire extinguisher ball drops on a confirmed fire).
The lid opens for a hand, stays locked when the bin is full, and can be opened from the dashboard for
emptying. The bin sends every reading over Wi-Fi to a PHP/MySQL server. The
operator dashboard shows a map, fill levels, a priority collection list with predicted time-to-full,
hazard banners, charts and an event log, and sends an urgent email / WhatsApp alert on fire.

The prototype has one bin, but everything handles many bins: **adding a bin = adding a row** on
the Settings page, no code changes.

---

## Folder layout

```
smart_bin/
├── index.php              dashboard (one page, refreshes every 2 s)
├── login.php, logout.php
├── settings.php           bins, thresholds, alerts, laptop IP, password
├── config.sample.php      copy to config.php (config.php is not in git)
├── api/
│   ├── ingest.php         ESP32 -> server (DFD 1.0 - 4.0)
│   ├── status.php         dashboard data + priority ranking (DFD 5.0, 6.0)
│   ├── history.php        chart data (last 6 h)
│   ├── ack.php            acknowledge a fire alert
│   ├── test_cmd.php       start/stop a test on the real bin (Simulator page)
│   ├── device_poll.php    ESP32 asks "any test or command for me?" every 2 s
│   ├── bin_cmd.php        dashboard commands: open lid, close lid, re-arm ball
│   ├── alerts.php         hazards for the bar and pop-up on every page
│   └── wa_qr.php          QR code to link the WhatsApp gateway
├── tools/
│   ├── simulator.php      real-bin tests + fake bin for testing without hardware
│   └── sim_backfill.php
├── lib/                   db + helpers, login/CSRF, alerts, PHPMailer (not web-reachable)
├── assets/                CSS, dashboard JS, Chart.js 4.4.1, Leaflet 1.9.4 (served locally)
├── sql/
│   ├── schema.sql         tables (D1 bins, D2 readings, D3 events, D4 settings, D5 users, alert_log)
│   ├── seed.sql           BIN-01 at UTAS Muscat, admin user, default thresholds
│   ├── migrate_1_1.sql    upgrade a 1.0 database (test mode columns)
│   ├── migrate_1_2.sql    upgrade a 1.1 database (demo bins, app settings)
│   ├── migrate_1_3.sql    upgrade a 1.2 database (lid, fire ball, commands)
│   ├── migrate_1_4.sql    upgrade a 1.3 database (top space for the fire ball)
│   └── reset_data.sql     clear readings/events before a demo (keeps bins, settings, users)
├── firmware/SmartBin/     ESP32 Arduino sketch (bin_logic.h = the lid and ball rules)
├── firmware/tests/        one small test sketch per wiring stage
├── wa-gateway/            WhatsApp sender (Node.js), start with start-wa-gateway.bat
├── public-link/           public link + QR code (Cloudflare quick tunnel), start with start-public-link.bat
├── README.md, TESTING.md
├── WIRING.md              step-by-step wiring, stage by stage
```

---

## 1. Server setup on XAMPP (Windows)

1. Install XAMPP (PHP 8.x). Open the **XAMPP Control Panel** and **Start** Apache and MySQL.
2. Put this folder at `C:\xampp\htdocs\smart_bin\`.
3. Create the database:
   - open <http://localhost/phpmyadmin> → **Import** → choose `sql/schema.sql` → **Go**
   - then import `sql/seed.sql` the same way.

   Or from a terminal:
   ```
   C:\xampp\mysql\bin\mysql.exe -u root -p < C:\xampp\htdocs\smart_bin\sql\schema.sql
   C:\xampp\mysql\bin\mysql.exe -u root -p < C:\xampp\htdocs\smart_bin\sql\seed.sql
   ```
   (Press Enter at the password prompt if your MySQL root has no password.)
   Already have an older database? Import the ones you miss, in order, instead:
   `sql/migrate_1_1.sql` (from 1.0), `migrate_1_2.sql` (from 1.1), `migrate_1_3.sql` (from 1.2), `migrate_1_4.sql` (from 1.3).
4. Copy `config.sample.php` to `config.php` and set the MySQL password in `'db' => ['pass' => ...]`.
5. Open <http://localhost/smart_bin/> and log in:
   - user **admin**, password **SmartBin@2026**
   - change it at once: **Settings → Change password**.
6. `seed.sql` gives BIN-01 a random token. Copy it from **Settings → Bins → BIN-01** into the
   ESP32's `secrets.h`.

---

## 2. Let the ESP32 reach the laptop

### Find the laptop IP
- Easiest: **Settings → ESP32 connection** shows every LAN IP and the exact ingest URL to copy.
  Ignore `192.168.56.x` (VirtualBox).
- Or run `ipconfig` and look at the **Wireless LAN adapter Wi-Fi → IPv4 Address**.
- A phone hotspot can hand out a new IP each time; check again before each demo.
- **Best for demos: the laptop's own Windows Mobile Hotspot.** On it the laptop is always
  `192.168.137.1`, so `SERVER_URL` = `http://192.168.137.1/smart_bin/api/ingest.php` never changes.

### Windows Firewall rule for Apache (Private profile)
1. Make the hotspot/router network **Private**: Settings → Network & internet → Wi-Fi →
   (your network) → Network profile type → **Private**.
2. Open **PowerShell as Administrator** and run:
   ```powershell
   New-NetFirewallRule -DisplayName "Apache HTTP (Smart Bin)" -Direction Inbound `
     -Program "C:\xampp\apache\bin\httpd.exe" -Action Allow -Profile Private
   ```
   (If Windows showed "Allow Apache HTTP Server" the first time Apache started, tick **Private**
   there instead.)
3. Test from your phone (on the same hotspot): open `http://<laptop-ip>/smart_bin/login.php`.

---

## 3. Alerts (email + WhatsApp)

All settings are in `config.php` → `'alerts'`. Each channel has `'enabled' => true/false`.

**Email (Gmail SMTP through PHPMailer, included in `lib/PHPMailer`, no Composer needed)**
1. Use a Gmail account with **2-Step Verification** on.
2. Google Account → Security → **App passwords** → create one (16 letters).
3. In `config.php`: `'username'` = the Gmail address, `'app_password'` = the 16 letters,
   `'to'` = who receives alerts, `'enabled' => true`.

**WhatsApp through our own gateway (recommended, free)**
`wa-gateway/` is a small Node.js program (whatsapp-web.js) that sends from a **linked WhatsApp
account, like WhatsApp Web**. Use a **spare SIM**, not a personal number: it is unofficial, and
WhatsApp may block numbers that look like spam (one message per fire is far from that).
1. Install Node.js 18+ and Google Chrome (the gateway uses Chrome, no extra download).
2. Double-click **`start-wa-gateway.bat`** and keep its window open. The first start installs the
   packages and creates `wa-gateway/wa-config.json` with a random `secret`.
3. In `config.php` → `'wa_gateway'`: `'enabled' => true`, `'secret'` = the secret from
   `wa-config.json`.
4. **Settings → Urgent alerts → Show QR code**, then on the spare phone: WhatsApp → Linked devices →
   Link a device → scan. The row turns **linked**. The link is remembered (`wa-gateway/.wwebjs_auth`).
5. In `'to'` list phone numbers (`'96890000000'`) and/or groups (`'group:Smart Bin Team'`, exact
   name; Settings lists the groups the spare number is in).
- It listens on 127.0.0.1 only and every request needs the secret. Its login data is not in git
  and the folder is blocked from the web.
- For a real deployment use the official WhatsApp Business (Cloud) API instead.

**WhatsApp (CallMeBot, free, but often full)**
1. Each receiving phone adds the CallMeBot number shown on
   <https://www.callmebot.com/blog/free-api-whatsapp-messages/> to its contacts and sends it on
   WhatsApp: `I allow callmebot to send me messages`.
2. CallMeBot replies with an **API key** for that phone.
3. In `config.php` add `['phone' => '+968XXXXXXXX', 'apikey' => 'KEY']` and `'enabled' => true`.

Then press **Settings → Send test alert**. Every attempt and its result is in the table under it
(`alert_log`).

How alerts behave:
- **FIRE**: one urgent message per fire event (bin, name, location, Google Maps link,
  temperature, what the bin did (lid locked, fire ball), time, "Call Civil Defence 9999"). Never one
  per reading. The ball drop is shown on the dashboard, not sent as a second message. A fire that comes back
  within 2 minutes continues the same event.
- **VAPOUR**: dashboard only, no message.
- **Bin full** (Objective 2): optional, `'notify_full' => true` sends one message when a bin
  reaches the *Full* threshold (again only after it was emptied).
- The server answers the ESP32 **first** and sends the alert afterwards, with a short timeout
  (`'timeout_s'`), so the bin never waits for email/WhatsApp.
- **Demo bins never send email or WhatsApp.**

**On screen, on every page** (`assets/alerts.js`, asks `api/alerts.php` every 3 s)
- A **bar under the menu that stays visible while scrolling**: red for FIRE (flashing until
  acknowledged), amber for gas vapour. A fire stays in the bar until it is over and acknowledged.
- A **pop-up** when a new hazard starts. The fire pop-up stays until someone presses
  **Acknowledge** or "Show the bin" (which shows the bin on the dashboard map; the bar keeps
  Acknowledge and the alarm until someone acknowledges); the gas pop-up can be closed.
- An **alarm sound** (made in the browser, no file) every 3 s while a fire is not acknowledged.
  Browsers only allow sound after you clicked on the page once. **Sound on/off** is in the bar.
- The **tab title flashes** "🔥 FIRE".

---

## 4. ESP32 firmware (Arduino IDE)

1. Arduino IDE 2 → **File → Preferences → Additional boards manager URLs**:
   `https://espressif.github.io/arduino-esp32/package_esp32_index.json`
2. **Boards Manager** → install **esp32 by Espressif Systems** (3.x, tested with 3.0.7).
3. **Library Manager** → install **DHT sensor library** (Adafruit, accept "Adafruit Unified
   Sensor" too), **ArduinoJson** (v7) and **ESP32Servo** (3.x).
   Wiring: follow **[WIRING.md](WIRING.md)** and run the test sketch of each stage first.
4. In `firmware/SmartBin/` copy `secrets.example.h` to `secrets.h` and fill in:
   Wi-Fi name/password (2.4 GHz), `SERVER_URL` (from Settings), `BIN_ID`, `DEVICE_TOKEN`
   (from Settings → Bins → BIN-01).
5. Open `firmware/SmartBin/SmartBin.ino`, board **ESP32 Dev Module**, choose the COM port, **Upload**.
6. **Serial Monitor at 115200** prints one line per second (distance, gas, flame, temperature,
   rise, state, fan, buzzer, lid, ball, Wi-Fi) and each upload result. Type `help` for the commands:
   `status`, `lid open`, `lid close`, `ball drop` (asks for YES), `ball arm`, `hand`.

Pins (report Table 2.2): TRIG 19, ECHO 18 (divider), MQ-2 AO 34 (divider), flame DO 27,
DHT22 4, relay 26 (through a 2N2222, fan on when HIGH), buzzer 25 (through a 2N2222, on when HIGH),
hand sensor TRIG 23 / ECHO 22 (divider), lid servo 33, ball servo 13. Change them in `config.h`.

**Lid** (checked all the time, most important first)
1. FIRE: closed and locked. Nothing opens it, not even the dashboard.
2. "Open for emptying" from the dashboard: open until "Close lid" or 2 min. Allowed when full.
3. Full (fill ≥ the *Full* threshold, 3 measurements in a row): locked, two short beeps when someone
   comes near. Unlocks when the fill is 5 points lower. After 2 min without the server this lock is off,
   so people can still use the bin. The fire lock always stays.
4. A hand or bag within 20 cm: open, closes 4 s after it leaves.

The flame sensor is ignored while the lid is open for emptying and 2 s after the lid closes (sunlight). With
the lid opened by a hand, a flame seen for 3 s sounds the alarm; 2 s later the lid shuts and the fire ball
drops. The fill level is measured all the time, but only a
measurement with the lid closed can lock the bin as full or count as emptied (a hand may be in the way).
100 % = rubbish up to the space kept free for the fire ball (Settings > Bins: *Top space for the ball*).

**Fire ball**: the alarm (buzzer, fan off, lid locked, upload) starts on the first fire sign. The ball
drops only when the fire is **confirmed**: flame seen for 3 s (short flickers allowed), or the
temperature limit, or a sudden rise. One wrong sensor reading never drops it. In practice hold a flame
about 5 s (the sensor's own glitch filter adds a little). It drops once; "released" is saved in flash.
Hang a new ball, then press **Re-arm ball** on the dashboard (not during a fire). Re-arming only
changes the status: the servo already went back to the armed angle right after the drop, so it does
not move. Both servos never move at the same time.

**Calibrating**
- **Servo angles**: find them with `t5_lid` and `t6_ball` (WIRING.md) and put them in `config.h`.
- **Max fill line**: WIRING.md, "Max fill line". The waste must stay below the hanging ball.
- **Empty depth**: measure from the ultrasonic sensor to the bottom of the empty bin and set it on
  Settings → Bins. Fill % = (empty depth − distance) ÷ empty depth × 100.
- **Gas threshold**: power the unit in clean air, wait for the MQ-2 to warm up (gas is ignored for
  the first 60 s), read the gas values on the Serial Monitor, then set the threshold well above them
  (Settings → Thresholds). The bin gets new thresholds in its next upload reply and saves them in
  flash.
- **Buzzer**: driven through a 2N2222, so it sounds when the pin is HIGH (`BUZZER_ON_LEVEL HIGH`).
  Without the transistor, a "low level trigger" module needs `LOW`.
- **MQ-2**: wire **AO** (through the divider) to GPIO34, not DO. The blue knob only changes DO, so
  it does not change the gas number. With our MQ-2 and divider, clean air reads **0** (below what the
  ESP32 can measure); that is normal. Unlit lighter gas raised it to about 1000. The default gas
  threshold (1800) still has to be set from a longer test with real numbers.
- **Flame sensor**: DO to GPIO27; turn its knob until the DO-LED is off in normal light and comes
  on with a flame. A TV remote pointed at it (infrared) also triggers it.

**Hardware notes**
- Power: power bank → ESP32 over USB; two 18650s → a 5 V / 3.3 V power board for the servos, HC-SR04s,
  MQ-2, relay, buzzer and fan. Grounds joined. Servos have their own wires from the power board (not
  through the breadboard). Details in WIRING.md.
- The relay is a **5 V** relay module (JQC3F-05VDC). A 3.3 V pin cannot switch it directly (on the
  ESP32's 3.3 V it does not hold, on 5 V it never turns off), so GPIO26 drives it through a **2N2222**
  and 1 kΩ, with relay VCC on 5 V: `RELAY_ON_LEVEL HIGH`.
- The safety logic (fan, buzzer, lid, fire ball) runs on the ESP32 and does not need Wi-Fi. The network
  has its own task on the other core, so a slow server never stops it. If Wi-Fi is down the unit keeps
  reacting and retries the connection every 15 s.
- The fan must be on the relay's **NO (常开)** terminal. On NC it would run during a fire.
- The DHT22 measures −40 to 80 °C. A value outside that (or humidity outside 0–100 %) is a bad
  reading, usually a loose power wire: the firmware ignores it (temperature "--", Serial prints
  `DHT22 FAULT`) instead of calling it a fire. In a real fire the temperature limit (60 °C) and the
  flame sensor are reached long before 80 °C.

---

## 5. Simulator page: real-bin tests and a virtual bin

### Real bin test (drives the circuit)
Makes the **real ESP32** act as if its sensors saw a fire or a gas leak, so the buzzer / fan work
in the circuit during a demo without a real fire:

| Button | On the bin | On the dashboard |
|---|---|---|
| Test fire | buzzer ON, fan OFF, lid locked | red FIRE banner marked **TEST**, FIRE event marked TEST, alert sent with "TEST ONLY" |
| Test gas leak | fan ON, buzzer OFF | amber banner marked **TEST**, VAPOUR event marked TEST |
| Stop test | back to normal | |

The TEST marks in this table only show when `SHOW_TEST_LABELS` in `lib/test_mode.php` is `true`. It is now
`false` for the demo: a test looks like a real hazard in the messages and on the dashboard. The database keeps
`is_test` either way. Tell everyone who receives the alerts before you run a test.

- The **fire ball does not drop in a test** unless you tick "Drop the real fire ball". The tick is for one
  test only.
- The command is saved on the bin row; the ESP32 picks it up within **about 2 s**
  (`api/device_poll.php` between uploads, and every upload reply).
- The test **ends by itself** after the chosen time (15 / 30 / 60 s, max 120 s), even if Wi-Fi drops.
- **Real sensors always win**: a real fire during a gas test is a FIRE, and an event the server's own
  check confirms from the sensor values is never marked as a test.
- A second fire test within 2 minutes continues the same event, so it does not send a second alert.

### Virtual bin (demo bins only)
Sends fake readings through the real `api/ingest.php`, for **demo bins only** (the demo data of that
bin pauses while you use it). Real bins are not listed: fake readings on a real bin mix with the
ESP32's, and a jump from its real 25 °C to a fake 31 °C looked like a sudden temperature rise,
which the server treats as a FIRE. Fake values now start from the bin's own latest values.

| Button | What it does |
|---|---|
| Normal | steady readings |
| Filling up | fill rises each reading (choose the speed) |
| Gas leak | gas above the threshold, state VAPOUR, fan on |
| Fire | flame + rising temperature, state FIRE, buzzer on → one alert |
| Bin full | fill 97 %, lid locked |
| Hand at the lid | lid opens, then closes 4 s later |
| Sensor failure | distance, temperature and humidity are `null` |
| Bin emptied | sends 3 readings at 5 % → EMPTIED event (the server needs 3 low readings in a row) |
| Wrong token | expect HTTP 401, nothing saved |
| Bad value | 150 °C, expect HTTP 400, nothing saved |
| Add 1 h of filling history | writes past readings so the prediction shows at once (test tool only) |

Keep the dashboard open in another tab to watch it react. Before a real demo, clear the test data
with `sql/reset_data.sql` (it keeps bins, thresholds and users).

### Demo bins
**Settings → Demo bins** adds 8 example bins on and around the UTAS Muscat campus (main gate,
cafeteria, library, sports ground, car park, bus stop, mosque, shops street) that are **not real**. They show the map, priority
list, predictions and emptying with live, realistic data.
- Marked **DEMO** everywhere (cards, rows, priority list, map markers with a dashed edge, events).
- Their readings go through the real `api/ingest.php` (`lib/demo.php`), so fill %, predictions,
  priority and EMPTIED events use the real logic. Each bin has its own fill rate (busy places fill
  faster, more in the day than at night), Muscat temperatures and normal gas values. A full bin is
  emptied on average 1.5 h (demo time) later.
- **Fast demo** (default): 1 real minute = 1 hour, so the priority list visibly changes during a
  presentation. Rates and "Full in" are shown in demo time. **Real time** is also possible.
- They only move while a dashboard page is open (no extra program), and are never "offline".
- They never send email or WhatsApp. Real bins and their data are never touched.
- **Hidden** removes them from the dashboard and log; **Reset demo bins** starts them fresh.

---

## 6. API contract (ESP32 → server)

`POST /smart_bin/api/ingest.php`, `Content-Type: application/json`

```json
{"bin_id":"BIN-01","token":"device-token-here","distance_cm":42.3,"gas_raw":812,
 "flame":false,"temp_c":31.4,"humidity":40.2,"state":"NORMAL","fan":false,"buzzer":false,
 "lid":"CLOSED","ball":"ARMED","hand_cm":-1,"lid_opens":12,
 "uptime_s":1234,"rssi":-61,"fw":"1.3.0","test":false}
```

- `distance_cm`, `temp_c`, `humidity` may be `null` (sensor read failed). The reading is saved and
  the dashboard keeps showing the last good value.
- `lid` (CLOSED, OPEN_HAND, OPEN_SERVICE, LOCKED_FULL, LOCKED_FIRE), `ball` (ARMED, RELEASED),
  `hand_cm` (-1 = nothing near), `lid_opens` (count since start) are optional: firmware 1.1.0 without
  them still works, and the dashboard then shows no lid.
- `fill_live` (optional): `true` = measured with the lid open; shown on the dashboard, not saved as a level.
- `cmd_ack` + `cmd_result` (`done` / `refused`): the bin finished that command.
- `test` (optional): `true` when the state comes from a test command, not the sensors.
- **200** `{"ok":true,"thresholds":{"gas_raw":1800,"temp_limit_c":60,"temp_rise_c":5,"temp_rise_window_s":60,"upload_interval_s":10,"full_pct":90,"empty_depth_cm":25.4,"ball_space_cm":5.4},"test":null,"cmd":null}`
  — `test` is `{"mode":"FIRE","seconds_left":23,"drop_ball":false}` while a test is running, `cmd` is
  `{"id":41,"name":"lid_open"}` when the dashboard sent a command.
- **401** `{"ok":false,"error":"invalid token"}`: wrong/missing token. Nothing saved.
- **400** `{"ok":false,"error":"temp_c out of range (-40 to 80)"}`: ranges: distance 0–400,
  temp −40–80, humidity 0–100, gas 0–4095. Nothing saved.

What the server does with a reading (DFD processes):

| DFD | Where | What |
|---|---|---|
| 1.0 Receive and validate | `ingest.php` | token check, range check, fill % |
| 2.0 Detect hazard | `ingest.php` | trusts the ESP32 state but re-checks the thresholds; if the server's check is more severe, that state is used. Opens/closes VAPOUR & FIRE events with peak values; EMPTIED when fill drops ≥ 30 points and stays down for 3 readings in a row (one odd echo is ignored) |
| 3.0 Send urgent alert | `lib/alerts.php` | one alert per new FIRE event, after replying |
| 4.0 Predict time-to-full | `ingest.php` | straight-line fit of fill % over time since the last EMPTIED; needs ≥ 5 readings over ≥ 10 min, else "Not enough data"; rate ≤ 0.1 %/h = "Not filling" |
| 5.0 Rank collection priority | `status.php` | full, then nearly full, then the rest; inside each: soonest time-to-full, then highest fill |
| 6.0 Log in and show dashboard | `login.php`, `index.php` | |
| 7.0 Manage bins and settings | `settings.php` | |

`POST /smart_bin/api/device_poll.php` with `{"bin_id":"BIN-01","token":"..."}` answers
`{"ok":true,"test":null,"cmd":null}`, the running test or a waiting command (401 for a wrong token).

`POST api/bin_cmd.php` (dashboard, login + CSRF): `bin_id`, `name` = `lid_open`, `lid_close` or
`arm_ball`. A command is offered to the bin until it confirms it (`pending` → `sent` → `done` /
`refused`) and expires after 2 min. Refused while the bin is offline, and during a fire (`lid_open`,
`arm_ball`). Openings, closings, re-arming and EMPTIED show the operator's name in the event log.

OFFLINE events: a bin is offline after **3 × its upload interval** with no reading. The event is
opened when the dashboard notices it and closed by the next reading.

---

## 7. Security

- Prepared statements (mysqli) for every query
- Passwords stored with `password_hash()` / checked with `password_verify()`
- Sessions (HttpOnly cookie, new session id on login) on every operator page and API
- CSRF token on every form and on the acknowledge button
- All output escaped (`e()` in PHP, `esc()` / `textContent` in JavaScript)
- Device token checked on every ingest (`hash_equals`), per bin, can be regenerated
- `config.php`, `lib/`, `sql/`, `firmware/` are blocked from the browser by `.htaccess`
- Secrets (`config.php`, `firmware/SmartBin/secrets.h`) are in `.gitignore`

### HTTPS (firmware 1.5.0)
The bin and the dashboard can use HTTPS. It works on the laptop's own Windows Mobile Hotspot, whose
address is always `192.168.137.1`, so one certificate keeps working wherever the demo is.

**Server (XAMPP, done once).** Apache already listens on port 443 (`conf/extra/httpd-ssl.conf`). Make a
small certificate authority (CA) and a server certificate for the hotspot IP with
`C:\xampp\apache\bin\openssl.exe` (in Git Bash put `MSYS_NO_PATHCONV=1` in front):
```bash
openssl ecparam -name prime256v1 -genkey -noout -out ca.key
openssl req -x509 -new -key ca.key -sha256 -days 3650 -subj "/CN=Smart Bin local CA" \
  -addext "basicConstraints=critical,CA:TRUE" -addext "keyUsage=critical,keyCertSign,cRLSign" -out ca.crt
openssl ecparam -name prime256v1 -genkey -noout -out server.key
openssl req -new -key server.key -subj "/CN=192.168.137.1" -out server.csr
printf "basicConstraints=CA:FALSE\nkeyUsage=critical,digitalSignature\nextendedKeyUsage=serverAuth\nsubjectAltName=IP:192.168.137.1,IP:127.0.0.1,DNS:localhost\n" > server.ext
openssl x509 -req -in server.csr -CA ca.crt -CAkey ca.key -CAcreateserial -days 825 -sha256 -extfile server.ext -out server.crt
```
Copy `server.crt` to `C:\xampp\apache\conf\ssl.crt\` and `server.key` to `ssl.key\`, then restart Apache
in the XAMPP Control Panel. Keep `ca.key` and `server.key` private (never in the repo). The Windows
firewall must allow Apache (`httpd.exe`) or port 443. EC (P-256) keys are used because the ESP32 starts an
EC connection much faster than an RSA one.

**ESP32.** In `secrets.h` set `SERVER_URL` to `https://192.168.137.1/smart_bin/api/ingest.php` and paste
`ca.crt` as `SERVER_CA_CERT` (see `secrets.example.h`). The bin then only talks to a server whose
certificate was signed by that CA. The connection stays open between the 2 s polls, so the slow start of
an encrypted connection (about 1 s) is rare. To go back to plain HTTP, use the `http://` URL again.

**Browser.** `https://localhost/smart_bin/` or `https://192.168.137.1/smart_bin/`: the browser warns once
because it does not know our CA (Advanced -> Continue), or import `ca.crt` into Windows as a trusted root.

---

## Troubleshooting

| Problem | Fix |
|---|---|
| ESP32 serial: `connection refused` / `connection lost` | wrong `SERVER_URL` IP, Apache stopped, or firewall. Check Settings → ESP32 connection, test the URL from a phone |
| ESP32 serial: `invalid token` | `DEVICE_TOKEN` / `BIN_ID` do not match Settings → Bins |
| ESP32 serial: `REJECTED (400)` | a sensor sends an impossible value; the reply says which |
| ESP32 resets or Wi-Fi drops when a servo moves | servo current: servos on their own wires from the power board, 18650s charged, grounds joined. See WIRING.md |
| XAMPP MySQL "shutdown unexpectedly", port 3306 in use | another MySQL is running (for example WAMP). Stop it, then start MySQL in XAMPP |
| Fire alert: "gateway not running" | start `start-wa-gateway.bat` (project folder) before testing |
| Lid or ball buttons missing | the bin has not reported a lid: flash firmware 1.3.0 |
| Lid does not open for a hand | bin full (locked) or FIRE; type `status` and `hand` on the Serial Monitor |
| Command "not picked up in time" | the bin was offline or busy for 2 min; send it again |
| Bin shows **Offline** | no reading for 3 × upload interval; check the ESP32's Wi-Fi line |
| Map is grey | tiles need internet. Markers, cards and the priority list still work |
| "Database connection failed" | MySQL not started, or wrong password in `config.php` |
| Test alert fails | read the error in the alert table (wrong app password, CallMeBot key not activated, no internet) |

Third-party: Chart.js (MIT), Leaflet (BSD-2), PHPMailer (LGPL 2.1, `lib/PHPMailer/LICENSE`),
map data © OpenStreetMap contributors.
