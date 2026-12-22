#include <stdint.h>
#include "ring_buffer.h"
#include "test.h"

static void test_init_rejects_bad_sizes(void)
{
    ring_buffer_t rb;
    uint8_t storage[16];

    ASSERT_FALSE(rb_init(&rb, storage, 0));
    ASSERT_FALSE(rb_init(&rb, storage, 1));
    ASSERT_FALSE(rb_init(&rb, storage, 12));
    ASSERT_FALSE(rb_init(&rb, NULL, 16));
    ASSERT_TRUE(rb_init(&rb, storage, 16));
    ASSERT_EQ(16, rb_capacity(&rb));
    ASSERT_TRUE(rb_is_empty(&rb));
}

static void test_fifo_order(void)
{
    ring_buffer_t rb;
    uint8_t storage[8];
    uint8_t b;
    ASSERT_TRUE(rb_init(&rb, storage, sizeof(storage)));

    for (uint8_t i = 0; i < 5; i++) {
        ASSERT_TRUE(rb_push(&rb, (uint8_t)(i + 10)));
    }
    ASSERT_EQ(5, rb_count(&rb));
    for (uint8_t i = 0; i < 5; i++) {
        ASSERT_TRUE(rb_pop(&rb, &b));
        ASSERT_EQ(i + 10, b);
    }
    ASSERT_FALSE(rb_pop(&rb, &b));
}

static void test_all_slots_usable_then_full(void)
{
    ring_buffer_t rb;
    uint8_t storage[4];
    ASSERT_TRUE(rb_init(&rb, storage, sizeof(storage)));

    for (uint8_t i = 0; i < 4; i++) {
        ASSERT_TRUE(rb_push(&rb, i));
    }
    ASSERT_TRUE(rb_is_full(&rb));
    ASSERT_EQ(0, rb_free(&rb));
    ASSERT_FALSE(rb_push(&rb, 99)); /* full: rejected, nothing overwritten */

    uint8_t b;
    ASSERT_TRUE(rb_pop(&rb, &b));
    ASSERT_EQ(0, b);
    ASSERT_TRUE(rb_push(&rb, 4));
}

static void test_index_wraparound_at_uint32_max(void)
{
    ring_buffer_t rb;
    uint8_t storage[8];
    ASSERT_TRUE(rb_init(&rb, storage, sizeof(storage)));

    /* Pretend the buffer has been running for a very long time. */
    rb.head = rb.tail = UINT32_MAX - 2u;

    for (uint8_t i = 0; i < 8; i++) {
        ASSERT_TRUE(rb_push(&rb, i));
    }
    ASSERT_TRUE(rb_is_full(&rb));
    ASSERT_EQ(8, rb_count(&rb));
    ASSERT_TRUE(rb.head < rb.tail); /* head has wrapped past zero */

    uint8_t b;
    for (uint8_t i = 0; i < 8; i++) {
        ASSERT_TRUE(rb_pop(&rb, &b));
        ASSERT_EQ(i, b);
    }
    ASSERT_TRUE(rb_is_empty(&rb));
}

static void test_bulk_write_read_partial(void)
{
    ring_buffer_t rb;
    uint8_t storage[8];
    const uint8_t src[12] = { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12 };
    uint8_t dst[12] = { 0 };
    ASSERT_TRUE(rb_init(&rb, storage, sizeof(storage)));

    ASSERT_EQ(8, rb_write(&rb, src, sizeof(src)));  /* only 8 fit */
    ASSERT_EQ(3, rb_read(&rb, dst, 3));
    ASSERT_EQ(3, rb_write(&rb, &src[8], 3));
    ASSERT_EQ(8, rb_read(&rb, dst, sizeof(dst)));
    ASSERT_EQ(4, dst[0]);
    ASSERT_EQ(8, dst[4]);
    ASSERT_EQ(11, dst[7]);
}

void run_ring_buffer_tests(void)
{
    test_suite("ring_buffer");
    RUN_TEST(test_init_rejects_bad_sizes);
    RUN_TEST(test_fifo_order);
    RUN_TEST(test_all_slots_usable_then_full);
    RUN_TEST(test_index_wraparound_at_uint32_max);
    RUN_TEST(test_bulk_write_read_partial);
}
