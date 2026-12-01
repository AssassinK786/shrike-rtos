#include <Arduino.h>
#include <SPI.h>
#define LED_PIN_MCU 21
#define SHRIKE_NAME "shrike-fi"
#define FPGA_SS 10                // HSPI: SCK 12, MOSI 11, MISO 13 (set up by ShrikeFlash::begin)
// ShrikeFlash keeps its HSPI SPIClass private; the test traffic reuses that same object so the
// pins never change owner (a second SPI host on the same pins would need re-routing per load).
#define private public
#include <Shrike.h>
#undef private
#define BUS fpga._hspi
#define SHRIKE_PRE_FLASH()  do {} while (0)
#define SHRIKE_POST_FLASH() do {} while (0)
#define HAS_BOOT 0
// Own loader with MicroPython's timing (the library waits ~600 ms with SS low before the
// image, which leaves the Shrike-Fi FPGA unconfigured): SS/EN/PWR low 100 ms, EN/PWR high,
// 100 ms, SS high 2 ms, SS low, stream the image at 1.6 MHz mode 0, SS high, 100 ms.
#include <LittleFS.h>
#define CUSTOM_LOADER 1
static bool customFlash(const char *path);
#define EXTRA_BOOT() do {} while (0)
#include "../../common_stage5.h"
static bool customFlash(const char *path) {
  File f = LittleFS.open(path, "r");
  if (!f) { Serial.printf("[loader] cannot open %s\n", path); return false; }
  const uint8_t EN = fpga._en_pin, PWR = fpga._pwr_pin, SS = fpga._ss_pin;
  digitalWrite(SS, LOW); digitalWrite(EN, LOW); digitalWrite(PWR, LOW); delay(100);
  digitalWrite(EN, HIGH); digitalWrite(PWR, HIGH); delay(100);
  digitalWrite(SS, HIGH); delayMicroseconds(2000); digitalWrite(SS, LOW);
  uint32_t t0 = millis(); size_t total = 0; static uint8_t buf[4096]; size_t n;
  fpga._hspi.beginTransaction(SPISettings(1600000, MSBFIRST, SPI_MODE0));
  while ((n = f.read(buf, sizeof buf)) > 0) { fpga._hspi.writeBytes(buf, n); total += n; }
  fpga._hspi.endTransaction();
  digitalWrite(SS, HIGH); f.close(); delay(100);
  Serial.printf("[loader] %s: %u B in %lu ms (own loader, MicroPython timing)\n", path, (unsigned)total, (unsigned long)(millis() - t0));
  return total > 0;
}
void setup() { startStage5(); }
void loop() { vTaskDelete(NULL); }
