# TR-BLU3

A small autonomous tracked companion robot with a movable camera head, computer vision, sounds and an evolving personality.
Raspberry Pi Zero 2 W is the brain, an ESP32 handles real-time hardware and safety, and a Windows PC with an RTX 3080 is an optional vision server.

> Safety always beats personality. The ESP32 stops the motors on its own when a bumper, cliff sensor, fault or watchdog says so.

## Status (December 2026)

| Area | State |
|---|---|
| Pi camera + MoveNet Lightning pose tracking, Flask dashboard | Working |
| Pi to ESP32 UART (115200 8N1, ACK test) | Worked earlier, retest after cable repair |
| PC YOLO26s detection server (about 5-10 FPS pipeline) | Worked earlier |
| PAN/TILT servo tracking firmware | Written, not confirmed after wiring problems |
| Buzzer sound commands | Written, startup sound confirmed |
| Body, hand-designed 3D part | Designed by the owner, reported to fit (see `cad/user`) |
| Concept body generated from the sketch | First draft (see `cad/concept`) |
| Accelerometer safety module (MMA7361L) | Written, NOT yet tested (see `firmware/esp32/accel_safety`) |
| Motors mounted; TB6612FNG driver | Bench sketch and drive safety logic written, unit-tested and simulated on a PC; not yet run on hardware (see `firmware/esp32/tr_blu3_drive_bench`) |
| Bumpers and IR cliff sensors | In the bench sketch, not yet run on hardware |
| Ultrasonic and touch sensors | Not integrated; ESP32 pin budget is full (see `docs/pin-map.md`) |
| Battery pack (2S3P 18650) | Not assembled, cells must be tested first |
| Local AI "director" over a restricted protocol | Idea and draft design only |

## Layout

```
docs/       handoff document, dimensions, next steps, AI director protocol draft
cad/user/   the owner's own base part (STL)
cad/concept/ generated concept body: script, STL parts, preview image
firmware/   ESP32 code: drive bench (driver, bumpers, IR cliff), accelerometer module (work in progress)
```

## Documents

- [docs/handoff.md](docs/handoff.md) full technical handoff (hardware, wiring, software, rules)
- [docs/dimensions.md](docs/dimensions.md) measured and assumed sizes of the 3D models
- [docs/pin-map.md](docs/pin-map.md) ESP32 pin assignments and the pin budget problem
- [docs/next-steps.md](docs/next-steps.md) architecture review and the next engineering tasks
- [docs/ai-director-protocol.md](docs/ai-director-protocol.md) draft of how a local AI may suggest actions safely

## Rebuild the concept model

```bash
pip install cadquery trimesh matplotlib
cd cad/concept
python3 build_body.py      # writes stl/*.stl
python3 render_preview.py  # writes preview.png
```

All sizes are parameters at the top of `build_body.py` (millimetres).

## Engineering rules (short version)

1. Do not break working systems; small changes, test after each one.
2. Safety lives on the ESP32, never only on the Pi.
3. The Pi is the brain; the PC is an optional helper and never sends motor commands.
4. Keep motor power separate from the Pi and camera.
5. Never treat an invalid sensor reading as a clear path.
6. Non-blocking firmware (`millis()`, no long `delay()`).
7. A communication watchdog stops the motors if the Pi goes silent.

## License

No license chosen yet. Add one before accepting contributions.
