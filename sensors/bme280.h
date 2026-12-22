/*
 * bme280.h - Driver for the Bosch BME280 (temperature, pressure, humidity)
 * and BMP280 (temperature, pressure) over I2C.
 *
 * - Talks to the bus only through i2c_bus_t, so it is hardware independent.
 * - Non-blocking measurement API (start / poll / read) that fits a
 *   cooperative scheduler: no busy-waiting for the conversion.
 * - Integer-only compensation (Bosch reference algorithms, rewritten to
 *   avoid left-shifting negative values, which is undefined behaviour in C).
 */
#ifndef BME280_H
#define BME280_H

#include <stdbool.h>
#include <stdint.h>
#include "i2c_bus.h"
#include "status.h"

#define BME280_I2C_ADDR_PRIMARY    0x76u  /* SDO tied to GND */
#define BME280_I2C_ADDR_SECONDARY  0x77u  /* SDO tied to VDDIO */

#define BME280_CHIP_ID             0x60u
#define BMP280_CHIP_ID             0x58u

/* Register map */
#define BME280_REG_CALIB_TP        0x88u
#define BME280_CALIB_TP_LEN        26u    /* 0x88..0xA1 (incl. dig_H1 at 0xA1) */
#define BME280_REG_CHIP_ID         0xD0u
#define BME280_REG_RESET           0xE0u
#define BME280_REG_CALIB_H         0xE1u
#define BME280_CALIB_H_LEN         7u     /* 0xE1..0xE7 */
#define BME280_REG_CTRL_HUM        0xF2u
#define BME280_REG_STATUS          0xF3u
#define BME280_REG_CTRL_MEAS       0xF4u
#define BME280_REG_CONFIG          0xF5u
#define BME280_REG_DATA            0xF7u  /* press[3], temp[3], hum[2] */

#define BME280_RESET_CMD           0xB6u
#define BME280_STATUS_MEASURING    0x08u
#define BME280_STATUS_IM_UPDATE    0x01u
#define BME280_MODE_SLEEP          0x00u
#define BME280_MODE_FORCED         0x01u

typedef enum {
    BME280_OSR_SKIP = 0,
    BME280_OSR_X1   = 1,
    BME280_OSR_X2   = 2,
    BME280_OSR_X4   = 3,
    BME280_OSR_X8   = 4,
    BME280_OSR_X16  = 5,
} bme280_osr_t;

typedef enum {
    BME280_FILTER_OFF = 0,
    BME280_FILTER_2   = 1,
    BME280_FILTER_4   = 2,
    BME280_FILTER_8   = 3,
    BME280_FILTER_16  = 4,
} bme280_filter_t;

typedef struct {
    bme280_osr_t    osr_t;
    bme280_osr_t    osr_p;
    bme280_osr_t    osr_h;
    bme280_filter_t filter;
} bme280_config_t;

/* Factory trimming parameters (datasheet section 4.2.2). */
typedef struct {
    uint16_t T1; int16_t T2; int16_t T3;
    uint16_t P1; int16_t P2; int16_t P3; int16_t P4; int16_t P5;
    int16_t  P6; int16_t P7; int16_t P8; int16_t P9;
    uint8_t  H1; int16_t H2; uint8_t H3; int16_t H4; int16_t H5; int8_t H6;
} bme280_calib_t;

typedef struct {
    int32_t  temperature_centi_c;  /* 2508   -> 25.08 degC */
    uint32_t pressure_pa;          /* 100653 -> 1006.53 hPa */
    uint32_t humidity_milli_pct;   /* 45123  -> 45.123 %RH (0 on BMP280) */
} bme280_sample_t;

typedef struct {
    const i2c_bus_t *bus;
    uint8_t          addr;
    uint8_t          chip_id;
    bool             has_humidity;  /* false for BMP280 */
    bme280_config_t  cfg;
    bme280_calib_t   calib;
} bme280_t;

/* Probe, soft-reset, load calibration and apply cfg (device left asleep). */
status_t bme280_init(bme280_t *dev, const i2c_bus_t *bus, uint8_t addr, const bme280_config_t *cfg);

/* Start one conversion in forced mode; the device returns to sleep after. */
status_t bme280_start_forced(const bme280_t *dev);

status_t bme280_is_measuring(const bme280_t *dev, bool *measuring);

/* Read and compensate the latest conversion result. */
status_t bme280_read(const bme280_t *dev, bme280_sample_t *sample);

/* Worst-case conversion time (datasheet appendix B). */
uint32_t bme280_measure_time_us(const bme280_config_t *cfg, bool has_humidity);

/* ---- Pure functions, exposed for unit testing ---------------------------- */
void bme280_parse_calibration(const uint8_t tp[BME280_CALIB_TP_LEN],
                              const uint8_t h[BME280_CALIB_H_LEN],
                              bme280_calib_t *calib);

/* Returns degC * 100; also outputs t_fine for the other two. */
int32_t  bme280_compensate_temperature(const bme280_calib_t *c, int32_t adc_t, int32_t *t_fine);
/* Returns Pa in Q24.8 (divide by 256). */
uint32_t bme280_compensate_pressure(const bme280_calib_t *c, int32_t adc_p, int32_t t_fine);
/* Returns %RH in Q22.10 (divide by 1024). */
uint32_t bme280_compensate_humidity(const bme280_calib_t *c, int32_t adc_h, int32_t t_fine);

#endif /* BME280_H */
