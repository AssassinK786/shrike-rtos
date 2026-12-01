#include <Arduino.h>
#define LED_PIN_MCU 21          // Shrike-Fi ESP32-S3 user LED
#define SHRIKE_NAME "shrike-fi"
#include "../../common_stage1.h"
void setup() { startStage1(); }
void loop() { vTaskDelete(NULL); }  // Arduino loop task not needed
