#include <Arduino.h>
#include <FreeRTOS.h>
#include <task.h>
#include <queue.h>
#include <semphr.h>
#include <timers.h>
#include <SPI.h>
#define LED_PIN_MCU 4
#define SHRIKE_NAME "shrike-lite"
#define FPGA_SS 1                 // SPI0: SCK 2, MOSI 3, MISO 0 (set up by ShrikeFlash::begin)
#define BUS SPI
#define SHRIKE_PRE_FLASH()  do {} while (0)
#define SHRIKE_POST_FLASH() do {} while (0)
#define HAS_BOOT 1
#define EXTRA_BOOT() do { delay(50); rp2040.rebootToBootloader(); } while (0)
#include "../../common_stage5.h"
void setup() { startStage5(); }
void loop() { vTaskDelay(portMAX_DELAY); }
