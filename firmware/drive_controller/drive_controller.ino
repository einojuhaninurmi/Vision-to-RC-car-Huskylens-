#include <Arduino.h>
#include <ESP32Servo.h>
#include <GroveLoRaESP32.h>
#include <stdio.h>
#include <string.h>

// Preserve the user's existing motor and steering wiring.
constexpr int ENA = 14, IN1 = 26, IN2 = 27;
constexpr int ENB = 32, IN3 = 33, IN4 = 25;
constexpr int STEERING_PIN = 2;
constexpr int CAMERA_RX = 18;
constexpr uint32_t FAILSAFE_MS = 1000;
constexpr uint32_t TELEMETRY_GAP_MS = 1000;
constexpr uint32_t TX_TIMEOUT_MS = 2000;
constexpr size_t PACKET_CAPACITY = RH_RF95_MAX_MESSAGE_LEN + 1;
constexpr unsigned QUEUE_SIZE = 4;

Servo steeringServo;
RH_RF95<HardwareSerial> rf95(Serial2);
uint32_t lastDriveAt = 0, lastTelemetryAt = 0, txStartedAt = 0;
bool failsafeActive = true, txActive = false;
char inputLine[PACKET_CAPACITY] = {};
size_t inputLength = 0;
bool inputOverflow = false;
char queued[QUEUE_SIZE][PACKET_CAPACITY] = {};
unsigned queueHead = 0, queueCount = 0;

void applyDrive(int dir, int leftSpeed, int rightSpeed, int servoAngle) {
  steeringServo.write(constrain(servoAngle, 0, 180));
  digitalWrite(IN1, dir == 1 ? HIGH : LOW);
  digitalWrite(IN2, dir == -1 ? HIGH : LOW);
  digitalWrite(IN3, dir == 1 ? HIGH : LOW);
  digitalWrite(IN4, dir == -1 ? HIGH : LOW);
  analogWrite(ENA, dir == 0 ? 0 : constrain(leftSpeed, 0, 255));
  analogWrite(ENB, dir == 0 ? 0 : constrain(rightSpeed, 0, 255));
}

void checkFailsafe() {
  if (!failsafeActive && uint32_t(millis() - lastDriveAt) >= FAILSAFE_MS) {
    applyDrive(0, 0, 0, 75);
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
  steeringServo.setPeriodHertz(50);
  steeringServo.attach(STEERING_PIN, 500, 2400);
  applyDrive(0, 0, 0, 75);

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
      int dir, left, right, angle;
      char extra;
      // Target messages can never become drive commands.
      const int fields = sscanf(reinterpret_cast<char*>(buffer), "%d,%d,%d,%d %c",
                                &dir, &left, &right, &angle, &extra);
      if (fields == 4 && dir >= -1 && dir <= 1 && left >= 0 && left <= 255 &&
          right >= 0 && right <= 255 && angle >= 0 && angle <= 180) {
        applyDrive(dir, left, right, angle);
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
