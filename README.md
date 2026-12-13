# STM32 Environment Monitor

Temperature and pressure logger for the Nucleo-F446RE and a BMP280 sensor, written in C with FreeRTOS.

**Status:** the compensation maths is unit tested on a PC. The firmware has not yet been tested on hardware.

## Design

    sensor_task --(queue)--> logger_task --(UART + DMA)--> PC
      (I2C, 1 s)                 ^
    button interrupt ------------+  pause / resume

## Wiring

| BMP280 | Nucleo pin |
|---|---|
| VCC | 3V3 |
| GND | GND |
| SCL | PB8 |
| SDA | PB9 |
| CSB | 3V3 (selects I2C) |
| SDO | GND (address 0x76) |

## Setup in STM32CubeIDE / CubeMX

This repository holds the application code. CubeMX generates the startup files, drivers, linker script and `main.c`.

1. Create a project for NUCLEO-F446RE with default peripheral initialisation.
2. I2C1: enable, with SCL on PB8 and SDA on PB9.
3. USART2: 115200 8N1. Add DMA request USART2_TX and enable the USART2 global interrupt.
4. PC13: external interrupt, falling edge. PA5: output.
5. FreeRTOS: enable (CMSIS_V2). Set the SYS timebase to TIM6.
6. NVIC: set priority 5 for EXTI15_10, USART2 and the TX DMA stream.
7. Generate code, then copy in `Core/Inc` and `Core/Src` from this repository.
8. In `main.c`, add `#include "app.h"` in the includes section and call `app_start();` inside `USER CODE BEGIN RTOS_THREADS`.
9. Build, flash and open a serial terminal at 115200 baud.

## Run the tests on a PC

    gcc -Wall -Wextra -ICore/Inc Core/Src/bmp280.c tests/test_bmp280.c -o test && ./test

## Hardware checklist

- [ ] Readings appear once per second
- [ ] Button pauses and resumes logging
- [ ] Unplugging the sensor shows an error and reconnecting recovers
