// Stage 2 (WIRING.md): both HC-SR04s. Serial Monitor at 115200.
// #1 fill (TRIG 19 / ECHO 18) and #2 hand (TRIG 23 / ECHO 22) take turns, never together.
// Hold a book at 10, 20 and 30 cm in front of each: each must read within 1 cm.
// The hand sensor opens the lid at 20 cm or closer (HAND_CM in config.h): this test shows "HAND" then.
const int TRIG[] = { 19, 23 };
const int ECHO[] = { 18, 22 };
const char* NAME[] = { "#1 fill", "#2 hand" };

float once(int s) {
  digitalWrite(TRIG[s], LOW);  delayMicroseconds(2);
  digitalWrite(TRIG[s], HIGH); delayMicroseconds(10);
  digitalWrite(TRIG[s], LOW);
  unsigned long us = pulseIn(ECHO[s], HIGH, 25000UL);
  float cm = us * 0.0343f / 2;
  return (us == 0 || cm < 2 || cm > 400) ? NAN : cm;
}

void check(int s) {
  float v[5];
  int n = 0;
  for (int i = 0; i < 5; i++) {
    float d = once(s);
    if (!isnan(d)) v[n++] = d;
    delay(60);                                  // let the echo die out before the next ping
  }
  for (int i = 1; i < n; i++) {                 // small insertion sort
    float x = v[i];
    int j = i - 1;
    while (j >= 0 && v[j] > x) { v[j + 1] = v[j]; j--; }
    v[j + 1] = x;
  }
  if (n >= 3) Serial.printf("%s  PASS: %5.1f cm (%d of 5, spread %.1f cm)%s", NAME[s], v[n / 2], n, v[n - 1] - v[0],
                            s == 1 && v[n / 2] <= 20 ? "  HAND" : "");
  else        Serial.printf("%s  FAIL: %d of 5 echoes. Check VCC 5 V, GND, TRIG/ECHO, divider", NAME[s], n);
}

void setup() {
  Serial.begin(115200);
  for (int s = 0; s < 2; s++) { pinMode(TRIG[s], OUTPUT); digitalWrite(TRIG[s], LOW); pinMode(ECHO[s], INPUT); }
  Serial.println("\nt2_fill: both HC-SR04s, one after the other");
}

void loop() {
  check(0);
  Serial.print("   |   ");
  check(1);
  Serial.println();
  delay(200);
}
