#ifndef ESP32_ROBOT_CAR_ROLLING_COUNT_PEAK_H
#define ESP32_ROBOT_CAR_ROLLING_COUNT_PEAK_H

#include <deque>
#include <stdint.h>

#if __cplusplus >= 201402L
#define COUNT_PEAK_CONSTEXPR14 constexpr
#else
#define COUNT_PEAK_CONSTEXPR14
#endif

namespace camera {

struct CountSample {
  int count;
  uint32_t at;
  constexpr CountSample(int value = 0, uint32_t observedAt = 0) : count(value), at(observedAt) {}
};

namespace count_peak_detail {

// Expire at exactly windowMs. Unsigned subtraction also handles millis() rollover.
template <typename History>
COUNT_PEAK_CONSTEXPR14 void expire(History& history, uint32_t now, uint32_t windowMs) {
  while (!history.empty() && uint32_t(now - history.front().at) >= windowMs) {
    history.pop_front();
  }
}

template <typename History>
COUNT_PEAK_CONSTEXPR14 void observe(History& history, int count, uint32_t now,
                                  uint32_t windowMs) {
  expire(history, now, windowMs);
  if (count < 0) {
    return;  // Unavailable frames are not observations of zero people.
  }
  // An equal or larger, newer value outlives every smaller/equal value behind it.
  while (!history.empty() && history.back().count <= count) {
    history.pop_back();
  }
  history.push_back(CountSample(count, now));
}

template <typename History>
COUNT_PEAK_CONSTEXPR14 int maximum(History& history, uint32_t now, uint32_t windowMs) {
  expire(history, now, windowMs);
  return history.empty() ? -1 : history.front().count;
}

}  // namespace count_peak_detail

// Monotonic queue: retain only observations that can still become the window maximum.
// RAM only; no fixed person-count cap, delays, or flash writes.
class RollingCountPeak {
 public:
  explicit RollingCountPeak(uint32_t windowMs = 60000) : windowMs_(windowMs) {}

  void observe(int count, uint32_t now) {
    count_peak_detail::observe(samples_, count, now, windowMs_);
  }

  // -1 means no successful camera observation remains inside the window.
  int maximum(uint32_t now) {
    return count_peak_detail::maximum(samples_, now, windowMs_);
  }

 private:
  std::deque<CountSample> samples_;
  uint32_t windowMs_;
};

}  // namespace camera

#undef COUNT_PEAK_CONSTEXPR14
#endif
