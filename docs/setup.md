# Setup

## Arduino

Use ESP32-WROOM DevKit boards. Download the whole repository so sketch headers
stay beside their `.ino` files.

| Board | Board package | Libraries |
| --- | --- | --- |
| Camera | Arduino-ESP32 2.x or 3.x/4.x | HUSKYLENS, TinyGPSPlus, RTClib, Adafruit BNO08x, Adafruit BusIO, Adafruit Unified Sensor |
| Drive | Arduino-ESP32 2.x or 3.x/4.x | Bundled GroveLoRaESP32 |
| Remote | Bluepad32 ESP32 board package | Bundled GroveLoRaESP32; Bluepad32 is included in its board package |

Camera and drive source checks cover Arduino-ESP32 4.0.0 and the Arduino-ESP32
2.0.17 core included in Bluepad32 4.1.0. Build the remote with Bluepad32 4.1.0
and select an ESP32-WROOM board. See [Bluepad32 setup](https://bluepad32.readthedocs.io/en/latest/plat_arduino/).

Copy `libraries/GroveLoRaESP32` into your Arduino sketchbook's `libraries`
directory and restart Arduino IDE. Replace an older installation of the same name
with this bundled copy. This is the Grove UART driver; the generic
SPI RadioHead library is a different interface.

Upload these folders to their matching boards:

- `firmware/camera_bench`: keep all eight source files together.
- `firmware/drive_controller`: keep the sketch and `drive_commands.h` together.
- `firmware/remote_controller`: the Bluepad32 PS4/LoRa remote.

The remote pairs over Bluetooth without a hard-coded host address. Put the
DualShock 4 into pairing mode with Share + PS and wait for connection.
Disconnected or stale controller input sends stop commands. The drive board
also stops after one second without a valid drive command.

Both radios use 433.0 MHz, BW125, SF7, CR4/5 and preamble 8. The remote sends
commands every 400 ms and listens between transmissions. Keep these settings
matched.

## Camera

Set HuskyLens to I2C and Object Recognition. Learn the person class as ID 1 and
enable Learn Multiple for simultaneous detections. See [calibration](calibration.md)
before using target coordinates.

The default camera motion is 500–2300 us, search steps of 5 us and tracking steps
of 10 us at nominal 40 ms intervals. Sweep endpoints pause for one second before
reversing. Verify the servo's limits and mechanical clearance for the actual unit.

## Computer

Install Python 3.9 or newer. From the repository directory:

```powershell
py -m pip install -r tools/requirements.txt
py tools/gps_to_mgrs.py --port COM6
```

Choose the remote ESP32's port, not the camera or drive board. Close other serial
programs using that port. USB baud is 115200.

```powershell
py tools/gps_to_mgrs.py --demo
py tools/gps_to_mgrs.py --position 60.0 25.0
```

Demo mode uses fictional data and is labelled DEMO. Live mode only converts
coordinates received from the car. Unknown capture time stays unknown.

## Troubleshooting

| Symptom | Check |
| --- | --- |
| Car does not move | Drive USB at 115200: look for radio/PWM initialization errors or FAILSAFE. Check radio TX -> RX16 and RX -> TX17 on both radio boards. |
| Radio starts but no control | Match frequency/modem settings, verify both UART wires and pair the PS4 controller with the remote. |
| Camera data does not arrive | Camera TX25 -> drive RX18, common ground, updated camera/drive/remote sketches. |
| GPS has no fix | Test under open sky with the antenna connected. Check raw NMEA using `firmware/gps_raw_test`. |
| Target has no MGRS | Read NAV: GPS, IMU, target width or calibration may be unavailable. A missing target coordinate is never replaced with the car's position. |
| Serial port is busy | Close Arduino Serial Monitor and other applications using it. |
| IMU missing | Check SPI, soldered joints, supply, P0/P1 high at power-on and reset the sensor. |
