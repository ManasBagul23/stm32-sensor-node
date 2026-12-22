/*
 * ring_buffer.h - Lock-free single-producer / single-consumer byte FIFO.
 *
 * Designed for ISR <-> main-loop data exchange without disabling
 * interrupts:
 *   - only the producer writes `head`, only the consumer writes `tail`;
 *   - indices run freely and wrap at 2^32, so `head - tail` is always the
 *     fill level and all `size` slots are usable (no "one empty slot" rule);
 *   - the size must be a power of two so wrapping is a cheap mask.
 */
#ifndef RING_BUFFER_H
#define RING_BUFFER_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint8_t          *data;
    uint32_t          mask;  /* size - 1 */
    volatile uint32_t head;  /* next write position, producer only */
    volatile uint32_t tail;  /* next read position, consumer only */
} ring_buffer_t;

/* Returns false if size is not a power of two (>= 2) or a pointer is NULL. */
bool rb_init(ring_buffer_t *rb, uint8_t *storage, uint32_t size);

uint32_t rb_capacity(const ring_buffer_t *rb);
uint32_t rb_count(const ring_buffer_t *rb);
uint32_t rb_free(const ring_buffer_t *rb);
bool     rb_is_empty(const ring_buffer_t *rb);
bool     rb_is_full(const ring_buffer_t *rb);

/* Producer side. */
bool     rb_push(ring_buffer_t *rb, uint8_t byte);
uint32_t rb_write(ring_buffer_t *rb, const uint8_t *src, uint32_t len);

/* Consumer side. */
bool     rb_pop(ring_buffer_t *rb, uint8_t *byte);
uint32_t rb_read(ring_buffer_t *rb, uint8_t *dst, uint32_t len);

#endif /* RING_BUFFER_H */
