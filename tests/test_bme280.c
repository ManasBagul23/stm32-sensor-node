/*
 * BME280 driver tests.
 *
 * Calibration T1..P9 and the raw ADC values are the worked example from
 * the Bosch BMP280 datasheet (expected: 25.08 degC, ~100653 Pa). The
 * integer compensation is also cross-checked against Bosch's floating-point
 * reference formulas over a sweep of inputs.
 */
#include <stdint.h>
#include "bme280.h"
#include "mock_i2c.h"
#include "test.h"

static const bme280_calib_t k_calib = {
    .T1 = 27504, .T2 = 26435, .T3 = -1000,
    .P1 = 36477, .P2 = -10685, .P3 = 3024, .P4 = 2855, .P5 = 140,
    .P6 = -7, .P7 = 15500, .P8 = -14600, .P9 = 6000,
    /* typical humidity trimming values from a real BME280 */
    .H1 = 75, .H2 = 370, .H3 = 0, .H4 = 309, .H5 = 50, .H6 = 30,
};

#define DS_ADC_T 519888
#define DS_ADC_P 415148

static const bme280_config_t k_cfg = {
    BME280_OSR_X2, BME280_OSR_X16, BME280_OSR_X1, BME280_FILTER_4
};

/* ---- encode calibration the way the chip stores it --------------------------- */
static void put_le16(uint8_t *p, int v)
{
    p[0] = (uint8_t)(v & 0xFF);
    p[1] = (uint8_t)((v >> 8) & 0xFF);
}

static void encode_calibration(const bme280_calib_t *c, uint8_t tp[26], uint8_t h[7])
{
    memset(tp, 0, 26);
    put_le16(&tp[0], c->T1);  put_le16(&tp[2], c->T2);  put_le16(&tp[4], c->T3);
    put_le16(&tp[6], c->P1);  put_le16(&tp[8], c->P2);  put_le16(&tp[10], c->P3);
    put_le16(&tp[12], c->P4); put_le16(&tp[14], c->P5); put_le16(&tp[16], c->P6);
    put_le16(&tp[18], c->P7); put_le16(&tp[20], c->P8); put_le16(&tp[22], c->P9);
    tp[25] = c->H1;

    put_le16(&h[0], c->H2);
    h[2] = c->H3;
    h[3] = (uint8_t)((c->H4 >> 4) & 0xFF);
    h[4] = (uint8_t)((c->H4 & 0x0F) | ((c->H5 & 0x0F) << 4));
    h[5] = (uint8_t)((c->H5 >> 4) & 0xFF);
    h[6] = (uint8_t)c->H6;
}

static void load_device(mock_i2c_t *m, uint8_t chip_id, const bme280_calib_t *c)
{
    uint8_t tp[26], h[7];
    encode_calibration(c, tp, h);
    memcpy(&m->regs[BME280_REG_CALIB_TP], tp, sizeof(tp));
    memcpy(&m->regs[BME280_REG_CALIB_H], h, sizeof(h));
    m->regs[BME280_REG_CHIP_ID] = chip_id;
    m->regs[BME280_REG_STATUS] = 0;
}

static void load_raw(mock_i2c_t *m, int32_t adc_p, int32_t adc_t, int32_t adc_h)
{
    uint8_t *d = &m->regs[BME280_REG_DATA];
    d[0] = (uint8_t)(adc_p >> 12); d[1] = (uint8_t)(adc_p >> 4); d[2] = (uint8_t)((adc_p & 0xF) << 4);
    d[3] = (uint8_t)(adc_t >> 12); d[4] = (uint8_t)(adc_t >> 4); d[5] = (uint8_t)((adc_t & 0xF) << 4);
    d[6] = (uint8_t)(adc_h >> 8);  d[7] = (uint8_t)adc_h;
}

/* ---- Bosch floating-point reference formulas ---------------------------------- */
static double ref_pressure(const bme280_calib_t *c, int32_t adc_p, int32_t t_fine)
{
    double var1 = ((double)t_fine / 2.0) - 64000.0;
    double var2 = var1 * var1 * c->P6 / 32768.0;
    var2 = var2 + var1 * c->P5 * 2.0;
    var2 = (var2 / 4.0) + (c->P4 * 65536.0);
    var1 = (c->P3 * var1 * var1 / 524288.0 + c->P2 * var1) / 524288.0;
    var1 = (1.0 + var1 / 32768.0) * c->P1;
    if (var1 == 0.0) {
        return 0.0;
    }
    double p = 1048576.0 - (double)adc_p;
    p = (p - (var2 / 4096.0)) * 6250.0 / var1;
    var1 = c->P9 * p * p / 2147483648.0;
    var2 = p * c->P8 / 32768.0;
    return p + (var1 + var2 + c->P7) / 16.0;
}

static double ref_humidity(const bme280_calib_t *c, int32_t adc_h, int32_t t_fine)
{
    double h = (double)t_fine - 76800.0;
    h = (adc_h - (c->H4 * 64.0 + c->H5 / 16384.0 * h)) *
        (c->H2 / 65536.0 * (1.0 + c->H6 / 67108864.0 * h * (1.0 + c->H3 / 67108864.0 * h)));
    h = h * (1.0 - c->H1 * h / 524288.0);
    if (h > 100.0) {
        h = 100.0;
    } else if (h < 0.0) {
        h = 0.0;
    }
    return h;
}

/* ---- pure function tests --------------------------------------------------------- */
static void test_parse_calibration_round_trip(void)
{
    uint8_t tp[26], h[7];
    encode_calibration(&k_calib, tp, h);
    bme280_calib_t c;
    bme280_parse_calibration(tp, h, &c);

    ASSERT_EQ(27504, c.T1);
    ASSERT_EQ(-1000, c.T3);
    ASSERT_EQ(-10685, c.P2);
    ASSERT_EQ(-14600, c.P8);
    ASSERT_EQ(75, c.H1);
    ASSERT_EQ(370, c.H2);
    ASSERT_EQ(309, c.H4);
    ASSERT_EQ(50, c.H5);
    ASSERT_EQ(30, c.H6);
}

static void test_parse_negative_12bit_humidity_terms(void)
{
    bme280_calib_t in = k_calib;
    in.H4 = -100;
    in.H5 = -7;
    in.H6 = -3;
    uint8_t tp[26], h[7];
    encode_calibration(&in, tp, h);

    bme280_calib_t c;
    bme280_parse_calibration(tp, h, &c);
    ASSERT_EQ(-100, c.H4);
    ASSERT_EQ(-7, c.H5);
    ASSERT_EQ(-3, c.H6);
}

static void test_temperature_datasheet_example(void)
{
    int32_t t_fine = 0;
    ASSERT_EQ(2508, bme280_compensate_temperature(&k_calib, DS_ADC_T, &t_fine));
    ASSERT_EQ(128422, t_fine);
}

static void test_pressure_datasheet_example(void)
{
    int32_t t_fine = 0;
    (void)bme280_compensate_temperature(&k_calib, DS_ADC_T, &t_fine);
    const uint32_t q24_8 = bme280_compensate_pressure(&k_calib, DS_ADC_P, t_fine);
    ASSERT_NEAR(100653.27, q24_8 / 256.0, 0.5);
}

static void test_pressure_matches_float_reference(void)
{
    const int32_t adc_ts[] = { 420000, 470000, DS_ADC_T, 560000 };
    for (unsigned i = 0; i < sizeof(adc_ts) / sizeof(adc_ts[0]); i++) {
        int32_t t_fine;
        (void)bme280_compensate_temperature(&k_calib, adc_ts[i], &t_fine);
        for (int32_t adc_p = 250000; adc_p <= 600000; adc_p += 2500) {
            const double fixed = bme280_compensate_pressure(&k_calib, adc_p, t_fine) / 256.0;
            ASSERT_NEAR(ref_pressure(&k_calib, adc_p, t_fine), fixed, 1.0);
        }
    }
}

static void test_humidity_matches_float_reference(void)
{
    const int32_t adc_ts[] = { 420000, 470000, DS_ADC_T, 560000 };
    for (unsigned i = 0; i < sizeof(adc_ts) / sizeof(adc_ts[0]); i++) {
        int32_t t_fine;
        (void)bme280_compensate_temperature(&k_calib, adc_ts[i], &t_fine);
        for (int32_t adc_h = 15000; adc_h <= 50000; adc_h += 250) {
            const double fixed = bme280_compensate_humidity(&k_calib, adc_h, t_fine) / 1024.0;
            ASSERT_NEAR(ref_humidity(&k_calib, adc_h, t_fine), fixed, 0.1);
        }
    }
}

static void test_humidity_is_clamped(void)
{
    int32_t t_fine;
    (void)bme280_compensate_temperature(&k_calib, DS_ADC_T, &t_fine);
    ASSERT_EQ(0, bme280_compensate_humidity(&k_calib, 0, t_fine));
    ASSERT_EQ(100 * 1024, bme280_compensate_humidity(&k_calib, 65535, t_fine));
}

static void test_measure_time(void)
{
    const bme280_config_t x1 = { BME280_OSR_X1, BME280_OSR_X1, BME280_OSR_X1, BME280_FILTER_OFF };
    ASSERT_EQ(9300, bme280_measure_time_us(&x1, true));   /* datasheet: 9.3 ms */
    ASSERT_EQ(6425, bme280_measure_time_us(&x1, false));  /* BMP280: no humidity */

    const bme280_config_t x16 = { BME280_OSR_X16, BME280_OSR_X16, BME280_OSR_X16, BME280_FILTER_OFF };
    ASSERT_EQ(112800, bme280_measure_time_us(&x16, true)); /* datasheet: 112.8 ms */
}

/* ---- device tests (mock bus) -------------------------------------------------- */
static void test_init_configures_bme280(void)
{
    mock_i2c_t m;
    mock_i2c_init(&m, BME280_I2C_ADDR_PRIMARY);
    load_device(&m, BME280_CHIP_ID, &k_calib);
    const i2c_bus_t bus = mock_i2c_bus(&m);

    bme280_t dev;
    ASSERT_EQ(STATUS_OK, bme280_init(&dev, &bus, BME280_I2C_ADDR_PRIMARY, &k_cfg));
    ASSERT_TRUE(dev.has_humidity);
    ASSERT_EQ(-10685, dev.calib.P2);
    ASSERT_EQ(309, dev.calib.H4);

    ASSERT_EQ(BME280_RESET_CMD, mock_i2c_last_write(&m, BME280_REG_RESET));
    ASSERT_TRUE(m.delay_total_ms >= 2);
    ASSERT_EQ(BME280_FILTER_4 << 2, mock_i2c_last_write(&m, BME280_REG_CONFIG));
    ASSERT_EQ(BME280_OSR_X1, mock_i2c_last_write(&m, BME280_REG_CTRL_HUM));
    /* osr_t=x2 (010), osr_p=x16 (101), mode=sleep (00) */
    ASSERT_EQ(0x54, mock_i2c_last_write(&m, BME280_REG_CTRL_MEAS));
    /* ctrl_hum only latches when ctrl_meas is written afterwards */
    ASSERT_TRUE(mock_i2c_last_write_index(&m, BME280_REG_CTRL_HUM) <
                mock_i2c_last_write_index(&m, BME280_REG_CTRL_MEAS));
}

static void test_init_detects_bmp280(void)
{
    mock_i2c_t m;
    mock_i2c_init(&m, BME280_I2C_ADDR_SECONDARY);
    load_device(&m, BMP280_CHIP_ID, &k_calib);
    const i2c_bus_t bus = mock_i2c_bus(&m);

    bme280_t dev;
    ASSERT_EQ(STATUS_OK, bme280_init(&dev, &bus, BME280_I2C_ADDR_SECONDARY, &k_cfg));
    ASSERT_FALSE(dev.has_humidity);
    ASSERT_EQ(-1, mock_i2c_last_write(&m, BME280_REG_CTRL_HUM));
}

static void test_init_errors(void)
{
    mock_i2c_t m;
    mock_i2c_init(&m, BME280_I2C_ADDR_PRIMARY);
    load_device(&m, 0x42, &k_calib); /* some other chip */
    i2c_bus_t bus = mock_i2c_bus(&m);
    bme280_t dev;

    ASSERT_EQ(STATUS_NO_DEVICE, bme280_init(&dev, &bus, BME280_I2C_ADDR_PRIMARY, &k_cfg));
    ASSERT_EQ(STATUS_NACK, bme280_init(&dev, &bus, BME280_I2C_ADDR_SECONDARY, &k_cfg));
    ASSERT_EQ(STATUS_INVALID_ARG, bme280_init(&dev, NULL, BME280_I2C_ADDR_PRIMARY, &k_cfg));

    /* bus error while reading calibration is propagated */
    mock_i2c_init(&m, BME280_I2C_ADDR_PRIMARY);
    load_device(&m, BME280_CHIP_ID, &k_calib);
    bus = mock_i2c_bus(&m);
    m.fail_at_call = 3; /* id, reset, status, -> calib */
    m.fail_status = STATUS_TIMEOUT;
    ASSERT_EQ(STATUS_TIMEOUT, bme280_init(&dev, &bus, BME280_I2C_ADDR_PRIMARY, &k_cfg));
}

static void test_init_times_out_if_nvm_copy_never_finishes(void)
{
    mock_i2c_t m;
    mock_i2c_init(&m, BME280_I2C_ADDR_PRIMARY);
    load_device(&m, BME280_CHIP_ID, &k_calib);
    m.regs[BME280_REG_STATUS] = BME280_STATUS_IM_UPDATE; /* stuck */
    const i2c_bus_t bus = mock_i2c_bus(&m);

    bme280_t dev;
    ASSERT_EQ(STATUS_TIMEOUT, bme280_init(&dev, &bus, BME280_I2C_ADDR_PRIMARY, &k_cfg));
}

static void test_forced_measurement_and_read(void)
{
    mock_i2c_t m;
    mock_i2c_init(&m, BME280_I2C_ADDR_PRIMARY);
    load_device(&m, BME280_CHIP_ID, &k_calib);
    const i2c_bus_t bus = mock_i2c_bus(&m);
    bme280_t dev;
    ASSERT_EQ(STATUS_OK, bme280_init(&dev, &bus, BME280_I2C_ADDR_PRIMARY, &k_cfg));

    ASSERT_EQ(STATUS_OK, bme280_start_forced(&dev));
    ASSERT_EQ(0x55, mock_i2c_last_write(&m, BME280_REG_CTRL_MEAS)); /* mode = forced */

    bool busy = false;
    m.regs[BME280_REG_STATUS] = BME280_STATUS_MEASURING;
    ASSERT_EQ(STATUS_OK, bme280_is_measuring(&dev, &busy));
    ASSERT_TRUE(busy);
    m.regs[BME280_REG_STATUS] = 0;
    ASSERT_EQ(STATUS_OK, bme280_is_measuring(&dev, &busy));
    ASSERT_FALSE(busy);

    load_raw(&m, DS_ADC_P, DS_ADC_T, 30000);
    bme280_sample_t s;
    ASSERT_EQ(STATUS_OK, bme280_read(&dev, &s));
    ASSERT_EQ(2508, s.temperature_centi_c);
    ASSERT_EQ(100653, s.pressure_pa);

    int32_t t_fine;
    (void)bme280_compensate_temperature(&k_calib, DS_ADC_T, &t_fine);
    ASSERT_NEAR(ref_humidity(&k_calib, 30000, t_fine), s.humidity_milli_pct / 1000.0, 0.1);
}

static void test_read_before_first_conversion(void)
{
    mock_i2c_t m;
    mock_i2c_init(&m, BME280_I2C_ADDR_PRIMARY);
    load_device(&m, BME280_CHIP_ID, &k_calib);
    const i2c_bus_t bus = mock_i2c_bus(&m);
    bme280_t dev;
    ASSERT_EQ(STATUS_OK, bme280_init(&dev, &bus, BME280_I2C_ADDR_PRIMARY, &k_cfg));

    load_raw(&m, 0x80000, 0x80000, 0x8000); /* reset values: "skipped" */
    bme280_sample_t s;
    ASSERT_EQ(STATUS_NO_DATA, bme280_read(&dev, &s));
}

void run_bme280_tests(void)
{
    test_suite("bme280");
    RUN_TEST(test_parse_calibration_round_trip);
    RUN_TEST(test_parse_negative_12bit_humidity_terms);
    RUN_TEST(test_temperature_datasheet_example);
    RUN_TEST(test_pressure_datasheet_example);
    RUN_TEST(test_pressure_matches_float_reference);
    RUN_TEST(test_humidity_matches_float_reference);
    RUN_TEST(test_humidity_is_clamped);
    RUN_TEST(test_measure_time);
    RUN_TEST(test_init_configures_bme280);
    RUN_TEST(test_init_detects_bmp280);
    RUN_TEST(test_init_errors);
    RUN_TEST(test_init_times_out_if_nvm_copy_never_finishes);
    RUN_TEST(test_forced_measurement_and_read);
    RUN_TEST(test_read_before_first_conversion);
}
