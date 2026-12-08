/*
 * ESP32 Robot Car - AprilTag Camera Bench
 *
 * HuskyLens K210: I2C SDA -> GPIO21, SCL -> GPIO22.
 * Positional servo: signal -> GPIO4, separate supply, shared ground.
 * Target: learned AprilTag ID 1, horizontal centering only.
 *
 * The servo model and pulse-to-angle mapping are still unknown. The working
 * pulse window comes from the earlier narrow bench settings, not a datasheet.
 * See docs/camera-bench.md before changing the range or testing motion.
 */

#include <Arduino.h>
#include <Wire.h>
// HUSKYLENS 1.0.1 has an unused non-void method without a return statement.
// Keep that legacy header diagnostic visible as a warning on newer ESP32 toolchains.
#pragma GCC diagnostic push
#pragma GCC diagnostic warning "-Wreturn-type"
#include <HUSKYLENS.h>
#pragma GCC diagnostic pop
#include <esp_arduino_version.h>
#include <stdlib.h>

#include "camera_geometry.h"
#include "stable_target_gate.h"

// Keep 0 for the existing AprilTag bench. Set 1 only after wiring/calibration in docs/navigation-wiring.md.
#ifndef ENABLE_PERSON_GEOLOCATION
#define ENABLE_PERSON_GEOLOCATION 0
#endif
#if ENABLE_PERSON_GEOLOCATION
#include "person_navigation.h"
PersonNavigation personNavigation;
#endif

HUSKYLENS huskylens;

// Servo output: 50 Hz PWM, with a 20,000 us period.
constexpr int servoPin = 4;
constexpr int pwmChannel = 0;  // Used by Arduino-ESP32 2.x.
constexpr int pwmBits = 14;

// Working pulse window. Verify the servo's model-specific limits separately.
constexpr int minPulseUs = 1300;
constexpr int maxPulseUs = 1700;
constexpr int centerPulseUs = 1500;
constexpr int stepUs = 2;        // Search increment.
constexpr int followStepUs = 3;  // Tracking increment.

// Image coordinates and mounting-dependent tracking direction.
constexpr int tagId = 1;
constexpr int imageCenterX = 160;
constexpr int deadbandPx = 15;        // Stop correcting inside this band.
constexpr int resumeDeadbandPx = 22;  // Resume only after a clear move out of the center.
static_assert(resumeDeadbandPx > deadbandPx, "Resume band must exceed the stop band.");
constexpr int followDirection = -1;  // Reverse the sign if tracking increases the image error.

// Keep one spatially consistent box for learned ID 1. Tune only after a bench test.
constexpr int minimumBoxSizePx = 6;
constexpr int associationMaxJumpPx = 80;
constexpr float centerFilterAlpha = 0.35f;
constexpr float sizeFilterAlpha = 0.25f;

// Optional measured calibration; leave both at zero and use "c 100" at 100 cm instead.
constexpr float referenceDistanceCm = 0.0f;
constexpr float referenceBoxHeightPx = 0.0f;
constexpr int calibrationMinFrames = 5;
constexpr uint32_t calibrationMaxAgeMs = 250;

// Motion timing, in milliseconds.
constexpr uint32_t stepIntervalMs = 40;
constexpr uint32_t endPauseMs = 1000;
constexpr uint32_t lostWaitMs = 5000;  // Expire the spatial gate, never restart search.
constexpr uint32_t filterResetGapMs = 250;

int pulseUs = centerPulseUs;
int sweepDirection = 1;
bool sweepPaused = false;
bool targetLocked = false;
bool targetSeenBefore = false;  // Cleared only by an explicit search command or reset.
bool trackingActive = false;
bool targetVisible = false;
bool cameraResponsive = false;
bool sizeFilterReady = false;
camera::Box targetBox;
float filteredCenterX = imageCenterX;
float filteredHeightPx = 0.0f;
float relativeReferenceHeightPx = 0.0f;
float calibratedDistanceCm = referenceDistanceCm;
float calibratedHeightPx = referenceBoxHeightPx;
int stableCalibrationFrames = 0;
char serialLine[40];
size_t serialLength = 0;
bool serialOverflow = false;

uint32_t lastStepAt = 0;
uint32_t lastSeenAt = 0;
uint32_t pauseStartedAt = 0;
uint32_t lastLogAt = 0;
constexpr uint32_t targetConfirmationMs = 2000;
StableTargetGate targetReportGate(targetConfirmationMs, 250);
#if ENABLE_PERSON_GEOLOCATION
uint32_t targetReportSequence = 0;
#endif
#if ENABLE_PERSON_GEOLOCATION
uint32_t lastServoChangeAt = 0;
bool servoCommandWritten = false;
#endif

// Every motion command is clamped to the configured working window.
void setServoPulse(int requestedUs) {
#if ENABLE_PERSON_GEOLOCATION
  if (!servoCommandWritten || constrain(requestedUs, minPulseUs, maxPulseUs) != pulseUs) {
    lastServoChangeAt = millis();
    servoCommandWritten = true;
  }
#endif
  pulseUs = constrain(requestedUs, minPulseUs, maxPulseUs);
  const uint32_t duty = uint32_t(pulseUs) * (1UL << pwmBits) / 20000;

#if ESP_ARDUINO_VERSION_MAJOR >= 3
  ledcWrite(servoPin, duty);
#else
  ledcWrite(pwmChannel, duty);
#endif
}

// Search slowly and pause at each endpoint before reversing direction.
void sweep(uint32_t now) {
  if (sweepPaused) {
    if (now - pauseStartedAt < endPauseMs) {
      return;
    }
    sweepPaused = false;
  }

  setServoPulse(pulseUs + sweepDirection * stepUs);

  if (pulseUs == minPulseUs || pulseUs == maxPulseUs) {
    sweepDirection = pulseUs == maxPulseUs ? -1 : 1;
    sweepPaused = true;
    pauseStartedAt = now;
  }
}

void printHelp() {
  Serial.println("Commands: c <cm> = calibrate current target at a measured distance;");
  Serial.println("          r = clear distance calibration; s = restart search; ? = help.");
  Serial.println("After first acquisition, target loss holds position until it is visible again.");
  Serial.println("Tracking uses 3 us command steps at a nominal 40 ms interval.");
  Serial.println("Target position reports need 2 s continuous detection and a valid calibrated fix.");
}

void calibrateRange(float distanceCm, uint32_t now) {
  if (!camera::positiveFinite(distanceCm)) {
    Serial.println("Use a positive measured distance in cm, for example: c 100");
    return;
  }
#if ENABLE_PERSON_GEOLOCATION
  if (!cameraResponsive || !targetVisible || now - lastSeenAt > calibrationMaxAgeMs ||
      stableCalibrationFrames < calibrationMinFrames) {
    Serial.println("Width calibration needs a fresh, centered target for 5 updates.");
    return;
  }
  personNavigation.calibrateWidth(distanceCm, now);
#else
  if (!cameraResponsive || !targetVisible || !sizeFilterReady ||
      now - lastSeenAt > calibrationMaxAgeMs || stableCalibrationFrames < calibrationMinFrames) {
    Serial.println("Calibration needs a fresh, fully visible, centered target for 5 updates.");
    return;
  }
  calibratedDistanceCm = distanceCm;
  calibratedHeightPx = filteredHeightPx;
  Serial.printf("Range calibrated: ID %d, %.1f cm, box height %.1f px (RAM only).\n", targetBox.id,
                calibratedDistanceCm, calibratedHeightPx);
#endif
}

void handleSerialLine(uint32_t now) {
  serialLine[serialLength] = '\0';
  if (serialLength == 0) {
    return;
  }
  if (serialLine[0] == 'c' && (serialLine[1] == ' ' || serialLine[1] == '\t')) {
    char* end = nullptr;
    const float distanceCm = strtof(serialLine + 1, &end);
    while (*end == ' ' || *end == '\t') {
      ++end;
    }
    if (*end == '\0') {
      calibrateRange(distanceCm, now);
      return;
    }
  } else if (serialLength == 1 && serialLine[0] == 'r') {
#if ENABLE_PERSON_GEOLOCATION
    personNavigation.clearCalibration();
#endif
    calibratedDistanceCm = 0.0f;
    calibratedHeightPx = 0.0f;
    Serial.println("Distance calibration cleared.");
    return;
  } else if (serialLength == 1 && serialLine[0] == 's') {
    targetReportGate.reset();
    targetLocked = false;
    targetSeenBefore = false;
    targetVisible = false;
    trackingActive = false;
    sizeFilterReady = false;
    stableCalibrationFrames = 0;
    sweepPaused = false;
    Serial.println("Search restarted by command; scanning from the current position.");
    return;
  } else if (serialLength == 1 && serialLine[0] == '?') {
    printHelp();
    return;
  }
  Serial.println("Unknown command. Use c <cm>, r, s, or ? and send a newline.");
}

void readSerialCommands(uint32_t now) {
  while (Serial.available()) {
    const char character = static_cast<char>(Serial.read());
    if (character == '\r') {
      continue;
    }
    if (character == '\n') {
      if (serialOverflow) {
        Serial.println("Command too long; discarded.");
      } else {
        handleSerialLine(now);
      }
      serialLength = 0;
      serialOverflow = false;
    } else if (!serialOverflow) {
      if (serialLength < sizeof(serialLine) - 1) {
        serialLine[serialLength++] = character;
      } else {
        serialOverflow = true;
      }
    }
  }
}

// Consume every result so camera result order does not decide the target each frame.
bool selectTarget(camera::Box& selected) {
  bool found = false;
  int bestScore = 0;
  while (huskylens.available()) {
    const HUSKYLENSResult result = huskylens.read();
    if (result.command != COMMAND_RETURN_BLOCK || result.ID != tagId) {
      continue;
    }
    const camera::Box candidate(result.ID, result.xCenter, result.yCenter, result.width,
                                result.height);
    if (!camera::valid(candidate, minimumBoxSizePx) ||
        (targetLocked && !camera::canAssociate(candidate, targetBox, associationMaxJumpPx))) {
      continue;
    }
    const int score = camera::selectionScore(candidate, targetLocked, targetBox);
    if (!found || score < bestScore) {
      selected = candidate;
      bestScore = score;
      found = true;
    }
  }
  return found;
}

void followTarget(const camera::Box& selected, uint32_t now) {
#if ENABLE_PERSON_GEOLOCATION
  const int observedServoPulseUs = pulseUs;
#endif
  const bool acquiring = !targetLocked;
  // Do not continue correcting from stale filtered coordinates after a detection gap.
  if (acquiring || now - lastSeenAt > filterResetGapMs) {
    filteredCenterX = selected.x;
    trackingActive = acquiring;
  } else {
    filteredCenterX = camera::smooth(filteredCenterX, selected.x, centerFilterAlpha);
  }
  if (acquiring) {
    targetReportGate.reset();
    sizeFilterReady = false;
    relativeReferenceHeightPx = 0.0f;
    Serial.printf("Locked learned target ID %d.\n", selected.id);
  }
  targetBox = selected;
  targetLocked = true;
  targetSeenBefore = true;
  targetVisible = true;
  lastSeenAt = now;
  sweepPaused = false;

  const float errorPx = filteredCenterX - imageCenterX;
  const bool centered = errorPx >= -deadbandPx && errorPx <= deadbandPx;
#if ENABLE_PERSON_GEOLOCATION
  const bool fullWidth = camera::left(selected) > 2.0f && camera::right(selected) < 318.0f;
  stableCalibrationFrames =
      centered && fullWidth ? min(stableCalibrationFrames + 1, calibrationMinFrames) : 0;
#else
  if (camera::fullyVisible(selected)) {
    filteredHeightPx = sizeFilterReady
                           ? camera::smooth(filteredHeightPx, selected.height, sizeFilterAlpha)
                           : selected.height;
    sizeFilterReady = true;
    if (relativeReferenceHeightPx == 0.0f) {
      relativeReferenceHeightPx = filteredHeightPx;
    }
    stableCalibrationFrames = centered ? min(stableCalibrationFrames + 1, calibrationMinFrames) : 0;
  } else {
    sizeFilterReady = false;
    stableCalibrationFrames = 0;
  }
#endif

  trackingActive =
      camera::shouldCorrect(errorPx, trackingActive, deadbandPx, resumeDeadbandPx);
  const int nextPulse = trackingActive
                            ? camera::trackingPulse(pulseUs, errorPx, deadbandPx, followDirection,
                                                    followStepUs, minPulseUs, maxPulseUs)
                            : pulseUs;
  if (nextPulse != pulseUs) {
    setServoPulse(nextPulse);
  }
#if ENABLE_PERSON_GEOLOCATION
  const bool settled = millis() - lastServoChangeAt >= personnavconfig::SERVO_SETTLE_MS;
  personNavigation.observe(selected.width, selected.x, observedServoPulseUs, acquiring, now,
                            centered && settled);
#endif
  const bool reportReady = targetReportGate.observe(now, selected.id);
#if ENABLE_PERSON_GEOLOCATION
  navigation::TargetGPS report;
  double relativeBearingDeg = 0.0;
  if (reportReady && personNavigation.copyTargetEstimate(report, relativeBearingDeg)) {
    // Transport-neutral USB serial preview. No LoRa/UART transport is initialized here.
    Serial.printf("TARGET_CONFIRMED,1,%lu,%d,%lu,%.3f,%.2f,%.2f,%.6f,%.6f\n",
                  static_cast<unsigned long>(++targetReportSequence), selected.id,
                  static_cast<unsigned long>(targetReportGate.continuousMs(now)),
                  report.distanceMeters, relativeBearingDeg, report.bearingDeg,
                  report.latitude, report.longitude);
    targetReportGate.markReported();
  }
#else
  (void)reportReady;
#endif
}

void logStatus(uint32_t now) {
  if (now - lastLogAt < 500) {
    return;
  }
  lastLogAt = now;
  if (!targetVisible) {
    Serial.printf("state=%s servo=%d us\n", targetSeenBefore ? "HOLD" : "SEARCH", pulseUs);
    return;
  }
  const float errorPx = filteredCenterX - imageCenterX;
  const bool centered = errorPx >= -deadbandPx && errorPx <= deadbandPx;
  Serial.printf("state=%s id=%d box=(%.1f,%.1f,%d,%d) area=%d px2 cx=%.1f error=%+.1f px "
                "servo=%d us",
                centered ? "CENTERED" : (trackingActive ? "TRACKING" : "HOLD"), targetBox.id, camera::left(targetBox),
                camera::top(targetBox), targetBox.width, targetBox.height, camera::area(targetBox),
                filteredCenterX, errorPx, pulseUs);
  Serial.printf(" confirmed_ms=%lu report=%s",
                static_cast<unsigned long>(targetReportGate.continuousMs(now)),
                targetReportGate.reported() ? "CREATED" :
                    (targetReportGate.ready(now) ? "WAITING_FOR_VALID_POSITION" : "CONFIRMING"));
#if ENABLE_PERSON_GEOLOCATION
  personNavigation.print(now);
#else
  if (!sizeFilterReady) {
    Serial.println(" range=unavailable(clipped)");
    return;
  }
  const float rangeCm =
      camera::estimateRange(calibratedDistanceCm, calibratedHeightPx, filteredHeightPx);
  if (camera::positiveFinite(rangeCm)) {
    Serial.printf(" range_cm=%.1f", rangeCm);
  } else {
    Serial.print(" range_cm=uncalibrated");
  }
  const float relativeRange =
      camera::estimateRange(1.0f, relativeReferenceHeightPx, filteredHeightPx);
  Serial.printf(" relative_range=%.2fx height_filtered=%.1f px\n", relativeRange, filteredHeightPx);
#endif
}

void setup() {
  Serial.begin(115200);

#if ESP_ARDUINO_VERSION_MAJOR >= 3
  const bool pwmReady = ledcAttach(servoPin, 50, pwmBits);
#else
  const bool pwmReady = ledcSetup(pwmChannel, 50, pwmBits) > 0;
  if (pwmReady) {
    ledcAttachPin(servoPin, pwmChannel);
  }
#endif

  if (!pwmReady) {
    Serial.println("PWM initialization failed.");
    while (true) {
      delay(1000);
    }
  }

  setServoPulse(centerPulseUs);
  Wire.begin(21, 22);

  while (!huskylens.begin(Wire)) {
    Serial.println("HuskyLens not found. Check I2C mode, wiring, and power.");
    delay(1000);
  }

#if ENABLE_PERSON_GEOLOCATION
  const protocolAlgorithm algorithm = ALGORITHM_OBJECT_RECOGNITION;
#else
  const protocolAlgorithm algorithm = ALGORITHM_TAG_RECOGNITION;
#endif
  if (!huskylens.writeAlgorithm(algorithm)) {
    Serial.println("Failed to select target recognition mode.");
    while (true) {
      delay(1000);
    }
  }

#if ENABLE_PERSON_GEOLOCATION
  personNavigation.begin();
  Serial.println("Ready. Show the person learned as ID 1 in Object Recognition mode.");
#else
  Serial.println("Ready. Show the learned AprilTag with ID 1.");
#endif
  printHelp();
}

void loop() {
  const uint32_t now = millis();
#if ENABLE_PERSON_GEOLOCATION
  personNavigation.poll(now);
#endif
  readSerialCommands(now);
  if (now - lastStepAt < stepIntervalMs) {
    return;
  }
  lastStepAt = now;

  targetVisible = false;
  // A communication failure holds the last command and invalidates fresh-range reporting.
  if (!huskylens.requestBlocks(tagId)) {
    targetReportGate.missing();
    cameraResponsive = false;
    trackingActive = false;
    stableCalibrationFrames = 0;
    if (now - lastLogAt >= 1000) {
      Serial.println("HuskyLens did not respond to the I2C request.");
      lastLogAt = now;
    }
    return;
  }
  cameraResponsive = true;
  const uint32_t frameAt = millis();
  if (targetLocked && frameAt - lastSeenAt >= lostWaitMs) {
    targetLocked = false;
    trackingActive = false;
    sizeFilterReady = false;
    stableCalibrationFrames = 0;
    Serial.println("Spatial lock expired; holding position and waiting for learned ID 1.");
  }

  camera::Box selected;
  if (selectTarget(selected)) {
    followTarget(selected, frameAt);
  } else {
    targetReportGate.missing();
    trackingActive = false;
    stableCalibrationFrames = 0;
    // Scan only before the first acquisition (or after an explicit 's' command).
    // A missing target must never trigger motion after it has already been found.
    if (!targetSeenBefore) {
      sweep(frameAt);
    }
  }
  logStatus(frameAt);
}
