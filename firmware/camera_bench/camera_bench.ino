/*
 * ESP32 Robot Car - Camera and Navigation Bench
 *
 * HuskyLens K210: I2C SDA -> GPIO21, SCL -> GPIO22.
 * Positional servo: signal -> GPIO27, separate supply, shared ground.
 * Default: learned Object Recognition ID 1 with GPS, DS3231 and BNO085 diagnostics.
 * Set ENABLE_PERSON_GEOLOCATION to 0 for the earlier AprilTag-only bench.
 *
 * Camera yaw references: 1500 us forward, 2200 us 90 degrees left.
 * UART1 TX25 -> drive ESP32 RX18, 115200 baud; no radio is attached to this ESP32.
 * Motion settings: 500-2300 us, 5 us search and 10 us tracking steps.
 * See docs/calibration.md before changing the motion range.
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
#include <string.h>

#include "camera_geometry.h"
#include "target_event_gate.h"
#include "target_telemetry.h"
#include "rolling_count_peak.h"
#include "person_navigation_config.h"

// Combined sensor bench: 1 selects learned Object Recognition ID 1 and live sensor diagnostics.
// Calibration gates stay closed until measured. Set 0 for the earlier AprilTag-only test.
#ifndef ENABLE_PERSON_GEOLOCATION
#define ENABLE_PERSON_GEOLOCATION 1
#endif
#if ENABLE_PERSON_GEOLOCATION
#include "person_navigation.h"
PersonNavigation personNavigation;
#endif

HUSKYLENS huskylens;

// Servo output: 50 Hz PWM, with a 20,000 us period.
constexpr int servoPin = personnavconfig::SERVO_PIN;
constexpr int pwmChannel = 0;  // Used by Arduino-ESP32 2.x.
constexpr int pwmBits = 14;

// Working pulse window. Verify the servo's model-specific limits separately.
constexpr int minPulseUs = 500;
constexpr int maxPulseUs = 2300;
constexpr int centerPulseUs = 1500;
constexpr int stepUs = 5;        // Search increment.
constexpr int followStepUs = 10;  // Tracking increment.

// Search on target loss. Set false to hold after the first acquisition.
constexpr bool continuousSearchTest = true;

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
constexpr uint32_t lostWaitMs = 5000;  // Spatial timeout in the earlier hold mode.
constexpr uint32_t filterResetGapMs = 250;

int pulseUs = centerPulseUs;
int sweepDirection = 1;  // Updated by the last changed automatic tracking command.
bool sweepPaused = false;
bool targetLocked = false;
bool targetSeenBefore = false;  // Cleared only by an explicit search command or reset.
bool trackingActive = false;
bool targetVisible = false;
bool cameraResponsive = false;
bool cameraReady = false;
int detectedBoxCount = 0;
bool detectionCountValid = false;
uint32_t lastDetectionCountAt = 0;
constexpr uint32_t peoplePeakWindowMs = 60000;
camera::RollingCountPeak peopleCountPeak(peoplePeakWindowMs);
bool manualServoHold = false;
bool servoPwmHealthy = false;
bool verboseLogging = false;
bool statusRequested = false;
uint32_t lastDashboardAt = 0;
uint32_t lastCameraProbeAt = 0;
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
#if ENABLE_PERSON_GEOLOCATION
HardwareSerial driveSerial(1);
target::EventGate targetEvents(10000, 1500);
target::IdlePositionGate idlePositions(30000, 250);
const char* lastTargetEvent = "NONE";
uint32_t targetReportSequence = 0;
uint32_t lastSensorLogAt = 0;
#endif
#if ENABLE_PERSON_GEOLOCATION
uint32_t lastServoChangeAt = 0;
bool servoCommandWritten = false;
#endif

// Search policy is shared by the motion branch and both status displays.
bool searchAllowed() {
  return !manualServoHold && (continuousSearchTest || !targetSeenBefore);
}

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
  servoPwmHealthy = ledcWrite(servoPin, duty);
#else
  ledcWrite(pwmChannel, duty);
  servoPwmHealthy = ledcReadFreq(pwmChannel) > 0;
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
  Serial.printf("          p <us> = manual hold (%d..%d); a = resume automatic mode.\n",
                minPulseUs, maxPulseUs);
#if ENABLE_PERSON_GEOLOCATION
  Serial.println("          t = set DS3231 from GPS with configured UTC offset;");
  Serial.println("          d = status; v = raw diagnostics.");
#endif
  Serial.println(continuousSearchTest
                     ? "Continuous search test ON: scan when ID 1 is missing; follow when visible."
                     : "Search test OFF: after acquisition, target loss holds position.");
  Serial.printf("Search step=%d us; tracking step=%d us; nominal update=40 ms.\n",
                stepUs, followStepUs);
  Serial.println("UART reports: first sighting, 10 s target updates; MULTI once per encounter.");
  Serial.println("Empty camera frames: own position every 30 s; packets include capture time.");
  Serial.println("EST positions are provisional; missing GPS/IMU leaves coordinate fields empty.");
}

void calibrateRange(float distanceCm, uint32_t now) {
  if (!camera::positiveFinite(distanceCm)) {
    Serial.println("Use a positive measured distance in cm, for example: c 100");
    return;
  }
#if ENABLE_PERSON_GEOLOCATION
  if (!cameraResponsive || !targetVisible || now - lastSeenAt > calibrationMaxAgeMs ||
      stableCalibrationFrames < calibrationMinFrames ||
      millis() - lastServoChangeAt < personnavconfig::SERVO_SETTLE_MS) {
    Serial.println("Width calibration needs 5 fresh centered updates and 300 ms servo settling.");
    return;
  }
  personNavigation.calibrateWidth(distanceCm, now);
#else
  if (!cameraResponsive || !targetVisible || !sizeFilterReady ||
      now - lastSeenAt > calibrationMaxAgeMs || stableCalibrationFrames < calibrationMinFrames) {
    Serial.println("Calibration needs 5 fresh, fully visible, centered updates.");
    return;
  }
  calibratedDistanceCm = distanceCm;
  calibratedHeightPx = filteredHeightPx;
  Serial.printf("Range calibrated: ID %d, %.1f cm, box height %.1f px (RAM only).\n", targetBox.id,
                calibratedDistanceCm, calibratedHeightPx);
#endif
}

void handleSerialLine(uint32_t now) {
  // Accept whitespace/case variations and p1300 as well as p 1300.
  while (serialLength > 0 &&
         (serialLine[serialLength - 1] == ' ' || serialLine[serialLength - 1] == '\t')) {
    --serialLength;
  }
  size_t leading = 0;
  while (leading < serialLength &&
         (serialLine[leading] == ' ' || serialLine[leading] == '\t')) {
    ++leading;
  }
  if (leading > 0) {
    memmove(serialLine, serialLine + leading, serialLength - leading);
    serialLength -= leading;
  }
  serialLine[serialLength] = '\0';
  if (serialLength == 0) {
    return;
  }
  if (serialLine[0] >= 'A' && serialLine[0] <= 'Z') {
    serialLine[0] += 'a' - 'A';
  }
  if (serialLine[0] == 'c') {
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
    manualServoHold = false;
#if ENABLE_PERSON_GEOLOCATION
    targetEvents.reset();
    idlePositions.reset();
#endif
    targetLocked = false;
    targetSeenBefore = false;
    targetVisible = false;
    trackingActive = false;
    sizeFilterReady = false;
    stableCalibrationFrames = 0;
    sweepPaused = false;
    Serial.println("Search restarted by command; scanning from the current position.");
    return;
  } else if (serialLine[0] == 'p') {
    char* end = nullptr;
    const long requested = strtol(serialLine + 1, &end, 10);
    while (*end == ' ' || *end == '\t') {
      ++end;
    }
    if (*end != '\0' || requested < minPulseUs || requested > maxPulseUs) {
      Serial.printf("Manual pulse refused: use p %d through p %d.\n", minPulseUs, maxPulseUs);
      return;
    }
    manualServoHold = true;
    trackingActive = false;
    stableCalibrationFrames = 0;
    setServoPulse(static_cast<int>(requested));
    Serial.printf("Manual hold: %d us on GPIO%d | PWM write %s | a resumes automatic mode.\n",
                  pulseUs, servoPin, servoPwmHealthy ? "OK" : "FAILED");
    statusRequested = true;
    return;
  } else if (serialLength == 1 && serialLine[0] == 'a') {
    manualServoHold = false;
    trackingActive = false;
    Serial.println(continuousSearchTest ? "Automatic search/follow test resumed."
                                        : "Automatic hold-after-acquisition mode resumed.");
    return;
#if ENABLE_PERSON_GEOLOCATION
  } else if (serialLength == 1 && serialLine[0] == 't') {
    personNavigation.syncClockFromGPS();
    return;
#endif
  } else if (serialLength == 1 && serialLine[0] == 'd') {
    statusRequested = true;
    return;
  } else if (serialLength == 1 && serialLine[0] == 'v') {
    verboseLogging = !verboseLogging;
    statusRequested = true;
    Serial.println(verboseLogging ? "Raw diagnostics ON." : "Raw diagnostics OFF.");
    return;
  } else if (serialLength == 1 && serialLine[0] == '?') {
    printHelp();
    return;
  }
  Serial.printf("Unknown command: [%s]. Try p 1300, a, d, v or ?.\n", serialLine);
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
  detectedBoxCount = 0;
  bool found = false;
  int bestScore = 0;
  while (huskylens.available()) {
    const HUSKYLENSResult result = huskylens.read();
    if (result.command != COMMAND_RETURN_BLOCK || result.ID != tagId) {
      continue;
    }
    const camera::Box candidate(result.ID, result.xCenter, result.yCenter, result.width,
                                result.height);
    // Count valid ID-1 boxes even when they are too small or too far away to follow.
    if (camera::valid(candidate, 1)) {
      ++detectedBoxCount;
    }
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

  trackingActive = !manualServoHold &&
      camera::shouldCorrect(errorPx, trackingActive, deadbandPx, resumeDeadbandPx);
  const int nextPulse = trackingActive
                            ? camera::trackingPulse(pulseUs, errorPx, deadbandPx, followDirection,
                                                    followStepUs, minPulseUs, maxPulseUs)
                            : pulseUs;
  if (nextPulse != pulseUs) {
    // On target loss, search continues in the same pulse direction as this correction.
    // A centered frame, manual hold or clamped zero movement keeps the previous direction.
    sweepDirection = nextPulse > pulseUs ? 1 : -1;
    setServoPulse(nextPulse);
  }
#if ENABLE_PERSON_GEOLOCATION
  const bool settled = millis() - lastServoChangeAt >= personnavconfig::SERVO_SETTLE_MS;
  personNavigation.observe(selected.width, selected.x, observedServoPulseUs, acquiring, now,
                            centered && settled);
#endif
}

#if ENABLE_PERSON_GEOLOCATION
// One newline-terminated line is one complete packet for the drive-board relay.
void serviceTargetUART(uint32_t now, bool selected, int observedPulseUs) {
  const bool ownPositionDue = idlePositions.observe(now, detectedBoxCount == 0);
  const target::Event event = targetEvents.observe(now, detectedBoxCount > 0, detectedBoxCount);
  if (event == target::Event::None && !ownPositionDue) return;

  target::VehicleState vehicle;
  personNavigation.copyVehicleState(vehicle);
  char packet[252];
  int length = 0;
  if (event != target::Event::None) {
    target::Estimate estimate;
    if (selected) {
      const bool settled = uint32_t(millis() - lastServoChangeAt) >=
                           personnavconfig::SERVO_SETTLE_MS;
      personNavigation.copyTelemetry(millis(), observedPulseUs, targetBox.x, settled, estimate);
    }
    length = target::formatEventPacket(packet, sizeof(packet), targetReportSequence + 1,
                                       event, tagId, detectedBoxCount, estimate, vehicle);
  } else {
    length = target::formatPositionPacket(packet, sizeof(packet), vehicle);
  }
  if (length == 0) {
    Serial.println("UART packet refused: length exceeds the radio packet limit.");
    return;
  }
  if (event != target::Event::None) ++targetReportSequence;
  lastTargetEvent = event == target::Event::None ? "POSITION" : target::eventName(event);
  driveSerial.println(packet);
  Serial.print("UART TX: ");
  Serial.println(packet);
}
#endif

// A failed/stale camera frame is unknown, not a measured zero-person frame.
bool detectionCountFresh(uint32_t now) {
  return cameraReady && cameraResponsive && detectionCountValid &&
         uint32_t(now - lastDetectionCountAt) <= filterResetGapMs;
}

void printDetectionCount(uint32_t now) {
#if ENABLE_PERSON_GEOLOCATION
  const char* label = "PEOPLE";  // Teach the person class as ID 1 in Object Recognition.
#else
  const char* label = "TAGS";
#endif
  if (detectionCountFresh(now)) {
    Serial.printf("%-7s: %d detected boxes | learned ID %d\n", label, detectedBoxCount, tagId);
  } else {
    Serial.printf("%-7s: unavailable (camera frame missing or stale)\n", label);
  }
  const int peak = peopleCountPeak.maximum(now);
  if (peak >= 0) {
    Serial.printf("PEAK60S: %d detected boxes | max simultaneous / last 60 s\n", peak);
  } else {
    Serial.println("PEAK60S: unavailable (no camera observations in the last 60 s)");
  }
}

void logStatus(uint32_t now) {
  if (!verboseLogging || now - lastLogAt < 500) {
    return;
  }
  lastLogAt = now;
  if (!targetVisible) {
    const char* state = manualServoHold ? "MANUAL_HOLD" :
                            (searchAllowed() ? "SEARCH" : "HOLD");
    Serial.printf("state=%s servo=%d us\n", state, pulseUs);
    return;
  }
  const float errorPx = filteredCenterX - imageCenterX;
  const bool centered = errorPx >= -deadbandPx && errorPx <= deadbandPx;
  Serial.printf("state=%s id=%d box=(%.1f,%.1f,%d,%d) area=%d px2 cx=%.1f error=%+.1f px "
                "servo=%d us",
                manualServoHold ? "MANUAL_HOLD" :
                    (centered ? "CENTERED" : (trackingActive ? "TRACKING" : "HOLD")),
                targetBox.id, camera::left(targetBox),
                camera::top(targetBox), targetBox.width, targetBox.height, camera::area(targetBox),
                filteredCenterX, errorPx, pulseUs);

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


void printDashboard(uint32_t now) {
  if (!statusRequested && now - lastDashboardAt < 2000) {
    return;
  }
  lastDashboardAt = now;
  statusRequested = false;
  Serial.printf("\n--- BENCH | %lu s ---\n", static_cast<unsigned long>(now / 1000));
  const bool visible = cameraResponsive && targetVisible && now - lastSeenAt <= 250;
  if (!cameraReady) {
    Serial.println("CAMERA : NOT READY | checking I2C connection");
  } else if (visible) {
    Serial.printf("CAMERA : ID %d | center %.1f/160 px | error %+.1f px | %s\n",
                  targetBox.id, filteredCenterX, filteredCenterX - imageCenterX,
                  trackingActive ? "CENTERING" : "HOLDING");
  } else {
    Serial.printf("CAMERA : no selected ID 1 target | %s\n",
                  searchAllowed() ? "SEARCHING" : "HOLDING POSITION");
  }
  printDetectionCount(now);
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  const double frequency = ledcReadFreq(servoPin);
#else
  const double frequency = ledcReadFreq(pwmChannel);
#endif
  Serial.printf("SERVO  : GPIO%d | command %d us | PWM %s, %.0f Hz | %s\n",
                servoPin, pulseUs, servoPwmHealthy && frequency > 0 ? "ACTIVE" : "ERROR",
                frequency, manualServoHold ? "MANUAL" : "AUTO");
  Serial.println("         PWM status is software feedback; physical motion is not measured.");
  Serial.printf("TEST   : continuous search %s | %d..%d us | scan %d us / follow %d us\n",
                continuousSearchTest ? "ON" : "OFF", minPulseUs, maxPulseUs, stepUs, followStepUs);
#if ENABLE_PERSON_GEOLOCATION
  personNavigation.printSensors(now);
  if (visible) {
    personNavigation.printTargetSummary(now);
  }
  Serial.printf("REPORT : UART TX25 -> drive RX18 | seq=%lu last=%s | target 10 s / idle position 30 s\n",
                static_cast<unsigned long>(targetReportSequence), lastTargetEvent);
#else
  Serial.println("MODE   : AprilTag-only; navigation sensors disabled");
#endif
}

bool initializeCamera(uint32_t now) {
  lastCameraProbeAt = now;
  cameraReady = false;
  cameraResponsive = false;
  detectionCountValid = false;
  if (!huskylens.begin(Wire)) {
    Serial.println("HuskyLens unavailable; holding servo, retrying in 1 s. Sensor logs continue.");
    return false;
  }
#if ENABLE_PERSON_GEOLOCATION
  const protocolAlgorithm algorithm = ALGORITHM_OBJECT_RECOGNITION;
#else
  const protocolAlgorithm algorithm = ALGORITHM_TAG_RECOGNITION;
#endif
  cameraReady = huskylens.writeAlgorithm(algorithm);
  Serial.println(cameraReady ? "HuskyLens ready; waiting for learned ID 1."
                             : "HuskyLens algorithm selection failed; retrying in 1 s.");
  return cameraReady;
}

void setup() {
  Serial.begin(115200);

#if ENABLE_PERSON_GEOLOCATION
  personNavigation.beginGPSAndClock();
  driveSerial.begin(personnavconfig::DRIVE_UART_BAUD, SERIAL_8N1, -1,
                    personnavconfig::DRIVE_UART_TX);
  Serial.println("Camera UART: TX25 -> drive RX18, 115200 baud, newline packets.");
#else
  Wire.begin(personnavconfig::I2C_SDA, personnavconfig::I2C_SCL);
  Wire.setTimeOut(50);
#endif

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
  Serial.printf("Bench pins: servo=%d, I2C SDA=%d SCL=%d.\n",
                servoPin, personnavconfig::I2C_SDA, personnavconfig::I2C_SCL);
#if ENABLE_PERSON_GEOLOCATION
  personNavigation.beginIMU();
  Serial.println("Combined bench: Object Recognition, learned ID 1; compact status every 2 s.");
#else
  Serial.println("Camera-only bench: learned AprilTag ID 1.");
#endif
  initializeCamera(millis());
  printHelp();
}

void loop() {
  const uint32_t now = millis();
#if ENABLE_PERSON_GEOLOCATION
  personNavigation.poll(now);
  targetEvents.missing(now);
  if (verboseLogging && now - lastSensorLogAt >= 1000) {
    lastSensorLogAt = now;
    personNavigation.printSensors(now, true);
  }
#endif
  readSerialCommands(now);
  printDashboard(now);
  if (!cameraReady) {
    if (now - lastCameraProbeAt >= 1000) {
      initializeCamera(now);
    }
    return;
  }
  if (now - lastStepAt < stepIntervalMs) {
    return;
  }
  lastStepAt = now;

  targetVisible = false;
  // A communication failure holds the last command and invalidates fresh-range reporting.
  if (!huskylens.requestBlocks(tagId)) {
    detectionCountValid = false;
#if ENABLE_PERSON_GEOLOCATION
    idlePositions.reset();
#endif
    cameraResponsive = false;
    cameraReady = false;
    lastCameraProbeAt = millis();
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
    Serial.println("Spatial lock expired; old box association released.");
  }

  camera::Box selected;
  const bool selectedTargetFound = selectTarget(selected);
  lastDetectionCountAt = frameAt;
  detectionCountValid = true;
  peopleCountPeak.observe(detectedBoxCount, frameAt);
  const int frameServoPulseUs = pulseUs;
  if (selectedTargetFound) {
    followTarget(selected, frameAt);
  } else {
    trackingActive = false;
    stableCalibrationFrames = 0;
    // Test mode resumes search immediately. Manual hold and camera failures still hold PWM.
    if (searchAllowed()) {
      if (continuousSearchTest && targetLocked) {
        targetLocked = false;
        sizeFilterReady = false;
            sweepPaused = false;
        Serial.printf("Target lost; resuming search (%+d us steps).\n",
                      sweepDirection * stepUs);
      }
      sweep(frameAt);
    }
  }
#if ENABLE_PERSON_GEOLOCATION
  serviceTargetUART(frameAt, selectedTargetFound, frameServoPulseUs);
#else
  (void)frameServoPulseUs;
#endif
  logStatus(frameAt);
}
