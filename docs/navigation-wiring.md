# Camera, BNO085, GT-U7 GPS, and RTC integration

## Confirmed context and scope

- Controller: ESP32-WROOM DevKit.
- Camera: HuskyLens K210; retain SDA GPIO21 and SCL GPIO22.
- Camera servo: the existing **270-degree positional servo**, signal GPIO27, separately powered with a shared ground. User reports 1500 us straight forward and 2200 us 90 degrees left; full linearity remains provisional.
- IMU: BNO085 9-DoF mounted on the **car chassis**, not on the moving camera. User confirmed the **Adafruit 9-DoF Orientation IMU Fusion Breakout BNO085 with STEMMA QT**.
- GPS: user-identified **Goouuu Tech GT-U7**.
- Clock: user-described High Accuracy Pi RTC. The existing `MGRS_kello.ino` uses `RTC_DS3231`; verify that the physical board is the Seeed DS3231 version before using its power/pin assumptions below.
- The user now reports GPS/RTC working with the supplied reference: **GPS UART2 9600 baud, RX16/TX17**, shared I2C SDA21/SCL22 and RTC set to **UTC+2**. The combined build adopts those pins and the GPS -> I2C -> RTC order. The [preserved reference sketch](../firmware/gps_clock_bench/gps_clock_bench.ino) and [integration sequence](gps-clock-baseline.md) document that baseline. This observation does not establish a cause for the earlier GPIO26 test failure.

The active default is now the combined Object Recognition ID-1 sensor bench, with hold-after-acquisition and independent GPS/IMU/RTC diagnostics. See [sensor-bench.md](sensor-bench.md) for the test procedure. Set `ENABLE_PERSON_GEOLOCATION = 0` only for the earlier AprilTag-only mode. Calibration flags remain false until measured. The projection produces **estimated** coordinates, not ground-truth person positions.

## Controller separation

This wiring guide belongs to the **dedicated camera/navigation ESP32**, not the drive-motor controller. The camera firmware has no L298N outputs. The proposed split and the original PS4 remote imply three ESP32 boards; the radio/UART alternatives are described in [system-architecture.md](system-architecture.md). GPS now owns UART2 **RX16/TX17** on this board, and servo PWM owns GPIO27. Camera UART1 TX25 now sends to drive RX18 at 115200 baud, with common GND and no return data wire. The camera has no radio.

## Proposed signal wiring

All GPIO numbers below refer to ESP32 labels, not physical header row numbers. [Espressif's DevKit pin reference](https://docs.espressif.com/projects/esp-dev-kits/en/latest/esp32/esp32-devkitc/user_guide.html) documents these signals; check the header layout of your exact DevKit.

| Device signal | ESP32 connection | Notes |
| --- | --- | --- |
| HuskyLens SDA | GPIO21 | Existing I2C bus |
| HuskyLens SCL | GPIO22 | Existing I2C bus |
| Servo signal | GPIO27 | User-selected 500-2300 us trial; yaw still needs calibration |
| GT-U7 TXD | GPIO16 / UART2 RX | User-reported working GPS reception |
| GT-U7 RXD | GPIO17 / UART2 TX | Match working reference; no configuration commands are sent |
| BNO085 SCK / SCL | GPIO18 | SPI clock |
| BNO085 MISO / SDA | GPIO19 | Data from sensor to ESP32 |
| BNO085 MOSI / DI | GPIO23 | Data from ESP32 to sensor |
| BNO085 CS | GPIO13 | Dedicated chip select |
| BNO085 INT | GPIO32 | Data-ready input; connect it |
| BNO085 RST | GPIO33 | Reset output; connect it |
| DS3231 RTC SDA | Shield I2C SDA | Same bus as HuskyLens; verify shield routes it to GPIO21 |
| DS3231 RTC SCL | Shield I2C SCL | Same bus as HuskyLens; verify shield routes it to GPIO22 |
| Grounds | Common GND | ESP32, sensors, GPS, RTC and servo supply |
| Camera UART1 TX | GPIO25 -> drive GPIO18 RX | Working bench wiring; combined event sender, 115200 baud |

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
  GPS <-->|"TXD to RX16, RXD to TX17; 9600 baud"| ESP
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

1. Retain the user-reported working GPS/RTC wiring: GPS TXD -> GPIO16, RXD -> GPIO17, carrier VCC 5 V and common GND; RTC on SDA21/SCL22. Keep `firmware/gps_clock_bench/gps_clock_bench.ino` as the standalone reference.
2. Install **HUSKYLENS**, **TinyGPSPlus**, **Adafruit BNO08x**, **Adafruit BusIO**, **Adafruit Unified Sensor**, and **RTClib by Adafruit**. Download all nine files in `firmware/camera_bench`, including `rolling_count_peak.h`.
3. Upload `camera_bench.ino` with its default `ENABLE_PERSON_GEOLOCATION = 1`. The combined startup now begins GPS, then I2C and RTC, before initializing the servo, IMU and camera. Check GPS `FIX` and RTC `UTC+02:00` in the two-second status panel; `d` requests a snapshot.
4. Add HuskyLens on the same I2C bus, with its working 5 V supply. Teach Object Recognition ID 1. Add the separately powered GPIO27 servo and verify 5 us search / 10 us tracking. The combined main loop does not copy the reference sketch's one-second delay.
5. Follow [the BNO085 first-test guide](bno085-bench.md) and connect SPI using the table above, including both mode straps, INT, RST and common ground. Mount it rigidly on the chassis and verify changing orientation independently of camera motion. Missing IMU initialization leaves GPS/RTC/camera diagnostics running; restart after correcting its wiring.
6. The RTC stores GPS UTC plus `RTC_UTC_OFFSET_HOURS = 2` by default, once per boot after a fresh position and calendar. Set 3 for summer manually. `t` resynchronizes using the current offset; raw GPS diagnostics remain UTC. GPS position and IMU heading supply navigation directly.
7. Calibrate width, measured servo yaw and true-north heading before target coordinates. See [the combined test guide](sensor-bench.md) and [working GPS/RTC integration steps](gps-clock-baseline.md).

## Calibration and coordinate validity

### Width model

The optional mode uses **width only** for range; a five-sample moving average smooths it. Bottom clipping does not invalidate width by itself, but left/right clipping does. Defaults `REAL_HUMAN_WIDTH = 0.45` m and `FOCAL_LENGTH_PX = 250` px are starting assumptions. The person detector's full bounding box is not a guaranteed shoulder measurement. [DFRobot Object Recognition](https://wiki.dfrobot.com/sen0305/docs/22637).

At a measured 3.0 m, keep the same target centered, stable and fully visible horizontally, then send **`c 300`** with a newline. The printed effective focal value is `mean_width_px * 3.0 / 0.45`; a 38 px reference gives about 253.33 px. This is a per-target empirical calibration, not proof of a universal human width. Copy a measured value into the config and set `CAMERA_METRIC_CALIBRATED` if it is to persist; otherwise calibration remains in RAM.

### Existing 270-degree servo

The working trial remains 500-2300 us. User-reported points are now entered in the configuration: **1500 us -> 0 degrees**, **2200 us -> -90 degrees**. Right/clockwise is positive. Full-travel linearity remains unverified and `SERVO_YAW_CALIBRATED` stays false; provisional interpolation/extrapolation is flagged. Do not apply a 180-degree mapping or `servoAngle - 90` to the present servo. The two-point interpolation is an estimate; physical servo lag, linkage backlash and unmeasured camera motion remain limitations.

### BNO085 chassis heading

Use the magnetically referenced **rotation vector**, not the drifting game-rotation vector. The code prints `raw_imu_yaw_deg`; its axis convention is not assumed to be car heading. The user-confirmed mounting is +Y forward and +X right; verify +Z up. The expected level-ENU yaw sign is provisionally -1 with a zero mounting offset. Verify `HEADING_SIGN` and `HEADING_MOUNT_OFFSET_DEG` with north/east/south/west tests on the actual mounted car. Correct magnetic north to true north using an appropriate local declination, or calibrate directly to a known true-north reference without adding that correction twice. Only then set `TRUE_NORTH_HEADING_CALIBRATED`.

### Calculation and limits

`navigation_math.h` contains `calculateTargetGPS(...)`. It implements inverse-width range, camera pixel offset, chassis heading plus calibrated camera yaw, and local north/east coordinate offsets. The requested linear `60/320` pixel-angle formula is selectable. The optional `atan((x-160)/focal)` model is consistent with calibrated pinhole geometry; a focal length of 250 px and a 60-degree FOV are not exactly the same camera model. [Pinhole projection reference](https://docs.opencv.org/4.x/d9/d0c/group__calib3d.html).

The legacy strict estimate path retains its calibration gates. The active TGT preview instead requires a fresh valid GPS fix (maximum age 2 s), a fresh IMU sample and current full-width range; uncalibrated/low-accuracy/unsettled geometry is explicitly flagged with EST. Set ALLOW_UNCALIBRATED_TARGET_ESTIMATES=false to suppress coordinates until quality flags clear. Invalid inputs and projections beyond 1 km are rejected. There are no fabricated fallback coordinates.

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

New target reports are shown as an MGRS operator message with estimated range and chassis-relative turn direction relative to the car. They use immediate FIRST, ten-second visible UPDATE and one MULTI announcement per encounter, with EST validity flags; see [target-reports.md](target-reports.md). Older `TARGET_GPS` records remain labelled `target_estimate`, and original GPS records remain labelled `car`. The program does not save positions or send them anywhere.

## Current validation

The user is preparing the combined sensor test with servo GPIO27 and no other changes to the discussed pins. Source syntax passed for both modes on Arduino-ESP32 4.0.0 and the existing mathematical/gate checks passed; no live navigation or coordinate-accuracy result is claimed. Full firmware generation remains blocked by esptool DLL extraction. Verify RTC identity, shield routing, power and physical behavior during the bench test.
