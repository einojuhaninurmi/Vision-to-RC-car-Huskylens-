#include <Arduino.h>
#include <Wire.h>
#include <HUSKYLENS.h>
#include <esp_arduino_version.h>

HUSKYLENS huskylens;

constexpr int servoPin = 4;
constexpr int pwmChannel = 0;
constexpr int pwmBits = 14;

constexpr int minPulseUs = 500;
constexpr int maxPulseUs = 2000;
constexpr int centerPulseUs = 1500;
constexpr int stepUs = 2;

constexpr int tagId = 1;
constexpr int imageCenterX = 160;
constexpr int deadbandPx = 15;
constexpr int followDirection = -1;  // Vaihda arvoon -1, jos suunta on väärä.

constexpr int followStepUs = 3;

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

void setServoPulse(int requestedUs) {
  pulseUs = constrain(requestedUs, minPulseUs, maxPulseUs);
  const uint32_t duty = uint32_t(pulseUs) * (1UL << pwmBits) / 20000;

#if ESP_ARDUINO_VERSION_MAJOR >= 3
  ledcWrite(servoPin, duty);
#else
  ledcWrite(pwmChannel, duty);
#endif
}

void sweep(uint32_t now) {
  if (sweepPaused) {
    if (now - pauseStartedAt < endPauseMs) return;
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
  if (pwmReady) ledcAttachPin(servoPin, pwmChannel);
#endif

  if (!pwmReady) {
    Serial.println("PWM-alustus epaonnistui.");
    while (true) delay(1000);
  }

  setServoPulse(centerPulseUs);
  Wire.begin(21, 22);

  while (!huskylens.begin(Wire)) {
    Serial.println("HuskyLensiä ei löydy. Tarkista I2C ja virta.");
    delay(1000);
  }

  if (!huskylens.writeAlgorithm(ALGORITHM_TAG_RECOGNITION)) {
    Serial.println("Tag Recognition -tilan valinta epaonnistui.");
    while (true) delay(1000);
  }

  Serial.println("Valmis. Nayta kameralle opetettu AprilTag, ID 1.");
}

void loop() {
  const uint32_t now = millis();
  if (now - lastStepAt < stepIntervalMs) return;
  lastStepAt = now;

  if (!huskylens.requestBlocks(tagId)) {
    if (now - lastLogAt >= 1000) {
      Serial.println("HuskyLens ei vastaa I2C-pyyntoon.");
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

    if (abs(errorPx) > deadbandPx) {
      const int direction = errorPx > 0 ? 1 : -1;
      setServoPulse(pulseUs + followDirection * direction * stepUs);
    }

    if (now - lastLogAt >= 500) {
      Serial.printf("AprilTag ID %d, x=%d, servo=%d us\n",
                    tag.ID, tag.xCenter, pulseUs);
      lastLogAt = now;
    }
    return;
  }

  if (!tagSeenBefore || now - lastSeenAt >= lostWaitMs) {
    sweep(now);
  }
}