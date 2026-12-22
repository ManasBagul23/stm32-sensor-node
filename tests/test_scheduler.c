#include <stdint.h>
#include "scheduler.h"
#include "test.h"

static int s_calls[3];

static void count_call(void *arg)
{
    s_calls[*(int *)arg]++;
}

static int k_ids[3] = { 0, 1, 2 };

static void reset_calls(void)
{
    s_calls[0] = s_calls[1] = s_calls[2] = 0;
}

static void test_time_reached_handles_wrap(void)
{
    ASSERT_TRUE(time_reached(100, 100));
    ASSERT_TRUE(time_reached(101, 100));
    ASSERT_FALSE(time_reached(99, 100));
    ASSERT_TRUE(time_reached(5, 0xFFFFFFF0u));   /* deadline before wrap */
    ASSERT_FALSE(time_reached(0xFFFFFFF0u, 5));  /* deadline after wrap */
}

static void test_runs_at_period(void)
{
    reset_calls();
    task_t tasks[] = {
        { "a", count_call, &k_ids[0], 10, true, 0, 0, 0, 0 },
        { "b", count_call, &k_ids[1], 25, true, 0, 0, 0, 0 },
    };
    scheduler_t s;
    scheduler_init(&s, tasks, 2, 0);

    for (uint32_t now = 0; now < 100; now++) {
        scheduler_run(&s, now);
    }
    ASSERT_EQ(10, s_calls[0]); /* 0,10,...,90 */
    ASSERT_EQ(4, s_calls[1]);  /* 0,25,50,75 */
    ASSERT_EQ(0, tasks[0].overruns);
    ASSERT_EQ(0, tasks[0].max_lateness_ms);
}

static void test_disabled_task_does_not_run(void)
{
    reset_calls();
    task_t tasks[] = { { "a", count_call, &k_ids[0], 10, false, 0, 0, 0, 0 } };
    scheduler_t s;
    scheduler_init(&s, tasks, 1, 0);
    for (uint32_t now = 0; now < 50; now++) {
        scheduler_run(&s, now);
    }
    ASSERT_EQ(0, s_calls[0]);

    scheduler_set_enabled(&tasks[0], true, 50);
    scheduler_run(&s, 50);
    ASSERT_EQ(1, s_calls[0]);
}

static void test_counter_wraparound(void)
{
    reset_calls();
    task_t tasks[] = { { "a", count_call, &k_ids[0], 10, true, 0, 0, 0, 0 } };
    scheduler_t s;
    const uint32_t start = 0xFFFFFFF0u;
    scheduler_init(&s, tasks, 1, start);

    uint32_t now = start;
    for (int i = 0; i < 40; i++, now++) { /* crosses 0xFFFFFFFF -> 0 */
        scheduler_run(&s, now);
    }
    ASSERT_EQ(4, s_calls[0]); /* at start + 0, 10, 20, 30 */
    ASSERT_EQ(0, tasks[0].overruns);
}

static void test_late_task_counts_overrun_and_resyncs(void)
{
    reset_calls();
    task_t tasks[] = { { "a", count_call, &k_ids[0], 10, true, 0, 0, 0, 0 } };
    scheduler_t s;
    scheduler_init(&s, tasks, 1, 0);

    scheduler_run(&s, 0);
    scheduler_run(&s, 35);  /* due at 10, we are 25 ms late */
    ASSERT_EQ(2, s_calls[0]);
    ASSERT_EQ(1, tasks[0].overruns);
    ASSERT_EQ(25, tasks[0].max_lateness_ms);
    ASSERT_EQ(45, tasks[0].next_run_ms); /* no burst of catch-up runs */

    scheduler_run(&s, 44);
    ASSERT_EQ(2, s_calls[0]);
    scheduler_run(&s, 45);
    ASSERT_EQ(3, s_calls[0]);
}

static void test_small_lateness_keeps_cadence(void)
{
    reset_calls();
    task_t tasks[] = { { "a", count_call, &k_ids[0], 10, true, 0, 0, 0, 0 } };
    scheduler_t s;
    scheduler_init(&s, tasks, 1, 0);

    scheduler_run(&s, 0);
    scheduler_run(&s, 13);  /* 3 ms late */
    ASSERT_EQ(20, tasks[0].next_run_ms); /* still on the 10 ms grid: no drift */
    ASSERT_EQ(0, tasks[0].overruns);
}

void run_scheduler_tests(void)
{
    test_suite("scheduler");
    RUN_TEST(test_time_reached_handles_wrap);
    RUN_TEST(test_runs_at_period);
    RUN_TEST(test_disabled_task_does_not_run);
    RUN_TEST(test_counter_wraparound);
    RUN_TEST(test_late_task_counts_overrun_and_resyncs);
    RUN_TEST(test_small_lateness_keeps_cadence);
}
