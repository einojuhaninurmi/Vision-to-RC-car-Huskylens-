# Camera calculation checks

## Optional navigation and telemetry checks

`navigation_math_checks.cpp` checks the production pinhole-width formula, both pixel-angle models, measured 270-degree servo yaw interpolation, bearing normalization, cardinal local-coordinate offsets, longitude wrapping and invalid inputs through 31 compile-time assertions. Together with the camera checks, there are **82** C++ assertions. The installed Espressif GCC evaluates the trigonometric constant expressions used here.

```powershell
xtensa-esp32-elf-g++ -std=c++11 -Wall -Wextra -Werror -pedantic -fsyntax-only tests/camera_geometry_checks.cpp tests/navigation_math_checks.cpp
python -B -m unittest discover -s tests -p "test_*.py" -v
```

The four Python tests run the actual `tools/gps_to_mgrs.py` parser against old two-/three-column GPS data, new target estimates, and malformed/non-finite inputs. They require no serial hardware or MGRS package. Both default and enabled-navigation `.ino` source branches passed separate syntax checks with the installed Arduino-ESP32 4.0.0 and actual library headers. No real sensor/GPS accuracy test or full firmware link is claimed; firmware generation remains blocked by local esptool DLL extraction.

## Camera geometry checks

`camera_geometry_checks.cpp` includes the **production** `camera_geometry.h` helpers and exercises them through C++11 `static_assert` expressions. The compiler evaluates the assertions; a failure stops the check.

Coverage includes odd/even pixel box geometry, invalid boxes, edge clipping, different-ID rejection, position/size association, largest-box acquisition versus nearest-box continuity, both tracking directions, fixed 3 us increments even for large errors, deadband boundaries, 15/22 px centering hysteresis on both sides, pulse clamping, smoothing, inverse-height range, and missing-calibration/zero-height inputs.

Run with a C++11 compiler, for example when the ESP32 compiler is on PATH:

```powershell
xtensa-esp32-elf-g++ -std=c++11 -Wall -Wextra -Werror -pedantic -fsyntax-only tests/camera_geometry_checks.cpp
```

Result on 2026-12-07: **passed** with the installed Espressif GCC 8.4.0 toolchain. These checks do not simulate I2C traffic, serial input, the complete state machine, PWM timing, or physical servo motion. The active `.ino` also passed a separate syntax-only check with the real Arduino-ESP32 2.0.17 and HUSKYLENS headers. Full firmware packaging is still blocked by the local esptool extraction error described in [camera-bench.md](../docs/camera-bench.md#build-attempt).

Hold-after-acquisition update: all **51** assertions passed, including 11 new stop/resume hysteresis cases. The revised `.ino` passed a separate source syntax check against the now-installed Arduino-ESP32 **4.0.0** and real HUSKYLENS/Wire headers; full packaging remains blocked by esptool DLL extraction. The earlier 2.0.17 source result above belongs to the previous version.
