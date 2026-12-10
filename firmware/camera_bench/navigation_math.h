#ifndef ESP32_ROBOT_CAR_NAVIGATION_MATH_H
#define ESP32_ROBOT_CAR_NAVIGATION_MATH_H

#include <float.h>
#include <math.h>

namespace navigation {

// NMEA parsers can mark empty calendar fields valid; reject them before display or RTC sync.
constexpr bool validUtcCalendar(int year, int month, int day, int hour, int minute, int second) {
  return year >= 2020 && year <= 2099 && month >= 1 && month <= 12 && day >= 1 &&
         day <= (month == 2 ? (year % 4 == 0 ? 29 : 28) :
                 (month == 4 || month == 6 || month == 9 || month == 11 ? 30 : 31)) &&
         hour >= 0 && hour < 24 && minute >= 0 && minute < 60 && second >= 0 && second < 60;
}

constexpr double pi = 3.14159265358979323846;
constexpr double metersPerDegree = 111111.0;  // Local, short-distance approximation.

constexpr bool finite(double value) {
  return value == value && value <= DBL_MAX && value >= -DBL_MAX;
}
constexpr double absolute(double value) { return value < 0.0 ? -value : value; }
constexpr double toRadians(double degrees) { return degrees * pi / 180.0; }
constexpr double wrappedDegrees(double degrees) {
  // Equivalent to positive modulo 360; floor also permits old GCC compile-time checks.
  return degrees - 360.0 * floor(degrees / 360.0);
}
constexpr double normalizeBearing(double degrees) {
  return wrappedDegrees(degrees) >= 360.0 ? 0.0 : wrappedDegrees(degrees);
}
constexpr double normalizeLongitude(double degrees) {
  return normalizeBearing(degrees + 180.0) - 180.0;
}
constexpr double distanceFromWidth(double widthPx, double realWidthMeters, double focalLengthPx) {
  return widthPx > 0.0 ? realWidthMeters * focalLengthPx / widthPx : 0.0;
}
constexpr double pixelOffsetAngle(double xCenter, double focalLengthPx, double fovDeg,
                                  bool linearFovApproximation) {
  return linearFovApproximation ? (xCenter - 160.0) * (fovDeg / 320.0)
                                : atan((xCenter - 160.0) / focalLengthPx) * 180.0 / pi;
}
constexpr double targetBearing(double headingDeg, double cameraYawDeg, double offsetDeg) {
  return normalizeBearing(headingDeg + cameraYawDeg + offsetDeg);
}

// Measure TWO pulse/yaw pairs on the actual 270-degree servo; yaw is relative to car forward.
constexpr bool validServoCalibration(double pulseA, double yawA, double pulseB, double yawB) {
  return finite(pulseA) && finite(pulseB) && finite(yawA) && finite(yawB) &&
         pulseA != pulseB && yawA != yawB;
}
constexpr double servoYaw(double pulse, double pulseA, double yawA, double pulseB, double yawB) {
  return yawA + (pulse - pulseA) * (yawB - yawA) / (pulseB - pulseA);
}

struct TargetGPS {
  double distanceMeters;
  double bearingDeg;
  double latitude;
  double longitude;
  constexpr TargetGPS(double distance = 0.0, double bearing = 0.0, double lat = 0.0,
                      double lon = 0.0)
      : distanceMeters(distance), bearingDeg(bearing), latitude(lat), longitude(lon) {}
};

constexpr double northOffset(double distance, double bearing) {
  return distance * cos(toRadians(bearing));
}
constexpr double eastOffset(double distance, double bearing) {
  return distance * sin(toRadians(bearing));
}
constexpr TargetGPS projectLocal(double carLat, double carLon, double distance, double bearing) {
  return TargetGPS(distance, normalizeBearing(bearing),
                   carLat + northOffset(distance, bearing) / metersPerDegree,
                   normalizeLongitude(carLon + eastOffset(distance, bearing) /
                                                   (metersPerDegree * cos(toRadians(carLat)))));
}
constexpr bool validInputs(double width, double x, double realWidth, double focal,
                           double carLat, double carLon, double heading, double cameraYaw) {
  return finite(width) && width > 0.0 && width <= 320.0 && finite(x) && x >= 0.0 && x < 320.0 &&
         finite(realWidth) && realWidth > 0.0 && finite(focal) && focal > 0.0 &&
         finite(carLat) && absolute(carLat) < 89.9 && finite(carLon) && absolute(carLon) <= 180.0 &&
         finite(heading) && finite(cameraYaw);
}

// Require fresh fixes and heading at the caller. Provisional geometry must be labelled EST
// and retain calibration/quality flags; this helper does not establish true-north calibration.
// Optical-depth range is treated as ground range here: center the target and keep the camera level.
inline bool calculateTargetGPS(double widthPx, double xCenter, double carLat, double carLon,
                               double carHeadingDeg, double cameraYawDeg, double realHumanWidth,
                               double focalLengthPx, double horizontalFovDeg,
                               bool linearFovApproximation, TargetGPS& result) {
  result = TargetGPS();
  if (!validInputs(widthPx, xCenter, realHumanWidth, focalLengthPx, carLat, carLon,
                   carHeadingDeg, cameraYawDeg) || !finite(horizontalFovDeg) ||
      horizontalFovDeg <= 0.0 || horizontalFovDeg >= 180.0) {
    return false;
  }
  const double distance = distanceFromWidth(widthPx, realHumanWidth, focalLengthPx);
  if (!finite(distance) || distance <= 0.0 || distance > 1000.0) {
    return false;
  }
  const double offset =
      pixelOffsetAngle(xCenter, focalLengthPx, horizontalFovDeg, linearFovApproximation);
  result = projectLocal(carLat, carLon, distance,
                        targetBearing(carHeadingDeg, cameraYawDeg, offset));
  return finite(result.latitude) && finite(result.longitude) && absolute(result.latitude) <= 90.0;
}

}  // namespace navigation
#endif
