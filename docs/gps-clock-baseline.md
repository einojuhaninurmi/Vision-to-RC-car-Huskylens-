# Working GPS/RTC baseline and combined integration

## User-reported working reference

The user reports GPS reception and clock setting working with the supplied sketch: `HardwareSerial(2)`, `GPSSerial.begin(9600, SERIAL_8N1, 16, 17)`, then `Wire.begin()`, then `RTC_DS3231::begin()`. It stores GPS UTC plus two hours in the RTC and prints `DD.MM.YYYY HH:MM:SS,lat,lon`.

A standalone English version is preserved as [gps_clock_bench.ino](../firmware/gps_clock_bench/gps_clock_bench.ino). It explicitly selects the same ESP32 default I2C pins, 21/22, and guards invalid DateTime values. Its one-second wait and RTC-required startup are retained as reference behavior. The user-reported result applies to the supplied reference; the translated copy and new combined build still need an upload/bench check.

The cause of earlier missing fixes on the GPIO26 setup was not established. UART pin selection does not inherently improve satellite reception. This change adopts the working physical arrangement instead of inferring an RF cause.

## Keep the working connections

| Device | Device pin | ESP32 |
| --- | --- | --- |
| GT-U7 GPS | TXD | GPIO16 (UART2 RX) |
| GT-U7 GPS | RXD | GPIO17 (UART2 TX) |
| GT-U7 carrier | VCC | Regulated 5 V |
| GT-U7 | GND | Common ground |
| DS3231 RTC | SDA | GPIO21, directly or through the verified shield I2C route |
| DS3231 RTC | SCL | GPIO22, directly or through the verified shield I2C route |
| DS3231 RTC | Supply / GND | Existing working RTC supply; use 3.3 V for the Seeed Pi RTC board |

VCC supply and UART logic levels are separate: the ESP32 signals use 3.3 V logic. GPS pin 17 is not servo pin 27.

## Add the rest around the reference

1. Download the [complete project ZIP](https://github.com/einojuhaninurmi/Vision-to-RC-car-Huskylens-/archive/refs/heads/main.zip), extract it to your project folder, and open **`firmware/camera_bench/camera_bench.ino`**. Keep all seven files in that folder together, including `rolling_count_peak.h`.
2. Check GPS and RTC first in the new combined panel. Startup begins GPS UART, I2C and RTC in the reference order, then servo PWM, BNO085 and HuskyLens. Missing BNO085/HuskyLens does not suppress GPS diagnostics or clock synchronization.
3. Add HuskyLens SDA21/SCL22 with its working 5 V supply and shared ground. It shares I2C with the RTC. Teach Object Recognition ID 1.
4. Add the servo white signal to GPIO27, red to its separate regulated 5 V supply and black to that supply's negative/common ESP32 GND. Use the newly selected 500-2300 us trial window, 5 us search and 10 us tracking.
5. Add the Adafruit BNO085 using **edge-pin SPI**: SCL18, SDA19, DI23, CS13, INT32, RST33, VIN3V3, GND common, and P0/P1 both high at 3V3. The four-wire STEMMA QT connector is not this SPI connection. Make wiring changes with power off, then restart.
6. In Serial Monitor at 115200 baud/Newline, use `d` for status or `v` for raw diagnostics. Look for GPS `FIX`, clock `UTC+02:00`, IMU `FRESH` and camera ID 1. Use `p 1500` for manual servo hold and `a` to resume.
7. Calibrate range, servo yaw and true north before expecting a target-position report. Existing gates and the two-second continuous-detection rule remain active.

## Clock and timing

In the combined configuration, `RTC_UTC_OFFSET_HOURS = 2` stores the same winter local time as the working reference. Set **3** for summer manually, or **0** to store UTC. There is no automatic DST conversion. GPS `UTC` diagnostics always show the original UTC.

A successful automatic synchronization occurs once per boot after a fresh position and valid fresh calendar, independently of IMU or camera readiness. The RTC write is read back against the shifted local time. `t` repeats synchronization after a fix. Existing stored-time basis stays unconfirmed until a successful sync unless `RTC_STORED_TIME_CONFIRMED` is explicitly configured.

The combined loop polls GPS continuously and schedules diagnostics with `millis()`; it does not copy the reference's `delay(1000)`. This lets camera/servo updates retain their nominal 40 ms interval. Clock time does not replace the required GPS position or calibrated IMU heading.

## Future radio/local link

GPS now owns GPIO16/17 on the vision ESP32. The proposed local vision-to-drive UART moves to vision **RX26/TX25**, retaining the three-ESP32/two-radio topology proposal. These future pins and the topology still require confirmation before implementation. The current bench sends target reports over USB only; no radio or drive outputs are added by this update.

## Validation

Combined and camera-only source syntax passed with actual Arduino-ESP32 4.0.0 (LEDC pin API) and Bluepad32 4.1.0 / Arduino-ESP32 2.0.17 (LEDC channel API). Both standalone sketches also passed source checks on both cores. Existing checks passed: 92 C++11 mathematical/calendar assertions, eight C++14 target-gate scenarios, and eight Python parser/formatter tests including the reference clock/GPS CSV.

A full build of the standalone baseline was attempted with Arduino-ESP32 4.0.0 and stopped before firmware generation at the existing esptool `VCRUNTIME140.dll` extraction/permission error. No full firmware link or new combined hardware success is claimed.
