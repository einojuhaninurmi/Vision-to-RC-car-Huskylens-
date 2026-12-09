# Project roadmap

## 1. Camera bench - current focus

- [x] Find and inspect the actual AprilTag sketch.
- [x] Preserve the source and document its actual settings.
- [x] Separate search and tracking increments in the working copy.
- [x] Restore the earlier narrower pulse window for continued setup.
- [x] Add one-box spatial association and filtered pixel centering with fixed 3 us tracking steps.
- [x] Add relative range and measured-distance calibration through Serial Monitor.
- [x] Check production geometry/control/range calculations and the ESP32 2.x source syntax.
- [ ] Record the exact 270-degree positional servo model and its electrical limits.
- [ ] Check the mounting and verify that both tracking directions reduce image error.
- [ ] Verify centering, tag-loss hold, endpoint pauses, and I2C error behavior on hardware.
- [ ] Record a repeatable working parameter set and bench results.
- [ ] Compare the calibrated range output against at least two measured distances.

## 2. LoRa link

- [ ] Select the controller topology described in [system-architecture.md](system-architecture.md): three ESP32 boards with two radios plus local UART, or three radio nodes.
- [ ] Keep camera/navigation, drive-motor control and PS4 remote input in separate firmware roles.

- [ ] Repeat the known single-module UART test on both boards/modules.
- [ ] Confirm bidirectional packets over the air between the two Grove 433 MHz radios.
- [ ] Measure packet timing and loss before using the link for vehicle motion.
- [ ] Define a control packet format and a receiver stop condition when commands become stale.

Historical radio test settings: `Serial1`, `57600 baud`, RX GPIO16, TX GPIO17. One module responded with `0x12`; the two-radio link remains unconfirmed. The vision board now uses GPIO16/17 for GPS; its future UART/radio proposal moves to GPIO25/26.

## 3. Driver input and vehicle control

- [ ] Establish a DualShock 4 connection on the transmitter using the intended Bluepad32 setup.
- [ ] Confirm input values and controller disconnect behavior without driving motors.
- [ ] Send control packets across the verified LoRa link.
- [ ] Add L298N motor control and verify stop behavior before normal driving.
- [ ] Integrate camera control while keeping the camera bench sketch as a reference.

## 4. FPV and navigation

- [ ] Obtain and test an FPV receiver with the existing Radiolink 5.8 GHz analog AIO camera.
- [ ] Verify the video link independently from the LoRa control link.
- [x] Implement optional BNO085 SPI input and guarded width/bearing/GPS calculations.
- [ ] Verify BNO085 breakout wiring and calibrate chassis heading to true north.
- [x] Implement optional GT-U7 UART2 input and compatible computer-side MGRS parsing.
- [x] Record user-reported GPS/RTC success with UART2 RX16/TX17 and RTC UTC+2 in the standalone reference.
- [ ] Verify the new combined GPS/RTC/camera/IMU build on that same RX16/TX17 wiring.
- [ ] Measure the current 270-degree servo's pulse-to-yaw calibration.
- [ ] Check person-width range and target coordinates against measured references.
- [ ] Integrate telemetry after the camera and drive-control baselines are documented.

## Deferred camera ideas

Recorded at the user's request on 2026-12-07. The active combined bench now uses Object Recognition ID 1 by default; AprilTag mode remains available with `ENABLE_PERSON_GEOLOCATION = 0`. Review Object Tracking, Face Recognition and independent ranging after the current combined camera/navigation bench is working.

| Idea | What to evaluate later | Reference |
| --- | --- | --- |
| HuskyLens Object Tracking | Teach one outlined target or a person's visible region and evaluate marker-free tracking through motion and partial occlusion. This mode is designed for one taught object. | [DFRobot Object Tracking](https://wiki.dfrobot.com/sen0305/docs/22634) |
| HuskyLens Face Recognition | Learn a person's face if a visible face is an acceptable tracking target. Test view-angle limitations before depending on identity continuity. | [DFRobot Face Recognition](https://wiki.dfrobot.com/sen0305/docs/22612) |
| Improve tag ranging | Compare repeatability at multiple measured distances and viewing angles. Evaluate a calibrated pose-capable vision pipeline if bounding-box height is insufficient. | [Current range notes](distance-estimation.md) |
| Independent range measurement | Evaluate a suitable separate range/depth sensor when reliable person distance is needed. Compare it with vision rather than assuming a changing person box gives a dependable physical distance. | Future hardware evaluation; no sensor selected |

The present one-box association is a continuity heuristic, not person re-identification. Identical overlapping/crossing targets can still be ambiguous. Keep the finished AprilTag bench as a reference when evaluating these alternatives.
