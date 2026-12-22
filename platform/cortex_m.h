/*
 * cortex_m.h - Core intrinsics for the Cortex-M4 (interrupt masking,
 * barriers, sleep, NVIC helpers). Replaces the handful of CMSIS-Core
 * functions this firmware needs.
 */
#ifndef CORTEX_M_H
#define CORTEX_M_H

#include <stdint.h>
#include "stm32f401.h"

/* STM32F4 implements 4 priority bits (16 levels), stored in the top nibble. */
#define NVIC_PRIO_BITS 4u

static inline void cpu_irq_enable(void)  { __asm__ volatile ("cpsie i" ::: "memory"); }
static inline void cpu_irq_disable(void) { __asm__ volatile ("cpsid i" ::: "memory"); }
static inline void cpu_wfi(void)         { __asm__ volatile ("wfi"); }
static inline void cpu_nop(void)         { __asm__ volatile ("nop"); }
static inline void cpu_dsb(void)         { __asm__ volatile ("dsb 0xF" ::: "memory"); }
static inline void cpu_isb(void)         { __asm__ volatile ("isb 0xF" ::: "memory"); }

/*
 * Nestable critical section: saves PRIMASK, masks interrupts, and restores
 * the previous state on exit (so it is safe to call with IRQs already off).
 */
static inline uint32_t critical_enter(void)
{
    uint32_t primask;
    __asm__ volatile ("mrs %0, primask\n\tcpsid i" : "=r" (primask) :: "memory");
    return primask;
}

static inline void critical_exit(uint32_t primask)
{
    __asm__ volatile ("msr primask, %0" :: "r" (primask) : "memory");
}

static inline void nvic_enable_irq(uint32_t irqn)
{
    NVIC->ISER[irqn >> 5] = 1UL << (irqn & 31u);
}

static inline void nvic_disable_irq(uint32_t irqn)
{
    NVIC->ICER[irqn >> 5] = 1UL << (irqn & 31u);
    cpu_dsb();
    cpu_isb();
}

/* priority: 0 (highest) .. 15 (lowest) */
static inline void nvic_set_priority(uint32_t irqn, uint8_t priority)
{
    NVIC->IP[irqn] = (uint8_t)(priority << (8u - NVIC_PRIO_BITS));
}

#endif /* CORTEX_M_H */
