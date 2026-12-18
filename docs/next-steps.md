# Architecture review and next steps

## Architecture (agreed)

- ESP32: motors, servos, sensors, buzzer, emergency stop. Final authority over safety.
- Raspberry Pi Zero 2 W: vision, behaviour, personality, talks to the ESP32 over UART.
- PC (RTX 3080): optional YOLO26s vision server. Never sends motor commands.

## Risks

1. The Pi to ESP32 link has no contract yet (no framing, heartbeat, telemetry or versioning).
2. The safety layer exists only on paper (watchdog, bumper, cliff).
3. The pin map is undecided. ESP32 notes: GPIO 6-11 are flash, GPIO 0/2/5/12/15 are boot pins, GPIO 34-39 are input-only without pull-ups.
4. PC detection round trip is about 175-196 ms, too slow for tracking while driving on its own.
5. Power is unmeasured (motor stall current, servo peaks, Pi brown-out margin).
6. MoveNet (torso centre) and YOLO (box centre) targets differ; use one coordinate frame and reset smoothing on engine switch.

## Next three tasks

1. Hardware bring-up with staged tests: repair cables, check servo supply and common ground, sweep both servos with a minimal sketch, run the UART ACK test, send one hand-typed `320,240`, then retest tracking. Done when the head follows a person for 60 s.
2. Freeze the interface contract on paper: one pin table (checked against the ESP32 restrictions) and UART protocol v1 (versioned lines, Pi heartbeat, drive commands with speed and TTL, ESP32 telemetry with explicit invalid values, motors stop when the heartbeat expires).
3. Motor bench test: identify the motor, measure stall and running current on a bench supply, wire the TB6612FNG, confirm direction, run both motors together, prove the heartbeat watchdog stops them.

Bumpers and cliff sensors come right after task 3 because they reuse the same stop path.

## Battery warning

Test every recovered 18650 cell individually (damage, voltage, capacity, internal resistance, self-discharge) before building a pack. Use a spot-welded assembly, a 2S BMS, a fuse and a proper 8.4 V charger, with experienced supervision.

## Accelerometer (MMA7361L)

Useful for tip-over protection, pick-up and bump detection, and as a backup to the bumpers. Not useful for position tracking (it drifts) or turning angle (no gyro). Module code is in `firmware/esp32/accel_safety`.
