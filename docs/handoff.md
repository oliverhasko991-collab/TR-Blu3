# TR-BLU3 — Complete Project Technical Documentation & Development Handoff

**Project:** TR-BLU3  
**Document purpose:** Complete technical handoff for continued development with another AI assistant.  
**Project type:** Raspberry Pi + ESP32 autonomous tracked companion robot  
**Documentation status:** Updated December 2026

---

# 1. PROJECT OVERVIEW

TR-BLU3 is a small autonomous tracked robot with a movable camera head, computer vision, obstacle detection, sound effects, and an evolving personality system.

The robot is inspired by expressive companion robots and research robots. Its intended behaviour is curious, chaotic, playful, energetic, and affectionate.

The robot should be able to:
- Drive independently using two tracks.
- Explore its surroundings.
- Detect and track people.
- Recognise certain everyday objects.
- Turn its camera head to follow people and interesting objects.
- Detect obstacles using ultrasonic sensors.
- Detect dangerous edges using IR cliff sensors.
- Stop when its bumper switches are activated.
- Respond to touch on its head.
- Make electronic sounds to communicate its state.
- Investigate objects and people.
- Switch between autonomous exploration and interaction.
- Continue operating safely if the external AI computer becomes unavailable.

The goal is not simply to make a remote-controlled robot. The goal is to create a robot that behaves like an independent little character.

## Core design philosophy

The robot should feel alive, not robotic in the traditional sense.

Examples of intended behaviour:
- It notices a person and turns its camera towards them.
- It gets excited when someone approaches.
- It investigates objects it finds interesting.
- It occasionally looks around when nothing is happening.
- It reacts to being touched.
- It makes different sounds depending on its behaviour.
- It can become impatient when ignored.
- It explores its environment without requiring constant commands.

However, safety always takes priority over personality.

**The robot must never intentionally ram people or objects.** Bumpers are emergency collision-detection devices, not a way to push through obstacles.

---

# 2. HARDWARE ARCHITECTURE

The robot uses two main computers.

## 2.1 Raspberry Pi Zero 2 W — Main brain

The Raspberry Pi is responsible for high-level intelligence.

Hardware:
- Raspberry Pi Zero 2 W
- 64-bit ARM architecture (`aarch64`)
- Debian GNU/Linux 13 (Trixie)
- Python 3.13.5

Responsibilities:
- Camera capture.
- Computer vision.
- Person detection.
- Object detection.
- Pose detection.
- Tracking decisions.
- Personality and behaviour logic.
- Exploration decisions.
- Communicating commands to the ESP32.
- Selecting between local AI and external PC AI.

The Raspberry Pi is the permanent brain of the robot.

It should continue operating even if the external PC is unavailable.

## 2.2 ESP32-WROOM-32D — Hardware controller

The ESP32 handles real-time hardware control.

Responsibilities:
- Left and right motor control.
- PAN servo.
- TILT servo.
- Ultrasonic distance sensors.
- IR cliff sensors.
- Bumper switches.
- Head-touch sensor.
- Buzzer.
- Emergency stopping.
- Receiving commands from the Raspberry Pi.

The ESP32 must handle safety independently. It must not depend on the Raspberry Pi being responsive to stop the motors when a bumper or cliff sensor is triggered.

## 2.3 External PC — AI acceleration

A separate Windows PC with:
- Intel Core i9 11th generation.
- NVIDIA RTX 3080.
- 64 GB RAM.

The PC can run heavier object detection models than the Raspberry Pi.

The PC is intended to act as an optional networked vision server.

Important:
- The PC performs vision processing.
- The PC does not directly control motors.
- The Raspberry Pi remains responsible for robot behaviour and movement decisions.
- The ESP32 remains responsible for real-time hardware control and safety.

---

# 3. HARDWARE COMPONENTS

## 3.1 Main electronics

| Component | Status | Purpose |
|---|---|---|
| Raspberry Pi Zero 2 W | Installed | Main computer |
| ESP32-WROOM-32D | Installed | Hardware controller |
| Pi Camera OV5647, 5 MP | Installed | Camera |
| Two TT motors | Available | Track propulsion |
| TB6612FNG | Selected motor driver | Motor control |
| Two micro servos | Installed/tested | Camera PAN/TILT |
| Two IR sensors | Available | Cliff detection |
| Two bumper switches | Available | Collision detection |
| Active buzzer | Tested | Electronic sounds |
| Three HC-SR04 sensors | Planned purchase | Obstacle detection |
| Head-touch sensor | Planned | Petting interaction |
| Battery pack | Not assembled | Portable power |

## 3.2 Camera

Camera:
- OV5647
- 5 MP
- Connected to the Raspberry Pi camera connector.

Current camera configuration:

```python
config = camera.create_video_configuration(
    main={"size": (640, 480), "format": "RGB888"},
    buffer_count=4
)
```

Target:
- Resolution: 640 × 480
- Frame rate: approximately 15 FPS for the local camera pipeline.

Important colour-handling discovery:

In the current Picamera2/OpenCV setup, the returned `RGB888` array behaves as BGR byte order for OpenCV.

The working capture code is:

```python
frame_rgb = camera.capture_array()
frame = frame_rgb.copy()
```

Do not add this conversion immediately after capture:

```python
cv2.cvtColor(frame_rgb, cv2.COLOR_RGB2BGR)
```

It caused incorrect purple-looking colours.

The MoveNet preprocessing function performs its own BGR-to-RGB conversion when preparing the model input.

## 3.3 Motors and tracks

The robot uses two TT gear motors:
- Left motor.
- Right motor.

The motors drive the tracks.

Selected motor driver:
- TB6612FNG.

The final motor mounting/body design is still under development.

The motor wiring has previously been disconnected or unreliable because some cables wore out. This is one reason the complete movement system has not yet been confirmed operational.

Before implementing autonomous driving, the mechanical body, motor mounting, track alignment, and motor wiring must be completed.

The motor stall current is not yet documented. It must be measured or obtained from the motor specifications before selecting the final driver and power supply.

---

# 4. WIRING AND PIN CONFIGURATION

## 4.1 Raspberry Pi ↔ ESP32 UART

UART communication was successfully established.

| Raspberry Pi | ESP32-WROOM-32D |
|---|---|
| GPIO14 TX, physical pin 8 | GPIO16 RX2 |
| GPIO15 RX, physical pin 10 | GPIO17 TX2 |
| GND | GND |

Communication settings:

- Baud rate: 115200
- Data format: 8N1
- Interface on Pi: `/dev/serial0`
- ESP32 interface: `HardwareSerial(2)`

ESP32 initialisation:

```cpp
HardwareSerial RobotUART(2);

void setup() {
    RobotUART.begin(115200, SERIAL_8N1, 16, 17);
}
```

The communication test previously returned repeated `ACK` messages.

The test script was:

```bash
python3 ~/tr-blu3/uart_test.py
```

This confirms that UART communication worked during the earlier test. It should still be retested after reconnecting the worn/disconnected cables.

## 4.2 PAN and TILT servos

| Servo | ESP32 GPIO |
|---|---|
| PAN | GPIO18 |
| TILT | GPIO19 |

Servo calibration:
- Centre: 90°
- Minimum: 45°
- Maximum: 135°

The camera head uses two servos:
- PAN rotates the head horizontally.
- TILT rotates the head vertically.

The servos use an external regulated 5 V supply.

The servo supply ground must be connected to the ESP32 ground.

**Do not power the servos from the Raspberry Pi GPIO pins or 3.3 V output.**

The external supply must be able to handle servo startup and movement current.

## 4.3 Active buzzer

The active buzzer was tested directly.

| Buzzer connection | ESP32 |
|---|---|
| Positive | GPIO25 |
| Negative | GND |

The current firmware uses digital HIGH/LOW patterns.

An active buzzer produces essentially one pitch. Different rhythms can be created, but proper variable-pitch electronic chirps require a passive buzzer with PWM/tone control or a speaker and amplifier.

## 4.4 IR cliff sensors

Two IR sensors are available.

Purpose:
- Detect dangerous edges.
- Prevent the robot from driving off stairs, tables, or other drops.

The exact final GPIO assignments and sensor polarity still need to be documented.

The firmware must treat cliff detection as a high-priority safety event.

The sensors need calibration against the actual floor and lighting conditions.

## 4.5 Bumper switches

Two mechanical bumper switches are available.

Purpose:
- Detect physical contact.
- Trigger immediate motor stopping.
- Tell the behaviour system that an obstacle was contacted.

The final GPIO assignments and switch wiring still need to be documented.

Use appropriate pull-up or pull-down configuration and debounce the switches.

## 4.6 Planned ultrasonic sensors

Three HC-SR04-compatible sensors are planned.

Intended placement:

1. One sensor on the moving camera head.
2. One sensor on the front-left side of the robot body.
3. One sensor on the front-right side of the robot body.

The two body sensors should provide wider obstacle coverage.

The head sensor should measure the direction in which the camera is looking.

### Important electrical detail

A standard HC-SR04 uses:
- 5 V supply.
- Trigger input.
- Echo output.

The Echo output can reach 5 V.

ESP32 GPIO inputs are not 5 V tolerant.

Therefore, each standard HC-SR04 Echo output needs a voltage divider before reaching the ESP32.

A simple divider for each sensor:

- 1 kΩ resistor between Echo and ESP32 input.
- 2 kΩ resistor between ESP32 input and GND.

This reduces the 5 V Echo signal to approximately 3.3 V.

Use one divider per sensor.

Alternative: buy a genuinely 3.3 V-compatible ultrasonic module.

### Sensor scheduling

Do not trigger all three ultrasonic sensors simultaneously.

Their sound pulses can interfere with one another.

Trigger one sensor at a time and allow sufficient time between measurements. A separation of approximately 60 ms is a sensible starting point for standard HC-SR04 modules.

The software should:
- Trigger a sensor.
- Measure Echo duration.
- Calculate distance.
- Apply a timeout.
- Mark invalid readings as invalid rather than treating them as zero distance.
- Move to the next sensor.

A distance calculation:

```text
distance_cm = echo_time_us * 0.0343 / 2
```

The exact final GPIO pin assignments have not yet been selected.

## 4.7 Planned head-touch sensor

A touch sensor is planned under or on top of the camera head.

Purpose:
- Detect petting.
- Trigger affectionate sounds.
- Trigger a happy reaction.
- Potentially make the robot turn towards the person touching it.

The final sensor type and GPIO assignment have not yet been selected.

A capacitive touch sensor is one possible approach.

---

# 5. POWER SYSTEM

The battery system has been designed conceptually but is not yet assembled.

Available cells:
- Six Samsung 18650 cells.
- Reported capacity: 2100 mAh per cell.
- Recovered from older battery equipment.

A proposed configuration is **2S3P**.

| Property | Theoretical value |
|---|---|
| Cell count | 6 |
| Configuration | 2S3P |
| Nominal voltage | 7.4 V |
| Fully charged voltage | 8.4 V |
| Parallel capacity | 6300 mAh |
| Theoretical energy | Approximately 46.6 Wh |

These values assume the cells still have their original capacity, which has not been verified.

## 5.1 Proposed power distribution

The intended power architecture:

```text
                 2S3P BATTERY
                       |
                 MAIN FUSE
                       |
                   2S BMS
                       |
          +------------+------------+
          |            |            |
       MOTOR DC      5.1 V DC     5 V DC
       CONVERTER     CONVERTER    CONVERTER
          |            |            |
       TB6612FNG     Raspberry     Servos
          |          Pi Zero 2 W
       TT Motors
```

The ESP32 must receive a suitable regulated supply through its appropriate board power input.

The exact supply rails and converter ratings must be finalised after measuring motor and servo current requirements.

## 5.2 Power design rules

- Use separate regulated power paths for motors, Raspberry Pi, and servos.
- Connect all grounds together where required for signal references.
- Keep high-current motor wiring away from sensitive camera and UART wiring.
- Use a fuse.
- Use an appropriate 2S Li-ion BMS with balancing.
- Use a proper 8.4 V CC/CV charger.
- Check voltage drops during motor startup.
- Ensure the Pi supply remains stable when servos and motors operate.

The motor converter and driver must be sized for actual startup and stall current, not just normal running current.

## 5.3 Battery safety

The six recovered cells must not automatically be assumed safe or matched.

Before building a pack:
- Check every cell for physical damage.
- Measure individual voltage.
- Test capacity.
- Test internal resistance.
- Check self-discharge.
- Reject damaged, unstable, or mismatched cells.

Do not solder directly to bare 18650 cells. Use a properly spot-welded battery assembly.

Battery construction, testing, and charging should be handled with an experienced adult or qualified battery technician.

## 5.4 Runtime target

The desired runtime is approximately two hours.

The theoretical pack energy is approximately 46.6 Wh, but real usable energy will be lower.

A previous rough planning estimate was approximately 35–38 Wh usable, assuming the cells are healthy and retain sufficient capacity.

Approximate examples:

| Average robot power | Approximate runtime at 37 Wh |
|---|---:|
| 15 W | 2.47 hours |
| 18 W | 2.06 hours |
| 20 W | 1.85 hours |

These are calculations, not measured runtime.

The actual runtime must be tested after the robot is assembled.

---

# 6. SOFTWARE ENVIRONMENT

## 6.1 Raspberry Pi operating system

Current environment:
- Debian 13 Trixie.
- Python 3.13.5.
- 64-bit ARM.

Main project directory:

```bash
~/tr-blu3
```

The project uses a Python virtual environment for MoveNet.

## 6.2 MoveNet installation

The local pose-detection setup uses LiteRT.

Installation commands:

```bash
cd ~/tr-blu3

python3 -m venv --system-site-packages pose-env

source pose-env/bin/activate

python -m pip install --upgrade pip

python -m pip install ai-edge-litert==2.3.0
```

The MoveNet model is stored at:

```text
~/tr-blu3/movenet/movenet_lightning.tflite
```

Model:
- MoveNet SinglePose Lightning.
- Input: 192 × 192 × 3.
- Input data type: uint8.
- Output: `[1, 1, 17, 3]`.
- Output values: 17 keypoints, each with coordinates and confidence.

The model is approximately 4.6 MB.

The XNNPACK CPU delegate works on the Raspberry Pi.

## 6.3 Camera and vision configuration

Current vision settings:

```python
WIDTH = 640
HEIGHT = 480
INPUT_SIZE = 192
CONFIDENCE = 0.25
SMOOTHING = 0.85
UART_INTERVAL = 0.05
```

The camera captures 640 × 480 frames.

The image is resized and letterboxed to the model's 192 × 192 input.

The preprocessing function:
- Converts the OpenCV image to RGB.
- Resizes the image.
- Adds letterboxing.
- Returns the model tensor.
- Retains scale and padding values so model coordinates can be converted back to camera coordinates.

The current working vision script is:

```text
~/tr-blu3/movenet_test.py
```

It provides:
- Camera capture.
- MoveNet inference.
- Pose skeleton drawing.
- Landmark confidence filtering.
- Torso centre calculation.
- FPS display.
- Flask video dashboard.

The dashboard runs on port 5000.

Endpoints:

```text
/
```

```text
/video_feed
```

## 6.4 MoveNet keypoints

The model returns 17 body landmarks.

Important indices:

| Index | Landmark |
|---|---|
| 0 | Nose |
| 5 | Left shoulder |
| 6 | Right shoulder |
| 11 | Left hip |
| 12 | Right hip |
| 13 | Left knee |
| 14 | Right knee |
| 15 | Left ankle |
| 16 | Right ankle |

Torso calculation currently uses:

```python
TORSO_POINTS = [5, 6, 11, 12]
```

The torso centre is calculated from available confident torso landmarks.

The tracking system uses the torso centre as a target for camera tracking.

---

# 7. COMPUTER VISION DEVELOPMENT HISTORY

The vision system has been developed in stages.

## Stage 1 — Camera capture

The OV5647 camera was connected to the Raspberry Pi.

Picamera2 was configured for 640 × 480 RGB888.

The camera feed was successfully displayed.

A colour-order issue was encountered:
- The image appeared purple.
- An additional RGB-to-BGR conversion was tried.
- This made the issue worse.
- The additional conversion was removed.

Current rule: use the captured array directly for the OpenCV frame and convert only when preparing the MoveNet model input.

## Stage 2 — Local person/pose tracking

MoveNet Lightning was installed and tested.

The model successfully detected body landmarks.

The dashboard displayed:
- Camera feed.
- Skeleton.
- Landmark points.
- Torso centre.
- FPS.

This is a confirmed working software milestone.

## Stage 3 — Servo tracking

The camera head is intended to follow a person's torso centre.

The Raspberry Pi sends coordinates to the ESP32.

The ESP32 converts target coordinates into servo adjustments.

The intended control behaviour:
- If the target is left of the image centre, pan towards it.
- If the target is right of the image centre, pan towards it.
- If the target is above or below the centre, adjust tilt.
- Stop making small adjustments inside a deadzone.
- Smooth movement to avoid jitter.

A smoothing factor of 0.85 has been used in the Pi tracking pipeline.

The ESP32 firmware has used:
- Proportional movement.
- Maximum step limits.
- A deadzone.
- A target timeout.

The servo tracking system has been developed, but the latest firmware was not confirmed operational after the wiring problems.

## Stage 4 — External PC object detection

A more powerful detection system was developed using the RTX 3080 PC.

The PC runs YOLO26s.

The Raspberry Pi sends images to a Flask server over the local network.

PC address previously configured:

```text
<PC_IP>
```

Detection endpoint:

```text
http://<PC_IP>:5000/detect
```

The server also provides:

```text
/health
```

The PC processes incoming images and returns detection information.

The model detects common COCO classes such as:
- Person.
- Chair.
- Book.
- Cup.
- Bottle.
- Couch.
- TV.
- Laptop.
- Teddy bear.
- Other supported COCO objects.

It does not automatically recognise every possible object. For example, a generic toy or door may not be a supported class.

Observed performance during testing:
- Approximately 5–10 FPS in the overall detection pipeline.
- Around 5.2–5.7 FPS in one recent run.
- Server processing approximately 117–123 ms.
- Round-trip time approximately 175–196 ms.

These are previous test observations, not guaranteed current performance.

## Stage 5 — Hybrid AI architecture

The accepted architecture is AUTO.

The Raspberry Pi remains the permanent brain.

It should use:
1. PC YOLO26s when the PC is available.
2. Local MoveNet or another local detector when the PC is unavailable.

The intended switching behaviour:
- Use the PC when healthy and reachable.
- Switch to local detection after three failed PC requests or timeouts.
- Return to PC detection after three successful health checks/tests.
- Reset tracking smoothing when switching detection engines.
- Keep camera resolution and coordinate conventions consistent.

The PC must never directly send motor commands.

The Raspberry Pi decides what the robot should do and sends commands to the ESP32.

This architecture is planned/partially developed; the complete automatic switching system has not been confirmed finished.

---

# 8. ESP32 FIRMWARE DEVELOPMENT

The ESP32 firmware is written in Arduino-style C++.

Library:

```cpp
#include <ESP32Servo.h>
```

## 8.1 Existing hardware pin definitions

```cpp
#define PAN_PIN 18
#define TILT_PIN 19
#define BUZZER_PIN 25
```

UART:

```cpp
HardwareSerial RobotUART(2);
```

UART pins:
- RX2: GPIO16.
- TX2: GPIO17.
- Baud: 115200.

Servo calibration:
- PAN centre: 90°.
- TILT centre: 90°.
- Minimum: 45°.
- Maximum: 135°.

## 8.2 Tracking control

The ESP32 receives coordinates from the Pi.

The earlier protocol used:

```text
x,y
```

Example:

```text
320,240
```

The ESP32 compares the received coordinates with the image centre.

The earlier control constants included:

```cpp
DEADZONE = 40;
GAIN = 0.012;
MAX_STEP = 0.8;
MIN_STEP = 0.0;
TARGET_TIMEOUT = 500;
CONTROL_INTERVAL = 20;
```

A later replacement sketch reduced the deadzone to 20.

The PAN direction was reversed in the earlier firmware:

```cpp
panAngle -= panStep;
```

The TILT direction was:

```cpp
tiltAngle += tiltStep;
```

The exact direction should be checked after mechanical installation.

The ESP32 should stop tracking when the target becomes stale.

## 8.3 Sound system

Sound patterns were added to the ESP32 firmware.

The intended sound events include:

| Command | Intended meaning |
|---|---|
| STARTUP | Robot startup |
| PERSON | Person detected |
| OBJECT | Interesting object detected |
| MULTI | Multiple people detected |
| LOST | Target lost |
| HAPPY | Happy/excited |
| CONFUSED | Confused |
| WARNING | Warning |

The Pi sends sound commands using:

```text
S:PERSON
```

Other examples:

```text
S:OBJECT
S:LOST
S:HAPPY
S:CONFUSED
S:WARNING
```

The ESP32 parser distinguishes sound messages from coordinate messages.

An earlier firmware version used non-blocking sound patterns based on `millis()`.

A later replacement sketch introduced a sound queue with a queue size of 8.

The firmware also added serial debug messages such as:

```text
SOUND COMMAND RECEIVED: S:PERSON
```

```text
TARGET RECEIVED: x, y
```

Important limitation:
- The buzzer is active.
- It produces one main pitch.
- The patterns are rhythms, not true multi-pitch melodies.

## 8.4 Latest known firmware issue

A complete replacement ESP32 sketch was supplied with:
- Servo tracking.
- UART parsing.
- Reduced deadzone.
- Sound queue.
- Startup sound.
- Serial debug messages.

The result reported during testing:
- Startup sound played.
- Servos did not move.
- No complete working result was confirmed.

The likely issue was that some cables had worn out or were disconnected.

Therefore, do not assume the latest sketch is proven operational.

Before changing firmware again:
1. Inspect and repair the physical cables.
2. Confirm servo power.
3. Confirm common ground.
4. Test servo movement independently.
5. Test UART communication independently.
6. Confirm that the ESP32 receives coordinate commands.
7. Only then troubleshoot tracking logic.

The startup sound alone does not prove UART communication works.

---

# 9. SOUND BEHAVIOUR ON THE RASPBERRY PI

The Pi tracking software has a sound-command helper:

```python
def send_sound(command):
    ...
```

It sends:

```text
S:<COMMAND>
```

over UART.

The Pi software includes handlers for:
- Person detection.
- Multiple people.
- Lost target.
- New object detection.

The intended logic:
- Play PERSON when a person is first detected.
- Play MULTI when multiple people are detected.
- Play LOST when a tracked person disappears.
- Play OBJECT when a new object is detected.

An object sound cooldown of approximately 12 seconds was used.

The UART access is protected by a lock so tracking and sound messages do not write to the serial port simultaneously.

Previous Pi logs showed:

```text
TR-BLU3 SOUND: LOST
TR-BLU3 SOUND: PERSON
```

This confirms the Pi-side event handler printed those events. It does not independently confirm that the ESP32 received them.

A future improvement should add a short grace period before triggering LOST. This should prevent rapid PERSON/LOST sound flickering when detection temporarily drops.

---

# 10. SOFTWARE FILES AND PROJECT STRUCTURE

Known project files and scripts include:

```text
~/tr-blu3/
    movenet/
        movenet_lightning.tflite

    movenet_test.py

    uart_test.py

    pose-env/
```

Other scripts have been used during development:

```text
pc_vision_track.py
```

This is the Pi-side networked vision tracking script.

The Windows PC runs a Flask YOLO26s detection server with:
- `/detect`
- `/health`

The exact current folder and filenames on the Windows PC should be checked before modifying them.

Do not assume that every proposed module has already been created.

A suggested future project structure is:

```text
TR-BLU3/
│
├── main.py
│
├── config.py
│
├── communication/
│   └── esp32_uart.py
│
├── vision/
│   ├── camera.py
│   ├── movenet.py
│   ├── pc_detector.py
│   └── ai_manager.py
│
├── behaviour/
│   ├── personality.py
│   ├── state_machine.py
│   └── reactions.py
│
├── movement/
│   ├── navigation.py
│   └── exploration.py
│
├── sensors/
│   ├── ultrasonic.py
│   ├── cliff.py
│   ├── bumper.py
│   └── touch.py
│
├── dashboard/
│   └── web_dashboard.py
│
└── models/
    └── movenet_lightning.tflite
```

This is a proposed organisation, not a description of an already completed codebase.

---

# 11. ROBOT PERSONALITY AND BEHAVIOUR

The personality system has been designed conceptually.

Personality:
- Chaotic.
- Curious.
- Energetic.
- Playful.
- Mischievous.
- Affectionate.
- Sometimes impatient.
- Easily interested in new things.

The robot should not behave like a simple obstacle-avoiding vacuum cleaner.

It should have states and reactions.

## 11.1 Proposed behaviour states

| State | Behaviour |
|---|---|
| IDLE | Looks around and waits |
| EXPLORING | Drives around safely |
| INVESTIGATING | Moves its head towards an interesting object |
| TRACKING_PERSON | Follows a person's position with the camera |
| GREETING | Plays a greeting sound |
| HAPPY | Excited sound and head movement |
| CONFUSED | Confused sound and head movement |
| PETTING | Reacts to head touch |
| AVOIDING | Moves away from an obstacle |
| LOST | Reacts when a tracked target disappears |
| SLEEPING | Low-activity behaviour |
| EMERGENCY_STOP | Immediately stops movement |

## 11.2 Behaviour priorities

Safety must override every other behaviour.

Recommended priority:

1. Emergency stop.
2. Cliff detection.
3. Bumper collision.
4. Obstacle avoidance.
5. Hardware fault.
6. Petting interaction.
7. Person interaction.
8. Object investigation.
9. Exploration.
10. Idle/rest behaviour.

A personality system must never override an emergency stop.

## 11.3 Example interaction

A possible future interaction:

1. Robot is exploring.
2. Camera detects a person.
3. Robot stops or slows down.
4. Camera head turns towards the person.
5. Robot plays a greeting sound.
6. It tracks the person.
7. If the person touches its head, it enters PETTING.
8. It plays a happy sound.
9. It performs a small head movement.
10. It returns to exploration when the interaction ends.

The robot should approach people cautiously and maintain a safe distance.

---

# 12. DEVELOPMENT MILESTONES

The following table distinguishes completed work from incomplete work.

| Milestone | Status | Details |
|---|---|---|
| Raspberry Pi setup | Completed | Debian 13, Python environment |
| Camera connection | Working | OV5647 |
| Camera capture | Working | 640 × 480 |
| Camera colour issue | Resolved | Removed unnecessary conversion |
| MoveNet installation | Completed | LiteRT 2.3.0 |
| MoveNet inference | Working | Lightning model |
| Pose skeleton | Working | Landmarks and torso centre |
| Flask camera dashboard | Working in previous test | Port 5000 |
| UART Pi ↔ ESP32 | Previously tested successfully | ACK responses |
| PAN/TILT hardware | Previously installed/tested | GPIO18/19 |
| ESP32 tracking firmware | Developed, not fully confirmed | Needs retesting |
| Active buzzer | Tested | GPIO25 |
| Sound command system | Developed, not fully confirmed | Needs UART verification |
| PC YOLO26s server | Developed/tested | RTX 3080 |
| Pi-to-PC detection | Previously tested | Approximately 5–10 FPS |
| AUTO AI switching | Planned/partially developed | Needs integration test |
| Motor body | In development | Mechanical design |
| Motor wiring | Needs inspection/repair | Worn/disconnected cables |
| Motor control | Not fully confirmed | Needs independent test |
| Ultrasonic sensors | Planned purchase | Three sensors |
| IR cliff sensing | Hardware available | Integration/calibration needed |
| Bumper sensing | Hardware available | Integration needed |
| Head touch sensing | Planned | Sensor not finalised |
| Battery pack | Not assembled | Requires safe design/testing |
| Full autonomous driving | Not completed | Future milestone |
| Personality system | Designed conceptually | Software implementation needed |

---

# 13. CURRENT PROJECT STATE

The project has successfully reached the computer-vision development stage.

The Raspberry Pi can:
- Capture camera frames.
- Run MoveNet Lightning.
- Detect body landmarks.
- Calculate a torso centre.
- Display a live camera dashboard.

The Pi has previously communicated with the ESP32 over UART.

The PC has previously run YOLO26s and received image requests from the Pi.

The ESP32 has firmware for:
- Servo tracking.
- UART parsing.
- Buzzer sounds.

However, the latest complete hardware test was unsuccessful:
- The startup sound played.
- Servos did not move.
- Some cables were found to be worn out or disconnected.

The robot's mechanical body and motor mounting are still being designed.

The three ultrasonic sensors are planned but not yet confirmed purchased or installed.

The battery system is still at the design stage.

**The next development phase should prioritise reliable hardware and mechanical construction before adding more advanced AI or personality features.**

---

# 14. WHAT NEEDS TO BE DONE NEXT

## Phase 1 — Repair and verify existing hardware

Priority: Very high.

1. Inspect the ESP32 wiring.
2. Replace worn or damaged cables.
3. Confirm ESP32 power.
4. Confirm common ground.
5. Test PAN servo independently.
6. Test TILT servo independently.
7. Test buzzer independently.
8. Test UART with the existing ACK test.
9. Test coordinate reception.
10. Confirm that the camera head tracks a target.

Do not rewrite the entire working vision pipeline just to troubleshoot a physical wiring issue.

Keep the known-working MoveNet setup intact.

## Phase 2 — Complete the mechanical body

Priority: Very high.

Design and construct:
- Motor mounts.
- Track mounts.
- Main chassis.
- Battery compartment.
- Electronics mounting.
- Camera-head mounting.
- Cable routing.
- Sensor mounting points.

Important mechanical requirements:
- Tracks must be aligned.
- Motors must be securely mounted.
- Electronics should not move around inside the chassis.
- Camera cables must not be strained.
- PAN/TILT servo wires must have enough slack.
- Battery must be secured.
- The robot should have a low enough centre of gravity to avoid tipping.

The camera head should be removable or accessible for maintenance.

## Phase 3 — Motor control

Priority: Very high.

Before autonomous driving:
1. Identify motor polarity.
2. Test each motor independently.
3. Confirm forward/reverse direction.
4. Test speed control.
5. Test both motors together.
6. Measure current under realistic load.
7. Check motor driver temperature.
8. Verify that motor startup does not reset the Pi or ESP32.

Implement motor control on the ESP32.

The Pi should send high-level commands such as:

```text
DRIVE:FORWARD
DRIVE:STOP
DRIVE:LEFT
DRIVE:RIGHT
```

The exact protocol can be designed later.

A better final protocol should include speed values and a watchdog timeout.

If communication stops, the ESP32 should stop the motors.

## Phase 4 — Install ultrasonic sensors

Priority: High.

Purchase:
- 3 × HC-SR04 or compatible modules.
- 3 × 1 kΩ resistors.
- 3 × 2 kΩ resistors.
- Jumper wires.
- Small perfboard.
- Mounting screws/brackets.

Install:
- One on the camera head.
- One on the left side of the body.
- One on the right side of the body.

Add software for:
- Sequential triggering.
- Distance calculation.
- Echo timeout.
- Filtering.
- Invalid reading detection.
- Obstacle classification.

The ESP32 should make the raw sensor measurements and report distances to the Pi.

The Pi can use the measurements for higher-level navigation decisions.

## Phase 5 — Integrate cliff and bumper sensors

Priority: High.

Cliff sensors:
- Read continuously.
- Calibrate against the floor.
- Stop motors immediately when a dangerous edge is detected.
- Verify operation under different lighting conditions.

Bumpers:
- Read continuously.
- Debounce.
- Stop motors immediately when pressed.
- Report the event to the Pi.

Safety must work even if the Pi is busy running AI.

## Phase 6 — Finish the hybrid AI system

Priority: Medium.

Integrate:
- Local MoveNet.
- PC YOLO26s.
- PC health checks.
- Automatic switching.
- Tracking coordinate consistency.
- Detection confidence filtering.
- Target-loss grace period.

Expected logic:

```text
START
  |
  v
CHECK PC AI
  |
  +---- Available ----> USE PC YOLO
  |                         |
  |                         v
  |                   Monitor failures
  |                         |
  |                   3 failures?
  |                         |
  |                         v
  |                    LOCAL AI
  |
  +---- Unavailable ---> LOCAL AI
                            |
                            v
                     Test PC availability
                            |
                     3 successful tests?
                            |
                            v
                         USE PC
```

The Pi must remain responsible for all behaviour and movement decisions.

## Phase 7 — Implement personality

Priority: Medium.

Build a state machine.

Each state should define:
- Entry conditions.
- Exit conditions.
- Sound event.
- Head movement.
- Driving permissions.
- Priority.
- Timeout.

Personality should be implemented as a layer above the safety and hardware-control systems.

## Phase 8 — Add head-touch interaction

Priority: Medium.

Choose a suitable capacitive sensor.

Mount it on or beneath the head shell.

Implement:
- Touch detection.
- Debouncing/filtering.
- PETTING state.
- Happy sound.
- Small head reaction.
- Return to previous behaviour.

## Phase 9 — Final power system

Priority: High before untethered operation.

Finalise:
- Battery configuration.
- BMS.
- Fuse.
- Charger.
- Motor converter.
- Pi converter.
- Servo supply.
- ESP32 supply.
- Power distribution.

Test:
- Idle current.
- Camera/AI current.
- Servo current.
- Motor startup current.
- Full-load current.
- Battery temperature.
- Runtime.

Do not assemble the recovered 18650 cells without proper testing and appropriate supervision.

## Phase 10 — Full autonomous testing

Once all previous systems work:

1. Test on a flat, clear floor.
2. Verify emergency stop.
3. Verify cliff detection.
4. Verify bumper detection.
5. Verify ultrasonic obstacle detection.
6. Test slow forward driving.
7. Test turning.
8. Test obstacle avoidance.
9. Test person tracking while stationary.
10. Test tracking while driving slowly.
11. Test PC failure and local AI fallback.
12. Test the complete personality system.
13. Test battery runtime.

Do not begin with fast autonomous driving.

---

# 15. IMPORTANT ENGINEERING RULES

These rules should be followed during all future development.

## Rule 1 — Do not break working systems

The MoveNet camera pipeline has already been tested.

Avoid rewriting it without a clear reason.

When modifying code:
- Keep backups.
- Make small changes.
- Test after each change.
- Preserve known-working configurations.

## Rule 2 — Keep safety on the ESP32

The ESP32 must independently stop the motors when:
- A cliff sensor activates.
- A bumper is pressed.
- A hardware fault occurs.
- A motor-control watchdog expires.

The Pi must not be the only safety mechanism.

## Rule 3 — The Pi remains the brain

The PC is an optional AI accelerator.

The PC must not become the main controller.

## Rule 4 — Keep motor power separate

Motors create electrical noise and current spikes.

Do not power the Pi or camera from the motor supply without appropriate regulation and filtering.

## Rule 5 — Never trust invalid sensor readings

An ultrasonic timeout must not be interpreted as a guaranteed clear path.

Sensor failures should be reported explicitly.

## Rule 6 — Use non-blocking firmware

Avoid long `delay()` calls in the ESP32 main loop.

Use `millis()`-based timing for:
- Servos.
- Buzzer patterns.
- Sensor scheduling.
- Watchdogs.
- Motor control.

This keeps safety and communication responsive.

## Rule 7 — Use a communication watchdog

If the Pi stops sending valid commands, the ESP32 should stop the motors after a defined timeout.

The camera servos can hold their last safe position or return to centre depending on the final design.

---

# 16. INFORMATION THAT STILL NEEDS TO BE RECORDED

The following information is not yet confirmed and should be measured or decided during development.

| Item | Missing information |
|---|---|
| Motor model | Exact model and specifications |
| Motor current | Startup and stall current |
| Motor GPIOs | Final ESP32 pin assignments |
| Motor driver wiring | Final TB6612FNG pin mapping |
| Ultrasonic GPIOs | Final assignments |
| IR sensor GPIOs | Final assignments and polarity |
| Bumper GPIOs | Final assignments |
| Touch sensor | Exact module and wiring |
| Battery | Verified cell capacity and condition |
| BMS | Final model/current rating |
| DC converters | Final voltage/current ratings |
| Chassis | Final dimensions and material |
| Track system | Final mechanical construction |
| Servo power | Exact supply rating and wiring |
| Full UART protocol | Final command and telemetry format |
| AUTO AI | Final integrated test result |

Do not invent these values. Ask for the actual hardware details or measurements when they become necessary.

---

# 17. RECOMMENDED FINAL SOFTWARE ARCHITECTURE

A clean long-term architecture should look like this:

```text
                 RASPBERRY PI ZERO 2 W
                 =====================

                     MAIN CONTROLLER
                           |
             +-------------+-------------+
             |             |             |
           VISION       PERSONALITY    NAVIGATION
             |             |             |
        +----+----+        |        OBSTACLE DATA
        |         |        |             |
      MOVENET   PC YOLO    |        EXPLORATION
        |         |        |             |
        +----+----+        +------+------+
             |                    |
             +--------------------+
                          |
                      UART 115200
                          |
                          v
                  ESP32-WROOM-32D
                  =================
                          |
          +---------------+---------------+
          |               |               |
        MOTORS          SERVOS          SENSORS
          |               |               |
       TB6612FNG       PAN/TILT     ULTRASONIC
          |                          IR CLIFF
       TRACKS                         BUMPERS
                                      TOUCH
                                        |
                                      BUZZER
```

The ESP32 should send sensor telemetry back to the Pi.

The Pi should send high-level movement, tracking, and sound commands to the ESP32.

The ESP32 should retain final authority over motor safety.

---

# 18. DEVELOPMENT HANDOFF INSTRUCTIONS FOR THE NEXT AI

You are helping continue development of TR-BLU3.

Treat this document as the project reference.

Your responsibilities:
1. Understand the existing hardware and software before proposing changes.
2. Do not assume planned components have already been installed.
3. Do not claim incomplete features are working.
4. Preserve the existing working MoveNet implementation.
5. Prefer minimal modifications over complete rewrites.
6. When asked for firmware, provide complete compilable code if requested.
7. Keep Raspberry Pi and ESP32 responsibilities separate.
8. Give exact wiring and pin assignments only after checking pin conflicts.
9. Explain electrical compatibility, especially 5 V sensor outputs and 3.3 V ESP32 inputs.
10. Keep safety logic independent of the Pi.
11. Use non-blocking ESP32 code.
12. Test each subsystem separately before integrating everything.
13. Ask for logs, photos, or existing code when the current state is uncertain.
14. Maintain a clear distinction between confirmed, proposed, and untested features.

## Most important immediate task

Do not start by rewriting the AI system.

The immediate priority is to restore and verify the physical hardware:

1. Repair the worn/disconnected wiring.
2. Verify servo power and movement.
3. Verify UART communication.
4. Verify coordinate reception.
5. Finish the motor chassis and mounting.
6. Test the motors and motor driver.
7. Integrate the three ultrasonic sensors.
8. Then continue with autonomous navigation and personality.

**The current project is a working computer-vision prototype with partially developed hardware-control software. It is not yet a completed autonomous robot.**

The long-term goal is a reliable, expressive, autonomous tracked companion robot with local intelligence, optional external AI acceleration, safe navigation, and a distinct personality.