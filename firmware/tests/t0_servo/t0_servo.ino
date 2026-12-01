// Servo check (before t5_lid and t6_ball): ONE servo plugged in, NOTHING on its arm.
// Library: ESP32Servo. Serial Monitor at 115200.
// The servo gets NO signal until you ask, starts in the middle, moves slowly, and the
// signal is switched off 4 s after each move. Both signal pins are held LOW when not
// used, so a wire never floats.
//
// Type:  lid / ball  = which servo is plugged in (GPIO33 / GPIO13)
//        mid         = go to the middle (1500)
//        + / -       = 50 more / less (a few degrees)
//        go 1300     = go to 1300
//        sweep       = 1300 .. 1700 and back, 5 times
//        hold        = keep the signal on (type off to stop)
//        off         = no signal
//        wide        = allow 700 .. 2300 (normal limit 1000 .. 2000)
#include <ESP32Servo.h>
#include <esp_system.h>

#define PIN_LID  33
#define PIN_BALL 13
#define STEP_US  10         // 10 us every 20 ms: slow
#define STEP_MS  20
#define OFF_MS   4000

Servo servo;
int  pin = 0;               // 0 = not chosen yet
int  pos = 1500, target = 1500, lo = 1000, hi = 2000;
bool on = false, hold = false;
int  sweeps = 0;
uint32_t lastStep = 0, doneMs = 0;

void signalOff() {
  if (on) servo.detach();
  on = false;
  hold = false;
  sweeps = 0;
  pinMode(PIN_LID, OUTPUT);  digitalWrite(PIN_LID, LOW);
  pinMode(PIN_BALL, OUTPUT); digitalWrite(PIN_BALL, LOW);
}

void moveTo(int us) {
  if (!pin) { Serial.println("Choose first: lid or ball"); return; }
  target = constrain(us, lo, hi);
  if (target != us) Serial.printf("Limited to %d\n", target);
  if (!on) {
    // the servo may be anywhere: the first pulse makes it jump, so start in the middle
    pos = 1500;
    servo.setPeriodHertz(50);
    servo.attach(pin, 500, 2400);
    servo.writeMicroseconds(pos);
    on = true;
    Serial.println("Signal ON at 1500 (the arm may jump to the middle once)");
  }
  lastStep = millis() + 600;
  doneMs = millis();
}

void setup() {
  signalOff();
  Serial.begin(115200);
  delay(300);
  esp_reset_reason_t why = esp_reset_reason();
  Serial.printf("\nt0_servo. Last reset: %s\n", why == ESP_RST_BROWNOUT ? "BROWNOUT: the 5 V dropped!"
                : why == ESP_RST_POWERON ? "power-on or EN button" : "other");
  Serial.println("Signal is OFF. Type lid or ball, then mid");
}

void loop() {
  uint32_t now = millis();
  if (on && (int32_t)(now - lastStep) >= STEP_MS) {
    lastStep = now;
    if (pos != target) {
      pos += constrain(target - pos, -STEP_US, STEP_US);
      servo.writeMicroseconds(pos);
      doneMs = now;
    } else if (sweeps > 0) {
      target = target == 1700 ? 1300 : 1700;
      sweeps--;
    }
  }
  if (on && !hold && sweeps == 0 && pos == target && now - doneMs >= OFF_MS) {
    signalOff();
    Serial.printf("Signal OFF at %d. The servo must be quiet and still now\n", pos);
  }
  if (!Serial.available()) return;
  String s = Serial.readStringUntil('\n');
  s.trim();
  s.toLowerCase();
  if (s == "lid" || s == "ball") {
    signalOff();
    pin = s == "lid" ? PIN_LID : PIN_BALL;
    Serial.printf("%s servo on GPIO%d. Signal OFF. Type mid\n", s.c_str(), pin);
  }
  else if (s == "mid")   moveTo(1500);
  else if (s == "+")     moveTo(target + 50);
  else if (s == "-")     moveTo(target - 50);
  else if (s.startsWith("go ")) moveTo(s.substring(3).toInt());
  else if (s == "sweep") { moveTo(1500); if (pin) sweeps = 10; }
  else if (s == "hold")  { moveTo(target); hold = on; }
  else if (s == "off")   { signalOff(); Serial.println("Signal OFF"); }
  else if (s == "wide")  { lo = 700; hi = 2300; Serial.println("Limits 700 .. 2300"); }
  else Serial.println("lid | ball | mid | + | - | go <n> | sweep | hold | off | wide");
  if (on) Serial.printf("target %d\n", target);
}
