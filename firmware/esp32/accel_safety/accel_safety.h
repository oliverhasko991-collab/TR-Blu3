// accel_safety.h  -  MMA7361L (analog 3-axis accelerometer) safety module for TR-BLU3 ESP32.
//
// Non-blocking: call accel.update() every loop(); it only samples every sampleIntervalMs.
// No delay() anywhere. Works with any mounting orientation: it learns what "level" looks
// like (startLevelCalibration) and measures tilt relative to that.
//
// Events (read once with takeEvents()):
//   ACC_TIP       robot tilted more than tipDeg for tipHoldMs        (state: tipped())
//   ACC_BUMP      sudden jolt stronger than bumpG (collision / drop on a bump)
//   ACC_FREEFALL  total acceleration near 0 g for freefallMs         (lifted and dropped / falling)
//
// All thresholds are starting values - tune them from the bench-test logs.
#pragma once
#include <Arduino.h>
#include <math.h>

enum AccelEvent : uint8_t {
  ACC_NONE     = 0,
  ACC_BUMP     = 1,
  ACC_FREEFALL = 2,
  ACC_TIP      = 4,
};

struct AccelConfig {
  // ESP32 ADC1 pins only (ADC2 breaks when Wi-Fi is used). 34/35 are input-only, which is fine.
  uint8_t pinX = 34;
  uint8_t pinY = 35;
  uint8_t pinZ = 32;

  // MMA7361L at 3.3 V: 0 g = VCC/2, sensitivity ~800 mV/g in the 1.5 g range (GS pin LOW),
  // ~206 mV/g in the 6 g range (GS pin HIGH).
  float zeroMv = 1650.0f;
  float mvPerG = 800.0f;

  uint16_t sampleIntervalMs = 5;     // 200 Hz
  uint8_t  oversample = 4;           // ADC reads averaged per axis per sample
  float    lpAlpha = 0.05f;          // gravity low-pass (smaller = smoother, slower)

  // Level calibration: robot must stand still on a flat surface.
  uint16_t calSamples = 200;         // about 1 s
  float    calMaxSpreadG = 0.15f;    // magnitude may vary at most this much during calibration

  // Tip-over
  float    tipDeg = 40.0f;
  float    tipClearDeg = 30.0f;      // hysteresis: must fall below this to clear
  uint16_t tipHoldMs = 300;          // must stay tilted this long (ignores short bumps)

  // Bump
  float    bumpG = 0.6f;             // jolt above the slow gravity estimate
  uint16_t bumpHoldoffMs = 300;      // ignore further bumps for this long

  // Free fall
  float    freefallG = 0.4f;
  uint16_t freefallMs = 80;
};

class AccelSafety {
 public:
  explicit AccelSafety(const AccelConfig& c = AccelConfig()) : cfg(c) {}

  void begin() {
    analogReadResolution(12);
    analogSetPinAttenuation(cfg.pinX, ADC_11db);
    analogSetPinAttenuation(cfg.pinY, ADC_11db);
    analogSetPinAttenuation(cfg.pinZ, ADC_11db);
    startLevelCalibration();
  }

  // Robot must be still and level. Finishes inside update(); check levelReady().
  void startLevelCalibration() {
    calState = CAL_RUNNING;
    calCount = 0;
    calSum[0] = calSum[1] = calSum[2] = 0;
    calMagMin = 1e9f;
    calMagMax = -1e9f;
    tippedState = false;
    tipStart = 0;
  }

  void update() {
    uint32_t now = millis();
    if (haveSample && (now - lastSample) < cfg.sampleIntervalMs) return;
    lastSample = now;

    float v[3];
    readG(v);
    float mag = norm3(v);
    lastMag = mag;

    if (!haveSample) {                       // first sample seeds the low-pass
      for (int i = 0; i < 3; i++) lp[i] = v[i];
      haveSample = true;
    }

    if (calState == CAL_RUNNING) {
      for (int i = 0; i < 3; i++) calSum[i] += v[i];
      if (mag < calMagMin) calMagMin = mag;
      if (mag > calMagMax) calMagMax = mag;
      if (++calCount >= cfg.calSamples) finishCalibration();
      for (int i = 0; i < 3; i++) lp[i] += cfg.lpAlpha * (v[i] - lp[i]);
      return;
    }

    // slow gravity estimate and jolt (high-pass) component
    float hp[3];
    for (int i = 0; i < 3; i++) {
      hp[i] = v[i] - lp[i];
      lp[i] += cfg.lpAlpha * (v[i] - lp[i]);
    }
    lastJolt = norm3(hp);

    // ---- bump ----
    if (lastJolt > cfg.bumpG && (now - lastBump) > cfg.bumpHoldoffMs) {
      lastBump = now;
      events |= ACC_BUMP;
    }

    // ---- free fall ----
    if (mag < cfg.freefallG) {
      if (ffStart == 0) ffStart = now ? now : 1;
      else if (!ffLatched && (now - ffStart) >= cfg.freefallMs) {
        ffLatched = true;
        events |= ACC_FREEFALL;
      }
    } else {
      ffStart = 0;
      ffLatched = false;
    }

    // ---- tip-over (needs a level reference) ----
    if (calState == CAL_DONE) {
      float ln = norm3(lp);
      if (ln > 0.2f) {
        float d = (lp[0] * level[0] + lp[1] * level[1] + lp[2] * level[2]) / ln;  // level is unit length
        if (d > 1.0f) d = 1.0f;
        if (d < -1.0f) d = -1.0f;
        lastTilt = acosf(d) * 57.29578f;
      }
      if (!tippedState) {
        if (lastTilt > cfg.tipDeg) {
          if (tipStart == 0) tipStart = now ? now : 1;
          else if ((now - tipStart) >= cfg.tipHoldMs) {
            tippedState = true;
            events |= ACC_TIP;
          }
        } else {
          tipStart = 0;
        }
      } else if (lastTilt < cfg.tipClearDeg) {
        tippedState = false;
        tipStart = 0;
      }
    }
  }

  uint8_t takeEvents() { uint8_t e = events; events = 0; return e; }
  bool    tipped() const { return tippedState; }
  bool    levelReady() const { return calState == CAL_DONE; }
  bool    calibrationFailed() const { return calState == CAL_FAILED; }
  float   tiltDeg() const { return lastTilt; }
  float   magnitudeG() const { return lastMag; }
  float   joltG() const { return lastJolt; }
  const float* gravityG() const { return lp; }   // filtered x,y,z in g

 private:
  enum CalState : uint8_t { CAL_IDLE, CAL_RUNNING, CAL_DONE, CAL_FAILED };

  void readG(float out[3]) {
    const uint8_t pins[3] = {cfg.pinX, cfg.pinY, cfg.pinZ};
    for (int i = 0; i < 3; i++) {
      uint32_t sum = 0;
      for (uint8_t k = 0; k < cfg.oversample; k++) sum += analogReadMilliVolts(pins[i]);
      float mv = (float)sum / cfg.oversample;
      out[i] = (mv - cfg.zeroMv) / cfg.mvPerG;
    }
  }

  static float norm3(const float a[3]) { return sqrtf(a[0] * a[0] + a[1] * a[1] + a[2] * a[2]); }

  void finishCalibration() {
    float avg[3] = {calSum[0] / calCount, calSum[1] / calCount, calSum[2] / calCount};
    float n = norm3(avg);
    bool still = (calMagMax - calMagMin) <= cfg.calMaxSpreadG;
    bool sane = n > 0.5f && n < 1.5f;          // roughly 1 g, otherwise wiring/range is wrong
    if (still && sane) {
      for (int i = 0; i < 3; i++) level[i] = avg[i] / n;
      calState = CAL_DONE;
    } else {
      calState = CAL_FAILED;                    // caller may retry startLevelCalibration()
    }
  }

  AccelConfig cfg;
  CalState calState = CAL_IDLE;
  uint16_t calCount = 0;
  float calSum[3] = {0, 0, 0};
  float calMagMin = 0, calMagMax = 0;
  float level[3] = {0, 0, 1};

  bool haveSample = false;
  uint32_t lastSample = 0;
  float lp[3] = {0, 0, 1};
  float lastMag = 1, lastJolt = 0, lastTilt = 0;

  uint32_t lastBump = 0;
  uint32_t ffStart = 0;
  bool ffLatched = false;
  uint32_t tipStart = 0;
  bool tippedState = false;
  uint8_t events = 0;
};
