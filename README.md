# Vision-to-RC-car-Huskylens-

**Project record, 2026-12-11:** [complete technical handover](docs/project-handover.md), including verified observations, wiring, firmware behavior, provisional estimates, tests and outstanding work.

An ESP32 robot car project combining HuskyLens person tracking, GPS/RTC, orientation sensing, a camera-to-drive UART link, LoRa telemetry and an independent FPV video link.

## Sähköpaja competition winners

**We won the Sähköpaja competition with this robot car!** We built the project as a team, bringing together vehicle control, camera tracking, navigation measurements and FPV viewing.

The analog 5.8 GHz FPV camera is powered from the **drive ESP32 board's 5 V and GND** connections. We successfully received its video using **FPV goggles**. These two wires supply power; the video travels over the camera's own wireless FPV link.

## Project gallery

### The complete robot car

*Robot overview photo to be added.*

<!-- After uploading docs/media/robot-overview.jpg, replace the placeholder above with:
![Overview of our Sähköpaja robot car](docs/media/robot-overview.jpg)
-->

*Our Sähköpaja robot car: HuskyLens target tracking, separate camera and drive controllers, GPS-based position estimates, LoRa communication and an independent FPV video link in one project.*

### Competition certificate

*Certificate photo to be added.*

<!-- After uploading docs/media/competition-certificate.jpg, replace the placeholder above with:
![Certificate from the Sähköpaja competition](docs/media/competition-certificate.jpg)
-->

*The certificate from the Sähköpaja competition, which we won with this robot car.*

### The team

*Team photo to be added.*

<!-- After uploading docs/media/team-photo.jpg, replace the placeholder above with:
![The two teammates behind the robot car project](docs/media/team-photo.jpg)
-->

*The two of us behind the project, from building the robot and connecting its electronics to writing, testing and demonstrating the software.*

## Demo video

**Full project demonstration — video link to be added.**

<!-- Replace the placeholder line above with the following link and insert the actual video URL:
[Watch the full project demonstration](REPLACE_WITH_DEMO_VIDEO_URL)
-->

*Our demonstration of the robot car's functions: vehicle control, HuskyLens detection and tracking, target information and the FPV view.*

See [the media upload guide](docs/media/README.md) to add the three photos and the video link. The technical sections below describe the firmware, wiring and remaining calibration work.

**Current milestone:** test HuskyLens learned Object Recognition ID 1, the 270-degree camera servo, GT-U7 GPS, DS3231 clock and Adafruit BNO085 together on one ESP32. Follow the [combined bench guide](docs/sensor-bench.md). Servo signal is **GPIO27**. The user-reported working GPS/RTC baseline uses **GPS TXD -> GPIO16, GPS RXD -> GPIO17**, 9600 baud, and RTC **UTC+2**. The combined sketch now uses that wiring and startup order; see the [GPS/RTC baseline and integration steps](docs/gps-clock-baseline.md).

The current requested motion test scans whenever learned ID 1 is missing and follows it when visible. Search uses fixed **5 us increments** and tracking uses **10 us increments** within **500-2300 us**. `continuousSearchTest = true` enables this repeated search/follow test; set it false for the earlier hold-after-acquisition policy. While a target is visible, the firmware keeps one spatially consistent box and smooths its center. Centering stops inside +/-15 px and resumes only beyond +/-22 px to reduce jitter. When the target disappears, search continues in the pulse direction of the last tracking correction that changed the command; if there has been no such correction, it keeps the existing search direction. The configured endpoints still pause and reverse the sweep. Send `s` with a newline to explicitly restart search. Serial Monitor reports box geometry and width-based estimated range in combined mode. Send `c 300` with a newline while the target is centered at a measured 300 cm to calibrate its width model. The earlier AprilTag-only mode retains height-based relative range; see [distance estimation](docs/distance-estimation.md).

The user now confirms physical servo motion and tracking with **5 us search / 10 us tracking**, and reports that range was close at one unspecified test distance. That is a useful single-point observation, not completed range calibration. The later outdoor run confirms integrated GPS `FIX` and RTC UTC+02:00. Outdoor camera recognition was not verified because of darkness.

## Complete event telemetry

The full camera/servo/GPS/RTC/BNO085 firmware now sends target events through **camera TX25 -> drive RX18 at 115200 baud**. Upload both complete firmwares using [the quick installation guide](docs/full-camera-uart.md). FIRST is immediate, UPDATE repeats every ten seconds while visible, and MULTI is announced once per encounter. A new [drive relay](firmware/drive_controller/drive_controller.ino) preserves motor pins, forwards the complete packet and retains the one-second valid-command failsafe. The operator must use a **400 ms** command interval to leave a telemetry receive window. Turn advice is informational. Uncalibrated positions are explicitly **EST**, with quality flags; missing inputs leave coordinates empty. See [the packet schema](docs/target-reports.md).

## Multiple people and one selected target

The status panel shows `PEOPLE : N detected boxes | learned ID 1` for the latest camera frame and a separate `PEAK60S` maximum of simultaneous detections observed during the last **60 seconds**. The user reports the live count working; the new peak display still needs a physical test. Teach the **person class as ID 1** in Object Recognition and enable **Learn Multiple** on HuskyLens. All valid returned ID-1 boxes are counted before the tracking filters, including small boxes. The existing target choice stays largest on acquisition, then nearest compatible while locked. See [the setup, selection policy and limits](docs/multiple-people.md); the count is detected boxes in view, not a census or unique person identity.

## Next sensor: BNO085

The existing combined sketch already includes the Adafruit BNO085 SPI reader. Follow the [BNO085 bench guide](docs/bno085-bench.md) for the exact edge-pin connections and first raw-yaw test. Keep GPS on GPIO16/17, servo on GPIO27, and the camera/RTC I2C bus on GPIO21/22. Start with `p 1500` and `v`; raw IMU samples can be tested indoors without a GPS fix. Heading and servo-yaw calibration remain separate steps.

## GPS-only diagnosis

Use the [standalone GPS test](docs/gps-test.md) when the combined bench receives NMEA but reports `NO FIX`, or when an older GPS sketch prints nothing. Open `firmware/gps_raw_test/gps_raw_test.ino`: it forwards all GPS UART bytes to Serial Monitor at **115200 baud**, including messages sent without a position fix. It uses the same **GPS TXD -> GPIO16 / RXD -> GPIO17** wiring as the working reference and does not initialize the other sensors or servo.

## Controller separation

The camera ESP32 has **no LoRa module**. The selected bench route is camera ESP32 -> wired UART -> car drive ESP32 -> LoRa -> operator's PS4/LoRa ESP32. On 2026-12-10, the user reported data transfer working after connecting **camera GPIO25 TX -> drive GPIO18 RX**, with common GND. The standalone chat test uses **115200 baud**, newline-terminated GPS status lines every ten seconds, including `NO_FIX`. GPIO18 replaces the earlier drive RX26 proposal. The combined camera sketch now initializes that UART sender, and the repository includes the drive relay adapted from the supplied motor-control code. The operator's existing PS4 sketch needs the documented receive-window adjustment. See the [recorded route and test details](docs/system-architecture.md). Compact payload formatting is deferred until after BNO085 bring-up.

## Start here

The active sketch now defaults to the combined sensor bench: `ENABLE_PERSON_GEOLOCATION = 1`. It prints a grouped status panel every two seconds, including when no target is visible or HuskyLens is unavailable. Send `v` for the detailed raw counters and `d` for an immediate panel. Invalid GPS calendar values are shown as unavailable. Use `p 1500` for a manual servo hold, `a` to resume automatic motion, `d` for diagnostics, and `t` to manually repeat the GPS-to-RTC synchronization. By default the DS3231 is set automatically once per boot after a fresh GPS position and valid UTC time arrive, storing GPS UTC plus `RTC_UTC_OFFSET_HOURS = 2` as in the working reference. Set 3 for summer time; there is no automatic DST. Invalid calendars and compilation-time placeholders are not used. See [the complete test sequence](docs/sensor-bench.md).

Target reports now use immediate FIRST, ten-second visible UPDATE, and one MULTI alert per encounter. The [report specification](docs/target-reports.md) defines UART/LoRa framing and receiver-side MGRS. The new firmware has source validation; its combined end-to-end behavior still needs hardware verification.

Open [`firmware/camera_bench/camera_bench.ino`](firmware/camera_bench/camera_bench.ino) in Arduino IDE. This is the working sketch for further camera tests.

Follow the [manual installation steps](docs/install-in-arduino.md) to keep all required source files together in Arduino IDE and upload to the attached board.

## Calibrated person geolocation

Width-based person range, BNO085 chassis heading, GT-U7 input and DS3231 diagnostics are enabled by default with **`ENABLE_PERSON_GEOLOCATION = 1`**. Set it to `0` only for the earlier AprilTag-only mode. Follow the [navigation wiring and calibration guide](docs/navigation-wiring.md). Combined mode selects Object Recognition for learned ID 1 and uses width-only range; provisional target coordinates are labelled EST with calibration flags when fresh GPS and IMU are available. Missing navigation inputs leave coordinate fields empty.

Download the entire `firmware/camera_bench` folder: keep all **nine** files together, including `target_event_gate.h` and `target_telemetry.h`. The [computer-side converter](tools/gps_to_mgrs.py) accepts TGT events, receiver prefixes, missing positions and legacy GPS/confirmed-target records.

The original AprilTag sketch was found in an **unsaved Arduino IDE temporary folder**, named `sketch_dec7b.ino`. An exact copy is preserved in [`archive/2026-12-07/`](archive/2026-12-07/README.md).

| Setting | Original file | Working camera sketch |
| --- | --- | --- |
| Tracking direction, `followDirection` | `-1` | `-1` |
| Declared tracking step, `followStepUs` | `3 us`, unused | `10 us`, used for tracking |
| Effective tracking step | `2 us`, through `stepUs` | `10 us` |
| Search step, `stepUs` | `2 us` | `5 us` |
| Minimum pulse, `minPulseUs` | `500 us` | `500 us` |
| Maximum pulse, `maxPulseUs` | `2000 us` | `2300 us` |
| Startup pulse, `centerPulseUs` | `1500 us` | `1500 us` |
| Update interval | `40 ms` | `40 ms` |
| Search after a target has been found | Automatic after loss timeout | Immediate on missing target in the requested continuous-search test |
| Centering stop / resume bands | `15 px` / `15 px` | `15 px` / `22 px` |

After the working 500-2000 us test, the user explicitly selected **500-2300 us** for the next trial. The proposed 200 us lower bound was not adopted; the exact three-wire servo limits remain unverified. The user reports a three-wire DMS-MG90-A and a 5 V switching supply. Actual connector signals, loaded supply voltage, mechanical clearance and pulse-to-angle mapping remain unverified. On 2026-12-10, the user confirmed **1500 us = straight forward (camera yaw 0 degrees)** and **2200 us = 90 degrees left (camera yaw -90 degrees)** relative to the car. These give a provisional linear mapping between those two pulses; the rest of the 500-2300 us trial range remains unmeasured. See the [recorded camera-yaw references](docs/bno085-bench.md#confirmed-camera-yaw-references).

## Project layout

```text
esp32-robot-car/
  README.md                         Project entry point
  AGENTS.md                         Guidance for future coding work
  CHANGELOG.md                      Changes made to this project
  firmware/
    camera_bench/
      camera_bench.ino              Active combined sensor/camera test
      camera_geometry.h             Shared box, control, and range calculations
      target_event_gate.h            First/update/multi event policy
      target_telemetry.h             Compact versioned UART packet
      stable_target_gate.h          Legacy two-second gate (not active in TGT reporting)
      rolling_count_peak.h          Rolling 60-second maximum of simultaneous detections
      navigation_math.h             Width range, bearing and local coordinate projection
      person_navigation.h           Optional BNO085/GPS data and calibration gates
      person_navigation_config.h    Confirmed bench pins and measured-calibration settings
    gps_clock_bench/
      gps_clock_bench.ino            User-reported working GPS/RTC reference, RX16/TX17
    gps_raw_test/
      gps_raw_test.ino              Standalone raw GPS UART diagnostics
  docs/
    media/                         Project photos and media upload instructions
    camera-bench.md                Inspection, behavior, and test procedure
    hardware.md                    Wiring and unresolved hardware details
    system-architecture.md         Separate vision/drive/remote roles and link options
    target-reports.md              Confirmed event schema and MGRS operator message
    install-in-arduino.md           Arduino IDE installation and upload steps
    roadmap.md                     Progress and later integration milestones
    distance-estimation.md          Calibration and range limitations
    navigation-wiring.md            Full wiring diagram and person-navigation setup
    sensor-bench.md                 Combined sensor diagnostics and test sequence
    gps-test.md                     GPS-only installation and raw-message test
    gps-clock-baseline.md            Working GPS/RTC wiring and staged sensor integration
    bno085-bench.md                  SPI wiring and first chassis-yaw test
    multiple-people.md               Latest-frame count and one-target selection
  tests/
    camera_geometry_checks.cpp      Compile-time regression checks
    navigation_math_checks.cpp      Projection and calibrated-yaw regression checks
    test_gps_to_mgrs.py              Computer-side telemetry parser checks
    rolling_count_peak_checks.cpp    Peak expiry, fallback and timer-wrap checks
  tools/
    gps_to_mgrs.py                  Optional serial-to-MGRS converter
    requirements.txt               Python converter dependencies
  archive/
    2026-12-07/
      README.md                    Original source location and checksum
      sketch_dec7b/
        sketch_dec7b.ino            Unmodified source snapshot
```

The camera folder now contains **nine files**. The drive sketch is `firmware/drive_controller/drive_controller.ino`.

## Build and run

1. Select the **ESP32 Dev Module** board in Arduino IDE for the ESP32-WROOM DevKit.
2. Install/select the ESP32 board package and **HUSKYLENS**, **TinyGPSPlus**, **Adafruit BNO08x**, **Adafruit BusIO**, **Adafruit Unified Sensor**, and **RTClib by Adafruit**. The latest source check used Arduino-ESP32 `4.0.0` and HUSKYLENS `1.0.1`.
3. Open `firmware/camera_bench/camera_bench.ino` and use **Verify**.
4. Review the [wiring](docs/hardware.md) and [bench procedure](docs/camera-bench.md#bench-test-procedure) before uploading.
5. After upload, open Serial Monitor at **115200 baud** with a newline line ending. Set HuskyLens to I2C and teach the intended Object Recognition target as ID 1. Send `?` for commands and follow [sensor-bench.md](docs/sensor-bench.md).

For a command-line build, run from the project root:

```powershell
arduino-cli compile --fqbn esp32:esp32:esp32 --build-path "$env:TEMP\esp32-robot-car-build" firmware/camera_bench
```

The sketch retains separate LEDC branches for Arduino-ESP32 2.x and 3.x. See [Espressif's LEDC migration notes](https://docs.espressif.com/projects/arduino-esp32/en/latest/migration_guides/2.x_to_3.0.html#ledc) for the API differences. A build result and a physical bench result are recorded separately in the [camera notes](docs/camera-bench.md#validation).

## Next milestone

Record the servo model, verify both tracking directions, and calibrate/check range at measured distances. The default algorithm now recognizes learned Object Recognition ID 1. The earlier AprilTag mode remains selectable with the mode flag set to zero. Keep the bench behavior as the baseline before adding radio control or drive motors. The [roadmap](docs/roadmap.md#deferred-camera-ideas) records marker-free tracking and separate ranging ideas for later review.

## Storage

The project is also stored in the [GitHub repository](https://github.com/einojuhaninurmi/Vision-to-RC-car-Huskylens-). Clone the repository or download and extract its ZIP into a permanent writable folder for ongoing work. All internal project links are relative.
