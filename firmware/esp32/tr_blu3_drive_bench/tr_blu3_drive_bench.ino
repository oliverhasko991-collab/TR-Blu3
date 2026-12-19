// TR-BLU3 drive bench test: TB6612FNG motor driver + 2 bumper switches + 2 IR cliff sensors.
//
// Standalone sketch for bringing the hardware up from the USB serial monitor (115200 baud, newline).
// It does not touch the servos, buzzer or the Pi UART; merge it into the main firmware later.
//
// Safety logic lives in drive_guard.h (unit-tested on a PC). This file only reads pins and drives pins.
// Motors stay OFF until you type "arm". Every drive command has a time limit and stops by itself.
//
// Commands:
//   arm / disarm              enable / disable the driver (STBY pin)
//   f <pct> <ms>              forward      e.g.  f 40 800
//   b <pct> <ms>              backward
//   l <pct> <ms>              spin left in place
//   r <pct> <ms>              spin right in place
//   d <left> <right> <ms>     free wheel speeds, -100..100  e.g.  d 35 0 500  (left motor only)
//   x                         stop now
//   s                         print status and raw sensor levels
//   help
//
// Arduino-ESP32 core 2.x and 3.x are both supported for PWM.

#include "drive_guard.h"
using namespace trblu3;

// ------------------------------------------------------------------ pins (see docs/pin-map.md)
// TB6612FNG: channel A = LEFT motor, channel B = RIGHT motor
#define PIN_PWMA 26
#define PIN_AIN1 27
#define PIN_AIN2 14
#define PIN_PWMB 33
#define PIN_BIN1 13
#define PIN_BIN2 4
#define PIN_STBY 23

#define PIN_BUMP_L 21   // switch between pin and GND, internal pull-up
#define PIN_BUMP_R 22
#define PIN_IR_L   36   // input-only pin, IR module digital OUT
#define PIN_IR_R   39

// ------------------------------------------------------------------ polarity and direction
// Change these after the bench test if something reads or spins the wrong way.
const uint8_t BUMPER_PRESSED_LEVEL = LOW;    // NO contact to GND: pressed = LOW. NC contact: HIGH.
const uint8_t IR_FLOOR_LEVEL       = LOW;    // typical reflective module: LOW = surface seen (floor present)
const bool    INVERT_LEFT          = false;  // flip if the left motor turns the wrong way
const bool    INVERT_RIGHT         = false;
const bool    BRAKE_ON_STOP        = true;   // true: short brake, false: coast

const uint32_t PWM_FREQ = 20000;
const uint8_t  PWM_BITS = 8;

// ------------------------------------------------------------------ state
GuardConfig gcfg;                 // defaults: max 60 %, escape 30 %, TTL max 1.5 s, ramp 200 %/s
DriveGuard  guard(gcfg);
Debounce dbBumpL(3, 50), dbBumpR(3, 50), dbCliffL(3, 50), dbCliffR(3, 50);

bool armed = false;
GuardInputs inputs;
GuardInputs lastInputs;
bool lastActive = false;
bool floorWarned = false;

char lineBuf[64];
uint8_t lineLen = 0;

// ------------------------------------------------------------------ PWM helpers (core 2.x / 3.x)
#if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 3
  void pwmBegin(uint8_t pin, uint8_t) { ledcAttach(pin, PWM_FREQ, PWM_BITS); ledcWrite(pin, 0); }
  void pwmWrite(uint8_t pin, uint8_t, uint32_t duty) { ledcWrite(pin, duty); }
#else
  void pwmBegin(uint8_t pin, uint8_t ch) { ledcSetup(ch, PWM_FREQ, PWM_BITS); ledcAttachPin(pin, ch); ledcWrite(ch, 0); }
  void pwmWrite(uint8_t, uint8_t ch, uint32_t duty) { ledcWrite(ch, duty); }
#endif

void setMotor(uint8_t pwmPin, uint8_t in1, uint8_t in2, uint8_t ch, int pct, bool invert) {
  if (invert) pct = -pct;
  uint32_t duty = (uint32_t)abs(pct) * 255u / 100u;
  if (pct > 0) {
    digitalWrite(in1, HIGH); digitalWrite(in2, LOW);  pwmWrite(pwmPin, ch, duty);
  } else if (pct < 0) {
    digitalWrite(in1, LOW);  digitalWrite(in2, HIGH); pwmWrite(pwmPin, ch, duty);
  } else if (BRAKE_ON_STOP) {
    digitalWrite(in1, HIGH); digitalWrite(in2, HIGH); pwmWrite(pwmPin, ch, 255);   // short brake
  } else {
    digitalWrite(in1, LOW);  digitalWrite(in2, LOW);  pwmWrite(pwmPin, ch, 0);     // coast
  }
}

void applyMotors(int left, int right) {
  setMotor(PIN_PWMA, PIN_AIN1, PIN_AIN2, 0, left,  INVERT_LEFT);
  setMotor(PIN_PWMB, PIN_BIN1, PIN_BIN2, 1, right, INVERT_RIGHT);
}

void setArmed(bool on) {
  armed = on;
  digitalWrite(PIN_STBY, on ? HIGH : LOW);
  if (!on) { guard.stop(); applyMotors(0, 0); }
  Serial.println(on ? "ARMED (driver enabled)" : "DISARMED (driver in standby)");
}

// ------------------------------------------------------------------ sensors
void readSensors(uint32_t now) {
  inputs.bumperL = dbBumpL.update(digitalRead(PIN_BUMP_L) == BUMPER_PRESSED_LEVEL, now);
  inputs.bumperR = dbBumpR.update(digitalRead(PIN_BUMP_R) == BUMPER_PRESSED_LEVEL, now);
  inputs.cliffL  = dbCliffL.update(digitalRead(PIN_IR_L) != IR_FLOOR_LEVEL, now);
  inputs.cliffR  = dbCliffR.update(digitalRead(PIN_IR_R) != IR_FLOOR_LEVEL, now);
}

void printStatus() {
  Serial.printf("STATUS armed=%d active=%d L=%d R=%d | bump L%d R%d | cliff L%d R%d | raw bumpL=%d bumpR=%d irL=%d irR=%d\n",
                armed, guard.active(), guard.left(), guard.right(),
                inputs.bumperL, inputs.bumperR, inputs.cliffL, inputs.cliffR,
                digitalRead(PIN_BUMP_L), digitalRead(PIN_BUMP_R), digitalRead(PIN_IR_L), digitalRead(PIN_IR_R));
}

void printEvents() {
  if (inputs.bumperL != lastInputs.bumperL) Serial.printf("EVENT bumper LEFT %s\n",  inputs.bumperL ? "PRESSED" : "released");
  if (inputs.bumperR != lastInputs.bumperR) Serial.printf("EVENT bumper RIGHT %s\n", inputs.bumperR ? "PRESSED" : "released");
  if (inputs.cliffL  != lastInputs.cliffL)  Serial.printf("EVENT cliff LEFT %s\n",   inputs.cliffL ? "CLIFF" : "floor");
  if (inputs.cliffR  != lastInputs.cliffR)  Serial.printf("EVENT cliff RIGHT %s\n",  inputs.cliffR ? "CLIFF" : "floor");
  lastInputs = inputs;

  bool active = guard.active();
  if (lastActive && !active) {
    const char* why = guard.stopReason() == STOP_TTL ? "time limit reached"
                    : guard.stopReason() == STOP_BLOCKED ? "BLOCKED by bumper/cliff"
                    : "stop command";
    Serial.printf("STOPPED: %s\n", why);
  }
  lastActive = active;
}

// ------------------------------------------------------------------ commands
void drive(int l, int r, uint32_t ms, uint32_t now) {
  if (!armed) { Serial.println("REFUSED: not armed (type: arm)"); return; }
  guard.command(l, r, ms, now);
  Serial.printf("OK drive L=%d R=%d for %lu ms (caps: speed %d %%, time %lu ms)\n",
                l, r, (unsigned long)ms, gcfg.maxPct, (unsigned long)gcfg.maxTtlMs);
}

void printHelp() {
  Serial.println("Commands: arm | disarm | f/b/l/r <pct> <ms> | d <left> <right> <ms> | x | s | help");
}

void handleLine(char* line, uint32_t now) {
  char cmd[12] = {0};
  int a = 0, b = 0;
  long c = 0;
  int n = sscanf(line, "%11s %d %d %ld", cmd, &a, &b, &c);
  if (n < 1) return;

  if (!strcmp(cmd, "arm")) setArmed(true);
  else if (!strcmp(cmd, "disarm")) setArmed(false);
  else if (!strcmp(cmd, "x")) { guard.stop(); applyMotors(0, 0); Serial.println("OK stop"); }
  else if (!strcmp(cmd, "s")) printStatus();
  else if (!strcmp(cmd, "help")) printHelp();
  else if ((!strcmp(cmd, "f") || !strcmp(cmd, "b") || !strcmp(cmd, "l") || !strcmp(cmd, "r")) && n >= 3) {
    int p = abs(a);
    uint32_t ms = (b > 0) ? (uint32_t)b : 0;
    if (cmd[0] == 'f') drive(p, p, ms, now);
    else if (cmd[0] == 'b') drive(-p, -p, ms, now);
    else if (cmd[0] == 'l') drive(-p, p, ms, now);
    else drive(p, -p, ms, now);
  }
  else if (!strcmp(cmd, "d") && n >= 4) drive(a, b, (c > 0) ? (uint32_t)c : 0, now);
  else Serial.println("?? unknown or incomplete command (type: help)");
}

void handleSerial(uint32_t now) {
  while (Serial.available()) {
    char ch = (char)Serial.read();
    if (ch == '\r') continue;
    if (ch == '\n') {
      lineBuf[lineLen] = 0;
      if (lineLen) handleLine(lineBuf, now);
      lineLen = 0;
    } else if (lineLen < sizeof(lineBuf) - 1) {
      lineBuf[lineLen++] = ch;
    }
  }
}

// ------------------------------------------------------------------ Arduino entry points
void setup() {
  // Driver off first, before anything else can glitch the pins.
  pinMode(PIN_STBY, OUTPUT);  digitalWrite(PIN_STBY, LOW);
  pinMode(PIN_AIN1, OUTPUT);  digitalWrite(PIN_AIN1, LOW);
  pinMode(PIN_AIN2, OUTPUT);  digitalWrite(PIN_AIN2, LOW);
  pinMode(PIN_BIN1, OUTPUT);  digitalWrite(PIN_BIN1, LOW);
  pinMode(PIN_BIN2, OUTPUT);  digitalWrite(PIN_BIN2, LOW);
  pwmBegin(PIN_PWMA, 0);
  pwmBegin(PIN_PWMB, 1);

  pinMode(PIN_BUMP_L, INPUT_PULLUP);
  pinMode(PIN_BUMP_R, INPUT_PULLUP);
  pinMode(PIN_IR_L, INPUT);
  pinMode(PIN_IR_R, INPUT);

  Serial.begin(115200);
  delay(300);
  Serial.println();
  Serial.println("TR-BLU3 drive bench. Motors are OFF. Type 'help'. Type 'arm' to enable the driver.");
  printStatus();
}

void loop() {
  uint32_t now = millis();
  readSensors(now);
  handleSerial(now);
  guard.update(inputs, now);

  if (armed) applyMotors(guard.left(), guard.right());
  else       applyMotors(0, 0);

  printEvents();

  // One hint if a cliff sensor reads "cliff" shortly after boot: usually wrong polarity or tilted sensor.
  if (!floorWarned && now > 1000) {
    floorWarned = true;
    if (inputs.cliffL || inputs.cliffR) {
      Serial.println("WARNING: a cliff sensor reads CLIFF at start. Robot on the floor? Sensor aimed at the floor? "
                     "If the floor is seen but it still says CLIFF, flip IR_FLOOR_LEVEL. Driving stays blocked until fixed.");
    }
  }
}
