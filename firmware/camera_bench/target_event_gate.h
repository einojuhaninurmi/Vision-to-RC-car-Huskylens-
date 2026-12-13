#ifndef ROBOT_TARGET_EVENT_GATE_H
#define ROBOT_TARGET_EVENT_GATE_H
#include <stdint.h>

#if __cplusplus >= 201402L
#define TARGET_CONSTEXPR14 constexpr
#else
#define TARGET_CONSTEXPR14
#endif

namespace target {
enum class Event { None, First, FirstMulti, Update, Multi };
constexpr const char* eventName(Event event) {
  return event == Event::First ? "FIRST" :
         event == Event::FirstMulti ? "FIRST_MULTI" :
         event == Event::Update ? "UPDATE" :
         event == Event::Multi ? "MULTI" : "NONE";
}

// An encounter ends only after a sustained absence, not one missing camera frame.
class EventGate {
 public:
  constexpr EventGate(uint32_t intervalMs = 10000, uint32_t absenceMs = 1500)
      : interval_(intervalMs), absence_(absenceMs), lastSeen_(0), lastSent_(0),
        active_(false), multiAnnounced_(false) {}

  TARGET_CONSTEXPR14 Event observe(uint32_t now, bool visible, int people) {
    if (active_ && uint32_t(now - lastSeen_) >= absence_) reset();
    if (!visible || people <= 0) return Event::None;
    lastSeen_ = now;
    if (!active_) {
      active_ = true;
      multiAnnounced_ = people > 1;
      lastSent_ = now;
      return people > 1 ? Event::FirstMulti : Event::First;
    }
    if (people > 1 && !multiAnnounced_) {
      multiAnnounced_ = true;
      lastSent_ = now;
      return Event::Multi;
    }
    if (uint32_t(now - lastSent_) >= interval_) {
      lastSent_ = now;
      return Event::Update;
    }
    return Event::None;
  }

  TARGET_CONSTEXPR14 void missing(uint32_t now) { observe(now, false, 0); }
  TARGET_CONSTEXPR14 void reset() { active_ = false; multiAnnounced_ = false; }
  constexpr bool active() const { return active_; }

 private:
  uint32_t interval_, absence_, lastSeen_, lastSent_;
  bool active_, multiAnnounced_;
};

// Only successful empty camera frames count toward an idle position report.
class IdlePositionGate {
 public:
  constexpr IdlePositionGate(uint32_t intervalMs = 30000, uint32_t maxFrameGapMs = 250)
      : interval_(intervalMs), maxGap_(maxFrameGapMs), startedAt_(0), lastFrameAt_(0),
        waiting_(false) {}

  TARGET_CONSTEXPR14 bool observe(uint32_t now, bool emptyFrame) {
    if (!emptyFrame) {
      reset();
      return false;
    }
    if (!waiting_ || uint32_t(now - lastFrameAt_) > maxGap_) {
      waiting_ = true;
      startedAt_ = lastFrameAt_ = now;
      return false;
    }
    lastFrameAt_ = now;
    if (uint32_t(now - startedAt_) < interval_) return false;
    startedAt_ = now;
    return true;
  }

  TARGET_CONSTEXPR14 void reset() { waiting_ = false; }

 private:
  uint32_t interval_, maxGap_, startedAt_, lastFrameAt_;
  bool waiting_;
};
}  // namespace target
#undef TARGET_CONSTEXPR14
#endif
