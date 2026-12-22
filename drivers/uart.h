/*
 * uart.h - Interrupt-driven console UART (USART2).
 *
 * TX and RX each go through a lock-free ring buffer:
 *   - uart_write() queues bytes and returns; the TXE interrupt drains the
 *     queue in the background, so the main loop never waits on the line;
 *   - the RXNE interrupt queues received bytes for uart_read_byte().
 */
#ifndef UART_H
#define UART_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

void uart_init(uint32_t pclk_hz, uint32_t baud);

/* Queues `len` bytes. Blocks only while the TX queue is full.
 * Must not be called from an interrupt handler. */
void uart_write(const void *data, size_t len);

bool uart_read_byte(uint8_t *byte);

/* Waits (bounded) until every queued byte has left the shift register. */
void uart_flush(void);

uint32_t uart_rx_dropped(void);   /* bytes lost because the RX queue was full */
uint32_t uart_rx_overruns(void);  /* hardware overrun errors (ORE) */
uint32_t uart_rx_errors(void);    /* framing / noise errors */

#endif /* UART_H */
