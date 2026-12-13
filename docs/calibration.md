# Calibration

## Range

The person range estimate uses smoothed box width:

```text
distance_m = real_width_m * focal_length_px / box_width_px
```

Defaults are 0.45 m width and 250 px focal length. These are starting values.
A learned person's box is not a fixed physical width across people, poses and
clothing, so the estimate has limits even after calibration.

Center a fully visible target at a measured distance. In camera Serial Monitor
(115200, newline), send `c 300` for a 300 cm reference. The camera needs five
fresh centered measurements and 300 ms of servo settling. This calibration is
held in RAM; store measured constants in `person_navigation_config.h` to keep them
after restart.

## Camera yaw

The current reference points are:

| Pulse | Camera yaw relative to the chassis |
| --- | --- |
| 1500 us | Forward, 0 degrees |
| 2200 us | Left, -90 degrees |

Right is positive. Other angles use interpolation; the remaining travel range
needs measurement. Do not treat the advertised 270-degree travel as a calibrated
pulse-to-angle map. Keep the 500–2300 us window within the actual servo's limits.

## Heading and target position

Mount the BNO085 with +Y forward, +X right and +Z up. Verify its raw yaw and
direction while rotating the chassis toward known north/east/south/west headings.
Measure the mounting offset and magnetic declination before marking true-north
calibration complete. Motors, steel and nearby electronics can disturb heading.

The target bearing combines chassis heading, camera yaw and pixel offset.
The current pixel approximation uses a 320 px image and 60-degree horizontal FOV.
The GPS projection treats the width-derived range as horizontal distance, so
keep the camera approximately level.

Set measured constants and calibration flags in
`firmware/camera_bench/person_navigation_config.h`.
The default preview allows provisional estimates labelled EST. Set
`ALLOW_UNCALIBRATED_TARGET_ESTIMATES = false` to require calibration flags to clear.
Fresh GPS and IMU samples are still required in either mode.

## Clock

DS3231 synchronization uses fresh GPS calendar/time. The fixed offset defaults
to UTC+2; set `RTC_UTC_OFFSET_HOURS` to 3 for summer time. There is no automatic
daylight-saving adjustment. Printed clock time comes from the measurement, not
the computer's receive time.

## Camera commands

| Command | Action |
| --- | --- |
| `?` | Help |
| `p 1500` | Manual camera hold at the chosen pulse |
| `a` | Resume automatic search/tracking |
| `s` | Restart search from the current position |
| `c 300` | Calibrate range at 300 cm |
| `r` | Clear RAM range calibration |
| `t` | Synchronize RTC from fresh GPS |
| `d` | Current status |
| `v` | Toggle detailed diagnostics |

Search steps are 5 us; tracking steps are 10 us. Centering stops inside +/-15 px
and resumes beyond +/-22 px. On loss, search continues in the last tracking
direction and reverses at the endpoints. Position commands do not measure actual
servo motion.
