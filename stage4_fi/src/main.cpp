#include <Arduino.h>
#define LED_PIN_MCU 21
#define SHRIKE_NAME "shrike-fi"
#define PIN(fn, nm, st, pr, core) xTaskCreatePinnedToCore(fn, nm, st, NULL, pr, NULL, core)
static void loadTask(void *);
#include "../../common_stage4.h"
void setup() { startStage4(); }
void loop() { vTaskDelete(NULL); }
