#ifndef ESP32_ROBOT_CAR_PERSON_NAVIGATION_H
#define ESP32_ROBOT_CAR_PERSON_NAVIGATION_H

#include <Adafruit_BNO08x.h>
#include <RTClib.h>
#include <SPI.h>
#include <TinyGPSPlus.h>
#include <string.h>

#include "navigation_math.h"
#include "person_navigation_config.h"
#include "target_telemetry.h"

class PersonNavigation {
 public:
  PersonNavigation() : gpsSerial_(2), bno_(personnavconfig::BNO_RESET) {}

  // Preserve the working reference order: GPS UART, I2C, then RTC.
  void beginGPSAndClock() {
    gpsSerial_.setRxBufferSize(2048);
    gpsSerial_.begin(personnavconfig::GPS_BAUD, SERIAL_8N1, personnavconfig::GPS_RX,
                     personnavconfig::GPS_TX);
    Serial.printf("GPS UART2: RX=%d, TX=%d, baud=%lu; GT-U7 TXD -> RX, RXD -> TX.\n",
                  personnavconfig::GPS_RX, personnavconfig::GPS_TX, personnavconfig::GPS_BAUD);
    Wire.begin(personnavconfig::I2C_SDA, personnavconfig::I2C_SCL);
    Wire.setTimeOut(50);
    rtcReady_ = rtc_.begin(&Wire);
    Serial.println(rtcReady_ ? "DS3231 found."
                            : "DS3231 not found; GPS and camera tests can continue.");
    Serial.println(personnavconfig::AUTO_SET_RTC_FROM_GPS
                       ? "RTC auto-sync enabled: first fresh GPS fix and valid UTC this boot."
                       : "RTC auto-sync disabled; use t for an explicit GPS UTC sync.");
    Serial.printf("RTC configured offset: UTC%+03d:00 (manual winter/summer setting).\n",
                  personnavconfig::RTC_UTC_OFFSET_HOURS);
  }

  void beginIMU() {
    Serial.println("Starting BNO085 over SPI...");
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
      gpsBytesSeen_ = true;
      lastGPSByteAt_ = now;
    }
    // Run before the IMU guard: clock setting does not require heading or a camera target.
    if (personnavconfig::AUTO_SET_RTC_FROM_GPS && rtcReady_ && !rtcSyncedThisBoot_ &&
        now - lastAutoRTCAttemptAt_ >= 5000 && gps_.location.isValid() &&
        gps_.location.age() <= personnavconfig::GPS_MAX_AGE_MS && freshGPSUTC()) {
      lastAutoRTCAttemptAt_ = now;
      Serial.println("Automatic RTC sync: fresh GPS fix and UTC received.");
      syncClockFromGPS();
    }
    if (!imuReady_) {
      return;
    }
    if (bno_.wasReset()) {
      headingValid_ = false;
      headingSampleAvailable_ = false;
      imuReady_ = bno_.enableReport(SH2_ROTATION_VECTOR, 20000);
      if (!imuReady_) {
        return;
      }
    }
    sh2_SensorValue_t event;
    if (!bno_.getSensorEvent(&event) || event.sensorId != SH2_ROTATION_VECTOR) {
      return;
    }
    const auto& q = event.un.rotationVector;
    const double norm = sqrt(q.real * q.real + q.i * q.i + q.j * q.j + q.k * q.k);
    headingAccuracy_ = event.status & 3;
    headingSampleAvailable_ = navigation::finite(norm) && norm > 0.5;
    headingValid_ = headingSampleAvailable_ &&
                    headingAccuracy_ >= personnavconfig::MIN_HEADING_ACCURACY;
    if (!headingSampleAvailable_) {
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

  // A provisional preview never claims a calibrated true-north solution.
  // Called for the current camera frame; pulse is captured before its tracking correction.
  void copyTelemetry(uint32_t now, int observedPulseUs, int xCenter, bool settled,
                     target::Estimate& out) {
    out = target::Estimate();
    out.imuAccuracy = headingAccuracy_;
    if (!widthCalibrated_) out.flags |= 1;
    if (!personnavconfig::TRUE_NORTH_HEADING_CALIBRATED) out.flags |= 2;
    const bool extrapolated =
        observedPulseUs < fmin(personnavconfig::SERVO_PULSE_A_US,
                               personnavconfig::SERVO_PULSE_B_US) ||
        observedPulseUs > fmax(personnavconfig::SERVO_PULSE_A_US,
                               personnavconfig::SERVO_PULSE_B_US);
    if (!personnavconfig::SERVO_YAW_CALIBRATED || extrapolated) out.flags |= 4;
    if (!settled) out.flags |= 8;
    if (headingAccuracy_ < personnavconfig::MIN_HEADING_ACCURACY) out.flags |= 16;

    if (!navigation::validServoCalibration(
            personnavconfig::SERVO_PULSE_A_US, personnavconfig::SERVO_YAW_A_DEG,
            personnavconfig::SERVO_PULSE_B_US, personnavconfig::SERVO_YAW_B_DEG)) {
      out.status = "NO_SERVO_MODEL";
      return;
    }
    const double pan = navigation::servoYaw(
        observedPulseUs, personnavconfig::SERVO_PULSE_A_US, personnavconfig::SERVO_YAW_A_DEG,
        personnavconfig::SERVO_PULSE_B_US, personnavconfig::SERVO_YAW_B_DEG);
    const double pixelYaw = navigation::pixelOffsetAngle(
        xCenter, focalLengthPx_, personnavconfig::HORIZONTAL_FOV_DEG,
        personnavconfig::USE_LINEAR_FOV_APPROXIMATION);
    out.turnDeg = navigation::normalizeBearing(pan + pixelYaw + 180.0) - 180.0;

    if (widthCount_ == 0 || uint32_t(now - widthAt_) > 250 ||
        !navigation::finite(estimatedRangeM_) || estimatedRangeM_ <= 0) {
      out.status = "NO_RANGE";
      return;
    }
    out.distanceM = estimatedRangeM_;
    if (!gps_.location.isValid() || gps_.location.age() > personnavconfig::GPS_MAX_AGE_MS) {
      out.status = "NO_GPS";
      return;
    }
    if (!imuReady_ || !headingSampleAvailable_ ||
        uint32_t(now - headingAt_) > personnavconfig::HEADING_MAX_AGE_MS) {
      out.status = "NO_IMU";
      return;
    }
    if (!personnavconfig::ALLOW_UNCALIBRATED_TARGET_ESTIMATES && out.flags != 0) {
      out.status = "UNCAL";
      return;
    }
    const double heading = navigation::normalizeBearing(
        personnavconfig::HEADING_SIGN * rawYawDeg_ + personnavconfig::HEADING_MOUNT_OFFSET_DEG +
        personnavconfig::MAGNETIC_DECLINATION_DEG);
    navigation::TargetGPS projected;
    if (!navigation::calculateTargetGPS(
            meanWidthPx_, xCenter, gps_.location.lat(), gps_.location.lng(), heading, pan,
            personnavconfig::REAL_HUMAN_WIDTH, focalLengthPx_,
            personnavconfig::HORIZONTAL_FOV_DEG,
            personnavconfig::USE_LINEAR_FOV_APPROXIMATION, projected)) {
      out.status = "BAD_GEOMETRY";
      return;
    }
    out.latitude = projected.latitude;
    out.longitude = projected.longitude;
    out.status = "EST";
  }


  // Capture actual vehicle GPS independently of target/IMU availability.
  void copyVehicleState(target::VehicleState& out) {
    out = target::VehicleState();
    if (rtcTimeBasisKnown_ && clockPresent() && !rtc_.lostPower()) {
      const DateTime local = rtc_.now();
      if (local.isValid()) {
        target::formatTimestamp(out.timestamp, sizeof(out.timestamp), local.year(), local.month(),
            local.day(), local.hour(), local.minute(), local.second(),
            personnavconfig::RTC_UTC_OFFSET_HOURS);
      }
    }
    if (out.timestamp[0] == '\0' && freshGPSUTC()) {
      const DateTime utc(gps_.date.year(), gps_.date.month(), gps_.date.day(),
                         gps_.time.hour(), gps_.time.minute(), gps_.time.second());
      const DateTime local = utc + TimeSpan(0, personnavconfig::RTC_UTC_OFFSET_HOURS, 0, 0);
      target::formatTimestamp(out.timestamp, sizeof(out.timestamp), local.year(), local.month(),
          local.day(), local.hour(), local.minute(), local.second(),
          personnavconfig::RTC_UTC_OFFSET_HOURS);
    }
    // Never reuse a stale fix, even when the clock remains available.
    if (gps_.location.isValid() && gps_.location.age() <= personnavconfig::GPS_MAX_AGE_MS) {
      out.latitude = gps_.location.lat();
      out.longitude = gps_.location.lng();
    }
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

  // Independent diagnostics: these do not require a visible camera target.
  void printSensors(uint32_t now, bool verbose = false) {
    if (!verbose) {
      printSensorSummary(now);
      return;
    }
    const bool locationFresh =
        gps_.location.isValid() && gps_.location.age() <= personnavconfig::GPS_MAX_AGE_MS;
    Serial.printf("GPS chars=%lu checksum_ok=%lu checksum_failed=%lu fix=%s",
                  static_cast<unsigned long>(gps_.charsProcessed()),
                  static_cast<unsigned long>(gps_.passedChecksum()),
                  static_cast<unsigned long>(gps_.failedChecksum()),
                  locationFresh ? "FRESH" : (gps_.location.isValid() ? "STALE" : "NO_FIX"));
    if (gps_.satellites.isValid()) {
      Serial.printf(" satellites=%lu", static_cast<unsigned long>(gps_.satellites.value()));
    }
    if (gps_.hdop.isValid()) {
      Serial.printf(" hdop=%.2f", gps_.hdop.hdop());
    }
    if (gps_.location.isValid()) {
      Serial.printf(" car_lat=%.6f car_lon=%.6f age_ms=%lu", gps_.location.lat(),
                    gps_.location.lng(), static_cast<unsigned long>(gps_.location.age()));
    }
    if (freshGPSUTC()) {
      Serial.printf(" gps_utc=%04u-%02u-%02uT%02u:%02u:%02uZ", gps_.date.year(),
                    gps_.date.month(), gps_.date.day(), gps_.time.hour(), gps_.time.minute(),
                    gps_.time.second());
    } else {
      Serial.print(" gps_utc=unavailable");
    }
    Serial.println();

    const bool sampleFresh =
        headingSampleAvailable_ && now - headingAt_ <= personnavconfig::HEADING_MAX_AGE_MS;
    Serial.printf("IMU ready=%d sample=%s accuracy=%d heading_valid=%d",
                  imuReady_, sampleFresh ? "FRESH" : "MISSING_OR_STALE",
                  headingAccuracy_, headingValid_ && sampleFresh);
    if (sampleFresh) {
      Serial.printf(" raw_yaw_deg=%.1f", rawYawDeg_);
      if (headingValid_ && personnavconfig::TRUE_NORTH_HEADING_CALIBRATED) {
        Serial.printf(" car_heading_true_deg=%.1f", navigation::normalizeBearing(
            personnavconfig::HEADING_SIGN * rawYawDeg_ +
            personnavconfig::HEADING_MOUNT_OFFSET_DEG + personnavconfig::MAGNETIC_DECLINATION_DEG));
      }
    }
    Serial.printf(" north_calibrated=%d\n", personnavconfig::TRUE_NORTH_HEADING_CALIBRATED);

    if (!clockPresent()) {
      Serial.println("RTC status=MISSING");
      return;
    }
    const DateTime time = rtc_.now();
    if (!time.isValid()) {
      Serial.println("RTC status=INVALID_TIME");
      return;
    }
    Serial.printf("RTC status=%s time=%04u-%02u-%02uT%02u:%02u:%02u basis=",
                  rtc_.lostPower() ? "TIME_NOT_SET" : "RUNNING",
                  time.year(), time.month(), time.day(), time.hour(), time.minute(), time.second());
    printClockBasis();
    Serial.println();
  }

  // Shared verified setter: automatic policy calls once per boot; t can repeat it manually.
  void syncClockFromGPS() {
    if (!clockPresent()) {
      Serial.println("RTC sync refused: DS3231 unavailable.");
      return;
    }
    if (!gps_.location.isValid() || gps_.location.age() > personnavconfig::GPS_MAX_AGE_MS ||
        !freshGPSUTC()) {
      Serial.println("RTC sync refused: need a fresh GPS fix and fresh UTC date/time.");
      return;
    }
    const DateTime utc(gps_.date.year(), gps_.date.month(), gps_.date.day(),
                       gps_.time.hour(), gps_.time.minute(), gps_.time.second());
    if (!utc.isValid()) {
      Serial.println("RTC sync refused: invalid GPS calendar.");
      return;
    }
    const DateTime localTime = utc + TimeSpan(0, personnavconfig::RTC_UTC_OFFSET_HOURS, 0, 0);
    if (!localTime.isValid()) {
      Serial.println("RTC sync refused: shifted local calendar is outside the RTC range.");
      return;
    }
    rtc_.adjust(localTime);
    const DateTime readback = rtc_.now();
    if (!readback.isValid() || rtc_.lostPower() ||
        readback.unixtime() < localTime.unixtime() ||
        readback.unixtime() - localTime.unixtime() > 2) {
      Serial.println("RTC local-time write could not be verified.");
      return;
    }
    rtcTimeBasisKnown_ = true;
    rtcSyncedThisBoot_ = true;
    Serial.printf("RTC set from GPS with UTC%+03d:00 offset and read back.\n",
                  personnavconfig::RTC_UTC_OFFSET_HOURS);
  }

  void printTargetSummary(uint32_t now) {
    if (widthCount_ > 0 && now - widthAt_ <= 250) {
      Serial.printf("RANGE  : %.2f m estimate | box width %.1f px | calibration %s\n",
                    estimatedRangeM_, meanWidthPx_, widthCalibrated_ ? "DONE" : "NEEDED");
    } else {
      Serial.println("RANGE  : unavailable (missing or clipped box)");
    }
    Serial.printf("NAV    : %s\n", statusExplanation());
  }


 private:

  bool freshGPSUTC() {
    return gps_.date.isValid() && gps_.time.isValid() &&
           gps_.date.age() <= personnavconfig::GPS_MAX_AGE_MS &&
           gps_.time.age() <= personnavconfig::GPS_MAX_AGE_MS &&
           navigation::validUtcCalendar(gps_.date.year(), gps_.date.month(), gps_.date.day(),
                                        gps_.time.hour(), gps_.time.minute(), gps_.time.second());
  }

  const char* statusExplanation() const {
    if (!strcmp(status_, "WAITING_FOR_TARGET")) {
      return "waiting for learned target ID 1";
    }
    if (!strcmp(status_, "WIDTH_EDGE_OR_MISSING")) {
      return "need a full-width target box";
    }
    if (!strcmp(status_, "WARMING_WIDTH")) {
      return "collecting width measurements";
    }
    if (!strcmp(status_, "CENTER_AND_SETTLE")) {
      return "center target and let servo command settle";
    }
    if (!strcmp(status_, "CALIBRATE_CAMERA_WIDTH")) {
      return "range calibration needed: c <cm>";
    }
    if (!strcmp(status_, "CALIBRATE_270_DEG_SERVO")) {
      return "measured servo pulse/yaw calibration needed";
    }
    if (!strcmp(status_, "CALIBRATE_TRUE_NORTH_HEADING")) {
      return "true-north calibration needed";
    }
    if (!strcmp(status_, "GPS_FIX_MISSING_OR_STALE")) {
      return "need a fresh GPS fix with 4 satellites";
    }
    if (!strcmp(status_, "HEADING_MISSING_OR_STALE")) {
      return "need a fresh calibrated IMU sample";
    }
    if (!strcmp(status_, "OUTSIDE_SERVO_CALIBRATION")) {
      return "servo is outside measured yaw calibration";
    }
    if (!strcmp(status_, "ESTIMATED_TARGET_GPS")) {
      return "estimated target coordinates available";
    }
    return "projection input unavailable or invalid";
  }

  void printSensorSummary(uint32_t now) {
    const bool locationFresh =
        gps_.location.isValid() && gps_.location.age() <= personnavconfig::GPS_MAX_AGE_MS;
    if (gps_.charsProcessed() == 0) {
      Serial.printf("GPS    : NO DATA | check TXD -> GPIO%d and %lu baud\n",
                    personnavconfig::GPS_RX, personnavconfig::GPS_BAUD);
    } else if (!gpsBytesSeen_ || now - lastGPSByteAt_ > 3000) {
      Serial.printf("GPS    : NO RECENT UART DATA | check power and TXD -> GPIO%d\n",
                    personnavconfig::GPS_RX);
    } else if (gps_.passedChecksum() == 0) {
      Serial.println("GPS    : data received, but no valid NMEA sentences");
    } else if (!locationFresh) {
      Serial.printf("GPS    : NMEA received | %s | satellites %lu | position unavailable\n",
                    gps_.location.isValid() ? "FIX STALE" : "NO FIX",
                    gps_.satellites.isValid() ? gps_.satellites.value() : 0UL);
    } else {
      Serial.printf("GPS    : FIX | car %.6f, %.6f | satellites %lu | age %lu ms\n",
                    gps_.location.lat(), gps_.location.lng(),
                    gps_.satellites.isValid() ? gps_.satellites.value() : 0UL,
                    static_cast<unsigned long>(gps_.location.age()));
    }
    if (freshGPSUTC()) {
      Serial.printf("UTC    : %04u-%02u-%02u %02u:%02u:%02u\n", gps_.date.year(),
                    gps_.date.month(), gps_.date.day(), gps_.time.hour(), gps_.time.minute(),
                    gps_.time.second());
    }

    const bool sampleFresh =
        headingSampleAvailable_ && now - headingAt_ <= personnavconfig::HEADING_MAX_AGE_MS;
    if (!imuReady_) {
      Serial.println("IMU    : NOT READY | check SPI, INT/RST, P0/P1 and power; then restart");
    } else if (!sampleFresh) {
      Serial.println("IMU    : initialized, waiting for a fresh rotation sample");
    } else {
      Serial.printf("IMU    : raw yaw %.1f deg | accuracy %d/3 | sample quality %s\n",
                    rawYawDeg_, headingAccuracy_, headingValid_ ? "GOOD" : "LOW");
    }

    if (!clockPresent()) {
      Serial.println("CLOCK  : NOT FOUND | check shared I2C bus and power");
    } else {
      const DateTime time = rtc_.now();
      if (!time.isValid()) {
        Serial.println("CLOCK  : INVALID TIME | waiting for valid GPS UTC; t can retry");
      } else if (rtc_.lostPower()) {
        Serial.println(personnavconfig::AUTO_SET_RTC_FROM_GPS
                           ? "CLOCK  : FOUND, TIME NOT SET | waiting for GPS UTC (automatic)"
                           : "CLOCK  : FOUND, TIME NOT SET | t sets it after a fresh GPS fix");
      } else {
        Serial.printf("CLOCK  : %04u-%02u-%02u %02u:%02u:%02u | ", time.year(),
                      time.month(), time.day(), time.hour(), time.minute(), time.second());
        printClockBasis();
        Serial.println();
      }
    }
    Serial.printf("CAL    : range %s | servo yaw %s | true north %s\n",
                  widthCalibrated_ ? "DONE" : "NEEDED",
                  personnavconfig::SERVO_YAW_CALIBRATED ? "DONE" : "NEEDED",
                  personnavconfig::TRUE_NORTH_HEADING_CALIBRATED ? "DONE" : "NEEDED");
  }

  void printClockBasis() const {
    if (rtcTimeBasisKnown_) {
      Serial.printf("UTC%+03d:00", personnavconfig::RTC_UTC_OFFSET_HOURS);
    } else {
      Serial.print("UNSPECIFIED (waiting for GPS sync)");
    }
  }

  bool clockPresent() {
    if (!rtcReady_) {
      return false;
    }
    Wire.beginTransmission(personnavconfig::RTC_ADDRESS);
    return Wire.endTransmission() == 0;
  }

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
  RTC_DS3231 rtc_;
  bool rtcReady_ = false;
  bool rtcSyncedThisBoot_ = false;
  uint32_t lastAutoRTCAttemptAt_ = 0;
  bool gpsBytesSeen_ = false;
  uint32_t lastGPSByteAt_ = 0;
  bool rtcTimeBasisKnown_ = personnavconfig::RTC_STORED_TIME_CONFIRMED;
  bool headingSampleAvailable_ = false;
  int headingAccuracy_ = -1;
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
