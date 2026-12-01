// ADC check for the MQ-2 input. Serial Monitor at 115200. Nothing to type.
// Every second it reads D34 (the MQ-2 pin) and its neighbours VP, VN, D35, D32, in two ways:
//   raw = 0..4095 like the firmware uses, mV = the ESP32's own calibrated millivolts.
// Compare "D34 mV" with the multimeter at the resistor joint: they should match.
// If the MQ-2 number shows up on a neighbour instead, the wire sits in that hole.

const int   PINS[]  = { 36, 39, 34, 35, 32 };
const char* NAMES[] = { "VP", "VN", "D34", "D35", "D32" };
const int   N = 5;

void setup() {
  Serial.begin(115200);
  delay(300);
  analogReadResolution(12);
  analogSetAttenuation(ADC_11db);           // same settings as the bin firmware and t3_sensors
  Serial.println("\nt0e_adc_check: raw (0..4095) and mV on VP, VN, D34, D35, D32");
}

void loop() {
  for (int i = 0; i < N; i++) {
    long sum = 0;
    for (int k = 0; k < 16; k++) { sum += analogRead(PINS[i]); delay(2); }
    Serial.printf("%-3s raw %4ld  %4d mV   ", NAMES[i], sum / 16, analogReadMilliVolts(PINS[i]));
  }
  Serial.println();
  delay(1000);
}
