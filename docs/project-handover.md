# Project record and technical handover

Record date: 2026-12-11.
Implementation inspected at commit 6eae0aec132f738bcc31d6a6a9c97796599115e5.
Repository: https://github.com/einojuhaninurmi/Vision-to-RC-car-Huskylens-

This is a continuation record for the existing project. It distinguishes user-reported
hardware observations, implemented software, software checks, and work still unverified.
The record itself changes documentation only.

## Purpose and present outcome

Build an ESP32 robot car controlled by a PS4 DualShock 4 controller over LoRa, with a
separate analog FPV link. A HuskyLens pan camera detects a learned person class, follows
one selected box, estimates its range, and produces provisional target coordinates
from vehicle GPS, chassis orientation, camera pan and image offset.

Working user-reported bench observations include camera-servo motion/tracking,
simultaneous-person counting, outdoor GPS/RTC operation, camera-to-drive UART data
transfer, and fresh BNO085 SPI measurements. The complete event telemetry, vehicle
relay, receiver-side MGRS converter and offline demo are implemented. The latest whole
camera -> UART -> drive -> LoRa -> operator -> MGRS release has not been independently
verified end to end on hardware. Target geographic accuracy is not calibrated.

## Controller ownership and data path

There are three ESP32 roles and two Grove 433 MHz radios:

1. Vision ESP32 on the car: HuskyLens, camera positional servo, GT-U7 GPS, DS3231 RTC,
   and chassis-mounted Adafruit BNO085. It has NO LoRa module and no drive-motor outputs.
2. Drive ESP32 on the car: L298N motor channels, steering servo, vehicle LoRa module,
   camera UART reception and radio relay.
3. Operator ESP32: PS4 Bluetooth input, the other LoRa module, drive commands and
   returned telemetry. Its USB serial output is read by the computer's Python converter.

The selected one-way local connection is vision GPIO25 TX -> DRIVE GPIO18 RX, common
GND, 115200 baud, 8N1. An earlier drive RX26 proposal is obsolete: drive GPIO26 is IN1
in the actual supplied motor code. Vision GPIO18 is the BNO085 SPI clock on a DIFFERENT
board; this is not a pin collision. The current drive UART TX19 is disabled and no
return wire is established.

The drive/remote LoRa carrier setting is 433.0 MHz, not the earlier example's 434.0 MHz.
Grove radio UART is 57600 baud; this is separate from the 115200 local camera UART.
The analog Radiolink 5.8 GHz FPV camera/receiver is a separate video link. No video
is transmitted over LoRa. Full FPV operation/receiver procurement is not verified here.

## Wiring: vision ESP32

| Device | Device signal | Vision-board connection |
| --- | --- | --- |
| HuskyLens | T/SDA | GPIO21 |
| HuskyLens | R/SCL | GPIO22 |
| HuskyLens | VCC/GND | Regulated 5 V / common GND |
| Camera servo | White SIG | GPIO27 |
| Camera servo | Red power | User-reported separate regulated 5 V |
| Camera servo | Black GND | Servo supply negative and common ESP32 GND |
| GT-U7 | TXD | GPIO16, ESP32 UART2 RX |
| GT-U7 | RXD | GPIO17, ESP32 UART2 TX |
| GT-U7 | VCC/GND | Working carrier supply 5 V / common GND |
| DS3231 / Pi RTC | SDA/SCL | GPIO21 / GPIO22 |
| DS3231 / Pi RTC | Supply/GND | 3V3 / common GND |
| Adafruit BNO085 | VIN/GND | 3V3 / common GND |
| Adafruit BNO085 | SCL/SCK | GPIO18 |
| Adafruit BNO085 | SDA/MISO | GPIO19 |
| Adafruit BNO085 | DI/MOSI | GPIO23 |
| Adafruit BNO085 | CS | GPIO13 |
| Adafruit BNO085 | INT | GPIO32 |
| Adafruit BNO085 | RST | GPIO33 |
| Adafruit BNO085 | P0 and P1 | Both 3V3 for SPI |
| Local data output | UART1 TX | GPIO25 -> drive GPIO18 |

HuskyLens and RTC share I2C signals with separate appropriate supply rails. The Aalto
Grove Base Shield for ESP32 v1.1 I2C port is intended to route SDA21/SCL22; its complete
schematic/routing has not been independently verified here. The exact Pi RTC carrier
identity is not fully documented, although RTC communication/time operation was observed.
BNO085 3Vo is an output; BT and its STEMMA QT connectors are unused in this SPI setup.

The camera servo is a user-reported three-wire DMS-MG90-A, advertised as 270 degrees.
Do not apply a four-wire feedback-servo pinout or assume a feedback ADC exists.
The previously discussed four-wire SER0046 variant is not established as this unit.

## Wiring: drive ESP32

| Device/channel | Signal | Drive-board pin/connection |
| --- | --- | --- |
| Camera UART | RX | GPIO18 <- vision GPIO25 |
| Grove LoRa | TX | GPIO16, ESP32 UART2 RX |
| Grove LoRa | RX | GPIO17, ESP32 UART2 TX |
| Grove LoRa | VCC/GND | Selected 3V3 / common GND |
| Left L298N channel | ENA/IN1/IN2 | GPIO14 / GPIO26 / GPIO27 |
| Right L298N channel | ENB/IN3/IN4 | GPIO32 / GPIO33 / GPIO25 |
| Steering servo | SIG | GPIO2 |
| L298N | OUT1/OUT2 | Left motor |
| L298N | OUT3/OUT4 | Right motor |
| Motor supply | Negative | Common GND |

Motor supply voltage, steering-servo model/supply, L298N 5V/5V-EN configuration and exact
ESP32 USB/5V/VIN power distribution remain to be documented. They cannot be inferred
from pin assignments. Camera and steering servos are different devices.
The drive steering range remains the supplied 500-2400 us and failsafe center 75 degrees.

## Camera algorithm, selection and motion

The default ENABLE_PERSON_GEOLOCATION=1 selects ALGORITHM_OBJECT_RECOGNITION and requests
blocks with learned ID 1. Teach the person class as ID 1 and enable Learn Multiple on
HuskyLens. ID 1 is a class, not a unique person identity. AprilTag mode remains available
with ENABLE_PERSON_GEOLOCATION=0 but is not the active person-telemetry configuration.

The camera image model is 320x240 pixels with x-center 160. All valid positive ID-1
boxes are counted. The tracking selection requires at least 6x6 pixels; acquisition
chooses the largest eligible box, then position/size association favors the nearest
compatible box. The association jump threshold is 80 pixels and dimensions must remain
within half/double the previous box. Crossing/occlusion can still switch people.

| Motion setting | Current value |
| --- | --- |
| Servo output | GPIO27, 50 Hz, 14-bit PWM |
| Pulse trial window | 500-2300 us |
| Startup / camera-forward command | 1500 us |
| Search increment | 5 us |
| Tracking increment | 10 us |
| Nominal motion update | 40 ms |
| Endpoint pause | 1000 ms, then reverse |
| Follow direction | -1 |
| Center stop/resume bands | +/-15 / +/-22 pixels |
| Center smoothing alpha | 0.35 |

These increments are microseconds of PWM command, not degrees or measured angular speed.
The default continuous search scans when no selected target is visible, follows when
visible, and resumes in the pulse direction of the last automatic tracking correction
that actually moved the command. Endpoints reverse without jumping to the opposite end.
Manual hold and camera communication failures hold position. Camera initialization/request
failure is retried once per second while independent sensor diagnostics remain available.

The user reported an apparent abrupt return outdoors. Source review found no sweep wrap;
its exact hardware cause was not isolated. A reset would reissue startup position, but
that was not proven as the cause. The outdoor run was too dark to verify person recognition.

## User-reported pan reference points

- 1500 us -> camera straight forward -> yaw 0 degrees relative to the chassis.
- 2200 us -> camera 90 degrees LEFT -> yaw -90 degrees.
- Right/clockwise is positive.

The provisional model is camera_yaw = (pulse_us - 1500) * (-90 / 700).
The two numbers are entered in the configuration, but SERVO_YAW_CALIBRATED remains false.
Linearity and the rest of the 500-2300 us range are unmeasured; outside the measured pair
the model extrapolates. The pulse range must not be interpreted as verified 270-degree travel.

## Person counts and reporting policy

USB PEOPLE shows the current valid-frame count; failed/stale frames are unavailable,
not an invented zero. PEAK60S is the largest simultaneous count in a rolling 60000 ms
window. It is not a sum across frames or a one-time timer. Equal highs refresh their
own observation time, lower counts do not extend an old high, and expiry falls back
to surviving observations. This history is RAM-only and is cleared by reboot.

The current reporting events are:

- FIRST immediately on the first ID-1 observation.
- FIRST_MULTI instead of FIRST when that first frame already has several people.
- MULTI once when a continuing encounter first becomes multi-person.
- UPDATE every 10000 ms from the last event while a visible valid camera frame exists.

The multi alert is once per encounter; ordinary UPDATE packets still carry the current
count as metadata. An encounter rearms after 1500 ms with no ID-1 detections, preventing
single-frame dropouts from repeatedly sending FIRST. No-target frames/camera failures
do not cause periodic target packets. No separate lost-target packet is currently sent.
Counted but tracking-ineligible/association-rejected boxes may produce a count event with
NO_TARGET and empty geometry rather than another person's stale position.

This replaces the older two-second TARGET_CONFIRMED emission rule.
stable_target_gate.h remains as legacy code, not the active event gate.

## GPS and RTC

The working GT-U7 baseline is UART2, RX16/TX17, 9600 baud, carrier powered at 5 V.
The antenna is connected. Earlier indoor tests showed NMEA without a fix; some GPIO26
tests received no data. Multiple wiring/power/environment changes were involved, so
do not attribute acquisition success to a single pin or supply change without a test.

User-reported outdoor combined logs confirmed GPS FIX, including a three-satellite
position, and RTC matching GPS UTC+2. NMEA reception/checksums prove the UART/parser,
not a valid position. RMC V, GGA quality 0 and GSA fix type 1 mean no valid solution;
GSV entries/signal strengths alone do not prove a fix.

Startup preserves GPS UART -> I2C -> RTC before the other modules. GPS is continuously
polled without the old reference sketch's one-second delay. The DS3231 auto-syncs once
per boot after fresh valid GPS position and date/time, then verifies readback. The t
command repeats this. Invalid/zero dates and compilation time are not used as substitutes.

The RTC stores GPS UTC + RTC_UTC_OFFSET_HOURS, currently +2. Use +3 for summer manually;
there is no automatic DST. Raw GPS diagnostics remain UTC. TimeSpan handles date rollover.
An old RTC value's time basis is unknown until successful sync unless explicitly configured.
Clock synchronization runs before the IMU-ready guard and does not require person detection.

## BNO085 bring-up and remaining calibration

The confirmed board is Adafruit BNO085 STEMMA QT, mounted on the chassis, with sensor +Y
forward and +X right; verify +Z up. SPI was selected because Adafruit documents BNO08x I2C
compatibility issues on ESP32. P0/P1 must both be high at boot; INT/RST are required.

Initial SPI tests failed. An INT-isolation test produced GPIO32=1 with the wire removed,
as expected with INPUT_PULLUP. The user then confirmed the edge connections had not been
soldered and soldered wires to the board. INT must be restored to GPIO32 after that test.
Later logs showed SPI=FOUND REPORT=ENABLED SAMPLE=FRESH, with raw yaw around -126.7 degrees
and accuracy=0/3. GPIO32 can be high between reports. Soldering fixed a definite connection
reliability issue, but the single definitive cause of the final successful initialization
was not isolated.

A user-reported change of roughly 50 degrees did not establish a measured reference-angle
calibration, and no scale correction was made from it. Accuracy 0/3 is unreliable orientation,
not an SPI failure; calibrated cardinal heading still needs work.

An unresolved user measurement was about 2.5 V on BOTH VIN-GND and 3Vo-GND. The later fresh
SPI log does not establish that the voltage became correct. Recheck the supply/measurement
against the chosen 3V3 input before relying on long-run operation.

The reader uses SH2_ROTATION_VECTOR (accel/gyro/magnetometer fusion), not game rotation
vector. Heading settings remain HEADING_SIGN=-1, mount offset 0, magnetic declination 0
and TRUE_NORTH_HEADING_CALIBRATED=false. They are provisional mounting assumptions, not
a measured true-north solution. GPS position does not tell a stationary vehicle's heading.

## Range, turn and geographic estimate

Width is averaged over five observations. Defaults are REAL_HUMAN_WIDTH=0.45 m,
FOCAL_LENGTH_PX=250 and horizontal FOV=60 degrees. These are assumptions, not completed
physical calibration. The user reported close range at one unspecified distance only.
Left/right-clipped boxes invalidate width range. Bottom clipping alone does not.

- distance_m = real_width_m * focal_px / mean_box_width_px.
- pixel_offset_deg = (x_center - 160) * 60 / 320 (current linear-FOV option).
- relative_turn = wrap_signed(camera_yaw + pixel_offset).
- chassis_heading = wrap360(-raw_yaw + mount_offset + magnetic_declination).
- target_bearing = wrap360(chassis_heading + camera_yaw + pixel_offset).
- north_m = distance_m * cos(bearing); east_m = distance_m * sin(bearing).
- target_lat = car_lat + north_m / 111111.
- target_lon = car_lon + east_m / (111111 * cos(car_lat_in_radians)).

The camera pulse used for the frame is captured before applying its next tracking correction.
A one-degree turn tolerance becomes C/zero; otherwise the packet sends L/R and unsigned angle.
Turn is chassis-relative advice, not the steering servo's direct command angle.

The local projection rejects invalid/nonfinite inputs, polar/singular cases and range over
1 km. It treats optical depth as horizontal range and assumes approximately level geometry.
Person rotation, actual bounding-box width, lens distortion, pitch/height differences,
GPS error, magnetic interference and servo lag/backlash remain error sources.

The active UART preview uses copyTelemetry and explicitly permits uncalibrated EST output:
ALLOW_UNCALIBRATED_TARGET_ESTIMATES=true. It requires fresh valid GPS location (age <=2000 ms),
fresh IMU sample (<=500 ms) and current valid width. Missing inputs leave lat/lon empty;
there is no zero-position or car-position fallback. Low IMU accuracy, unsettled servo and
unfinished calibration remain flagged instead of being called calibrated.

The older strict observe/copyTargetEstimate path and some NAV diagnostics still apply
stronger calibration/centering/four-satellite gates. They must not be confused with the
active provisional UART preview. Setting ALLOW_UNCALIBRATED_TARGET_ESTIMATES=false suppresses
preview coordinates while any listed quality flags remain; it does not itself perform calibration.

## TGT wire format

TGT,1,sequence,event,id,people,turn,turn_deg,distance_m,target_lat,target_lon,status,imu_accuracy,flags

There are 14 CSV fields. Indices 9 and 10 are target latitude/longitude in decimal degrees
with six decimals, suitable for receiver-side MGRS conversion when status is EST.

Synthetic example:
TGT,1,7,FIRST_MULTI,1,3,L,25.00,3.00,60.000001,25.000002,EST,0,23

No GPS:
TGT,1,8,UPDATE,1,1,R,40.00,2.50,,,NO_GPS,0,23

Directions: L left, R right, C forward within one degree, U unavailable.
Status: EST, NO_GPS, NO_IMU, NO_RANGE, NO_TARGET, NO_SERVO_MODEL, UNCAL, BAD_GEOMETRY.
IMU accuracy is -1 before a sample, otherwise 0..3.
Flags are additive bits: 1 range uncalibrated; 2 true north uncalibrated;
4 servo model provisional/extrapolated; 8 servo not settled 300 ms; 16 low IMU accuracy.
For example 23=1+2+4+16. The sequence restarts after reboot.
MGRS conversion does not improve the estimate's accuracy.

## Drive relay, operator and motor commands

Drive firmware retains the user's motor/steering pins. Camera newline packets are accepted
only with TGT,1, or legacy GPS_TEST, prefix. A 252-byte buffer accommodates up to 251 payload
bytes plus the terminator. Oversized lines are discarded whole, not truncated. Four complete
packets can queue; a full queue drops the new packet.

The operator sends dir,left_speed,right_speed,steering_angle. Only a valid bounded
four-integer packet refreshes the drive-command timer: direction -1/0/1, speeds 0..255,
steering 0..180. On timeout of 1000 ms the drive code commands stop and center 75.
Target telemetry is never interpreted as an automatic motor command.

The relay sends after a valid drive command, when the operator should be listening,
or with failsafe active when no command stream exists. Minimum telemetry gap is 1000 ms.
TX completion is serviced through available() rather than an explicit blocking
waitPacketSent(); local TX timeout is 2000 ms. It returns to receive afterwards.
The main loop checks failsafe before/after radio service; actual timing during driver
faults has not been measured. The underlying UART library still has synchronous operations.
TX_DONE is local completion, not a receiver acknowledgment.

Change the OPERATOR'S sendInterval from 150 to 400 ms for the longer reply window.
This edit has been specified, not independently verified as flashed to the remote.
The supplied operator sketch used PS4Controller; Bluepad32 was the earlier plan and is
also present as a board/core package in boot logs. A Bluepad32 banner is not proof of
which sketch is running. Keep the existing working PS4 pairing configuration.

GroveLoRaESP32 is the installed ESP32-compatible Seeed UART library. Its templated
RH_RF95<HardwareSerial> differs from generic SPI RadioHead examples. Both UART wires
are needed between drive ESP32 and Grove even when RF application data is one-way:
the driver reads registers/notifications. This does not apply to the camera's TX-only
plain UART cable. RadioHead.h belongs to the radio library, not Python MGRS conversion.

## Receiver-side MGRS and offline demo

tools/gps_to_mgrs.py runs on the COMPUTER. Live input is the operator ESP32 USB serial:
python -m pip install pyserial mgrs
python tools/gps_to_mgrs.py --port COM10

Replace COM10 with the actual current port and close Arduino Serial Monitor first.
The parser accepts TGT and the supplied Finnish receiver prefix/RSSI suffix, preserving
missing coordinate fields and quality. FIRST_MULTI/MULTI gets a multiple-people label;
ordinary updates retain count metadata without another multi announcement.
Legacy TARGET_CONFIRMED, TARGET_GPS and old two/three-column GPS CSV remain supported.

Offline:
python tools/gps_to_mgrs.py --demo
python tools/gps_to_mgrs.py --demo --demo-steps 3 --demo-interval 0
python tools/gps_to_mgrs.py --position 60.0 25.0

Demo produces ten fictional moving-person observations at two-second intervals, all
labelled DEMO. It uses the real TGT parser and MGRS converter, but no serial port, radio
or actual sensor. Simulated IMU=3 and flags=0 are not physical calibration evidence.
The two-second demo interval does not change real camera UPDATE=10 seconds.
The user explicitly selected this computer-only test.

Actual software testing returned 60.0,25.0 -> 35VLG8845553097.
The first fictional demo point 60.000072,25.000054 produced 35VLG8845953105.
Offline modes import mgrs only; pyserial is imported for live serial mode.

## Source layout and commands

Keep all NINE camera files together in firmware/camera_bench:

| File | Role |
| --- | --- |
| camera_bench.ino | Main sensor/camera/servo/UART flow |
| camera_geometry.h | Box validation, association, selection/control helpers |
| person_navigation.h | GPS/IMU/RTC, width model, target estimate/preview |
| person_navigation_config.h | Pins, baud rates, timezone, calibration settings |
| navigation_math.h | Range, angles and local geographic projection |
| rolling_count_peak.h | Rolling 60-second simultaneous-count maximum |
| target_event_gate.h | FIRST/UPDATE/MULTI timing and encounter rearming |
| target_telemetry.h | Compact TGT packet formatting and quality fields |
| stable_target_gate.h | Legacy two-second confirmation gate, not active TGT policy |

Drive: firmware/drive_controller/drive_controller.ino.
Diagnostics: firmware/gps_raw_test and firmware/gps_clock_bench.
Original snapshots under archive/2026-12-07 remain unchanged.
Operator firmware is not a new complete repository sketch; use the existing supplied
PS4 code with the documented receive-window/cast/print corrections.

USB commands, 115200 baud with Newline:
? help; d status; v detailed diagnostics; p 1500 manual forward hold;
p 2200 user-reported left reference; a automatic; s restart search/report encounter;
c 300 width calibration at measured 300 cm; r clear calibration acceptance; t GPS-to-RTC sync.

Width calibration needs five fresh centered full-width frames and 300 ms servo settling.
Calibration changes are RAM-only unless copied into configuration. In the current class,
r marks width calibration false but does not restore focalLengthPx_ to its original default;
reboot restores configured defaults. This behavior was observed in source, not changed here.

## Validation and release boundary

Earlier software checks passed: 51 geometry assertions, 41 navigation assertions,
12 rolling-peak checks and the legacy gate checks. The current event release passed
14 event/servo/bearing assertions, camera/AprilTag-only/drive source checks on both
Arduino-ESP32 4.0.0 (pin LEDC API) and Bluepad32 4.1.0 / Arduino-ESP32 2.0.17 (channel API).
Relevant servo library sources were also checked on both cores.

The latest Python suite has 16 tests, and real CLI demo/manual conversions, invalid
inputs and help were exercised using the installed mgrs package.
Do not interpret these as a hardware/radio test or a complete firmware link.
Full local Arduino CLI packaging was blocked by the known esptool PyInstaller
VCRUNTIME140.dll extraction/permission issue; source checks used actual core/library
headers and compilers. New documentation does not rerun or expand these tests.

GitHub edits do not flash any ESP32. Camera and drive programs must be uploaded
separately in Arduino IDE; select the correct board/USB port and keep the camera's
nine files together. Actual latest flashed versions on all boards are not confirmed.

## Outstanding work and continuation rules

1. Recheck the unresolved BNO085 supply measurement and electrical connections.
2. Complete IMU accuracy/mount sign/offset/true-north/declination calibration.
3. Verify the servo's intermediate angles, direction, usable endpoints and full model.
4. Calibrate width at a measured distance and validate at several distances/poses.
5. Upload/identify camera and drive release versions; apply the remote 400 ms setting.
6. Verify full TGT delivery without truncation and measure radio timing/control behavior.
7. Physically test FIRST/10-second/MULTI/rearm/PEAK60S boundaries and missing-data behavior.
8. Compare estimated target positions with independently measured reference positions.
9. Complete the separate FPV receiver/link work as needed.

Preserve working wiring: vision GPS16/17, servo27, UART TX25 -> drive RX18; do not revert
to drive RX26. Preserve separate controller roles and do not automatically drive toward
target telemetry. Do not convert an unverified heading, a 50-degree observation, advertised
270-degree servo travel or six-decimal coordinates into a claim of calibrated accuracy.
Code/comments/documentation in this repository remain English. User-facing explanations
may be Finnish. Codex helped with architecture, implementation, troubleshooting, GitHub
changes and software checks; physical observations/uploads were performed by the user/team.

## Main references

- [DFRobot HuskyLens](https://wiki.dfrobot.com/sen0305/)
- [Adafruit BNO085 Arduino/SPI guide](https://learn.adafruit.com/adafruit-9-dof-orientation-imu-fusion-breakout-bno085/arduino)
- [Adafruit BNO085 pin definitions](https://learn.adafruit.com/adafruit-9-dof-orientation-imu-fusion-breakout-bno085/pinouts)
- [Seeed Grove LoRa](https://wiki.seeedstudio.com/Grove_LoRa_Radio/)
- [TinyGPSPlus](https://github.com/mikalhart/TinyGPSPlus)
- [RTClib](https://github.com/adafruit/RTClib)
- [OpenCV pinhole camera model](https://docs.opencv.org/4.x/d9/d0c/group__calib3d.html)
- [Python mgrs package](https://pypi.org/project/mgrs/)

## Subsequent project update — 2026-12-12

The team reports winning the Sähköpaja competition with this robot car.

The user also confirms successful operation of the independent analog FPV link:
the camera receives power from the drive ESP32 board's 5 V and GND connections,
and its video was received using FPV goggles. This supersedes the earlier
unverified FPV status and the pending FPV task in this 2026-12-11 record.
Video uses the camera's own 5.8 GHz link; it is not carried by the ESP32 or LoRa.

The main README now has reserved spaces and English captions for an overall
robot photo, the competition certificate and a two-person team photo, plus a
demo-video link. The actual media files and video URL have not yet been added.
This update does not establish completed range, servo-linearity or true-north
calibration.
