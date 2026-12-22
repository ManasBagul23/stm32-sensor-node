/*
 * mock_i2c.h - Simulated I2C device: a 256-byte register file behind an
 * i2c_bus_t, with write logging and fault injection.
 */
#ifndef MOCK_I2C_H
#define MOCK_I2C_H

#include <stdint.h>
#include "i2c_bus.h"

#define MOCK_MAX_WRITES 64

typedef struct {
    uint8_t  addr;               /* address the simulated device answers on */
    uint8_t  regs[256];

    int      fail_at_call;       /* 0-based bus call that fails; -1 = never */
    status_t fail_status;
    int      calls;

    int      num_writes;
    uint8_t  write_reg[MOCK_MAX_WRITES];
    uint8_t  write_val[MOCK_MAX_WRITES];

    uint32_t delay_total_ms;
} mock_i2c_t;

void      mock_i2c_init(mock_i2c_t *m, uint8_t addr);
i2c_bus_t mock_i2c_bus(mock_i2c_t *m);

/* Last value written to `reg`, or -1 if never written. */
int mock_i2c_last_write(const mock_i2c_t *m, uint8_t reg);
/* Index in the write log of the last write to `reg`, or -1. */
int mock_i2c_last_write_index(const mock_i2c_t *m, uint8_t reg);

#endif /* MOCK_I2C_H */
