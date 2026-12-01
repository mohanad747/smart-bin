// Servo check with Serial commands: faster moves and a wider angle. Serial Monitor at 115200, "Newline".
// Library: ESP32Servo. One servo at a time, nothing on the arm, fan unplugged.
// Red and brown straight on the power board; ESP32 GND joined to the power board GND.
//
// Commands:
//   lid / ball        choose the servo: lid = D33, ball = D13 (the other pin gets no signal)
//   go 120            move to 120 degrees at the set speed, then hold
//   sweep 30 150      keep moving back and forth between 30 and 150 (default 30 150)
//   stop              stop the sweep, hold where it is
//   speed 5           degrees per step, one step every 20 ms (1 = slow, 10 = fast, 0 = jump at once)
//   pause 300         wait at each end of the sweep, in ms
//   auto              both servos, one at a time, again and again (for a video):
//                     LID sweeps 3 times, stops, then BALL sweeps 3 times, and so on. Uses the sweep,
//                     speed and pause settings. "stop" or "off" ends it.
//   off               signal off (the arm goes loose)
//   ?                 show the settings
// Angles are kept between 20 and 160: never the ends, they can strip the gears.
#include <ESP32Servo.h>

#define PIN_LID  33
#define PIN_BALL 13
#define MIN_DEG  0
#define MAX_DEG 180

Servo servo;
int  pin = PIN_LID;
bool on = false, sweeping = false;
int  pos = 90, target = 90, sweepA = 30, sweepB = 150;
int  speedDeg = 5, pauseMs = 300;
uint32_t lastStep = 0, waitUntil = 0;
bool autoMode = false;
int  ends = 0;                 // sweep ends reached by the current servo in auto
uint32_t switchAt = 0;         // auto: when to start the other servo (0 = not waiting)
#define AUTO_ENDS 6            // 6 ends = 3 times up and down

void pinsLow() {
  pinMode(PIN_LID, OUTPUT);  digitalWrite(PIN_LID, LOW);
  pinMode(PIN_BALL, OUTPUT); digitalWrite(PIN_BALL, LOW);
}

void signalOn() {
  if (on) return;
  pinsLow();
  servo.setPeriodHertz(50);
  servo.attach(pin, 500, 2400);
  servo.write(pos);
  on = true;
}

void signalOff() {
  if (!on) return;
  servo.detach();
  pinsLow();
  on = false;
  sweeping = false;
}

void show() {
  Serial.printf("servo %s (D%d) | signal %s | at %d -> %d | speed %d deg/20ms | sweep %d..%d %s | pause %d ms\n",
                pin == PIN_LID ? "LID" : "BALL", pin, on ? "ON" : "OFF", pos, target, speedDeg,
                sweepA, sweepB, sweeping ? "(running)" : "", pauseMs);
}

int clampDeg(int d) { return constrain(d, MIN_DEG, MAX_DEG); }

void setup() {
  pinsLow();
  Serial.begin(115200);
  delay(300);
  Serial.println("\nt0d_servo_fast. Signal is OFF. Type: lid | ball | go <deg> | sweep <a> <b> | stop | speed <n> | pause <ms> | auto | off | ?");
  show();
}

void loop() {
  uint32_t now = millis();

  if (on && now >= waitUntil && now - lastStep >= 20 && pos != target) {
    lastStep = now;
    if (speedDeg == 0) pos = target;
    else pos += constrain(target - pos, -speedDeg, speedDeg);
    servo.write(pos);
    if (pos == target && sweeping) {          // reached an end: turn round after the pause
      waitUntil = now + pauseMs;
      target = (target == sweepB) ? sweepA : sweepB;
      if (autoMode && ++ends >= AUTO_ENDS) {   // this servo is done: middle, signal off, other one next
        target = 90;
        sweeping = false;
      }
    }
  }

  if (autoMode && !sweeping && switchAt == 0 && pos == target) {
    delay(300);
    signalOff();                              // also clears sweeping
    switchAt = now + 1500;
  }
  if (autoMode && switchAt && now >= switchAt) {
    switchAt = 0;
    pin = (pin == PIN_LID) ? PIN_BALL : PIN_LID;
    pos = target = 90;
    ends = 0;
    Serial.printf("AUTO: %s servo (D%d)\n", pin == PIN_LID ? "LID" : "BALL", pin);
    signalOn();
    sweeping = true;
    target = sweepB;
    waitUntil = now + 500;
  }

  if (!Serial.available()) return;
  String s = Serial.readStringUntil('\n');
  s.trim();
  if (s.length() == 0) return;
  int sp = s.indexOf(' ');
  String cmd = sp < 0 ? s : s.substring(0, sp);
  String arg = sp < 0 ? "" : s.substring(sp + 1);
  arg.trim();

  if (cmd != "auto" && cmd != "?" && cmd != "speed" && cmd != "pause") { autoMode = false; switchAt = 0; }

  if (cmd == "auto") {
    signalOff();
    autoMode = true;
    pin = PIN_BALL;                           // so the first turn goes to the LID
    switchAt = millis();
  } else if (cmd == "lid" || cmd == "ball") {
    signalOff();
    pin = (cmd == "lid") ? PIN_LID : PIN_BALL;
  } else if (cmd == "go") {
    target = clampDeg(arg.toInt());
    sweeping = false;
    signalOn();
  } else if (cmd == "sweep") {
    if (arg.length()) {
      int sp2 = arg.indexOf(' ');
      int a = clampDeg(arg.toInt());
      int b = sp2 < 0 ? a : clampDeg(arg.substring(sp2 + 1).toInt());
      sweepA = min(a, b);
      sweepB = max(a, b);
    }
    signalOn();
    sweeping = true;
    target = sweepB;
    waitUntil = 0;
  } else if (cmd == "stop") {
    sweeping = false;
    target = pos;
  } else if (cmd == "speed") {
    speedDeg = constrain(arg.toInt(), 0, 30);
  } else if (cmd == "pause") {
    pauseMs = constrain(arg.toInt(), 0, 5000);
  } else if (cmd == "off") {
    signalOff();
  } else if (cmd != "?") {
    Serial.println("Unknown. Type: lid | ball | go <deg> | sweep <a> <b> | stop | speed <n> | pause <ms> | auto | off | ?");
  }
  show();
}
