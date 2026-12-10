#ifndef ROBOT_TARGET_TELEMETRY_H
#define ROBOT_TARGET_TELEMETRY_H
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include "navigation_math.h"
#include "target_event_gate.h"

namespace target {
// Flags: 1=range uncalibrated, 2=true north uncalibrated, 4=servo model provisional
// or extrapolated, 8=servo unsettled, 16=IMU accuracy below the navigation threshold.
struct Estimate {
  double turnDeg = NAN;
  double distanceM = NAN;
  double latitude = NAN;
  double longitude = NAN;
  int imuAccuracy = -1;
  unsigned flags = 0;
  const char* status = "NO_TARGET";
};

inline int formatPacket(char* output, size_t capacity, uint32_t sequence, Event event,
                        int id, int people, const Estimate& estimate) {
  char turn[20] = "", distance[20] = "", latitude[24] = "", longitude[24] = "";
  char direction = 'U';
  if (navigation::finite(estimate.turnDeg)) {
    direction = estimate.turnDeg < -1.0 ? 'L' : estimate.turnDeg > 1.0 ? 'R' : 'C';
    snprintf(turn, sizeof(turn), "%.2f",
             direction == 'C' ? 0.0 : navigation::absolute(estimate.turnDeg));
  }
  if (navigation::finite(estimate.distanceM) && estimate.distanceM > 0) {
    snprintf(distance, sizeof(distance), "%.2f", estimate.distanceM);
  }
  if (navigation::finite(estimate.latitude) && navigation::finite(estimate.longitude)) {
    snprintf(latitude, sizeof(latitude), "%.6f", estimate.latitude);
    snprintf(longitude, sizeof(longitude), "%.6f", estimate.longitude);
  }
  const int count = snprintf(output, capacity,
      "TGT,1,%lu,%s,%d,%d,%c,%s,%s,%s,%s,%s,%d,%u",
      static_cast<unsigned long>(sequence), eventName(event), id, people, direction,
      turn, distance, latitude, longitude, estimate.status, estimate.imuAccuracy, estimate.flags);
  return count > 0 && static_cast<size_t>(count) < capacity && count <= 251 ? count : 0;
}
}  // namespace target
#endif
