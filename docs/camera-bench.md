# AprilTag camera bench

## Source inspection

The sketch matching the current project description was found at:

```text
C:\Users\einoj\AppData\Local\Temp\.arduinoIDE-unsaved2026117-12400-1tzuot5.v3xh\sketch_dec7b\sketch_dec7b.ino
```

The file was last modified on **2026-12-07 at 16:31:17 local time** when inspected. It is an Arduino IDE temporary sketch, so a permanent project copy is needed.

| Setting | Actual source value | Meaning |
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
2. Start I2C on GPIO21/GPIO22, connect to HuskyLens, and select Tag Recognition.
3. Attempt a camera update every `40 ms` or later if a request takes longer.
4. Before the first tag sighting, search immediately in `2 us` increments. Pause for `1000 ms` at each configured endpoint and reverse.
5. Read every returned block for learned ID 1. Reject invalid coordinates and boxes smaller than 6 pixels. When acquiring a target, choose the largest eligible box.
6. During an established lock, choose the compatible box closest to the previous center, rather than switching to whichever box is first or largest. A compatible box has the same ID, a center no more than 80 pixels from the previous center, and width/height between half and twice the previous dimensions.
7. Smooth the horizontal center with `filteredX += 0.35 * (rawX - filteredX)`, then compute `errorPx = filteredX - 160`. Initialize the filter directly from a newly acquired target.
8. Hold position when the filtered center is inside the inclusive deadband `145 <= filteredX <= 175`. Outside it, change the requested pulse by exactly `3 us` per valid update, except for a smaller final step when clamping to a pulse limit. Search continues to use `2 us` increments.
9. After a successful camera request with no compatible block, hold the last position for up to `5000 ms` from the last sighting. Then release the lock and resume searching or acquire a new eligible box. A returning box outside the association gate waits until the old lock expires.
10. If an I2C request fails, return without updating motion. PWM holds the previous command, distance is not reported, and calibration is refused. Repeated failures keep holding rather than triggering search.
11. Report the raw box's left/top/width/height in pixels, area in square pixels, filtered center, centering error, servo command, and available range information every 500 ms. `HOLD` and `SEARCH` messages contain no stale range.

### Tracking parameters

| Parameter | Value | Purpose |
| --- | --- | --- |
| `followStepUs` | `3` | Fixed tracking command increment, independent of pixel error magnitude |
| `stepUs` | `2` | Search command increment |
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
7. Remove the tag after a successful sighting. Check the approximate five-second hold, followed by slow search and endpoint pauses.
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

| Date | Servo model / supply | Parameters changed | Observed result |
| --- | --- | --- | --- |
| Pending | Unknown | Single-box selection, filtered centering, `1300-1700 us`, tracking `3 us`, calibrated range output | Awaiting a physical test |
