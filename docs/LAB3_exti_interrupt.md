# Lab 3 — External Interrupt (EXTI) — Your First ISR

**Board:** STM32F407G-DISC1
**Project:** `03_EXTI`
**Builds on:** Lab 2 (GPIO input, polling)
**Solves:** The experiment-3 flickering problem

---

## 1. Objective

Toggle the LED **exactly once per button press**, using a hardware interrupt
instead of polling. This is your first ISR and your first NVIC configuration.

By the end you should be able to answer:
- What is the difference between level and edge detection?
- What does the NVIC actually do?
- Why must an interrupt flag be cleared inside the handler?
- Why is `volatile` mandatory on ISR-shared variables?
- What is switch bounce?

---

## 2. Why polling failed

Lab 2 experiment 3 toggled the LED millions of times per press because the loop
polls a **level** — "is the button down right now?" — which stays true for the
entire duration of the press.

What you actually want is an **event** — "did the button just go from up to down?"
That transition is an **edge**, and edges need dedicated hardware to catch.

| | Polling | Interrupt |
|---|---|---|
| Detects | Level (state) | Edge (transition) |
| CPU cost | Loops constantly | Idle until the event |
| Fires | Continuously while held | Once per transition |
| Latency | Depends on loop length | Deterministic, ~12 cycles |

---

## 3. The signal path

```
PA0 pin
  ↓
SYSCFG->EXTICR1        selects which PORT drives EXTI line 0
  ↓                    (PA0 / PB0 / PC0 ... all share line 0)
EXTI line 0
  ↓
EXTI->RTSR             enable rising-edge detection
EXTI->IMR              unmask the line
  ↓
NVIC (IRQ 6)           NVIC_EnableIRQ(EXTI0_IRQn)
  ↓
EXTI0_IRQHandler()     your C function, named by the vector table
```

Five configuration steps, each in a different peripheral. Miss any one and
nothing happens — that is the main difficulty of this lab.

---

## 4. Registers used

### SYSCFG->EXTICR[0] — external interrupt configuration
Only **one port** can drive each EXTI line. PA0, PB0, PC0… all map to line 0, so
you must choose. Four bits per line; `0000` selects port A.

**SYSCFG lives on APB2** — its clock is in `RCC->APB2ENR` bit 14, *not* AHB1.
Forgetting this is the single most common failure in this lab.

### EXTI->IMR — interrupt mask register
One bit per line. Set bit 0 to unmask line 0. Masked lines are ignored entirely.

### EXTI->RTSR / EXTI->FTSR — rising / falling trigger selection
One bit per line each. We set **RTSR** bit 0 — the button drives PA0 high on
press, so the press is a rising edge.

You can enable both for a handler that fires on press *and* release.

### EXTI->PR — pending register ← **critical**
One bit per line. Hardware sets it when the edge is detected.

**You clear it by writing 1 to it.** (Yes — writing 1 clears. This is
"write-1-to-clear", common in interrupt hardware.)

**If you do not clear it, the handler re-enters immediately and forever.** The
main loop never runs again. This is the classic ISR bug.

### NVIC — nested vectored interrupt controller
`NVIC_EnableIRQ(EXTI0_IRQn)` — a CMSIS function that sets the right bit in the
NVIC's ISER register. EXTI0 is IRQ number 6 on this device.

---

## 5. The code

```c
#include "stm32f4xx.h"

/* Shared between the ISR and main().
 * 'volatile' is MANDATORY: the compiler cannot see that the ISR modifies it,
 * so without volatile it may cache the value in a register and the main loop
 * would never observe a change.
 */
volatile uint8_t press_count = 0;

/* ---- Interrupt Service Routine ----
 * The name is NOT arbitrary. It must match the symbol in the vector table
 * in startup_stm32f407vgtx.s. A typo here compiles fine and silently does
 * nothing — the weak Default_Handler runs instead (an infinite loop).
 */
void EXTI0_IRQHandler(void)
{
    /* Confirm this line is actually pending */
    if (EXTI->PR & (1 << 0))
    {
        /* CLEAR THE FLAG FIRST — write 1 to clear.
         * Omit this and the handler re-enters forever.
         */
        EXTI->PR |= (1 << 0);

        /* Do the minimum work here */
        GPIOD->ODR ^= (1 << 12);
        press_count++;
    }
}

int main(void)
{
    /* ---- 1. Peripheral clocks ---- */
    RCC->AHB1ENR |= (1 << 0) | (1 << 3);   /* GPIOA, GPIOD          */
    RCC->APB2ENR |= (1 << 14);             /* SYSCFG — note APB2!   */

    /* ---- 2. PD12 as output (LED) ---- */
    GPIOD->MODER &= ~(3 << 24);
    GPIOD->MODER |=  (1 << 24);

    /* ---- 3. PA0 as input with pull-down ---- */
    GPIOA->MODER &= ~(3 << 0);
    GPIOA->PUPDR &= ~(3 << 0);
    GPIOA->PUPDR |=  (2 << 0);

    /* ---- 4. Route EXTI line 0 to port A ----
     * EXTICR[0] bits [3:0] = 0000 selects PA0.
     * This is the reset value, but be explicit.
     */
    SYSCFG->EXTICR[0] &= ~(0xF << 0);

    /* ---- 5. Configure EXTI line 0 ---- */
    EXTI->RTSR |=  (1 << 0);    /* trigger on rising edge (press) */
    EXTI->FTSR &= ~(1 << 0);    /* not on falling edge            */
    EXTI->IMR  |=  (1 << 0);    /* unmask line 0                  */

    /* ---- 6. Enable the interrupt in the NVIC ---- */
    NVIC_EnableIRQ(EXTI0_IRQn);

    /* ---- 7. Main loop does nothing ----
     * All the work happens in the ISR. The CPU could sleep here
     * (__WFI()) and wake only on the interrupt.
     */
    while (1)
    {
        /* deliberately empty */
    }
}
```

**Expected:** each button press toggles the LED **once**. Press → on.
Press again → off. The main loop never touches the LED.

---

## 6. The five things that make this fail

Work through these in order if nothing happens:

| # | Mistake | Symptom |
|---|---|---|
| 1 | SYSCFG clock not enabled (`RCC->APB2ENR` bit 14) | Nothing at all |
| 2 | `EXTI->IMR` not set | Nothing at all |
| 3 | `NVIC_EnableIRQ` missing | EXTI->PR sets, but no handler runs |
| 4 | `EXTI->PR` not cleared in the ISR | Board appears frozen (infinite re-entry) |
| 5 | Handler name misspelled | Compiles fine, silently does nothing |

Number 5 deserves attention: the vector table declares handlers as **weak
symbols** aliased to `Default_Handler`. If your function name does not match
exactly, the linker keeps the default — an infinite loop — and you get no
warning whatsoever.

Check the exact spelling in `startup_stm32f407vgtx.s`. Search for `EXTI0`.

---

## 7. Switch bounce — expect this

A mechanical button does not make one clean contact. The metal physically bounces
for roughly 1–20 ms, producing **multiple electrical edges** per press.

So a single press may fire the ISR 2–5 times, and the LED may appear not to
toggle (even number of toggles) or behave erratically.

**This is not a bug in your code. It is physics.**

### Simple software debounce

```c
volatile uint32_t last_press_tick = 0;
volatile uint32_t tick = 0;   /* incremented by SysTick — Lab 4 */

void EXTI0_IRQHandler(void)
{
    if (EXTI->PR & (1 << 0))
    {
        EXTI->PR |= (1 << 0);

        /* ignore edges within 200 ms of the last accepted one */
        if ((tick - last_press_tick) > 200)
        {
            GPIOD->ODR ^= (1 << 12);
            last_press_tick = tick;
        }
    }
}
```

This needs a millisecond time base, which is **Lab 4 (SysTick)**. For now, a
crude alternative is a short blocking delay in the ISR — bad practice, but it
demonstrates the effect:

```c
for (volatile int i = 0; i < 50000; i++);   /* NOT production code */
```

Never put real delays in an ISR in production. Handlers must be short.

---

## 8. ISR design rules

These apply to every interrupt handler you will ever write:

1. **Keep it short.** Set a flag, defer the work to the main loop.
2. **Clear the interrupt flag** — usually first thing.
3. **`volatile` on every variable shared with main.**
4. **No blocking calls** — no delays, no `printf`, no waiting on other peripherals.
5. **No dynamic allocation** — `malloc` is not reentrant.
6. **Watch shared state** — main and ISR touching the same data needs care
   (this is what a critical section protects).

The deferred-work pattern:

```c
volatile uint8_t button_flag = 0;

void EXTI0_IRQHandler(void)
{
    if (EXTI->PR & (1 << 0))
    {
        EXTI->PR |= (1 << 0);
        button_flag = 1;          /* just signal */
    }
}

int main(void)
{
    /* ... setup ... */
    while (1)
    {
        if (button_flag)
        {
            button_flag = 0;
            /* do the real work out here, at low priority */
            GPIOD->ODR ^= (1 << 12);
        }
    }
}
```

**This is exactly the pattern behind the UART ring buffer on your CV** — the ISR
writes and returns immediately; main consumes at its leisure.

---

## 9. Debugger exercise

Set a breakpoint **inside** `EXTI0_IRQHandler`.

1. Run. Press the button. → execution halts inside the ISR. **You have just
   proven hardware called your function.**
2. Look at the **call stack** — the frame below your handler is the exception
   entry, not `main`. The CPU vectored here directly.
3. Open **SFRs → STM32F407 → EXTI → PR**. Bit 0 is **1** on entry.
   Step over the clear line and watch it return to **0**.
4. Open **SFRs → Cortex_M4 → NVIC**. Find **ISER0** and confirm bit 6
   (EXTI0 = IRQ 6) is set.
5. Add `press_count` to the **Expressions** view. Resume, press the button
   several times, and watch it increment — probably by more than one per press.
   **That is switch bounce, visible.**

Step 4 is worth dwelling on. That NVIC register is the one from your revision
sheet. You are now looking at the actual bit you enabled.

---

## 10. Experiments

| # | Change | Expected |
|---|---|---|
| 1 | Comment out `EXTI->PR \|= (1 << 0);` | Board freezes — ISR re-enters forever |
| 2 | Comment out `NVIC_EnableIRQ` | Nothing happens; PR still sets (check SFR) |
| 3 | Rename handler to `EXTI0_Handler` | Compiles, does nothing — weak symbol |
| 4 | Also set `EXTI->FTSR` bit 0 | Toggles on press **and** release |
| 5 | Add `__WFI();` in the main loop | Identical behaviour, far lower power |
| 6 | Count presses, blink count on a second LED | Uses the shared-variable pattern |

**Experiment 1 is the most instructive** — it is the bug you will hit for real
one day, and recognising the symptom instantly is worth a lot.

**Experiment 5 introduces low power:** `__WFI()` is Wait For Interrupt — the core
halts until an interrupt arrives. Same behaviour, a fraction of the power. This
is the sleep mode from your Cortex-M revision notes.

---

## 11. Interview framing

> "I wrote an interrupt-driven button handler on an STM32F407 at register level.
> That meant routing PA0 to EXTI line 0 through SYSCFG — remembering SYSCFG is on
> APB2, not AHB1 — enabling rising-edge detection in RTSR, unmasking the line in
> IMR, and enabling IRQ 6 in the NVIC. The handler clears the pending flag first
> by writing 1 to EXTI->PR, because otherwise it re-enters immediately, then does
> minimal work. Variables shared with main are volatile so the compiler doesn't
> cache them. I also hit switch bounce — a mechanical press produces several
> edges — which is why real designs debounce in software or hardware."

Every clause there is something you can be pushed on and answer.

---

## 12. Concepts checklist

- [x] Level vs edge detection
- [x] EXTI signal path: pin → SYSCFG → EXTI → NVIC → handler
- [x] SYSCFG is on APB2
- [x] Interrupt masking (`IMR`)
- [x] Edge selection (`RTSR` / `FTSR`)
- [x] Write-1-to-clear pending flags (`PR`)
- [x] NVIC enable and IRQ numbers
- [x] ISR naming and weak vector table symbols
- [x] `volatile` for ISR-shared variables
- [x] Deferred processing (flag in ISR, work in main)
- [x] Switch bounce
- [x] `__WFI()` and interrupt-driven low power

---

## 13. Next

**Lab 4 — SysTick.** A proper millisecond time base, replacing the crude delay
loop. Enables real debouncing and non-blocking timing. SysTick is the same
24-bit down-counter that drives an RTOS scheduler tick — direct groundwork for
the FreeRTOS lab later.
