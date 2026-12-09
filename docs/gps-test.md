# GPS-only raw-message test

This standalone sketch shows what the GT-U7 sends even when it has no valid position. It now matches the [user-reported working GPS/RTC reference](gps-clock-baseline.md): GPS TXD -> GPIO16 and GPS RXD -> GPIO17. The older `Koordinaatti_MGRS` sketch prints only valid coordinates, so a quiet Serial Monitor there does not distinguish missing UART data from a missing position fix.

## Wiring

Keep the current bench wiring:

| Connection | ESP32 connection |
| --- | --- |
| GT-U7 TXD | GPIO16 |
| GT-U7 RXD | GPIO17 (3.3 V UART logic) |
| GT-U7 GND | Common ESP32 ground |
| GT-U7 supply | Regulated 5 V at the documented carrier's VCC |
| Servo SIG | GPIO27; this test does not drive it |

GPS UART is 9600 baud, 8N1. The test does not send configuration commands to the GPS. The other devices may stay connected for an initial comparison, but their electrical load or interference is still present while powered. This is a software-isolation test, not proof that the supply and antenna are working correctly.

## Open and upload

1. Download and extract the [repository ZIP](https://github.com/einojuhaninurmi/Vision-to-RC-car-Huskylens-/archive/refs/heads/main.zip) into a folder you can find, or copy the raw sketch from GitHub into a new Arduino sketch.
2. Open `firmware/gps_raw_test/gps_raw_test.ino`. When copying the source manually, save it in a folder named `gps_raw_test` with the file named `gps_raw_test.ino`.
3. Select the connected ESP32 board and port, then Verify and Upload. Only the installed ESP32 Arduino core is required; no additional sensor libraries are used by this test.
4. Open Serial Monitor at **115200 baud**. No serial commands are required. The camera, servo, IMU and RTC are not initialized by this sketch.
5. Keep the antenna in the same position for a comparison with the previous sketch. Also test under open sky for about ten minutes with uninterrupted power before drawing conclusions about satellite acquisition.
6. Copy about 20 consecutive lines, including any GGA, GSV and RMC messages. If GSV is not emitted, include the messages that are present rather than changing receiver configuration immediately.

## Read the result

- `GPS: NO UART DATA`: no bytes have reached this sketch. Check GPS power, common ground, TXD -> GPIO16 and 9600 baud.
- `GPS: UART SILENT`: bytes arrived earlier, but none have arrived for at least three seconds.
- Readable NMEA sentences show UART activity. The sketch forwards raw data; it does not validate checksums or infer position validity.
- GGA describes fix status and satellites used. GSV describes satellites in view and their reported signal levels. RMC includes navigation validity, UTC and date when available. See the [u-blox 6 protocol specification](https://content.u-blox.com/sites/default/files/products/documents/u-blox6_ReceiverDescrProtSpec_%28GPS.G6-SW-10018%29_Public.pdf).
- A GSV entry does not by itself establish a valid location; satellite signal fields can be empty.

If acquisition still fails under open sky, compare with only the ESP32 and GPS powered, with wiring changes made while power is off. Check the antenna connector, supply and antenna placement based on the raw log. Loading the raw test replaces the combined camera firmware on that ESP32; reopen and upload `firmware/camera_bench/camera_bench.ino` to resume camera tracking afterwards.

## Validation

The sketch passed source syntax checks with installed Arduino-ESP32 4.0.0 and Bluepad32 4.1.0 / Arduino-ESP32 2.0.17 headers. It uses no LEDC API. Full local firmware packaging remains blocked by the previously observed esptool DLL extraction problem. Upload and physical GPS reception have not been verified by the assistant.
