#include "ring_buffer.h"

#include <stddef.h>
#include "compiler.h"

bool rb_init(ring_buffer_t *rb, uint8_t *storage, uint32_t size)
{
    if ((rb == NULL) || (storage == NULL) || (size < 2u) || ((size & (size - 1u)) != 0u)) {
        return false;
    }
    rb->data = storage;
    rb->mask = size - 1u;
    rb->head = 0u;
    rb->tail = 0u;
    return true;
}

uint32_t rb_capacity(const ring_buffer_t *rb)
{
    return rb->mask + 1u;
}

/*
 * Safe from either side: the other side's index only moves "towards" us,
 * so the producer can only over-estimate the count and the consumer can
 * only under-estimate it. Neither can corrupt the buffer.
 */
uint32_t rb_count(const ring_buffer_t *rb)
{
    return rb->head - rb->tail;
}

uint32_t rb_free(const ring_buffer_t *rb)
{
    return rb_capacity(rb) - rb_count(rb);
}

bool rb_is_empty(const ring_buffer_t *rb)
{
    return rb->head == rb->tail;
}

bool rb_is_full(const ring_buffer_t *rb)
{
    return rb_count(rb) > rb->mask;
}

bool rb_push(ring_buffer_t *rb, uint8_t byte)
{
    const uint32_t head = rb->head;
    if ((head - rb->tail) > rb->mask) {
        return false; /* full */
    }
    rb->data[head & rb->mask] = byte;
    COMPILER_BARRIER(); /* data must land before the slot is published */
    rb->head = head + 1u;
    return true;
}

bool rb_pop(ring_buffer_t *rb, uint8_t *byte)
{
    const uint32_t tail = rb->tail;
    if (rb->head == tail) {
        return false; /* empty */
    }
    *byte = rb->data[tail & rb->mask];
    COMPILER_BARRIER(); /* read data before handing the slot back */
    rb->tail = tail + 1u;
    return true;
}

uint32_t rb_write(ring_buffer_t *rb, const uint8_t *src, uint32_t len)
{
    uint32_t written = 0u;
    while ((written < len) && rb_push(rb, src[written])) {
        written++;
    }
    return written;
}

uint32_t rb_read(ring_buffer_t *rb, uint8_t *dst, uint32_t len)
{
    uint32_t read = 0u;
    while ((read < len) && rb_pop(rb, &dst[read])) {
        read++;
    }
    return read;
}
