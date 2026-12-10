# Combined camera and sensor bench

**Current telemetry:** [install both complete firmwares](full-camera-uart.md). FIRST / ten-second UPDATE / one MULTI alert now replace two-second confirmed-only USB emission. Provisional EST coordinates carry quality flags; missing inputs remain empty.


## Purpose and current state

Test HuskyLens tracking, the camera servo, GT-U7 GPS reception, DS3231 time and BNO085 orientation on **one camera/navigation ESP32**. No LoRa, Bluetooth or drive-motor firmware is needed for this milestone.

The active sketch is `firmware/camera_bench/camera_bench.ino`. It now defaults to `ENABLE_PERSON_GEOLOCATION = 1`: **Object Recognition, learned ID 1**, width-based range and independent sensor diagnostics. The earlier AprilTag mode remains available with the flag set to 0.

The user confirmed **servo signal GPIO27**, then reported GPS and RTC working with **UART2 RX16/TX17** and **RTC UTC+2** in the supplied reference sketch. The combined build now adopts that GPS wiring and GPS -> I2C -> RTC startup order. The integrated revision and measurement accuracy still require a physical test; see [the preserved GPS/RTC baseline](gps-clock-baseline.md).

## Current requested motion test

`continuousSearchTest = true` in `camera_bench.ino` now makes the camera servo scan whenever ID 1 is missing, follow while it is visible, and immediately resume scanning when it disappears. `stepUs` remains **5 us** and `followStepUs` is now **10 us**, with limits **500-2300 us**, a 1500 us startup command, nominal 40 ms updates and the existing one-second endpoint pause. GPIO27 remains the servo output.

After a tracking correction actually changes the pulse command, its sign becomes the next search direction. On loss, the scan continues that way; centered frames, manual hold and a correction clamped to no movement do not overwrite it. With no tracking movement yet, the previous search direction remains. Endpoints retain their normal pause/reversal. The loss message prints the signed search step (`+5` or `-5` us).

Search releases the old box association so a new ID-1 detection is not excluded by the previous box position. Reacquisition starts a new spatial track; telemetry FIRST is independently rearmed only after 1500 ms without ID-1 detections. Set `continuousSearchTest = false` to restore the earlier hold-after-acquisition policy; this does not change the separately configured pulse window or steps. `p <us>` still pauses automatic motion, and `a` resumes the chosen mode. Camera communication failures still hold the command.

The wider range was explicitly requested for testing. Test with unobstructed mechanics; these commands do not establish actual camera yaw or full rated travel. The user now confirms physical servo motion and tracking with 5 us search / 10 us tracking. They also report a close range estimate at one unspecified distance. The new direction-memory change is source-checked and still needs its own physical test; range accuracy at multiple distances remains unverified.

## Wiring

Use GPIO labels, not physical header row numbers. Make connections with power off.

| Device | Device pin | Camera ESP32 connection |
| --- | --- | --- |
| HuskyLens | T / SDA | GPIO21 |
| HuskyLens | R / SCL | GPIO22 |
| HuskyLens | - / GND | Common GND |
| HuskyLens | + / VCC | Regulated 5 V |
| DMS-MG90-A servo | White / PWM input | **GPIO27** |
| Servo | Red / power + | User-reported regulated 5 V servo supply |
| Servo | Black / GND | Servo supply negative and common ESP32 GND |
| GT-U7 GPS | TXD | **GPIO16**, UART2 RX, 9600 baud |
| GT-U7 GPS | RXD | **GPIO17**, UART2 TX, 3.3 V logic |
| GT-U7 GPS | VCC | Regulated 5 V for the documented carrier |
| GT-U7 GPS | GND | Common GND |
| Adafruit BNO085 | VIN | 3V3 |
| Adafruit BNO085 | GND | Common GND |
| Adafruit BNO085 | SCL / SCK | GPIO18 |
| Adafruit BNO085 | SDA / MISO | GPIO19 |
| Adafruit BNO085 | DI / MOSI | GPIO23 |
| Adafruit BNO085 | CS | GPIO13 |
| Adafruit BNO085 | INT | GPIO32 |
| Adafruit BNO085 | RST | GPIO33 |
| Adafruit BNO085 | P0 and P1 | Both to 3V3 for SPI |
| Adafruit BNO085 | 3Vo, BT, STEMMA QT connectors | Leave disconnected |
| Seeed DS3231 Pi RTC | Supply | Shield I2C 3V3 |
| DS3231 Pi RTC | GND | Shield I2C GND |
| DS3231 Pi RTC | SDA | Shield I2C SDA |
| DS3231 Pi RTC | SCL | Shield I2C SCL |

The **Aalto Grove Base Shield for ESP32 v1.1** must route its I2C SDA to GPIO21 and SCL to GPIO22. Its exact schematic has not been verified here: check these connections before relying on the port. The RTC and HuskyLens share the same I2C bus, with separate supply voltages. The RTC instructions above apply to the Seeed High Accuracy Pi RTC DS3231; the user's clock-board identity still needs confirmation. Its RX/TX header is Pi-header passthrough and is unused here.

Keep I2C pull-ups/signals in the ESP32's 3.3 V domain. GPS VCC is not its UART logic voltage: verify TXD is 3.3 V compatible. Do not feed a module from both USB and an external rail without its schematic allowing that. Keep the servo off the ESP32 3V3 rail and retain common ground.

The Adafruit BNO085 is mounted on the chassis. Its STEMMA QT connector is I2C; use the edge pins for this SPI configuration. SPI avoids the BNO08x I2C compatibility issue documented for ESP32. References: [Adafruit BNO085](https://learn.adafruit.com/adafruit-9-dof-orientation-imu-fusion-breakout-bno085/pinouts), [compatibility](https://learn.adafruit.com/adafruit-9-dof-orientation-imu-fusion-breakout-bno085/arduino), [RTC](https://wiki.seeedstudio.com/High_Accuracy_Pi_RTC-DS3231/), [HuskyLens](https://wiki.dfrobot.com/sen0305/), [GT-U7 carrier](https://www.laskakit.cz/en/goouuu-tech-gt-u7-gps-modul-ublox-stm32-s-eeprom--neo-6m-kompatibilni/).

### Reported three-wire servo

The user identifies the installed servo as **DMS-MG90-A**, with a nominal **5 V** separate supply and previously reported 270-degree travel. The physical unit has **three wires: black, red and white**, now explicitly confirmed by the user. The expected base wiring is black ground, red positive supply and white PWM to GPIO27, as shown above. The user's actual current connector assignments and voltage under load still need verification.

The earlier guide applied DFRobot's four-wire SER0046 analog-feedback description too broadly. There is no reported brown wire in this user's unit; no separate feedback wire or feedback capability is assumed. The earlier brown-feedback discussion must not be used to reinterpret the user's three wires. [Manufacturer reference for the red/black/white base roles and the distinct documented feedback version](https://www.dfrobot.com/product-1970.html).

For the catalogued SER0046 feedback version the published supply range is 4.8-6 V, neutral command 1500 us and rated command range 500-2500 us. Those specifications and full travel do not establish the user's actual angle mapping. The current **500-2300 us** trial was explicitly selected by the user after the 500-2000 us test. A 200 us lower bound was not adopted; this is not a verified full-travel mapping. Keep the reported 5 V supply, check mechanical clearance, and measure the actual pulse/yaw relationship before navigation calibration.

An earlier manual test reported 1300/1700 us without visible movement, including a reported direct GPIO27 test. The user subsequently confirmed that the 500-2000 us continuous search/follow test physically works. This does not establish a connector waveform or a defective servo. Check actual red/black/white connections and measure supply voltage at red/black while commands change. Ask what produces the nominal 5 V and whether it has been measured at the servo; software PWM status cannot establish external power integrity.

## Install and start

1. Download the entire project and keep all **nine** files in `firmware/camera_bench` together.
2. Install **HUSKYLENS**, **TinyGPSPlus**, **Adafruit BNO08x**, **Adafruit BusIO**, **Adafruit Unified Sensor**, and **RTClib by Adafruit** in Arduino Library Manager.
3. Open `camera_bench.ino`, choose ESP32 Dev Module and the actual USB port, then Verify and Upload.
4. Open Serial Monitor at **115200 baud**, with **Newline** or **Both NL & CR**.
5. Set HuskyLens communication to I2C. This build selects **Object Recognition**: teach the intended object/person as ID 1 in that algorithm. An AprilTag taught in Tag Recognition is not that training.
6. Confirm the startup reports `servo=27`, GPS RX16/TX17, configured RTC UTC+02:00 and BNO085 SPI status.

Startup follows the working reference's GPS UART -> I2C -> RTC order, then initializes servo PWM, BNO085 SPI and HuskyLens. GPS polling stays active in the main loop, without the reference sketch's one-second delay. If HuskyLens is unavailable, the servo holds and the camera connection is retried once per second; independent sensor diagnostics continue. Missing BNO085 or RTC does not prevent camera/GPS observation. Reboot after fixing a BNO085/RTC startup failure.

## Commands

| Command | Action |
| --- | --- |
| `?` | Show help |
| `d` | Request a complete compact status snapshot |
| `v` | Toggle detailed raw diagnostics on/off |
| `p 1500` | Hold the servo at 1500 us; disable automatic movement |
| `p 500`, `p 2000` | Hold another command within the requested test window |
| `a` | Resume automatic mode |
| `s` | Explicitly restart scanning |
| `c 300` | Calibrate the width model at a measured 300 cm |
| `r` | Clear distance calibration |
| `t` | Set DS3231 from fresh GPS UTC plus the configured +2-hour offset; verify readback |

Manual pulse commands outside **500-2300 us** are refused. Both `p1300` and `p 1300` work, with leading/trailing whitespace and uppercase command letters accepted. The acknowledgement includes the GPIO and PWM-write result; an unknown command is echoed in brackets so input mistakes are visible. This remains a working command window, not a verified full 270-degree range. Startup commands 1500 us and then runs the requested continuous search/follow test. Calibration values set through commands remain in RAM unless copied into the configuration.

## Test in this order

### 1. Sensor status without a camera target

A readable status block appears every **two seconds**, even without a detected target. It now includes `PEOPLE` (valid ID-1 box count) or `unavailable` for a failed/stale camera frame. It shows camera state, the GPIO27 PWM command/frequency, GPS reception/fix, IMU startup/sample quality, clock state, calibration requirements and UART event status. PWM feedback is software/peripheral state, not measured physical movement.

Send `d` for another snapshot or `v` to enable the earlier raw one-second diagnostics and camera-detail lines. The raw counters below are useful when diagnosing reception:

- `GPS chars=...` should increase. Zero characters suggests GPS power/TXD/RX16/baud wiring needs checking.
- `checksum_ok` should increase. Characters without valid NMEA checksums suggest the wrong baud rate, signal quality or incorrect input data.
- `fix=NO_FIX` means reception is not yet a valid location; it does not by itself mean the UART is broken. Give the antenna a clear sky view. A fix is printed with `car_lat`, `car_lon`, satellites, HDOP and age.
- `IMU ready=1 sample=FRESH` and changing `raw_yaw_deg` show orientation samples. Rotate the chassis separately from the camera. Low-accuracy samples remain visible for diagnosis, but are not accepted as a navigation heading.
- `RTC status=RUNNING` prints the stored calendar time. Its seconds should advance. `TIME_NOT_SET` means the DS3231 oscillator-stop flag is set; it needs setting. `MISSING` means initialization/presence failed.

The clock is now **automatically set once per ESP32 boot**, after a fresh GPS position and valid fresh UTC date/time become available. It does not need a visible camera target, a working IMU, a calibrated servo or an attached computer. The GPS, ESP32 and RTC must remain wired and powered together. The default success message is `RTC set from GPS with UTC+02:00 offset and read back.`; failed writes can retry at most every five seconds. `t` remains available for another manual synchronization. Set `AUTO_SET_RTC_FROM_GPS = false` to restore manual-only operation.

GPS date/time and `UTC`/`gps_utc` diagnostics remain UTC. Zero/malformed dates such as `2000-00-00` are **unavailable** and cannot set the clock. As in the user-reported working sketch, the RTC stores **GPS UTC + `RTC_UTC_OFFSET_HOURS`**, default **2** (winter); set **3** for summer or **0** for UTC. This is a manual offset, not automatic daylight-saving conversion. `TimeSpan` handles midnight, month and year rollover, and readback is verified against the shifted value. An existing RTC value has basis `UNSPECIFIED` until a successful sync; set `RTC_STORED_TIME_CONFIRMED = true` only if it already uses the configured offset. Changing the offset requires another sync (`t` after a fresh fix, or reboot with auto-sync enabled). This is a seconds-level bench sync. RTC time is diagnostic and is not required for coordinate projection.

### 2. Tracking and range

Show learned ID 1. Check that the selected box center moves toward x=160. Tracking commands now change by **10 us per valid update**, nominally every 40 ms; search remains 5 us. These are pulse-command increments, not a calibrated mechanical speed. Stop inside +/-15 px; resume beyond +/-22 px. In the default continuous-search test, a missing target immediately resumes scanning. With `continuousSearchTest = false`, loss after first acquisition instead holds the last command until the target returns or search is explicitly restarted.

The status contains box width/height, filtered center, pixel error, servo pulse, smoothed width, estimated range and navigation gate. Spatial box matching reduces switches between detections but cannot prove the identity of two overlapping/crossing people of the same learned class. Person mode uses **width only**, averaged over five observations. Left/right clipping invalidates width.

At a measured 3.0 m, wait for a stable, centered, horizontally unclipped target and at least 300 ms without a servo command change, then send `c 300`. Check the reported range at another measured distance. The default 0.45 m width is an assumed person-box reference, not a measurement of every person's shoulders.

### Multiple people

For [multiple-person setup and tests](multiple-people.md), keep Object Recognition and teach the person class as ID 1. Enable Learn Multiple on HuskyLens. The `PEOPLE` line counts every valid ID-1 box before the existing minimum-size and target-association tracking filters. `PEAK60S` separately shows the highest simultaneous count observed in the last 60 seconds. A lower live count does not extend an old peak; repeated equal peaks refresh their own last-seen time. Expiry falls back to the highest remaining observation rather than clearing the whole history. Failed camera frames leave this RAM history intact until it ages out, while the live count becomes unavailable. Range and servo control still use only the selected box. The default continuous-search mode reacquires another eligible person after the selected track is lost. IDs in this algorithm are learned classes, not guaranteed individual identities.

### 3. Camera yaw and chassis heading

Add the IMU using the [BNO085 first-test guide](bno085-bench.md). The reader is already enabled in the current combined build. Connect the SPI edge pins and P0/P1 straps with power off, restart, send `p 1500` and then `v`, and verify `IMU ready=1 sample=FRESH` plus changing raw yaw. Low sample accuracy is visible during this initial test; it does not yet establish a calibrated heading.

Use manual hold commands to measure camera yaw relative to the chassis at two pulse values within the measured usable part of the 500-2300 us window. Right/clockwise is positive and straight ahead is zero. Enter measured pulse/yaw pairs and set `SERVO_YAW_CALIBRATED` in `person_navigation_config.h`.

The user reports the installed sensor's **+Y forward and +X right**; verify that +Z points up. With the standard level ENU rotation-vector convention, the expected starting `HEADING_SIGN` is now -1 and the mounting offset remains zero. These are provisional, not measured calibration. Verify north/east/south/west on the actual mounted IMU, adjust sign/offset as necessary, and apply the true-north correction. Mounting arrows describe the chassis axes, not a permanent geographic heading. Raw IMU yaw is not automatically a compass bearing. Set `TRUE_NORTH_HEADING_CALIBRATED` only after that measurement. Send `a` to return to automatic centering.

### 4. Target coordinate estimates

`car_lat/car_lon` is the GPS antenna's measured position. `TARGET_CONFIRMED` contains the **estimated target position**, calculated from that position, calibrated heading, calibrated camera yaw and width-based range.

Target reports remain unavailable until the camera width, servo yaw and true-north heading are calibrated, GPS and heading are fresh, the target is centered, the servo command has settled for 300 ms, and the same tracked detection has lasted at least two seconds. One report is emitted per tracked acquisition. The displayed `nav_status` identifies the next missing requirement.

Do not enable calibration flags just to obtain numbers: the defaults are deliberately not a physical angle or true heading. Six coordinate decimals are formatting, not accuracy. The width model, magnetic environment and GPS error limit the estimate. See [navigation-wiring.md](navigation-wiring.md) and [target-reports.md](target-reports.md).

## When the servo does not move

First check that Serial Monitor is actually connected to the camera ESP32. **Not connected** means typed commands cannot reach the board, and the monitor can still show old lines. Reconnect USB, select the current COM port and check that new status timestamps advance.

Send `p 1300`, wait, then `p 1700`. Require the matching `Manual hold: ...` acknowledgement. If the command is still 1479 us, those test setpoints have not been confirmed. In the new panel check GPIO27 and PWM ACTIVE/ERROR plus its frequency. ACTIVE is not a measurement at the shield connector.

With power off, verify that the shield's actual servo SIG port routes to ESP32 GPIO27. Its exact schematic remains unverified. Keep the separately powered servo's ground common with ESP32 GND. If necessary, bypass the shield signal path with a direct GPIO27-to-SIG wire while retaining the correct external supply and ground. Do not change power voltage without the servo specification.

An IMU NOT READY status is a separate startup/report failure, not just missing north calibration. Check SPI SCL18/SDA19/DI23/CS13/INT32/RST33 and P0/P1 to 3V3, then restart. A four-wire STEMMA QT cable alone does not provide this SPI connection.

A Bluepad32 startup banner can come from the selected Bluepad32 board package. It does not by itself prove a different sketch is running. The sensor bench does not need Bluetooth. Both the installed Bluepad32 4.1.0 / Arduino-ESP32 2.0.17 and Espressif 4.0.0 source paths have now been checked.

## Validation

Source syntax passed against the installed **Arduino-ESP32 4.0.0**, real HUSKYLENS/BNO08x/TinyGPSPlus/RTClib headers and the LEDC pin API branch, for combined mode and the retained camera-only mode. The current 92 C++11 numerical/calendar assertions passed, including ten regressions for empty dates, month/day limits and leap days. Both combined and camera-only source paths also passed against the installed Bluepad32 4.1.0 package (Arduino-ESP32 2.0.17, LEDC channel branch).

A full CLI build was attempted and failed in esptool while extracting VCRUNTIME140.dll, before firmware generation. No successful full link, upload, live sensor reading, servo motion or coordinate accuracy is claimed for this revision.
