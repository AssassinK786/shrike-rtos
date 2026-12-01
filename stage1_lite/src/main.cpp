#include <Arduino.h>
#include <FreeRTOS.h>
#include <task.h>
#define LED_PIN_MCU 4           // Shrike Lite RP2040 user LED
#define SHRIKE_NAME "shrike-lite"
#include "../../common_stage1.h"
void setup() { startStage1(); }
void loop() { vTaskDelay(portMAX_DELAY); }
