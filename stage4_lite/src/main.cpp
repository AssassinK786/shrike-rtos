#include <Arduino.h>
#include <FreeRTOS.h>
#include <task.h>
#include <queue.h>
#include <semphr.h>
#include <timers.h>
#define LED_PIN_MCU 4
#define SHRIKE_NAME "shrike-lite"
#define PIN(fn, nm, st, pr, core) xTaskCreateAffinitySet(fn, nm, st, NULL, pr, (1u << (core)), NULL)
static void loadTask(void *);
#include "../../common_stage4.h"
static void cmdTask(void *) {
  String line;
  for (;;) { while (Serial.available()) { char c = Serial.read(); if (c == '\n' || c == '\r') { if (line == "boot") { delay(50); rp2040.rebootToBootloader(); } line = ""; } else line += c; }
             vTaskDelay(pdMS_TO_TICKS(50)); }
}
void setup() { startStage4(); xTaskCreate(cmdTask, "cmd", 2048, NULL, 1, NULL); }
void loop() { vTaskDelay(portMAX_DELAY); }
