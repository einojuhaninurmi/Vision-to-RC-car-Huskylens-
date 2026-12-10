# Project guidance

- Write code comments, serial messages, and documentation in English.
- Read `README.md`, `docs/camera-bench.md`, and the active `.ino` before changing camera behavior.
- Use `firmware/camera_bench/camera_bench.ino` as the active camera test. Keep its folder name and sketch name identical for Arduino IDE.
- Preserve the source snapshot under `archive/2026-12-07/` unchanged. Record meaningful changes in `CHANGELOG.md`.
- Keep camera bench work focused. Do not put L298N drive-motor outputs in the camera/navigation sketch. Use separate remote and drive firmwares as those milestones are reached.
- Read `docs/system-architecture.md` before radio or inter-board integration. Preserve the user-reported working bench route: vision GPIO25 TX -> drive GPIO18 RX, common GND, 115200 baud. Vision has no LoRa module; the drive board owns the radio relay. Reverse UART remains unconnected. The repository now includes the drive relay adapted from the user's source; the existing operator sketch needs the documented 400 ms receive window.
- Preserve the narrower working pulse range until the servo model, documented pulse limits, and mechanical clearances have been established. Do not infer a 270-degree pulse mapping from the advertised travel alone.
- Use the user-reported working GPS UART2 pins RX16/TX17 at 9600 baud. GPIO27 remains servo-only. The combined firmware now uses vision UART1 TX25 without RX; drive RX18 supersedes the earlier RX26 proposal. Preserve the TGT v1 framing, validity flags and first/10-second/multi-once policy.
- Preserve GPS -> I2C -> RTC startup order. RTC stores GPS time plus configured `RTC_UTC_OFFSET_HOURS` (+2 by default); GPS diagnostics remain UTC. Keep camera processing free of the reference sketch's one-second delay.
- Keep search and tracking steps separate: `stepUs` controls search; `followStepUs` controls tracking.
- Retain the Arduino-ESP32 2.x/3.x LEDC branches. State which branch was actually compiled.
- Distinguish source-file observations, user-reported hardware results, compile results, and physical verification.
- Compile the affected sketch when tooling is available. Report hardware behavior as unverified until there is an observed bench result.
- Follow `.editorconfig` and `.clang-format`; use two-space indentation and clear configuration comments.

- Preserve provisional EST labels and missing-coordinate fields. Do not mark the unfinished true-north, servo-linearity or range calibration complete from fresh SPI samples alone.
