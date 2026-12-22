/*
 * telemetry.h - CRC-protected ASCII telemetry frames.
 *
 * Frame format (one line, NMEA-style):
 *
 *     $TLM,<seq>,<uptime_ms>,<temp_centi_C>,<pressure_Pa>,<humidity_milli_pct>*<CRC>\r\n
 *
 * <CRC> is CRC-16/CCITT-FALSE over every character between '$' and '*',
 * as 4 upper-case hex digits. Example:
 *
 *     $TLM,42,123456,2508,100653,45123*XXXX
 *
 * Human-readable with any serial terminal, yet a host tool can detect
 * corrupted lines and dropped samples (gaps in <seq>).
 */
#ifndef TELEMETRY_H
#define TELEMETRY_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define TELEMETRY_LINE_MAX 96u

typedef struct {
    uint32_t seq;
    uint32_t uptime_ms;
    int32_t  temperature_centi_c;
    uint32_t pressure_pa;
    uint32_t humidity_milli_pct;
} telemetry_sample_t;

/* Returns the frame length, or -1 if it does not fit in `size`. */
int telemetry_format(char *buf, size_t size, const telemetry_sample_t *sample);

/* Validates framing and CRC, then decodes. Trailing CR/LF is allowed. */
bool telemetry_parse(const char *line, telemetry_sample_t *out);

#endif /* TELEMETRY_H */
