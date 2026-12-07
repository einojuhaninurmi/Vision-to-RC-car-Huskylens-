# Hardware and wiring

## Current camera bench

| Device or signal | Connection | Status |
| --- | --- | --- |
| Controller | ESP32-WROOM DevKit | User-reported hardware |
| HuskyLens | DFRobot HuskyLens K210, I2C mode | Current camera |
| HuskyLens SDA | ESP32 GPIO21 | Explicitly configured in the sketch |
| HuskyLens SCL | ESP32 GPIO22 | Explicitly configured in the sketch |
| Servo signal | ESP32 GPIO4 | Explicitly configured in the sketch |
| Servo supply | Separate power supply | User-reported arrangement |
| Ground | Common ground between ESP32 and servo supply | User-reported arrangement |
| Servo | Advertised 270-degree PWM positional servo | Exact model unknown |
| Serial Monitor | 115200 baud | Configured in the sketch |

Record the servo's exact model, supply requirements, documented pulse range, and actual linkage clearance before widening the working window. The project does not assign an electrical supply voltage or an angle conversion while those details are unknown. An earlier 180-degree servo failed, according to the project history.

## Planned vehicle and transmitter hardware

| Component | Intended role | Current evidence |
| --- | --- | --- |
| Second ESP32 | Handheld transmitter/controller | Planned two-board architecture |
| PS4 DualShock 4 | Driver input over Bluetooth | Bluepad32 planned; connection not confirmed here |
| Two Seeed Grove LoRa Radio 433 MHz modules | Control packets between ESP32 boards | One module returned `0x12` in a UART test; two-module radio link unconfirmed |
| L298N and motors | Vehicle drive | Outside the camera bench sketch |
| BNO085 | Vehicle orientation | Optional SPI reader implemented; exact breakout and wiring unverified |
| Goouuu Tech GT-U7 GPS | Vehicle position | Optional UART2 reader; proposed RX26/TX27 at 9600 baud |
| Radiolink 5.8 GHz analog AIO camera | Separate FPV video transmitter/camera | User-reported hardware |
| FPV receiver | Receive the analog video | Still on the shopping list |

### Previously working Grove UART test

- UART: `Serial1`.
- Baud rate: `57600`.
- ESP32 RX: GPIO16.
- ESP32 TX: GPIO17.
- Observed response: `0x12` from one module.

This response is a historical observation. It does not by itself establish an over-the-air link, packet reliability, or successful control between two ESP32 boards. The default camera mode includes no LoRa, Bluetooth or motor control and initializes no navigation sensors. Optional BNO085/GPS support is disabled behind `ENABLE_PERSON_GEOLOCATION`; see the [complete navigation wiring plan](navigation-wiring.md). The user also reports a High Accuracy Pi RTC; its DS3231 board identity and power wiring need confirmation.
