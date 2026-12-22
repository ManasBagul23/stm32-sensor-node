/*
 * fixed_fmt.h - Format fixed-point integers without floating point.
 *
 * fmt_fixed(buf, n, -5, 2) -> "-0.05"   (the naive value/100, value%100
 * approach prints "0.-5" or loses the sign; this one does not).
 */
#ifndef FIXED_FMT_H
#define FIXED_FMT_H

#include <stddef.h>
#include <stdint.h>

/*
 * Writes `value / 10^decimals` as a decimal string (decimals is capped at 9).
 * Returns the snprintf()-style length (may exceed size-1 on truncation).
 */
int fmt_fixed(char *buf, size_t size, int32_t value, unsigned decimals);

#endif /* FIXED_FMT_H */
