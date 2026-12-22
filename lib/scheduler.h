/*
 * scheduler.h - Cooperative, time-triggered task scheduler.
 *
 * Each task runs to completion at a fixed period. Timing uses a free-running
 * 32-bit millisecond counter and wrap-safe comparisons, so it keeps working
 * when the counter rolls over after ~49.7 days.
 *
 * If a task falls a full period or more behind (e.g. something blocked the
 * loop), the missed runs are skipped rather than executed back-to-back, and
 * the event is counted as an overrun.
 */
#ifndef SCHEDULER_H
#define SCHEDULER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef void (*task_fn_t)(void *arg);

typedef struct {
    /* configuration */
    const char *name;
    task_fn_t   fn;
    void       *arg;
    uint32_t    period_ms;
    bool        enabled;

    /* bookkeeping, maintained by the scheduler */
    uint32_t    next_run_ms;
    uint32_t    run_count;
    uint32_t    max_lateness_ms;
    uint32_t    overruns;
} task_t;

typedef struct {
    task_t *tasks;
    size_t  count;
} scheduler_t;

/* True once `now` has reached or passed `deadline`, across 32-bit wrap. */
static inline bool time_reached(uint32_t now, uint32_t deadline)
{
    return (uint32_t)(now - deadline) < 0x80000000UL;
}

/* Every enabled task becomes due immediately. */
void scheduler_init(scheduler_t *sched, task_t *tasks, size_t count, uint32_t now_ms);

/* Runs every task that is due, in table order. Returns how many ran. */
size_t scheduler_run(scheduler_t *sched, uint32_t now_ms);

/* Change a task's period; it next runs one new period from now. */
void scheduler_set_period(task_t *task, uint32_t period_ms, uint32_t now_ms);

void scheduler_set_enabled(task_t *task, bool enabled, uint32_t now_ms);

#endif /* SCHEDULER_H */
