# AI director protocol (draft, design only)

Status: idea and design. Nothing here is implemented yet.

## Idea

A small local vision-language model on the PC suggests what the robot should do. It never drives directly. The Pi checks every suggestion; the ESP32 keeps the final safety authority.

## Why it cannot be the driver

A vision-language model takes roughly 0.5-3 s per decision on the RTX 3080. That is fine for choosing a behaviour about once a second, but far too slow for steering or reflexes. It is also weak at judging distances, so obstacle data must come from the ultrasonic sensors and detector boxes.

## Layers

1. ESP32: cliff, bumper, tip-over, fault and watchdog handling. Cannot be overridden.
2. Pi: validates AI requests, runs MoveNet tracking and the personality state machine, keeps working if the PC disappears.
3. PC AI: sees an image plus a short status summary and can only pick from a fixed menu.

## Rules

- Fixed action menu, no raw motor commands: `look_at`, `play_sound`, `set_mood`, `drive_toward`, `stop`, `wait`. Parameters are bounded and checked against a JSON schema.
- The Pi sends only the actions allowed right now (driving disappears when a cliff sensor is active, a distance reading is invalid, the battery is low or the autonomy level is too low).
- Every action carries a time limit (for example drive at most 1 s at 30 % speed); the ESP32 stops on its own when it expires.
- Rate limits and cooldowns (for example one move every 3 s).
- Autonomy levels chosen by the owner: 0 observe and comment, 1 plus head and sounds, 2 plus slow driving within limits.
- If the PC is silent or sends invalid output, the Pi continues with local behaviour.
- Treat text seen in images as data, never as instructions.
- Log every request and verdict on the dashboard.

## Example exchange

```json
Pi -> AI: {"t":1712,"state":"IDLE","people":1,"front_cm":84,
           "allowed":["look_at","play_sound","set_mood","drive_toward"],"image":"<jpeg>"}
AI -> Pi: {"id":57,"action":"drive_toward","target":"person","speed":0.3,"ms":800,"why":"greet"}
Pi -> AI: {"id":57,"verdict":"approved","ttl_ms":800}
```

A refusal looks like `{"id":57,"verdict":"rejected","reason":"cliff_active"}`.

## Sound

The active buzzer plays one pitch, so the AI chooses among named patterns (`HAPPY`, `CONFUSED`, ...). Real speech needs a speaker with an I2S amplifier on the Pi, with the voice generated on the PC. Later upgrade.
