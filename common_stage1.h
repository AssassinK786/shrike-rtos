// Stage 1: two FreeRTOS tasks at different priorities.
//  - blink (prio 2): toggles the MCU LED every 250 ms with vTaskDelayUntil
//  - heartbeat (prio 1): prints uptime, tick count and both tasks' stack high-water marks every 1 s
static TaskHandle_t hBlink, hBeat;
static void blinkTask(void *) {
  pinMode(LED_PIN_MCU, OUTPUT);
  TickType_t last = xTaskGetTickCount();
  for (;;) { digitalWrite(LED_PIN_MCU, !digitalRead(LED_PIN_MCU)); vTaskDelayUntil(&last, pdMS_TO_TICKS(250)); }
}
static void beatTask(void *) {
  uint32_t n = 0;
  for (;;) {
    Serial.printf("[%s] beat %lu tick %lu blinkHWM %u beatHWM %u\n", SHRIKE_NAME, (unsigned long)n++,
                  (unsigned long)xTaskGetTickCount(), (unsigned)uxTaskGetStackHighWaterMark(hBlink),
                  (unsigned)uxTaskGetStackHighWaterMark(NULL));
    vTaskDelay(pdMS_TO_TICKS(1000));
  }
}
static void startStage1() {
  Serial.begin(115200);
  xTaskCreate(blinkTask, "blink", 2048, NULL, 2, &hBlink);
  xTaskCreate(beatTask, "beat", 4096, NULL, 1, &hBeat);
}
