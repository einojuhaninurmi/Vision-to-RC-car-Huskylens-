#ifndef ESP32_ROBOT_CAR_PERSON_NAVIGATION_CONFIG_H
#define ESP32_ROBOT_CAR_PERSON_NAVIGATION_CONFIG_H

namespace personnavconfig {

// User-confirmed bench wiring. GPIO27 belongs only to the servo.
constexpr int SERVO_PIN = 27;
constexpr int DRIVE_UART_TX = 25;  // Camera TX -> drive RX18; common GND.
constexpr unsigned long DRIVE_UART_BAUD = 115200;
// Provisional target coordinates are labelled EST and carry calibration/quality flags.
constexpr bool ALLOW_UNCALIBRATED_TARGET_ESTIMATES = true;
constexpr int I2C_SDA = 21;
constexpr int I2C_SCL = 22;
constexpr int RTC_ADDRESS = 0x68;
constexpr bool AUTO_SET_RTC_FROM_GPS = true;  // Once per boot after a fresh fix and valid UTC.
// Match the user's working GPS/RTC sketch. Set 3 for summer time; no automatic DST.
constexpr int RTC_UTC_OFFSET_HOURS = 2;
// Keep an existing RTC value's time basis unknown until GPS synchronization confirms it.
constexpr bool RTC_STORED_TIME_CONFIRMED = false;
static_assert(RTC_UTC_OFFSET_HOURS >= -12 && RTC_UTC_OFFSET_HOURS <= 14,
              "RTC UTC offset must be between -12 and +14 hours.");

// Starting assumptions from the requested model, NOT measured calibration values.
constexpr float REAL_HUMAN_WIDTH = 0.45f;  // Meters; the full person box may not match shoulders.
constexpr float FOCAL_LENGTH_PX = 250.0f;
constexpr float HORIZONTAL_FOV_DEG = 60.0f;
constexpr bool USE_LINEAR_FOV_APPROXIMATION = true;  // Requested formula; false uses atan(dx/fx).
constexpr bool CAMERA_METRIC_CALIBRATED = false;

// User-reported working GPS wiring. These pins are no longer reserved for LoRa/local UART.
constexpr int GPS_RX = 16;  // ESP32 RX <- GT-U7 TXD (3.3 V logic).
constexpr int GPS_TX = 17;  // ESP32 TX -> GT-U7 RXD; no configuration commands are sent.
constexpr unsigned long GPS_BAUD = 9600;
constexpr unsigned long GPS_MAX_AGE_MS = 2000;
static_assert(GPS_RX != SERVO_PIN && (GPS_TX < 0 || GPS_TX != SERVO_PIN),
              "GPS UART and servo PWM must not share a GPIO.");

// SPI avoids the BNO08x I2C incompatibility documented for ESP32.
constexpr int BNO_SCK = 18;
constexpr int BNO_MISO = 19;
constexpr int BNO_MOSI = 23;
constexpr int BNO_CS = 13;
constexpr int BNO_INT = 32;
constexpr int BNO_RESET = 33;
constexpr unsigned long HEADING_MAX_AGE_MS = 500;
constexpr int MIN_HEADING_ACCURACY = 2;

// User mounting: sensor +Y points forward and +X points right; verify +Z points up.
// Expected yaw sign for that level ENU mounting; confirm with live N/E/S/W tests.
// Physical mounting does not by itself calibrate magnetic/true north.
// Add local magnetic declination when the offset is referenced to magnetic north.
constexpr bool TRUE_NORTH_HEADING_CALIBRATED = false;
constexpr float HEADING_SIGN = -1.0f;  // Provisional until the mounted cardinal test passes.
constexpr float HEADING_MOUNT_OFFSET_DEG = 0.0f;
constexpr float MAGNETIC_DECLINATION_DEG = 0.0f;

// User-reported camera yaw points. Right/clockwise is positive; left is negative.
// Linearity and the full travel remain unverified; preserve the provisional flag.
constexpr bool SERVO_YAW_CALIBRATED = false;
constexpr float SERVO_PULSE_A_US = 1500.0f;
constexpr float SERVO_YAW_A_DEG = 0.0f;  // Camera straight forward.
constexpr float SERVO_PULSE_B_US = 2200.0f;
constexpr float SERVO_YAW_B_DEG = -90.0f;  // Camera 90 degrees left.
constexpr unsigned long SERVO_SETTLE_MS = 300;

}  // namespace personnavconfig
#endif
