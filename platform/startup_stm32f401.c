/*
 * startup_stm32f401.c - Vector table and reset handler, written in C.
 *
 * Reset sequence:
 *   1. enable the FPU (the build uses -mfloat-abi=hard),
 *   2. copy initialised data (.data) from flash to RAM,
 *   3. zero .bss (.noinit is deliberately left alone so crash records
 *      survive a reset),
 *   4. call main().
 */
#include <stdint.h>
#include "cortex_m.h"
#include "stm32f401.h"

/*
 * Symbols defined by the linker script. Declared as arrays of unknown size
 * because they mark the boundaries of memory regions, not single variables:
 * only their addresses are meaningful.
 */
extern uint32_t _sidata[];
extern uint32_t _sdata[];
extern uint32_t _edata[];
extern uint32_t _sbss[];
extern uint32_t _ebss[];
extern uint32_t _estack[];

int main(void);

void Reset_Handler(void);
void Default_Handler(void);

#define WEAK_DEFAULT __attribute__((weak, alias("Default_Handler")))

/* Core exceptions: override by defining a function with the same name. */
void NMI_Handler(void)        WEAK_DEFAULT;
void HardFault_Handler(void)  WEAK_DEFAULT;
void MemManage_Handler(void)  WEAK_DEFAULT;
void BusFault_Handler(void)   WEAK_DEFAULT;
void UsageFault_Handler(void) WEAK_DEFAULT;
void SVC_Handler(void)        WEAK_DEFAULT;
void DebugMon_Handler(void)   WEAK_DEFAULT;
void PendSV_Handler(void)     WEAK_DEFAULT;
void SysTick_Handler(void)    WEAK_DEFAULT;

/* Peripheral interrupts used by this firmware. */
void I2C1_EV_IRQHandler(void) WEAK_DEFAULT;
void I2C1_ER_IRQHandler(void) WEAK_DEFAULT;
void USART2_IRQHandler(void)  WEAK_DEFAULT;

typedef void (*vector_t)(void);

#define VECTOR_COUNT (16u + NUM_IRQS)
#define IRQ_VECTOR(irqn) (16u + (irqn))

/*
 * Every slot defaults to Default_Handler (GCC range designator); the
 * entries below then override the ones we implement.
 */
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Woverride-init"
__attribute__((section(".isr_vector"), used))
const vector_t g_vector_table[VECTOR_COUNT] = {
    [0 ... VECTOR_COUNT - 1u] = Default_Handler,

    [0]  = (vector_t)(uintptr_t)_estack,   /* initial main stack pointer */
    [1]  = Reset_Handler,
    [2]  = NMI_Handler,
    [3]  = HardFault_Handler,
    [4]  = MemManage_Handler,
    [5]  = BusFault_Handler,
    [6]  = UsageFault_Handler,
    [7]  = 0, [8] = 0, [9] = 0, [10] = 0,   /* reserved */
    [11] = SVC_Handler,
    [12] = DebugMon_Handler,
    [13] = 0,                               /* reserved */
    [14] = PendSV_Handler,
    [15] = SysTick_Handler,

    [IRQ_VECTOR(I2C1_EV_IRQn)] = I2C1_EV_IRQHandler,
    [IRQ_VECTOR(I2C1_ER_IRQn)] = I2C1_ER_IRQHandler,
    [IRQ_VECTOR(USART2_IRQn)]  = USART2_IRQHandler,
};
#pragma GCC diagnostic pop

void Reset_Handler(void)
{
    /* Full access to coprocessors CP10/CP11 (FPU) before any FP instruction. */
    SCB_CPACR |= (0xFUL << 20);
    cpu_dsb();
    cpu_isb();

    /*
     * Section sizes are computed from the symbol addresses as integers:
     * comparing pointers to different objects (&_sdata < &_edata) is
     * undefined behaviour in ISO C, even though it is a common idiom.
     */
    const size_t data_words = ((uintptr_t)_edata - (uintptr_t)_sdata) / sizeof(uint32_t);
    const size_t bss_words  = ((uintptr_t)_ebss - (uintptr_t)_sbss) / sizeof(uint32_t);

    for (size_t i = 0u; i < data_words; i++) {
        _sdata[i] = _sidata[i];
    }
    for (size_t i = 0u; i < bss_words; i++) {
        _sbss[i] = 0u;
    }

    (void)main();

    for (;;) {
        /* main() must not return */
    }
}

/*
 * Unexpected interrupt: park here. The independent watchdog is not kicked
 * any more, so the device resets and reports a watchdog reset on boot.
 */
void Default_Handler(void)
{
    for (;;) {
    }
}
