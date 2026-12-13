#include <Arduino.h>
#include <esp_arduino_version.h>
#include "drive_commands.h"
#include <GroveLoRaESP32.h>
#include <stdio.h>
#include <string.h>

// Drive board pins.
constexpr int ENA = 14, IN1 = 26, IN2 = 27;
constexpr int ENB = 32, IN3 = 33, IN4 = 25;
constexpr int STEERING_PIN = 2;
constexpr int CAMERA_RX = 18;
constexpr uint32_t FAILSAFE_MS = 1000;
constexpr uint32_t TELEMETRY_GAP_MS = 1000;
constexpr uint32_t TX_TIMEOUT_MS = 2000;
constexpr size_t PACKET_CAPACITY = RH_RF95_MAX_MESSAGE_LEN + 1;
constexpr unsigned QUEUE_SIZE = 4;

constexpr int STEERING_CHANNEL = 0;
constexpr int LEFT_CHANNEL = 2, RIGHT_CHANNEL = 3;
constexpr int STEERING_CENTER = 75;
// Channels 0/1 use timer 0; channels 2/3 use timer 1.
constexpr int SERVO_BITS = 14, MOTOR_BITS = 8;
RH_RF95<HardwareSerial> rf95(Serial2);
uint32_t lastDriveAt = 0, lastTelemetryAt = 0, txStartedAt = 0;
bool failsafeActive = true, txActive = false;
char inputLine[PACKET_CAPACITY] = {};
size_t inputLength = 0;
bool inputOverflow = false;
char queued[QUEUE_SIZE][PACKET_CAPACITY] = {};
unsigned queueHead = 0, queueCount = 0;

bool initializePWM() {
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  return ledcAttachChannel(STEERING_PIN, 50, SERVO_BITS, STEERING_CHANNEL) &&
         ledcAttachChannel(ENA, 1000, MOTOR_BITS, LEFT_CHANNEL) &&
         ledcAttachChannel(ENB, 1000, MOTOR_BITS, RIGHT_CHANNEL);
#else
  if (ledcSetup(STEERING_CHANNEL, 50, SERVO_BITS) <= 0 ||
      ledcSetup(LEFT_CHANNEL, 1000, MOTOR_BITS) <= 0 ||
      ledcSetup(RIGHT_CHANNEL, 1000, MOTOR_BITS) <= 0) return false;
  ledcAttachPin(STEERING_PIN, STEERING_CHANNEL);
  ledcAttachPin(ENA, LEFT_CHANNEL);
  ledcAttachPin(ENB, RIGHT_CHANNEL);
  return true;
#endif
}

void applyDrive(int dir, int leftSpeed, int rightSpeed, int servoAngle) {
  const int pulseUs = map(constrain(servoAngle, 0, 180), 0, 180, 500, 2400);
  const uint32_t servoDuty = uint32_t(pulseUs) * (1UL << SERVO_BITS) / 20000;
  const uint32_t leftDuty = dir == 0 ? 0 : constrain(leftSpeed, 0, 255);
  const uint32_t rightDuty = dir == 0 ? 0 : constrain(rightSpeed, 0, 255);
  digitalWrite(IN1, dir == 1 ? HIGH : LOW);
  digitalWrite(IN2, dir == -1 ? HIGH : LOW);
  digitalWrite(IN3, dir == 1 ? HIGH : LOW);
  digitalWrite(IN4, dir == -1 ? HIGH : LOW);
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  ledcWrite(STEERING_PIN, servoDuty);
  ledcWrite(ENA, leftDuty);
  ledcWrite(ENB, rightDuty);
#else
  ledcWrite(STEERING_CHANNEL, servoDuty);
  ledcWrite(LEFT_CHANNEL, leftDuty);
  ledcWrite(RIGHT_CHANNEL, rightDuty);
#endif
}

void checkFailsafe() {
  if (!failsafeActive && uint32_t(millis() - lastDriveAt) >= FAILSAFE_MS) {
    applyDrive(0, 0, 0, STEERING_CENTER);
    failsafeActive = true;
    Serial.println("FAILSAFE: no fresh valid drive command; motors stopped.");
  }
}

void readCamera() {
  while (Serial1.available()) {
    const char c = static_cast<char>(Serial1.read());
    if (c == '\r') continue;
    if (c == '\n') {
      if (!inputOverflow && inputLength > 0) {
        inputLine[inputLength] = '\0';
        if (strncmp(inputLine, "TGT,1,", 6) == 0 ||
            strncmp(inputLine, "TGT,2,", 6) == 0 ||
            strncmp(inputLine, "POS,1,", 6) == 0 ||
            strncmp(inputLine, "GPS_TEST,", 9) == 0) {
          if (queueCount < QUEUE_SIZE) {
            const unsigned tail = (queueHead + queueCount) % QUEUE_SIZE;
            memcpy(queued[tail], inputLine, inputLength + 1);
            ++queueCount;
            Serial.print("CAM RX: ");
            Serial.println(inputLine);
          } else {
            Serial.println("CAM packet dropped: telemetry queue full.");
          }
        }
      } else if (inputOverflow) {
        Serial.println("CAM packet dropped: line exceeds LoRa payload limit.");
      }
      inputLength = 0;
      inputOverflow = false;
    } else if (!inputOverflow) {
      if (inputLength < sizeof(inputLine) - 1) inputLine[inputLength++] = c;
      else inputOverflow = true;  // Discard the whole line, never forward a truncated packet.
    }
  }
}

void finishTelemetry(bool success) {
  Serial.println(success ? "LoRa telemetry TX_DONE (local completion)."
                         : "LoRa telemetry TX_TIMEOUT; packet dropped.");
  if (queueCount > 0) {
    queueHead = (queueHead + 1) % QUEUE_SIZE;
    --queueCount;
  }
  txActive = false;
  lastTelemetryAt = millis();
  rf95.setModeIdle();
  rf95.setModeRx();
}

void setup() {
  Serial.begin(115200);
  pinMode(ENA, OUTPUT); pinMode(IN1, OUTPUT); pinMode(IN2, OUTPUT);
  pinMode(ENB, OUTPUT); pinMode(IN3, OUTPUT); pinMode(IN4, OUTPUT);
  digitalWrite(IN1, LOW); digitalWrite(IN2, LOW);
  digitalWrite(IN3, LOW); digitalWrite(IN4, LOW);
  digitalWrite(ENA, LOW); digitalWrite(ENB, LOW);
  if (!initializePWM()) {
    Serial.println("PWM initialization failed; motors stopped.");
    while (true) delay(1000);
  }
  applyDrive(0, 0, 0, STEERING_CENTER);

  Serial1.setRxBufferSize(2048);
  Serial1.begin(115200, SERIAL_8N1, CAMERA_RX, -1);
  Serial2.begin(57600, SERIAL_8N1, 16, 17);
  if (!rf95.init()) {
    Serial.println("LoRa init failed; motors remain stopped.");
    while (true) delay(1000);
  }
  rf95.setFrequency(433.0);
  rf95.setModemConfig(RH_RF95<HardwareSerial>::Bw125Cr45Sf128);
  rf95.setPreambleLength(8);
  rf95.setModeRx();
  Serial.println("DRIVE READY: camera RX18/115200; LoRa 433.0 MHz.");
  Serial.println("Remote must leave a receive window: use 400 ms command interval.");
}

void loop() {
  checkFailsafe();
  readCamera();
  bool receivedDriveCommand = false;

  // available() services Grove TX_DONE notifications without waitPacketSent().
  const bool packetAvailable = rf95.available();
  if (txActive && rf95.mode() != RHGenericDriver::RHModeTx) finishTelemetry(true);
  if (txActive && uint32_t(millis() - txStartedAt) >= TX_TIMEOUT_MS) {
    rf95.write(RH_RF95_REG_12_IRQ_FLAGS, 0xff);
    finishTelemetry(false);
  }

  if (packetAvailable && !txActive) {
    uint8_t buffer[PACKET_CAPACITY];
    uint8_t length = RH_RF95_MAX_MESSAGE_LEN;
    if (rf95.recv(buffer, &length)) {
      buffer[length] = '\0';
      DriveCommand command;
      if (parseDriveCommand(reinterpret_cast<char*>(buffer), command)) {
        applyDrive(command.direction, command.leftSpeed, command.rightSpeed, command.steeringAngle);
        lastDriveAt = millis();
        failsafeActive = false;
        receivedDriveCommand = true;
      }
    }
  }

  checkFailsafe();
  // Reply directly after a command, while the remote is listening.
  // With an active command stream, do not start an unscheduled mid-window transmission.
  const uint32_t now = millis();
  if (!txActive && queueCount > 0 &&
      uint32_t(now - lastTelemetryAt) >= TELEMETRY_GAP_MS &&
      (receivedDriveCommand || failsafeActive)) {
    const size_t length = strlen(queued[queueHead]);
    txStartedAt = now;
    txActive = rf95.send(reinterpret_cast<uint8_t*>(queued[queueHead]),
                         static_cast<uint8_t>(length));
    if (!txActive) finishTelemetry(false);
  }
  delay(1);
}
