// Runs the real .ino against a fake Arduino API: boot, arm, drive, bumper hit, cliff, TTL stop.
// Build and run from this folder:
//   g++ -std=c++17 -Wall -Wextra -x c++ -I. -I../.. sim_main.cpp -o sim && ./sim
#include "Arduino.h"
#include "../../tr_blu3_drive_bench.ino"

static int failures = 0;
#define EXPECT(cond, msg) do { if (!(cond)) { printf("SIM FAIL: %s\n", msg); failures++; } } while (0)

static void tick(uint32_t ms) { for (uint32_t i = 0; i < ms; i++) { world().ms++; loop(); } }
static void type(const char* s) { world().serialIn += s; }
static bool leftForward() { return world().level[PIN_AIN1] == HIGH && world().level[PIN_AIN2] == LOW && world().duty[PIN_PWMA] > 0; }
static bool leftBrakedOrStopped() { return world().duty[PIN_PWMA] == 255 && world().level[PIN_AIN1] == HIGH && world().level[PIN_AIN2] == HIGH; }

int main() {
  // inputs idle: bumpers released (HIGH, pull-up), IR sees floor (LOW)
  world().level[PIN_BUMP_L] = HIGH; world().level[PIN_BUMP_R] = HIGH;
  world().level[PIN_IR_L] = LOW;    world().level[PIN_IR_R] = LOW;
  setup();
  EXPECT(world().level[PIN_STBY] == LOW, "driver must start in standby");

  tick(50);
  type("f 40 800\n"); tick(20);                    // not armed: must be refused
  EXPECT(!leftForward() && world().level[PIN_STBY] == LOW, "drive refused before arm");

  type("arm\n"); tick(20);
  EXPECT(world().level[PIN_STBY] == HIGH, "arm enables STBY");
  type("f 40 800\n"); tick(400);
  EXPECT(leftForward(), "motor runs forward after arm");
  EXPECT(world().duty[PIN_PWMA] == 40u * 255u / 100u, "duty matches 40 percent");

  world().level[PIN_BUMP_L] = LOW; tick(10);       // bumper hit
  EXPECT(leftBrakedOrStopped(), "bumper stops motor within 10 ms");
  world().level[PIN_BUMP_L] = HIGH; tick(300);
  EXPECT(leftBrakedOrStopped(), "no auto resume after bumper release");

  type("f 40 500\n"); tick(300);
  EXPECT(leftForward(), "new command works after release");
  tick(400);
  EXPECT(leftBrakedOrStopped(), "time limit stops the motor");

  world().level[PIN_IR_R] = HIGH; tick(10);        // right IR loses the floor
  type("f 40 500\n"); tick(50);
  EXPECT(leftBrakedOrStopped(), "forward refused while cliff is active");
  type("b 60 900\n"); tick(500);                   // long enough to ramp up, still within the time limit
  EXPECT(world().level[PIN_AIN1] == LOW && world().level[PIN_AIN2] == HIGH, "backing away allowed");
  EXPECT(world().duty[PIN_PWMA] == 30u * 255u / 100u, "backing speed capped at 30 percent");
  world().level[PIN_IR_R] = LOW; tick(100);

  type("f 100 5000\n"); tick(700);                 // ramps from -30 through 0 up to the 60 % cap
  EXPECT(world().duty[PIN_PWMA] == 60u * 255u / 100u, "speed capped at 60 percent");
  type("x\n"); tick(5);
  EXPECT(leftBrakedOrStopped(), "x stops immediately");
  type("disarm\n"); tick(10);
  EXPECT(world().level[PIN_STBY] == LOW, "disarm puts the driver in standby");

  printf("%s\n", failures ? "SIMULATION FAILED" : "SIMULATION PASSED");
  return failures ? 1 : 0;
}
