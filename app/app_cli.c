/*
 * app_cli.c - Console commands.
 */
#include "app.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include "board.h"
#include "clock.h"
#include "fixed_fmt.h"
#include "i2c.h"
#include "systick.h"
#include "uart.h"
#include "version.h"

cli_t g_cli;

void app_log(const char *fmt, ...)
{
    char buf[CLI_PRINTF_MAX];
    va_list ap;
    va_start(ap, fmt);
    const int n = vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    if (n > 0) {
        uart_write(buf, ((size_t)n < sizeof(buf)) ? (size_t)n : (sizeof(buf) - 1u));
    }
}

static void console_write(const char *data, size_t len, void *ctx)
{
    (void)ctx;
    uart_write(data, len);
}

/* ---- commands ---------------------------------------------------------------- */
static int cmd_version(cli_t *cli, int argc, char *argv[])
{
    (void)argc;
    (void)argv;
    uint32_t uid[3];
    system_unique_id(uid);
    cli_printf(cli, "%s %s (%s), built %s %s\r\n", FW_NAME, FW_VERSION, FW_GIT_HASH, __DATE__, __TIME__);
    cli_printf(cli, "board %s, core %lu MHz, uid %08lX%08lX%08lX\r\n", BOARD_NAME,
               (unsigned long)(clock_hclk_hz() / 1000000UL),
               (unsigned long)uid[2], (unsigned long)uid[1], (unsigned long)uid[0]);
    return CLI_OK;
}

static int cmd_read(cli_t *cli, int argc, char *argv[])
{
    (void)argc;
    (void)argv;
    if (!g_app.have_sample) {
        cli_puts(cli, "no sample yet\r\n");
        return CLI_OK;
    }

    const bme280_sample_t *s = &g_app.last_sample;
    char t[16], p[16], h[16];
    (void)fmt_fixed(t, sizeof(t), s->temperature_centi_c, 2u);
    (void)fmt_fixed(p, sizeof(p), (int32_t)s->pressure_pa, 2u); /* Pa -> hPa */
    (void)fmt_fixed(h, sizeof(h), (int32_t)s->humidity_milli_pct, 3u);

    cli_printf(cli, "#%lu  T=%s C  P=%s hPa", (unsigned long)g_app.sample_seq, t, p);
    if (g_app.sensor.has_humidity) {
        cli_printf(cli, "  RH=%s %%", h);
    }
    cli_printf(cli, "  (%lu ms ago)\r\n", (unsigned long)(systick_ms() - g_app.last_sample_ms));
    return CLI_OK;
}

static int cmd_rate(cli_t *cli, int argc, char *argv[])
{
    if (argc == 1) {
        cli_printf(cli, "sample interval: %lu ms\r\n", (unsigned long)g_app.sample_interval_ms);
        return CLI_OK;
    }
    uint32_t ms;
    if ((argc != 2) || !cli_parse_u32(argv[1], &ms) ||
        (ms < APP_SAMPLE_INTERVAL_MIN_MS) || (ms > APP_SAMPLE_INTERVAL_MAX_MS)) {
        cli_printf(cli, "interval must be %u..%u ms\r\n",
                   APP_SAMPLE_INTERVAL_MIN_MS, APP_SAMPLE_INTERVAL_MAX_MS);
        return CLI_ERR_ARGS;
    }
    g_app.sample_interval_ms = ms;
    cli_printf(cli, "sample interval set to %lu ms\r\n", (unsigned long)ms);
    return CLI_OK;
}

static int cmd_stream(cli_t *cli, int argc, char *argv[])
{
    if (argc == 2 && strcmp(argv[1], "on") == 0) {
        g_app.streaming = true;
    } else if (argc == 2 && strcmp(argv[1], "off") == 0) {
        g_app.streaming = false;
    } else if (argc != 1) {
        return CLI_ERR_ARGS;
    }
    cli_printf(cli, "streaming %s\r\n", g_app.streaming ? "on" : "off");
    return CLI_OK;
}

static int cmd_stats(cli_t *cli, int argc, char *argv[])
{
    (void)argc;
    (void)argv;
    const uint32_t up = systick_ms() / 1000u;

    cli_printf(cli, "uptime        %lud %02lu:%02lu:%02lu\r\n",
               (unsigned long)(up / 86400u), (unsigned long)((up / 3600u) % 24u),
               (unsigned long)((up / 60u) % 60u), (unsigned long)(up % 60u));
    cli_printf(cli, "reset cause   %s\r\n", system_reset_cause_str(g_app.reset_cause));
    cli_printf(cli, "samples       %lu (errors %lu, detections %lu)\r\n",
               (unsigned long)g_app.sample_seq, (unsigned long)g_app.sensor_errors,
               (unsigned long)g_app.sensor_detections);
    cli_printf(cli, "i2c           errors %lu, bus recoveries %lu\r\n",
               (unsigned long)i2c_error_count(), (unsigned long)i2c_recovery_count());
    cli_printf(cli, "uart rx       dropped %lu, overruns %lu, errors %lu\r\n",
               (unsigned long)uart_rx_dropped(), (unsigned long)uart_rx_overruns(),
               (unsigned long)uart_rx_errors());

    cli_puts(cli, "task        period      runs  max late  overruns\r\n");
    for (size_t i = 0u; i < g_sched.count; i++) {
        const task_t *t = &g_sched.tasks[i];
        cli_printf(cli, "%-10s %5lu ms %9lu %6lu ms %9lu\r\n", t->name,
                   (unsigned long)t->period_ms, (unsigned long)t->run_count,
                   (unsigned long)t->max_lateness_ms, (unsigned long)t->overruns);
    }
    return CLI_OK;
}

static int cmd_i2cscan(cli_t *cli, int argc, char *argv[])
{
    (void)argc;
    (void)argv;
    unsigned found = 0u;
    for (uint8_t addr = 0x08u; addr <= 0x77u; addr++) {
        if (i2c_probe(addr) == STATUS_OK) {
            cli_printf(cli, "  device at 0x%02X\r\n", addr);
            found++;
        }
    }
    cli_printf(cli, "%u device(s) found\r\n", found);
    return CLI_OK;
}

static void print_cfsr(cli_t *cli, uint32_t cfsr)
{
    static const struct { uint32_t bit; const char *name; } k_bits[] = {
        { 1UL << 0,  "IACCVIOL (instruction access violation)" },
        { 1UL << 1,  "DACCVIOL (data access violation)" },
        { 1UL << 8,  "IBUSERR (instruction bus error)" },
        { 1UL << 9,  "PRECISERR (precise data bus error)" },
        { 1UL << 10, "IMPRECISERR (imprecise data bus error)" },
        { 1UL << 16, "UNDEFINSTR (undefined instruction)" },
        { 1UL << 17, "INVSTATE (invalid EPSR state, e.g. ARM mode)" },
        { 1UL << 18, "INVPC (invalid EXC_RETURN)" },
        { 1UL << 19, "NOCP (coprocessor/FPU disabled)" },
        { 1UL << 24, "UNALIGNED (unaligned access)" },
        { 1UL << 25, "DIVBYZERO (divide by zero)" },
    };
    for (size_t i = 0u; i < sizeof(k_bits) / sizeof(k_bits[0]); i++) {
        if ((cfsr & k_bits[i].bit) != 0u) {
            cli_printf(cli, "  - %s\r\n", k_bits[i].name);
        }
    }
}

static int cmd_fault(cli_t *cli, int argc, char *argv[])
{
    if (argc == 2 && strcmp(argv[1], "clear") == 0) {
        system_clear_fault();
        cli_puts(cli, "fault record cleared\r\n");
        return CLI_OK;
    }
    if (argc != 1) {
        return CLI_ERR_ARGS;
    }

    fault_record_t f;
    if (!system_get_fault(&f)) {
        cli_puts(cli, "no fault recorded\r\n");
        return CLI_OK;
    }
    cli_printf(cli, "HardFault at pc=0x%08lX lr=0x%08lX xpsr=0x%08lX\r\n",
               (unsigned long)f.pc, (unsigned long)f.lr, (unsigned long)f.xpsr);
    cli_printf(cli, "r0=0x%08lX r1=0x%08lX r2=0x%08lX r3=0x%08lX r12=0x%08lX\r\n",
               (unsigned long)f.r0, (unsigned long)f.r1, (unsigned long)f.r2,
               (unsigned long)f.r3, (unsigned long)f.r12);
    cli_printf(cli, "cfsr=0x%08lX hfsr=0x%08lX mmfar=0x%08lX bfar=0x%08lX\r\n",
               (unsigned long)f.cfsr, (unsigned long)f.hfsr,
               (unsigned long)f.mmfar, (unsigned long)f.bfar);
    print_cfsr(cli, f.cfsr);
    cli_puts(cli, "tip: arm-none-eabi-addr2line -e build/sensor_node.elf <pc>\r\n");
    return CLI_OK;
}

static int cmd_crash(cli_t *cli, int argc, char *argv[])
{
    (void)argc;
    (void)argv;
    cli_puts(cli, "executing an undefined instruction...\r\n");
    uart_flush();
    __asm__ volatile ("udf #0"); /* UsageFault, escalated to HardFault */
    return CLI_OK;
}

static int cmd_hang(cli_t *cli, int argc, char *argv[])
{
    (void)argc;
    (void)argv;
    cli_puts(cli, "blocking the main loop; the watchdog should reset us...\r\n");
    uart_flush();
    for (;;) {
    }
    return CLI_OK;
}

static int cmd_reset(cli_t *cli, int argc, char *argv[])
{
    (void)argc;
    (void)argv;
    cli_puts(cli, "resetting...\r\n");
    uart_flush();
    system_reset();
}

static const cli_command_t k_commands[] = {
    { "version", "version",       "firmware and board information",     cmd_version },
    { "read",    "read",          "show the latest measurement",        cmd_read },
    { "rate",    "rate [ms]",     "get/set the sample interval",        cmd_rate },
    { "stream",  "stream [on|off]", "CRC-protected telemetry output",   cmd_stream },
    { "stats",   "stats",         "uptime, error counters, task stats", cmd_stats },
    { "i2cscan", "i2cscan",       "list devices on the I2C bus",        cmd_i2cscan },
    { "fault",   "fault [clear]", "show the last crash record",         cmd_fault },
    { "crash",   "crash",         "trigger a HardFault (demo)",         cmd_crash },
    { "hang",    "hang",          "block forever (watchdog demo)",      cmd_hang },
    { "reset",   "reset",         "software reset",                     cmd_reset },
};

void app_cli_init(void)
{
    cli_init(&g_cli, k_commands, sizeof(k_commands) / sizeof(k_commands[0]),
             console_write, NULL, "node> ");
}
