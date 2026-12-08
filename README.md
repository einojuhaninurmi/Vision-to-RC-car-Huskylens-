# Vision-to-RC-car-Huskylens-

An ESP32 robot car project with planned DualShock 4 control over LoRa and a separate FPV video link.

**Current milestone:** center a learned AprilTag (ID 1) using a HuskyLens K210 and a positional camera servo on the bench.

The current version keeps one spatially consistent target, smooths its pixel center, and uses fixed **3 us tracking increments**. After the first acquisition it holds position through detection gaps, without automatically scanning again. Centering stops inside +/-15 px and resumes only beyond +/-22 px to reduce jitter. Send `s` with a newline to explicitly restart search. Serial Monitor reports box geometry and a relative range estimate. Send `c 100` with a newline while the target is centered at a measured 100 cm to enable an approximate centimeter estimate. See [distance estimation](docs/distance-estimation.md).

## Controller separation

The current camera/navigation firmware contains **no drive-motor, PS4 or LoRa control** and can stay on its own ESP32. A proposed split keeps a separate drive ESP32 on the car and the original PS4/LoRa remote ESP32 with the operator: **three ESP32 boards total**. The existing two radios can link remote and drive, while the two car boards exchange data over a short UART cable. See the [architecture diagram and alternatives](docs/system-architecture.md); the topology is not yet selected or implemented.

## Start here

Confirmed target reports now require **two seconds of continuous tracking** and a current valid calibrated position. The [report specification](docs/target-reports.md) describes the one-report policy and receiver-side MGRS display. This is currently a USB serial preview; LoRa/inter-board transport is not yet implemented.

Open [`firmware/camera_bench/camera_bench.ino`](firmware/camera_bench/camera_bench.ino) in Arduino IDE. This is the working sketch for further camera tests.

Follow the [manual installation steps](docs/install-in-arduino.md) to keep all required source files together in Arduino IDE and upload to the attached board.

## Optional person geolocation experiment

The requested width-based person range, BNO085 chassis heading, GT-U7 GPS input and calibrated 270-degree camera yaw are implemented behind **`ENABLE_PERSON_GEOLOCATION = 0`** in the sketch. Leave it at zero for the current AprilTag camera test. Before selecting `1`, follow the complete [navigation wiring and calibration guide](docs/navigation-wiring.md). That mode selects Object Recognition for learned ID 1 and uses width-only range; target coordinates remain suppressed until valid fixes and all required calibrations are available.

Download the entire `firmware/camera_bench` folder for the experiment: it contains the `.ino`, `camera_geometry.h`, `stable_target_gate.h`, `navigation_math.h`, `person_navigation.h`, and `person_navigation_config.h`. The [computer-side converter](tools/gps_to_mgrs.py) accepts both the older car-GPS CSV formats and the new confirmed-target records.

The original AprilTag sketch was found in an **unsaved Arduino IDE temporary folder**, named `sketch_dec7b.ino`. An exact copy is preserved in [`archive/2026-12-07/`](archive/2026-12-07/README.md).

| Setting | Original file | Working camera sketch |
| --- | --- | --- |
| Tracking direction, `followDirection` | `-1` | `-1` |
| Declared tracking step, `followStepUs` | `3 us`, unused | `3 us`, used for tracking |
| Effective tracking step | `2 us`, through `stepUs` | `3 us` |
| Search step, `stepUs` | `2 us` | `2 us` |
| Minimum pulse, `minPulseUs` | `500 us` | `1300 us` |
| Maximum pulse, `maxPulseUs` | `2000 us` | `1700 us` |
| Startup pulse, `centerPulseUs` | `1500 us` | `1500 us` |
| Update interval | `40 ms` | `40 ms` |
| Search after a target has been found | Automatic after loss timeout | Explicit `s` command or board reset only |
| Centering stop / resume bands | `15 px` / `15 px` | `15 px` / `22 px` |

The working range restores the narrower values from the project history. **The servo model, rated supply voltage, pulse limits, and physical travel remain unverified.** These values do not establish a safe full range or a pulse-to-angle calibration. `1500 us` is the configured startup position; its physical angle is unknown.

## Project layout

```text
esp32-robot-car/
  README.md                         Project entry point
  AGENTS.md                         Guidance for future coding work
  CHANGELOG.md                      Changes made to this project
  firmware/
    camera_bench/
      camera_bench.ino              Active AprilTag camera test
      camera_geometry.h             Shared box, control, and range calculations
      stable_target_gate.h          Non-blocking two-second target confirmation
      navigation_math.h             Width range, bearing and local coordinate projection
      person_navigation.h           Optional BNO085/GPS data and calibration gates
      person_navigation_config.h    Proposed pins and measured-calibration settings
  docs/
    camera-bench.md                Inspection, behavior, and test procedure
    hardware.md                    Wiring and unresolved hardware details
    system-architecture.md         Separate vision/drive/remote roles and link options
    target-reports.md              Confirmed event schema and MGRS operator message
    install-in-arduino.md           Arduino IDE installation and upload steps
    roadmap.md                     Progress and later integration milestones
    distance-estimation.md          Calibration and range limitations
    navigation-wiring.md            Full wiring diagram and person-navigation setup
  tests/
    camera_geometry_checks.cpp      Compile-time regression checks
    navigation_math_checks.cpp      Projection and calibrated-yaw regression checks
    test_gps_to_mgrs.py              Computer-side telemetry parser checks
  tools/
    gps_to_mgrs.py                  Optional serial-to-MGRS converter
    requirements.txt               Python converter dependencies
  archive/
    2026-12-07/
      README.md                    Original source location and checksum
      sketch_dec7b/
        sketch_dec7b.ino            Unmodified source snapshot
```

## Build and run

1. Select the **ESP32 Dev Module** board in Arduino IDE for the ESP32-WROOM DevKit.
2. Install/select the ESP32 board package and the DFRobot **HUSKYLENS** library. The local installation inspected during setup has Arduino-ESP32 `2.0.17` and HUSKYLENS `1.0.1`.
3. Open `firmware/camera_bench/camera_bench.ino` and use **Verify**.
4. Review the [wiring](docs/hardware.md) and [bench procedure](docs/camera-bench.md#bench-test-procedure) before uploading.
5. After upload, open Serial Monitor at **115200 baud** with a newline line ending. Set HuskyLens to I2C and use the learned AprilTag with ID 1. Send `?` for calibration commands.

For a command-line build, run from the project root:

```powershell
arduino-cli compile --fqbn esp32:esp32:esp32 --build-path "$env:TEMP\esp32-robot-car-build" firmware/camera_bench
```

The sketch retains separate LEDC branches for Arduino-ESP32 2.x and 3.x. See [Espressif's LEDC migration notes](https://docs.espressif.com/projects/arduino-esp32/en/latest/migration_guides/2.x_to_3.0.html#ledc) for the API differences. A build result and a physical bench result are recorded separately in the [camera notes](docs/camera-bench.md#validation).

## Next milestone

Record the servo model, verify both tracking directions, and calibrate/check range at measured distances. The algorithm still recognizes AprilTags, so an estimate for a person carrying the tag is an estimate to that tag. Keep the bench behavior as the baseline before adding radio control or drive motors. The [roadmap](docs/roadmap.md#deferred-camera-ideas) records marker-free tracking and separate ranging ideas for later review.

## Storage

The project is also stored in the [GitHub repository](https://github.com/einojuhaninurmi/Vision-to-RC-car-Huskylens-). Clone the repository or download and extract its ZIP into a permanent writable folder for ongoing work. All internal project links are relative.
