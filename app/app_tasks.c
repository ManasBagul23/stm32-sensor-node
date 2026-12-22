/*
 * app_tasks.c - The periodic tasks and the scheduler table.
 *
 *   task        period  job
 *   ---------   ------  ------------------------------------------------
 *   console      10 ms  feed received UART bytes into the CLI
 *   button        5 ms  debounce B1; a press toggles telemetry streaming
 *   sensor       10 ms  non-blocking BME280 state machine
 *   heartbeat   100 ms  LED: 1 Hz blink = healthy, 5 Hz = sensor missing
 *   watchdog    250 ms  kick the IWDG only if every other task is running
 */
#include "app.h"

#include "board.h"
#include "debounce.h"
#include "gpio.h"
#include "i2c.h"
#include "systick.h"
#include "telemetry.h"
#include "uart.h"
#include "watchdog.h"

#define SENSOR_RETRY_MS           2000u
#define SENSOR_MAX_CONSEC_ERRORS  3u
#define SENSOR_CONVERSION_SLACK   50u  /* ms beyond the datasheet max */
#define CONSOLE_MAX_BYTES_PER_RUN 64u  /* bounds the task's run time */
#define BUTTON_DEBOUNCE_SAMPLES   4u   /* x 5 ms = 20 ms */

app_state_t g_app;

static const bme280_config_t k_sensor_cfg = {
    /* Bosch "weather monitoring" profile: 1x oversampling, no IIR filter. */
    .osr_t  = BME280_OSR_X1,
    .osr_p  = BME280_OSR_X1,
    .osr_h  = BME280_OSR_X1,
    .filter = BME280_FILTER_OFF,
};

/* ---- console --------------------------------------------------------------- */
static void task_console(void *arg)
{
    (void)arg;
    uint8_t byte;
    for (unsigned n = 0u; (n < CONSOLE_MAX_BYTES_PER_RUN) && uart_read_byte(&byte); n++) {
        cli_input(&g_cli, (char)byte);
    }
}

/* ---- button ---------------------------------------------------------------- */
static debounce_t s_button;

static void task_button(void *arg)
{
    (void)arg;
    const bool level = gpio_read(BOARD_BUTTON);
    const bool pressed = BOARD_BUTTON_ACTIVE_LOW ? !level : level;

    if (debounce_update(&s_button, pressed) == DEBOUNCE_ASSERTED) {
        g_app.streaming = !g_app.streaming;
        app_log("\r\n[button] streaming %s\r\n", g_app.streaming ? "on" : "off");
    }
}

/* ---- sensor ---------------------------------------------------------------- */
static uint32_t s_next_sample_ms;
static uint32_t s_ready_at_ms;
static uint32_t s_conversion_deadline_ms;
static uint32_t s_retry_at_ms;
static uint32_t s_consecutive_errors;

static void sensor_detect(uint32_t now)
{
    static const uint8_t addresses[] = { BME280_I2C_ADDR_PRIMARY, BME280_I2C_ADDR_SECONDARY };

    for (unsigned i = 0u; i < sizeof(addresses); i++) {
        if (bme280_init(&g_app.sensor, i2c_bus(), addresses[i], &k_sensor_cfg) == STATUS_OK) {
            g_app.sensor_detections++;
            g_app.sensor_state = SENSOR_STATE_IDLE;
            s_consecutive_errors = 0u;
            s_next_sample_ms = now;
            app_log("\r\n[sensor] %s found at 0x%02X\r\n",
                    g_app.sensor.has_humidity ? "BME280" : "BMP280", addresses[i]);
            return;
        }
    }
    s_retry_at_ms = now + SENSOR_RETRY_MS;
}

static void sensor_error(uint32_t now, status_t st)
{
    g_app.sensor_errors++;
    s_consecutive_errors++;

    if (s_consecutive_errors >= SENSOR_MAX_CONSEC_ERRORS) {
        app_log("\r\n[sensor] lost (%s), searching...\r\n", status_str(st));
        g_app.sensor_state = SENSOR_STATE_ABSENT;
        s_retry_at_ms = now + SENSOR_RETRY_MS;
    } else {
        g_app.sensor_state = SENSOR_STATE_IDLE; /* try again next interval */
    }
}

static void sensor_publish(const bme280_sample_t *sample, uint32_t now)
{
    g_app.last_sample    = *sample;
    g_app.last_sample_ms = now;
    g_app.have_sample    = true;
    g_app.sample_seq++;
    s_consecutive_errors = 0u;

    if (g_app.streaming) {
        const telemetry_sample_t t = {
            .seq                 = g_app.sample_seq,
            .uptime_ms           = now,
            .temperature_centi_c = sample->temperature_centi_c,
            .pressure_pa         = sample->pressure_pa,
            .humidity_milli_pct  = sample->humidity_milli_pct,
        };
        char line[TELEMETRY_LINE_MAX];
        const int len = telemetry_format(line, sizeof(line), &t);
        if (len > 0) {
            uart_write(line, (size_t)len);
        }
    }
}

/* Never blocks: each call does at most one short I2C transaction. */
static void task_sensor(void *arg)
{
    (void)arg;
    const uint32_t now = systick_ms();
    status_t st;

    switch (g_app.sensor_state) {
    case SENSOR_STATE_ABSENT:
        if (time_reached(now, s_retry_at_ms)) {
            sensor_detect(now);
        }
        break;

    case SENSOR_STATE_IDLE:
        if (!time_reached(now, s_next_sample_ms)) {
            break;
        }
        s_next_sample_ms += g_app.sample_interval_ms;
        if (time_reached(now, s_next_sample_ms)) {
            s_next_sample_ms = now + g_app.sample_interval_ms; /* fell behind: resync */
        }

        st = bme280_start_forced(&g_app.sensor);
        if (st != STATUS_OK) {
            sensor_error(now, st);
            break;
        }
        s_ready_at_ms = now + (bme280_measure_time_us(&g_app.sensor.cfg, g_app.sensor.has_humidity) + 999u) / 1000u;
        s_conversion_deadline_ms = s_ready_at_ms + SENSOR_CONVERSION_SLACK;
        g_app.sensor_state = SENSOR_STATE_MEASURING;
        break;

    case SENSOR_STATE_MEASURING: {
        if (!time_reached(now, s_ready_at_ms)) {
            break;
        }
        bool busy = false;
        st = bme280_is_measuring(&g_app.sensor, &busy);
        if ((st == STATUS_OK) && busy) {
            if (time_reached(now, s_conversion_deadline_ms)) {
                sensor_error(now, STATUS_TIMEOUT);
            }
            break;
        }
        bme280_sample_t sample;
        if (st == STATUS_OK) {
            st = bme280_read(&g_app.sensor, &sample);
        }
        if (st != STATUS_OK) {
            sensor_error(now, st);
            break;
        }
        sensor_publish(&sample, now);
        g_app.sensor_state = SENSOR_STATE_IDLE;
        break;
    }

    default:
        g_app.sensor_state = SENSOR_STATE_ABSENT;
        break;
    }
}

/* ---- heartbeat ------------------------------------------------------------- */
static void task_heartbeat(void *arg)
{
    (void)arg;
    static uint8_t ticks;

    const uint8_t toggle_every = (g_app.sensor_state == SENSOR_STATE_ABSENT) ? 1u : 5u;
    if (++ticks >= toggle_every) {
        ticks = 0u;
        gpio_toggle(BOARD_LED);
    }
}

/* ---- watchdog supervisor ----------------------------------------------------- */
static void task_watchdog(void *arg);

static task_t s_tasks[] = {
    /* name        fn              arg   period  enabled */
    { "console",   task_console,   NULL, 10u,    true, 0u, 0u, 0u, 0u },
    { "button",    task_button,    NULL, 5u,     true, 0u, 0u, 0u, 0u },
    { "sensor",    task_sensor,    NULL, 10u,    true, 0u, 0u, 0u, 0u },
    { "heartbeat", task_heartbeat, NULL, 100u,   true, 0u, 0u, 0u, 0u },
    { "watchdog",  task_watchdog,  NULL, 250u,   true, 0u, 0u, 0u, 0u }, /* keep last */
};
#define NUM_TASKS (sizeof(s_tasks) / sizeof(s_tasks[0]))

scheduler_t g_sched;

/*
 * A plain "kick in the main loop" only proves the loop is alive. Here the
 * watchdog is kicked only if every other enabled task has run since the
 * previous check, so a task that stops being scheduled also causes a reset.
 */
static void task_watchdog(void *arg)
{
    (void)arg;
    static uint32_t last_runs[NUM_TASKS];
    bool all_alive = true;

    for (size_t i = 0u; i < g_sched.count; i++) {
        const task_t *t = &g_sched.tasks[i];
        if ((t->fn == task_watchdog) || !t->enabled) {
            continue;
        }
        if (t->run_count == last_runs[i]) {
            all_alive = false;
        }
        last_runs[i] = t->run_count;
    }

    if (all_alive) {
        watchdog_kick();
    }
}

void app_init(uint32_t now_ms)
{
    g_app.sample_interval_ms = APP_SAMPLE_INTERVAL_DEFAULT_MS;
    g_app.sensor_state       = SENSOR_STATE_ABSENT;
    g_app.streaming          = false;
    s_retry_at_ms            = now_ms; /* look for the sensor right away */

    debounce_init(&s_button, BUTTON_DEBOUNCE_SAMPLES, false);
    scheduler_init(&g_sched, s_tasks, NUM_TASKS, now_ms);
}
