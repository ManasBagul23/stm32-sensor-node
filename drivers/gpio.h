/*
 * gpio.h - GPIO driver (STM32F4).
 *
 * Pin writes go through BSRR, which sets or clears a single pin in one
 * store. That makes them atomic with respect to interrupts touching other
 * pins of the same port, unlike a read-modify-write of ODR.
 */
#ifndef GPIO_H
#define GPIO_H

#include <stdbool.h>
#include <stdint.h>
#include "stm32f401.h"

typedef struct {
    gpio_regs_t *port;
    uint8_t      pin;  /* 0..15 */
} gpio_pin_t;

typedef enum {
    GPIO_MODE_INPUT  = 0,
    GPIO_MODE_OUTPUT = 1,
    GPIO_MODE_AF     = 2,
    GPIO_MODE_ANALOG = 3,
} gpio_mode_t;

typedef enum { GPIO_OTYPE_PUSH_PULL = 0, GPIO_OTYPE_OPEN_DRAIN = 1 } gpio_otype_t;
typedef enum { GPIO_SPEED_LOW = 0, GPIO_SPEED_MEDIUM, GPIO_SPEED_FAST, GPIO_SPEED_HIGH } gpio_speed_t;
typedef enum { GPIO_PULL_NONE = 0, GPIO_PULL_UP = 1, GPIO_PULL_DOWN = 2 } gpio_pull_t;

typedef struct {
    gpio_mode_t  mode;
    gpio_otype_t otype;
    gpio_speed_t speed;
    gpio_pull_t  pull;
    uint8_t      af;  /* alternate function 0..15, used when mode == AF */
} gpio_config_t;

void gpio_enable_clock(const gpio_regs_t *port);
void gpio_configure(gpio_pin_t pin, const gpio_config_t *cfg);

static inline void gpio_set(gpio_pin_t p)   { p.port->BSRR = 1UL << p.pin; }
static inline void gpio_clear(gpio_pin_t p) { p.port->BSRR = 1UL << (p.pin + 16u); }

static inline void gpio_write(gpio_pin_t p, bool high)
{
    if (high) {
        gpio_set(p);
    } else {
        gpio_clear(p);
    }
}

static inline bool gpio_read(gpio_pin_t p)
{
    return (p.port->IDR & (1UL << p.pin)) != 0u;
}

static inline void gpio_toggle(gpio_pin_t p)
{
    gpio_write(p, (p.port->ODR & (1UL << p.pin)) == 0u);
}

#endif /* GPIO_H */
