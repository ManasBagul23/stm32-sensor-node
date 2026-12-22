/*
 * clock.h - System clock setup.
 *
 * HSI 16 MHz -> PLL -> 84 MHz SYSCLK/HCLK, APB1 42 MHz, APB2 84 MHz.
 * If the PLL fails to lock the system keeps running on HSI and the
 * getters report the real frequencies, so baud rates etc. stay correct.
 */
#ifndef CLOCK_H
#define CLOCK_H

#include <stdint.h>
#include "status.h"

status_t clock_init(void);
uint32_t clock_hclk_hz(void);
uint32_t clock_pclk1_hz(void);

#endif /* CLOCK_H */
