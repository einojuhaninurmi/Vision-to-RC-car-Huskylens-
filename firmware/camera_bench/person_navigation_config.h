#ifndef ESP32_ROBOT_CAR_PERSON_NAVIGATION_CONFIG_H
#define ESP32_ROBOT_CAR_PERSON_NAVIGATION_CONFIG_H

namespace personnavconfig {

// Starting assumptions from the requested model, NOT measured calibration values.
constexpr float REAL_HUMAN_WIDTH = 0.45f;  // Meters; the full person box may not match shoulders.
constexpr float FOCAL_LENGTH_PX = 250.0f;
constexpr float HORIZONTAL_FOV_DEG = 60.0f;
constexpr bool USE_LINEAR_FOV_APPROXIMATION = true;  // Requested formula; false uses atan(dx/fx).
constexpr bool CAMERA_METRIC_CALIBRATED = false;

// Proposed GT-U7 UART2 assignment; the older GPS sketch used GPIO16/17, now reserved for LoRa.
constexpr int GPS_RX = 26;  // ESP32 RX <- GT-U7 TXD (3.3 V logic).
constexpr int GPS_TX = 27;  // Optional ESP32 TX -> GT-U7 RXD.
constexpr unsigned long GPS_BAUD = 9600;
constexpr unsigned long GPS_MAX_AGE_MS = 2000;

// SPI avoids the BNO08x I2C incompatibility documented for ESP32.
constexpr int BNO_SCK = 18;
constexpr int BNO_MISO = 19;
constexpr int BNO_MOSI = 23;
constexpr int BNO_CS = 13;
constexpr int BNO_INT = 32;
constexpr int BNO_RESET = 33;
constexpr unsigned long HEADING_MAX_AGE_MS = 500;
constexpr int MIN_HEADING_ACCURACY = 2;

// Determine axis sign/mounting offset from cardinal-direction tests on the installed sensor.
// Add local magnetic declination when the offset is referenced to magnetic north.
constexpr bool TRUE_NORTH_HEADING_CALIBRATED = false;
constexpr float HEADING_SIGN = 1.0f;
constexpr float HEADING_MOUNT_OFFSET_DEG = 0.0f;
constexpr float MAGNETIC_DECLINATION_DEG = 0.0f;

// These are two EXISTING narrow-range pulse commands, not full servo endpoints.
// Enter measured camera yaw angles relative to car forward; clockwise/right is positive.
constexpr bool SERVO_YAW_CALIBRATED = false;
constexpr float SERVO_PULSE_A_US = 1300.0f;
constexpr float SERVO_YAW_A_DEG = 0.0f;  // Unknown: replace with a measurement.
constexpr float SERVO_PULSE_B_US = 1700.0f;
constexpr float SERVO_YAW_B_DEG = 0.0f;  // Unknown: replace with a measurement.
constexpr unsigned long SERVO_SETTLE_MS = 300;

}  // namespace personnavconfig
#endif
