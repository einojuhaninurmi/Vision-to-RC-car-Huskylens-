# Original sketch snapshot - 2026-12-07

[`sketch_dec7b/sketch_dec7b.ino`](sketch_dec7b/sketch_dec7b.ino) is an unmodified copy of the current AprilTag sketch found during setup. Preserve it as the inspection baseline.

## Provenance

```text
Source:
C:\Users\einoj\AppData\Local\Temp\.arduinoIDE-unsaved2026117-12400-1tzuot5.v3xh\sketch_dec7b\sketch_dec7b.ino

Source last modified: 2026-12-07 16:31:17 local time
Source size: 3220 bytes

SHA-256 (source and snapshot):
957C5CF9FBB30BBBD14E85C95D8B728DD800FBD4D87699F1BB8F2B533C9E5D34
```

The source lives in an Arduino IDE unsaved temporary workspace. The snapshot was copied before any working-code changes and verified against the source with SHA-256.

## Findings

- `followDirection` is already `-1`.
- `followStepUs` is declared as `3`, but the tracking expression uses `stepUs = 2`.
- `minPulseUs = 500`, `maxPulseUs = 2000`, and `centerPulseUs = 1500`.
- The sketch selects `ALGORITHM_TAG_RECOGNITION` and requests blocks for learned ID 1.

The working sketch is [`../../firmware/camera_bench/camera_bench.ino`](../../firmware/camera_bench/camera_bench.ino). Its narrower pulse range and independent tracking step are documented in the [changelog](../../CHANGELOG.md). The Finnish comments and messages in this archived source are retained exactly for provenance; the active sketch and project documentation are in English.

## Working sketch before box-tracking changes

[`camera_bench_before_box_tracking/camera_bench_before_box_tracking.ino`](camera_bench_before_box_tracking/camera_bench_before_box_tracking.ino) preserves the English working sketch from initial project setup, before single-box association, smoothing, and range estimation were added. It already uses `1300-1700 us` and a `3 us` tracking step.

```text
SHA-256:
3F2475C201E76C50297692ACFE099E2BF4BCA8D0C3DFADBFD12B4F8E645781D7
```
