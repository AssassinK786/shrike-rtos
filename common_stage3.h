// Stage 3: timing.
//  - software timer (xTimer, 250 ms auto-reload) toggles the MCU LED (no blink task any more)
//  - periodic task P10 (prio 4): vTaskDelayUntil 10 ms; measures jitter of its wake-up vs the ideal grid (micros)
//  - periodic task P1  (prio 3): 1 ms period, same measurement
//  - load task (prio 1): burns CPU in 2 ms bursts every 20 ms (~10 % load) to disturb the others
//  - report task (prio 2): every 5 s prints jitter min/max/avg per periodic task, per-task busy % (own accounting),
//    and timer callback count/jitter
struct Jit { volatile int32_t mn = INT32_MAX, mx = INT32_MIN; volatile int64_t sum = 0; volatile uint32_t n = 0; volatile uint32_t busyUs = 0; };
static Jit j10, jp1, jtim; static volatile uint32_t loadBusyUs = 0, timCount = 0;
static SemaphoreHandle_t serialMtx;
static void logf(const char *fmt, ...) {
  char buf[200]; va_list ap; va_start(ap, fmt); vsnprintf(buf, sizeof buf, fmt, ap); va_end(ap);
  xSemaphoreTake(serialMtx, portMAX_DELAY); Serial.print(buf); xSemaphoreGive(serialMtx);
}
static inline void jadd(Jit &j, int32_t d) { if (d < j.mn) j.mn = d; if (d > j.mx) j.mx = d; j.sum += d; j.n++; }
static void periodic(void *arg) {
  uint32_t periodMs = (uint32_t)(uintptr_t)arg; Jit &j = (periodMs == 10) ? j10 : jp1;
  TickType_t last = xTaskGetTickCount(); uint32_t t0 = micros(), k = 0;
  for (;;) {
    vTaskDelayUntil(&last, pdMS_TO_TICKS(periodMs)); k++;
    uint32_t now = micros(); jadd(j, (int32_t)(now - t0 - k * periodMs * 1000));
    uint32_t b = micros(); volatile uint32_t x = 0; for (int i = 0; i < 200; i++) x += i;  // small work
    j.busyUs += micros() - b;
  }
}
static void loadTask(void *) {
  for (;;) { uint32_t b = micros(); while (micros() - b < 2000) { volatile uint32_t x = 0; for (int i = 0; i < 50; i++) x += i; }
             loadBusyUs += micros() - b; vTaskDelay(pdMS_TO_TICKS(18)); }
}
static uint32_t timT0 = 0;
static void timerCb(TimerHandle_t) {
  timCount++; digitalWrite(LED_PIN_MCU, !digitalRead(LED_PIN_MCU));
  if (timCount == 1) timT0 = micros(); else jadd(jtim, (int32_t)(micros() - timT0 - (timCount - 1) * 250000UL));
}
static void report(void *) {
  TickType_t last = xTaskGetTickCount(); uint32_t w0 = micros();
  for (;;) {
    vTaskDelayUntil(&last, pdMS_TO_TICKS(5000)); uint32_t win = micros() - w0; w0 = micros();
    auto line = [&](const char *nm, Jit &j) { logf("[%s] %s jitter us min %ld max %ld avg %ld (n %lu) busy %.2f%%\n", SHRIKE_NAME, nm,
        (long)j.mn, (long)j.mx, j.n ? (long)(j.sum / j.n) : 0L, (unsigned long)j.n, 100.0 * j.busyUs / win);
        j.mn = INT32_MAX; j.mx = INT32_MIN; j.sum = 0; j.n = 0; j.busyUs = 0; };
    line("P10ms", j10); line("P1ms ", jp1); line("timer", jtim);
    logf("[%s] load busy %.2f%% timer callbacks %lu\n", SHRIKE_NAME, 100.0 * loadBusyUs / win, (unsigned long)timCount);
    loadBusyUs = 0;
  }
}
static void startStage3() {
  Serial.begin(115200); pinMode(LED_PIN_MCU, OUTPUT);
  serialMtx = xSemaphoreCreateMutex();
  TimerHandle_t t = xTimerCreate("led", pdMS_TO_TICKS(250), pdTRUE, NULL, timerCb); xTimerStart(t, 0);
  xTaskCreate(periodic, "p10", 3072, (void *)10, 4, NULL);
  xTaskCreate(periodic, "p1", 3072, (void *)1, 3, NULL);
  xTaskCreate(loadTask, "load", 2048, NULL, 1, NULL);
  xTaskCreate(report, "report", 4096, NULL, 2, NULL);
}
