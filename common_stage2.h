// Stage 2: inter-task communication on FreeRTOS.
//  producer (prio 2): every 200 ms sends a sample {seq, tick} to a 8-deep queue
//  consumer (prio 1): receives samples, prints them (serial guarded by a mutex), reports queue level
//  button   (prio 3): blocks on a binary semaphore given by the BOOT button (ISR on Fi, poll on Lite)
//  blink    (prio 2): MCU LED, as in stage 1; each button press toggles fast/slow blink
//  stats    (prio 1): every 5 s prints counters and stack high-water marks
struct Sample { uint32_t seq; uint32_t tick; };
static QueueHandle_t q;
static SemaphoreHandle_t serialMtx, btnSem;
static volatile uint32_t produced = 0, consumed = 0, presses = 0, dropped = 0;
static volatile TickType_t blinkMs = 250;
static TaskHandle_t hProd, hCons, hBtn, hBlink, hStats;

static void logf(const char *fmt, ...) {
  char buf[160]; va_list ap; va_start(ap, fmt); vsnprintf(buf, sizeof buf, fmt, ap); va_end(ap);
  xSemaphoreTake(serialMtx, portMAX_DELAY); Serial.print(buf); xSemaphoreGive(serialMtx);
}
static void producer(void *) {
  TickType_t last = xTaskGetTickCount();
  for (;;) {
    Sample s{produced, (uint32_t)xTaskGetTickCount()};
    if (xQueueSend(q, &s, 0) == pdTRUE) produced++; else dropped++;
    vTaskDelayUntil(&last, pdMS_TO_TICKS(200));
  }
}
static void consumer(void *) {
  Sample s;
  for (;;) if (xQueueReceive(q, &s, portMAX_DELAY) == pdTRUE) {
    consumed++;
    if (s.seq % 5 == 0)
      logf("[%s] rx seq %lu sent@%lu latency %lu ticks qlen %u\n", SHRIKE_NAME, (unsigned long)s.seq,
           (unsigned long)s.tick, (unsigned long)(xTaskGetTickCount() - s.tick), (unsigned)uxQueueMessagesWaiting(q));
  }
}
static void buttonTask(void *) {
  for (;;) if (xSemaphoreTake(btnSem, portMAX_DELAY) == pdTRUE) {
    presses++; blinkMs = (blinkMs == 250) ? 60 : 250;
    logf("[%s] BUTTON press %lu -> blink %lu ms\n", SHRIKE_NAME, (unsigned long)presses, (unsigned long)blinkMs);
  }
}
static void blinkTask(void *) {
  pinMode(LED_PIN_MCU, OUTPUT); TickType_t last = xTaskGetTickCount();
  for (;;) { digitalWrite(LED_PIN_MCU, !digitalRead(LED_PIN_MCU)); vTaskDelayUntil(&last, pdMS_TO_TICKS(blinkMs)); }
}
static void statsTask(void *) {
  TickType_t last = xTaskGetTickCount();
  for (;;) {
    vTaskDelayUntil(&last, pdMS_TO_TICKS(5000));
    logf("[%s] STATS produced %lu consumed %lu dropped %lu presses %lu | HWM prod %u cons %u btn %u blink %u\n",
         SHRIKE_NAME, (unsigned long)produced, (unsigned long)consumed, (unsigned long)dropped, (unsigned long)presses,
         (unsigned)uxTaskGetStackHighWaterMark(hProd), (unsigned)uxTaskGetStackHighWaterMark(hCons),
         (unsigned)uxTaskGetStackHighWaterMark(hBtn), (unsigned)uxTaskGetStackHighWaterMark(hBlink));
  }
}
static void startStage2() {
  Serial.begin(115200);
  q = xQueueCreate(8, sizeof(Sample));
  serialMtx = xSemaphoreCreateMutex();
  btnSem = xSemaphoreCreateBinary();
  xTaskCreate(producer, "prod", 2048, NULL, 2, &hProd);
  xTaskCreate(consumer, "cons", 4096, NULL, 1, &hCons);
  xTaskCreate(buttonTask, "btn", 3072, NULL, 3, &hBtn);
  xTaskCreate(blinkTask, "blink", 2048, NULL, 2, &hBlink);
  xTaskCreate(statsTask, "stats", 4096, NULL, 1, &hStats);
}
