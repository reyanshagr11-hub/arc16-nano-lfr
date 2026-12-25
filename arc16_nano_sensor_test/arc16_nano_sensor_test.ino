// arc16_nano_sensor_test - reads all 16 sensors of the TechGeeks ARC-16 on an Arduino NANO (sensor test on its own).
// Board in the IDE: "Arduino Nano", Processor "ATmega328P" (clones: "ATmega328P (Old Bootloader)" if upload fails).
//
// Wiring: E A2, S3 A3, S2 A4, S1 A5, S0 A1, SIG A7 (A6/A7 are input only on a Nano: no S0-S3 or E there).
// ARC-16 VCC -> Nano 5V, GND -> Nano GND. USB power is enough.
//
// Serial Monitor 115200, "Newline". Commands:
//   r = raw numbers 0-1023 for all 16 sensors (default)
//   b = bar view, one character per sensor (easier to see the line move)
//   c = calibrate: for 5 s slide the sensor slowly across the line (both ways); prints white/black/range per sensor
//   p = after c: each sensor 0-8 (8 = line) and the line position in mm (-46 ... +46, 0 = centre)
//   d = wiring check: put the line under the sensor, then d. Shows whether each select wire (S0-S3) works
//   s = pause / resume printing

const uint8_t PIN_S[4] = {A1, A5, A4, A3};   // S0, S1, S2, S3
const uint8_t PIN_EN = A2;                   // E, active LOW
const uint8_t PIN_SIG = A7;                  // analog out of the mux
// sensor x positions in 0.1 mm, by mux channel: the real ARC-16 layout (not evenly spaced)
const int16_t X[16] = {-464, -446, -411, -351, -280, -200, -120, -40, 40, 120, 200, 280, 351, 411, 446, 464};

int raw[16];
int minV[16], maxV[16];
bool calibrated = false;
bool printing = true;
char mode = 'r';

int readChannel(uint8_t ch) {
  for (uint8_t i = 0; i < 4; i++) digitalWrite(PIN_S[i], (ch >> i) & 1);
  delayMicroseconds(10);                     // let the mux and the sensor settle
  analogRead(PIN_SIG);                       // first reading after switching can be stale: throw it away
  return analogRead(PIN_SIG);
}

void readAll() {
  for (uint8_t ch = 0; ch < 16; ch++) raw[ch] = readChannel(ch);
}

void calibrate() {
  Serial.println(F("Calibrating for 5 s: slide the sensor slowly across the line (both ways)..."));
  for (uint8_t i = 0; i < 16; i++) { minV[i] = 1023; maxV[i] = 0; }
  unsigned long t0 = millis();
  while (millis() - t0 < 5000) {
    readAll();
    for (uint8_t i = 0; i < 16; i++) {
      if (raw[i] < minV[i]) minV[i] = raw[i];
      if (raw[i] > maxV[i]) maxV[i] = raw[i];
    }
  }
  calibrated = true;
  Serial.println(F("ch  white  black  range"));
  uint8_t weak = 0;
  for (uint8_t i = 0; i < 16; i++) {
    Serial.print(i < 10 ? F(" ") : F("")); Serial.print(i);
    Serial.print(F("   ")); Serial.print(minV[i]);
    Serial.print(F("   ")); Serial.print(maxV[i]);
    Serial.print(F("   ")); Serial.print(maxV[i] - minV[i]);
    if (maxV[i] - minV[i] < 100) { Serial.print(F("   <-- small: too high, or it never crossed the line")); weak++; }
    Serial.println();
  }
  Serial.print(F("Sensors with range < 100: ")); Serial.print(weak);
  Serial.println(weak ? F("  (CAL in arc16_nano_lfr fails below 100)") : F("  -> all good"));
}

int scaled(uint8_t i) {                      // 0 = white, 1000 = black
  long range = maxV[i] - minV[i];
  if (range < 1) return 0;
  long v = (long)(raw[i] - minV[i]) * 1000 / range;
  return (int)constrain(v, 0, 1000);
}

// Each select wire splits the 16 channels into 8 pairs that differ only in that bit. If the wire is broken / on
// the wrong pin, both channels of every pair read the SAME sensor -> the pairs read (almost) the same.
void wiringCheck() {
  readAll();
  int lo = 1023, hi = 0;
  for (uint8_t i = 0; i < 16; i++) { lo = min(lo, raw[i]); hi = max(hi, raw[i]); }
  if (hi - lo < 100) {
    Serial.println(F("Readings are all alike: put the line under PART of the sensor first, then d again."));
    return;
  }
  for (uint8_t b = 0; b < 4; b++) {
    long diff = 0;
    for (uint8_t ch = 0; ch < 16; ch++)
      if (!(ch & (1 << b))) diff += abs(raw[ch] - raw[ch | (1 << b)]);
    Serial.print(F("S")); Serial.print(b); Serial.print(F(": pairs differ by ")); Serial.print(diff / 8);
    Serial.println(diff / 8 < 8 ? F("  <-- looks DEAD: check this wire / pin") : F("  ok"));
  }
  Serial.println(F("(Only a bit whose pairs straddle the line edge shows a big number; if one says DEAD,"));
  Serial.println(F(" move the line a little and run d again before trusting it.)"));
}

void setup() {
  for (uint8_t i = 0; i < 4; i++) { pinMode(PIN_S[i], OUTPUT); digitalWrite(PIN_S[i], LOW); }
  pinMode(PIN_EN, OUTPUT);
  digitalWrite(PIN_EN, LOW);                 // enable the mux
  pinMode(PIN_SIG, INPUT);
  Serial.begin(115200);
  Serial.println(F("ARC-16 on Nano. r raw, b bars, c calibrate, p position, d wiring check, s pause"));
  Serial.println(F("Pins: E A2, S3 A3, S2 A4, S1 A5, S0 A1 (NOT A6), SIG A7"));
}

void loop() {
  if (Serial.available()) {
    char c = Serial.read();
    if (c == 'r' || c == 'b') mode = c;
    if (c == 'p') {
      if (calibrated) mode = 'p';
      else Serial.println(F("Calibrate first: send c"));
    }
    if (c == 'c') calibrate();
    if (c == 'd') wiringCheck();
    if (c == 's') printing = !printing;
  }

  static unsigned long last = 0;
  if (!printing || millis() - last < 150) return;
  last = millis();
  readAll();

  if (mode == 'r') {
    for (uint8_t i = 0; i < 16; i++) {
      if (raw[i] < 1000) Serial.print(' ');
      if (raw[i] < 100) Serial.print(' ');
      if (raw[i] < 10) Serial.print(' ');
      Serial.print(raw[i]);
      Serial.print(' ');
    }
    Serial.println();
  } else if (mode == 'b') {
    const char lv[] = " .:-=+*#";            // low ... high reading
    Serial.print('|');
    for (uint8_t i = 0; i < 16; i++) Serial.print(lv[raw[i] >> 7]);
    Serial.println('|');
  } else {
    // calibrated 0-8 per sensor and the line position (weighted average of the dark sensors)
    long sum = 0, wsum = 0, avgAll = 0;
    int v[16];
    for (uint8_t i = 0; i < 16; i++) { v[i] = scaled(i); avgAll += v[i]; }
    bool blackLow = (avgAll / 16) > 500;     // mostly-white floor reading high means black reads low
    for (uint8_t i = 0; i < 16; i++) {
      int s = blackLow ? 1000 - v[i] : v[i];
      if (s < 200) s = 0;                    // ignore the white background
      sum += s;
      wsum += (long)s * X[i];
      Serial.print(s / 112);                 // 0-8 per sensor
    }
    if (sum > 0) { Serial.print(F("   pos ")); Serial.print(wsum / sum / 10); Serial.println(F(" mm")); }
    else Serial.println(F("   no line"));
  }
}
