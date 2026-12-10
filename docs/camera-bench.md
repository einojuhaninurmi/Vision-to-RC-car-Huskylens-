# AprilTag-only camera bench (mode 0)

The active build now defaults to the [combined sensor bench](sensor-bench.md), `ENABLE_PERSON_GEOLOCATION = 1`. Set the flag to 0 for the earlier AprilTag mode described here. Both modes use GPIO27 and manual hold commands. The latest requested test enables `continuousSearchTest = true`, 500-2300 us, 5 us search steps and 10 us tracking steps. Set that flag false for the earlier hold-after-acquisition policy. The table below records the originally inspected source, not the current combined configuration.

The default combined mode now sends [TGT events](target-reports.md) over UART to the drive relay. FIRST / ten-second UPDATE / one MULTI alert replace the older two-second report gate. AprilTag-only mode remains a local camera test.

| Setting | Original inspected source value | Meaning |
| --- | --- | --- |
| `servoPin` | `4` | PWM signal pin |
| `pwmChannel` | `0` | LEDC channel for the 2.x branch |
| `pwmBits` | `14` | LEDC duty resolution |
| PWM frequency | `50 Hz` | Period of `20000 us` |
| `minPulseUs` | `500` | Source command lower limit |
| `maxPulseUs` | `2000` | Source command upper limit |
| `centerPulseUs` | `1500` | Startup pulse |
| `stepUs` | `2` | Search step and actual source tracking step |
| `followDirection` | `-1` | The proposed direction reversal is already present |
| `followStepUs` | `3` | Declared, but unused in the source |
| `tagId` | `1` | Requested learned tag ID |
| `imageCenterX` | `160` | Horizontal image center |
| `deadbandPx` | `15` | No correction at x = 145 through 175, inclusive |
| `stepIntervalMs` | `40` | Minimum interval between update attempts |
| `endPauseMs` | `1000` | Search endpoint pause |
| `lostWaitMs` | `5000` | Hold period following the last tag sighting |
| `Wire.begin(...)` | `21, 22` | SDA and SCL pins |
| Algorithm | `ALGORITHM_TAG_RECOGNITION` | AprilTag recognition |
| Request | `requestBlocks(tagId)` | Retrieve blocks for ID 1 |

The source tracking expression was:

```cpp
setServoPulse(pulseUs + followDirection * direction * stepUs);
```

Although `followStepUs = 3` had been added, that expression still used `stepUs = 2`. The working sketch now uses `followStepUs` in this expression. Its search branch still uses `stepUs`.

The source pulse interval, `500-2000 us`, is wider than the earlier `1300-1700 us` interval described in the project history, and it is asymmetric around the `1500 us` startup command. Neither interval establishes the servo's rated endpoints or a physical 270-degree mapping. The earlier working copy returned to 1300-1700 us. The user first requested 500-2000 us for continuous search/follow testing, then selected 500-2300 us for the next trial. Physical clearance and angle mapping are still to be verified.

An older saved sketch, `Huskykamera_servo_toimivaseuranta.ino`, was also inspected under the OneDrive `sähköpaja` folder. It uses `ESP32Servo`, object recognition, continuous-rotation-style speed commands, and estimated motion steps. It is a different implementation and was not selected as the active baseline.

## Current behavior

1. Start 50 Hz PWM on GPIO27 at 1500 us. Keep every command within the user-selected 500-2300 us trial window.
2. Connect to HuskyLens on SDA21/SCL22. Combined mode uses learned Object Recognition ID 1; mode 0 uses AprilTag ID 1.
3. Attempt updates at nominal 40 ms intervals. Search changes the pulse by 5 us and tracking by 10 us, except for a smaller clamped endpoint step.
4. With the default `continuousSearchTest = true`, scan whenever no eligible ID-1 box is visible. Sweep between the configured limits with the existing one-second pause at each endpoint.
5. On acquisition choose the largest valid ID-1 box, then prefer the nearest compatible box while it remains visible. Keep the existing size/position gate and 0.35 center smoothing.
6. Replace search motion with centering corrections while the target is visible. Stop correcting inside +/-15 px; resume beyond +/-22 px. Only one selected box commands the servo per update.
7. If the target disappears in continuous-test mode, release the old box association, reset the track report gate and resume search immediately in the pulse direction of the last nonzero automatic tracking correction. With no tracking movement yet, retain the previous sweep direction. Centered/manual/clamped-zero updates do not overwrite it. Endpoints still pause and reverse normally. A later acquisition starts a new track/confirmation period.
8. With `continuousSearchTest = false`, retain the earlier behavior: scan only before first acquisition or after `s`; missing targets then hold indefinitely, and the five-second timeout releases spatial association only.
9. `p <us>` overrides either mode with manual hold. `a` resumes the selected automatic policy. `s` exits manual hold and restarts search explicitly.
10. Camera communication failure holds the previous pulse in both policies. Sensor status continues, with a connection retry once per second.
11. The two-second compact panel shows the selected policy, limits, step sizes, target state, valid ID-1 box count and software PWM feedback. Combined mode labels the count `PEOPLE`; AprilTag-only mode labels it `TAGS`. Failed/stale camera frames show `unavailable`, while a valid frame with no matching boxes shows zero. `v` enables the detailed box/range logs. Software PWM feedback does not measure physical servo movement.

### Current motion settings

| Parameter | Value |
| --- | --- |
| `continuousSearchTest` | `true` |
| `minPulseUs` / `maxPulseUs` | `500` / `2300` |
| `centerPulseUs` | `1500` |
| `stepUs` / `followStepUs` | `5` / `10` |
| `stepIntervalMs` | `40` |
| `endPauseMs` | `1000` |
| Stop / resume bands | +/-15 / +/-22 px |
| `followDirection` | `-1` |

The 5 us search and 10 us tracking values are pulse-command increments, not physical angular speeds. At 50 Hz and 14-bit PWM, the output pulse is quantized by about 1.22 us. The requested interval is not a measured 270-degree mapping.

`followDirection = -1` decreases the pulse for a target to the right of image center. Verify that actual camera motion reduces the pixel error. Spatial box matching cannot prove the identity of overlapping/crossing objects with the same learned ID.

## Bench-test procedure

1. Identify the servo model and check its supply rating and pulse specifications. Check the linkage clearance and the selected `500-2300 us` trial window against those limits before applying motion.
2. Keep the drive system outside this test. Connect the HuskyLens I2C lines and the separately powered servo with a common ground, as recorded in [hardware.md](hardware.md).
3. Compile the active sketch, upload when the hardware is ready, and open Serial Monitor at `115200`.
4. Confirm HuskyLens is in I2C mode and that the AprilTag has been learned as ID 1. Observe the startup position and initial search.
5. Put the tag near the center. Check that the servo holds position inside the deadband.
6. Move the tag slightly to the left, then slightly to the right. Check that camera movement brings the tag back toward the center. If it moves away, stop the test and reverse `followDirection` before retrying.
7. In the default continuous-search mode, move the target out of view after a tracking correction. Verify that search continues in the same servo-command direction, then repeat in the opposite direction. A centered acquisition with no correction should retain the earlier sweep direction. At each pulse endpoint, verify the existing pause/reversal. If testing `continuousSearchTest = false`, instead verify indefinite hold after loss and use `s` to restart scanning. Move near the 15-22 px boundary to check centering hysteresis.
8. Present another learned ID and confirm it is ignored. If using duplicate ID-1 tags, check continuity with an extra larger box; identical crossing targets remain ambiguous.
9. Keep the target fully in frame, center it, measure its distance, and follow the [range calibration procedure](distance-estimation.md). Check a second measured distance and edge clipping.
10. Record the observed results below. Change one tuning parameter at a time.

## Validation

| Check | Result |
| --- | --- |
| Original source inspected | Complete |
| Exact archived copy | SHA-256 verified; see [archive metadata](../archive/2026-12-07/README.md) |
| Box/control/range regression checks | C++11 compile-time assertions passed with the installed ESP32 GCC toolchain |
| Active sketch, Arduino-ESP32 2.0.17 source syntax | Passed with the actual core, Wire, and installed HUSKYLENS headers |
| Hold-after-acquisition update, mathematical checks | All 51 C++11 assertions passed, including 11 hysteresis cases |
| Hold-after-acquisition update, Arduino-ESP32 4.0.0 source syntax | Passed with actual core/library headers and the LEDC pin API branch |
| Active sketch, Arduino-ESP32 2.0.17 | Build attempted; blocked in esptool prebuild before sketch compilation |
| Arduino-ESP32 3.x branch | Retained; not compiled in this setup |
| Firmware upload during setup | Not performed |
| USB serial port during upload preparation | COM10, VID 10C4 / PID EA60; detected by Arduino CLI |
| IDE upload attempt | Computer Use approval denied before the updated project could be opened; no firmware uploaded |
| Servo model and pulse limits | Unknown |
| Direction on the present mount | Requires bench verification |
| New working sketch on hardware | Requires bench verification |
| Two-board LoRa link | Not confirmed |

### Build attempt

Arduino CLI `1.6.0` selected `esp32:esp32:esp32` with the installed Arduino-ESP32 `2.0.17` package. Its prebuild step invoked the installed esptool `4.5.1` executable to generate the bootloader image, then failed with:

```text
Failed to extract VCRUNTIME140.dll: failed to open target file!
fopen: Permission denied
Error during build: exit status 0xffffffff
```

This is a tool-extraction failure before sketch compilation in the full CLI build, so no successful full firmware build is claimed. A verbose retry confirmed the failing prebuild command. No installed tools or security settings were modified. Run **Verify** in Arduino IDE after copying the project into a permanent writable folder, and record the result here.

For the box-tracking update, the real `.ino` was separately checked with `-fsyntax-only` using the ESP32 2.0.17 compiler and Arduino CLI's expanded build flags, plus the real core/Wire/HUSKYLENS includes. That source check passed; the installed HUSKYLENS library emitted existing return/unused-variable warnings. It does not link, generate a flashable image, or establish hardware behavior. The full CLI build still fails in esptool, including with a dedicated temporary extraction directory. See [regression checks](../tests/README.md) for what the mathematical tests cover.

### Bench observations

For the hold-after-acquisition update, the currently installed board package is Arduino-ESP32 4.0.0. Its source syntax check passed after limiting the old HUSKYLENS header's missing-return diagnostic to a warning around that include. The affected unused library method is not called by this sketch. A full CLI build was attempted and still stopped at esptool DLL extraction. This source check does not establish a successful full firmware build or hardware result. The revised 2.x branch was not recompiled after the local package changed.

| Date | Servo model / supply | Parameters changed | Observed result |
| --- | --- | --- | --- |
| 2026-12-07 | Unknown | Previous imported firmware | User reports upload succeeded and centering works, followed by repeated search/acquisition cycles |
| Pending | Unknown | Hold after first acquisition, 15/22 px hysteresis, manual search restart | Updated behavior awaits a physical test |

### Confirmed motion observation, 2026-12-08

The user reports that the 500-2000 us search/follow test with 5 us steps now physically moves the servo and tracks the target. The user then requested 10 us tracking while retaining 5 us search. That new setting passed source syntax on both installed ESP32 core packages; it is not yet a physical 10 us result. The posted log still shows GPS without a fix, IMU unavailable and RTC waiting for GPS UTC.

## Working GPS/RTC reference, 2026-12-09

The user now reports GPS and clock working with UART2 RX16/TX17, I2C SDA21/SCL22 and RTC UTC+2 in the supplied standalone sketch. The combined source adopts that GPS wiring, GPS -> I2C -> RTC startup order and configurable local clock offset. Camera tracking parameters remain unchanged. See [the baseline and staged integration](gps-clock-baseline.md); the newly integrated revision still needs a physical test.

## Last-tracking-direction search, 2026-12-09

The user now confirms that the updated combined sketch physically moves and tracks with 5 us search / 10 us tracking. Range was reported close at one unspecified distance; no measured multi-distance calibration is inferred. The posted 40-second panel still reports GPS NO FIX, and the user has not yet tested the integrated GPS/clock in this run.

Search now takes its direction from the last automatic tracking correction that changed the pulse command. This follows the commanded servo movement, including `followDirection`, rather than treating image-left/right as a physical angle. Manual motion, a centered frame and a blocked/clamped-zero correction do not seed a new direction. If no tracking movement exists, the previous search direction is retained. The existing pulse bounds and endpoint reversal remain active.

Validation: combined and camera-only source syntax passed with actual Arduino-ESP32 4.0.0 (LEDC pin API) and Bluepad32 4.1.0 / Arduino-ESP32 2.0.17 (LEDC channel API); all 51 existing geometry/control/range assertions passed. Full firmware linking remains subject to the known esptool DLL extraction issue. The new search-direction behavior still needs a physical bench observation.

## Expanded upper endpoint and IMU bring-up, 2026-12-09

The user selected 500-2300 us after discussing a proposed 200-2300 us range. Only `maxPulseUs` changes from 2000 to 2300; the existing 500 us minimum, startup pulse, steps, timing, endpoint pause/reversal and last-tracking-direction memory remain. This is a new physical trial, not confirmation of rated travel or a pulse-to-angle calibration. Check the upper end progressively with manual holds before normal use.

The outdoor panel now confirms GPS FIX and RTC UTC+02:00 with three reported GPS satellites, while BNO085 remains NOT READY. The exact coordinates are not recorded here. Darkness prevented verification of outdoor camera recognition. The existing target-position gate still requires at least four satellites, fresh IMU data and measured calibrations.

The next sensor step is the existing BNO085 SPI reader; see [bno085-bench.md](bno085-bench.md). This update does not add another IMU driver or change heading calibration flags. Both sketch modes passed source checks with actual Arduino-ESP32 4.0.0 and Bluepad32 4.1.0 / Arduino-ESP32 2.0.17 headers. Full linking remains subject to the known local esptool DLL extraction issue; the new endpoint and IMU hardware still need bench verification.

## Multiple detections, 2026-12-09

The selector now counts all positive, in-image ID-1 boxes before applying the unchanged tracking minimum-size and association gates. Initial selection is still the largest eligible box; a locked track still prefers the nearest compatible box. In the default search mode, loss releases the old association and the next valid frame can acquire another eligible box. Only the selected box affects servo commands and range; the target-report format and confirmation gate are unchanged.

The `PEOPLE`/`TAGS` count is available only after a successful frame and remains fresh for 250 ms, matching the camera's existing display freshness policy. Camera initialization/request failures invalidate it. See [multiple-people.md](multiple-people.md) for camera settings and a physical test.

Validation: four real-core source checks passed (combined/camera-only, Arduino-ESP32 4.0.0 and Bluepad32 4.1.0 / Arduino-ESP32 2.0.17). A one-off C++14 mock-camera review evaluated the current production selector/freshness function bodies in nine compile-time scenarios: three detections/largest acquisition, lock retention despite a larger box, closest matching box, wrong IDs/invalid results/arrows, loss/reacquisition while counting other boxes, empty-frame reset, small-but-untrackable detections, stale/failed-frame availability and timer rollover. Actual multi-person detection has not yet been verified on this camera. Full firmware linking remains subject to the known local esptool DLL extraction issue.

## One-minute detection peak, 2026-12-09

The user confirms the live person count works and requests a separate one-minute maximum. `PEAK60S` now shows the largest simultaneous count observed in a rolling 60,000 ms window, independently of the current `PEOPLE`/`TAGS` line. Only successful camera responses update history, including valid zero counts. Camera failure does not clear it; entries expire at 60 seconds from their own last observation. A repeated equal maximum refreshes that observation, and an expired maximum falls back to lower values still inside the window. No stale maximum, fixed-period reset, summing across frames, blocking delay or flash persistence is introduced.

This adds `rolling_count_peak.h`; all seven camera-folder files must be kept together. Servo control, target choice, range, the two-second report gate and wire format are unchanged. Both sketch modes passed source checks on actual Arduino-ESP32 4.0.0 (LEDC pin API) and Bluepad32 4.1.0 / Arduino-ESP32 2.0.17 (LEDC channel API). Twelve compile-time rolling-peak tests passed, including independent reference scans and timer rollover. Full local linking remains blocked by the known esptool DLL extraction issue; the new peak display still needs a bench observation.

## Combined UART events, 2026-12-10

The full camera source preserves the working search/tracking/count/clock behavior and adds camera TX25 -> drive RX18 events. User now reports fresh BNO085 SPI samples after soldering, but accuracy remains 0/3; a 50-degree change was reported without completed north calibration. Provisional coordinates are EST with explicit quality flags; do not infer calibration completion. The new drive relay and receiver timing are in [full-camera-uart.md](full-camera-uart.md). Source checks passed for camera/AprilTag-only/drive on both installed ESP32 core versions, 14 event/servo/bearing assertions passed, and 12 Python parser/display tests passed. Full local packaging remains subject to esptool extraction; new end-to-end firmware behavior is not physically verified.
