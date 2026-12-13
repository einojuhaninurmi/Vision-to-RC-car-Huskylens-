# Changelog

## 2026-12-13

- Simplified documentation and removed obsolete snapshots and machine-specific records.
- Standardized live output to clock time, target event, person count, turn, range, MGRS and navigation status.
- Added the Grove UART radio dependency and a Bluepad32 PS4 remote sketch.
- Separated drive motor and steering PWM timers and bounded radio UART reads.
- Kept target reporting at first detection and 10-second updates; own position uses a 30-second idle interval.
