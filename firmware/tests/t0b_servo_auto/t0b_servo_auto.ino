// Servo check without a laptop: runs on the power bank, nothing to type.
// Library: ESP32Servo. NOTHING on the servo arms.
//
// Every cycle, one servo at a time, slowly:
//   1. blue LED blinks 1 time  -> LID servo (GPIO33): 60 -> 120 -> 60 degrees, 3 times
//   2. blue LED blinks 2 times -> BALL servo (GPIO13): the same
//   3. 4 s pause, no signal at all, then again
// The servo that is not moving gets no signal (its pin is held LOW).
//
// If the board restarted because the 5 V dropped (brownout), the blue LED blinks
// FAST 10 times at start. The Serial Monitor (115200) shows the same, if connected.
#include <ESP32Servo.h>
#include <esp_system.h>

#define PIN_LED   2
#define PIN_LID  33
#define PIN_BALL 13
#define LOW_DEG  60          // well inside the range: never the ends
#define HIGH_DEG 120

Servo servo;

void blink(int times, int ms) {
  for (int i = 0; i < times; i++) {
    digitalWrite(PIN_LED, HIGH); delay(ms);
    digitalWrite(PIN_LED, LOW);  delay(ms);
  }
}

void pinsLow() {
  pinMode(PIN_LID, OUTPUT);  digitalWrite(PIN_LID, LOW);
  pinMode(PIN_BALL, OUTPUT); digitalWrite(PIN_BALL, LOW);
}

// 1 degree every 20 ms: about 1.2 s from 60 to 120
void slowMove(int from, int to) {
  int step = to > from ? 1 : -1;
  for (int a = from; a != to + step; a += step) {
    servo.write(a);
    delay(20);
  }
}

void runServo(int pin, const char* name, int blinks) {
  blink(blinks, 300);
  delay(700);
  Serial.printf("%s servo (GPIO%d): moving\n", name, pin);
  servo.setPeriodHertz(50);
  servo.attach(pin, 500, 2400);
  servo.write(90);                     // middle first (it may jump there once)
  delay(800);
  for (int i = 0; i < 3; i++) {
    slowMove(90, HIGH_DEG);
    slowMove(HIGH_DEG, LOW_DEG);
    slowMove(LOW_DEG, 90);
  }
  delay(500);
  servo.detach();
  pinsLow();
  Serial.printf("%s servo: done, no signal\n", name);
  delay(2000);
}

void setup() {
  pinsLow();
  pinMode(PIN_LED, OUTPUT);
  Serial.begin(115200);
  delay(300);
  bool brownout = esp_reset_reason() == ESP_RST_BROWNOUT;
  Serial.printf("\nt0b_servo_auto. Last reset: %s\n", brownout ? "BROWNOUT (the 5 V dropped)" : "normal");
  if (brownout) blink(10, 80);
  delay(3000);                         // time to step back
}

void loop() {
  runServo(PIN_LID, "LID", 1);
  runServo(PIN_BALL, "BALL", 2);
  Serial.println("Pause 4 s");
  delay(4000);
}
