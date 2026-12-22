/*
 * systick.h - 1 ms system tick and time base.
 */
#ifndef SYSTICK_H
#define SYSTICK_H

#include <stdint.h>

void     systick_init(uint32_t hclk_hz);
uint32_t systick_ms(void);              /* wraps after ~49.7 days */
void     systick_delay_ms(uint32_t ms); /* sleeps (WFI) for at least `ms` */

#endif /* SYSTICK_H */
