# STM32F407 Bare-Metal Drivers

Register-level peripheral drivers for the STM32F407G-DISC1 (Cortex-M4F).
No vendor HAL, no generated init code - every peripheral configured by writing
its registers directly.

## Labs

| # | Topic | Concepts |
|---|-------|----------|
| 1 | GPIO output - LED blink | RCC clock gating, MODER, ODR, read-modify-write, volatile |
| 2 | GPIO input - button | IDR, PUPDR, floating inputs, limits of polling |
| 3 | EXTI interrupt | SYSCFG routing, edge detection, NVIC, write-1-to-clear flags |

Full writeups in [docs/](docs/) - registers used, failure modes, debugger exercises.

## Toolchain

STM32CubeIDE with manually installed CMSIS headers. The vendor package manager
failed on a broken dependency, so device and core headers were installed by hand
with STM32F407xx set as a preprocessor symbol.

## Build

Import a lab folder into STM32CubeIDE, or compile with arm-none-eabi-gcc against
CMSIS headers for STM32F407VGTx.
