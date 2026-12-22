#include "scheduler.h"

void scheduler_init(scheduler_t *sched, task_t *tasks, size_t count, uint32_t now_ms)
{
    sched->tasks = tasks;
    sched->count = count;

    for (size_t i = 0u; i < count; i++) {
        tasks[i].next_run_ms     = now_ms;
        tasks[i].run_count       = 0u;
        tasks[i].max_lateness_ms = 0u;
        tasks[i].overruns        = 0u;
    }
}

size_t scheduler_run(scheduler_t *sched, uint32_t now_ms)
{
    size_t ran = 0u;

    for (size_t i = 0u; i < sched->count; i++) {
        task_t *t = &sched->tasks[i];

        if (!t->enabled || (t->fn == NULL) || (t->period_ms == 0u)) {
            continue;
        }
        if (!time_reached(now_ms, t->next_run_ms)) {
            continue;
        }

        const uint32_t lateness = now_ms - t->next_run_ms;
        if (lateness > t->max_lateness_ms) {
            t->max_lateness_ms = lateness;
        }

        /* Advance by exactly one period to keep a drift-free cadence... */
        t->next_run_ms += t->period_ms;
        /* ...unless we are a whole period behind: then resynchronise. */
        if (time_reached(now_ms, t->next_run_ms)) {
            t->overruns++;
            t->next_run_ms = now_ms + t->period_ms;
        }

        t->fn(t->arg);
        t->run_count++;
        ran++;
    }
    return ran;
}

void scheduler_set_period(task_t *task, uint32_t period_ms, uint32_t now_ms)
{
    task->period_ms   = period_ms;
    task->next_run_ms = now_ms + period_ms;
}

void scheduler_set_enabled(task_t *task, bool enabled, uint32_t now_ms)
{
    if (enabled && !task->enabled) {
        task->next_run_ms = now_ms;
    }
    task->enabled = enabled;
}
