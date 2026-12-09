# Multiple people: count the frame and follow one target

## Camera setup

Use the current combined `camera_bench` sketch with `ENABLE_PERSON_GEOLOCATION = 1`. Its camera algorithm remains **Object Recognition**.

On HuskyLens, open Object Recognition settings, turn **Learn Multiple** on, then Save & Return. Keep the **person** class learned as **ID 1**. The manufacturer explains that Object Recognition groups the same type together; an ID here is not a unique person's identity. See [DFRobot's Object Recognition guide](https://wiki.dfrobot.com/sen0305/docs/22637).

If another class occupies ID 1, this firmware cannot infer that its boxes are people. Other learned IDs and unlearned ID-0 boxes are not counted as people.

## What appears in Serial Monitor

At 115200 baud/Newline, the normal two-second panel includes:

```text
PEOPLE : 1 detected boxes | learned ID 1
PEAK60S: 3 detected boxes | max simultaneous / last 60 s
```

This example means the latest successful frame contains one valid ID-1 box, while an earlier frame within the last minute contained three. It is not a running total across a servo sweep, and it does not prove that every physical person is detected. Tiny valid boxes are counted even when below the existing minimum size for servo tracking. Width and range remain available only for the selected box under the existing range-validity rules.

Send `d` for another panel. Counts are camera-frame data, independent of GPS/IMU readiness.

- A fresh frame with no matching boxes shows **0**.
- A camera communication failure or frame older than 250 ms shows **unavailable**.
- Mode 0 retains AprilTag recognition and labels the same ID-1 box counter **TAGS**.

## Rolling one-minute peak

The live count and peak are separate. Every successful camera response adds one simultaneous count to a **60,000 ms rolling window**; counts from different frames are never summed.

- A frame with 3 people followed by frames with 1 shows live 1 / peak 3 until that last observation of 3 reaches 60 seconds.
- Seeing 3 again refreshes its age. Seeing only 1 does not refresh the old 3.
- When 3 expires, an observation of 2 still inside the window becomes the peak. The history is not reset in fixed one-minute blocks.
- A valid empty frame is an observation of 0. If no successful observation remains in the window, the peak shows unavailable instead.
- Camera communication loss immediately makes the live count unavailable but does not erase the recent peak. It still expires normally.
- The history is RAM only and clears on ESP32 reboot. Restarting search with `s` does not clear it.
- Expiration uses `millis()`, independent of GPS/RTC time, and introduces no waiting delay. The normal two-second panel refresh or `d` updates the display.

The monotonic queue stores only observations that can still become the maximum. Equal/newer highs replace older dominated entries; no hard person-count limit is added.

## How one target is selected

The existing selection policy is retained:

1. Without a lock, choose the largest eligible ID-1 box.
2. While locked, prefer the closest position/size-compatible box, even if a different box is larger. Count other detections as well.
3. In the default continuous-search mode, if the selected track disappears or no longer matches, release its association and acquire an eligible box on the next successful frame. The earlier hold mode retains its existing spatial-lock timeout.
4. New acquisition keeps the existing filter and two-second confirmation resets. Only one selected box commands the servo or supplies range/target coordinates.

Position/size matching is a continuity heuristic. Two people crossing or occluding each other can still cause an identity switch. The firmware does not assign individual person IDs or perform face recognition.

The 500-2300 us trial range, 5 us search, 10 us tracking, endpoint reversal, last-tracking-direction memory, GPS/RTC/BNO handling and `TARGET_CONFIRMED` record format are retained. The count is displayed over USB Serial; no LoRa transport is added.

## Physical test

1. Update the whole `firmware/camera_bench` folder: the `.ino` and all six headers, including the new `rolling_count_peak.h`. Then upload.
2. Configure HuskyLens as above. Use good lighting and two or three well-separated people in view.
3. Check how many person/ID-1 boxes HuskyLens itself reports and compare the `PEOPLE` line. The code counts returned boxes; it cannot create detections absent from the camera output.
4. Keep the selected person visible while another moves closer or becomes larger. Confirm that selection stays spatially consistent.
5. Remove the selected person while another remains; verify reacquisition.
6. Remove everyone; a successful empty frame should show 0. If camera communication is lost, the displayed count should become unavailable while the existing servo hold-on-error behavior remains.
7. For the new peak, show three boxes, then only one. Verify live 1 / peak 3. After 60 seconds since the last frame containing 3, the peak should fall to the highest remaining observation in the window. An equal high seen again restarts that observation's age.

## Validation

Combined and camera-only source syntax passed using actual Arduino-ESP32 4.0.0 (LEDC pin API) and Bluepad32 4.1.0 / Arduino-ESP32 2.0.17 (LEDC channel API). Nine one-off compile-time mock-camera scenarios exercised the actual production selector/freshness function bodies, including small detections, lock retention and unavailable-versus-zero handling. Full local linking remains blocked by the previously observed esptool DLL extraction issue. The user reports the live count working. The rolling-peak behavior still needs its own physical test.

The production rolling-window algorithms also passed 12 C++14 compile-time tests, including exact 60-second expiry, equal-peak refresh, lower-count fallback, missing-versus-zero data, long gaps, timer rollover and two 160-step comparisons against an independent full-history scan. See [test commands](../tests/README.md).
