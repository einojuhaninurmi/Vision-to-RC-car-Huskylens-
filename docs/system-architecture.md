# Separate vision, drive, and remote controllers

## Current firmware

The active sketch is `firmware/camera_bench/camera_bench.ino`. It owns the camera servo and HuskyLens. BNO085/GPS geolocation and DS3231 diagnostics are enabled by default with `ENABLE_PERSON_GEOLOCATION = 1`; selecting 0 retains the earlier AprilTag-only mode. Sensor bench instructions are in [sensor-bench.md](sensor-bench.md). There is **no L298N drive-motor control, PS4 input, or LoRa messaging in the current camera firmware**.

The camera/navigation assembly can remain on a dedicated ESP32 on the car. Separating it does not require adding drive-motor outputs to that sketch.

## Selected bench arrangement with the existing two radios

Preserve the original requirement that the PS4 controller connects by Bluetooth to a nearby remote ESP32, with the control link to the car carried over LoRa:

```mermaid
flowchart LR
  PS4["PS4 DualShock 4"] -->|"Bluetooth"| REMOTE["Remote ESP32<br/>PS4 input + LoRa radio 1"]
  REMOTE <-->|"Bidirectional LoRa commands / telemetry"| DRIVE["Drive ESP32 on car<br/>LoRa radio 2 + L298N + motors"]
  VISION["Vision ESP32 on car<br/>HuskyLens + camera servo<br/>BNO085 + GPS + RTC"] -->|"UART TX25 -> RX18, 115200 baud"| DRIVE
```

This arrangement uses **three ESP32 boards and two LoRa modules**: one ESP32 in the handheld remote and two on the car. Vision sends telemetry over a short UART cable to the drive board, which owns the vehicle LoRa module and relays telemetry to the remote. Reverse camera commands would require a separately defined return connection; that direction is not wired or verified here.

On **2026-12-10**, the user reported data transfer working after connecting **vision GPIO25 TX -> drive GPIO18 RX**, with common GND. This supersedes the earlier drive GPIO26 RX proposal. The standalone GPS/UART test provided in chat uses UART1 TX25 with RX disabled, **115200 baud, 8N1**, and a newline-terminated message every **10 seconds** even without a GPS fix. Vision has no LoRa module. The user has supplied the drive relay source. Record the reported earlier link success separately from physical verification of the new event firmware. The combined repository camera firmware now integrates TGT event UART output, and firmware/drive_controller contains the adapted relay. Use the operator's 400 ms command interval; see full-camera-uart.md.

| Controller | Owns | Firmware status |
| --- | --- | --- |
| Vision/navigation ESP32, on car | HuskyLens, camera pan servo, BNO085 chassis heading, GT-U7 GPS; RTC belongs to this assembly | Camera bench and optional geolocation source exist; sensor integration/calibration remains to be verified; RTC status/time reading is implemented |
| Drive ESP32, on car | LoRa reception, authoritative drive-command validation, L298N outputs and motor stop behavior | User supplied the source; the adapted buffered telemetry relay is now in firmware/drive_controller |
| Remote ESP32, with operator | PS4 input, LoRa transmission and returned telemetry | User supplied a PS4Controller/RH_RF95 sketch in chat; it is not stored as repository firmware |

The FPV camera and its analog 5.8 GHz video receiver remain a separate video link. LoRa carries compact commands and measurements in this design.

## Working local UART test pins

Keep the existing vision-board GPS assignment and the previously tested Grove radio UART assignment on the other boards:

| Connection | Pins | Status |
| --- | --- | --- |
| Vision ESP32 GPS UART2 | RX16 / TX17, 9600 baud | User-reported working GPS/RTC reference; now configured in combined build |
| Vision ESP32 local UART1 | TX25; RX disabled | Standalone chat GPS/UART sender; user reports data transfer working |
| Drive ESP32 local UART receiver | RX18; no return TX connection | User-reported working receive pin; actual drive UART instance/source not supplied |
| Drive ESP32 Grove UART1 | RX16 / TX17 | Reuses the historical single-module test assignment |
| Remote ESP32 Grove UART1 | RX16 / TX17 | Reuses the historical single-module test assignment |

For the user-reported working local cable:

- Vision GPIO25 (TX) goes to drive GPIO18 (RX).
- Connect the board grounds and use 3.3 V UART logic.
- Both ends use 115200 baud, 8N1; the sender terminates each message with a newline.
- A single data wire plus GND is enough for this one-way UART link. No reverse TX/RX pair is established.
- Disconnect power before removing the inter-board cable for isolated BNO085 testing.

On the vision board, GPIO16/17 belong to GPS and GPIO27 belongs to servo PWM. The local sender uses GPIO25. Drive GPIO18 is on a different board from vision GPIO18, which remains the BNO085 SPI clock. GPS RXD stays on vision GPIO17. The last standalone GPS/UART test does not initialize BNO085, HuskyLens, servo PWM or RTC; restore the combined camera sketch or use an explicit IMU test before expecting BNO085 readings.

Seeed documents the Grove radio's UART interface and a two-radio point-to-point example in the [Grove LoRa guide](https://wiki.seeedstudio.com/Grove_LoRa_Radio/). That documents the radio interface; it does not independently verify this project's over-the-air receipt.

## What should be exchanged

The target-event rule is now immediate FIRST, ten-second visible UPDATE and one MULTI alert per encounter, with UART/LoRa transport and receiver-side MGRS formatting. See [target-reports.md](target-reports.md). The selected bench path is local UART through the drive board's LoRa relay; TGT v1 formatting and combined camera UART output are now implemented. TGT messages contain the selected target's provisional EST coordinates; legacy GPS_TEST messages still describe vehicle GPS status. FPV remains independent.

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
2. Preserve the user-reported TX25 -> drive RX18 UART route and inventory the available ESP32/radio boards.
3. Confirm packets between the two Grove radios without driving motors.
4. Implement remote and drive firmwares separately; validate motor stop behavior.
5. Integrate the tested local vision/drive UART route into the combined firmware and review the actual drive relay source.
6. Relay compact telemetry and camera requests after the basic drive-control link is established.

Future folders can be `firmware/remote_controller/`, `firmware/drive_controller/`, and a shared protocol directory. These names are a plan; they are not currently available sketches to flash.
