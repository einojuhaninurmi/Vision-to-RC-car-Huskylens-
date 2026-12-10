# Target events over camera UART and vehicle LoRa

Use full-camera-uart.md to install both complete firmwares and leave the operator's
400 ms radio receive window. The camera sends only event-driven newline-terminated
ASCII packets on TX25; drive RX18 receives at 115200 baud and relays the complete payload
at 433.0 MHz. Camera has no LoRa module. CR/LF are framing and are removed from RF payload.

## Packet version 1

~~~text
TGT,1,sequence,event,id,people,turn,turn_deg,distance_m,target_lat,target_lon,status,imu_accuracy,flags
~~~

Example with synthetic coordinates:

~~~text
TGT,1,7,FIRST_MULTI,1,3,L,25.00,3.00,60.000001,25.000002,EST,0,23
~~~

| Index | Meaning |
| --- | --- |
| 0-1 | TGT and protocol version 1 |
| 2 | Camera sequence number; restarts after reboot |
| 3 | FIRST, FIRST_MULTI, MULTI or UPDATE |
| 4 | Learned class ID, currently 1 |
| 5 | Simultaneously detected valid ID-1 boxes |
| 6 | L = left, R = right, C = within one degree of forward, U = unavailable |
| 7 | Unsigned chassis-relative turn angle in degrees |
| 8 | Estimated distance from camera to the selected target, meters |
| 9-10 | Estimated target latitude/longitude, decimal degrees; empty when unavailable |
| 11 | EST, NO_GPS, NO_IMU, NO_RANGE, NO_TARGET, NO_SERVO_MODEL, UNCAL or BAD_GEOMETRY |
| 12 | BNO085 reported accuracy 0..3, or -1 before a sample |
| 13 | Quality/calibration bitmask below |

A packet without GPS can still provide the useful relative turn and width range:

~~~text
TGT,1,8,UPDATE,1,1,R,40.00,2.50,,,NO_GPS,0,23
~~~

Convert fields 9 and 10 to MGRS only when status is EST and both are present.
Keep the estimate label: six decimal places do not establish sub-meter accuracy.

## Quality flags

| Bit value | Meaning |
| --- | --- |
| 1 | Width/range model not calibrated |
| 2 | True-north chassis heading not calibrated |
| 4 | Servo yaw mapping provisional or outside measured pulse pair |
| 8 | Servo command has not settled for 300 ms |
| 16 | IMU reported accuracy below the navigation threshold |

Flags combine by addition/bitwise OR. 23 = 1+2+4+16.
Missing GPS/IMU never produces fabricated target coordinates even with preview enabled.
The provisional heading uses configured HEADING_SIGN=-1, mount offset 0 and declination 0;
these assumptions must be measured before treating the estimate as a true-north solution.
The provisional servo model uses user-reported 1500 us -> 0 degrees and 2200 us -> -90 degrees.

## Timing

FIRST is immediate. If several people are present at first detection, FIRST_MULTI replaces it;
two packets are not emitted for that frame. MULTI is emitted once if the count later becomes
greater than one. UPDATE repeats every 10000 ms from the last event, only on a valid visible
camera frame. The count remains metadata on updates; it is not another MULTI announcement.
An encounter ends after 1500 ms without any ID-1 detections, rearming FIRST and MULTI.
Small/association-rejected boxes can produce a counted event with NO_TARGET and empty
geometry instead of borrowing another person's old coordinates.

This supersedes the earlier two-second TARGET_CONFIRMED emission rule.
The Python tool still reads legacy records, but active camera firmware emits TGT only.

## Receiver

The drive forwards camera text without changing fields and does not interpret it as a motor
command. The operator prints received bytes with Serial.write(buf, len).
tools/gps_to_mgrs.py accepts raw TGT lines and the supplied Finnish receiver prefix/RSSI suffix,
shows one selected target, prints a separate MULTIPLE PEOPLE label only for multi events,
and converts available estimated coordinates with the existing mgrs package.
No motor command is generated from target telemetry.

## Test conversion without an ESP32

The computer can simulate a single moving person and pass its fictional TGT packets through
the same parser and actual MGRS converter. No COM port or pyserial is used in this mode:

~~~powershell
python tools/gps_to_mgrs.py --demo
~~~

Ten positions are printed at two-second intervals, labelled DEMO, with people=1 and changing
latitude/longitude, turn, range and MGRS_EST. The first is FIRST; subsequent records are UPDATE.
The nominal origin 60 N / 25 E is an arbitrary test point, not measured vehicle/person data.
IMU quality and other fields in these packets are simulated. The two-second demo interval
does not change the camera firmware's ten-second reporting interval.
Ctrl+C stops the demo. Optional --demo-steps and --demo-interval control its duration.

For one manually supplied coordinate:

~~~powershell
python tools/gps_to_mgrs.py --position 60.0 25.0
~~~

Offline modes require the mgrs package only. Existing live operation remains:

~~~powershell
python tools/gps_to_mgrs.py --port COM10
~~~

These offline tests verify conversion and formatting, not the physical camera/UART/LoRa link.
