# ESP32 pin map

Board: ESP32-WROOM-32D. Status: `existing` = in the earlier firmware, `bench` = in `tr_blu3_drive_bench`, `planned` = not built yet.

| GPIO | Function | Status | Notes |
|---|---|---|---|
| 16 | UART2 RX from Pi TX | existing | 115200 8N1 |
| 17 | UART2 TX to Pi RX | existing | |
| 18 | PAN servo | existing | |
| 19 | TILT servo | existing | |
| 25 | Active buzzer | existing | |
| 26 | TB6612 PWMA (left speed) | bench | |
| 27 | TB6612 AIN1 (left) | bench | |
| 14 | TB6612 AIN2 (left) | bench | emits a short PWM pulse at boot; harmless while STBY is held low |
| 33 | TB6612 PWMB (right speed) | bench | |
| 13 | TB6612 BIN1 (right) | bench | |
| 4 | TB6612 BIN2 (right) | bench | |
| 23 | TB6612 STBY | bench | add a 10 k pull-down to GND so the driver is off while the ESP32 boots |
| 21 | Bumper left | bench | switch to GND, internal pull-up (normally an I2C pin) |
| 22 | Bumper right | bench | switch to GND, internal pull-up (normally an I2C pin) |
| 36 | IR cliff left (module OUT) | bench | input-only, ADC1 |
| 39 | IR cliff right (module OUT) | bench | input-only, ADC1 |
| 34 | MMA7361L X | planned | input-only, ADC1 |
| 35 | MMA7361L Y | planned | input-only, ADC1 |
| 32 | MMA7361L Z | planned | ADC1 |

No strapping pins (0, 2, 5, 12, 15) and no flash pins (6-11) are used. GPIO1 and GPIO3 stay free for USB serial.

## Pin budget warning

With the table above, every normal GPIO is taken. Still to place:

- 3 ultrasonic sensors: 3 trigger outputs and 3 echo inputs (6 pins)
- head touch sensor (1 pin, the ESP32 has capacitive touch on a few pins)

These will not fit on this board. Options to decide before building the sensors:

1. Move to an ESP32-S3 dev board, which has many more usable GPIOs (pin numbers change, the rest of the design stays).
2. Add an I2C GPIO expander for the non-safety inputs. Bumpers, cliff sensors and the driver stay on direct pins, but 21/22 (the default I2C pins) are used by the bumpers, so I2C would have to be re-mapped or the bumpers moved.
3. Use fewer ultrasonic sensors, or read them one at a time through a shared echo line.

## Rules for new pins

- Only ADC1 pins (32-39) for analog sensors; ADC2 stops working when Wi-Fi is on.
- GPIO34-39 are input-only and have no internal pull-ups.
- Echo outputs of 5 V sensors need a divider (1 k + 2 k) before the ESP32.
- Check every new assignment against this table first.
