# Project guidance

- Write code comments, serial messages, and documentation in English.
- Read `README.md`, `docs/camera-bench.md`, and the active `.ino` before changing camera behavior.
- Use `firmware/camera_bench/camera_bench.ino` as the active camera test. Keep its folder name and sketch name identical for Arduino IDE.
- Preserve the source snapshot under `archive/2026-12-07/` unchanged. Record meaningful changes in `CHANGELOG.md`.
- Keep camera bench work focused. Add transmitter and vehicle integration only as their milestones are reached.
- Preserve the narrower working pulse range until the servo model, documented pulse limits, and mechanical clearances have been established. Do not infer a 270-degree pulse mapping from the advertised travel alone.
- Keep search and tracking steps separate: `stepUs` controls search; `followStepUs` controls tracking.
- Retain the Arduino-ESP32 2.x/3.x LEDC branches. State which branch was actually compiled.
- Distinguish source-file observations, user-reported hardware results, compile results, and physical verification.
- Compile the affected sketch when tooling is available. Report hardware behavior as unverified until there is an observed bench result.
- Follow `.editorconfig` and `.clang-format`; use two-space indentation and clear configuration comments.
