# Changelog

## 2026-12-12 - Competition win, FPV result and project media

- Recorded the team's reported Sähköpaja competition win in the main README.
- Recorded the user-confirmed FPV setup: analog camera powered from the drive ESP32 board's 5 V/GND connections, with video received on FPV goggles over the separate 5.8 GHz link.
- Prepared three README photo slots with English alt text/captions and a demo-video link slot. Added a media directory guide with exact filenames and activation steps; no photos or video URL were supplied.
- Updated the hardware summary and appended the new result to the dated project handover. Existing firmware and calibration status are unchanged.
- Validation: checked the documentation changes, relative links and media placeholders; no active image or video links point to missing media.

## 2026-12-11 - Consolidated project record and technical handover

- Recorded the complete controller/data-path design, confirmed wiring, camera behavior, user-reported hardware milestones, source structure, TGT protocol, relay/failsafe behavior and MGRS live/demo usage.
- Separated implemented code and source checks from hardware validation. Preserved unresolved BNO085 power/accuracy, unmeasured servo linearity, incomplete range/north calibration and end-to-end release testing.
- Corrected the Python test count in the test overview to the existing 16-test suite. Documentation only; no firmware, configuration, packet format or test implementation changed.

## 2026-12-10 - Computer-only MGRS simulation and manual coordinates

- Added --demo to the existing converter: one fictional moving person passes through production TGT parsing and actual MGRS conversion, with explicit DEMO labels. Ten two-second steps are the default; no serial device is opened.
- Added --position LAT LON for one manually supplied coordinate. Offline modes require mgrs only; pyserial is imported only for live --port operation. Camera/drive firmware and their event timing are unchanged.
- Validation: 16 Python tests passed, including generated track progression, one-person identity/count, simulated-data labels and input validation. Actual CLI demo/manual conversions, invalid inputs and help were checked with the installed mgrs package.

## 2026-12-10 - Complete camera target events and drive relay

- Added TGT v1 UART events on camera TX25 -> drive RX18 at 115200 baud: immediate FIRST, ten-second visible UPDATE and one MULTI announcement per encounter. FIRST_MULTI combines first/group detection in one packet. A 1500 ms absence rearms encounters without single-frame first-report spam.
- Preserved camera motion/count/peak, GPS/RTC startup and clock behavior. Applied user-reported 1500 us -> 0 degrees and 2200 us -> -90 degrees pairs. Provisional turn/range/target lat/lon use EST with explicit flags; missing navigation inputs remain empty. True-north, range and full-travel calibration are not marked complete.
- Added the supplied drive firmware with full-length UART framing, bounded queue, nonblocking local TX monitoring, immediate return to RX and valid-command failsafe checks. Target telemetry never drives motors. Documented the operator's required 400 ms receive window and original cast/print corrections.
- Extended receiver-side MGRS handling for TGT events, missing positions, multi announcements and remote console prefixes. Preserved legacy parsing.
- Validation: six real-core source checks (camera, AprilTag-only, drive on 4.0.0 and 2.0.17), 14 C++ event/geometry assertions and 12 Python tests passed. Full local packaging remains subject to the known esptool extraction failure. The new combined UART/LoRa behavior requires a physical end-to-end test.

## 2026-12-10 - User-reported vision-to-drive UART success

- Recorded the working one-way bench connection: camera GPIO25 TX -> drive GPIO18 RX, common GND, 115200 baud. This supersedes the earlier drive RX26 proposal.
- Recorded the chat-only GPS sender behavior: a newline-terminated GPS status message every ten seconds, including NO_FIX with empty coordinates when no fresh fix is available. The camera ESP32 has no LoRa module; the drive board owns the intended relay to the PS4/LoRa remote.
- Updated architecture, wiring and agent guidance without changing firmware. The actual drive relay source and an independent over-the-air receipt log have not been supplied here. Compact message formatting remains deferred while the user returns to BNO085 troubleshooting.
- Noted that the standalone GPS/UART test does not initialize BNO085. The inter-board cable may be disconnected with power off for isolated sensor tests; restore an IMU-enabled sketch before reading orientation.

## 2026-12-10 - User-reported camera-yaw reference pair

- Recorded the user's physical observations: 1500 us points straight forward (0 degrees), and 2200 us points 90 degrees left (-90 degrees) relative to the car.
- Added the provisional linear interpolation for the measured 1500-2200 us interval. The full trial range remains unmeasured and true-north IMU calibration is still separate.
- Updated the BNO085 bench guide and README. Documentation only: firmware entries, calibration flags and servo behavior are unchanged. No firmware upload or compile is needed for these notes.

## 2026-12-09 - Rolling one-minute peak alongside the current count

- The user confirms the live count works. Added a separate PEAK60S maximum of simultaneous detections from the last 60,000 ms, without replacing the current PEOPLE/TAGS line or summing people across frames.
- Added a monotonic observation queue in RAM. Equal highs refresh their last-seen time; lower readings do not extend an old high. Expiry falls back to the highest remaining observation, with exact boundary and millis-rollover handling.
- Only successful frames update history, including zero. Missing/stale camera data does not fake zero or immediately clear history; unavailable is shown when the window contains no successful observation. No delay or flash writes were added.
- Added rolling_count_peak.h and updated installation instructions to keep all seven camera-folder files. Tracking, servo limits/steps, sensor handling and confirmed-target schema are retained.
- Validation: 12 production-algorithm C++14 assertions passed, including two independent 160-step full-window comparisons. Combined/camera-only source checks passed on Arduino-ESP32 4.0.0 and Bluepad32 4.1.0 / Arduino-ESP32 2.0.17. Physical peak timing still needs a bench test; full local linking remains subject to the known esptool extraction issue.

## 2026-12-09 - Count visible person boxes while following one target

- Added the latest successful frame's valid ID-1 box count to the two-second status panel as PEOPLE in combined mode, TAGS in AprilTag-only mode. Count before the unchanged tracking minimum-size and spatial-association filters, including small untrackable detections.
- Reset the count for each successful response; show unavailable after camera initialization/request failure or a frame older than 250 ms. A successful empty frame reports zero.
- Retained largest-box acquisition, nearest-compatible lock retention and existing loss/reacquisition, servo/range behavior and target-report confirmation/schema. Updated the camera status wording to distinguish no selected target from other visible boxes.
- Added the HuskyLens Learn Multiple / learned-person-ID-1 setup and physical tests. The count is reported camera boxes, not unique identities or guaranteed total occupancy; no radio transport was added.
- Validation: combined and camera-only source checks passed on actual Arduino-ESP32 4.0.0 and Bluepad32 4.1.0 / Arduino-ESP32 2.0.17. Nine one-off C++14 scenarios evaluated the production selector/freshness bodies with a mock camera. Physical multi-person detection still needs testing; full local linking remains subject to the known esptool DLL extraction problem.

## 2026-12-09 - Selected 500-2300 us trial and BNO085 next step

- The user explicitly selected 500-2300 us after discussing 200-2300 us. Raised only the servo upper bound from 2000 to 2300 us and updated current-range documentation. The minimum stays 500 us; steps, timing, sweep reversal and tracking-direction memory remain unchanged.
- Added a focused Adafruit BNO085 edge-pin SPI guide using the existing reader, including P0/P1 high, required INT/RST and the raw-yaw test. No IMU driver or calibration flags were changed.
- Recorded the later outdoor GPS FIX and UTC+02:00 clock observation without storing exact coordinates. Darkness prevented verification of outdoor camera recognition. A reported abrupt sweep remains undiagnosed; review of the existing sweep found no end-to-start wrap.
- Validation: combined and camera-only source checks passed on Arduino-ESP32 4.0.0 and Bluepad32 4.1.0 / Arduino-ESP32 2.0.17, covering both LEDC APIs. The new upper endpoint and IMU hardware remain physically unverified; full local linking remains blocked by the known esptool extraction issue.

## 2026-12-09 - Resume search in the last tracking-command direction

- Updated the existing sweep direction after each automatic tracking correction that changes the clamped pulse command. Losing ID 1 now resumes the 5 us search in that direction; centered, manual-held and clamped-zero updates retain the previous direction.
- Retained normal endpoint pause/reversal, 500-2000 us limits, 10 us tracking, 40 ms nominal updates, camera-error hold and target-report resets. The loss message now includes the signed search increment.
- Recorded the user's physical confirmation of 5 us search / 10 us tracking and a close range estimate at one unspecified distance. This does not establish completed calibration. Integrated GPS/RTC remains untested in that report, with GPS NO FIX in the panel.
- Validation: combined and camera-only source checks passed with installed Arduino-ESP32 4.0.0 (LEDC pin API) and Bluepad32 4.1.0 / Arduino-ESP32 2.0.17 (LEDC channel API). All 51 existing geometry/control/range assertions passed. The new direction behavior needs a physical test; full linking remains blocked by the known local esptool extraction issue.

## 2026-12-09 - Adopt the user-reported working GPS/RTC reference

- The user reports GPS/RTC working with UART2 RX16/TX17, I2C SDA21/SCL22 and RTC time set to GPS UTC+2. Preserved an English standalone reference in `firmware/gps_clock_bench`; no RF cause is inferred for the earlier missing fixes.
- Moved combined and raw-test GPS wiring to RX16/TX17. Begin GPS, I2C and RTC in the reference order before servo, IMU and camera initialization. Increased the combined GPS receive buffer to 2048 bytes and retained continuous polling without the standalone reference's one-second delay.
- Store GPS UTC plus configurable `RTC_UTC_OFFSET_HOURS = 2` in the RTC, with shifted-calendar validation, readback and explicit UTC+02:00 labels. Raw GPS diagnostics stay UTC. Automatic setting remains once per boot; `t` can repeat it. The offset is manual (+3 in summer), and an existing RTC's basis remains unconfirmed until synchronization.
- Retained servo GPIO27, 500-2000 us, 5 us search / 10 us tracking, target confirmation/calibration gates and independent sensor diagnostics. No motor or radio implementation was added.
- Updated the integration/wiring/install guides and moved the future vision UART proposal to RX26/TX25; drive/remote radio assignments can remain on their separate boards. The topology/pins remain proposals pending confirmation before implementation.
- Validation: eight source checks passed (combined, camera-only, GPS/RTC reference and raw GPS, each on actual Arduino-ESP32 4.0.0 and Bluepad32 4.1.0 / Arduino-ESP32 2.0.17). Existing 92 C++11 assertions, eight C++14 gate scenarios and eight Python CSV/report tests passed. A full reference build stopped at the known esptool VCRUNTIME140.dll extraction failure before firmware generation; new combined hardware behavior is unverified.

## 2026-12-09 - Standalone GPS raw-message test

- Added `firmware/gps_raw_test/gps_raw_test.ino` so GPS communication can be inspected without waiting for a valid position. Forward all received UART bytes at GPS 9600 baud to USB Serial at 115200 baud; report missing or stopped UART traffic.
- Retained GPS TXD -> GPIO26, GPS RXD disconnected and GPIO27 reserved for the servo. The test sends no GPS configuration commands and does not initialize the camera, servo, IMU or RTC.
- Added permanent GitHub installation instructions after the user could not open the agent-created temporary-file path. Added the standalone test to the main README.
- Validation: the same sketch passed source syntax checks using installed Arduino-ESP32 4.0.0 and Bluepad32 4.1.0 / Arduino-ESP32 2.0.17 headers. This sketch does not use LEDC. Full firmware packaging remains subject to the known local esptool DLL extraction issue; upload and receiver behavior are not physically verified.

## 2026-12-08 - Faster tracking after confirmed servo motion

- User confirms that the servo and target following now physically work with the 500-2000 us continuous search/follow test and 5 us steps.
- Increased only `followStepUs` to 10 us as requested. Search remains `stepUs = 5`; GPIO27, pulse limits, timing and search/follow policy remain unchanged.
- Updated the current settings and bench observations in the documentation. GPS still has no fix and BNO085 is unavailable in the supplied log; no navigation success is inferred from the servo result.
- Validation: affected combined source passed syntax checks against Espressif Arduino-ESP32 4.0.0 (LEDC pin API) and Bluepad32 4.1.0 / Arduino-ESP32 2.0.17 (LEDC channel API). The new 10 us setting is not physically verified. No new unit tests were needed for this parameter change; the known local esptool failure still prevents a full CLI firmware build.


## 2026-12-08 - Requested continuous search/follow motion test

- Applied the user's explicit 500-2000 us pulse window and 5 us increments for both search and tracking. Kept GPIO27, 1500 us startup, 40 ms update interval, one-second endpoint pause and 15/22 px centering hysteresis.
- Enabled `continuousSearchTest`: scan while ID 1 is absent, follow while visible, and resume scanning immediately on loss. Release the old spatial box association when search resumes so it does not block reacquisition.
- Retained manual hold with `p`, automatic resume with `a`, explicit restart with `s`, and held PWM during camera communication failures. Setting the test flag false restores the earlier hold-after-acquisition policy.
- Made help/manual bounds and compact status reflect the actual pulse range, step sizes and test flag. Reacquisition after a search starts a new report-confirmation track; the report wire format is unchanged.
- Updated the bench and install instructions. GPS, clock, IMU, LoRa and drive behavior were not changed.
- Validation: combined and camera-only source syntax passed against installed Espressif Arduino-ESP32 4.0.0 (LEDC pin API) and Bluepad32 4.1.0 / Arduino-ESP32 2.0.17 (LEDC channel API). Full firmware generation remains blocked by the known local esptool DLL extraction issue. The new motion test is not uploaded or physically verified by the assistant.


## 2026-12-08 - Correct servo identification to the reported three-wire unit

- The user explicitly confirms only three servo wires. The prior application of a four-wire SER0046 feedback pinout from the model name was not justified for this physical unit.
- User then confirmed the three colors as black/red/white. Documented the expected base roles: black ground, red supply and white PWM. Actual current connector assignments and loaded supply voltage remain to be checked.
- The previous brown-feedback warning and analog-feedback expansion are not established for the user's three-wire servo. Preserved GPIO27, nominal reported 5 V and narrow test pulses; no firmware or physical wiring was changed.
- Documentation correction only; no new tests were needed.


## 2026-12-08 - Reported DMS-MG90-A servo and model-specific wiring

- User identifies DMS-MG90-A and a nominal 5 V separate supply. Manual 1300/1700 us commands and active LEDC feedback are reported without visible movement, including a reported direct GPIO27 test.
- Checked DFRobot SER0046 documentation: red supply, black ground, white PWM input and brown analog feedback. Added the explicit wiring to the bench guide; brown is not the ground wire for this product.
- Recorded the published 4.8-6 V supply and 500-2500 us rated command range without widening the existing 1300-1700 us bench limits. Actual angle mapping, connector wiring and supply under load remain unverified.
- Recorded analog feedback as a possible later camera-angle input. It remains disconnected and no feedback-reading code was added. This is a documentation change; no new tests were needed.


## 2026-12-08 - Automatic GPS clock setting and reported chassis axes

- Enabled one verified GPS-UTC-to-DS3231 setting per ESP32 boot, after fresh GPS position and a valid fresh calendar/time are available. Retry failed attempts at most every five seconds; keep `t` for an explicit later synchronization and a config switch for manual-only operation.
- Clock synchronization runs before the IMU-ready early return and does not require camera detection or navigation calibration. Empty NMEA dates remain rejected. No compilation-time or invented fallback time is used.
- Recorded the user's +Y-forward, +X-right IMU mounting, with +Z-up to verify. Set expected level-ENU yaw sign to -1 as a provisional starting value. True-north calibration remains false until the mounted cardinal test and magnetic correction are verified.
- Servo GPIO27, pulse limits and control behavior are unchanged. The user's latest log confirms manual 1300 us with active LEDC feedback but still no reported physical movement; the shield signal route, servo model and supply remain under investigation.
- Validation: affected combined source passed against installed Espressif Arduino-ESP32 4.0.0 and Bluepad32 4.1.0 / Arduino-ESP32 2.0.17 headers. Full CLI build remains subject to the known esptool DLL extraction failure; automatic clock setting and compass sign are not physically verified.


## 2026-12-08 - Readable status and first bench diagnosis

- Added a grouped two-second default panel with clear camera, servo/PWM, GPS, IMU, clock, calibration and USB-report states. `d` requests a snapshot; `v` restores detailed raw diagnostics. Target report CSV/receiver compatibility is unchanged; no radio transport was added.
- Added real LEDC write/frequency checks, explicitly labelled as software/peripheral feedback rather than measured servo motion. Preserved GPIO27, narrow pulses and all automatic tracking behavior.
- Made manual commands accept `p1300` as well as `p 1300`, uppercase command letters and surrounding whitespace. Echo unknown input and include GPIO/PWM status in a manual-hold acknowledgement.
- Fixed empty/malformed NMEA calendars being displayed as GPS UTC. Calendar/freshness checks now guard both display and RTC synchronization. Added ten production-helper assertions for the observed zero date, calendar limits and leap days.
- User-reported first sensor run: ID 1 acquired; valid NMEA received without a position fix; BNO085 unavailable; RTC found with time unset; physical servo movement not observed. These observations do not establish coordinate accuracy or a working servo signal path.
- Read-only Arduino UI inspection showed Serial Monitor disconnected; CLI also found no boards at the time checked. Documented connection and shield-signal checks without treating them as proof of the earlier failure's cause.
- Validation: 92 C++11 numeric/calendar assertions passed. Both source modes passed on Espressif Arduino-ESP32 4.0.0 (LEDC pin API) and installed Bluepad32 4.1.0 / Arduino-ESP32 2.0.17 (LEDC channel API). Full Bluepad32 CLI generation failed at local esptool DLL extraction. No updated upload or live hardware success is claimed.


## 2026-12-08 - Combined sensor bench and confirmed GPIO27 servo

- Applied the user-confirmed servo signal GPIO27. GPS remains UART2 RX26 at 9600 baud with TX disabled; GPS RXD must stay disconnected so it cannot share PWM GPIO27. Added a compile-time guard against a UART/servo pin collision.
- Enabled the combined learned Object Recognition ID-1 mode by default, retaining mode 0 for the earlier AprilTag-only test. Existing 3 us tracking, 2 us scan, 1300-1700 us window and hold-after-acquisition behavior remain.
- Added independent one-second GPS NMEA/fix/position/UTC diagnostics, BNO085 sample/accuracy/raw-yaw diagnostics, and DS3231 presence/time/power-loss status. Low-accuracy IMU samples can be inspected without being accepted for navigation.
- Added explicit `t` to set the DS3231 from fresh GPS UTC with readback, `d` for immediate status, `p <us>` for bounded manual servo hold and `a` to resume automatic mode. No startup clock overwrite or fabricated coordinates are used.
- Replaced blocking HuskyLens startup failure with a held-servo, one-second retry so other sensor diagnostics can continue. No LoRa, inter-board or drive-motor outputs were added.
- Updated wiring for the confirmed Adafruit STEMMA QT BNO085 and agreed RTC-on-shield/HuskyLens-direct layout. RTC board identity and the Aalto shield's SDA21/SCL22 routing remain to be verified.
- Validation: both source modes passed with actual Arduino-ESP32 4.0.0 and HUSKYLENS/BNO08x/TinyGPSPlus/RTClib headers; existing 82 C++11 mathematical assertions and eight C++14 target-gate scenarios passed. Full CLI firmware generation still fails at esptool VCRUNTIME140.dll extraction. Upload, sensor operation, servo motion and coordinate accuracy remain unverified for this revision.

## 2026-12-08 - Two-second target reports and MGRS operator notification

- Added a non-blocking confirmation gate requiring 2000 ms of continuous selected-target observations, with reset on missing/failed observations and stale gaps. An already reported track remains latched until new acquisition or explicit reset.
- Added one current-frame `TARGET_CONFIRMED` USB preview after confirmation and all existing navigation/calibration checks. No position is fabricated while GPS, heading or calibration is unavailable. Periodic target-coordinate CSV output was removed so it cannot bypass confirmation.
- Added signed target direction relative to the chassis alongside estimated true bearing, range and target coordinates. The message remains operator advice, not a drive-motor command.
- Extended the Python receiver to validate confirmed reports and present the target estimate in MGRS, with left/right advice. Retained old GPS-log compatibility.
- Documented independent FPV, radio airtime/scheduling requirements and the still-pending hardware topology. No LoRa or inter-board UART transport was enabled.
- Validation: eight production-state-machine C++14 compile-time cases, eight Python parser/formatter tests and both default/navigation-enabled ESP32 4.0.0 source syntax checks passed. Full firmware linking, actual radio delivery and hardware behavior remain unverified.

## 2026-12-08 - Separate vision, drive and remote architecture

- Verified that the active camera sketch has no drive-motor, PS4 or LoRa control.
- Documented a dedicated vision/navigation ESP32 and a separate drive ESP32 on the car while preserving the original PS4 remote ESP32 role.
- Proposed a three-ESP32/two-radio topology with a local car-board UART; documented the alternative with three radios and the two-board Bluetooth-only control tradeoff. Topology selection and inter-board firmware remain pending.
- Clarified GPIO16/17 as a future local-UART or radio reservation on the vision board, kept its GPS on GPIO26/27, and assigned motor-stop responsibility to the drive controller.
- Updated project guidance and documentation only. No firmware, pin configuration, radio behavior or motor outputs changed; no new tests were needed for this documentation change.

## 2026-12-07 - Optional calibrated person geolocation and wiring plan

- Confirmed the user intends to keep the 270-degree servo. Read the supplied GPS Arduino sketch and Python converter; confirmed 9600-baud UART2 on GPIO16/17 in the old sketch and a two-field/three-field CSV mismatch.
- Added optional `ENABLE_PERSON_GEOLOCATION` mode, disabled by default. It selects Object Recognition for learned ID 1, uses a five-sample width average, and combines inverse-width range with calibrated chassis heading and camera yaw for local-coordinate estimates.
- Added real BNO085 SPI and GT-U7 UART2 input handling. Proposed GPS pins are GPIO26/27 so the intended LoRa UART retains GPIO16/17. Added a complete wiring/calibration guide, including conditional power details for the still-unconfirmed BNO085/RTC board variants.
- Added `calculateTargetGPS(...)`, the requested linear-FOV approximation and an optional calibrated atan model. No 180-degree servo mapping is applied to the present hardware.
- Kept target coordinates unavailable until GPS/heading are fresh, the target is centered and the servo command has settled, and camera/heading/servo calibrations are confirmed. The range and coordinates are labelled estimates. No fallback location is synthesized.
- Added a computer-side MGRS converter supporting legacy car data and estimated target records. Original OneDrive reference files were not edited.
- Validation: 82 C++ numerical assertions and four Python parser tests; default and navigation-enabled source syntax checked against Arduino-ESP32 4.0.0. Full firmware packaging is still blocked by the local esptool error. Sensor wiring, calibration and live coordinate accuracy remain unverified.

## 2026-12-07 - Hold position after first acquisition

- Addressed the user-reported cycle of acquisition, centering, and renewed search by retaining an acquisition-history flag across detection loss. The servo now holds the last command indefinitely after a target has been found. The five-second timer releases the spatial association gate only.
- Added explicit `s` command to restart scanning from the current position. Board reset also starts the initial search.
- Added centering hysteresis: stop correction inside +/-15 px and resume beyond +/-22 px after settling. Initial acquisition still centers to the 15 px band.
- Reset stale center smoothing on detection gaps over 250 ms and stop applying corrections to missing measurements.
- Kept 3 us tracking steps, 2 us search steps, 1300-1700 us pulse limits, direction -1, PWM configuration, and distance calibration.
- Added 11 compile-time hysteresis regression assertions. Physical verification of this change is pending.
- Passed all 51 C++11 mathematical assertions. The updated sketch passed a source syntax check against the currently installed Arduino-ESP32 4.0.0, using its LEDC pin API branch. The local package changed from the earlier 2.0.17 setup.
- Scoped a legacy HUSKYLENS 1.0.1 missing-return diagnostic to a warning inside that library header. The unused `checkFirmwareVersion()` method is not called by this sketch; application diagnostics remain unchanged. The installed library files were not edited.
- The full 4.0.0 CLI build still stops in esptool's DLL extraction step before firmware generation; the updated source has not been uploaded or physically verified by the assistant.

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
