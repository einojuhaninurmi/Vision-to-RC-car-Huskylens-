# ESP32 Robot Car with HuskyLens

A four-person Sähköpaja project and competition winner: a PS4-controlled robot
car with person tracking, LoRa telemetry and an independent FPV video link.

<img src="https://github.com/user-attachments/assets/84157c60-ca6b-4538-a78e-faab8eabd96e" alt="The completed robot car" width="960">

https://1drv.ms/v/c/7022bfe1de1325cc/IQBEh4TgQJQjRqey5qyI4UU7AXHhGr2ucyhdBv77YGXWhUg?e=HgBM7q
## What it does

- Tracks one learned person with a servo-mounted HuskyLens camera.
- Counts visible person boxes and keeps the maximum count from the last minute.
- Estimates target range and position from box width, camera angle, vehicle GPS and heading.
- Sends the first detection immediately, then updates every 10 seconds.
- Reports the vehicle's own position every 30 seconds when no people are detected.
- Sends analog FPV video directly to goggles over a separate 5.8 GHz link.

Range and target coordinates are estimates. Heading, servo yaw and the camera
range model need calibration before the coordinates can be relied on.

## Architecture

| Board | Role | Sketch |
| --- | --- | --- |
| Camera ESP32 | HuskyLens, camera servo, GT-U7 GPS, DS3231 and BNO085 | [camera_bench](firmware/camera_bench) |
| Drive ESP32 | LoRa relay, L298N motors and steering servo | [drive_controller](firmware/drive_controller) |
| Remote ESP32 | PS4 controller over Bluepad32, LoRa and USB telemetry | [remote_controller](firmware/remote_controller) |

```text
PS4 -> Remote ESP32 <--- LoRa ---> Drive ESP32
                                     ^
                                     | UART: camera TX25 -> drive RX18
                                Camera ESP32

FPV camera -------- independent video link --------> FPV goggles
```

The camera board has no LoRa module. Both radio boards use UART RX16/TX17;
those pins belong to GPS on the separate camera board.

## Run it

1. Download the whole repository and follow [setup](docs/setup.md).
2. Connect the boards using the [wiring tables](docs/wiring.md).
3. Upload each complete sketch folder to its matching ESP32.
4. Teach the person class as ID 1 in HuskyLens Object Recognition.
5. Connect the remote ESP32 to the computer, close Serial Monitor and run:

```powershell
py -m pip install -r tools/requirements.txt
py tools/gps_to_mgrs.py --port COM6
```

Replace COM6 with the remote board's port. A target report uses this format
(illustrative coordinates):

```text
14.19.13, TARGET, UPDATE, PEOPLE=1, TURN=23.8 deg left, RANGE=1.49 m, MGRS=35 VLG 88455 53098, NAV=EST
```

Time comes from the camera's clock/GPS. Missing time or coordinates appear as
`-`; navigation status explains a missing estimate. The program does not insert
simulated coordinates into live reports.

An offline converter test is available with `--demo`; every simulated line is
marked DEMO.

## Documentation

- [Setup and troubleshooting](docs/setup.md)
- [Wiring](docs/wiring.md)
- [Calibration and camera commands](docs/calibration.md)
- [Telemetry protocol](docs/protocol.md)
- [Tests](tests/README.md)

## Competition and team

<details>
<summary>Competition certificate</summary>

<img src="https://github.com/user-attachments/assets/3b7fd0e6-27e3-44f6-975c-dba003e6d654" alt="Sähköpaja competition certificate" width="600">

Our certificate from the Sähköpaja competition.

</details>

<details>
<summary>Team photo</summary>

<img src="https://github.com/user-attachments/assets/8adcb436-3225-4442-8abd-1b4252967008" alt="Two members of the four-person project team" width="600">

Two of the four team members who built the car and developed its electronics and software.

</details>

<!-- Demo video: add the published video or LinkedIn post URL here. -->

## References

[HuskyLens](https://wiki.dfrobot.com/sen0305/),
[BNO085](https://learn.adafruit.com/adafruit-9-dof-orientation-imu-fusion-breakout-bno085/arduino),
[Grove LoRa](https://wiki.seeedstudio.com/Grove_LoRa_Radio/),
[Bluepad32](https://bluepad32.readthedocs.io/).
The bundled Grove driver retains its [third-party license](libraries/GroveLoRaESP32/LICENSE).
