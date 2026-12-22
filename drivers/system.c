#include "system.h"

#include "cortex_m.h"
#include "stm32f401.h"

#define FAULT_MAGIC  0xFA171234UL
#define UID_BASE     0x1FFF7A10UL

/* Survives a reset (not zeroed by the startup code). */
__attribute__((section(".noinit"))) static volatile fault_record_t s_fault;

static reset_cause_t s_cause;
static bool          s_cause_read;

reset_cause_t system_reset_cause(void)
{
    if (s_cause_read) {
        return s_cause;
    }

    const uint32_t csr = RCC->CSR;

    /*
     * Order matters: on the STM32F4 every internal reset also pulls the
     * NRST pin low, so PINRSTF is set together with the real cause, and a
     * power-on reset also sets BORRSTF. Check the most specific flags first.
     */
    if ((csr & RCC_CSR_IWDGRSTF) != 0u) {
        s_cause = RESET_CAUSE_WATCHDOG;
    } else if ((csr & RCC_CSR_WWDGRSTF) != 0u) {
        s_cause = RESET_CAUSE_WINDOW_WATCHDOG;
    } else if ((csr & RCC_CSR_LPWRRSTF) != 0u) {
        s_cause = RESET_CAUSE_LOW_POWER;
    } else if ((csr & RCC_CSR_SFTRSTF) != 0u) {
        s_cause = RESET_CAUSE_SOFTWARE;
    } else if ((csr & RCC_CSR_PORRSTF) != 0u) {
        s_cause = RESET_CAUSE_POWER_ON;
    } else if ((csr & RCC_CSR_BORRSTF) != 0u) {
        s_cause = RESET_CAUSE_BROWNOUT;
    } else if ((csr & RCC_CSR_PINRSTF) != 0u) {
        s_cause = RESET_CAUSE_PIN;
    } else {
        s_cause = RESET_CAUSE_UNKNOWN;
    }

    RCC->CSR |= RCC_CSR_RMVF; /* clear flags so the next reset is reported correctly */
    s_cause_read = true;

    /* After power-up, .noinit RAM holds random data: discard it. */
    if (s_cause == RESET_CAUSE_POWER_ON || s_cause == RESET_CAUSE_BROWNOUT) {
        system_clear_fault();
    }
    return s_cause;
}

const char *system_reset_cause_str(reset_cause_t cause)
{
    switch (cause) {
    case RESET_CAUSE_POWER_ON:        return "power-on";
    case RESET_CAUSE_BROWNOUT:        return "brown-out";
    case RESET_CAUSE_PIN:             return "reset pin";
    case RESET_CAUSE_SOFTWARE:        return "software";
    case RESET_CAUSE_WATCHDOG:        return "independent watchdog";
    case RESET_CAUSE_WINDOW_WATCHDOG: return "window watchdog";
    case RESET_CAUSE_LOW_POWER:       return "low-power";
    default:                          return "unknown";
    }
}

bool system_get_fault(fault_record_t *out)
{
    if (s_fault.magic != FAULT_MAGIC) {
        return false;
    }
    out->magic = s_fault.magic;
    out->r0    = s_fault.r0;
    out->r1    = s_fault.r1;
    out->r2    = s_fault.r2;
    out->r3    = s_fault.r3;
    out->r12   = s_fault.r12;
    out->lr    = s_fault.lr;
    out->pc    = s_fault.pc;
    out->xpsr  = s_fault.xpsr;
    out->cfsr  = s_fault.cfsr;
    out->hfsr  = s_fault.hfsr;
    out->mmfar = s_fault.mmfar;
    out->bfar  = s_fault.bfar;
    return true;
}

void system_clear_fault(void)
{
    s_fault.magic = 0u;
}

void system_reset(void)
{
    cpu_dsb(); /* complete outstanding memory accesses first */
    SCB->AIRCR = SCB_AIRCR_VECTKEY | (SCB->AIRCR & SCB_AIRCR_PRIGROUP_Msk) | SCB_AIRCR_SYSRESETREQ;
    cpu_dsb();
    for (;;) {
        cpu_nop();
    }
}

void system_unique_id(uint32_t uid[3])
{
    const volatile uint32_t *id = (const volatile uint32_t *)UID_BASE;
    uid[0] = id[0];
    uid[1] = id[1];
    uid[2] = id[2];
}

/*
 * Called from the HardFault_Handler trampoline with a pointer to the
 * exception stack frame: r0, r1, r2, r3, r12, lr, pc, xpsr.
 */
__attribute__((used, noreturn)) void hardfault_capture(const uint32_t *frame);
void hardfault_capture(const uint32_t *frame)
{
    s_fault.r0    = frame[0];
    s_fault.r1    = frame[1];
    s_fault.r2    = frame[2];
    s_fault.r3    = frame[3];
    s_fault.r12   = frame[4];
    s_fault.lr    = frame[5];
    s_fault.pc    = frame[6];
    s_fault.xpsr  = frame[7];
    s_fault.cfsr  = SCB->CFSR;
    s_fault.hfsr  = SCB->HFSR;
    s_fault.mmfar = SCB->MMFAR;
    s_fault.bfar  = SCB->BFAR;
    s_fault.magic = FAULT_MAGIC; /* written last: record is only valid when complete */

    system_reset();
}

/*
 * Naked trampoline: bit 2 of EXC_RETURN (in LR) tells whether the
 * interrupted code was using the main or the process stack pointer.
 */
__attribute__((naked)) void HardFault_Handler(void);
void HardFault_Handler(void)
{
    __asm__ volatile(
        "tst   lr, #4            \n"
        "ite   eq                \n"
        "mrseq r0, msp           \n"
        "mrsne r0, psp           \n"
        "b     hardfault_capture \n");
}
