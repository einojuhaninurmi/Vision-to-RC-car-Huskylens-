# GroveLoRaESP32

ESP32 adaptation of Seeed Studio's UART Grove LoRa driver.

Copy this directory into your Arduino sketchbook's `libraries` directory, then
restart Arduino IDE. Include `GroveLoRaESP32.h` in the drive and remote sketches.

This is the UART adapter for Grove radio modules, not the generic SPI RadioHead
driver. It retains the upstream RF95 transport and HardwareSerial template
instantiation, with the ESP32 atomic-header compatibility fix.

Upstream: https://github.com/Seeed-Studio/Grove_LoRa_433MHz_and_915MHz_RF

The original copyright notices and [MIT license](LICENSE) are retained.

UART register reads have a 100 ms timeout and clear incomplete response buffers.
The availability count uses int so a full UART buffer cannot wrap to zero.
