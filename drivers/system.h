/*
 * system.h - Reset-cause reporting and post-mortem fault capture.
 *
 * On a HardFault the handler stores the stacked registers (PC, LR, xPSR...)
 * and the fault status registers in a RAM section that the startup code
 * does not clear (.noinit), then resets. After reboot the firmware can
 * report exactly where it crashed, without a debugger attached.
 */
#ifndef SYSTEM_H
#define SYSTEM_H

#include <stdbool.h>
#include <stdint.h>

typedef enum {
    RESET_CAUSE_UNKNOWN = 0,
    RESET_CAUSE_POWER_ON,
    RESET_CAUSE_BROWNOUT,
    RESET_CAUSE_PIN,
    RESET_CAUSE_SOFTWARE,
    RESET_CAUSE_WATCHDOG,
    RESET_CAUSE_WINDOW_WATCHDOG,
    RESET_CAUSE_LOW_POWER,
} reset_cause_t;

typedef struct {
    uint32_t magic;
    uint32_t r0, r1, r2, r3, r12;
    uint32_t lr;    /* return address of the faulting function's caller */
    uint32_t pc;    /* address of the faulting instruction */
    uint32_t xpsr;
    uint32_t cfsr;  /* configurable fault status (MemManage/Bus/Usage) */
    uint32_t hfsr;  /* hard fault status */
    uint32_t mmfar; /* MemManage fault address (if CFSR.MMARVALID) */
    uint32_t bfar;  /* bus fault address (if CFSR.BFARVALID) */
} fault_record_t;

/* Reads and clears the RCC reset flags on first call; cached afterwards. */
reset_cause_t system_reset_cause(void);
const char   *system_reset_cause_str(reset_cause_t cause);

bool system_get_fault(fault_record_t *out);
void system_clear_fault(void);

__attribute__((noreturn)) void system_reset(void);

/* 96-bit unique device ID, handy for telemetry or serial numbers. */
void system_unique_id(uint32_t uid[3]);

#endif /* SYSTEM_H */
