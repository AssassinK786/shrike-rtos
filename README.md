# shrike-rtos

FreeRTOS on both Vicharak Shrike boards, in five steps that build on each other, ending with
the RTOS loading the on-board Renesas ForgeFPGA (SLG47910) and talking to it over SPI.

| Board | MCU | RTOS |
|---|---|---|
| Shrike Lite | RP2040 (2× Cortex-M0+) | FreeRTOS SMP via the arduino-pico core (`-D__FREERTOS=1`) |
| Shrike-Fi | ESP32-S3 (2× Xtensa LX7) | FreeRTOS from ESP-IDF via arduino-esp32 |

Each stage is a PlatformIO project per board (`stageN_lite/`, `stageN_fi/`) sharing one
`common_stageN.h`.

| Stage | What it shows | Shrike-Fi | Shrike Lite |
|---|---|---|---|
| 1 | two tasks, priorities, `vTaskDelayUntil`, stack high-water marks | 1 s heartbeat, LED 2 Hz | same |
| 2 | queue, mutex-guarded serial, button semaphore (ISR on Fi, BOOTSEL poll on Lite) | 0-tick latency, 0 drops | same |
| 3 | software timer, 10 ms / 1 ms periodic tasks with jitter, 10 % background load | jitter 2 / 21 µs; timer up to ~0.5 ms (timer task at prio 1) | jitter 5 / ~60 µs; timer 7 µs |
| 4 | multicore: pinned tasks, cross-core queue, load on same vs other core | cross-core 12 µs (1 ms avg if the receiver shares a core with a higher-priority load) | 28 µs (745 µs avg) |
| 5 | RTOS task configures the FPGA from LittleFS, then an SPI echo test at 2 MHz | 204.8 kB/s, 0 byte errors | 146.3 kB/s, 0 byte errors |

Stage 5's FPGA designs (`stage5_fpga/`: `blink.v`, `spi_echo.v`) are built with the open
ForgeFPGA flow ([Project-Inkwell/forgefpga-flow](https://github.com/Project-Inkwell/forgefpga-flow),
Yosys + nextpnr-himbaechel `slg47910`); the images used are in `stage5_*/data/`.
`spi_echo`: SPI mode 0 on FPGA GPIO3-6 (SCK, SS, MOSI, MISO; the MCU's configuration bus), byte 0 a
command (`E` echo, `L` set LED, `T` toggle LED), MISO byte k = MOSI byte k-1 + 1.

## Shrike-Fi FPGA loading

The Arduino library's `ShrikeFlash::flash()` (Shrike library 1.1.0, vicharak-in/shrike_arduino) leaves the Shrike-Fi's
FPGA unconfigured: after `reset()` it waits another 500 ms (~600 ms in all) with SS low before the
image (vicharak-in/shrike_arduino#1). `stage5_fi` uses its own loader with the MicroPython timing
(SS/EN/PWR low 100 ms, EN/PWR high, 100 ms, SS pulse, stream at 1.6 MHz, SS high). If an earlier
failed load left the FPGA in a state where nothing runs, unplug the board for ~30 s.

## Build and flash

```
cd stageN_fi   && pio run -t upload            # ESP32-S3 over USB serial
cd stageN_lite && pio run -t upload            # RP2040; or picotool load -x .pio/build/shrike_lite/firmware.uf2
pio run -t uploadfs                            # stage 5: bitstreams into LittleFS
```
Stage 2+ Lite firmware accepts `boot` over serial to reboot into BOOTSEL for the next flash.
The official MicroPython firmware is restored from Vicharak's releases (vicharak-in/shrike v1.0.0).

## Licence

Apache-2.0. Uses the Vicharak Shrike Arduino library and the arduino-pico / arduino-esp32 cores
(their own licences) through PlatformIO; no vendor files are included.
