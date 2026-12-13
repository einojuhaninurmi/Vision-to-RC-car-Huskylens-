#include "../firmware/camera_bench/target_event_gate.h"
#include "../firmware/camera_bench/navigation_math.h"
using target::Event;
using target::EventGate;
constexpr bool timing() {
  EventGate gate;
  if (gate.observe(0, true, 1) != Event::First) return false;
  for (uint32_t t = 40; t < 10000; t += 40)
    if (gate.observe(t, true, 1) != Event::None) return false;
  return gate.observe(10000, true, 1) == Event::Update;
}
constexpr bool multiFirst() {
  EventGate gate;
  if (gate.observe(100, true, 3) != Event::FirstMulti) return false;
  return gate.observe(140, true, 4) == Event::None;
}
constexpr bool multiLater() {
  EventGate gate;
  if (gate.observe(100, true, 1) != Event::First) return false;
  if (gate.observe(200, true, 2) != Event::Multi) return false;
  if (gate.observe(240, true, 1) != Event::None) return false;
  return gate.observe(280, true, 2) == Event::None;
}
constexpr bool dropout() {
  EventGate gate;
  gate.observe(100, true, 1);
  gate.missing(500);
  return gate.observe(900, true, 1) == Event::None;
}
constexpr bool absence() {
  EventGate gate;
  gate.observe(100, true, 2);
  gate.missing(1600);
  return gate.observe(1640, true, 2) == Event::FirstMulti;
}
constexpr bool noInvisibleUpdates() {
  EventGate gate;
  gate.observe(100, true, 1);
  return gate.observe(10100, false, 0) == Event::None &&
         gate.observe(10140, true, 1) == Event::First;
}
constexpr bool rollover() {
  EventGate gate;
  gate.observe(0xfffffff0u, true, 1);
  if (gate.observe(20, true, 2) != Event::Multi) return false;
  return gate.observe(60, true, 2) == Event::None;
}
constexpr bool timerRestartsOnMulti() {
  EventGate gate;
  gate.observe(0, true, 1);
  for (uint32_t t = 40; t < 1000; t += 40) gate.observe(t, true, 1);
  if (gate.observe(1000, true, 2) != Event::Multi) return false;
  for (uint32_t t = 1040; t < 11000; t += 40)
    if (gate.observe(t, true, 2) != Event::None) return false;
  return gate.observe(11000, true, 2) == Event::Update;
}
constexpr bool zeroCount() {
  EventGate gate;
  return gate.observe(0, true, 0) == Event::None && !gate.active();
}
constexpr bool explicitReset() {
  EventGate gate;
  gate.observe(100, true, 1);
  gate.reset();
  return gate.observe(140, true, 1) == Event::First;
}
static_assert(timing(), "First immediately; updates at ten seconds");
static_assert(multiFirst(), "First frame with several people emits only one packet");
static_assert(multiLater(), "Only one multi alert per encounter, despite count flicker");
static_assert(dropout(), "Short camera dropout must not spam FIRST");
static_assert(absence(), "Sustained absence rearms first and multi events");
static_assert(noInvisibleUpdates(), "No timer reports while the camera has no target");
static_assert(rollover(), "Millis wraparound");
static_assert(timerRestartsOnMulti(), "One event per frame; multi restarts the update interval");
static_assert(zeroCount(), "Zero cannot begin an encounter");
static_assert(explicitReset(), "Explicit search reset rearms first report");
static_assert(navigation::servoYaw(1500, 1500, 0, 2200, -90) == 0, "Forward");
static_assert(navigation::servoYaw(2200, 1500, 0, 2200, -90) == -90, "Left");
static_assert(navigation::servoYaw(800, 1500, 0, 2200, -90) == 90, "Right extrapolation");
static_assert(navigation::targetBearing(0, -90, 0) == 270, "Left of north is west");

constexpr bool idleInterval() {
  target::IdlePositionGate gate;
  if (gate.observe(100, true)) return false;
  for (uint32_t t = 140; t < 30100; t += 40)
    if (gate.observe(t, true)) return false;
  if (!gate.observe(30100, true)) return false;
  for (uint32_t t = 30140; t < 60100; t += 40)
    if (gate.observe(t, true)) return false;
  return gate.observe(60100, true);
}
constexpr bool idleResetsOnPerson() {
  target::IdlePositionGate gate;
  for (uint32_t t = 0; t <= 1000; t += 40) gate.observe(t, true);
  if (gate.observe(1040, false)) return false;
  if (gate.observe(1080, true)) return false;
  for (uint32_t t = 1120; t < 31080; t += 40)
    if (gate.observe(t, true)) return false;
  return gate.observe(31080, true);
}
constexpr bool idleCameraFailure() {
  target::IdlePositionGate gate;
  gate.observe(0, true);
  gate.observe(200, true);
  if (gate.observe(500, true)) return false;  // A stale frame gap restarts the timer.
  for (uint32_t t = 540; t < 30500; t += 40)
    if (gate.observe(t, true)) return false;
  if (!gate.observe(30500, true)) return false;
  gate.reset();
  return !gate.observe(30540, true);
}
constexpr bool idleRollover() {
  target::IdlePositionGate gate;
  const uint32_t start = 0xfffff000u;
  gate.observe(start, true);
  for (uint32_t elapsed = 40; elapsed < 30000; elapsed += 40)
    if (gate.observe(uint32_t(start + elapsed), true)) return false;
  return gate.observe(uint32_t(start + 30000), true);
}
static_assert(idleInterval(), "Empty frames report own position at 30 s, then every 30 s");
static_assert(idleResetsOnPerson(), "Any counted person cancels the idle countdown");
static_assert(idleCameraFailure(), "Camera failure/gaps are not a measured zero-person interval");
static_assert(idleRollover(), "Idle position schedule survives millis rollover");
