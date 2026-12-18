# MMA7361L accelerometer safety module

Status: WORK IN PROGRESS. `accel_safety.h` is written but has not been tested on hardware or against simulated data yet, and there is no bench sketch yet. Treat thresholds as starting values.

## What it does

Non-blocking (`millis()` only). Learns what "level" looks like, then reports:

- `ACC_TIP`: tilted more than 40 degrees for 300 ms (state is also available as `tipped()`)
- `ACC_BUMP`: sudden jolt above 0.6 g
- `ACC_FREEFALL`: total acceleration below 0.4 g for 80 ms

Works in any mounting orientation because tilt is measured relative to the calibrated level pose.

## Wiring (module to ESP32)

| MMA7361L | ESP32 |
|---|---|
| VCC | 3V3 |
| GND | GND |
| XOUT | GPIO34 |
| YOUT | GPIO35 |
| ZOUT | GPIO32 |
| SL (sleep) | 3V3, keeps the sensor awake (some boards already pull it up; check yours) |
| GS (g-select) | GND for the 1.5 g range (about 800 mV/g) |

GPIO32, 34 and 35 are on ADC1, which keeps working when Wi-Fi is used. Check these pins against the final pin map before wiring.

## Usage sketch

```cpp
#include "accel_safety.h"
AccelSafety accel;

void setup() { accel.begin(); }   // keep the robot still and level for the first second

void loop() {
  accel.update();
  uint8_t e = accel.takeEvents();
  if (accel.tipped() || (e & ACC_FREEFALL)) { /* stop motors now */ }
}
```

## Mounting

Fix the module rigidly in the torso or chassis, not in the head (servos move it) and away from the motors. Average samples because motor vibration is noisy.

## Known gaps

- Not tested yet (needs a simulated-data test and a bench sketch).
- Zero-g offset and sensitivity use nominal values; calibrate per axis if tilt accuracy matters.
- Level calibration happens at boot; booting on a slope gives a wrong reference.
