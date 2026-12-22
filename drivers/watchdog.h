/*
 * watchdog.h - Independent watchdog (IWDG).
 *
 * Clocked from the ~32 kHz LSI, so it keeps running even if the main
 * clock fails. Once started it cannot be stopped except by a reset.
 * Note: the LSI is only accurate to roughly 17-47 kHz on the F401, so
 * choose a timeout with plenty of margin.
 */
#ifndef WATCHDOG_H
#define WATCHDOG_H

#include <stdint.h>

void watchdog_init(uint32_t timeout_ms); /* 1..4096 ms (nominal) */
void watchdog_kick(void);

#endif /* WATCHDOG_H */
