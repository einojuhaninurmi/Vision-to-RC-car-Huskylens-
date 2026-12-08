# AprilTag-only camera bench (mode 0)

The active build now defaults to the [combined sensor bench](sensor-bench.md), `ENABLE_PERSON_GEOLOCATION = 1`. Set the flag to 0 for the earlier AprilTag mode described here. Both modes now use the user-confirmed servo GPIO27 and support manual hold commands. The table below records the originally inspected source, not the current combined configuration.

The new [target-report gate](target-reports.md) measures continuous observations without pausing camera processing. Position reports require at least two seconds and a valid current navigation estimate. AprilTag-only mode only displays confirmation status; no LoRa transport has been added.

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

The source pulse interval, `500-2000 us`, is wider than the earlier `1300-1700 us` interval described in the project history, and it is asymmetric around the `1500 us` startup command. Neither interval establishes the servo's rated endpoints or a physical 270-degree mapping. The working copy returns to the earlier narrower interval while the servo remains unidentified.

An older saved sketch, `Huskykamera_servo_toimivaseuranta.ino`, was also inspected under the OneDrive `sähköpaja` folder. It uses `ESP32Servo`, object recognition, continuous-rotation-style speed commands, and estimated motion steps. It is a different implementation and was not selected as the active baseline.

## Current behavior

1. On startup, initialize 50 Hz PWM and command `1500 us`.
2. Start I2C on GPIO21/GPIO22, connect to HuskyLens, and select Tag Recognition in mode 0. Camera connection failures now hold the servo and retry once per second; mode 1 continues independent sensor diagnostics.
3. Attempt a camera update every `40 ms` or later if a request takes longer.
4. Before the first tag sighting, search immediately in `2 us` increments. Pause for `1000 ms` at each configured endpoint and reverse.
5. Read every returned block for learned ID 1. Reject invalid coordinates and boxes smaller than 6 pixels. When acquiring a target, choose the largest eligible box.
6. During an established lock, choose the compatible box closest to the previous center, rather than switching to whichever box is first or largest. A compatible box has the same ID, a center no more than 80 pixels from the previous center, and width/height between half and twice the previous dimensions.
7. Smooth the horizontal center with `filteredX += 0.35 * (rawX - filteredX)`, then compute `errorPx = filteredX - 160`. Initialize the filter directly on acquisition and reset it to the fresh measurement after a detection gap longer than 250 ms.
8. On first acquisition, correct until the filtered center enters `145 <= filteredX <= 175` (+/-15 px), then hold the pulse command. After settling, resume only beyond +/-22 px. This hysteresis prevents small box jitter from repeatedly restarting motion. Active correction uses exactly `3 us` per valid update, except for a smaller final step at a pulse limit. Search uses `2 us` increments.
9. After the first acquisition, a missing or rejected block holds the last servo command indefinitely. After `5000 ms`, release only the stale spatial association gate so a returning learned ID 1 can be selected elsewhere in the image. Never restart scanning from this timeout. Search is allowed only before the first acquisition, after a board reset, or after an explicit `s` command.
10. If an I2C request fails, return without updating motion. PWM holds the previous command, distance is not reported, and calibration is refused. Repeated failures keep holding rather than triggering search.
11. With raw diagnostics enabled by `v`, report the raw box's left/top/width/height in pixels, area in square pixels, filtered center, centering error, servo command, and available range information every 500 ms. The default is now a compact status panel every two seconds, requested immediately with `d`. Missing-target `HOLD` and `SEARCH` messages contain no stale range. A visible box in the 15-22 px hysteresis zone can report `HOLD` with fresh geometry and range.

Manual `p <us>` commands hold a pulse within 1300-1700 us until `a` resumes automatic mode. `s` clears manual hold and explicitly restarts scanning. These commands do not change the servo model or full-range calibration.

### Tracking parameters

| Parameter | Value | Purpose |
| --- | --- | --- |
| `followStepUs` | `3` | Fixed tracking command increment, independent of pixel error magnitude |
| `stepUs` | `2` | Search command increment |
| `deadbandPx` | `15` | Stop active centering inside this band |
| `resumeDeadbandPx` | `22` | Restart only beyond this band after settling |
| `lostWaitMs` | `5000` | Expire spatial association, without restarting search |
| `filterResetGapMs` | `250` | Reset stale center smoothing after a detection gap |
| `minimumBoxSizePx` | `6` | Reject tiny or malformed detections |
| `associationMaxJumpPx` | `80` | Maximum center displacement accepted while locked |
| `centerFilterAlpha` | `0.35` | Smooth horizontal measurement noise |
| `sizeFilterAlpha` | `0.25` | Smooth box height for range estimation |
| `calibrationMinFrames` | `5` | Consecutive centered, fully visible updates before calibration |
| `calibrationMaxAgeMs` | `250` | Maximum age of the measurement used for calibration |

The 3 us value is a **pulse command increment**, with at most about 25 updates per second at the nominal 40 ms interval. It is not 3 degrees, 3 degrees/second, or a calibrated mechanical speed. At 50 Hz and 14-bit resolution, PWM duty quantization is about 1.22 us, so the physical pulse increments are quantized. The original PWM configuration is retained.

Spatial association reduces accidental switches but cannot guarantee the identity of two overlapping or crossing identical tags. Only one selected box commands the servo in any update. This bench controls horizontal pan with one servo; vertical box coordinates are diagnostic information.

`followDirection = -1` means a tag to the right of center decreases the pulse, and a tag to the left increases it. Whether that produces the correct physical camera motion depends on the servo and mounting. Confirm that the image error decreases during the bench test.

## Bench-test procedure

1. Identify the servo model and check its supply rating and pulse specifications. Check the linkage clearance and the configured `1300-1700 us` window against those limits before applying motion.
2. Keep the drive system outside this test. Connect the HuskyLens I2C lines and the separately powered servo with a common ground, as recorded in [hardware.md](hardware.md).
3. Compile the active sketch, upload when the hardware is ready, and open Serial Monitor at `115200`.
4. Confirm HuskyLens is in I2C mode and that the AprilTag has been learned as ID 1. Observe the startup position and initial search.
5. Put the tag near the center. Check that the servo holds position inside the deadband.
6. Move the tag slightly to the left, then slightly to the right. Check that camera movement brings the tag back toward the center. If it moves away, stop the test and reverse `followDirection` before retrying.
7. Remove the tag after a successful sighting for more than five seconds. Check that the servo stays at the same command and the state remains `HOLD`, without a new sweep. Bring the tag back into the image and check that centering resumes. Move it near the 15-22 px boundary to check the settled deadband. Send `s` with a newline only when you want to restart scanning.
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
