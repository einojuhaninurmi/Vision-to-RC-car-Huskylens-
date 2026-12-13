#ifndef ESP32_ROBOT_CAR_CAMERA_GEOMETRY_H
#define ESP32_ROBOT_CAR_CAMERA_GEOMETRY_H

#include <float.h>

namespace camera {

struct Box {
  int id;
  int x;
  int y;
  int width;
  int height;

  constexpr Box(int idValue = 0, int xValue = 0, int yValue = 0, int widthValue = 0,
                int heightValue = 0)
      : id(idValue), x(xValue), y(yValue), width(widthValue), height(heightValue) {}
};

constexpr float left(const Box& box) { return box.x - box.width * 0.5f; }
constexpr float right(const Box& box) { return box.x + box.width * 0.5f; }
constexpr float top(const Box& box) { return box.y - box.height * 0.5f; }
constexpr float bottom(const Box& box) { return box.y + box.height * 0.5f; }
constexpr int area(const Box& box) { return box.width * box.height; }

constexpr bool valid(const Box& box, int minimumSizePx) {
  return box.id > 0 && box.x >= 0 && box.x < 320 && box.y >= 0 && box.y < 240 &&
         box.width >= minimumSizePx && box.width <= 320 && box.height >= minimumSizePx &&
         box.height <= 240;
}

// Border-touching boxes may be truncated, so do not use them for range estimates.
constexpr bool fullyVisible(const Box& box) {
  return left(box) > 2.0f && right(box) < 318.0f && top(box) > 2.0f && bottom(box) < 238.0f;
}

constexpr int centerDistanceSquared(const Box& first, const Box& second) {
  return (first.x - second.x) * (first.x - second.x) +
         (first.y - second.y) * (first.y - second.y);
}

// Learned IDs are not unique instance IDs. Position/size gating reduces accidental switches.
constexpr bool canAssociate(const Box& candidate, const Box& previous, int maxJumpPx) {
  return candidate.id == previous.id &&
         centerDistanceSquared(candidate, previous) <= maxJumpPx * maxJumpPx &&
         candidate.width * 2 >= previous.width && candidate.width <= previous.width * 2 &&
         candidate.height * 2 >= previous.height && candidate.height <= previous.height * 2;
}

// Acquire the largest box; once locked, prefer the closest compatible box instead.
constexpr int selectionScore(const Box& box, bool locked, const Box& previous) {
  return locked ? centerDistanceSquared(box, previous) : -area(box);
}

constexpr float smooth(float previous, float sample, float alpha) {
  return previous + alpha * (sample - previous);
}

constexpr int clampPulse(int pulse, int minimum, int maximum) {
  return pulse < minimum ? minimum : (pulse > maximum ? maximum : pulse);
}

// Hysteresis: settle inside the stop band; reject small jitter until the resume band is crossed.
constexpr bool shouldCorrect(float errorPx, bool correcting, int stopBandPx, int resumeBandPx) {
  return errorPx > (correcting ? stopBandPx : resumeBandPx) ||
         errorPx < -(correcting ? stopBandPx : resumeBandPx);
}

// This is a fixed pulse increment, not a proportional speed or degrees-per-second value.
constexpr int trackingPulse(int currentPulse, float errorPx, int deadbandPx, int direction,
                            int incrementUs, int minimum, int maximum) {
  return clampPulse(currentPulse + (errorPx > deadbandPx
                                       ? direction * incrementUs
                                       : (errorPx < -deadbandPx ? -direction * incrementUs : 0)),
                    minimum, maximum);
}

constexpr bool positiveFinite(float value) { return value > 0.0f && value <= FLT_MAX; }

// Pinhole approximation for the SAME physical target and unchanged viewing geometry.
// A zero result means unavailable; no fabricated default distance is used.
constexpr float estimateRange(float referenceDistance, float referenceHeightPx, float heightPx) {
  return positiveFinite(referenceDistance) && positiveFinite(referenceHeightPx) &&
                 positiveFinite(heightPx)
             ? referenceDistance * (referenceHeightPx / heightPx)
             : 0.0f;
}

}  // namespace camera

#endif  // ESP32_ROBOT_CAR_CAMERA_GEOMETRY_H
