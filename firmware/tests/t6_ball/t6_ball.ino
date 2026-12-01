// Stage 6 (WIRING.md): fire ball servo. Serial Monitor at 115200.
// Library: ESP32Servo.  RUN t0_servo FIRST. NO BALL ON THE ARM, LID SERVO UNPLUGGED.
// The servo gets no signal until you type start.
// Type:  start = signal on, goes to the armed angle     stop = signal off
//        drop = go to the release angle     arm = back to the armed angle
//        angle 60 = go to 60 degrees   armed 45 / release 135 = set the two angles (30 .. 150)
#include <ESP32Servo.h>
#define PIN_SERVO_BALL 13
#define PIN_SERVO_LID  33     // held LOW: not used in this test
#define LOW_DEG  30
#define HIGH_DEG 150

Servo ball;
int armedDeg = 45, releaseDeg = 135, drops = 0;
bool on = false;

void setup() {
  Serial.begin(115200);
  delay(300);
  pinMode(PIN_SERVO_LID, OUTPUT);  digitalWrite(PIN_SERVO_LID, LOW);
  pinMode(PIN_SERVO_BALL, OUTPUT); digitalWrite(PIN_SERVO_BALL, LOW);
  Serial.println("\nt6_ball. Servo signal is OFF. Type: start | stop | drop | arm | angle <n> | armed <n> | release <n>");
}

void loop() {
  if (!Serial.available()) { delay(10); return; }
  String s = Serial.readStringUntil('\n');
  s.trim();
  int n = constrain(s.substring(s.indexOf(' ') + 1).toInt(), LOW_DEG, HIGH_DEG);
  if (s == "start" && !on) {
    ball.setPeriodHertz(50);
    ball.attach(PIN_SERVO_BALL, 500, 2400);
    ball.write(armedDeg);
    on = true;
    Serial.println("Signal ON at the ARMED angle");
    return;
  }
  if (s == "stop" && on) {
    ball.detach();
    pinMode(PIN_SERVO_BALL, OUTPUT);
    digitalWrite(PIN_SERVO_BALL, LOW);
    on = false;
    Serial.println("Signal OFF");
    return;
  }
  if (!on) { Serial.println("Signal is OFF. Type start"); return; }
  if (s == "drop")                   { ball.write(releaseDeg); Serial.printf("Drop %d: did the ball fall? yes = PASS, no = FAIL\n", ++drops); }
  else if (s == "arm")               { ball.write(armedDeg);   Serial.println("Armed: hang the net again"); }
  else if (s.startsWith("angle "))   { ball.write(n);          Serial.printf("At %d degrees\n", n); }
  else if (s.startsWith("armed "))   { armedDeg = n; ball.write(n); }
  else if (s.startsWith("release ")) { releaseDeg = n; }
  Serial.printf(">>> config.h: BALL_ARMED_DEG %d  BALL_RELEASE_DEG %d\n", armedDeg, releaseDeg);
}
