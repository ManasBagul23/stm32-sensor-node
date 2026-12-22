#include "telemetry.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "crc16.h"

#define TLM_PREFIX "TLM,"

int telemetry_format(char *buf, size_t size, const telemetry_sample_t *sample)
{
    if ((buf == NULL) || (sample == NULL) || (size == 0u)) {
        return -1;
    }

    const int body = snprintf(buf, size, "$" TLM_PREFIX "%lu,%lu,%ld,%lu,%lu",
                              (unsigned long)sample->seq,
                              (unsigned long)sample->uptime_ms,
                              (long)sample->temperature_centi_c,
                              (unsigned long)sample->pressure_pa,
                              (unsigned long)sample->humidity_milli_pct);
    if ((body < 0) || ((size_t)body >= size)) {
        return -1;
    }

    const uint16_t crc = crc16_ccitt(&buf[1], (size_t)body - 1u);
    const size_t remaining = size - (size_t)body;
    const int tail = snprintf(&buf[body], remaining, "*%04X\r\n", (unsigned)crc);
    if ((tail < 0) || ((size_t)tail >= remaining)) {
        return -1;
    }
    return body + tail;
}

static bool hex_digit(char c, uint16_t *value)
{
    if ((c >= '0') && (c <= '9')) {
        *value = (uint16_t)(c - '0');
    } else if ((c >= 'A') && (c <= 'F')) {
        *value = (uint16_t)(c - 'A' + 10);
    } else if ((c >= 'a') && (c <= 'f')) {
        *value = (uint16_t)(c - 'a' + 10);
    } else {
        return false;
    }
    return true;
}

/* Parses one unsigned field that must be followed by `terminator`. */
static bool next_u32(const char **cursor, char terminator, uint32_t *out)
{
    const char *p = *cursor;
    if ((*p < '0') || (*p > '9')) {
        return false;
    }
    char *end = NULL;
    const unsigned long v = strtoul(p, &end, 10);
    if (*end != terminator) {
        return false;
    }
    *out = (uint32_t)v;
    *cursor = end + 1;
    return true;
}

static bool next_i32(const char **cursor, char terminator, int32_t *out)
{
    const char *p = *cursor;
    if ((*p != '-') && ((*p < '0') || (*p > '9'))) {
        return false;
    }
    char *end = NULL;
    const long v = strtol(p, &end, 10);
    if ((end == p) || (*end != terminator)) {
        return false;
    }
    *out = (int32_t)v;
    *cursor = end + 1;
    return true;
}

bool telemetry_parse(const char *line, telemetry_sample_t *out)
{
    if ((line == NULL) || (out == NULL) || (line[0] != '$')) {
        return false;
    }

    const char *star = strchr(line, '*');
    if (star == NULL) {
        return false;
    }

    /* Exactly four hex digits, then end of line. */
    uint16_t expected = 0u;
    for (int i = 1; i <= 4; i++) {
        uint16_t nibble;
        if (!hex_digit(star[i], &nibble)) {
            return false;
        }
        expected = (uint16_t)((expected << 4) | nibble);
    }
    const char *rest = &star[5];
    while ((*rest == '\r') || (*rest == '\n')) {
        rest++;
    }
    if (*rest != '\0') {
        return false;
    }

    const char *body = &line[1];
    const size_t body_len = (size_t)(star - body);
    if (crc16_ccitt(body, body_len) != expected) {
        return false;
    }
    if (strncmp(body, TLM_PREFIX, strlen(TLM_PREFIX)) != 0) {
        return false;
    }

    telemetry_sample_t s;
    const char *p = body + strlen(TLM_PREFIX);
    if (!next_u32(&p, ',', &s.seq) ||
        !next_u32(&p, ',', &s.uptime_ms) ||
        !next_i32(&p, ',', &s.temperature_centi_c) ||
        !next_u32(&p, ',', &s.pressure_pa) ||
        !next_u32(&p, '*', &s.humidity_milli_pct)) {
        return false;
    }

    *out = s;
    return true;
}
