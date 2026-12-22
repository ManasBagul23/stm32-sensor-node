/*
 * app.h - Application state shared between the tasks and the CLI.
 *
 * Everything here is touched only from the main loop (tasks and CLI
 * commands run cooperatively), so no locking is needed.
 */
#ifndef APP_H
#define APP_H

#include <stdbool.h>
#include <stdint.h>
#include "bme280.h"
#include "cli.h"
#include "scheduler.h"
#include "system.h"

#define APP_SAMPLE_INTERVAL_DEFAULT_MS  1000u
#define APP_SAMPLE_INTERVAL_MIN_MS      100u
#define APP_SAMPLE_INTERVAL_MAX_MS      60000u
#define APP_WATCHDOG_TIMEOUT_MS         1000u

typedef enum {
    SENSOR_STATE_ABSENT = 0,  /* not found yet: probe periodically (hot-plug) */
    SENSOR_STATE_IDLE,        /* waiting for the next sample time */
    SENSOR_STATE_MEASURING,   /* conversion in progress */
} sensor_state_t;

typedef struct {
    /* sensor */
    bme280_t        sensor;
    sensor_state_t  sensor_state;
    bme280_sample_t last_sample;
    bool            have_sample;
    uint32_t        last_sample_ms;
    uint32_t        sample_seq;
    uint32_t        sample_interval_ms;
    uint32_t        sensor_errors;
    uint32_t        sensor_detections;

    /* output */
    bool            streaming;

    /* boot info */
    reset_cause_t   reset_cause;
} app_state_t;

extern app_state_t g_app;
extern scheduler_t g_sched;
extern cli_t       g_cli;

void app_init(uint32_t now_ms);  /* tasks + scheduler */
void app_cli_init(void);

/* printf to the console (CLI output and log messages share the UART). */
void app_log(const char *fmt, ...) __attribute__((format(printf, 1, 2)));

#endif /* APP_H */
