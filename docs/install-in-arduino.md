# Install the combined camera and sensor sketch

Download and extract the complete project ZIP into a permanent writable folder. Keep **all nine files** together. This update adds `rolling_count_peak.h`; replacing only the `.ino` is not sufficient:

```text
firmware/camera_bench/
  camera_bench.ino
  camera_geometry.h
  target_event_gate.h
  target_telemetry.h
  stable_target_gate.h
  rolling_count_peak.h
  navigation_math.h
  person_navigation.h
  person_navigation_config.h
```

Open `camera_bench.ino` in Arduino IDE. Replace the old files as a complete set. Do not paste the whole program inside an older sketch.

1. Install **HUSKYLENS**, **TinyGPSPlus**, **Adafruit BNO08x**, **Adafruit BusIO**, **Adafruit Unified Sensor**, and **RTClib by Adafruit** in Library Manager.
2. Select **ESP32 Dev Module** from the ESP32 board package. The latest source check used Arduino-ESP32 **4.0.0**. Separate LEDC branches for 2.x and >=3 remain in the sketch.
3. Select the actual USB port. COM10 was observed earlier; it can change.
4. Follow [sensor-bench.md](sensor-bench.md) for wiring: servo **GPIO27**, GPS TXD to **GPIO16**, GPS RXD to **GPIO17**, BNO085 SPI, HuskyLens direct I2C and RTC through the shield I2C port.
5. Use **Verify**, then **Upload**. Startup commands 1500 us and begins the configured initial search once the camera is ready. Keep the mechanics clear.
6. Open Serial Monitor at **115200 baud** with **Newline** or **Both NL & CR**. Carriage Return alone does not submit commands.
7. The default `ENABLE_PERSON_GEOLOCATION = 1` selects **Object Recognition, learned ID 1**, with live GPS/IMU/RTC status. Teach the intended target in that algorithm. Set the flag to 0 only for the earlier AprilTag-only bench.

Use `?` for help. `p 1500` holds the servo; `a` resumes automatic movement; `d` prints sensor status. A compact status block appears every two seconds without a visible target; `v` enables detailed raw diagnostics. The DS3231 now sets itself once per boot when fresh GPS position and valid UTC become available, storing UTC plus the configured **2-hour** offset; `t` repeats that synchronization manually. This does not depend on BNO085 or target detection.

The requested test uses 10 us tracking increments and 5 us search increments, within the newly selected 500-2300 us trial window. With `continuousSearchTest = true`, it scans whenever ID 1 is missing and follows when visible. `p <us>` pauses automatic movement; `a` resumes it. Send `c 300` at a measured 3 m to calibrate the width model. The active target preview can emit EST coordinates with uncalibrated geometry, explicitly flagged; missing GPS/IMU leaves coordinates empty. Separate measured calibration is still required for trustworthy true-north positioning.

The complete [bench guide](sensor-bench.md) explains what each status means and the required test order. Source syntax passed for both modes with real core/library headers. Full CLI firmware generation remains blocked by local esptool DLL extraction; an Arduino IDE Verify/Upload and physical result are still needed.

For UART events and the updated drive relay, follow [the complete installation](full-camera-uart.md), including the operator's 400 ms receive window.
