#include "watchdog.h"

#include "stm32f401.h"

#define IWDG_PRESCALER_DIV32  3u      /* 32 kHz / 32 = 1 kHz -> 1 ms per count */
#define IWDG_RELOAD_MAX       4095u
#define IWDG_SYNC_LOOPS       100000UL

void watchdog_init(uint32_t timeout_ms)
{
    if (timeout_ms == 0u) {
        timeout_ms = 1u;
    }
    if (timeout_ms > (IWDG_RELOAD_MAX + 1u)) {
        timeout_ms = IWDG_RELOAD_MAX + 1u;
    }

    /* Freeze the watchdog while the core is halted by a debugger,
     * otherwise every breakpoint ends in a reset. */
    DBGMCU->APB1_FZ |= DBGMCU_APB1_FZ_IWDG;

    IWDG->KR  = IWDG_KEY_START;   /* also starts the LSI */
    IWDG->KR  = IWDG_KEY_UNLOCK;  /* allow writes to PR and RLR */
    IWDG->PR  = IWDG_PRESCALER_DIV32;
    IWDG->RLR = timeout_ms - 1u;

    /* PR/RLR cross into the LSI domain; wait for the update to complete. */
    for (uint32_t i = 0u; (i < IWDG_SYNC_LOOPS) && ((IWDG->SR & IWDG_SR_BUSY_Msk) != 0u); i++) {
    }
    IWDG->KR = IWDG_KEY_RELOAD;
}

void watchdog_kick(void)
{
    IWDG->KR = IWDG_KEY_RELOAD;
}
