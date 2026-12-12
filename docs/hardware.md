# Hardware and wiring

## Current combined bench

Use the [combined sensor test guide](sensor-bench.md) for the complete current wiring and commands.

| Device or signal | Connection | Status |
| --- | --- | --- |
| Controller | ESP32-WROOM DevKit | User-reported hardware |
| HuskyLens | DFRobot HuskyLens K210, I2C mode | Current camera |
| HuskyLens SDA | ESP32 GPIO21 | Explicitly configured in the sketch |
| HuskyLens SCL | ESP32 GPIO22 | Explicitly configured in the sketch |
| Servo signal | ESP32 GPIO27 | Explicitly configured in the sketch |
| Servo supply | Separate power supply | User-reported arrangement |
| Ground | Common ground between ESP32 and servo supply | User-reported arrangement |
| Servo | Advertised 270-degree PWM positional servo | Exact model unknown |
| Serial Monitor | 115200 baud | Configured in the sketch |

Record the servo's exact model, supply requirements, documented pulse range, and actual linkage clearance before widening the working window. The project does not assign an electrical supply voltage or an angle conversion while those details are unknown. An earlier 180-degree servo failed, according to the project history.

## Vehicle and transmitter hardware

| Component | Intended role | Current evidence |
| --- | --- | --- |
| Vision ESP32 on car | Camera/navigation assembly | Existing active sketch; no drive-motor outputs |
| Drive ESP32 on car | L298N/motors and vehicle LoRa endpoint | Separate board/firmware proposed |
| Remote ESP32 with operator | PS4/Bluetooth and remote LoRa endpoint | Original remote-control role; separate firmware still planned |
| PS4 DualShock 4 | Driver input over Bluetooth | Bluepad32 planned; connection not confirmed here |
| Two Seeed Grove LoRa Radio 433 MHz modules | Control packets between ESP32 boards | One module returned `0x12` in a UART test; two-module radio link unconfirmed |
| L298N and motors | Vehicle drive | Outside the camera bench sketch |
| BNO085 | Vehicle orientation | SPI reader implemented; user confirmed Adafruit STEMMA QT breakout; live operation unverified |
| Goouuu Tech GT-U7 GPS | Vehicle position | User reports GPS/RTC success with UART2 RX16/TX17 at 9600 baud; combined revision now follows it |
| Radiolink 5.8 GHz analog AIO camera | Separate FPV video transmitter/camera | User confirms power from drive ESP32 board 5 V and GND; video received on FPV goggles (2026-12-12) |
| FPV goggles with receiver | Receive the analog video | User-confirmed successful reception (2026-12-12) |

### Confirmed FPV connection (2026-12-12)

| FPV camera connection | Drive ESP32 board connection |
| --- | --- |
| Camera power input | 5 V |
| Camera ground | GND |

This records the user's working power connection. Video is transmitted by the analog camera over its own 5.8 GHz link and received on FPV goggles; the ESP32 and LoRa radio do not carry the video.

### Previously working Grove UART test

- UART: `Serial1`.
- Baud rate: `57600`.
- ESP32 RX: GPIO16.
- ESP32 TX: GPIO17.
- Observed response: `0x12` from one module.

On the **vision ESP32**, GPIO16/17 now belong to GPS and cannot also be used for a radio. The historical radio assignment can remain on the separate drive/remote boards. On 2026-12-10, the user reported the standalone inter-board UART test working with **vision GPIO25 TX -> drive GPIO18 RX**, common GND and **115200 baud**. Drive GPIO18 replaces the earlier RX26 proposal; vision has no LoRa module.

This response is a historical observation. It does not by itself establish an over-the-air link, packet reliability, or successful control between two ESP32 boards. The current combined mode includes no LoRa, Bluetooth or motor control. `ENABLE_PERSON_GEOLOCATION = 1` now enables BNO085/GPS/DS3231 diagnostics by default; `0` retains the earlier AprilTag-only mode. See the [complete navigation wiring plan](navigation-wiring.md). The user also reports a High Accuracy Pi RTC; its DS3231 board identity and power wiring need confirmation. The agreed layout places the RTC on the shield I2C port and HuskyLens directly on GPIO21/22. The Aalto shield's SDA21/SCL22 routing still needs checking.

## Separate controller roles

The proposed vision/drive separation preserves the original handheld PS4/LoRa remote by using three ESP32 boards total. Two LoRa modules suffice when drive and vision exchange local data over UART; giving vision its own LoRa endpoint requires a third radio. The user is now testing the wired UART route, with drive RX18 receiving from vision TX25. See [system-architecture.md](system-architecture.md) for the diagram, confirmed bench pins, message ownership and repository implementation status.
