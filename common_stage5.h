// Stage 5: an RTOS task configures the FPGA (SLG47910) at boot, then tasks talk to it.
//  - fpgaLoad (prio 3): loads /bitstream_spi.bin (SPI echo) at boot, or on a serial command,
//    with the Vicharak ShrikeFlash library; reports load time.
//  - spiTest (prio 1): frames of 65 bytes on the MCU<->FPGA bus (cmd 'E' + 64 counting bytes);
//    FPGA answers byte k with byte k-1 plus 1 -> per-byte check. Every 1 s a 'T' frame toggles
//    the FPGA LED and the status byte read back must show the new LED state.
//  - report every 5 s: payload bytes/s, byte errors, LED-check errors (integers only)
//  - MCU LED: software timer, 500 ms
//  - cmd (serial): load | blink | led | speed <hz> | stat   (+ boot on Lite)
#include <Shrike.h>
static ShrikeFlash fpga;
static SemaphoreHandle_t serialMtx, busMtx; static QueueHandle_t loadQ;
enum { MODE_NONE = 0, MODE_ECHO = 1, MODE_BLINK = 2 };
static volatile int fpgaMode = MODE_NONE; static volatile uint32_t spiHz = 2000000;
static volatile uint32_t nBytes = 0, nErr = 0, nFrames = 0, ledErr = 0, ledChecks = 0, loads = 0;
static bool fsOk = false;
static void logf(const char *fmt, ...) {
  char buf[200]; va_list ap; va_start(ap, fmt); vsnprintf(buf, sizeof buf, fmt, ap); va_end(ap);
  xSemaphoreTake(serialMtx, portMAX_DELAY); Serial.print(buf); xSemaphoreGive(serialMtx);
}
static void fpgaLoad(void *) {
#ifndef BOOT_MODE
#define BOOT_MODE MODE_ECHO
#endif
  int want = BOOT_MODE;  // boot design (BOOT_MODE=MODE_BLINK for the blink-first test)
  for (;;) {
    const char *file = want == MODE_BLINK ? "/blink.bin" : "/bitstream_spi.bin";
    xSemaphoreTake(busMtx, portMAX_DELAY); fpgaMode = MODE_NONE;
    xSemaphoreTake(serialMtx, portMAX_DELAY);       // the library prints with Serial directly
    uint32_t t0 = millis(); bool ok = false;
    if (!fsOk) fsOk = fpga.begin();
    if (fsOk) {
#ifdef CUSTOM_LOADER
      ok = customFlash(file);
#else
      fpga.reset(); SHRIKE_PRE_FLASH(); ok = fpga.flash(file);
#endif
    }
    uint32_t t = millis() - t0; xSemaphoreGive(serialMtx);
    if (ok) { SHRIKE_POST_FLASH(); fpgaMode = want; loads++; }
    xSemaphoreGive(busMtx);
    logf("[%s] FPGA load %s %s: total %lu ms (SPI transfer %lu ms, %lu B), load #%lu\n", SHRIKE_NAME, file,
         ok ? "OK" : "FAILED", (unsigned long)t, (unsigned long)fpga.getLastFlashTime(),
         (unsigned long)fpga.getFileSize(file), (unsigned long)loads);
    xQueueReceive(loadQ, &want, portMAX_DELAY);
  }
}
static void frame(const uint8_t *tx, uint8_t *rx, size_t n) {   // caller holds busMtx
  BUS.beginTransaction(SPISettings(spiHz, MSBFIRST, SPI_MODE0));
  digitalWrite(FPGA_SS, LOW); delayMicroseconds(2);
  memcpy(rx, tx, n); BUS.transfer(rx, n);
  delayMicroseconds(1); digitalWrite(FPGA_SS, HIGH); BUS.endTransaction();
}
static void spiTest(void *) {
  uint8_t tx[65], rx[65], seq = 0; bool ledState = false; uint32_t lastT = millis(), k = 0;
  for (;;) {
    if (fpgaMode != MODE_ECHO) { vTaskDelay(pdMS_TO_TICKS(100)); continue; }
    xSemaphoreTake(busMtx, portMAX_DELAY);
    if (fpgaMode == MODE_ECHO) {
      if (millis() - lastT >= 1000) {           // toggle FPGA LED, then read status back
        lastT = millis(); tx[0] = 'T'; tx[1] = 0; frame(tx, rx, 2);
        uint8_t st0 = rx[0]; tx[0] = 'E'; frame(tx, rx, 1); ledState = rx[0] & 1;
        ledChecks++; if ((st0 & 0xFE) != 0xA4 || (rx[0] & 0xFE) != 0xA4 || (rx[0] & 1) == (st0 & 1)) ledErr++;
      }
      tx[0] = 'E'; for (int i = 1; i < 65; i++) tx[i] = seq++;
      frame(tx, rx, 65); uint32_t e = (rx[0] & 0xFE) != 0xA4;
      for (int i = 1; i < 65; i++) if (rx[i] != (uint8_t)(tx[i - 1] + 1)) e++;
      nErr += e; nBytes += 64; nFrames++;
    }
    xSemaphoreGive(busMtx);
    if ((++k & 15) == 0) vTaskDelay(1); else taskYIELD();
  }
  (void)ledState;
}
static void report(void *) {
  TickType_t last = xTaskGetTickCount(); uint32_t w0 = millis();
  for (;;) {
    vTaskDelayUntil(&last, pdMS_TO_TICKS(5000)); uint32_t ms = millis() - w0; w0 = millis();
    uint32_t b = nBytes, e = nErr, f = nFrames, le = ledErr, lc = ledChecks;
    nBytes = nErr = nFrames = ledErr = ledChecks = 0;
    const char *m = fpgaMode == MODE_ECHO ? "spi_echo" : fpgaMode == MODE_BLINK ? "blink" : "none";
    if (fpgaMode == MODE_ECHO)
      logf("[%s] fpga=%s spi %lu Hz: %lu B/s payload, %lu frames, byte errors %lu | FPGA LED toggles %lu, LED errors %lu\n",
           SHRIKE_NAME, m, (unsigned long)spiHz, (unsigned long)(1000ULL * b / ms), (unsigned long)f,
           (unsigned long)e, (unsigned long)lc, (unsigned long)le);
    else logf("[%s] fpga=%s (spi test idle)\n", SHRIKE_NAME, m);
  }
}
static void ledTimer(TimerHandle_t) { digitalWrite(LED_PIN_MCU, !digitalRead(LED_PIN_MCU)); }
static void command(const String &l) {
  int m;
  if (l == "load")       { m = MODE_ECHO;  xQueueSend(loadQ, &m, 0); }
  else if (l == "blink") { m = MODE_BLINK; xQueueSend(loadQ, &m, 0); }
  else if (l == "led" && fpgaMode == MODE_ECHO) { uint8_t t[2] = {'T', 0}, r[2];
    xSemaphoreTake(busMtx, portMAX_DELAY); frame(t, r, 2); xSemaphoreGive(busMtx); logf("FPGA LED toggled\n"); }
  else if (l.startsWith("speed ")) { spiHz = l.substring(6).toInt(); logf("spi clock %lu Hz\n", (unsigned long)spiHz); }
  else if (l == "stat") { xSemaphoreTake(serialMtx, portMAX_DELAY); fpga.listFiles(); fpga.printFSInfo(); xSemaphoreGive(serialMtx); }
  else if (l == "boot") EXTRA_BOOT();
  else if (l.length()) logf("commands: load | blink | led | speed <hz> | stat%s\n", HAS_BOOT ? " | boot" : "");
}
static void cmdTask(void *) {
  String line;
  for (;;) { while (Serial.available()) { char c = Serial.read();
               if (c == '\n' || c == '\r') { command(line); line = ""; } else line += c; }
             vTaskDelay(pdMS_TO_TICKS(50)); }
}
static void startStage5() {
  Serial.begin(115200); pinMode(LED_PIN_MCU, OUTPUT);
  serialMtx = xSemaphoreCreateMutex(); busMtx = xSemaphoreCreateMutex(); loadQ = xQueueCreate(2, sizeof(int));
  xTimerStart(xTimerCreate("led", pdMS_TO_TICKS(500), pdTRUE, NULL, ledTimer), 0);
  xTaskCreate(fpgaLoad, "fpgaLoad", 4096, NULL, 3, NULL);
  xTaskCreate(spiTest, "spiTest", 4096, NULL, 1, NULL);
  xTaskCreate(report, "report", 4096, NULL, 2, NULL);
  xTaskCreate(cmdTask, "cmd", 4096, NULL, 2, NULL);
}
