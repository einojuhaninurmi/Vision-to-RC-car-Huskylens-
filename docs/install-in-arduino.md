# Install the updated camera sketch

## Files and folder

Extract the complete project ZIP into a permanent writable folder. Keep these three files together:

```text
firmware/
  camera_bench/
    camera_bench.ino
    camera_geometry.h
    stable_target_gate.h
```

Open `camera_bench.ino` in Arduino IDE. The header should also appear as a tab. All three files are required for the default camera build; the `.ino` includes both headers using local includes.

For the optional BNO085/GPS person mode, download the **entire** `firmware/camera_bench` folder, including its three additional navigation headers. Keep `ENABLE_PERSON_GEOLOCATION` at `0` for the present camera test. The mode/pin/calibration changes for setting it to `1` are described in [navigation-wiring.md](navigation-wiring.md).

If copying the files manually, create a folder named `camera_bench`, place all three files in it, and then open `camera_bench.ino`. Use the complete updated files rather than inserting the whole sketch into the middle of the previous code. The source inspected in Arduino IDE was `sketch_dec7b.ino`; it is preserved in the archive.

## Arduino IDE

1. Select **ESP32 Dev Module** from the installed ESP32 board package. The inspected package is Arduino-ESP32 `2.0.17`.
2. Select **Tools > Port > COM10**, if it is still the port belonging to the attached ESP32. COM10 was the USB serial port observed during setup; unplugging/reconnecting may change it.
3. Use **Verify** first, then **Upload** when verification succeeds. The existing camera sketch will be replaced on the board, and startup will command `1500 us` followed by the configured search behavior.
4. Open Serial Monitor at **115200 baud** with **Newline** or **Both NL & CR** selected. The previous window used **Carriage Return** alone; change that setting because the command reader processes a command at a newline.
5. Show the learned AprilTag ID 1 and check tracking in both directions. Once centered, the servo holds its pulse command. Remove the tag for more than five seconds and check that it stays still; bring the tag back into view to resume tracking. Send `s` with a newline if you explicitly want to restart search.

The tracking command increment is `3 us`, the search increment is `2 us`, and the pulse window remains `1300-1700 us`. Active centering stops within +/-15 px; after settling, it resumes only beyond +/-22 px. Automatic search ends at the first acquisition and does not restart on target loss. The servo model and mechanical travel still need checking against those values.

## Distance calibration

Keep the same tag centered and fully visible at a measured 100 cm. Let the displayed height settle, then send:

```text
c 100
```

The program will report the calibration and start displaying `range_cm`. Use your actual measured distance in the command if it differs from 100 cm. `r` clears calibration and `?` prints help. Calibration is lost on reset. See [distance-estimation.md](distance-estimation.md) for the calculation and its limitations.

## Verification status

The actual source and the shared mathematical calculations passed the checks documented in [camera-bench.md](camera-bench.md#validation). A complete CLI firmware build was blocked by the local esptool DLL extraction permission error. The IDE automation attempt was denied approval, so no updated firmware was uploaded by the assistant. An Arduino IDE Verify/Upload result and a physical bench result are still needed.
