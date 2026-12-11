# Camera calculation checks

## Rolling one-minute detection peak

`rolling_count_peak_checks.cpp` evaluates the production rolling-window algorithms with a literal queue adapter in C++14. Twelve assertions cover unavailable history, immediate observation, exact 60-second expiry, equal-peak refresh, lower counts not extending an old peak, fallback to remaining observations, measured zero versus missing data, long gaps and millis rollover. Two assertions compare 160 deterministic observations (including missing frames) with an independent brute-force full-window scan, with and without timer rollover.

```powershell
xtensa-esp32-elf-g++ -std=c++14 -Wall -Wextra -Werror -pedantic -fsyntax-only tests/rolling_count_peak_checks.cpp
```

Result: all 12 passed with installed Espressif GCC 8.4.0. Both sketch modes also passed real-core source checks on Arduino-ESP32 4.0.0 and Bluepad32 4.1.0 / Arduino-ESP32 2.0.17, including the production std::deque adapter. No physical camera observation or full local firmware link is claimed for this update.

## Target confirmation and operator messages

`stable_target_gate_checks.cpp` evaluates eight real state-machine scenarios at compile time with C++14. It checks the exact two-second threshold, reset on missing or sparse observations, changed IDs, no duplicate report, rearming, waiting for valid navigation, stale observations and timer rollover. The production header falls back to ordinary method evaluation in C++11 builds.

```powershell
xtensa-esp32-elf-g++ -std=c++14 -Wall -Wextra -Werror -pedantic -fsyntax-only tests/stable_target_gate_checks.cpp
python -B -m unittest discover -s tests -p "test_*.py" -v
```

Result: eight gate checks and eight Python parser/formatter tests passed. Default and navigation-enabled camera sketch source syntax checks also passed on Arduino-ESP32 4.0.0. These are not radio delivery or physical timing tests. See [target-reports.md](../docs/target-reports.md).

## Optional navigation and telemetry checks

`navigation_math_checks.cpp` checks the production pinhole-width formula, both pixel-angle models, measured 270-degree servo yaw interpolation, bearing normalization, cardinal local-coordinate offsets, longitude wrapping and invalid inputs through 41 compile-time assertions, including ten UTC calendar validity regressions. Together with the camera checks, there are **92** C++ assertions. The installed Espressif GCC evaluates the trigonometric constant expressions used here.

```powershell
xtensa-esp32-elf-g++ -std=c++11 -Wall -Wextra -Werror -pedantic -fsyntax-only tests/camera_geometry_checks.cpp tests/navigation_math_checks.cpp
python -B -m unittest discover -s tests -p "test_*.py" -v
```

The original Python parser tests run the actual `tools/gps_to_mgrs.py` against old two-/three-column GPS data, older target estimates, and malformed/non-finite inputs. The expanded suite above also checks confirmed-target notifications. They require no serial hardware or MGRS package. Both default and enabled-navigation `.ino` source branches passed separate syntax checks with the installed Arduino-ESP32 4.0.0 and actual library headers. No real sensor/GPS accuracy test or full firmware link is claimed; firmware generation remains blocked by local esptool DLL extraction.

## Camera geometry checks

`camera_geometry_checks.cpp` includes the **production** `camera_geometry.h` helpers and exercises them through C++11 `static_assert` expressions. The compiler evaluates the assertions; a failure stops the check.

Coverage includes odd/even pixel box geometry, invalid boxes, edge clipping, different-ID rejection, position/size association, largest-box acquisition versus nearest-box continuity, both tracking directions, fixed 3 us increments even for large errors, deadband boundaries, 15/22 px centering hysteresis on both sides, pulse clamping, smoothing, inverse-height range, and missing-calibration/zero-height inputs.

Run with a C++11 compiler, for example when the ESP32 compiler is on PATH:

```powershell
xtensa-esp32-elf-g++ -std=c++11 -Wall -Wextra -Werror -pedantic -fsyntax-only tests/camera_geometry_checks.cpp
```

Result on 2026-12-07: **passed** with the installed Espressif GCC 8.4.0 toolchain. These checks do not simulate I2C traffic, serial input, the complete state machine, PWM timing, or physical servo motion. The active `.ino` also passed a separate syntax-only check with the real Arduino-ESP32 2.0.17 and HUSKYLENS headers. Full firmware packaging is still blocked by the local esptool extraction error described in [camera-bench.md](../docs/camera-bench.md#build-attempt).

Hold-after-acquisition update: all **51** assertions passed, including 11 new stop/resume hysteresis cases. The revised `.ino` passed a separate source syntax check against the now-installed Arduino-ESP32 **4.0.0** and real HUSKYLENS/Wire headers; full packaging remains blocked by esptool DLL extraction. The earlier 2.0.17 source result above belongs to the previous version.

## Current target event release

`target_event_gate_checks.cpp` tests the production first/update/multi policy with 14 C++14 assertions, including brief dropouts, exact encounter expiry, no invisible reports, timer rollover and user-measured servo direction. Passed on Espressif GCC 8.4.0. The Python suite now has 16 tests including TGT v1, receiver prefixes/RSSI, empty coordinates, group events, corrupt packets, offline demo progression, simulated-data labels and manual-coordinate validation. Camera, AprilTag-only and drive sources pass real-core checks on Arduino-ESP32 4.0.0 and Bluepad32/Arduino-ESP32 2.0.17. These are source-level checks, not a full firmware link or hardware/radio test.
