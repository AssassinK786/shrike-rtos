#include <Arduino.h>
#include <FreeRTOS.h>
#include <task.h>
#include <queue.h>
#include <semphr.h>
#define LED_PIN_MCU 4
#define SHRIKE_NAME "shrike-lite"
#include "../../common_stage2.h"
// RP2040 BOOT button is the QSPI CS line (BOOTSEL macro), not a GPIO with an interrupt:
// a 20 ms poll task gives the same semaphore on each press. Typing "boot" over serial reboots
// into BOOTSEL so the next stage can be flashed without the button or a replug.
static void btnPoll(void *) {
  bool was = false;
  for (;;) { bool now = BOOTSEL; if (now && !was) xSemaphoreGive(btnSem); was = now; vTaskDelay(pdMS_TO_TICKS(20)); }
}
static void cmdTask(void *) {
  String line;
  for (;;) {
    while (Serial.available()) { char c = Serial.read(); if (c == '\n' || c == '\r') { if (line == "boot") { logf("rebooting to BOOTSEL\n"); delay(50); rp2040.rebootToBootloader(); } line = ""; } else line += c; }
    vTaskDelay(pdMS_TO_TICKS(50));
  }
}
void setup() { startStage2(); xTaskCreate(btnPoll, "bpoll", 1024, NULL, 3, NULL); xTaskCreate(cmdTask, "cmd", 2048, NULL, 1, NULL); }
void loop() { vTaskDelay(portMAX_DELAY); }
