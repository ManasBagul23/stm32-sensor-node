#include "systick.h"

#include "cortex_m.h"
#include "stm32f401.h"

#define SYSTICK_PRIORITY 15u  /* lowest: only keeps time, never urgent */

static volatile uint32_t s_ms;

void systick_init(uint32_t hclk_hz)
{
    SYSTICK->CTRL = 0u;
    SYSTICK->LOAD = (hclk_hz / 1000u) - 1u;
    SYSTICK->VAL  = 0u;
    SCB->SHPR[15u - 4u] = (uint8_t)(SYSTICK_PRIORITY << (8u - NVIC_PRIO_BITS));
    SYSTICK->CTRL = SYSTICK_CTRL_CLKSOURCE | SYSTICK_CTRL_TICKINT | SYSTICK_CTRL_ENABLE;
}

/* A 32-bit aligned load is atomic on Cortex-M: no critical section needed. */
uint32_t systick_ms(void)
{
    return s_ms;
}

void systick_delay_ms(uint32_t ms)
{
    const uint32_t start = s_ms;
    /* +1: the first tick may arrive almost immediately. */
    while ((s_ms - start) < (ms + 1u)) {
        cpu_wfi();
    }
}

void SysTick_Handler(void)
{
    s_ms++;
}
