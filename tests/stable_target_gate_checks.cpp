#include "../firmware/camera_bench/stable_target_gate.h"

constexpr bool exactTwoSeconds() {
  StableTargetGate gate;
  for (uint32_t time = 0; time < 2000; time += 40) {
    if (gate.observe(time, 1)) return false;
  }
  return gate.observe(2000, 1);
}
constexpr bool missingFrameRestartsConfirmation() {
  StableTargetGate gate;
  for (uint32_t time = 0; time <= 1000; time += 40) gate.observe(time, 1);
  gate.missing();
  for (uint32_t time = 1200; time < 3200; time += 40) {
    if (gate.observe(time, 1)) return false;
  }
  return gate.observe(3200, 1);
}
constexpr bool longUnobservedGapCannotConfirm() {
  StableTargetGate gate;
  gate.observe(0, 1);
  if (gate.observe(2000, 1)) return false;
  for (uint32_t time = 2040; time < 4000; time += 40) {
    if (gate.observe(time, 1)) return false;
  }
  return gate.observe(4000, 1);
}
constexpr bool changedIdRestartsConfirmation() {
  StableTargetGate gate;
  for (uint32_t time = 0; time <= 1800; time += 40) gate.observe(time, 1);
  for (uint32_t time = 1840; time < 3840; time += 40) {
    if (gate.observe(time, 2)) return false;
  }
  return gate.observe(3840, 2);
}
constexpr bool onlyOneReportPerTrack() {
  StableTargetGate gate;
  for (uint32_t time = 0; time <= 2000; time += 40) gate.observe(time, 1);
  gate.markReported();
  gate.missing();
  for (uint32_t time = 2200; time <= 6000; time += 40) {
    if (gate.observe(time, 1)) return false;
  }
  gate.reset();
  for (uint32_t time = 6040; time < 8040; time += 40) {
    if (gate.observe(time, 1)) return false;
  }
  return gate.observe(8040, 1);
}
constexpr bool fixCanBecomeReadyAfterConfirmation() {
  StableTargetGate gate;
  for (uint32_t time = 0; time <= 2400; time += 40) gate.observe(time, 1);
  if (!gate.ready(2400) || gate.reported()) return false;
  gate.markReported();
  return !gate.ready(2400);
}
constexpr bool staleConfirmationCannotBeConsumed() {
  StableTargetGate gate;
  for (uint32_t time = 0; time <= 2000; time += 40) gate.observe(time, 1);
  return gate.ready(2250) && !gate.ready(2251);
}
constexpr bool millisRolloverWorks() {
  StableTargetGate gate;
  const uint32_t start = 0xfffffc00U;
  for (uint32_t elapsed = 0; elapsed < 2000; elapsed += 40) {
    if (gate.observe(start + elapsed, 1)) return false;
  }
  return gate.observe(start + 2000, 1);
}
static_assert(exactTwoSeconds(), "Wait two continuous seconds before reporting");
static_assert(missingFrameRestartsConfirmation(), "Missing detection restarts the timer");
static_assert(longUnobservedGapCannotConfirm(), "Sparse observations do not count as continuous");
static_assert(changedIdRestartsConfirmation(), "Do not combine time from different learned IDs");
static_assert(onlyOneReportPerTrack(), "Do not flood repeated reports; explicit reset rearms");
static_assert(fixCanBecomeReadyAfterConfirmation(), "Wait for a valid fix without losing confirmation");
static_assert(staleConfirmationCannotBeConsumed(), "Do not use a stale last camera observation");
static_assert(millisRolloverWorks(), "Unsigned timer comparisons must survive millis rollover");
