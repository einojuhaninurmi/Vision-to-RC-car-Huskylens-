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

struct VehicleState {
  char timestamp[32] = "";  // ISO 8601 with explicit configured UTC offset; empty if unknown.
  double latitude = NAN;
  double longitude = NAN;
};

inline bool hasVehiclePosition(const VehicleState& vehicle) {
  return navigation::finite(vehicle.latitude) && navigation::finite(vehicle.longitude) &&
         vehicle.latitude >= -90 && vehicle.latitude <= 90 &&
         vehicle.longitude >= -180 && vehicle.longitude <= 180;
}

inline bool formatTimestamp(char* output, size_t capacity, int year, int month, int day,
                            int hour, int minute, int second, int utcOffsetHours) {
  if (capacity == 0) return false;
  output[0] = '\0';
  if (!navigation::validUtcCalendar(year, month, day, hour, minute, second) ||
      utcOffsetHours < -12 || utcOffsetHours > 14) return false;
  const int count = snprintf(output, capacity, "%04d-%02d-%02dT%02d:%02d:%02d%c%02d:00",
      year, month, day, hour, minute, second, utcOffsetHours < 0 ? '-' : '+',
      utcOffsetHours < 0 ? -utcOffsetHours : utcOffsetHours);
  if (count <= 0 || static_cast<size_t>(count) >= capacity) {
    output[0] = '\0';
    return false;
  }
  return true;
}

inline void vehicleCoordinates(const VehicleState& vehicle, char* latitude, size_t latCapacity,
                               char* longitude, size_t lonCapacity) {
  latitude[0] = longitude[0] = '\0';
  if (!hasVehiclePosition(vehicle)) return;
  snprintf(latitude, latCapacity, "%.6f", vehicle.latitude);
  snprintf(longitude, lonCapacity, "%.6f", vehicle.longitude);
}

// Version 2 preserves the v1 target fields and appends capture time and vehicle coordinates.
inline int formatEventPacket(char* output, size_t capacity, uint32_t sequence, Event event,
                             int id, int people, const Estimate& estimate,
                             const VehicleState& vehicle) {
  char original[192], latitude[24], longitude[24];
  if (!formatPacket(original, sizeof(original), sequence, event, id, people, estimate)) return 0;
  vehicleCoordinates(vehicle, latitude, sizeof(latitude), longitude, sizeof(longitude));
  const int count = snprintf(output, capacity, "TGT,2,%s,%s,%s,%s", original + 6,
                              vehicle.timestamp, latitude, longitude);
  return count > 0 && static_cast<size_t>(count) < capacity && count <= 251 ? count : 0;
}

inline int formatPositionPacket(char* output, size_t capacity, const VehicleState& vehicle) {
  char latitude[24], longitude[24];
  vehicleCoordinates(vehicle, latitude, sizeof(latitude), longitude, sizeof(longitude));
  const int count = snprintf(output, capacity, "POS,1,%s,%s,%s,%s", vehicle.timestamp,
                              latitude, longitude, hasVehiclePosition(vehicle) ? "FIX" : "NO_GPS");
  return count > 0 && static_cast<size_t>(count) < capacity && count <= 251 ? count : 0;
}
}  // namespace target
#endif
