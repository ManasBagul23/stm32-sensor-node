#include "uart.h"

#include "board.h"
#include "cortex_m.h"
#include "gpio.h"
#include "ring_buffer.h"
#include "stm32f401.h"

#define UART_TX_BUF_SIZE   1024u   /* power of two */
#define UART_RX_BUF_SIZE   128u    /* power of two */
#define UART_IRQ_PRIORITY  6u
#define UART_FLUSH_LOOPS   2000000UL

static uint8_t s_tx_storage[UART_TX_BUF_SIZE];
static uint8_t s_rx_storage[UART_RX_BUF_SIZE];
static ring_buffer_t s_tx;
static ring_buffer_t s_rx;

static volatile uint32_t s_rx_dropped;
static volatile uint32_t s_rx_overruns;
static volatile uint32_t s_rx_errors;

void uart_init(uint32_t pclk_hz, uint32_t baud)
{
    (void)rb_init(&s_tx, s_tx_storage, sizeof(s_tx_storage));
    (void)rb_init(&s_rx, s_rx_storage, sizeof(s_rx_storage));

    gpio_enable_clock(BOARD_UART_TX.port);
    gpio_enable_clock(BOARD_UART_RX.port);
    const gpio_config_t tx = { GPIO_MODE_AF, GPIO_OTYPE_PUSH_PULL, GPIO_SPEED_HIGH, GPIO_PULL_NONE, BOARD_UART_AF };
    const gpio_config_t rx = { GPIO_MODE_AF, GPIO_OTYPE_PUSH_PULL, GPIO_SPEED_HIGH, GPIO_PULL_UP, BOARD_UART_AF };
    gpio_configure(BOARD_UART_TX, &tx);
    gpio_configure(BOARD_UART_RX, &rx);

    RCC->APB1ENR |= RCC_APB1ENR_USART2EN;
    (void)RCC->APB1ENR;

    USART2->CR1 = 0u;
    /* 16x oversampling: BRR = pclk / baud, rounded to nearest
     * (42 MHz / 115200 = 364.58 -> 365, i.e. 0.11 % error). */
    USART2->BRR = (pclk_hz + (baud / 2u)) / baud;
    USART2->CR1 = USART_CR1_UE | USART_CR1_TE | USART_CR1_RE | USART_CR1_RXNEIE;

    nvic_set_priority(USART2_IRQn, UART_IRQ_PRIORITY);
    nvic_enable_irq(USART2_IRQn);
}

static void tx_kick(void)
{
    /* CR1 is also modified by the ISR, so the read-modify-write is guarded. */
    const uint32_t primask = critical_enter();
    USART2->CR1 |= USART_CR1_TXEIE;
    critical_exit(primask);
}

void uart_write(const void *data, size_t len)
{
    const uint8_t *p = (const uint8_t *)data;

    for (size_t i = 0u; i < len; i++) {
        while (!rb_push(&s_tx, p[i])) {
            tx_kick(); /* queue full: make sure it is draining, then wait */
        }
    }
    tx_kick();
}

bool uart_read_byte(uint8_t *byte)
{
    return rb_pop(&s_rx, byte);
}

void uart_flush(void)
{
    for (uint32_t i = 0u; i < UART_FLUSH_LOOPS; i++) {
        if (rb_is_empty(&s_tx) && ((USART2->SR & USART_SR_TC) != 0u)) {
            return;
        }
    }
}

uint32_t uart_rx_dropped(void)  { return s_rx_dropped; }
uint32_t uart_rx_overruns(void) { return s_rx_overruns; }
uint32_t uart_rx_errors(void)   { return s_rx_errors; }

void USART2_IRQHandler(void)
{
    const uint32_t sr = USART2->SR;

    if ((sr & (USART_SR_RXNE | USART_SR_ORE | USART_SR_FE | USART_SR_NF)) != 0u) {
        /* Reading DR after SR clears RXNE and the error flags. */
        const uint8_t byte = (uint8_t)USART2->DR;

        if ((sr & USART_SR_ORE) != 0u) {
            s_rx_overruns++;
        }
        if ((sr & (USART_SR_FE | USART_SR_NF)) != 0u) {
            s_rx_errors++;
        } else if ((sr & USART_SR_RXNE) != 0u) {
            if (!rb_push(&s_rx, byte)) {
                s_rx_dropped++;
            }
        }
    }

    if (((USART2->CR1 & USART_CR1_TXEIE) != 0u) && ((sr & USART_SR_TXE) != 0u)) {
        uint8_t byte;
        if (rb_pop(&s_tx, &byte)) {
            USART2->DR = byte;
        } else {
            USART2->CR1 &= ~USART_CR1_TXEIE; /* queue empty: stop TX interrupts */
        }
    }
}
