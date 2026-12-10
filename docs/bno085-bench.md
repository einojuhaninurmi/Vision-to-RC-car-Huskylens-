# Adafruit BNO085: first chassis-yaw test

The current `firmware/camera_bench/camera_bench.ino` already contains the SPI reader. The previous `IMU NOT READY` status means initialization/report setup did not succeed; it is separate from the north-calibration flags.

## Keep the working assembly

Keep GPS TXD -> GPIO16 / RXD -> GPIO17, servo SIG -> GPIO27, and HuskyLens/RTC SDA21/SCL22. The user reports integrated GPS and the UTC+2 clock working outdoors. IMU testing itself can be done indoors without a GPS fix or a camera target.

The new servo trial is 500-2300 us, with unchanged 5 us search and 10 us tracking. For the first endpoint check, use `p 1500` to hold, then approach the upper end through `p 2000`, `p 2100`, `p 2200` and `p 2300`, checking that the linkage remains free. If the servo buzzes, strains or stops gaining travel, return to `p 1500` and reduce the upper bound to the last usable value. The three-wire unit's exact electrical and mechanical limits are still unverified. A documented [270-degree feedback variant](https://www.dfrobot.com/product-1970.html) specifies 500-2500 us, but its four-wire pinout and rated travel must not be assumed for this unit. The proposed 200 us lower bound was not adopted.

## SPI edge-pin connections

Disconnect power before wiring. On the Adafruit BNO085, use the labelled edge pins:

| BNO085 pin | ESP32 connection |
| --- | --- |
| VIN | 3V3 |
| GND | Common GND |
| SCL / SCK | GPIO18 |
| SDA / MISO | GPIO19 |
| DI / MOSI | GPIO23 |
| CS | GPIO13 |
| INT | GPIO32 |
| RST | GPIO33 |
| P0 | 3V3 |
| P1 | 3V3 |

Leave 3Vo (regulator output), BT and the STEMMA QT connectors unused in this SPI arrangement. Both P0/P1 must be high when the sensor starts. INT and RST are required for reliable SPI operation. The four-wire QT connector is I2C and would connect the same SCL/SDA pins to a different bus; it is not the SPI connection above. Follow [Adafruit's SPI wiring](https://learn.adafruit.com/adafruit-9-dof-orientation-imu-fusion-breakout-bno085/arduino#spi-wiring) and [pin definitions/mode table](https://learn.adafruit.com/adafruit-9-dof-orientation-imu-fusion-breakout-bno085/pinouts).

Mount the IMU on the chassis, independent of the moving camera. Retain the reported +Y-forward, +X-right mounting and verify +Z points up.

## Confirmed camera-yaw references

On 2026-12-10, the user reported these physical camera directions with the current servo mounting:

| Servo command | Camera direction relative to the car | Camera yaw |
| --- | --- | --- |
| `p 1500` | Straight forward along the car's heading | 0 degrees |
| `p 2200` | 90 degrees left | -90 degrees |

Clockwise/right is positive in the navigation model, so left is negative. Increasing the pulse between these points turns the camera left. These observations refer to the car's heading; true-north heading still requires the separate mounted-IMU calibration.

The two user-reported points define a provisional linear mapping within **1500-2200 us**:

```cpp
cameraYawDeg = (pulseUs - 1500.0) * (-90.0 / 700.0);
```

This does not measure angles outside that interval or establish linearity across the servo's entire travel. Preserve these references only while the camera/servo mounting is unchanged. Check an intermediate angle before relying on the interpolation.

This update records the measurements in documentation only. The firmware calibration entries and `SERVO_YAW_CALIBRATED` remain unchanged; applying the measured pair to navigation is a separate firmware step.

## Start the test

1. Reconnect power/restart after the wiring is complete. Use the same combined `camera_bench` sketch with `ENABLE_PERSON_GEOLOCATION = 1`.
2. Open Serial Monitor at 115200 baud with Newline.
3. Send `p 1500` to hold the camera servo during the first orientation test.
4. Send `v` once to enable raw diagnostics. Startup should report `BNO085 SPI ready.`; sensor output should contain `IMU ready=1 sample=FRESH`.
5. Turn the chassis slowly about its vertical axis, keeping it roughly level. Verify that `raw_yaw_deg` changes and then settles while stationary. Turning only the camera servo should not rotate the chassis-mounted IMU.
6. Copy the IMU line while stationary, after a chassis turn and after stopping.

An initial accuracy below 2 can still produce a visible raw-yaw sample. It is not accepted as a navigation heading yet. `heading_valid=0` at low accuracy is expected. Keep `TRUE_NORTH_HEADING_CALIBRATED` and `SERVO_YAW_CALIBRATED` false until their physical measurements are complete. Mounting arrows alone do not establish true north.

If initialization still reports NOT READY, check the text labels and every row of the table, particularly P0/P1, INT/RST and the SCL/SDA/DI SPI roles. Restart after correcting the wiring, because the current firmware initializes the IMU at startup. GPS and clock diagnostics remain available while IMU initialization is missing.

## After fresh samples

Next measure the mounted IMU's true-north sign/offset, check the servo interpolation against the recorded 1500 us -> 0 degrees and 2200 us -> -90 degrees pair, and apply the pair to the firmware calibration settings. Recheck width range at multiple measured distances. Target position reports also require a fresh GPS fix with at least four satellites and two seconds of continuous target observation. No calibration flags are automatically enabled by adding this sensor.

## Validation

This guide reuses the already implemented SPI reader; no IMU runtime code was changed. The 2300 us upper-bound update passed combined and camera-only source syntax checks on actual Arduino-ESP32 4.0.0 (LEDC pin API) and Bluepad32 4.1.0 / Arduino-ESP32 2.0.17 (LEDC channel API). Full firmware linking remains blocked locally by the known esptool DLL extraction issue. The expanded physical travel and BNO085 readings still require user bench results.
