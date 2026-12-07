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
#include <HUSKYLENS.h>
#include <esp_arduino_version.h>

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
constexpr int deadbandPx = 15;
constexpr int followDirection = -1;  // Reverse the sign if tracking increases the image error.

// Motion timing, in milliseconds.
constexpr uint32_t stepIntervalMs = 40;
constexpr uint32_t endPauseMs = 1000;
constexpr uint32_t lostWaitMs = 5000;

int pulseUs = centerPulseUs;
int sweepDirection = 1;
bool sweepPaused = false;
bool tagSeenBefore = false;

uint32_t lastStepAt = 0;
uint32_t lastSeenAt = 0;
uint32_t pauseStartedAt = 0;
uint32_t lastLogAt = 0;

// Every motion command is clamped to the configured working window.
void setServoPulse(int requestedUs) {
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

  if (!huskylens.writeAlgorithm(ALGORITHM_TAG_RECOGNITION)) {
    Serial.println("Failed to select Tag Recognition mode.");
    while (true) {
      delay(1000);
    }
  }

  Serial.println("Ready. Show the learned AprilTag with ID 1.");
}

void loop() {
  const uint32_t now = millis();
  if (now - lastStepAt < stepIntervalMs) {
    return;
  }
  lastStepAt = now;

  // A communication failure holds the last command and skips motion updates.
  if (!huskylens.requestBlocks(tagId)) {
    if (now - lastLogAt >= 1000) {
      Serial.println("HuskyLens did not respond to the I2C request.");
      lastLogAt = now;
    }
    return;
  }

  if (huskylens.available()) {
    const HUSKYLENSResult tag = huskylens.read();
    const int errorPx = tag.xCenter - imageCenterX;

    tagSeenBefore = true;
    lastSeenAt = now;
    sweepPaused = false;

    // Keep tracking speed independent of the slower search increment.
    if (abs(errorPx) > deadbandPx) {
      const int direction = errorPx > 0 ? 1 : -1;
      setServoPulse(pulseUs + followDirection * direction * followStepUs);
    }

    if (now - lastLogAt >= 500) {
      Serial.printf("AprilTag ID %d, x=%d, servo=%d us\n", tag.ID, tag.xCenter, pulseUs);
      lastLogAt = now;
    }
    return;
  }

  // Search immediately before the first sighting; otherwise hold for 5 seconds.
  if (!tagSeenBefore || now - lastSeenAt >= lostWaitMs) {
    sweep(now);
  }
}
