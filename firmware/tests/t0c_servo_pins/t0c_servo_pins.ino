// Pin check for the servos: the SAME slow sweep is sent on 6 pins at once, all the time.
// Move only the servo's ORANGE (signal) wire from pin to pin, no new upload needed.
// Red and brown stay straight on the power board; ESP32 GND joined to the power board GND.
// Library: ESP32Servo. One servo at a time, nothing on the arm.
//
// Pins: D33 and D13 (our servo pins now) and D32, D21, D16, D17 (free pins to compare).
// Sweep: 60 -> 120 -> 60 degrees, 1 degree every 20 ms (about 1.2 s each way), never the ends.
// The blue LED is on while the arm should go up (to 120) and off while it should come down.
// The relay pin is not used here: unplug the fan while testing.
#include <ESP32Servo.h>

#define PIN_LED 2
const int PINS[] = { 33, 13, 32, 21, 16, 17 };
const int N = sizeof(PINS) / sizeof(PINS[0]);
#define LOW_DEG  60
#define HIGH_DEG 120

Servo servos[N];

void writeAll(int deg) {
  for (int i = 0; i < N; i++) servos[i].write(deg);
}

void setup() {
  pinMode(PIN_LED, OUTPUT);
  Serial.begin(115200);
  delay(300);
  for (int i = 0; i < N; i++) {
    servos[i].setPeriodHertz(50);
    servos[i].attach(PINS[i], 500, 2400);
  }
  writeAll(90);
  Serial.println("\nt0c_servo_pins: the same sweep on D33, D13, D32, D21, D16, D17. Move the orange wire.");
  delay(1000);
}

void loop() {
  digitalWrite(PIN_LED, HIGH);
  for (int a = LOW_DEG; a <= HIGH_DEG; a++) { writeAll(a); delay(20); }
  delay(500);
  digitalWrite(PIN_LED, LOW);
  for (int a = HIGH_DEG; a >= LOW_DEG; a--) { writeAll(a); delay(20); }
  delay(500);
}
