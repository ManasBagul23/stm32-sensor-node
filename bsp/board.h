/*
 * board.h - Pin map for the ST NUCLEO-F401RE.
 *
 *   LD2 (green LED)  PA5          active high
 *   B1  (blue btn)   PC13         active low, external pull-up on board
 *   USART2 TX/RX     PA2 / PA3    AF7, routed to the ST-LINK virtual COM port
 *   I2C1 SCL/SDA     PB8 / PB9    AF4, Arduino header D15 / D14
 *
 * To port to another board (e.g. an STM32F411 "Black Pill"), change this
 * file only.
 */
#ifndef BOARD_H
#define BOARD_H

#include "gpio.h"

#define BOARD_NAME               "NUCLEO-F401RE"

#define BOARD_LED                ((gpio_pin_t){ GPIOA, 5u })
#define BOARD_BUTTON             ((gpio_pin_t){ GPIOC, 13u })
#define BOARD_BUTTON_ACTIVE_LOW  1

#define BOARD_UART_TX            ((gpio_pin_t){ GPIOA, 2u })
#define BOARD_UART_RX            ((gpio_pin_t){ GPIOA, 3u })
#define BOARD_UART_AF            7u
#define BOARD_CONSOLE_BAUD       115200u

#define BOARD_I2C_SCL            ((gpio_pin_t){ GPIOB, 8u })
#define BOARD_I2C_SDA            ((gpio_pin_t){ GPIOB, 9u })
#define BOARD_I2C_AF             4u
#define BOARD_I2C_HZ             100000u

#endif /* BOARD_H */
