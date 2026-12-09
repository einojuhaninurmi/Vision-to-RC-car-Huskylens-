# Multiple people: count the frame and follow one target

## Camera setup

Use the current combined `camera_bench` sketch with `ENABLE_PERSON_GEOLOCATION = 1`. Its camera algorithm remains **Object Recognition**.

On HuskyLens, open Object Recognition settings, turn **Learn Multiple** on, then Save & Return. Keep the **person** class learned as **ID 1**. The manufacturer explains that Object Recognition groups the same type together; an ID here is not a unique person's identity. See [DFRobot's Object Recognition guide](https://wiki.dfrobot.com/sen0305/docs/22637).

If another class occupies ID 1, this firmware cannot infer that its boxes are people. Other learned IDs and unlearned ID-0 boxes are not counted as people.

## What appears in Serial Monitor

At 115200 baud/Newline, the normal two-second panel includes:

```text
PEOPLE : 3 detected boxes | learned ID 1
```

This example means the latest successful camera frame contained three valid ID-1 boxes. It is not a running total across a servo sweep, and it does not prove that every physical person is detected. Tiny valid boxes are counted even when below the existing minimum size for servo tracking. Width and range remain available only for the selected box under the existing range-validity rules.

Send `d` for another panel. Counts are camera-frame data, independent of GPS/IMU readiness.

- A fresh frame with no matching boxes shows **0**.
- A camera communication failure or frame older than 250 ms shows **unavailable**.
- Mode 0 retains AprilTag recognition and labels the same ID-1 box counter **TAGS**.

## How one target is selected

The existing selection policy is retained:

1. Without a lock, choose the largest eligible ID-1 box.
2. While locked, prefer the closest position/size-compatible box, even if a different box is larger. Count other detections as well.
3. In the default continuous-search mode, if the selected track disappears or no longer matches, release its association and acquire an eligible box on the next successful frame. The earlier hold mode retains its existing spatial-lock timeout.
4. New acquisition keeps the existing filter and two-second confirmation resets. Only one selected box commands the servo or supplies range/target coordinates.

Position/size matching is a continuity heuristic. Two people crossing or occluding each other can still cause an identity switch. The firmware does not assign individual person IDs or perform face recognition.

The 500-2300 us trial range, 5 us search, 10 us tracking, endpoint reversal, last-tracking-direction memory, GPS/RTC/BNO handling and `TARGET_CONFIRMED` record format are retained. The count is displayed over USB Serial; no LoRa transport is added.

## Physical test

1. Update `firmware/camera_bench/camera_bench.ino` and upload with the existing five headers alongside it.
2. Configure HuskyLens as above. Use good lighting and two or three well-separated people in view.
3. Check how many person/ID-1 boxes HuskyLens itself reports and compare the `PEOPLE` line. The code counts returned boxes; it cannot create detections absent from the camera output.
4. Keep the selected person visible while another moves closer or becomes larger. Confirm that selection stays spatially consistent.
5. Remove the selected person while another remains; verify reacquisition.
6. Remove everyone; a successful empty frame should show 0. If camera communication is lost, the displayed count should become unavailable while the existing servo hold-on-error behavior remains.

## Validation

Combined and camera-only source syntax passed using actual Arduino-ESP32 4.0.0 (LEDC pin API) and Bluepad32 4.1.0 / Arduino-ESP32 2.0.17 (LEDC channel API). Nine one-off compile-time mock-camera scenarios exercised the actual production selector/freshness function bodies, including small detections, lock retention and unavailable-versus-zero handling. Full local linking remains blocked by the previously observed esptool DLL extraction issue. Physical multi-person results are not yet verified.
