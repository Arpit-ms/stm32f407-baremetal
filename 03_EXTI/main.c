/*
 * Lab 3 - External Interrupt (EXTI) - first ISR
 * Board  : STM32F407G-DISC1
 * Button : PA0  -> EXTI line 0 -> IRQ 6
 * LED    : PD12 (green)
 *
 * Toggles the LED exactly once per press by detecting the rising EDGE in
 * hardware, instead of polling the LEVEL as in Lab 2.
 *
 * Signal path:
 *   PA0 -> SYSCFG->EXTICR (which port) -> EXTI->RTSR (which edge)
 *       -> EXTI->IMR (unmask) -> NVIC (IRQ 6) -> EXTI0_IRQHandler()
 */

#include "stm32f4xx.h"

/* Shared between the ISR and main().
 * 'volatile' is MANDATORY: the compiler cannot see that the ISR modifies this,
 * so without it the value may be cached in a register and the main loop would
 * never observe a change.
 */
volatile uint8_t press_count = 0;

/* ---- Interrupt Service Routine ----
 * The name is NOT arbitrary. It must match the symbol in the vector table in
 * startup_stm32f407vgtx.s. A typo compiles fine and silently does nothing -
 * the weak Default_Handler (an infinite loop) runs instead.
 */
void EXTI0_IRQHandler(void)
{
    if (EXTI->PR & (1 << 0))          /* is line 0 actually pending? */
    {
        /* CLEAR THE FLAG FIRST - write 1 to clear.
         * Omit this and the handler re-enters forever; the board appears
         * frozen and main never runs again.
         */
        EXTI->PR |= (1 << 0);

        /* Keep ISRs short. Do the minimum here, defer the rest to main. */
        GPIOD->ODR ^= (1 << 12);
        press_count++;
    }
}

int main(void)
{
    /* ---- 1. Peripheral clocks ---- */
    RCC->AHB1ENR |= (1 << 0) | (1 << 3);   /* GPIOA, GPIOD                 */
    RCC->APB2ENR |= (1 << 14);             /* SYSCFG - note APB2, not AHB1 */

    /* ---- 2. PD12 as output (LED) ---- */
    GPIOD->MODER &= ~(3 << 24);
    GPIOD->MODER |=  (1 << 24);

    /* ---- 3. PA0 as input with pull-down ---- */
    GPIOA->MODER &= ~(3 << 0);
    GPIOA->PUPDR &= ~(3 << 0);
    GPIOA->PUPDR |=  (2 << 0);

    /* ---- 4. Route EXTI line 0 to port A ----
     * PA0, PB0, PC0 ... all share line 0, so one port must be selected.
     * EXTICR[0] bits [3:0] = 0000 selects port A (also the reset value).
     */
    SYSCFG->EXTICR[0] &= ~(0xF << 0);

    /* ---- 5. Configure EXTI line 0 ---- */
    EXTI->RTSR |=  (1 << 0);    /* trigger on rising edge (press) */
    EXTI->FTSR &= ~(1 << 0);    /* not on falling edge            */
    EXTI->IMR  |=  (1 << 0);    /* unmask line 0                  */

    /* ---- 6. Enable the interrupt in the NVIC ----
     * CMSIS helper; sets the matching bit in NVIC->ISER. EXTI0 is IRQ 6.
     */
    NVIC_EnableIRQ(EXTI0_IRQn);

    /* ---- 7. Main loop does nothing ----
     * All work happens in the ISR. __WFI() would sleep here and wake on the
     * interrupt - identical behaviour, far lower power.
     */
    while (1)
    {
        /* deliberately empty */
    }
}
