/*
 * Lab 2 - Bare-Metal GPIO Input (Button -> LED)
 * Board  : STM32F407G-DISC1
 * Button : PA0  (blue USER button - connects pin to VDD when pressed)
 * LED    : PD12 (green)
 *
 * Demonstrates IDR vs ODR, pull resistors, and the limits of polling.
 */

#include "stm32f4xx.h"

int main(void)
{
    /* ---- 1. Enable clocks for GPIOA (button) and GPIOD (LED) ----
     * AHB1ENR bit 0 = GPIOA, bit 3 = GPIOD. Both set in one write.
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
     *   00 = no pull (floating)   01 = pull-up
     *   10 = pull-down            11 = reserved
     * Note this writes a VALUE (10 = decimal 2), not a bit position.
     * An input pin with nothing driving it reads noise, not 0 - hence the
     * pull resistor, which defines the idle state.
     */
    GPIOA->PUPDR &= ~(3 << 0);    /* clear both bits */
    GPIOA->PUPDR |=  (2 << 0);    /* 10 = pull-down  */

    while (1)
    {
        /* ---- 5. Read the button, mirror it to the LED ----
         * IDR is what you READ to sense a pin.
         * ODR is what you WRITE to drive one.
         */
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
