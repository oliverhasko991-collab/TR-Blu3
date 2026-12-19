// Host-side unit tests for drive_guard.h
// Build and run:  g++ -std=c++17 -Wall -Wextra -I.. test_drive_guard.cpp -o t && ./t
#include <cstdio>
#include <cstdlib>
#include "drive_guard.h"

using namespace trblu3;

static int fails = 0, checks = 0;
#define CHECK(cond)                                                    \
  do {                                                                 \
    checks++;                                                          \
    if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); fails++; } \
  } while (0)

// Run updates every 10 ms for `ms` milliseconds, return the new time.
static uint32_t run(DriveGuard& g, const GuardInputs& in, uint32_t t, uint32_t ms) {
  for (uint32_t i = 0; i < ms; i += 10) { t += 10; g.update(in, t); }
  return t;
}

int main() {
  const GuardInputs clear;

  { // 1. ramp, cap, and TTL watchdog
    DriveGuard g; uint32_t t = 0; g.update(clear, t);
    g.command(50, 50, 500, t);
    t = run(g, clear, t, 100);  CHECK(abs(g.left() - 20) <= 1);     // 200 %/s * 0.1 s
    t = run(g, clear, t, 200);  CHECK(g.left() == 50 && g.right() == 50);
    t = run(g, clear, t, 190);  CHECK(g.left() == 50);              // t = 490, still running
    t = run(g, clear, t, 20);   CHECK(g.left() == 0 && g.stopReason() == STOP_TTL && !g.active());
  }
  { // 2. speed cap
    DriveGuard g; uint32_t t = 0; g.update(clear, t);
    g.command(100, -100, 1000, t);
    t = run(g, clear, t, 800);  CHECK(g.left() == 60 && g.right() == -60);
  }
  { // 3. TTL is clamped
    DriveGuard g; uint32_t t = 0; g.update(clear, t);
    g.command(40, 40, 100000, t);
    t = run(g, clear, t, 1400); CHECK(g.left() == 40);
    t = run(g, clear, t, 200);  CHECK(g.left() == 0);               // gone by about 1.5 s
  }
  { // 4. bumper: instant stop, no automatic resume, new command works after release
    DriveGuard g; uint32_t t = 0; g.update(clear, t);
    g.command(50, 50, 1500, t); t = run(g, clear, t, 400); CHECK(g.left() == 50);
    GuardInputs b; b.bumperL = true;
    t += 10; g.update(b, t);
    CHECK(g.left() == 0 && g.right() == 0 && g.stopReason() == STOP_BLOCKED && g.blocked());
    CHECK(g.faults() == FAULT_BUMP_L);
    t = run(g, clear, t, 300);  CHECK(g.left() == 0 && !g.active());   // does not resume
    g.command(40, 40, 500, t);
    t = run(g, clear, t, 300);  CHECK(g.left() > 0);
  }
  { // 5. blocked: forward refused, backing away allowed but slow
    DriveGuard g; uint32_t t = 0; g.update(clear, t);
    GuardInputs c; c.cliffR = true;
    g.command(50, 50, 1000, t); t += 10; g.update(c, t);
    CHECK(g.left() == 0 && g.right() == 0 && g.stopReason() == STOP_BLOCKED);
    g.command(-60, -60, 1000, t);
    t = run(g, c, t, 700);      CHECK(g.left() == -30 && g.right() == -30);
    CHECK(g.faults() == FAULT_CLIFF_R);
  }
  { // 6. blocked: spinning in place is refused
    DriveGuard g; uint32_t t = 0; g.update(clear, t);
    GuardInputs c; c.cliffL = true;
    g.command(-40, 40, 1000, t); t = run(g, c, t, 100);
    CHECK(g.left() == 0 && g.right() == 0);
  }
  { // 7. sensor appears while already backing: slow down to escape speed at once
    DriveGuard g; uint32_t t = 0; g.update(clear, t);
    g.command(-50, -50, 1500, t); t = run(g, clear, t, 400); CHECK(g.left() == -50);
    GuardInputs b; b.bumperR = true;
    t += 10; g.update(b, t);    CHECK(g.left() == -30 && g.right() == -30 && g.active());
  }
  { // 8. forward motion with a new reverse command and a sensor active: never keeps going forward
    DriveGuard g; uint32_t t = 0; g.update(clear, t);
    g.command(50, 50, 1500, t); t = run(g, clear, t, 400);
    GuardInputs b; b.bumperL = true; b.bumperR = true;
    t += 10; g.update(b, t);    CHECK(g.left() == 0);
    g.command(-40, -40, 500, t);
    t = run(g, b, t, 200);      CHECK(g.left() <= 0 && g.left() >= -30);
  }
  { // 9. stop() is immediate
    DriveGuard g; uint32_t t = 0; g.update(clear, t);
    g.command(50, 50, 1000, t); t = run(g, clear, t, 300); CHECK(g.left() > 0);
    g.stop();                   CHECK(g.left() == 0 && g.right() == 0 && g.stopReason() == STOP_COMMAND);
  }
  { // 10. millis() wrap-around does not break the watchdog
    DriveGuard g; uint32_t t = 0xFFFFFF00u; g.update(clear, t);
    g.command(40, 40, 500, t);
    t = run(g, clear, t, 400);  CHECK(g.left() == 40);              // crosses 0 during this
    t = run(g, clear, t, 200);  CHECK(g.left() == 0 && g.stopReason() == STOP_TTL);
  }
  { // 11. command with ttl 0 is a stop
    DriveGuard g; uint32_t t = 0; g.update(clear, t);
    g.command(40, 40, 500, t); t = run(g, clear, t, 200);
    g.command(40, 40, 0, t);    CHECK(g.left() == 0 && !g.active());
  }
  { // 12. debounce: short glitch ignored, real press detected, slow release
    Debounce d(3, 50); uint32_t t = 0;
    for (int i = 0; i < 2; i++) { t++; CHECK(!d.update(true, t)); }   // 2 ms glitch
    for (int i = 0; i < 5; i++) { t++; d.update(false, t); }
    CHECK(!d.state());
    bool seen = false;
    for (int i = 0; i < 5; i++) { t++; if (d.update(true, t)) seen = true; }
    CHECK(seen && d.state());                                          // 5 ms press asserts
    for (int i = 0; i < 40; i++) { t++; d.update(false, t); }
    CHECK(d.state());                                                  // 40 ms: still held
    for (int i = 0; i < 20; i++) { t++; d.update(false, t); }
    CHECK(!d.state());                                                 // 60 ms: released
    for (int i = 0; i < 30; i++) { t++; d.update(false, t); }
    t++; d.update(true, t); t++; d.update(true, t);
    for (int i = 0; i < 4; i++) { t++; d.update(true, t); }            // press again
    t++; d.update(false, t); t++; d.update(true, t);                   // 1 ms bounce while pressed
    CHECK(d.state());
  }

  printf("%d checks, %d failed\n", checks, fails);
  return fails ? 1 : 0;
}
