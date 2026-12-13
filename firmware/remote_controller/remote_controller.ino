#include <Arduino.h>
#include <Bluepad32.h>
#include <GroveLoRaESP32.h>

constexpr uint32_t SEND_INTERVAL_MS = 400;
constexpr uint16_t TX_TIMEOUT_MS = 500;
constexpr int STEERING_CENTER = 75;
RH_RF95<HardwareSerial> radio(Serial2);
uint32_t lastSendAt = 0, lastInputAt = 0;
ControllerPtr gamepad = nullptr;

void onConnected(ControllerPtr controller) {
  if (!gamepad && controller->isGamepad()) {
    gamepad = controller;
    lastInputAt = millis();
  }
}

void onDisconnected(ControllerPtr controller) {
  if (gamepad == controller) gamepad = nullptr;
}

void setup() {
  Serial.begin(115200);
  Serial2.begin(57600, SERIAL_8N1, 16, 17);
  if (!radio.init()) {
    Serial.println("LoRa initialization failed.");
    while (true) delay(1000);
  }
  radio.setFrequency(433.0);
  radio.setModemConfig(RH_RF95<HardwareSerial>::Bw125Cr45Sf128);
  radio.setPreambleLength(8);
  radio.setModeRx();
  BP32.setup(&onConnected, &onDisconnected);
  BP32.enableVirtualDevice(false);
}

void loop() {
  if (BP32.update() && gamepad && gamepad->hasData()) lastInputAt = millis();
  if (radio.available()) {
    uint8_t message[RH_RF95_MAX_MESSAGE_LEN];
    uint8_t length = sizeof(message);
    if (radio.recv(message, &length)) {
      Serial.write(message, length);
      Serial.println();
    }
  }

  if (uint32_t(millis() - lastSendAt) < SEND_INTERVAL_MS) {
    delay(1);
    return;
  }
  lastSendAt = millis();
  int direction = 0, left = 0, right = 0, steering = STEERING_CENTER;
  if (gamepad && gamepad->isConnected() && uint32_t(millis() - lastInputAt) < 1000) {
    int y = constrain(-gamepad->axisY() / 4, -128, 127);
    int x = constrain(gamepad->axisX() / 4, -128, 127);
    if (abs(y) <= 10) y = 0;
    if (abs(x) <= 10) x = 0;
    steering = x >= 0 ? map(x, 0, 127, STEERING_CENTER, 0)
                      : map(x, -128, 0, 180, STEERING_CENTER);
    const int speed = map(abs(y), 0, 128, 0, 255);
    left = right = speed;
    if (x > 50) {
      left = constrain(speed * 12 / 10, 0, 255);
      right = speed * 6 / 10;
    } else if (x < -50) {
      left = speed * 6 / 10;
      right = constrain(speed * 12 / 10, 0, 255);
    }
    direction = y > 0 ? 1 : y < 0 ? -1 : 0;
  }

  char message[32];
  const int length = snprintf(message, sizeof(message), "%d,%d,%d,%d",
                              direction, left, right, steering);
  if (length > 0 && static_cast<size_t>(length) < sizeof(message) &&
      radio.send(reinterpret_cast<uint8_t*>(message), static_cast<uint8_t>(length))) {
    if (!radio.waitPacketSent(TX_TIMEOUT_MS)) {
      radio.write(RH_RF95_REG_12_IRQ_FLAGS, 0xff);
    }
    radio.setModeIdle();
    radio.setModeRx();
  }
  delay(1);
}
