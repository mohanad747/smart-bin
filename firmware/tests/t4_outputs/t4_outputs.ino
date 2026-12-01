// Stage 4 (WIRING.md): relay + fan, buzzer. Serial Monitor at 115200.
// The fan changes every 2 s, with one short beep each time it goes ON.
// Type:  flip  = swap the buzzer level     quiet = beeps off / on
//        relay = swap the relay level (HIGH with the 2N2222, LOW for a relay IN wired straight to the pin)
#define PIN_RELAY  26
#define PIN_BUZZER 25

int  relayOn = HIGH;      // RELAY_ON_LEVEL: 30 Nov, relay driven through a 2N2222, fan runs when HIGH
int  onLevel = HIGH;      // BUZZER_ON_LEVEL
bool fan = false, quiet = false;
uint32_t last = 0, beepEnd = 0;

void buzzer(bool on) { digitalWrite(PIN_BUZZER, on ? onLevel : !onLevel); }
void relay(bool on)  { digitalWrite(PIN_RELAY, on ? relayOn : !relayOn); }

void setup() {
  pinMode(PIN_RELAY, OUTPUT);             // pinMode first: this core ignores a digitalWrite before it
  relay(false);
  pinMode(PIN_BUZZER, OUTPUT);
  buzzer(false);
  Serial.begin(115200);
  Serial.println("\nt4_outputs: PASS if what you SEE matches what is printed. Type flip, quiet or relay");
}

void loop() {
  uint32_t now = millis();
  if (now - last >= 2000) {
    last = now;
    fan = !fan;
    relay(fan);
    bool beep = fan && !quiet;
    Serial.printf("FAN %s%s\n", fan ? "ON  (must spin)" : "OFF (must stop)", beep ? "   BUZZER ON for 0.3 s" : "");
    if (!fan) Serial.println("   Does it spin now? Then it is on NC: move the fan wire to NO");
    if (beep) { buzzer(true); beepEnd = now + 300; }
  }
  if (beepEnd && (int32_t)(now - beepEnd) >= 0) { buzzer(false); beepEnd = 0; }
  if (Serial.available()) {
    String s = Serial.readStringUntil('\n');
    s.trim();
    if (s == "flip") {
      onLevel = !onLevel;
      buzzer(false);
      Serial.printf(">>> config.h: #define BUZZER_ON_LEVEL  %s\n", onLevel ? "HIGH" : "LOW");
    } else if (s == "quiet") {
      quiet = !quiet;
      Serial.println(quiet ? ">>> beeps off" : ">>> beeps on");
    } else if (s == "relay") {
      relayOn = !relayOn;
      relay(fan);
      Serial.printf(">>> config.h: #define RELAY_ON_LEVEL  %s\n", relayOn ? "HIGH" : "LOW");
    }
  }
}
