#include <TinyGPSPlus.h>
#include <Wire.h>
#include <RTClib.h>

// GPS/RTC reference based on the user's physically working sketch.
// Keep this standalone; its one-second wait is not used by camera_bench.
constexpr int GPS_RX_PIN = 16;  // GT-U7 TXD -> ESP32 GPIO16.
constexpr int GPS_TX_PIN = 17;  // GT-U7 RXD -> ESP32 GPIO17.
constexpr int LOCAL_UTC_OFFSET_HOURS = 2;  // Winter +2, summer +3; set manually.

HardwareSerial GPSSerial(2);
TinyGPSPlus gps;
RTC_DS3231 rtc;

void printTwoDigits(uint8_t value) {
  if (value < 10) {
    Serial.print('0');
  }
  Serial.print(value);
}

void setup() {
  Serial.begin(115200);
  GPSSerial.begin(9600, SERIAL_8N1, GPS_RX_PIN, GPS_TX_PIN);
  Wire.begin(21, 22);
  Serial.println("GPS/RTC reference starting: RX16/TX17, SDA21/SCL22.");

  if (!rtc.begin()) {
    Serial.println("DS3231 not found. Check I2C wiring and power.");
    while (true) {
      delay(10);
    }
  }
}

void loop() {
  while (GPSSerial.available() > 0) {
    gps.encode(GPSSerial.read());
  }

  if (gps.location.isUpdated() && gps.location.isValid()) {
    if (gps.time.isValid() && gps.date.isValid() && gps.date.year() > 2020) {
      const DateTime utc(gps.date.year(), gps.date.month(), gps.date.day(),
                         gps.time.hour(), gps.time.minute(), gps.time.second());
      if (utc.isValid()) {
        const DateTime localTime = utc + TimeSpan(0, LOCAL_UTC_OFFSET_HOURS, 0, 0);
        if (localTime.isValid()) {
          rtc.adjust(localTime);
        }
      }
    }

    const DateTime now = rtc.now();
    printTwoDigits(now.day());
    Serial.print('.');
    printTwoDigits(now.month());
    Serial.print('.');
    Serial.print(now.year());
    Serial.print(' ');
    printTwoDigits(now.hour());
    Serial.print(':');
    printTwoDigits(now.minute());
    Serial.print(':');
    printTwoDigits(now.second());
    Serial.print(',');
    Serial.print(gps.location.lat(), 6);
    Serial.print(',');
    Serial.println(gps.location.lng(), 6);
    delay(1000);
  }
}
