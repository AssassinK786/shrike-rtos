#include <Arduino.h>
#define LED_PIN_MCU 21
#define SHRIKE_NAME "shrike-fi"
#define BTN_PIN 0                      // ESP32-S3 BOOT button (active low)
#include "../../common_stage2.h"
static void IRAM_ATTR onBtn() {
  static volatile uint32_t lastUs = 0; uint32_t now = micros();
  if (now - lastUs < 200000) return;   // 200 ms debounce
  lastUs = now; BaseType_t woke = pdFALSE; xSemaphoreGiveFromISR(btnSem, &woke); portYIELD_FROM_ISR(woke);
}
void setup() { startStage2(); pinMode(BTN_PIN, INPUT_PULLUP); attachInterrupt(BTN_PIN, onBtn, FALLING); }
void loop() { vTaskDelete(NULL); }
