# Lab 2 — Bare-Metal GPIO Input (Button → LED)

**Board:** STM32F407G-DISC1
**Project:** `02_BUTTON`
**Status:** ✅ Complete — LED follows button
**Builds on:** Lab 1 (GPIO output)

---

## 1. Objective

Read a physical button at register level and mirror its state to an LED.
Introduces **input** configuration, **pull resistors**, and the limits of **polling**.

By the end you should be able to answer:
- What is a floating input and why is it a problem?
- What is the difference between `IDR` and `ODR`?
- Why does polling a level fail when you want to detect an event?

---

## 2. Hardware

| Item | Pin | Behaviour |
|---|---|---|
| User button (blue) | **PA0** | Connects pin to **VDD** when pressed |
| Green LED | **PD12** | Lit when pin driven high |

The Discovery board has an **external pull-down** on PA0, so idle = 0, pressed = 1.
We configure the internal pull-down as well — correct practice, and it teaches the register.

---

## 3. The floating input problem

An input pin with nothing driving it does not read 0. It reads **noise** — it
picks up whatever is capacitively coupled nearby and flickers randomly. This is
a **floating** pin.

A button only connects the pin to something while pressed. The rest of the time
it floats. A resistor is needed to define the idle state:

| Configuration | Idle reads | Pressed reads | Button wired to |
|---|---|---|---|
| **Pull-down** | 0 | 1 | VDD |
| **Pull-up** | 1 | 0 | GND |

The STM32 has both built in, selected via `PUPDR`.

---

## 4. Registers used

### GPIOA->MODER — pin mode
Two bits per pin. PA0 → bits **[1:0]**. Value `00` = input (also the reset state).

### GPIOA->PUPDR — pull-up / pull-down
Two bits per pin. PA0 → bits **[1:0]**.

| Value | Meaning |
|---|---|
| `00` | No pull (floating) |
| `01` | Pull-up |
| `10` | Pull-down ← used here |
| `11` | Reserved |

Note this writes a **value** (`10` = decimal 2), not a bit position. Hence
`(2 << 0)` rather than `(1 << n)`.

### GPIOA->IDR — input data register
**One bit per pin, read-only.** Bit 0 is PA0's current electrical level.

**The symmetry worth remembering:**
- `ODR` — what you **write** to drive a pin
- `IDR` — what you **read** to sense a pin

---

## 5. The code (working version)

```c
#include "stm32f4xx.h"

int main(void)
{
    /* ---- 1. Enable clocks for GPIOA (button) and GPIOD (LED) ----
     * AHB1ENR bit 0 = GPIOA, bit 3 = GPIOD. Both in one write.
     */
    RCC->AHB1ENR |= (1 << 0) | (1 << 3);

    /* ---- 2. PD12 as output (the LED, same as Lab 1) ---- */
    GPIOD->MODER &= ~(3 << 24);
    GPIOD->MODER |=  (1 << 24);

    /* ---- 3. PA0 as input ----
     * MODER bits [1:0] = 00. This is the reset value, but be explicit.
     */
    GPIOA->MODER &= ~(3 << 0);

    /* ---- 4. PA0 pull-down ----
     * PUPDR bits [1:0] = 10.
     * Idle reads 0; pressed connects to VDD and reads 1.
     */
    GPIOA->PUPDR &= ~(3 << 0);    /* clear both bits */
    GPIOA->PUPDR |=  (2 << 0);    /* 10 = pull-down  */

    while (1)
    {
        /* ---- 5. Read the button, mirror it to the LED ---- */
        if (GPIOA->IDR & (1 << 0))
        {
            GPIOD->ODR |=  (1 << 12);   /* pressed  -> LED on  */
        }
        else
        {
            GPIOD->ODR &= ~(1 << 12);   /* released -> LED off */
        }
    }
}
```

**Expected:** LED off at idle, on while the button is held, off on release.
Response is instant — no delay loop, the loop polls continuously.

**Build size:** 772 bytes

---

## 6. Gotcha — C block comments do not nest

This bit during the lab and is worth remembering:

```c
/* if (GPIOA->IDR & (1 << 0))
   {
       GPIOD->ODR |= (1 << 12);   /* pressed -> LED on */
   }
   else
   {
       GPIOD->ODR &= ~(1 << 12);
   } */
```

The comment opens at the first `/*` and closes at the **first `*/` encountered**
— the one ending `/* pressed -> LED on */`. Everything after that is parsed as
real code, and the trailing `*/` becomes a syntax error.

**C block comments do not nest. Ever.**

**Safe way to comment out a block:** use `//` line comments, which have no
nesting problem. In CubeIDE, select the lines and press **Ctrl + /** to toggle.

```c
// if (GPIOA->IDR & (1 << 0))
// {
//     GPIOD->ODR |= (1 << 12);   /* inner comment is fine here */
// }
```

This is a classic interview question — *"do C comments nest?"* No.

---

## 7. Copied-project gotcha

Lab 2 was created by copying `01_LED`. The **launch configuration came with it**
and still pointed at `Debug/01_LED.elf`, so the board kept getting flashed with
Lab 1's binary — the LED blinked and the button did nothing.

**Symptoms:**
- Console header reads `<terminated> 01_LED Debug` in the wrong project
- Flashed size does not match the build size (732 vs 772 bytes)

**Fix, and the habit going forward:**
After copying a project, delete the inherited `.launch` files and the old entries
under `Run → Debug Configurations`, then select the new project and press Run.
CubeIDE generates a correct configuration automatically.

**Always check the flashed byte count against the build output.** It is the
fastest way to catch a stale binary.

---

## 8. Debugger exercise

Debug (bug icon) → open the **SFRs** view → expand **STM32F407**.

| Step | Watch | Expect |
|---|---|---|
| Before line 9 | `RCC → AHB1ENR` | `0x100000` (only CCM RAM bit 20) |
| F6 over line 9 | `RCC → AHB1ENR` | `0x100009` — bits 0 and 3 now set |
| F6 to line 13 | `GPIOD → MODER` | bits 25:24 = `01` |
| F6 to line 25 | `GPIOA → PUPDR` | bits 1:0 = `10` |
| Break on the `if` | `GPIOA → IDR` | bit 0 = **0** idle |
| Hold button, F6 | `GPIOA → IDR` | bit 0 = **1** |

That last row is the payoff: a physical button press appearing as a bit in a
hardware register, live.

Hovering over a register name in the editor also shows its value in hex, decimal
and binary — useful for a quick check without opening the SFR view.

---

## 9. Experiments

### Experiment 1 — remove the PUPDR lines
The pin floats. On this board the external pull-down masks the problem, but on a
bare pin it would read randomly.

### Experiment 2 — pull-up instead of pull-down
```c
GPIOA->PUPDR |= (1 << 0);    /* 01 = pull-up */
```
Idle now reads 1, so the logic inverts — LED on by default.

### Experiment 3 — toggle instead of mirror ← **the important one**
```c
while (1)
{
    if (GPIOA->IDR & (1 << 0))
    {
        GPIOD->ODR ^= (1 << 12);
    }
}
```

**Build size:** 760 bytes (smaller — the `else` branch is gone)

**What happens:** hold the button and the LED flickers, looks dim, or glows
oddly. Release, and whether it ends up on or off is unpredictable.

**Why:** the loop runs millions of times per second. Holding the button for one
second toggles the LED roughly two million times — far too fast to see as
individual flashes. The final state depends on whether the toggle count happened
to be odd or even.

**The lesson:** you wanted *"toggle once per press"* — an **event**. Polling gives
you *"toggle continuously while held"* — a **level**. These are different things,
and no amount of clever polling fixes it properly.

**This is exactly why Lab 3 exists.** EXTI hardware detects the rising *edge* of
the press and calls a handler exactly once per press.

---

## 10. Concepts checklist

- [x] Input mode configuration via `MODER`
- [x] Floating inputs and why pull resistors exist
- [x] `PUPDR` — writing a two-bit **value**, not a bit position
- [x] `IDR` (read) vs `ODR` (write)
- [x] Testing a bit: `if (reg & (1 << n))`
- [x] Enabling multiple peripheral clocks in one write
- [x] Polling — and its limits
- [x] C block comments do not nest
- [x] Copied projects inherit stale launch configurations

---

## 11. Next

**Lab 3 — Button via EXTI interrupt.**
Solves the experiment 3 problem properly: edge detection, first ISR, NVIC enable,
interrupt flag clearing. This is where the NVIC stops being a revision-sheet
bullet and becomes something you have written code against.
