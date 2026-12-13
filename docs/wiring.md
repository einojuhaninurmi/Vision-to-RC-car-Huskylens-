# Wiring

Pin numbers are ESP32 GPIO numbers. Connect all grounds. Use 3.3 V GPIO logic.
The same pin number on two different ESP32 boards is a separate connection.

## Camera ESP32

| Device signal | Camera ESP32 |
| --- | --- |
| HuskyLens SDA / SCL | GPIO21 / GPIO22 |
| HuskyLens VCC / GND | 5 V / GND |
| DS3231 SDA / SCL | GPIO21 / GPIO22, shared I2C bus |
| DS3231 VCC / GND | 3V3 / GND |
| GT-U7 TXD / RXD | GPIO16 RX / GPIO17 TX, UART2 at 9600 |
| GT-U7 VCC / GND | 5 V / GND |
| Camera servo signal | GPIO27 |
| Camera servo power | Separate rated supply, common GND |
| BNO085 SCK / MISO / MOSI | GPIO18 / GPIO19 / GPIO23 |
| BNO085 CS / INT / RST | GPIO13 / GPIO32 / GPIO33 |
| BNO085 VIN / P0 / P1 | 3V3 |
| BNO085 GND | GND |
| Camera UART TX | GPIO25 -> drive GPIO18 RX, 115200 |

The BNO085 is the Adafruit breakout in SPI mode. P0 and P1 must be high before
power-on. HuskyLens and DS3231 share the I2C lines; the IMU uses SPI.

## Drive ESP32

| Signal | Drive ESP32 |
| --- | --- |
| Grove LoRa TX | GPIO16 RX |
| Grove LoRa RX | GPIO17 TX |
| Grove LoRa VCC / GND | 3V3 / GND |
| Camera UART input | GPIO18 RX <- camera GPIO25 TX |
| Left L298N ENA / IN1 / IN2 | GPIO14 / GPIO26 / GPIO27 |
| Right L298N ENB / IN3 / IN4 | GPIO32 / GPIO33 / GPIO25 |
| Steering servo signal | GPIO2 |
| FPV camera power | Board 5 V and GND |

The radio uses UART2 at 57600 baud; the camera link uses UART1. Both radio UART
wires are required. The camera board has no LoRa radio.

Steering uses a 50 Hz PWM timer; motor enable outputs use a separate 1 kHz timer.
The steering center is 75 degrees, with 500–2400 us pulse limits. Camera pan and
vehicle steering have different calibrations.

Power motors through the motor driver's rated motor supply. If the driver has
ENA/ENB enable jumpers, remove those jumpers when using the GPIO PWM connections.
Power servos from a suitable supply with common ground.

## Remote ESP32

| Signal | Remote ESP32 |
| --- | --- |
| Grove LoRa TX / RX | GPIO16 RX / GPIO17 TX |
| Grove LoRa VCC / GND | 3V3 / GND |
| Computer | USB, 115200 baud |
| DualShock 4 | Bluetooth via Bluepad32 |

Seeed specifies 3.3 V or 5 V supply support for the Grove UART module; these
tables use 3.3 V. See the [module pinout](https://wiki.seeedstudio.com/Grove_LoRa_Radio/#hardware-overview).

## FPV

The analog 5.8 GHz camera sends video directly to the FPV goggles. The drive
board supplies the camera's 5 V/GND only. Video does not travel through an ESP32
GPIO or the LoRa link.
