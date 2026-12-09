# Separate vision, drive, and remote controllers

## Current firmware

The active sketch is `firmware/camera_bench/camera_bench.ino`. It owns the camera servo and HuskyLens. BNO085/GPS geolocation and DS3231 diagnostics are enabled by default with `ENABLE_PERSON_GEOLOCATION = 1`; selecting 0 retains the earlier AprilTag-only mode. Sensor bench instructions are in [sensor-bench.md](sensor-bench.md). There is **no L298N drive-motor control, PS4 input, or LoRa messaging in the current camera firmware**.

The camera/navigation assembly can remain on a dedicated ESP32 on the car. Separating it does not require adding drive-motor outputs to that sketch.

## Proposed arrangement with the existing two radios

Preserve the original requirement that the PS4 controller connects by Bluetooth to a nearby remote ESP32, with the control link to the car carried over LoRa:

```mermaid
flowchart LR
  PS4["PS4 DualShock 4"] -->|"Bluetooth"| REMOTE["Remote ESP32<br/>PS4 input + LoRa radio 1"]
  REMOTE <-->|"Bidirectional LoRa commands / telemetry"| DRIVE["Drive ESP32 on car<br/>LoRa radio 2 + L298N + motors"]
  DRIVE <-->|"Short wired UART inside car"| VISION["Vision ESP32 on car<br/>HuskyLens + camera servo<br/>BNO085 + GPS + RTC"]
```

This proposal uses **three ESP32 boards and two LoRa modules**: one ESP32 in the handheld remote and two on the car. The two car boards exchange local data over a short UART connection. The drive board relays relevant vision telemetry to the remote over its radio and forwards camera commands in the other direction.

This is a proposed topology, not a radio link that has already been implemented or tested. The user has not yet selected wired UART versus a third radio for the car-board connection.

| Controller | Owns | Firmware status |
| --- | --- | --- |
| Vision/navigation ESP32, on car | HuskyLens, camera pan servo, BNO085 chassis heading, GT-U7 GPS; RTC belongs to this assembly | Camera bench and optional geolocation source exist; sensor integration/calibration remains to be verified; RTC status/time reading is implemented |
| Drive ESP32, on car | LoRa reception, authoritative drive-command validation, L298N outputs and motor stop behavior | Separate firmware still to be implemented |
| Remote ESP32, with operator | Bluepad32/PS4 input, LoRa transmission and returned telemetry | Separate firmware still to be implemented |

The FPV camera and its analog 5.8 GHz video receiver remain a separate video link. LoRa carries compact commands and measurements in this design.

## Proposed local UART pins

Keep the existing vision-board GPS assignment and the previously tested Grove radio UART assignment on the other boards:

| Connection | Proposed pins | Status |
| --- | --- | --- |
| Vision ESP32 GPS UART2 | RX16 / TX17, 9600 baud | User-reported working GPS/RTC reference; now configured in combined build |
| Vision ESP32 local UART1 | RX26 / TX25 | Updated proposal; no inter-board UART code added yet |
| Drive ESP32 local UART2 | RX26 / TX27 | Proposed; no drive code added yet |
| Drive ESP32 Grove UART1 | RX16 / TX17 | Reuses the historical single-module test assignment |
| Remote ESP32 Grove UART1 | RX16 / TX17 | Reuses the historical single-module test assignment |

For the proposed local cable:

- Vision GPIO25 (TX) goes to drive GPIO26 (RX).
- Vision GPIO26 (RX) receives from drive GPIO27 (TX).
- Connect the board grounds and use 3.3 V UART logic.

On the vision board, GPIO16/17 now belong to GPS and GPIO27 belongs to servo PWM. GPIO25/26 are only a future-link proposal, updated to avoid the GPS conflict. GPS RXD connects to GPIO17 as in the working reference. Identical GPIO numbers on different ESP32 boards are separate electrical pins. Do not connect the proposed local UART to the vision GPS pins. Agree on and test a local UART baud rate in both future firmwares; none is silently configured by this document.

Seeed documents the Grove radio's UART interface and a two-radio point-to-point example in the [Grove LoRa guide](https://wiki.seeedstudio.com/Grove_LoRa_Radio/). That confirms the intended interface, not success of this project's radio test. Only a response from one module has been observed here.

## What should be exchanged

The requested target-event rule is implemented as a two-second observation gate and USB serial preview, with receiver-side MGRS formatting. See [target-reports.md](target-reports.md). Its eventual UART/LoRa transport depends on the still-pending topology choice; FPV remains independent.

| Direction | Intended information |
| --- | --- |
| Remote to drive | Fresh throttle/steering/stop commands, selected mode and camera requests |
| Drive to vision | Camera mode/manual-pan requests and relevant vehicle state |
| Vision to drive | Target-visible flag, image error, servo command, range/bearing estimates, estimated target position, GPS/heading validity and data ages |
| Drive to remote | Drive/link status, acknowledgements and relayed vision telemetry |

Use explicit message types, protocol version, source/destination, sequence numbers and integrity checks when implementing these links. Carry validity and age with navigation data. Give current drive commands priority over optional telemetry and measure actual packet timing before choosing update rates.

Drive-motor stop behavior must live on the **drive ESP32**. Missing or stale valid operator commands should stop drive output independently of vision processing. Target detection or estimated GPS coordinates must not automatically become motor commands; any later autonomous mode needs a separate explicit design.

## If LoRa is required on both car boards

That is also possible, but preserving the original remote ESP32 means **three ESP32 boards and three LoRa modules**: remote, drive and vision. Each radio node needs addressing and coordinated transmissions. Do not treat three radios as two independent simultaneous point-to-point links on the same settings. The proposed vision GPIO25/26 pair could then be assigned to its own radio instead of the local UART, after topology and pin confirmation; GPIO16/17 remain assigned to GPS.

An arrangement with only **two ESP32 boards total** can put vision on one and drive/PS4 Bluetooth on the other, but the operator's PS4 connection is then directly to the car and depends on that Bluetooth link. It does not preserve the original remote-ESP32-to-car LoRa control arrangement.

## Implementation order

1. Keep the existing vision sketch focused on camera tracking and independently validate its sensors.
2. Select the topology and inventory the available ESP32/radio boards.
3. Confirm packets between the two Grove radios without driving motors.
4. Implement remote and drive firmwares separately; validate motor stop behavior.
5. Add the local vision/drive UART or the explicitly selected three-node radio scheme.
6. Relay compact telemetry and camera requests after the basic drive-control link is established.

Future folders can be `firmware/remote_controller/`, `firmware/drive_controller/`, and a shared protocol directory. These names are a plan; they are not currently available sketches to flash.
