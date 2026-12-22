#include "fixed_fmt.h"

#include <stdbool.h>
#include <stdio.h>

int fmt_fixed(char *buf, size_t size, int32_t value, unsigned decimals)
{
    static const uint32_t pow10[] = {
        1UL, 10UL, 100UL, 1000UL, 10000UL, 100000UL,
        1000000UL, 10000000UL, 100000000UL, 1000000000UL,
    };

    if (decimals > 9u) {
        decimals = 9u;
    }

    const bool neg = value < 0;
    /* Widen before negating so INT32_MIN does not overflow. */
    const uint32_t magnitude = neg ? (uint32_t)(-(int64_t)value) : (uint32_t)value;
    const char *sign = neg ? "-" : "";

    if (decimals == 0u) {
        return snprintf(buf, size, "%s%lu", sign, (unsigned long)magnitude);
    }

    const uint32_t div = pow10[decimals];
    return snprintf(buf, size, "%s%lu.%0*lu", sign,
                    (unsigned long)(magnitude / div), (int)decimals,
                    (unsigned long)(magnitude % div));
}
