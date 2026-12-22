#include "crc16.h"
#include "test.h"

static void test_standard_check_value(void)
{
    /* Catalogue check value for CRC-16/CCITT-FALSE. */
    ASSERT_EQ(0x29B1, crc16_ccitt("123456789", 9));
}

static void test_empty_input_returns_init(void)
{
    ASSERT_EQ(0xFFFF, crc16_ccitt("", 0));
}

static void test_incremental_equals_one_shot(void)
{
    const char *msg = "123456789";
    uint16_t crc = CRC16_CCITT_INIT;
    crc = crc16_ccitt_update(crc, msg, 4);
    crc = crc16_ccitt_update(crc, msg + 4, 5);
    ASSERT_EQ(crc16_ccitt(msg, 9), crc);
}

static void test_detects_single_bit_flip(void)
{
    char a[] = "TLM,1,2,3,4,5";
    const uint16_t good = crc16_ccitt(a, sizeof(a) - 1);
    a[5] ^= 0x01;
    ASSERT_TRUE(crc16_ccitt(a, sizeof(a) - 1) != good);
}

void run_crc16_tests(void)
{
    test_suite("crc16");
    RUN_TEST(test_standard_check_value);
    RUN_TEST(test_empty_input_returns_init);
    RUN_TEST(test_incremental_equals_one_shot);
    RUN_TEST(test_detects_single_bit_flip);
}
