# Complete camera and drive telemetry setup

Download the whole repository ZIP. Upload the complete firmware/camera_bench folder to the
camera ESP32 and firmware/drive_controller/drive_controller.ino to the vehicle drive ESP32.

The camera folder contains nine files. Keep them together; replacing only the .ino is insufficient.
Camera libraries: HUSKYLENS, TinyGPSPlus, Adafruit BNO08x, Adafruit BusIO,
Adafruit Unified Sensor, RTClib. Drive libraries: ESP32Servo and the already installed
GroveLoRaESP32 (the ESP32-compatible Seeed UART adapter, not the generic SPI RadioHead driver).

## Wiring and radio receive window

- Camera GPIO25 TX -> drive GPIO18 RX, common GND, 115200 baud.
- Camera GPS remains UART2 RX16/TX17 at 9600 baud.
- Camera servo remains GPIO27, 500-2300 us, search 5 us / tracking 10 us.
- HuskyLens and DS3231 remain SDA21/SCL22; RTC auto-sync remains UTC+2.
- BNO085 remains SCK18/MISO19/MOSI23/CS13/INT32/RST33 on the CAMERA board.
  VIN/P0/P1 use 3V3, GND is common. Drive GPIO18 is a different electrical pin.
- Drive Grove radio remains UART2 RX16/TX17, 57600 baud, 433.0 MHz.
  Drive motor and steering assignments are preserved from the user's supplied code.

On the OPERATOR'S PS4/LoRa ESP32, change the existing command interval:

~~~cpp
const unsigned long sendInterval = 400;
~~~

Its previous 150 ms cycle leaves too short a receive window for the longer target packet.
Both radios retain BW125, SF7, CR4/5, preamble 8. This does not make reception simultaneous
with transmission; the drive replies immediately after a valid operator command, then listens.

If the pasted operator sketch still contains the original cast typos, use:

~~~cpp
Serial.write(buf, len);
rf95.send(reinterpret_cast<uint8_t*>(txBuffer), strlen(txBuffer));
Serial.printf("Sent: %s\n", txBuffer);
~~~

The drive relay accepts TGT and legacy GPS_TEST lines up to 251 bytes, drops oversized whole
lines, queues up to four packets and does not truncate coordinates. It checks the one-second
drive failsafe in its loop while a telemetry transmission is pending; only valid four-number
operator commands refresh that timer. Target turn advice is not applied to the motors.

## Detection policy

- FIRST: first visible learned-ID-1 person, without waiting two seconds.
- FIRST_MULTI: the first visible frame already contains several people; send one combined packet.
- MULTI: one additional alert when several people first appear during an existing encounter.
- UPDATE: one selected target's current information every 10 seconds while detections continue.
- MULTI/FIRST_MULTI is announced once per encounter. Count changes do not retrigger it.
- Brief missed frames do not spam first reports. Absence for 1500 ms rearms the encounter.
- Camera failures/empty frames never produce periodic target packets.
- No separate end-of-track packet or repeated no-target heartbeat is sent.

The periodic UPDATE still carries the current count as metadata. Only FIRST_MULTI/MULTI is
a new multi-person announcement. One box supplies the turn/range/coordinates; detected
ID 1 is a learned class, so this is not guaranteed individual identity across crossings.
Live count and rolling PEAK60S remain on USB. MGRS is computed by the receiving computer.

## Coordinates and calibration

The user reported 1500 us = straight forward, 2200 us = 90 degrees left.
The firmware uses those pairs; right is positive and left negative.
Interpolation is provisional, and pulses outside that pair extrapolate the model.
The target turn is camera pan plus the target box's pixel-angle offset, relative to the chassis.

BNO085 now produces fresh SPI samples, but reported accuracy is 0/3 and true-north
sign/offset/declination have not been verified. Range uses 0.45 m width and 250 px focal
length until c <cm> calibration. Therefore preview coordinates are EST, never a calibrated fix.
Missing/stale GPS or IMU, clipped width, and invalid geometry leave lat/lon empty.
There is no zero-position or car-position fallback substituted for the target.

ALLOW_UNCALIBRATED_TARGET_ESTIMATES=true explicitly enables this provisional preview.
Set it false to require the reported calibration/quality flags to clear before coordinates.
Keep the camera approximately level; the range projection is a short-distance approximation.
The earlier reported 2.5 V supply reading has not been resolved by the fresh SPI log:
recheck VIN against the specified supply before relying on long-run stability.

See target-reports.md for every packet field, flags and MGRS parsing.

## First check

Open camera USB Serial Monitor at 115200. Present learned ID 1.
Expect UART TX: TGT,... once, then at ten-second intervals while visible.
On drive USB expect CAM RX: TGT,... and a local TX_DONE.
Actual delivery is verified on the operator's receiver, which prints the TGT line.
For MGRS close its Serial Monitor and run:

~~~text
python tools/gps_to_mgrs.py --port COM10
~~~

Replace COM10 with the operator ESP32's current port.
The script labels the result MGRS_EST and preserves missing-coordinate status and quality flags.
Source checks pass on Arduino-ESP32 4.0.0 and Bluepad32/Arduino-ESP32 2.0.17.
Full local firmware packaging remains subject to the known esptool DLL extraction issue;
the new combined telemetry/relay still needs an end-to-end hardware test.

## Computer-only MGRS demo

To test the converter before a GPS fix or without connecting any ESP32:

~~~powershell
python tools/gps_to_mgrs.py --demo
~~~

A fictional moving target produces ten labelled DEMO positions. To convert your own single
test position, use --position LAT LON, for example --position 60.0 25.0.
These modes require mgrs but do not open serial ports or send radio/motor commands.
