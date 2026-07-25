# Lab 1 — Bare-Metal GPIO Output (Blink)

**Board:** STM32F407G-DISC1 (STM32F407VGTx, Cortex-M4F @ up to 168 MHz)
**Toolchain:** STM32CubeIDE 2.2.0 + manually installed CMSIS headers
**Project:** `01_LED`
**Status:** ✅ Complete — LED blinking

---

## 1. Objective

Turn on and blink an LED using **direct register access only** — no HAL, no
generated initialization code. Every write goes to a memory-mapped peripheral
register that you configure yourself.

By the end you should be able to answer, without notes:
- Why does a peripheral need its clock enabled before you touch it?
- Why is `MODER` two bits per pin?
- Why does `volatile` matter in the delay loop?
- What is CMSIS actually providing?

---

## 2. Hardware facts you need

| Item | Value |
|---|---|
| MCU | STM32F407VGTx |
| Core | ARM Cortex-M4F (ARMv7E-M, FPU present) |
| Flash | 1 MB @ `0x0800_0000` |
| SRAM | 192 KB (128 + 16 + 64 KB CCM) |
| Green LED | **PD12** |
| Orange LED | PD13 |
| Red LED | PD14 |
| Blue LED | PD15 |
| User button | PA0 |
| Debugger | On-board ST-LINK/V2-1, USB **Mini-B** port |

All four user LEDs are on **GPIO port D**, pins 12–15. That is why we enable the
GPIOD clock and nothing else.

---

## 3. Registers used

### RCC->AHB1ENR — AHB1 peripheral clock enable
Base: `0x4002_3800` (RCC), offset `0x30`

| Bit | Peripheral |
|---|---|
| 0 | GPIOA |
| 1 | GPIOB |
| 2 | GPIOC |
| **3** | **GPIOD** ← we need this |
| 4 | GPIOE |
| … | … |

Every peripheral powers up with its clock **off**. A clockless peripheral is dead
silicon: writes are silently discarded, reads return 0. This is the single most
common STM32 bug.

### GPIOD->MODER — port mode register
Base: `0x4002_0C00` (GPIOD), offset `0x00`

**Two bits per pin**, so pin *n* occupies bits `[2n+1 : 2n]`.
Pin 12 → bits **[25:24]**.

| Value | Mode |
|---|---|
| `00` | Input (reset state) |
| `01` | General-purpose output ← we want this |
| `10` | Alternate function (peripheral owns the pin) |
| `11` | Analog |

### GPIOD->ODR — output data register
Base `0x4002_0C00`, offset `0x14` → absolute address `0x4002_0C14`

**One bit per pin.** Bit 12 drives PD12 directly. Write 1 → pin high → LED on.

---

## 4. The code

```c
#include "stm32f4xx.h"

int main(void)
{
    /* ---- 1. Enable the GPIOD peripheral clock ----
     * RCC->AHB1ENR bit 3 = GPIODEN
     * |= sets ONE bit, leaving the other 31 untouched (read-modify-write).
     * Writing '=' instead would switch off every other peripheral's clock.
     */
    RCC->AHB1ENR |= (1 << 3);

    /* ---- 2. Configure PD12 as general-purpose output ----
     * MODER is 2 bits per pin, so pin 12 lives at bits [25:24].
     * Clear both bits first, then set the pattern 01.
     * Without the clear you would OR into whatever was already there.
     */
    GPIOD->MODER &= ~(3 << 24);   /* clear bits 25:24        */
    GPIOD->MODER |=  (1 << 24);   /* 01 = output             */

    while (1)
    {
        /* ---- 3. Toggle the pin ----
         * ODR is 1 bit per pin. XOR flips it: 1->0, 0->1.
         */
        GPIOD->ODR ^= (1 << 12);

        /* ---- 4. Crude delay ----
         * 'volatile' is REQUIRED. Without it the optimizer deletes this
         * loop entirely (it has no side effects), the LED toggles at tens
         * of MHz, and it just looks permanently half-lit.
         */
        for (volatile int i = 0; i < 1000000; i++);
    }
}
```

---

## 5. Bit manipulation reference

These four patterns cover almost all register work:

```c
reg |=  (1 << n);        /* SET   bit n                     */
reg &= ~(1 << n);        /* CLEAR bit n                     */
reg ^=  (1 << n);        /* TOGGLE bit n                    */
if (reg & (1 << n))      /* TEST  bit n                     */

reg &= ~(3 << pos);      /* clear a 2-bit field at pos      */
reg |=  (val << pos);    /* then write the field            */
```

Multi-bit fields always need **clear-then-set**. Single bits do not.

---

## 6. Setup notes — the CMSIS problem

CubeIDE's **"Empty Project"** wizard gives you startup code and a linker script
but **no CMSIS device headers**. CubeMX normally supplies them, but its package
manager failed here: all offered F4 versions (1.28.1 / .2 / .3) are *patches*
that depend on base release `stm32cube_fw_f4_v1280.zip`, which ST's server would
not deliver.

**Workaround used — install only the headers needed (~a few MB instead of 925 MB):**

Sources:
- Device headers: https://github.com/STMicroelectronics/cmsis-device-f4
- Core headers: https://github.com/ARM-software/CMSIS_5

Copied into `01_LED/Inc/`:

| File | From |
|---|---|
| `stm32f4xx.h` | cmsis-device-f4 / Include |
| `stm32f407xx.h` | cmsis-device-f4 / Include |
| `system_stm32f4xx.h` | cmsis-device-f4 / Include |
| `core_cm4.h` | CMSIS_5 / CMSIS/Core/Include |
| `cmsis_gcc.h` | CMSIS_5 / CMSIS/Core/Include |
| `cmsis_version.h` | CMSIS_5 / CMSIS/Core/Include |
| `cmsis_compiler.h` | CMSIS_5 / CMSIS/Core/Include |
| `mpu_armv7.h` | CMSIS_5 / CMSIS/Core/Include |

**Then the critical step — define the device symbol:**

`Project → Properties → C/C++ Build → Settings → Tool Settings →
MCU/MPU GCC Compiler → Preprocessor → Defined symbols (+)`

Add exactly: `STM32F407xx`

**Why:** `stm32f4xx.h` is one large conditional chain
(`#if defined(STM32F407xx) #include "stm32f407xx.h" #elif ...`).
Without the symbol no branch fires, nothing is defined, and you get
`'GPIOD' undeclared` even though the header was found.

### Reusing this setup
Do **not** repeat this per project. Once `01_LED` builds:
- Right-click the project → Copy → Paste → rename (e.g. `02_BUTTON`), **or**
- Keep a pristine copy named `_TEMPLATE_F407` and clone it each time.

Headers, define, startup code and linker script all come along.

---

## 7. What CMSIS actually gives you

`GPIOD` is not a keyword. It is a macro:

```c
#define GPIOD  ((GPIO_TypeDef *) GPIOD_BASE)   /* GPIOD_BASE = 0x40020C00 */
```

`GPIO_TypeDef` is a struct whose members are laid out to match the real register
map, so `GPIOD->ODR` compiles to a store at `0x4002_0C14`.

The equivalent without CMSIS:

```c
*(volatile uint32_t *)0x40020C14 ^= (1 << 12);   /* identical behaviour */
```

CMSIS is readability, not magic.

---

## 8. Build, flash, expectations

**Build:** hammer icon (Ctrl+B)
Expected: `Build Finished. 0 errors, 0 warnings.`

**Flash:** green ▶ Run

Expected programmer log:
```
Board       : STM32F4DISCOVERY
Device ID   : 0x413
Device name : STM32F405xx/F407xx/F415xx/F417xx
Device CPU  : Cortex-M4
Address     : 0x08000000
Download verified successfully
```

`0x08000000` is the flash base — matches the linker script.

**Result:** green LED (PD12) blinks at roughly 2–5 Hz.

The code lives in flash, so it runs on power-up. Press the black RESET button or
unplug/replug and it still blinks — no debugger required.

---

## 9. Debugger exercise (do this — it is the real lesson)

Click the **bug icon** instead of Run. Execution halts at the top of `main`.

Open `Window → Show View → SFRs`.

1. Expand **RCC → AHB1ENR**. Step over with **F6**.
   → watch **bit 3 flip 0 → 1** as the clock-enable line executes.
2. Expand **GPIOD → MODER**. Step again.
   → watch **bits 25:24 become `01`**.
3. Set a breakpoint on the `ODR` toggle line, then Resume (F8) repeatedly.
   → watch **ODR bit 12 alternate**, and the LED change with it.

Also try `Window → Show View → Expressions`, add `GPIOD->ODR`, and watch it live.

This is exactly how you debug real silicon. Watching a register change while
stepping is what turns "I read about MODER" into knowledge you can defend in an
interview.

---

## 10. Experiments

| # | Change | Expected result | Lesson |
|---|---|---|---|
| 1 | Remove `volatile` from the loop counter | LED looks permanently dim/on | Optimizer deletes empty loops |
| 2 | Delete the `RCC->AHB1ENR` line | Nothing happens at all | No clock = dead peripheral |
| 3 | Change `1 << 12` to `1 << 13` (both places) | Orange LED blinks instead | Pin ↔ bit mapping |
| 4 | Set all four: `MODER` bits for 12–15, toggle `0xF000` | All four LEDs blink together | Multi-pin fields |
| 5 | Drop delay to `10000` | Appears dim, not blinking | Persistence of vision |
| 6 | Remove the `MODER` clear line | Usually still works — but by luck | Why clear-then-set is correct |

Experiments 1 and 2 are the two most valuable. Do them.

---

## 11. Troubleshooting

| Symptom | Cause | Fix |
|---|---|---|
| `'GPIOD' undeclared` | `STM32F407xx` define missing | Add it in Preprocessor settings |
| `Unresolved inclusion: stm32f4xx.h` | Headers not in `Inc/` | Copy the 8 CMSIS files |
| Build OK, LED dead | Debugger halted at `main` | Press Resume (F8) or board RESET |
| No ST-Link detected | Charge-only USB cable | Use a data cable, Mini-B port |
| ST-Link flaky | Old ST-Link firmware | `Help → ST-LINK Upgrade` |
| Build fails after copying project | Stale build artifacts | `Project → Clean` |

---

## 12. Interview framing

If asked to describe this work:

> "I wrote a bare-metal GPIO driver on an STM32F407 at register level, without
> vendor HAL. That meant enabling the peripheral clock through RCC's AHB1ENR,
> configuring the pin as output via the two-bit MODER field, and driving it
> through ODR — using read-modify-write bit operations so I only touched the
> bits I owned. I set up the toolchain manually, installing CMSIS device and
> core headers and setting the device preprocessor symbol, because the vendor
> package manager was failing on a broken server-side dependency. Then I verified
> it in the debugger by watching the actual register bits change in the SFR view
> as I stepped through."

Every clause there is something you can be questioned on and answer.

---

## 13. Concepts checklist

- [x] Clock gating — peripherals are off until enabled
- [x] Memory-mapped I/O — registers are addresses
- [x] Read-modify-write — `|=`, `&= ~`, `^=`
- [x] Multi-bit fields — clear then set
- [x] `volatile` — prevents optimizer removal
- [x] CMSIS — structs over physical addresses
- [x] Preprocessor device selection
- [x] Flash layout — code at `0x08000000`
- [x] SWD debugging and SFR inspection

---

## 14. Next labs

| Lab | Topic | New concepts |
|---|---|---|
| **2** | Button input (PA0) | `IDR`, input mode, pull-up/pull-down |
| **3** | Button via EXTI interrupt | First ISR, NVIC enable, flag clearing |
| **4** | SysTick delay | Proper timing, 24-bit down-counter |
| **5** | UART transmit | `printf` over serial, alternate function pins |
| **6** | UART RX + ring buffer | Interrupt-driven, matches your CV project |
| **7** | SPI driver | Closes a real CV gap |
| **8** | ADC read | Analog input, conversion |
| **9** | Timer PWM | LED fade |
| **10** | FreeRTOS two tasks | Closes the RTOS gap honestly |

**Put this in Git now.** `git init` in the workspace, commit after each lab, push
to GitHub. That earns "Git" on your CV honestly and gives you a portfolio link.
