# Bounding-box distance estimation

This document describes the earlier **AprilTag/height-reference mode** (`ENABLE_PERSON_GEOLOCATION = 0`). The current default combined mode uses Object Recognition ID 1 and **width only**, with its own moving average and calibration described in [navigation-wiring.md](navigation-wiring.md).

## What the camera measures

HuskyLens supplies a box center, width, and height in pixels. The sketch derives its left, right, top, bottom, and area. Pan centering uses the horizontal box center; box area is reported for diagnostics.

In this earlier mode, the active algorithm is **AprilTag recognition for learned ID 1**. It does not detect a person's body. If the person carries the tag, the reported range refers approximately to that tag, with any offset from the person left unmodeled. DFRobot documents this mode in its [Tag Recognition guide](https://wiki.dfrobot.com/sen0305/docs/22646).

## Calibration in Serial Monitor

1. Use the same physical tag that will be tracked. Keep it facing the camera, centered, and fully inside the image.
2. Measure the camera-to-tag distance in centimeters. For example, place it at **100 cm**.
3. Allow the size reading to settle. Calibration requires at least five consecutive valid, fully visible, centered updates.
4. Open Serial Monitor at **115200 baud**, select a newline line ending, and send:

   ```text
   c 100
   ```

5. The sketch stores the measured distance and current filtered box height. Check `range_cm` at a second measured distance and record the error.
6. Use `r` to clear calibration or `?` to show command help.

Calibration is kept in **RAM** and is lost on reset. To reuse a measured reference across restarts, enter its distance and pixel height in `referenceDistanceCm` and `referenceBoxHeightPx` in the sketch. Both default to zero, so the program does not invent a distance before calibration. Recalibrate after changing the tag, image scale, camera optics, or target type.

## Calculation

For a fixed physical target in comparable viewing geometry, apparent image height is approximately inversely proportional to depth. The implementation uses:

```text
estimated_distance_cm = reference_distance_cm * reference_box_height_px / filtered_box_height_px
```

For example, a tag that was 80 pixels tall at 100 cm gives an estimate of 200 cm when its height becomes 40 pixels. These are illustrative values, not measurements from this hardware. This relation follows the [pinhole projection model described by OpenCV](https://docs.opencv.org/4.x/d9/d0c/group__calib3d.html).

`relative_range` uses the first fully visible box height of the current target lock as its reference. `1.00x` means the same approximate range as that reference; `2.00x` means about twice as far. It is available without a centimeter calibration and resets on a new lock.

## Filtering and unavailable measurements

- Height is smoothed with an exponential moving average: `filteredHeight += 0.25 * (height - filteredHeight)`.
- A box touching a two-pixel image-edge margin is treated as possibly clipped. Its range is marked unavailable, and it cannot be used for calibration.
- Missing, invalid, tiny, and I2C-failed measurements do not produce fresh range values. Calibration requires a visible measurement no older than 250 ms.
- After target loss, the sketch holds position indefinitely and reports `HOLD` without a stale distance. The five-second timer releases the spatial association gate only; it does not restart scanning.
- Height is used directly for inverse-scale range. Pixel area is not treated as linearly proportional to distance.

Tag tilt, perspective, lens distortion, changing detection boxes, and filter lag affect this estimate. A person-sized box would also vary with pose, cropping, and which body region the detector encloses. Keep these limitations visible when evaluating later person tracking. The output is a bench estimate and currently drives no motors or distance-control loop.
