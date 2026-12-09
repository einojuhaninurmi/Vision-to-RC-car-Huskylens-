#include <Arduino.h>

// User-reported working wiring: GT-U7 TXD -> GPIO16, RXD -> GPIO17.
// Keep GPIO27 reserved for the servo. This sketch does not drive it.
constexpr int GPS_RX_PIN = 16;
constexpr int GPS_TX_PIN = 17;
constexpr uint32_t GPS_BAUD = 9600;
constexpr uint32_t USB_BAUD = 115200;

HardwareSerial gpsSerial(2);
uint32_t receivedBytes = 0;
uint32_t lastByteAt = 0;
uint32_t lastStatusAt = 0;
bool dataSeen = false;

void setup() {
  Serial.begin(USB_BAUD);
  gpsSerial.setRxBufferSize(2048);
  gpsSerial.begin(GPS_BAUD, SERIAL_8N1, GPS_RX_PIN, GPS_TX_PIN);

  Serial.println();
  Serial.println("GPS RAW TEST | USB 115200 baud | GPS 9600 baud");
  Serial.println("WIRING: GPS TXD -> GPIO16; RXD -> GPIO17; common GND.");
  Serial.println("Raw GPS messages are printed even without a position fix.");
  Serial.println("No GPS configuration commands are sent.");
  Serial.println("Camera, servo, IMU and RTC are not initialized by this test.");
}

void loop() {
  while (gpsSerial.available() > 0) {
    const int incoming = gpsSerial.read();
    if (incoming < 0) {
      break;
    }
    Serial.write(static_cast<uint8_t>(incoming));
    ++receivedBytes;
    lastByteAt = millis();
    dataSeen = true;
  }

  const uint32_t now = millis();
  // Avoid inserting status text into the normal stream of NMEA sentences.
  if (now - lastStatusAt >= 5000 && (!dataSeen || now - lastByteAt >= 3000)) {
    lastStatusAt = now;
    Serial.println();
    if (!dataSeen) {
      Serial.println("GPS: NO UART DATA | check power, GND, TXD -> GPIO16 and 9600 baud.");
    } else {
      Serial.printf("GPS: UART SILENT | bytes received %lu | last byte %lu ms ago\n",
                    static_cast<unsigned long>(receivedBytes),
                    static_cast<unsigned long>(now - lastByteAt));
    }
  }
}
