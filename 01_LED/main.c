/*
 * Lab 1 - Bare-Metal GPIO Output (Blink)
 * Board : STM32F407G-DISC1 (STM32F407VGTx, Cortex-M4F)
 * LED   : PD12 (green)
 *
 * Register-level only. No HAL, no generated initialisation code.
 */

#include "stm32f4xx.h"

int main(void)
{
    /* ---- 1. Enable the GPIOD peripheral clock ----
     * RCC->AHB1ENR bit 3 = GPIODEN.
     * |= sets ONE bit and leaves the other 31 untouched (read-modify-write).
     * Writing '=' instead would switch off every other peripheral's clock.
     * A peripheral with no clock is dead silicon: writes are silently
     * discarded, reads return 0.
     */
    RCC->AHB1ENR |= (1 << 3);

    /* ---- 2. Configure PD12 as general-purpose output ----
     * MODER is 2 bits per pin, so pin 12 occupies bits [25:24].
     *   00 = input (reset)   01 = output
     *   10 = alternate fn    11 = analog
     * Multi-bit fields need clear-then-set, or you OR into whatever was there.
     */
    GPIOD->MODER &= ~(3 << 24);   /* clear bits 25:24 */
    GPIOD->MODER |=  (1 << 24);   /* 01 = output      */

    while (1)
    {
        /* ---- 3. Toggle the pin ----
         * ODR is 1 bit per pin. XOR flips it: 1->0, 0->1.
         */
        GPIOD->ODR ^= (1 << 12);

        /* ---- 4. Crude delay ----
         * 'volatile' is REQUIRED. Without it the optimiser deletes this loop
         * entirely (it has no side effects), the LED toggles at tens of MHz,
         * and it just looks permanently half-lit.
         */
        for (volatile int i = 0; i < 1000000; i++);
    }
}
