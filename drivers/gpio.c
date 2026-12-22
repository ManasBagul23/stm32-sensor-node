#include "gpio.h"

void gpio_enable_clock(const gpio_regs_t *port)
{
    const uint32_t index = (uint32_t)(((uintptr_t)port - GPIOA_BASE) / GPIO_PORT_STRIDE);
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOAEN << index;
    /* Errata 2.1.6: wait for the clock to reach the peripheral (dummy read). */
    (void)RCC->AHB1ENR;
}

/* Not re-entrant (read-modify-write of shared registers): call during init. */
void gpio_configure(gpio_pin_t p, const gpio_config_t *cfg)
{
    gpio_regs_t *port = p.port;
    const uint32_t pin = p.pin;
    const uint32_t shift2 = pin * 2u;

    /* Select the alternate function before the pin switches to AF mode
     * so it never briefly drives the wrong peripheral. */
    if (cfg->mode == GPIO_MODE_AF) {
        const uint32_t idx = pin >> 3;
        const uint32_t shift4 = (pin & 7u) * 4u;
        port->AFR[idx] = (port->AFR[idx] & ~(0xFUL << shift4)) | ((uint32_t)(cfg->af & 0xFu) << shift4);
    }

    port->OSPEEDR = (port->OSPEEDR & ~(3UL << shift2)) | ((uint32_t)cfg->speed << shift2);
    port->OTYPER  = (port->OTYPER & ~(1UL << pin)) | ((uint32_t)cfg->otype << pin);
    port->PUPDR   = (port->PUPDR & ~(3UL << shift2)) | ((uint32_t)cfg->pull << shift2);
    port->MODER   = (port->MODER & ~(3UL << shift2)) | ((uint32_t)cfg->mode << shift2);
}
