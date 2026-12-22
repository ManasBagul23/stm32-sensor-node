#include <stdint.h>
#include "fixed_fmt.h"
#include "test.h"

static const char *fmt(int32_t value, unsigned decimals)
{
    static char buf[32];
    (void)fmt_fixed(buf, sizeof(buf), value, decimals);
    return buf;
}

static void test_positive_values(void)
{
    ASSERT_STR_EQ("25.08", fmt(2508, 2));
    ASSERT_STR_EQ("1006.53", fmt(100653, 2));
    ASSERT_STR_EQ("45.123", fmt(45123, 3));
    ASSERT_STR_EQ("0.00", fmt(0, 2));
    ASSERT_STR_EQ("7", fmt(7, 0));
}

static void test_negative_values_between_zero_and_minus_one(void)
{
    /* The classic bug: value/100 == 0 loses the sign, value%100 is negative. */
    ASSERT_STR_EQ("-0.05", fmt(-5, 2));
    ASSERT_STR_EQ("-0.50", fmt(-50, 2));
    ASSERT_STR_EQ("-25.08", fmt(-2508, 2));
}

static void test_extremes(void)
{
    ASSERT_STR_EQ("-2147483648", fmt(INT32_MIN, 0));
    ASSERT_STR_EQ("-2.147483648", fmt(INT32_MIN, 9));
    ASSERT_STR_EQ("2147483.647", fmt(INT32_MAX, 3));
    ASSERT_STR_EQ("0.000000001", fmt(1, 12)); /* decimals capped at 9 */
}

static void test_truncation_reports_full_length(void)
{
    char small[4];
    ASSERT_EQ(5, fmt_fixed(small, sizeof(small), 2508, 2));
    ASSERT_STR_EQ("25.", small);
}

void run_fixed_fmt_tests(void)
{
    test_suite("fixed_fmt");
    RUN_TEST(test_positive_values);
    RUN_TEST(test_negative_values_between_zero_and_minus_one);
    RUN_TEST(test_extremes);
    RUN_TEST(test_truncation_reports_full_length);
}
