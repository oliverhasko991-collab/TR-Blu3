// drive_guard.h - hardware-independent drive safety logic for TR-BLU3 (runs on the ESP32).
//
// No Arduino calls in here, so the same file is unit-tested on a PC (see test_drive_guard.cpp).
//
// Rules enforced:
//  1. Every wheel command has a time limit (TTL). When it runs out the motors stop by themselves.
//     This is the "Pi went silent" watchdog.
//  2. Speed is capped (maxPct) and changes are ramped (rampPctPerSec), so the driver and the
//     power supply are not hit with instant full-power steps.
//  3. A bumper or cliff sensor that is active stops the motors in the same update, cancels the
//     running command (it does NOT resume when the sensor releases; a new command is needed),
//     and blocks everything except slowly backing away (escapeMaxPct).
//  4. Sensors are debounced asymmetrically: fast to trigger, slow to release.
//
// Speeds are percent of full power per wheel, -100..100, negative = backwards.
#pragma once
#include <stdint.h>
#include <math.h>

namespace trblu3 {

struct GuardConfig {
  int      maxPct = 60;              // hard cap for any wheel command
  int      escapeMaxPct = 30;        // speed cap for backing away while a sensor is active
  uint32_t maxTtlMs = 1500;          // longest a single command may run
  float    rampPctPerSec = 200.0f;   // acceleration limit (0 to 100 in half a second)
};

struct GuardInputs {                 // already debounced: true = active
  bool bumperL = false;
  bool bumperR = false;
  bool cliffL = false;
  bool cliffR = false;
};

enum StopReason : uint8_t { STOP_NONE = 0, STOP_COMMAND = 1, STOP_TTL = 2, STOP_BLOCKED = 3 };

enum FaultBits : uint8_t { FAULT_BUMP_L = 1, FAULT_BUMP_R = 2, FAULT_CLIFF_L = 4, FAULT_CLIFF_R = 8 };

// Fast to trigger (assertMs), slow to release (releaseMs).
class Debounce {
 public:
  explicit Debounce(uint16_t assertMs = 3, uint16_t releaseMs = 50)
      : assertMs_(assertMs), releaseMs_(releaseMs) {}

  bool update(bool raw, uint32_t now) {
    if (raw) {
      fallen_ = false;
      if (!rising_) { rising_ = true; riseAt_ = now; }
      if (!state_ && (uint32_t)(now - riseAt_) >= assertMs_) state_ = true;
    } else {
      rising_ = false;
      if (!fallen_) { fallen_ = true; fallAt_ = now; }
      if (state_ && (uint32_t)(now - fallAt_) >= releaseMs_) state_ = false;
    }
    return state_;
  }
  bool state() const { return state_; }

 private:
  uint16_t assertMs_, releaseMs_;
  bool state_ = false, rising_ = false, fallen_ = false;
  uint32_t riseAt_ = 0, fallAt_ = 0;
};

class DriveGuard {
 public:
  explicit DriveGuard(const GuardConfig& c = GuardConfig()) : cfg_(c) {}

  // Ask for wheel speeds for ttlMs milliseconds. Replaces any running command.
  void command(int left, int right, uint32_t ttlMs, uint32_t now) {
    if (ttlMs == 0) { stop(); return; }
    cmdL_ = clampInt(left, -cfg_.maxPct, cfg_.maxPct);
    cmdR_ = clampInt(right, -cfg_.maxPct, cfg_.maxPct);
    cmdTtl_ = ttlMs > cfg_.maxTtlMs ? cfg_.maxTtlMs : ttlMs;
    cmdStart_ = now;
    active_ = true;
  }

  // Immediate stop.
  void stop() {
    active_ = false;
    curL_ = curR_ = 0.0f;
    stopReason_ = STOP_COMMAND;
  }

  // Call often (every loop). Updates outputs for this instant.
  void update(const GuardInputs& in, uint32_t now) {
    float dt = started_ ? (float)(uint32_t)(now - lastUpdate_) * 0.001f : 0.0f;
    started_ = true;
    lastUpdate_ = now;
    if (dt > 0.05f) dt = 0.05f;

    faults_ = (uint8_t)((in.bumperL ? FAULT_BUMP_L : 0) | (in.bumperR ? FAULT_BUMP_R : 0) |
                        (in.cliffL ? FAULT_CLIFF_L : 0) | (in.cliffR ? FAULT_CLIFF_R : 0));
    blocked_ = faults_ != 0;

    if (active_ && (uint32_t)(now - cmdStart_) >= cmdTtl_) {   // watchdog: command ran out
      active_ = false;
      stopReason_ = STOP_TTL;
    }

    float tl = 0.0f, tr = 0.0f;
    const float lim = -(float)cfg_.escapeMaxPct;
    if (active_) {
      tl = (float)cmdL_;
      tr = (float)cmdR_;
      if (blocked_) {
        if (cmdL_ <= 0 && cmdR_ <= 0) {          // backing away is the only thing allowed
          if (tl < lim) tl = lim;
          if (tr < lim) tr = lim;
        } else {                                 // anything else: cancel the command for good
          active_ = false;
          stopReason_ = STOP_BLOCKED;
        }
      }
    }

    if (!active_) {                              // no command, or it was cancelled: hard stop
      curL_ = curR_ = 0.0f;
      return;
    }

    if (blocked_) {                              // never keep going forward, never exceed escape speed
      if (curL_ > 0.0f) curL_ = 0.0f;
      if (curR_ > 0.0f) curR_ = 0.0f;
      if (curL_ < lim) curL_ = lim;
      if (curR_ < lim) curR_ = lim;
    }

    const float step = cfg_.rampPctPerSec * dt;
    curL_ = slew(curL_, tl, step);
    curR_ = slew(curR_, tr, step);
  }

  int  left() const { return (int)lroundf(curL_); }
  int  right() const { return (int)lroundf(curR_); }
  bool active() const { return active_; }
  bool blocked() const { return blocked_; }
  uint8_t faults() const { return faults_; }
  StopReason stopReason() const { return stopReason_; }

 private:
  static int clampInt(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }
  static float slew(float cur, float target, float step) {
    float d = target - cur;
    if (d > step) return cur + step;
    if (d < -step) return cur - step;
    return target;
  }

  GuardConfig cfg_;
  int cmdL_ = 0, cmdR_ = 0;
  uint32_t cmdTtl_ = 0, cmdStart_ = 0;
  bool active_ = false;
  float curL_ = 0.0f, curR_ = 0.0f;
  bool started_ = false;
  uint32_t lastUpdate_ = 0;
  bool blocked_ = false;
  uint8_t faults_ = 0;
  StopReason stopReason_ = STOP_NONE;
};

}  // namespace trblu3
