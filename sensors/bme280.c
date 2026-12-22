#include "bme280.h"

#include <stddef.h>
#include <string.h>

#define ADC_SKIPPED_20BIT   0x80000L  /* value reported for a skipped T/P channel */
#define ADC_SKIPPED_16BIT   0x8000L   /* ...and for a skipped humidity channel */
#define RESET_POLL_ATTEMPTS 10u

/* ---- Bus helpers --------------------------------------------------------- */
static status_t reg_read(const bme280_t *dev, uint8_t reg, uint8_t *buf, size_t len)
{
    return dev->bus->read(dev->bus->ctx, dev->addr, reg, buf, len);
}

static status_t reg_write(const bme280_t *dev, uint8_t reg, uint8_t value)
{
    return dev->bus->write(dev->bus->ctx, dev->addr, reg, &value, 1u);
}

static void delay_ms(const bme280_t *dev, uint32_t ms)
{
    if (dev->bus->delay_ms != NULL) {
        dev->bus->delay_ms(dev->bus->ctx, ms);
    }
}

static uint16_t le_u16(const uint8_t *p)
{
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

static int16_t le_s16(const uint8_t *p)
{
    return (int16_t)le_u16(p);
}

static uint8_t ctrl_meas_value(const bme280_config_t *cfg, uint8_t mode)
{
    return (uint8_t)(((uint8_t)cfg->osr_t << 5) | ((uint8_t)cfg->osr_p << 2) | mode);
}

/* ---- Calibration --------------------------------------------------------- */
void bme280_parse_calibration(const uint8_t tp[BME280_CALIB_TP_LEN],
                              const uint8_t h[BME280_CALIB_H_LEN],
                              bme280_calib_t *c)
{
    memset(c, 0, sizeof(*c));

    c->T1 = le_u16(&tp[0]);
    c->T2 = le_s16(&tp[2]);
    c->T3 = le_s16(&tp[4]);
    c->P1 = le_u16(&tp[6]);
    c->P2 = le_s16(&tp[8]);
    c->P3 = le_s16(&tp[10]);
    c->P4 = le_s16(&tp[12]);
    c->P5 = le_s16(&tp[14]);
    c->P6 = le_s16(&tp[16]);
    c->P7 = le_s16(&tp[18]);
    c->P8 = le_s16(&tp[20]);
    c->P9 = le_s16(&tp[22]);
    /* tp[24] (0xA0) is unused */
    c->H1 = tp[25];

    if (h != NULL) {
        c->H2 = le_s16(&h[0]);
        c->H3 = h[2];
        /* H4/H5 are signed 12-bit values sharing the nibbles of 0xE5. */
        c->H4 = (int16_t)(((int16_t)(int8_t)h[3] * 16) | (int16_t)(h[4] & 0x0Fu));
        c->H5 = (int16_t)(((int16_t)(int8_t)h[5] * 16) | (int16_t)(h[4] >> 4));
        c->H6 = (int8_t)h[6];
    }
}

/* ---- Compensation (BME280 datasheet section 4.2.3) -----------------------
 * Right shifts of negative numbers are implementation-defined in C; GCC
 * defines them as arithmetic shifts, which is what Bosch's code relies on.
 * Left shifts of possibly-negative values are replaced by multiplication.
 */
int32_t bme280_compensate_temperature(const bme280_calib_t *c, int32_t adc_t, int32_t *t_fine)
{
    const int32_t var1 = (((adc_t >> 3) - ((int32_t)c->T1 * 2)) * (int32_t)c->T2) >> 11;
    const int32_t d    = (adc_t >> 4) - (int32_t)c->T1;
    const int32_t var2 = (((d * d) >> 12) * (int32_t)c->T3) >> 14;
    const int32_t fine = var1 + var2;

    if (t_fine != NULL) {
        *t_fine = fine;
    }
    return (fine * 5 + 128) >> 8;
}

uint32_t bme280_compensate_pressure(const bme280_calib_t *c, int32_t adc_p, int32_t t_fine)
{
    int64_t var1 = (int64_t)t_fine - 128000;
    int64_t var2 = var1 * var1 * (int64_t)c->P6;
    var2 = var2 + (var1 * (int64_t)c->P5 * 131072);          /* << 17 */
    var2 = var2 + ((int64_t)c->P4 * 34359738368LL);          /* << 35 */
    var1 = ((var1 * var1 * (int64_t)c->P3) >> 8) + (var1 * (int64_t)c->P2 * 4096); /* << 12 */
    var1 = ((((int64_t)1) << 47) + var1) * (int64_t)c->P1 >> 33;

    if (var1 == 0) {
        return 0u; /* avoid division by zero (invalid calibration) */
    }

    int64_t p = 1048576 - (int64_t)adc_p;
    p = ((p * 2147483648LL) - var2) * 3125 / var1;           /* << 31 */
    var1 = ((int64_t)c->P9 * (p >> 13) * (p >> 13)) >> 25;
    var2 = ((int64_t)c->P8 * p) >> 19;
    p = ((p + var1 + var2) >> 8) + ((int64_t)c->P7 * 16);    /* << 4 */
    return (uint32_t)p;
}

uint32_t bme280_compensate_humidity(const bme280_calib_t *c, int32_t adc_h, int32_t t_fine)
{
    int32_t v = t_fine - 76800;

    const int32_t a = ((adc_h * 16384) - ((int32_t)c->H4 * 1048576) - ((int32_t)c->H5 * v) + 16384) >> 15;
    const int32_t b = (((((((v * (int32_t)c->H6) >> 10) *
                           (((v * (int32_t)c->H3) >> 11) + 32768)) >> 10) + 2097152) *
                        (int32_t)c->H2) + 8192) >> 14;
    v = a * b;
    v = v - (((((v >> 15) * (v >> 15)) >> 7) * (int32_t)c->H1) >> 4);

    if (v < 0) {
        v = 0;
    }
    if (v > 419430400) { /* 100 %RH in Q22.10 << 12 */
        v = 419430400;
    }
    return (uint32_t)(v >> 12);
}

/* ---- Device API ---------------------------------------------------------- */
status_t bme280_init(bme280_t *dev, const i2c_bus_t *bus, uint8_t addr, const bme280_config_t *cfg)
{
    if ((dev == NULL) || (bus == NULL) || (bus->read == NULL) || (bus->write == NULL) || (cfg == NULL)) {
        return STATUS_INVALID_ARG;
    }

    memset(dev, 0, sizeof(*dev));
    dev->bus  = bus;
    dev->addr = addr;
    dev->cfg  = *cfg;

    uint8_t id = 0u;
    status_t st = reg_read(dev, BME280_REG_CHIP_ID, &id, 1u);
    if (st != STATUS_OK) {
        return st;
    }
    if (id == BME280_CHIP_ID) {
        dev->has_humidity = true;
    } else if (id == BMP280_CHIP_ID) {
        dev->has_humidity = false;
    } else {
        return STATUS_NO_DEVICE;
    }
    dev->chip_id = id;

    st = reg_write(dev, BME280_REG_RESET, BME280_RESET_CMD);
    if (st != STATUS_OK) {
        return st;
    }

    /* Wait for the NVM calibration data to be copied after reset (~2 ms). */
    uint8_t status = BME280_STATUS_IM_UPDATE;
    for (unsigned attempt = 0u; (status & BME280_STATUS_IM_UPDATE) != 0u; attempt++) {
        if (attempt >= RESET_POLL_ATTEMPTS) {
            return STATUS_TIMEOUT;
        }
        delay_ms(dev, 2u);
        st = reg_read(dev, BME280_REG_STATUS, &status, 1u);
        if (st != STATUS_OK) {
            return st;
        }
    }

    uint8_t tp[BME280_CALIB_TP_LEN];
    uint8_t h[BME280_CALIB_H_LEN];
    st = reg_read(dev, BME280_REG_CALIB_TP, tp, sizeof(tp));
    if ((st == STATUS_OK) && dev->has_humidity) {
        st = reg_read(dev, BME280_REG_CALIB_H, h, sizeof(h));
    }
    if (st != STATUS_OK) {
        return st;
    }
    bme280_parse_calibration(tp, dev->has_humidity ? h : NULL, &dev->calib);

    /* "config" writes may be ignored in normal mode; the device is asleep now. */
    st = reg_write(dev, BME280_REG_CONFIG, (uint8_t)(((uint8_t)cfg->filter & 0x07u) << 2));
    if ((st == STATUS_OK) && dev->has_humidity) {
        /* ctrl_hum only takes effect after a subsequent ctrl_meas write. */
        st = reg_write(dev, BME280_REG_CTRL_HUM, (uint8_t)((uint8_t)cfg->osr_h & 0x07u));
    }
    if (st == STATUS_OK) {
        st = reg_write(dev, BME280_REG_CTRL_MEAS, ctrl_meas_value(cfg, BME280_MODE_SLEEP));
    }
    return st;
}

status_t bme280_start_forced(const bme280_t *dev)
{
    if (dev->has_humidity) {
        const status_t st = reg_write(dev, BME280_REG_CTRL_HUM, (uint8_t)((uint8_t)dev->cfg.osr_h & 0x07u));
        if (st != STATUS_OK) {
            return st;
        }
    }
    return reg_write(dev, BME280_REG_CTRL_MEAS, ctrl_meas_value(&dev->cfg, BME280_MODE_FORCED));
}

status_t bme280_is_measuring(const bme280_t *dev, bool *measuring)
{
    uint8_t status = 0u;
    const status_t st = reg_read(dev, BME280_REG_STATUS, &status, 1u);
    if (st == STATUS_OK) {
        *measuring = (status & BME280_STATUS_MEASURING) != 0u;
    }
    return st;
}

status_t bme280_read(const bme280_t *dev, bme280_sample_t *sample)
{
    uint8_t raw[8] = { 0 };
    /* One burst read so all channels come from the same conversion. */
    const status_t st = reg_read(dev, BME280_REG_DATA, raw, dev->has_humidity ? 8u : 6u);
    if (st != STATUS_OK) {
        return st;
    }

    const int32_t adc_p = ((int32_t)raw[0] << 12) | ((int32_t)raw[1] << 4) | ((int32_t)raw[2] >> 4);
    const int32_t adc_t = ((int32_t)raw[3] << 12) | ((int32_t)raw[4] << 4) | ((int32_t)raw[5] >> 4);
    const int32_t adc_h = ((int32_t)raw[6] << 8) | (int32_t)raw[7];

    if (adc_t == ADC_SKIPPED_20BIT) {
        return STATUS_NO_DATA; /* no conversion has completed yet */
    }

    int32_t t_fine = 0;
    sample->temperature_centi_c = bme280_compensate_temperature(&dev->calib, adc_t, &t_fine);

    sample->pressure_pa = 0u;
    if (adc_p != ADC_SKIPPED_20BIT) {
        const uint32_t q24_8 = bme280_compensate_pressure(&dev->calib, adc_p, t_fine);
        sample->pressure_pa = (q24_8 + 128u) >> 8; /* round to whole Pa */
    }

    sample->humidity_milli_pct = 0u;
    if (dev->has_humidity && (adc_h != ADC_SKIPPED_16BIT)) {
        const uint32_t q22_10 = bme280_compensate_humidity(&dev->calib, adc_h, t_fine);
        sample->humidity_milli_pct = (uint32_t)(((uint64_t)q22_10 * 1000u + 512u) >> 10);
    }
    return STATUS_OK;
}

static uint32_t osr_samples(bme280_osr_t osr)
{
    return (osr == BME280_OSR_SKIP) ? 0u : (1u << ((unsigned)osr - 1u));
}

uint32_t bme280_measure_time_us(const bme280_config_t *cfg, bool has_humidity)
{
    uint32_t t = 1250u + 2300u * osr_samples(cfg->osr_t);
    if (cfg->osr_p != BME280_OSR_SKIP) {
        t += 2300u * osr_samples(cfg->osr_p) + 575u;
    }
    if (has_humidity && (cfg->osr_h != BME280_OSR_SKIP)) {
        t += 2300u * osr_samples(cfg->osr_h) + 575u;
    }
    return t;
}
