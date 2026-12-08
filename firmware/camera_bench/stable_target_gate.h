#ifndef ESP32_ROBOT_CAR_STABLE_TARGET_GATE_H
#define ESP32_ROBOT_CAR_STABLE_TARGET_GATE_H

#include <stdint.h>

// C++14 tests evaluate the real state machine at compile time. Older Arduino
// C++11 builds use the identical method bodies as ordinary runtime functions.
#if __cplusplus >= 201402L
#define CAMERA_CONSTEXPR14 constexpr
#else
#define CAMERA_CONSTEXPR14
#endif

class StableTargetGate {
 public:
  constexpr StableTargetGate(uint32_t confirmationMs = 2000, uint32_t maximumGapMs = 250)
      : confirmationMs_(confirmationMs), maximumGapMs_(maximumGapMs) {}

  CAMERA_CONSTEXPR14 void reset() {
    observing_ = reported_ = false;
    id_ = 0;
    firstSeenAt_ = lastSeenAt_ = 0;
  }

  // A missed frame breaks confirmation, but cannot repeat an already reported track.
  CAMERA_CONSTEXPR14 void missing() { observing_ = false; }

  CAMERA_CONSTEXPR14 bool observe(uint32_t now, int id) {
    if (id <= 0) {
      missing();
      return false;
    }
    if (id_ != 0 && id != id_) {
      reset();
    }
    if (!observing_ || uint32_t(now - lastSeenAt_) > maximumGapMs_) {
      firstSeenAt_ = now;
    }
    id_ = id;
    lastSeenAt_ = now;
    observing_ = true;
    return ready(now);
  }

  constexpr uint32_t continuousMs(uint32_t now) const {
    return observing_ && uint32_t(now - lastSeenAt_) <= maximumGapMs_
               ? uint32_t(now - firstSeenAt_) : 0;
  }
  constexpr bool ready(uint32_t now) const {
    return observing_ && !reported_ && uint32_t(now - lastSeenAt_) <= maximumGapMs_ &&
           uint32_t(now - firstSeenAt_) >= confirmationMs_;
  }
  constexpr bool reported() const { return reported_; }
  CAMERA_CONSTEXPR14 void markReported() { reported_ = true; }

 private:
  uint32_t confirmationMs_, maximumGapMs_;
  uint32_t firstSeenAt_ = 0, lastSeenAt_ = 0;
  int id_ = 0;
  bool observing_ = false, reported_ = false;
};

#undef CAMERA_CONSTEXPR14
#endif
