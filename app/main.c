/*
 * main.c - Boot sequence and super-loop.
 */
#include "app.h"

#include "board.h"
#include "clock.h"
#include "cortex_m.h"
#include "gpio.h"
#include "i2c.h"
#include "systick.h"
#include "uart.h"
#include "version.h"
#include "watchdog.h"

static void board_init(void)
{
    gpio_enable_clock(BOARD_LED.port);
    gpio_enable_clock(BOARD_BUTTON.port);

    const gpio_config_t led = { GPIO_MODE_OUTPUT, GPIO_OTYPE_PUSH_PULL, GPIO_SPEED_LOW, GPIO_PULL_NONE, 0u };
    const gpio_config_t btn = { GPIO_MODE_INPUT, GPIO_OTYPE_PUSH_PULL, GPIO_SPEED_LOW, GPIO_PULL_NONE, 0u };
    gpio_configure(BOARD_LED, &led);
    gpio_configure(BOARD_BUTTON, &btn);
}

static void print_banner(status_t clock_status)
{
    app_log("\r\n\r\n%s %s (%s)\r\n", FW_NAME, FW_VERSION, FW_GIT_HASH);
    app_log("reset cause: %s\r\n", system_reset_cause_str(g_app.reset_cause));
    if (clock_status != STATUS_OK) {
        app_log("warning: PLL start failed (%s), running at %lu MHz\r\n",
                status_str(clock_status), (unsigned long)(clock_hclk_hz() / 1000000UL));
    }

    fault_record_t fault;
    if (system_get_fault(&fault)) {
        app_log("warning: previous run crashed at pc=0x%08lX (type 'fault')\r\n",
                (unsigned long)fault.pc);
    }
    app_log("type 'help' for commands\r\n");
}

int main(void)
{
    const status_t clock_status = clock_init();
    systick_init(clock_hclk_hz());

    g_app.reset_cause = system_reset_cause();
    board_init();
    uart_init(clock_pclk1_hz(), BOARD_CONSOLE_BAUD);
    (void)i2c_init(clock_pclk1_hz(), BOARD_I2C_HZ);

    app_cli_init();
    print_banner(clock_status);
    app_init(systick_ms());
    watchdog_init(APP_WATCHDOG_TIMEOUT_MS);
    cli_print_prompt(&g_cli);

    for (;;) {
        scheduler_run(&g_sched, systick_ms());
        /*
         * Sleep until the next interrupt. SysTick wakes the core every
         * millisecond, so an interrupt that sneaks in between
         * scheduler_run() and WFI delays its handling by at most 1 ms.
         */
        cpu_wfi();
    }
}
