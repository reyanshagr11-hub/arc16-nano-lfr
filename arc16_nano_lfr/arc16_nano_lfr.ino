// arc16_nano_lfr - simple line follower for Arduino Nano + ARC-16 sensor bar + TB6612FNG.
// One file: read the ARC-16, calibrate, PD-follow, pivot when the line is lost.
// Board in the IDE: "Arduino Nano", "ATmega328P" (or "ATmega328P (Old Bootloader)" if the upload fails).
//
// Use:  power on -> put it on the line -> press CAL: the robot turns left/right over the line for ~2.5 s
//       (calibration, kept until reset) -> press START -> any button stops it.
// Serial 115200 prints the calibration and, while idle, the line position (mm) twice a second.

// ------------------------------------------------------------------ pins
// On a Nano A6 and A7 are analog INPUT ONLY: A7 is fine for SIG, but never put S0-S3 or E on them.
const uint8_t ARC_S[4] = {A1, A5, A4, A3};   // S0, S1, S2, S3
const uint8_t ARC_EN = A2;                   // E, active LOW
const uint8_t ARC_SIG = A7;                  // analog out of the bar
const bool ARC_FLIP = true;                  // true if mux channel 0 is on the robot's RIGHT (see README to check)

const uint8_t PWMA = 5, AIN1 = 7, AIN2 = 8;   // channel A = LEFT wheel
const uint8_t PWMB = 6, BIN1 = 9, BIN2 = 10;  // channel B = RIGHT wheel
const uint8_t STBY = 4;                       // or wire the driver's STBY straight to 5 V
const bool INV_LEFT = false, INV_RIGHT = false; // set true if that wheel runs backwards

const uint8_t BTN_START = 2, BTN_CAL = 3;      // to GND, internal pull-ups
const uint8_t LED = 13;

// ------------------------------------------------------------------ tuning (duty 0..255)
int   BASE = 120;        // straight speed
int   TURN_MAX = 255;    // cap on |base +- steer|
float KP = 4.0;          // steer per mm of line error
float KD = 25.0;         // steer per mm change per loop (loop = 2 ms)
int   PIVOT_IN = -110, PIVOT_OUT = 150;   // lost line: inner / outer wheel while searching
int   CAL_SPEED = 90;

// sensor x positions in 0.1 mm, left (-) to right (+): the real ARC-16 layout
const int16_t X[16] = {-464, -446, -411, -351, -280, -200, -120, -40, 40, 120, 200, 280, 351, 411, 446, 464};

uint16_t lo[16], hi[16];
uint16_t val[16];               // calibrated 0 (white) .. 1000 (black)
bool calibrated = false;

// ------------------------------------------------------------------ hardware
void selectCh(uint8_t ch) {
  uint8_t m = ARC_FLIP ? 15 - ch : ch;
  for (uint8_t b = 0; b < 4; b++) digitalWrite(ARC_S[b], (m >> b) & 1);
  delayMicroseconds(10);        // mux settle
}

void readRaw(uint16_t *raw) {
  for (uint8_t i = 0; i < 16; i++) { selectCh(i); raw[i] = analogRead(ARC_SIG); }
}

void motor(int l, int r) {      // -255..255
  if (INV_LEFT) l = -l;
  if (INV_RIGHT) r = -r;
  digitalWrite(AIN1, l > 0); digitalWrite(AIN2, l < 0); analogWrite(PWMA, constrain(abs(l), 0, 255));
  digitalWrite(BIN1, r > 0); digitalWrite(BIN2, r < 0); analogWrite(PWMB, constrain(abs(r), 0, 255));
}
void brake() {                  // both inputs HIGH = short brake on the TB6612
  digitalWrite(AIN1, 1); digitalWrite(AIN2, 1); analogWrite(PWMA, 255);
  digitalWrite(BIN1, 1); digitalWrite(BIN2, 1); analogWrite(PWMB, 255);
}

bool pressed(uint8_t pin) { return digitalRead(pin) == LOW; }
void waitRelease() { while (pressed(BTN_START) || pressed(BTN_CAL)) delay(10); delay(50); }

// ------------------------------------------------------------------ calibration
void calibrate() {
  uint16_t raw[16];
  for (uint8_t i = 0; i < 16; i++) { lo[i] = 1023; hi[i] = 0; }
  unsigned long t0 = millis();
  while (millis() - t0 < 2500) {
    unsigned long t = millis() - t0;                     // left, right, right, left: sweeps the bar over the line
    int dir = (t >= 400 && t < 1200) ? 1 : -1;            // 0-0.4 s left, 0.4-1.2 s right, 1.2-2.5 s left
    if (t >= 2000) dir = 1;                               // 2.0-2.5 s back to roughly centred
    motor(dir * CAL_SPEED, -dir * CAL_SPEED);
    readRaw(raw);
    for (uint8_t i = 0; i < 16; i++) { lo[i] = min(lo[i], raw[i]); hi[i] = max(hi[i], raw[i]); }
  }
  motor(0, 0);
  calibrated = true;
  Serial.println(F("ch  white  black"));
  for (uint8_t i = 0; i < 16; i++) {
    Serial.print(i + 1); Serial.print("   "); Serial.print(lo[i]); Serial.print("   "); Serial.print(hi[i]);
    if (hi[i] < lo[i] + 100) { Serial.print(F("   <- low contrast")); calibrated = false; }
    Serial.println();
  }
  Serial.println(calibrated ? F("CAL OK") : F("CAL FAILED - check wiring / height"));
}

// Reads all sensors; returns true if a line is seen, pos = line centre in 0.1 mm (+ = right).
bool readLine(int16_t &pos) {
  uint16_t raw[16];
  readRaw(raw);
  int32_t sum = 0, wsum = 0;
  for (uint8_t i = 0; i < 16; i++) {
    int32_t d = (int32_t)raw[i] - lo[i];                 // ARC-16: higher reading = darker
    int32_t span = max(1, (int)(hi[i] - lo[i]));
    val[i] = constrain(d * 1000 / span, 0, 1000);
    if (val[i] > 200) { sum += val[i]; wsum += (int32_t)val[i] * X[i]; }   // ignore near-white noise
  }
  if (sum < 400) return false;                            // less than about half a sensor dark: no line
  pos = wsum / sum;
  return true;
}

// ------------------------------------------------------------------ run
void run() {
  int16_t pos = 0, last = 0;
  bool hadLine = false;                                   // no D kick on the first reading or after a search
  int8_t lastSide = 1;
  waitRelease();
  delay(300);
  while (true) {
    unsigned long t = micros();
    if (pressed(BTN_START) || pressed(BTN_CAL)) break;
    if (readLine(pos)) {
      if (!hadLine) { last = pos; hadLine = true; }
      float e = pos / 10.0;                               // mm, + = line to the right
      float steer = KP * e + KD * (pos - last) / 10.0;
      last = pos;
      if (pos > 50) lastSide = 1; else if (pos < -50) lastSide = -1;
      int l = constrain(BASE + (int)steer, -TURN_MAX, TURN_MAX);
      int r = constrain(BASE - (int)steer, -TURN_MAX, TURN_MAX);
      motor(l, r);
    } else {                                              // lost: pivot towards where the line was last seen
      hadLine = false;
      if (lastSide > 0) motor(PIVOT_OUT, PIVOT_IN); else motor(PIVOT_IN, PIVOT_OUT);
    }
    while (micros() - t < 2000) {}                        // 500 Hz loop
  }
  brake(); delay(150); motor(0, 0);
  waitRelease();
}

// ------------------------------------------------------------------ setup / loop
void setup() {
  Serial.begin(115200);
  ADCSRA = (ADCSRA & ~0x07) | 0x05;                       // ADC clock 500 kHz: 16 sensors fit in the 2 ms loop
  for (uint8_t b = 0; b < 4; b++) pinMode(ARC_S[b], OUTPUT);
  pinMode(ARC_EN, OUTPUT); digitalWrite(ARC_EN, LOW);     // mux on
  pinMode(AIN1, OUTPUT); pinMode(AIN2, OUTPUT); pinMode(PWMA, OUTPUT);
  pinMode(BIN1, OUTPUT); pinMode(BIN2, OUTPUT); pinMode(PWMB, OUTPUT);
  pinMode(STBY, OUTPUT); digitalWrite(STBY, HIGH);        // driver on
  pinMode(BTN_START, INPUT_PULLUP); pinMode(BTN_CAL, INPUT_PULLUP);
  pinMode(LED, OUTPUT);
  motor(0, 0);
  Serial.println(F("ARC-16 Nano LFR. CAL = calibrate, START = run, any button = stop."));
}

void loop() {
  static unsigned long tPrint = 0;
  digitalWrite(LED, calibrated ? HIGH : (millis() / 250) % 2);   // blinking = not calibrated
  if (pressed(BTN_CAL)) { waitRelease(); delay(300); calibrate(); }
  if (pressed(BTN_START)) {
    if (calibrated) run();
    else { Serial.println(F("Calibrate first (CAL).")); waitRelease(); }
  }
  if (calibrated && millis() - tPrint > 500) {
    tPrint = millis();
    int16_t pos;
    if (readLine(pos)) { Serial.print(F("line at ")); Serial.print(pos / 10.0, 1); Serial.println(F(" mm")); }
    else Serial.println(F("no line"));
  }
}
