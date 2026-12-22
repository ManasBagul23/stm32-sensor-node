#include "mock_i2c.h"

#include <string.h>

static status_t check_call(mock_i2c_t *m, uint8_t addr7)
{
    const int call = m->calls++;
    if (call == m->fail_at_call) {
        return m->fail_status;
    }
    return (addr7 == m->addr) ? STATUS_OK : STATUS_NACK;
}

static status_t mock_write(void *ctx, uint8_t addr7, uint8_t reg, const uint8_t *data, size_t len)
{
    mock_i2c_t *m = (mock_i2c_t *)ctx;
    const status_t st = check_call(m, addr7);
    if (st != STATUS_OK) {
        return st;
    }
    for (size_t i = 0; i < len; i++) {
        const uint8_t r = (uint8_t)(reg + i);
        if (m->num_writes < MOCK_MAX_WRITES) {
            m->write_reg[m->num_writes] = r;
            m->write_val[m->num_writes] = data[i];
            m->num_writes++;
        }
        if (r != 0xE0u) { /* the reset register is write-only */
            m->regs[r] = data[i];
        }
    }
    return STATUS_OK;
}

static status_t mock_read(void *ctx, uint8_t addr7, uint8_t reg, uint8_t *data, size_t len)
{
    mock_i2c_t *m = (mock_i2c_t *)ctx;
    const status_t st = check_call(m, addr7);
    if (st != STATUS_OK) {
        return st;
    }
    for (size_t i = 0; i < len; i++) {
        data[i] = m->regs[(uint8_t)(reg + i)];
    }
    return STATUS_OK;
}

static void mock_delay(void *ctx, uint32_t ms)
{
    ((mock_i2c_t *)ctx)->delay_total_ms += ms;
}

void mock_i2c_init(mock_i2c_t *m, uint8_t addr)
{
    memset(m, 0, sizeof(*m));
    m->addr = addr;
    m->fail_at_call = -1;
    m->fail_status = STATUS_ERROR;
}

i2c_bus_t mock_i2c_bus(mock_i2c_t *m)
{
    const i2c_bus_t bus = { mock_write, mock_read, mock_delay, m };
    return bus;
}

int mock_i2c_last_write_index(const mock_i2c_t *m, uint8_t reg)
{
    for (int i = m->num_writes - 1; i >= 0; i--) {
        if (m->write_reg[i] == reg) {
            return i;
        }
    }
    return -1;
}

int mock_i2c_last_write(const mock_i2c_t *m, uint8_t reg)
{
    const int i = mock_i2c_last_write_index(m, reg);
    return (i < 0) ? -1 : m->write_val[i];
}
