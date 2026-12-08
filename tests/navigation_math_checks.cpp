#include "../firmware/camera_bench/navigation_math.h"

using namespace navigation;
static_assert(absolute(distanceFromWidth(50, 0.45, 250) - 2.25) < 1e-9, "Pinhole range");
static_assert(absolute(distanceFromWidth(25, 0.45, 250) - 4.5) < 1e-9,
              "Half the width doubles the estimated range");
static_assert(distanceFromWidth(0, 0.45, 250) == 0, "No zero-width division");
static_assert(normalizeBearing(-10) == 350, "Negative bearing wraps");
static_assert(normalizeBearing(725) == 5, "Multiple turns normalize");
static_assert(normalizeBearing(360) == 0, "A full turn is north again");
static_assert(normalizeBearing(-1e-20) == 0, "Rounded near-north angles must not output 360");
static_assert(targetBearing(350, 20, 5) == 15, "Combine car, calibrated camera and pixels");
static_assert(pixelOffsetAngle(160, 250, 60, true) == 0, "Image center is zero offset");
static_assert(pixelOffsetAngle(0, 250, 60, true) == -30, "Requested linear FOV model");
static_assert(absolute(pixelOffsetAngle(260, 250, 60, false) - 21.80140948635181) < 1e-8,
              "Optional calibrated pinhole bearing uses atan(dx/fx)");
static_assert(validServoCalibration(1300, 20, 1700, -20), "Measured pulse/yaw pairs accepted");
static_assert(!validServoCalibration(1300, 0, 1700, 0), "Unknown default yaw rejected");
static_assert(!validServoCalibration(1500, -10, 1500, 10), "No equal-pulse division");
static_assert(servoYaw(1500, 1300, 20, 1700, -20) == 0, "No assumed 180-degree servo map");
static_assert(servoYaw(1400, 1300, 20, 1700, -20) == 10, "Interpolate measured yaw");
static_assert(servoYaw(1600, 1300, 20, 1700, -20) == -10, "Opposite calibrated yaw");
constexpr TargetGPS north = projectLocal(60, 25, 111.111, 0);
constexpr TargetGPS east = projectLocal(60, 25, 111.111, 90);
constexpr TargetGPS south = projectLocal(60, 25, 111.111, 180);
constexpr TargetGPS west = projectLocal(60, 25, 111.111, 270);
static_assert(absolute(north.latitude - 60.001) < 1e-9, "North increases latitude");
static_assert(absolute(north.longitude - 25.0) < 1e-9, "North leaves longitude unchanged");
static_assert(absolute(east.latitude - 60.0) < 1e-9, "East leaves latitude unchanged");
static_assert(absolute(east.longitude - 25.002) < 1e-9, "Longitude scale includes cosine latitude");
static_assert(absolute(south.latitude - 59.999) < 1e-9, "South decreases latitude");
static_assert(absolute(west.longitude - 24.998) < 1e-9, "West decreases longitude");
static_assert(normalizeLongitude(181) == -179, "Dateline wraps");
static_assert(validInputs(50, 160, 0.45, 250, 60, 25, 0, 0), "Typical inputs accepted");
static_assert(!validInputs(0, 160, 0.45, 250, 60, 25, 0, 0), "Zero width rejected");
static_assert(!validInputs(50, 320, 0.45, 250, 60, 25, 0, 0), "Out-of-image x rejected");
static_assert(!validInputs(50, 160, 0.45, 0, 60, 25, 0, 0), "Missing focal calibration rejected");
static_assert(!validInputs(50, 160, 0.45, 250, 90, 25, 0, 0), "Polar approximation rejected");
static_assert(!validInputs(50, 160, 0.45, 250, 60, 181, 0, 0), "Invalid longitude rejected");
static_assert(!navigation::finite(HUGE_VAL), "Infinite sensor data rejected");

static_assert(!validUtcCalendar(2000, 0, 0, 0, 0, 0), "Empty NMEA date is unavailable");
static_assert(!validUtcCalendar(2026, 0, 8, 12, 0, 0), "Reject zero month");
static_assert(!validUtcCalendar(2026, 12, 0, 12, 0, 0), "Reject zero day");
static_assert(validUtcCalendar(2026, 12, 8, 23, 59, 59), "Accept a normal fresh GPS calendar");
static_assert(validUtcCalendar(2024, 2, 29, 0, 0, 0), "Leap day accepted");
static_assert(!validUtcCalendar(2026, 2, 29, 0, 0, 0), "Non-leap day rejected");
static_assert(!validUtcCalendar(2026, 4, 31, 0, 0, 0), "Month length enforced");
static_assert(!validUtcCalendar(2026, 12, 8, 24, 0, 0), "Reject hour 24");
static_assert(!validUtcCalendar(2026, 12, 8, 12, 60, 0), "Reject minute 60");
static_assert(!validUtcCalendar(2026, 12, 8, 12, 0, 60), "RTC cannot store a leap second");
