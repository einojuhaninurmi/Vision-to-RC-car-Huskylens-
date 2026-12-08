# Camera, BNO085, GT-U7 GPS, and RTC integration

## Confirmed context and scope

- Controller: ESP32-WROOM DevKit.
- Camera: HuskyLens K210; retain SDA GPIO21 and SCL GPIO22.
- Camera servo: the existing **270-degree positional servo**, signal GPIO27, separately powered with a shared ground. Its actual model and angle calibration remain unknown.
- IMU: BNO085 9-DoF mounted on the **car chassis**, not on the moving camera. User confirmed the **Adafruit 9-DoF Orientation IMU Fusion Breakout BNO085 with STEMMA QT**.
- GPS: user-identified **Goouuu Tech GT-U7**.
- Clock: user-described High Accuracy Pi RTC. The existing `MGRS_kello.ino` uses `RTC_DS3231`; verify that the physical board is the Seeed DS3231 version before using its power/pin assumptions below.
- The existing `Koordinaatti_MGRS.ino` initializes GPS UART2 at **9600 baud, RX16/TX17** and prints `lat,lon` at 115200 baud. This plan moves GPS to **RX26 with TX disabled** to keep GPIO16/17 available for the intended LoRa UART1 connection. The reference sketches were read and left unchanged.

The active default is now the combined Object Recognition ID-1 sensor bench, with hold-after-acquisition and independent GPS/IMU/RTC diagnostics. See [sensor-bench.md](sensor-bench.md) for the test procedure. Set `ENABLE_PERSON_GEOLOCATION = 0` only for the earlier AprilTag-only mode. Calibration flags remain false until measured. The projection produces **estimated** coordinates, not ground-truth person positions.

## Controller separation

This wiring guide belongs to the **dedicated camera/navigation ESP32**, not the drive-motor controller. The camera firmware has no L298N outputs. The proposed split and the original PS4 remote imply three ESP32 boards; the radio/UART alternatives are described in [system-architecture.md](system-architecture.md). GPS remains on this board's UART2 RX GPIO26, with TX disabled. Servo PWM now owns GPIO27. GPIO16/17 is reserved for its future local drive-board UART or its own radio, depending on the selected topology.

## Proposed signal wiring

All GPIO numbers below refer to ESP32 labels, not physical header row numbers. [Espressif's DevKit pin reference](https://docs.espressif.com/projects/esp-dev-kits/en/latest/esp32/esp32-devkitc/user_guide.html) documents these signals; check the header layout of your exact DevKit.

| Device signal | ESP32 connection | Notes |
| --- | --- | --- |
| HuskyLens SDA | GPIO21 | Existing I2C bus |
| HuskyLens SCL | GPIO22 | Existing I2C bus |
| Servo signal | GPIO27 | User-confirmed PWM pin; keep the narrow pulse window |
| GT-U7 TXD | GPIO26 / UART2 RX | Receive GPS NMEA data |
| GT-U7 RXD | Disconnected | UART2 TX is disabled; GPIO27 belongs only to the servo |
| BNO085 SCK / SCL | GPIO18 | SPI clock |
| BNO085 MISO / SDA | GPIO19 | Data from sensor to ESP32 |
| BNO085 MOSI / DI | GPIO23 | Data from ESP32 to sensor |
| BNO085 CS | GPIO13 | Dedicated chip select |
| BNO085 INT | GPIO32 | Data-ready input; connect it |
| BNO085 RST | GPIO33 | Reset output; connect it |
| DS3231 RTC SDA | Shield I2C SDA | Same bus as HuskyLens; verify shield routes it to GPIO21 |
| DS3231 RTC SCL | Shield I2C SCL | Same bus as HuskyLens; verify shield routes it to GPIO22 |
| Grounds | Common GND | ESP32, sensors, GPS, RTC and servo supply |
| Reserved UART1 RX / TX | GPIO16 / GPIO17 | Proposed vision-to-drive UART, or vision LoRa if that topology is selected; neither is implemented |

For the **Adafruit-style BNO085 pin names**, SPI uses SCL as SCK, SDA as MISO and DI as MOSI; P0 and P1 must both be high at startup. INT and RST are required for stable SPI operation. Other breakouts can expose different labels/jumpers: verify their schematic before applying this mapping. [Adafruit SPI wiring](https://learn.adafruit.com/adafruit-9-dof-orientation-imu-fusion-breakout-bno085/arduino#spi-wiring), [mode-selection table](https://learn.adafruit.com/adafruit-9-dof-orientation-imu-fusion-breakout-bno085/pinouts).

SPI is chosen because Adafruit documents BNO08x I2C compatibility problems with ESP32. Keep HuskyLens and the RTC on I2C. [BNO08x compatibility notes](https://learn.adafruit.com/adafruit-9-dof-orientation-imu-fusion-breakout-bno085/arduino).

```mermaid
flowchart LR
  ESP["ESP32-WROOM DevKit"]
  HUSKY["HuskyLens K210"]
  BNO["BNO085 on car chassis"]
  GPS["GT-U7 GPS"]
  RTC["DS3231 RTC, if confirmed"]
  SERVO["270-degree camera servo"]
  POWER["Separate servo supply"]
  ESP <-->|"I2C: SDA21, SCL22"| HUSKY
  ESP <-->|"Shield I2C: verify SDA21, SCL22"| RTC
  ESP <-->|"SPI: SCK18, MISO19, MOSI23; CS13, INT32, RST33"| BNO
  GPS -->|"TXD to RX26, 9600 baud"| ESP
  ESP -->|"PWM GPIO27"| SERVO
  POWER -->|"Model-rated supply"| SERVO
```

## Power and logic levels

1. Retain the servo's separate, model-rated supply and connect its ground to ESP32 GND. Do not power the servo from the ESP32 3V3 pin.
2. The GT-U7 carrier is documented by a supplier for **3.6-5 V input** and **9600 baud**. Use its specified VCC or USB supply, not the ESP32 3V3 rail as an assumed carrier supply. Do not feed the same GPS carrier from two supplies unless its schematic permits it. [GT-U7 carrier specifications](https://www.laskakit.cz/en/goouuu-tech-gt-u7-gps-modul-ublox-stm32-s-eeprom--neo-6m-kompatibilni/).
3. GPS VCC input voltage does **not** establish its UART voltage. Verify TXD logic is compatible with ESP32's 3.3 V domain before connecting it; use an appropriate level interface if needed. The ESP32 TX signal is 3.3 V.
4. An **Adafruit BNO085 breakout** accepts 3-5 V at VIN; with ESP32, its documented wiring uses 3.3 V. Feed VIN, not the `3Vo` regulator-output pin. If your board is a different BNO085 breakout, confirm its VIN/VCC requirement first. [Adafruit power pins](https://learn.adafruit.com/adafruit-9-dof-orientation-imu-fusion-breakout-bno085/pinouts).
5. If the RTC is the **Seeed High Accuracy Pi RTC DS3231**, its specified operating supply is **3.3 V** and its I2C address is **0x68**. Its RX/TX breakout is only Raspberry Pi header passthrough, not a GPS receiver interface implemented by the clock. [Seeed RTC documentation](https://wiki.seeedstudio.com/High_Accuracy_Pi_RTC-DS3231/).
6. Keep the ESP32-side I2C pull-ups in the 3.3 V domain. Reuse the working HuskyLens power arrangement and check any module's pull-up rail before sharing the bus. A powered Raspberry Pi and an ESP32 should not both independently drive this I2C bus as masters in this plan; connect the RTC as an ESP32 peripheral.

The BNO085 breakout is now user-confirmed Adafruit. The RTC board variant and Aalto shield I2C routing still need confirmation. These conditions are part of the wiring specification, not a claim that every board carrying the same chip has identical power circuitry.

## Bring-up order

1. Keep `ENABLE_PERSON_GEOLOCATION` at **0** and test the updated camera hold behavior first.
2. Test the GT-U7 alone using the existing GPS sketch. For this robot pin plan, change its setup line to:

   ```cpp
   GPSSerial.begin(9600, SERIAL_8N1, 26, 27);
   ```

   Verify NMEA reception and a valid fix with a clear sky view. Serial Monitor stays at 115200 baud. The GPS UART speed and USB monitor speed are separate settings.
3. Wire and test BNO085 SPI, including mode straps, INT, reset, and common ground. Mount it rigidly on the chassis and verify orientation changes when the car rotates, independent of servo movement.
4. If the RTC model is confirmed, attach it to the shield I2C port and verify its SDA21/SCL22 routing. DS3231 status/time appears in the compact two-second panel; `v` enables one-second raw diagnostics. GPS fixes directly supply position; RTC time is not required for projection. The RTC automatically sets itself once per boot after fresh GPS position and valid UTC arrive; `t` repeats the synchronization manually.
5. Install the Arduino libraries used by the optional mode: **HUSKYLENS**, **TinyGPSPlus**, **Adafruit BNO08x**, **Adafruit BusIO**, **Adafruit Unified Sensor**, and **RTClib by Adafruit**.
6. Download the entire `firmware/camera_bench` folder, verify `ENABLE_PERSON_GEOLOCATION` is **1** (the new default) in `camera_bench.ino`, and use Verify before uploading. This selects `ALGORITHM_OBJECT_RECOGNITION`, so teach the intended person category/target as learned ID 1 in that algorithm. An AprilTag learned in another algorithm is not the same training.

## Calibration and coordinate validity

### Width model

The optional mode uses **width only** for range; a five-sample moving average smooths it. Bottom clipping does not invalidate width by itself, but left/right clipping does. Defaults `REAL_HUMAN_WIDTH = 0.45` m and `FOCAL_LENGTH_PX = 250` px are starting assumptions. The person detector's full bounding box is not a guaranteed shoulder measurement. [DFRobot Object Recognition](https://wiki.dfrobot.com/sen0305/docs/22637).

At a measured 3.0 m, keep the same target centered, stable and fully visible horizontally, then send **`c 300`** with a newline. The printed effective focal value is `mean_width_px * 3.0 / 0.45`; a 38 px reference gives about 253.33 px. This is a per-target empirical calibration, not proof of a universal human width. Copy a measured value into the config and set `CAMERA_METRIC_CALIBRATED` if it is to persist; otherwise calibration remains in RAM.

### Existing 270-degree servo

Keep the current 1300-1700 us working window. Measure camera yaw relative to the chassis at two commands within that window, with **right/clockwise positive** and straight ahead zero. Enter the pulse/yaw pairs in `person_navigation_config.h` and then set `SERVO_YAW_CALIBRATED`. Both yaw defaults are intentionally zero and invalid until measured. Do not apply a 180-degree mapping or `servoAngle - 90` to the present servo. The two-point interpolation is an estimate; physical servo lag, linkage backlash and unmeasured camera motion remain limitations.

### BNO085 chassis heading

Use the magnetically referenced **rotation vector**, not the drifting game-rotation vector. The code prints `raw_imu_yaw_deg`; its axis convention is not assumed to be car heading. The user-confirmed mounting is +Y forward and +X right; verify +Z up. The expected level-ENU yaw sign is provisionally -1 with a zero mounting offset. Verify `HEADING_SIGN` and `HEADING_MOUNT_OFFSET_DEG` with north/east/south/west tests on the actual mounted car. Correct magnetic north to true north using an appropriate local declination, or calibrate directly to a known true-north reference without adding that correction twice. Only then set `TRUE_NORTH_HEADING_CALIBRATED`.

### Calculation and limits

`navigation_math.h` contains `calculateTargetGPS(...)`. It implements inverse-width range, camera pixel offset, chassis heading plus calibrated camera yaw, and local north/east coordinate offsets. The requested linear `60/320` pixel-angle formula is selectable. The optional `atan((x-160)/focal)` model is consistent with calibrated pinhole geometry; a focal length of 250 px and a 60-degree FOV are not exactly the same camera model. [Pinhole projection reference](https://docs.opencv.org/4.x/d9/d0c/group__calib3d.html).

Coordinate output requires a fresh GPS fix (maximum age 2 s, at least four satellites), a fresh BNO085 heading with sufficient reported accuracy, all three calibrations, and a centered target with an unchanged servo command for 300 ms. It rejects missing measurements, non-finite inputs, polar/singular cases, and projections beyond the local 1 km bound. There are no fabricated fallback coordinates.

The planar calculation treats optical depth as horizontal ground distance: keep the target near the image center and the camera approximately level. It does not compensate for height difference, camera pitch, target rotation, lens distortion, GPS antenna offset or magnetic interference. GPS position and heading uncertainty propagate to the target estimate. Six decimal places are formatting, not a statement of sub-meter accuracy.

## Computer-side MGRS conversion

The supplied `Koordinaatti_MGRS.ino` sends **two fields**, `lat,lon`, while `MGRS kääntö.py` expected **three**, `time,lat,lon`. The replacement `tools/gps_to_mgrs.py` accepts both and the new confirmed-target report:

```text
TARGET_CONFIRMED,version,sequence,id,confirmed_ms,distance_m,turn_deg,bearing_deg,target_lat,target_lon
```

The Python program runs on Windows, not on the ESP32. Close Arduino Serial Monitor before it opens the same port. Use the actual current COM port:

```powershell
python -m pip install -r tools/requirements.txt
python tools/gps_to_mgrs.py --port COM10
```

New target reports are shown as an MGRS operator message with estimated range, true bearing and signed turn direction relative to the car. They require two seconds of continuous detection and a current valid calibrated position; see [target-reports.md](target-reports.md). Older `TARGET_GPS` records remain labelled `target_estimate`, and original GPS records remain labelled `car`. The program does not save positions or send them anywhere.

## Current validation

The user is preparing the combined sensor test with servo GPIO27 and no other changes to the discussed pins. Source syntax passed for both modes on Arduino-ESP32 4.0.0 and the existing mathematical/gate checks passed; no live navigation or coordinate-accuracy result is claimed. Full firmware generation remains blocked by esptool DLL extraction. Verify RTC identity, shield routing, power and physical behavior during the bench test.
