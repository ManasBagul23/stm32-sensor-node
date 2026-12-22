/*
 * i2c.h - Polling I2C master driver for STM32F4 I2C1.
 *
 * Implements the reference-manual receive sequences for 1, 2 and N>2 bytes
 * (the F4 I2C peripheral needs ACK/POS/STOP to be set at exact points),
 * bounded timeouts on every wait, and automatic recovery from a stuck bus
 * (a slave holding SDA low after a reset mid-transfer).
 */
#ifndef I2C_H
#define I2C_H

#include <stddef.h>
#include <stdint.h>
#include "i2c_bus.h"
#include "status.h"

status_t i2c_init(uint32_t pclk1_hz, uint32_t bus_hz);

status_t i2c_write_reg(uint8_t addr7, uint8_t reg, const uint8_t *data, size_t len);
status_t i2c_read_regs(uint8_t addr7, uint8_t reg, uint8_t *data, size_t len);

/* STATUS_OK if a device acknowledges `addr7`, STATUS_NACK otherwise. */
status_t i2c_probe(uint8_t addr7);

/* i2c_bus_t adapter for hardware-independent drivers. */
const i2c_bus_t *i2c_bus(void);

uint32_t i2c_error_count(void);
uint32_t i2c_recovery_count(void);

#endif /* I2C_H */
