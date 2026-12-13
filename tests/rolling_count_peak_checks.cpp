#include "../firmware/camera_bench/rolling_count_peak.h"

// Literal queue adapter lets C++14 evaluate the production window algorithms.
// It implements storage only; the maximum/expiry logic comes from the real header.
struct FixedHistory {
  camera::CountSample values[16] = {};
  unsigned head = 0, size = 0;
  bool overflowed = false;
  constexpr bool empty() const { return size == 0; }
  constexpr camera::CountSample& front() { return values[head]; }
  constexpr camera::CountSample& back() { return values[(head + size - 1) % 16]; }
  constexpr void pop_front() { head = (head + 1) % 16; --size; }
  constexpr void pop_back() { --size; }
  constexpr void push_back(const camera::CountSample& value) {
    if (size == 16) {
      overflowed = true;
      return;
    }
    values[(head + size) % 16] = value;
    ++size;
  }
};

using camera::count_peak_detail::maximum;
using camera::count_peak_detail::observe;
constexpr uint32_t windowMs = 60000;

constexpr bool emptyIsUnavailable() {
  FixedHistory h;
  return maximum(h, 0, windowMs) == -1;
}
constexpr bool firstFrameIsImmediate() {
  FixedHistory h;
  observe(h, 3, 100, windowMs);
  return maximum(h, 100, windowMs) == 3 && maximum(h, 60099, windowMs) == 3 &&
         maximum(h, 60100, windowMs) == -1;
}
constexpr bool lowerCountDoesNotExtendOldPeak() {
  FixedHistory h;
  observe(h, 3, 0, windowMs);
  observe(h, 1, 59000, windowMs);
  return maximum(h, 59999, windowMs) == 3 && maximum(h, 60000, windowMs) == 1;
}
constexpr bool equalPeakRefreshesItsLastObservation() {
  FixedHistory h;
  observe(h, 3, 0, windowMs);
  observe(h, 3, 30000, windowMs);
  return maximum(h, 89999, windowMs) == 3 && maximum(h, 90000, windowMs) == -1;
}
constexpr bool newerLargerValueOutlivesDominatedSamples() {
  FixedHistory h;
  observe(h, 5, 0, windowMs);
  observe(h, 2, 1000, windowMs);
  observe(h, 4, 2000, windowMs);
  return maximum(h, 59999, windowMs) == 5 && maximum(h, 60000, windowMs) == 4 &&
         maximum(h, 62000, windowMs) == -1;
}
constexpr bool expiresToNextHighestStillInWindow() {
  FixedHistory h;
  observe(h, 3, 0, windowMs);
  observe(h, 2, 10000, windowMs);
  observe(h, 1, 20000, windowMs);
  return maximum(h, 60000, windowMs) == 2 && maximum(h, 70000, windowMs) == 1 &&
         maximum(h, 80000, windowMs) == -1;
}
constexpr bool measuredZeroDiffersFromNoHistory() {
  FixedHistory h;
  observe(h, 3, 0, windowMs);
  observe(h, 0, 59000, windowMs);
  return maximum(h, 60000, windowMs) == 0 && maximum(h, 119000, windowMs) == -1;
}
constexpr bool missingFramesDoNotReplacePeakWithZero() {
  FixedHistory h;
  observe(h, 3, 0, windowMs);
  observe(h, -1, 59000, windowMs);
  return maximum(h, 59999, windowMs) == 3 && maximum(h, 60000, windowMs) == -1;
}
constexpr bool aLongGapExpiresBeforeNewData() {
  FixedHistory h;
  observe(h, 9, 0, windowMs);
  observe(h, 1, 120000, windowMs);
  return maximum(h, 120000, windowMs) == 1;
}
constexpr bool timerRolloverKeepsExactExpiry() {
  FixedHistory h;
  const uint32_t start = UINT32_MAX - 1000;
  observe(h, 4, start, windowMs);
  observe(h, 2, uint32_t(start + 30000), windowMs);
  return maximum(h, uint32_t(start + 59999), windowMs) == 4 &&
         maximum(h, uint32_t(start + 60000), windowMs) == 2 &&
         maximum(h, uint32_t(start + 90000), windowMs) == -1;
}

// Independent brute-force reference over a deterministic stream with missing frames.
constexpr bool agreesWithFullWindowScan(uint32_t start) {
  FixedHistory h;
  camera::CountSample reference[160] = {};
  for (unsigned i = 0; i < 160; ++i) {
    const uint32_t now = uint32_t(start + i * 1100U);
    const int count = i % 5 == 1 ? -1 : int((i * 7U + 3U) % 11U);
    reference[i] = camera::CountSample(count, now);
    if (count >= 0) {
      observe(h, count, now, windowMs);
    }
    int expected = -1;
    for (unsigned j = 0; j <= i; ++j) {
      if (reference[j].count >= 0 && uint32_t(now - reference[j].at) < windowMs &&
          reference[j].count > expected) {
        expected = reference[j].count;
      }
    }
    if (h.overflowed || maximum(h, now, windowMs) != expected) {
      return false;
    }
  }
  return maximum(h, uint32_t(start + 159U * 1100U + windowMs), windowMs) == -1;
}

static_assert(emptyIsUnavailable(), "No observations means unavailable");
static_assert(firstFrameIsImmediate(), "First peak appears immediately and expires at 60 s");
static_assert(lowerCountDoesNotExtendOldPeak(), "Lower current counts do not extend an old high");
static_assert(equalPeakRefreshesItsLastObservation(), "An equal peak refreshes its age");
static_assert(newerLargerValueOutlivesDominatedSamples(), "Discard only dominated older values");
static_assert(expiresToNextHighestStillInWindow(), "Fall back to the remaining window maximum");
static_assert(measuredZeroDiffersFromNoHistory(), "Zero is a valid observation, not missing data");
static_assert(missingFramesDoNotReplacePeakWithZero(), "Missing camera data does not fake zero");
static_assert(aLongGapExpiresBeforeNewData(), "Old history expires before a later new sample");
static_assert(timerRolloverKeepsExactExpiry(), "Window expiry survives millis rollover");
static_assert(agreesWithFullWindowScan(0), "Match a brute-force rolling-window reference");
static_assert(agreesWithFullWindowScan(UINT32_MAX - 50000),
              "Match the rolling-window reference across timer rollover");
