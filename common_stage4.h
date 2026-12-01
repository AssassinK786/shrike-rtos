// Stage 4: multicore. PIN(task,name,stack,prio,core) pins a task to one core.
//  - P1 (prio 4, core 0): 1 ms periodic task, jitter measured (spread = max-min)
//  - load (prio 3): busy 2 ms of every 4 ms (~50 % of one core); alternates every 10 s between
//    core 0 (same core as P1) and core 1 (other core), by deleting and re-creating itself
//  - xc-producer (core 0) -> queue -> xc-consumer (core 1): cross-core latency in us
//  - report (core 1): every 5 s; integers only (RP2040 printf has no float)
static SemaphoreHandle_t serialMtx; static QueueHandle_t xq;
static volatile int32_t pmn = INT32_MAX, pmx = INT32_MIN; static volatile uint32_t pn = 0;
static volatile uint32_t lmn = UINT32_MAX, lmx = 0, lsum = 0, ln = 0, loadUs = 0; static volatile int loadCore = 0;
static void logf(const char *fmt, ...) {
  char buf[200]; va_list ap; va_start(ap, fmt); vsnprintf(buf, sizeof buf, fmt, ap); va_end(ap);
  xSemaphoreTake(serialMtx, portMAX_DELAY); Serial.print(buf); xSemaphoreGive(serialMtx);
}
static void p1(void *) {
  TickType_t last = xTaskGetTickCount(); uint32_t t0 = micros(), k = 0;
  for (;;) { vTaskDelayUntil(&last, pdMS_TO_TICKS(1)); k++; int32_t d = (int32_t)(micros() - t0 - k * 1000);
             if (d < pmn) pmn = d; if (d > pmx) pmx = d; pn++; }
}
static void loadTask(void *) {
  uint32_t start = millis();
  for (;;) {
    uint32_t b = micros(); while (micros() - b < 2000) { volatile uint32_t x = 0; for (int i = 0; i < 50; i++) x += i; }
    loadUs += micros() - b; vTaskDelay(pdMS_TO_TICKS(2));
    if (millis() - start > 10000) { loadCore ^= 1; PIN(loadTask, "load", 2048, 3, loadCore); vTaskDelete(NULL); }
  }
}
static void xprod(void *) { for (;;) { uint32_t t = micros(); xQueueSend(xq, &t, portMAX_DELAY); vTaskDelay(pdMS_TO_TICKS(5)); } }
static void xcons(void *) {
  uint32_t t; for (;;) if (xQueueReceive(xq, &t, portMAX_DELAY)) { uint32_t d = micros() - t;
    if (d < lmn) lmn = d; if (d > lmx) lmx = d; lsum += d; ln++; }
}
static void report(void *) {
  TickType_t last = xTaskGetTickCount(); uint32_t w0 = micros();
  for (;;) {
    vTaskDelayUntil(&last, pdMS_TO_TICKS(5000)); uint32_t win = micros() - w0; w0 = micros();
    logf("[%s] load on core %d (P1 on core 0): P1 jitter spread %ld us (min %ld max %ld, n %lu) | load %lu.%lu%% of one core\n",
         SHRIKE_NAME, loadCore, (long)(pmx - pmn), (long)pmn, (long)pmx, (unsigned long)pn,
         (unsigned long)(1000ULL * loadUs / win / 10), (unsigned long)(1000ULL * loadUs / win % 10));
    logf("[%s] cross-core queue latency us min %lu max %lu avg %lu (n %lu)\n", SHRIKE_NAME,
         (unsigned long)lmn, (unsigned long)lmx, ln ? (unsigned long)(lsum / ln) : 0UL, (unsigned long)ln);
    pmn = INT32_MAX; pmx = INT32_MIN; pn = 0; lmn = UINT32_MAX; lmx = 0; lsum = 0; ln = 0; loadUs = 0;
  }
}
static void ledTimer(TimerHandle_t) { digitalWrite(LED_PIN_MCU, !digitalRead(LED_PIN_MCU)); }
static void startStage4() {
  Serial.begin(115200); pinMode(LED_PIN_MCU, OUTPUT);
  serialMtx = xSemaphoreCreateMutex(); xq = xQueueCreate(4, sizeof(uint32_t));
  xTimerStart(xTimerCreate("led", pdMS_TO_TICKS(250), pdTRUE, NULL, ledTimer), 0);
  PIN(p1, "p1", 3072, 4, 0); PIN(loadTask, "load", 2048, 3, 0);
  PIN(xprod, "xprod", 2048, 2, 0); PIN(xcons, "xcons", 2048, 2, 1); PIN(report, "report", 4096, 1, 1);
}
