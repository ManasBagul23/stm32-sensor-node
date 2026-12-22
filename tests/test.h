/*
 * test.h - Minimal unit-test framework (no dependencies).
 *
 * A failed assertion reports file:line and returns from the test function.
 */
#ifndef TEST_H
#define TEST_H

#include <math.h>
#include <stdio.h>
#include <string.h>

extern int g_test_failed;

void test_suite(const char *name);
void test_run(const char *name, void (*fn)(void));

#define RUN_TEST(fn) test_run(#fn, fn)

#define TEST_FAIL_(...)                                    \
    do {                                                   \
        printf("    %s:%d: ", __FILE__, __LINE__);         \
        printf(__VA_ARGS__);                               \
        printf("\n");                                      \
        g_test_failed = 1;                                 \
    } while (0)

#define ASSERT_TRUE(cond)                                  \
    do {                                                   \
        if (!(cond)) {                                     \
            TEST_FAIL_("expected true: %s", #cond);        \
            return;                                        \
        }                                                  \
    } while (0)

#define ASSERT_FALSE(cond) ASSERT_TRUE(!(cond))

#define ASSERT_EQ(expected, actual)                                            \
    do {                                                                       \
        const long long e_ = (long long)(expected);                            \
        const long long a_ = (long long)(actual);                              \
        if (e_ != a_) {                                                        \
            TEST_FAIL_("%s == %s: expected %lld, got %lld",                    \
                       #expected, #actual, e_, a_);                            \
            return;                                                            \
        }                                                                      \
    } while (0)

#define ASSERT_NEAR(expected, actual, tolerance)                               \
    do {                                                                       \
        const double e_ = (double)(expected);                                  \
        const double a_ = (double)(actual);                                    \
        if (fabs(e_ - a_) > (tolerance)) {                                     \
            TEST_FAIL_("%s ~= %s: expected %.6f, got %.6f (tolerance %g)",     \
                       #expected, #actual, e_, a_, (double)(tolerance));       \
            return;                                                            \
        }                                                                      \
    } while (0)

#define ASSERT_STR_EQ(expected, actual)                                        \
    do {                                                                       \
        const char *e_ = (expected);                                           \
        const char *a_ = (actual);                                             \
        if (strcmp(e_, a_) != 0) {                                             \
            TEST_FAIL_("expected \"%s\", got \"%s\"", e_, a_);                 \
            return;                                                            \
        }                                                                      \
    } while (0)

#define ASSERT_CONTAINS(haystack, needle)                                      \
    do {                                                                       \
        if (strstr((haystack), (needle)) == NULL) {                            \
            TEST_FAIL_("\"%s\" not found in \"%s\"", (needle), (haystack));    \
            return;                                                            \
        }                                                                      \
    } while (0)

/* Test suites */
void run_ring_buffer_tests(void);
void run_crc16_tests(void);
void run_scheduler_tests(void);
void run_debounce_tests(void);
void run_cli_tests(void);
void run_fixed_fmt_tests(void);
void run_telemetry_tests(void);
void run_bme280_tests(void);

#endif /* TEST_H */
