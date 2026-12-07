# Changelog

## 2026-12-07 - GitHub project import

- Imported the latest camera bench sketch, shared geometry header, regression checks, English documentation, project guidance, and configuration from the local project.
- Preserved the existing repository title in README and retained both archived sketches byte for byte.
- Re-ran the C++11 geometry/control/range checks successfully with ESP32 GCC 8.4.0. A full Arduino-ESP32 2.0.17 build was attempted again and stopped in esptool's DLL extraction step before sketch compilation; the 3.x LEDC branch and hardware behavior remain unverified.

## 2026-12-07 - Single-box tracking and range estimation

- Kept AprilTag learned ID 1 as the active target; recorded marker-free person tracking and separate ranging as deferred roadmap ideas at the user's request.
- Added valid-box filtering, largest-box acquisition, and nearest-compatible-box association while locked. The five-second loss hold now retains one spatially consistent box before releasing the lock.
- Added horizontal-center smoothing and box-height smoothing. Tracking keeps the fixed `followStepUs = 3` command increment; search keeps `stepUs = 2` and the pulse window remains `1300-1700 us`.
- Added pixel box geometry, area, centering-error, and tracking-state diagnostics.
- Added relative range plus measured-distance calibration through `c <cm>`, reset through `r`, and help through `?`. Calibration remains in RAM; fresh centered full-frame measurements are required. Clipped or missing targets do not report a fresh range.
- Preserved the previous working sketch under `archive/2026-12-07/camera_bench_before_box_tracking/`.
- Passed C++11 compile-time checks of the production calculations and a separate real-source ESP32 2.0.17 syntax check. The full Arduino CLI build remains blocked by esptool's DLL extraction permission error.
- Detected USB serial port `COM10` during upload preparation. A subsequent Arduino IDE Computer Use action was denied approval, so no updated firmware was uploaded. Manual installation instructions are provided in `docs/install-in-arduino.md`.

## 2026-12-07 - Camera bench project setup

- Located the current AprilTag sketch as `sketch_dec7b.ino` in Arduino IDE's unsaved temporary workspace.
- Preserved an exact source snapshot and its SHA-256 checksum under `archive/2026-12-07/`.
- Created the active `firmware/camera_bench/camera_bench.ino` with English comments, English serial messages, and consistent formatting.
- Kept the existing `followDirection = -1` setting.
- Changed the tracking expression to use the existing `followStepUs = 3` constant. The source declared this value but still used the `2 us` search step for tracking.
- Restored the previously used narrower pulse range, `1300-1700 us`, from the source's `500-2000 us`. The actual servo limits remain unknown.
- Retained the `1500 us` startup pulse, `50 Hz` PWM, `14-bit` resolution, `2 us` search step, `40 ms` update interval, `1000 ms` endpoint pause, and `5000 ms` loss timeout.
- Documented wiring, original values, bench checks, unresolved questions, and future milestones.
- Attempted a build with Arduino-ESP32 `2.0.17`; esptool failed to extract `VCRUNTIME140.dll` due to a permission error before sketch compilation. Compilation and physical behavior remain unverified.
- Assembled the project in the permitted temporary workspace after Windows denied the normal project destinations. No firmware was uploaded during setup.
