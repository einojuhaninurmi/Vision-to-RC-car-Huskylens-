#ifndef ESP32_ROBOT_CAR_PERSON_NAVIGATION_H
#define ESP32_ROBOT_CAR_PERSON_NAVIGATION_H

#include <Adafruit_BNO08x.h>
#include <SPI.h>
#include <TinyGPSPlus.h>

#include "navigation_math.h"
#include "person_navigation_config.h"

class PersonNavigation {
 public:
  PersonNavigation() : gpsSerial_(2), bno_(personnavconfig::BNO_RESET) {}

  void begin() {
    gpsSerial_.setRxBufferSize(1024);
    gpsSerial_.begin(personnavconfig::GPS_BAUD, SERIAL_8N1, personnavconfig::GPS_RX,
                     personnavconfig::GPS_TX);
    SPI.begin(personnavconfig::BNO_SCK, personnavconfig::BNO_MISO, personnavconfig::BNO_MOSI,
              personnavconfig::BNO_CS);
    imuReady_ = bno_.begin_SPI(personnavconfig::BNO_CS, personnavconfig::BNO_INT, &SPI);
    if (imuReady_) {
      imuReady_ = bno_.enableReport(SH2_ROTATION_VECTOR, 20000);
    }
    Serial.println(imuReady_ ? "BNO085 SPI ready." : "BNO085 SPI unavailable; no target GPS.");
    Serial.println("Person GPS mode: calibrate width, true-north heading, and servo yaw first.");
  }

  void poll(uint32_t now) {
    while (gpsSerial_.available()) {
      gps_.encode(gpsSerial_.read());
    }
    if (!imuReady_) {
      return;
    }
    if (bno_.wasReset()) {
      headingValid_ = false;
      imuReady_ = bno_.enableReport(SH2_ROTATION_VECTOR, 20000);
    }
    sh2_SensorValue_t event;
    if (!bno_.getSensorEvent(&event) || event.sensorId != SH2_ROTATION_VECTOR) {
      return;
    }
    const auto& q = event.un.rotationVector;
    const double norm = sqrt(q.real * q.real + q.i * q.i + q.j * q.j + q.k * q.k);
    const int accuracy = event.status & 3;
    headingValid_ = navigation::finite(norm) && norm > 0.5 &&
                    accuracy >= personnavconfig::MIN_HEADING_ACCURACY;
    if (!headingValid_) {
      return;
    }
    const double w = q.real / norm, x = q.i / norm, y = q.j / norm, z = q.k / norm;
    rawYawDeg_ = atan2(2.0 * (w * z + x * y), 1.0 - 2.0 * (y * y + z * z)) *
                 180.0 / navigation::pi;
    headingAt_ = now;
  }

  void observe(int widthPx, int xCenter, int observedPulseUs, bool acquiring, uint32_t now,
               bool centeredAndSettled) {
    estimateValid_ = false;
    status_ = "WIDTH_EDGE_OR_MISSING";
    if (acquiring || now - widthAt_ > 250) {
      resetWidths();
    }
    widthAt_ = now;
    if (widthPx <= 0 || xCenter - widthPx * 0.5f <= 2 ||
        xCenter + widthPx * 0.5f >= 318) {
      resetWidths();
      return;
    }
    widthSum_ -= widths_[widthIndex_];
    widths_[widthIndex_] = widthPx;
    widthSum_ += widthPx;
    widthIndex_ = (widthIndex_ + 1) % 5;
    if (widthCount_ < 5) {
      ++widthCount_;
    }
    meanWidthPx_ = static_cast<double>(widthSum_) / widthCount_;
    estimatedRangeM_ = navigation::distanceFromWidth(
        meanWidthPx_, personnavconfig::REAL_HUMAN_WIDTH, focalLengthPx_);
    if (widthCount_ < 3) {
      status_ = "WARMING_WIDTH";
      return;
    }
    if (!centeredAndSettled) {
      status_ = "CENTER_AND_SETTLE";
      return;
    }
    if (!widthCalibrated_) {
      status_ = "CALIBRATE_CAMERA_WIDTH";
      return;
    }
    if (!personnavconfig::SERVO_YAW_CALIBRATED || !navigation::validServoCalibration(
            personnavconfig::SERVO_PULSE_A_US, personnavconfig::SERVO_YAW_A_DEG,
            personnavconfig::SERVO_PULSE_B_US, personnavconfig::SERVO_YAW_B_DEG)) {
      status_ = "CALIBRATE_270_DEG_SERVO";
      return;
    }
    if (!personnavconfig::TRUE_NORTH_HEADING_CALIBRATED) {
      status_ = "CALIBRATE_TRUE_NORTH_HEADING";
      return;
    }
    if (!gps_.location.isValid() || gps_.location.age() > personnavconfig::GPS_MAX_AGE_MS ||
        !gps_.satellites.isValid() || gps_.satellites.value() < 4) {
      status_ = "GPS_FIX_MISSING_OR_STALE";
      return;
    }
    if (!headingValid_ || now - headingAt_ > personnavconfig::HEADING_MAX_AGE_MS) {
      status_ = "HEADING_MISSING_OR_STALE";
      return;
    }
    const double carHeading = navigation::normalizeBearing(
        personnavconfig::HEADING_SIGN * rawYawDeg_ + personnavconfig::HEADING_MOUNT_OFFSET_DEG +
        personnavconfig::MAGNETIC_DECLINATION_DEG);
    if (observedPulseUs < fmin(personnavconfig::SERVO_PULSE_A_US,
                               personnavconfig::SERVO_PULSE_B_US) ||
        observedPulseUs > fmax(personnavconfig::SERVO_PULSE_A_US,
                               personnavconfig::SERVO_PULSE_B_US)) {
      status_ = "OUTSIDE_SERVO_CALIBRATION";
      return;
    }
    const double panYaw = navigation::servoYaw(
        observedPulseUs, personnavconfig::SERVO_PULSE_A_US, personnavconfig::SERVO_YAW_A_DEG,
        personnavconfig::SERVO_PULSE_B_US, personnavconfig::SERVO_YAW_B_DEG);
    estimateValid_ = navigation::calculateTargetGPS(
        meanWidthPx_, xCenter, gps_.location.lat(), gps_.location.lng(), carHeading, panYaw,
        personnavconfig::REAL_HUMAN_WIDTH, focalLengthPx_, personnavconfig::HORIZONTAL_FOV_DEG,
        personnavconfig::USE_LINEAR_FOV_APPROXIMATION, estimate_);
    if (estimateValid_) {
      const double pixelYaw = navigation::pixelOffsetAngle(
          xCenter, focalLengthPx_, personnavconfig::HORIZONTAL_FOV_DEG,
          personnavconfig::USE_LINEAR_FOV_APPROXIMATION);
      relativeBearingDeg_ = navigation::normalizeBearing(panYaw + pixelYaw + 180.0) - 180.0;
    }
    status_ = estimateValid_ ? "ESTIMATED_TARGET_GPS" : "INVALID_PROJECTION_INPUT";
  }

  void calibrateWidth(float distanceCm, uint32_t now) {
    if (widthCount_ < 5 || now - widthAt_ > 250 || !navigation::finite(distanceCm) ||
        distanceCm <= 0 || personnavconfig::REAL_HUMAN_WIDTH <= 0) {
      Serial.println("Width calibration needs five fresh full-width observations.");
      return;
    }
    focalLengthPx_ = meanWidthPx_ * (distanceCm / 100.0) / personnavconfig::REAL_HUMAN_WIDTH;
    widthCalibrated_ = true;
    Serial.printf("Width model calibrated: focal_px=%.3f at %.1f cm (RAM only).\n",
                  focalLengthPx_, distanceCm);
  }

  void clearCalibration() {
    widthCalibrated_ = false;
    estimateValid_ = false;
  }

  // Called immediately after observe() for the same valid camera frame.
  bool copyTargetEstimate(navigation::TargetGPS& result, double& relativeBearingDeg) const {
    if (!estimateValid_) {
      return false;
    }
    result = estimate_;
    relativeBearingDeg = relativeBearingDeg_;
    return true;
  }

  void print(uint32_t now) {
    if (widthCount_ > 0) {
      Serial.printf(" width_px=%.1f range_m_est=%.2f", meanWidthPx_, estimatedRangeM_);
    } else {
      Serial.print(" width_px=unavailable range_m_est=unavailable");
    }
    Serial.printf(" model_calibrated=%d nav_status=%s", widthCalibrated_, status_);
    if (headingValid_ && now - headingAt_ <= personnavconfig::HEADING_MAX_AGE_MS) {
      Serial.printf(" raw_imu_yaw_deg=%.1f", rawYawDeg_);
    }
    Serial.println();
  }

 private:
  void resetWidths() {
    for (int& sample : widths_) {
      sample = 0;
    }
    widthSum_ = widthCount_ = widthIndex_ = 0;
    meanWidthPx_ = estimatedRangeM_ = 0.0;
  }
  HardwareSerial gpsSerial_;
  TinyGPSPlus gps_;
  Adafruit_BNO08x bno_;
  bool imuReady_ = false, headingValid_ = false, estimateValid_ = false;
  bool widthCalibrated_ = personnavconfig::CAMERA_METRIC_CALIBRATED;
  double focalLengthPx_ = personnavconfig::FOCAL_LENGTH_PX;
  double rawYawDeg_ = 0, meanWidthPx_ = 0, estimatedRangeM_ = 0;
  double relativeBearingDeg_ = 0;
  uint32_t headingAt_ = 0, widthAt_ = 0;
  int widths_[5] = {}, widthSum_ = 0, widthCount_ = 0, widthIndex_ = 0;
  const char* status_ = "WAITING_FOR_TARGET";
  navigation::TargetGPS estimate_;
};

#endif
