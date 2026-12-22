#include "i2c.h"

#include <stdbool.h>
#include "board.h"
#include "cortex_m.h"
#include "gpio.h"
#include "stm32f401.h"
#include "systick.h"

#define I2C_TIMEOUT_MS  10u
#define I2C_ERROR_FLAGS (I2C_SR1_BERR | I2C_SR1_ARLO)

static uint32_t s_pclk1_hz;
static uint32_t s_bus_hz;
static uint32_t s_errors;
static uint32_t s_recoveries;

/* ~5-10 us at 84 MHz; used only for bit-banged bus recovery. */
static void bitbang_delay(void)
{
    for (volatile uint32_t i = 0u; i < 100u; i++) {
    }
}

/*
 * If the MCU resets in the middle of a read, the slave may still be driving
 * SDA low, waiting for clocks. Clock SCL manually (up to 9 pulses) until the
 * slave releases SDA, then issue a STOP condition.
 */
static void bus_recover(void)
{
    const gpio_config_t od_out = { GPIO_MODE_OUTPUT, GPIO_OTYPE_OPEN_DRAIN, GPIO_SPEED_LOW, GPIO_PULL_UP, 0u };

    gpio_set(BOARD_I2C_SCL);
    gpio_set(BOARD_I2C_SDA);
    gpio_configure(BOARD_I2C_SCL, &od_out);
    gpio_configure(BOARD_I2C_SDA, &od_out);
    bitbang_delay();

    for (unsigned i = 0u; (i < 9u) && !gpio_read(BOARD_I2C_SDA); i++) {
        gpio_clear(BOARD_I2C_SCL);
        bitbang_delay();
        gpio_set(BOARD_I2C_SCL);
        bitbang_delay();
    }

    /* STOP: SDA rises while SCL is high. */
    gpio_clear(BOARD_I2C_SCL);
    bitbang_delay();
    gpio_clear(BOARD_I2C_SDA);
    bitbang_delay();
    gpio_set(BOARD_I2C_SCL);
    bitbang_delay();
    gpio_set(BOARD_I2C_SDA);
    bitbang_delay();
}

static void pins_to_i2c(void)
{
    const gpio_config_t af_od = { GPIO_MODE_AF, GPIO_OTYPE_OPEN_DRAIN, GPIO_SPEED_HIGH, GPIO_PULL_UP, BOARD_I2C_AF };
    gpio_configure(BOARD_I2C_SCL, &af_od);
    gpio_configure(BOARD_I2C_SDA, &af_od);
}

static void peripheral_setup(void)
{
    RCC->APB1RSTR |= RCC_APB1RSTR_I2C1RST;
    RCC->APB1RSTR &= ~RCC_APB1RSTR_I2C1RST;

    I2C1->CR1 = 0u; /* CCR/TRISE may only be written while PE = 0 */

    const uint32_t freq_mhz = s_pclk1_hz / 1000000UL;
    I2C1->CR2 = freq_mhz & I2C_CR2_FREQ_Msk;

    if (s_bus_hz <= 100000UL) {
        /* Standard mode: Thigh = Tlow = CCR * Tpclk. */
        uint32_t ccr = s_pclk1_hz / (2UL * s_bus_hz);
        if (ccr < 4u) {
            ccr = 4u;
        }
        I2C1->CCR   = ccr;
        I2C1->TRISE = freq_mhz + 1u;                    /* 1000 ns max rise time */
    } else {
        /* Fast mode, DUTY = 0: Tlow = 2 * Thigh. */
        uint32_t ccr = s_pclk1_hz / (3UL * s_bus_hz);
        if (ccr < 1u) {
            ccr = 1u;
        }
        I2C1->CCR   = I2C_CCR_FS | ccr;
        I2C1->TRISE = ((freq_mhz * 300u) / 1000u) + 1u; /* 300 ns max rise time */
    }

    I2C1->CR1 = I2C_CR1_PE;
}

static void full_recovery(void)
{
    s_recoveries++;
    I2C1->CR1 = 0u;
    bus_recover();
    pins_to_i2c();
    peripheral_setup();
}

status_t i2c_init(uint32_t pclk1_hz, uint32_t bus_hz)
{
    if ((pclk1_hz < 2000000UL) || (bus_hz == 0u) || (bus_hz > 400000UL)) {
        return STATUS_INVALID_ARG;
    }
    s_pclk1_hz = pclk1_hz;
    s_bus_hz   = bus_hz;

    gpio_enable_clock(BOARD_I2C_SCL.port);
    gpio_enable_clock(BOARD_I2C_SDA.port);
    bus_recover();
    pins_to_i2c();

    RCC->APB1ENR |= RCC_APB1ENR_I2C1EN;
    (void)RCC->APB1ENR;
    peripheral_setup();
    return STATUS_OK;
}

/* ---- Low-level steps ------------------------------------------------------ */
static status_t wait_sr1(uint32_t mask)
{
    const uint32_t start = systick_ms();

    for (;;) {
        const uint32_t sr1 = I2C1->SR1;
        if ((sr1 & mask) != 0u) {
            return STATUS_OK;
        }
        if ((sr1 & I2C_SR1_AF) != 0u) {
            I2C1->SR1 = ~I2C_SR1_AF;  /* rc_w0: write 0 to clear */
            return STATUS_NACK;
        }
        if ((sr1 & I2C_ERROR_FLAGS) != 0u) {
            I2C1->SR1 = ~I2C_ERROR_FLAGS;
            return STATUS_ERROR;
        }
        if ((systick_ms() - start) > I2C_TIMEOUT_MS) {
            return STATUS_TIMEOUT;
        }
    }
}

static status_t wait_bus_idle(void)
{
    const uint32_t start = systick_ms();

    while ((I2C1->SR2 & I2C_SR2_BUSY) != 0u) {
        if ((systick_ms() - start) > I2C_TIMEOUT_MS) {
            full_recovery();
            return ((I2C1->SR2 & I2C_SR2_BUSY) != 0u) ? STATUS_BUSY : STATUS_OK;
        }
    }
    return STATUS_OK;
}

static void clear_addr_flag(void)
{
    /* ADDR is cleared by reading SR1 followed by SR2. */
    (void)I2C1->SR1;
    (void)I2C1->SR2;
}

static status_t start_and_address(uint8_t addr7, bool read)
{
    I2C1->CR1 |= I2C_CR1_START;
    status_t st = wait_sr1(I2C_SR1_SB);
    if (st != STATUS_OK) {
        return st;
    }
    I2C1->DR = (uint32_t)((addr7 << 1) | (read ? 1u : 0u));
    return wait_sr1(I2C_SR1_ADDR); /* ADDR left set: caller clears it */
}

static status_t fail(status_t st)
{
    I2C1->CR1 &= ~(I2C_CR1_POS | I2C_CR1_ACK);
    I2C1->CR1 |= I2C_CR1_STOP;
    if (st != STATUS_NACK) {
        s_errors++;
        full_recovery(); /* timeouts / bus errors: reset peripheral and bus */
    }
    return st;
}

/* Address + register byte, write direction. Leaves the bus claimed. */
static status_t send_register(uint8_t addr7, uint8_t reg)
{
    status_t st = start_and_address(addr7, false);
    if (st != STATUS_OK) {
        return st;
    }
    clear_addr_flag();
    st = wait_sr1(I2C_SR1_TXE);
    if (st == STATUS_OK) {
        I2C1->DR = reg;
    }
    return st;
}

/* ---- Public API ------------------------------------------------------------ */
status_t i2c_write_reg(uint8_t addr7, uint8_t reg, const uint8_t *data, size_t len)
{
    if ((data == NULL) && (len > 0u)) {
        return STATUS_INVALID_ARG;
    }
    status_t st = wait_bus_idle();
    if (st != STATUS_OK) {
        return st;
    }

    st = send_register(addr7, reg);
    for (size_t i = 0u; (st == STATUS_OK) && (i < len); i++) {
        st = wait_sr1(I2C_SR1_TXE);
        if (st == STATUS_OK) {
            I2C1->DR = data[i];
        }
    }
    if (st == STATUS_OK) {
        st = wait_sr1(I2C_SR1_BTF); /* last byte fully shifted out */
    }
    if (st != STATUS_OK) {
        return fail(st);
    }
    I2C1->CR1 |= I2C_CR1_STOP;
    return STATUS_OK;
}

status_t i2c_read_regs(uint8_t addr7, uint8_t reg, uint8_t *data, size_t len)
{
    if ((data == NULL) || (len == 0u)) {
        return STATUS_INVALID_ARG;
    }
    status_t st = wait_bus_idle();
    if (st != STATUS_OK) {
        return st;
    }

    st = send_register(addr7, reg);
    if (st == STATUS_OK) {
        st = wait_sr1(I2C_SR1_BTF);
    }
    if (st == STATUS_OK) {
        I2C1->CR1 |= I2C_CR1_ACK;
        st = start_and_address(addr7, true); /* repeated START */
    }
    if (st != STATUS_OK) {
        return fail(st);
    }

    /* RM0368 section 18.3.3, "Master receiver" closing sequences. */
    if (len == 1u) {
        I2C1->CR1 &= ~I2C_CR1_ACK;
        const uint32_t primask = critical_enter(); /* ADDR clear -> STOP must not be delayed */
        clear_addr_flag();
        I2C1->CR1 |= I2C_CR1_STOP;
        critical_exit(primask);
        st = wait_sr1(I2C_SR1_RXNE);
        if (st == STATUS_OK) {
            data[0] = (uint8_t)I2C1->DR;
        }
    } else if (len == 2u) {
        I2C1->CR1 |= I2C_CR1_POS;
        I2C1->CR1 &= ~I2C_CR1_ACK;
        clear_addr_flag();
        st = wait_sr1(I2C_SR1_BTF); /* byte 1 in DR, byte 2 in shift register */
        if (st == STATUS_OK) {
            const uint32_t primask = critical_enter();
            I2C1->CR1 |= I2C_CR1_STOP;
            data[0] = (uint8_t)I2C1->DR;
            critical_exit(primask);
            data[1] = (uint8_t)I2C1->DR;
        }
        I2C1->CR1 &= ~I2C_CR1_POS;
    } else {
        clear_addr_flag();
        size_t i = 0u;
        while ((st == STATUS_OK) && ((len - i) > 3u)) {
            st = wait_sr1(I2C_SR1_RXNE);
            if (st == STATUS_OK) {
                data[i++] = (uint8_t)I2C1->DR;
            }
        }
        /* Three bytes left: N-2 in DR, N-1 in the shift register. */
        if (st == STATUS_OK) {
            st = wait_sr1(I2C_SR1_BTF);
        }
        if (st == STATUS_OK) {
            I2C1->CR1 &= ~I2C_CR1_ACK;          /* NACK the final byte */
            data[i++] = (uint8_t)I2C1->DR;      /* N-2 */
            st = wait_sr1(I2C_SR1_BTF);
        }
        if (st == STATUS_OK) {
            const uint32_t primask = critical_enter();
            I2C1->CR1 |= I2C_CR1_STOP;
            data[i++] = (uint8_t)I2C1->DR;      /* N-1 */
            critical_exit(primask);
            st = wait_sr1(I2C_SR1_RXNE);
        }
        if (st == STATUS_OK) {
            data[i] = (uint8_t)I2C1->DR;        /* N */
        }
    }

    if (st != STATUS_OK) {
        return fail(st);
    }
    return STATUS_OK;
}

status_t i2c_probe(uint8_t addr7)
{
    status_t st = wait_bus_idle();
    if (st != STATUS_OK) {
        return st;
    }
    st = start_and_address(addr7, false);
    if (st != STATUS_OK) {
        return fail(st);
    }
    clear_addr_flag();
    I2C1->CR1 |= I2C_CR1_STOP;
    return STATUS_OK;
}

uint32_t i2c_error_count(void)    { return s_errors; }
uint32_t i2c_recovery_count(void) { return s_recoveries; }

/* ---- i2c_bus_t adapter ------------------------------------------------------ */
static status_t bus_write(void *ctx, uint8_t addr7, uint8_t reg, const uint8_t *data, size_t len)
{
    (void)ctx;
    return i2c_write_reg(addr7, reg, data, len);
}

static status_t bus_read(void *ctx, uint8_t addr7, uint8_t reg, uint8_t *data, size_t len)
{
    (void)ctx;
    return i2c_read_regs(addr7, reg, data, len);
}

static void bus_delay(void *ctx, uint32_t ms)
{
    (void)ctx;
    systick_delay_ms(ms);
}

static const i2c_bus_t s_bus = {
    .write    = bus_write,
    .read     = bus_read,
    .delay_ms = bus_delay,
    .ctx      = NULL,
};

const i2c_bus_t *i2c_bus(void)
{
    return &s_bus;
}
