#include "cli.h"

#include <errno.h>
#include <limits.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHAR_ETX  0x03  /* Ctrl-C */
#define CHAR_BS   0x08
#define CHAR_ESC  0x1B
#define CHAR_DEL  0x7F

enum { ESC_NONE = 0, ESC_START, ESC_CSI };

void cli_init(cli_t *cli, const cli_command_t *commands, size_t num_commands,
              cli_write_t write, void *write_ctx, const char *prompt)
{
    memset(cli, 0, sizeof(*cli));
    cli->commands     = commands;
    cli->num_commands = num_commands;
    cli->write        = write;
    cli->write_ctx    = write_ctx;
    cli->prompt       = (prompt != NULL) ? prompt : "> ";
}

void cli_write(cli_t *cli, const char *data, size_t len)
{
    if ((cli->write != NULL) && (len > 0u)) {
        cli->write(data, len, cli->write_ctx);
    }
}

void cli_puts(cli_t *cli, const char *str)
{
    cli_write(cli, str, strlen(str));
}

void cli_printf(cli_t *cli, const char *fmt, ...)
{
    char buf[CLI_PRINTF_MAX];
    va_list ap;

    va_start(ap, fmt);
    const int n = vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);

    if (n < 0) {
        return;
    }
    /* Output longer than the buffer is truncated, never overflowed. */
    const size_t len = ((size_t)n < sizeof(buf)) ? (size_t)n : (sizeof(buf) - 1u);
    cli_write(cli, buf, len);
}

void cli_print_prompt(cli_t *cli)
{
    cli_puts(cli, cli->prompt);
}

int cli_tokenize(char *line, char *argv[], int max_args)
{
    int argc = 0;
    char *p = line;

    for (;;) {
        while ((*p == ' ') || (*p == '\t')) {
            p++;
        }
        if (*p == '\0') {
            break;
        }
        if (argc >= max_args) {
            return -1;
        }
        argv[argc++] = p;
        while ((*p != '\0') && (*p != ' ') && (*p != '\t')) {
            p++;
        }
        if (*p == '\0') {
            break;
        }
        *p++ = '\0';
    }
    return argc;
}

bool cli_parse_u32(const char *str, uint32_t *out)
{
    if ((str == NULL) || (out == NULL)) {
        return false;
    }

    int base = 10;
    const char *digits = str;
    if ((str[0] == '0') && ((str[1] == 'x') || (str[1] == 'X'))) {
        base = 16;
        digits = str + 2;
    }
    /* strtoul() would silently accept whitespace, '+' and '-'. */
    const char first = digits[0];
    const bool is_digit = ((first >= '0') && (first <= '9')) ||
                          ((base == 16) && (((first >= 'a') && (first <= 'f')) ||
                                            ((first >= 'A') && (first <= 'F'))));
    if (!is_digit) {
        return false;
    }

    char *end = NULL;
    errno = 0;
    const unsigned long value = strtoul(digits, &end, base);
    if ((errno != 0) || (end == digits) || (*end != '\0')) {
        return false;
    }
#if ULONG_MAX > 0xFFFFFFFFUL
    if (value > 0xFFFFFFFFUL) {
        return false;
    }
#endif
    *out = (uint32_t)value;
    return true;
}

static const cli_command_t *find_command(const cli_t *cli, const char *name)
{
    for (size_t i = 0u; i < cli->num_commands; i++) {
        if (strcmp(cli->commands[i].name, name) == 0) {
            return &cli->commands[i];
        }
    }
    return NULL;
}

static const char *usage_of(const cli_command_t *cmd)
{
    return (cmd->usage != NULL) ? cmd->usage : cmd->name;
}

static void print_help(cli_t *cli)
{
    cli_puts(cli, "commands:\r\n");
    cli_printf(cli, "  %-18s %s\r\n", "help", "list commands");
    for (size_t i = 0u; i < cli->num_commands; i++) {
        const cli_command_t *cmd = &cli->commands[i];
        cli_printf(cli, "  %-18s %s\r\n", usage_of(cmd), (cmd->help != NULL) ? cmd->help : "");
    }
}

int cli_execute_line(cli_t *cli, char *line)
{
    char *argv[CLI_ARGV_MAX];
    const int argc = cli_tokenize(line, argv, CLI_ARGV_MAX);

    if (argc < 0) {
        cli_puts(cli, "error: too many arguments\r\n");
        return CLI_ERR_TOO_MANY;
    }
    if (argc == 0) {
        return CLI_ERR_EMPTY;
    }
    if (strcmp(argv[0], "help") == 0) {
        print_help(cli);
        return CLI_OK;
    }

    const cli_command_t *cmd = find_command(cli, argv[0]);
    if (cmd == NULL) {
        cli_printf(cli, "error: unknown command '%s' (try 'help')\r\n", argv[0]);
        return CLI_ERR_UNKNOWN;
    }

    const int rc = cmd->handler(cli, argc, argv);
    if (rc == CLI_ERR_ARGS) {
        cli_printf(cli, "usage: %s\r\n", usage_of(cmd));
    }
    return rc;
}

static void reset_line(cli_t *cli)
{
    cli->len = 0u;
    cli->overflow = false;
}

void cli_input(cli_t *cli, char c)
{
    /* Swallow ANSI escape sequences such as arrow keys (ESC [ A). */
    if (cli->esc_state == ESC_START) {
        cli->esc_state = (c == '[') ? ESC_CSI : ESC_NONE;
        return;
    }
    if (cli->esc_state == ESC_CSI) {
        if ((c >= 0x40) && (c <= 0x7E)) {
            cli->esc_state = ESC_NONE; /* final byte of the sequence */
        }
        return;
    }
    if (c == CHAR_ESC) {
        cli->esc_state = ESC_START;
        return;
    }

    /* Treat CR, LF and CRLF as one line ending. */
    const char prev = cli->last_char;
    cli->last_char = c;
    if ((c == '\n') && (prev == '\r')) {
        return;
    }

    if ((c == '\r') || (c == '\n')) {
        cli_puts(cli, "\r\n");
        if (cli->overflow) {
            cli_printf(cli, "error: line too long (max %u chars)\r\n", (unsigned)(CLI_LINE_MAX - 1u));
        } else if (cli->len > 0u) {
            cli->line[cli->len] = '\0';
            (void)cli_execute_line(cli, cli->line);
        }
        reset_line(cli);
        cli_print_prompt(cli);
        return;
    }

    if ((c == CHAR_BS) || (c == CHAR_DEL)) {
        if (cli->len > 0u) {
            cli->len--;
            cli_puts(cli, "\b \b");
        }
        return;
    }

    if (c == CHAR_ETX) {
        cli_puts(cli, "^C\r\n");
        reset_line(cli);
        cli_print_prompt(cli);
        return;
    }

    if ((c < 0x20) || (c > 0x7E)) {
        return; /* ignore other control / non-ASCII bytes */
    }

    if (cli->len >= (CLI_LINE_MAX - 1u)) {
        cli->overflow = true;
        return;
    }
    cli->line[cli->len++] = c;
    cli_write(cli, &c, 1u); /* echo */
}
