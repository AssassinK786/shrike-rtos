#include <Arduino.h>
#define LED_PIN_MCU 21
#define SHRIKE_NAME "shrike-fi"
#include "../../common_stage3.h"
void setup() { startStage3(); }
void loop() { vTaskDelete(NULL); }
