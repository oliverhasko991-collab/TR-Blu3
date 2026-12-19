# TR-BLU3 drive bench: TB6612FNG driver, bumpers and IR cliff sensors

Standalone ESP32 sketch for bringing up the motor driver and the stop sensors from the USB serial monitor.
It does not use the servos, buzzer or Pi UART, so it cannot break the working tracking firmware. Merge it later.

Status: the safety logic (`drive_guard.h`) passes 32 unit tests and the whole sketch passes a simulation on a PC
with fake pins (see "Tests"). It has NOT been compiled for a real ESP32 and NOT run on your hardware yet.
Expect to adjust polarity and direction constants during the first bench test.

## Files

- `tr_blu3_drive_bench.ino` the sketch (open this folder in the Arduino IDE; keep both files together)
- `drive_guard.h` safety logic, no Arduino calls
- `test/` unit tests and the PC simulation

## What it enforces

- Motors stay off until you type `arm`; `disarm` or `x` stops at once.
- Every drive command has a time limit (maximum 1.5 s) and stops by itself. This is the watchdog for later, when the Pi sends commands.
- Speed cap 60 %, gentle ramp (0 to 100 % in half a second), brake on stop.
- A pressed bumper or an IR "cliff" stops the motors in the same loop pass and cancels the command. It does not resume when the sensor clears; you must send a new command.
- While a bumper or cliff is active, only backing away is allowed, and only at 30 % speed. Forward and spinning are refused.
- Sensors are debounced: 3 ms to trigger, 50 ms to release.

## Wiring

Check pins against `docs/pin-map.md` before changing anything.

### TB6612FNG

| TB6612FNG | Connect to |
|---|---|
| VM | motor supply +, matching your motors (TT motors are usually rated 3-6 V; the driver accepts 4.5-13.5 V) |
| VCC | ESP32 3V3 |
| GND (any) | motor supply GND and ESP32 GND, all joined |
| PWMA / AIN1 / AIN2 | GPIO26 / GPIO27 / GPIO14 (left motor) |
| PWMB / BIN1 / BIN2 | GPIO33 / GPIO13 / GPIO4 (right motor) |
| STBY | GPIO23, plus a 10 k resistor from STBY to GND |
| AO1, AO2 | left motor |
| BO1, BO2 | right motor |

Power notes:
- Do not power the motors from the ESP32 5 V pin or the USB port. Use a separate supply (bench supply with current limit, or battery at the motor voltage).
- Put a 100-470 uF capacitor across VM and GND right at the driver.
- The ESP32 runs from USB during the bench test so the serial monitor stays connected.
- The Raspberry Pi is not needed for this test.

### Bumper switches

| Switch contact | Connect to |
|---|---|
| COM | GND |
| NO | GPIO21 (left) / GPIO22 (right) |

Pressed reads LOW (internal pull-up). If you wire the NC contact instead (a broken wire then counts as "pressed", which is the safer failure), set `BUMPER_PRESSED_LEVEL = HIGH`.

### IR cliff sensors

| IR module | Connect to |
|---|---|
| VCC | 3V3 (not 5 V, unless you know the OUT pin stays at or below 3.3 V) |
| GND | GND |
| OUT (digital) | GPIO36 (left) / GPIO39 (right) |

The sketch assumes the common reflective module that reads LOW when it sees a surface. A cliff is anything else. If yours is the other way round, set `IR_FLOOR_LEVEL = HIGH`.

## Bench procedure

0. Put the robot so the tracks are off the table (on its back or on a block) and keep fingers clear.
1. Flash the sketch with the motor supply disconnected. Open the serial monitor at 115200 baud, line ending "Newline". You should see the boot line and a STATUS line.
2. Sensors first. Press each bumper: expect `EVENT bumper LEFT/RIGHT PRESSED` and `released`. Hold each IR sensor over a surface, then over empty space: expect `floor` and `CLIFF`. If the two are swapped, flip `IR_FLOOR_LEVEL`. If a warning says a cliff is active at start, check the sensor aim and polarity.
3. Connect the motor supply. Type `arm`.
4. Left motor only: `d 40 0 500`. It should turn the way that moves the robot forward; if not, set `INVERT_LEFT = true` and re-flash. Right motor: `d 0 40 500`, same check with `INVERT_RIGHT`. TT motors often do not start below about 25-35 %; raise the percentage until they move.
5. Both motors: `f 40 1000`, then `b 40 1000`, `l 40 600`, `r 40 600`.
6. Safety checks, each one must pass:
   - Start `f 40 1500` and press a bumper: it must print `STOPPED: BLOCKED` and the motors stop immediately. Release the bumper: the motors must stay stopped.
   - Same with an IR sensor lifted over empty space.
   - Start `f 40 1500` and do nothing: it must print `STOPPED: time limit reached`.
   - Hold a bumper and send `b 50 500`: the robot may back away slowly. Send `f 40 500`: it must be refused.
   - Send `x` during a move: it stops at once.
7. Optional but useful for power planning: with a meter in series on the VM wire, note the running current and (for one or two seconds only) the stall current of each motor.

## Tests on a PC

```bash
cd test
g++ -std=c++17 -Wall -Wextra -I.. test_drive_guard.cpp -o t && ./t          # 32 checks
cd sim
g++ -std=c++17 -Wall -Wextra -x c++ -I. -I../.. sim_main.cpp -o sim && ./sim   # runs the real .ino against fake pins
```

## Known limits

- No wheel encoders, so no speed feedback; percentages are power, not speed.
- The ESP32 cannot tell a disconnected IR wire from a reading; check the wiring.
- Reverse has no rear sensors. The 30 % cap and the time limit are the only protection while backing away from an edge.
- The Pi UART protocol is not part of this sketch yet. The command time limit here is the same idea the Pi protocol should use.
- Compiles on Arduino-ESP32 core 2.x and 3.x by design, but this has not been verified on a real toolchain.
