#include "clock.h"

#include <stdbool.h>
#include "stm32f401.h"

#define HSI_HZ          16000000UL

/* VCO in = 16 MHz / M = 1 MHz; VCO out = 1 MHz * N = 336 MHz;
 * SYSCLK = VCO / P = 84 MHz; USB/SDIO clock = VCO / Q = 48 MHz. */
#define PLL_M           16UL
#define PLL_N           336UL
#define PLL_P           4UL
#define PLL_Q           7UL
#define PLL_HZ          84000000UL

/* 2.7-3.6 V supply: 2 flash wait states for 60 < HCLK <= 84 MHz (RM0368 3.4). */
#define FLASH_LATENCY   2UL

/* Busy-wait bound; SysTick is not running yet at this point. */
#define CLOCK_TIMEOUT_LOOPS 200000UL

static uint32_t s_hclk_hz  = HSI_HZ;
static uint32_t s_pclk1_hz = HSI_HZ;

static bool wait_for(volatile uint32_t *reg, uint32_t mask, uint32_t value)
{
    for (uint32_t i = 0u; i < CLOCK_TIMEOUT_LOOPS; i++) {
        if ((*reg & mask) == value) {
            return true;
        }
    }
    return false;
}

status_t clock_init(void)
{
    RCC->CR |= RCC_CR_HSION;
    if (!wait_for(&RCC->CR, RCC_CR_HSIRDY, RCC_CR_HSIRDY)) {
        return STATUS_TIMEOUT;
    }

    /* Run from HSI while the PLL is reconfigured. */
    RCC->CFGR = (RCC->CFGR & ~RCC_CFGR_SW_Msk) | RCC_CFGR_SW_HSI;
    (void)wait_for(&RCC->CFGR, RCC_CFGR_SWS_Msk, RCC_CFGR_SWS_HSI);
    RCC->CR &= ~RCC_CR_PLLON;
    (void)wait_for(&RCC->CR, RCC_CR_PLLRDY, 0u);

    RCC->PLLCFGR = (PLL_M << RCC_PLLCFGR_PLLM_Pos) |
                   (PLL_N << RCC_PLLCFGR_PLLN_Pos) |
                   (((PLL_P / 2UL) - 1UL) << RCC_PLLCFGR_PLLP_Pos) |
                   (PLL_Q << RCC_PLLCFGR_PLLQ_Pos);   /* PLLSRC = HSI */

    /* Flash wait states must be raised BEFORE the clock goes up. */
    FLASH_IF->ACR = FLASH_LATENCY | FLASH_ACR_PRFTEN | FLASH_ACR_ICEN | FLASH_ACR_DCEN;
    if ((FLASH_IF->ACR & FLASH_ACR_LATENCY_Msk) != FLASH_LATENCY) {
        return STATUS_ERROR;
    }

    /* AHB /1, APB1 /2 (APB1 max is 42 MHz), APB2 /1. */
    RCC->CFGR = (RCC->CFGR & ~(RCC_CFGR_HPRE_Msk | RCC_CFGR_PPRE1_Msk | RCC_CFGR_PPRE2_Msk)) |
                RCC_CFGR_PPRE1_DIV2;
    s_hclk_hz  = HSI_HZ;
    s_pclk1_hz = HSI_HZ / 2UL;

    RCC->CR |= RCC_CR_PLLON;
    if (!wait_for(&RCC->CR, RCC_CR_PLLRDY, RCC_CR_PLLRDY)) {
        return STATUS_TIMEOUT; /* stay on HSI */
    }

    RCC->CFGR = (RCC->CFGR & ~RCC_CFGR_SW_Msk) | RCC_CFGR_SW_PLL;
    if (!wait_for(&RCC->CFGR, RCC_CFGR_SWS_Msk, RCC_CFGR_SWS_PLL)) {
        return STATUS_TIMEOUT;
    }

    s_hclk_hz  = PLL_HZ;
    s_pclk1_hz = PLL_HZ / 2UL;
    return STATUS_OK;
}

uint32_t clock_hclk_hz(void)
{
    return s_hclk_hz;
}

uint32_t clock_pclk1_hz(void)
{
    return s_pclk1_hz;
}
