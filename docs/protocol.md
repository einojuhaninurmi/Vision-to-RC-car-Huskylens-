# Telemetry

The camera sends newline-terminated ASCII to the drive at 115200 baud.
The drive queues complete lines (up to 251 bytes), relays them through LoRa and
resumes reception. The remote prints received payloads over USB at 115200.

## Target packet

```text
TGT,2,sequence,event,id,people,turn,turn_deg,distance_m,target_lat,target_lon,status,imu_accuracy,flags,time,car_lat,car_lon
```

| Field | Meaning |
| --- | --- |
| sequence | Packet counter, restarts on reboot |
| event | FIRST, UPDATE, FIRST_MULTI or MULTI |
| id | Learned class ID, currently 1 |
| people | Simultaneously detected valid ID-1 boxes |
| turn / turn_deg | L, R, C or U; unsigned chassis-relative degrees |
| distance_m | Estimated camera-to-target range |
| target_lat / target_lon | Target estimate in decimal degrees, empty if unavailable |
| status | EST, NO_GPS, NO_IMU, NO_RANGE, NO_TARGET, NO_SERVO_MODEL, UNCAL or BAD_GEOMETRY |
| imu_accuracy | Sensor level 0..3, or -1 before a sample |
| flags | Quality/calibration bitmask below |
| time | ISO 8601 capture time with offset, empty if unavailable |
| car_lat / car_lon | Fresh vehicle GPS, separate from the target estimate |

FIRST is immediate. UPDATE repeats every 10 seconds while detections continue.
FIRST_MULTI combines first detection with a group alert; MULTI is emitted once
if several people appear later. A 1500 ms absence rearms the encounter. One box
supplies geometry; learned ID 1 does not prove individual identity across people.

Flags: 1 = range uncalibrated, 2 = north uncalibrated, 4 = provisional/extrapolated
servo map, 8 = unsettled servo, 16 = low IMU accuracy. These remain in the packet
but are hidden from the normal display.

The Python receiver accepts TGT v1 as well. Its missing time/vehicle fields stay
unknown.

## Idle position

```text
POS,1,time,car_lat,car_lon,status
```

After 30 seconds of successful empty camera frames, POS reports own position,
then repeats every 30 seconds. A counted person resets the timer. Camera errors
or frame gaps over 250 ms restart it. Status is FIX or NO_GPS; a stale fix is
never sent as current. This does not require the IMU or a target.

## Display

Illustrative target output:

```text
14.19.13, TARGET, UPDATE, PEOPLE=1, TURN=23.8 deg left, RANGE=1.49 m, MGRS=35 VLG 88455 53098, NAV=EST
```

Idle output uses POSITION and the vehicle's own grid:

```text
14.19.43, POSITION, MGRS=35 VLG 88455 53097, GPS=FIX
```

Time is HH.MM.SS in the camera's configured time zone. MGRS has five-digit
easting/northing groups. This is grid resolution, not measured position accuracy.
Missing time or coordinates use `-`. No fixed location, fixed heading or
simulated value is substituted into live output.

## Drive commands

```text
direction,left_speed,right_speed,steering_angle
```

Direction is -1, 0 or 1; speeds are 0..255; steering is 0..180. The remote sends
every 400 ms. Only a complete valid command refreshes the drive's one-second
failsafe. Telemetry never becomes a motor command.

The radio link is not authenticated or encrypted. This prototype is intended
for supervised testing, not unattended or safety-critical navigation.
