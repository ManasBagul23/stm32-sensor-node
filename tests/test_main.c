#include "test.h"

int g_test_failed;
static int s_run;
static int s_failed;

void test_suite(const char *name)
{
    printf("\n[%s]\n", name);
}

void test_run(const char *name, void (*fn)(void))
{
    g_test_failed = 0;
    fn();
    s_run++;
    if (g_test_failed) {
        s_failed++;
        printf("  FAIL  %s\n", name);
    } else {
        printf("  ok    %s\n", name);
    }
}

int main(void)
{
    run_ring_buffer_tests();
    run_crc16_tests();
    run_scheduler_tests();
    run_debounce_tests();
    run_cli_tests();
    run_fixed_fmt_tests();
    run_telemetry_tests();
    run_bme280_tests();

    printf("\n%d tests, %d failed\n", s_run, s_failed);
    return (s_failed == 0) ? 0 : 1;
}
