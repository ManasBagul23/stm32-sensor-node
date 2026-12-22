/*
 * i2c_bus.h - Abstract I2C register-access interface.
 *
 * Sensor drivers talk to this interface instead of a concrete peripheral.
 * On the target it is backed by the STM32 I2C1 driver; in unit tests it is
 * backed by a simulated device (tests/mock_i2c.c). This dependency
 * injection is what lets the BME280 driver be tested without hardware.
 */
#ifndef I2C_BUS_H
#define I2C_BUS_H

#include <stddef.h>
#include <stdint.h>
#include "status.h"

typedef struct {
    status_t (*write)(void *ctx, uint8_t addr7, uint8_t reg, const uint8_t *data, size_t len);
    status_t (*read)(void *ctx, uint8_t addr7, uint8_t reg, uint8_t *data, size_t len);
    void     (*delay_ms)(void *ctx, uint32_t ms);
    void     *ctx;
} i2c_bus_t;

#endif /* I2C_BUS_H */
