/*
 * cli.h - Small line-editing command shell for a serial console.
 *
 * Hardware independent: characters go in through cli_input() and output
 * leaves through a write callback, so the whole shell is unit-testable on
 * a PC. Handles echo, backspace, CR/LF/CRLF line endings, Ctrl-C, ANSI
 * escape sequences (arrow keys are ignored) and over-long lines.
 */
#ifndef CLI_H
#define CLI_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define CLI_LINE_MAX    64u   /* including terminating NUL */
#define CLI_ARGV_MAX    8
#define CLI_PRINTF_MAX  160u

/* Return codes from cli_execute_line() / command handlers. */
#define CLI_OK                 0
#define CLI_ERR_ARGS        (-100)  /* handler: bad arguments, print usage */
#define CLI_ERR_UNKNOWN     (-101)
#define CLI_ERR_TOO_MANY    (-102)
#define CLI_ERR_EMPTY       (-103)

typedef struct cli cli_t;

typedef int (*cli_handler_t)(cli_t *cli, int argc, char *argv[]);
typedef void (*cli_write_t)(const char *data, size_t len, void *ctx);

typedef struct {
    const char   *name;
    const char   *usage;   /* e.g. "rate [ms]" */
    const char   *help;
    cli_handler_t handler;
} cli_command_t;

struct cli {
    const cli_command_t *commands;
    size_t               num_commands;
    cli_write_t          write;
    void                *write_ctx;
    const char          *prompt;

    char    line[CLI_LINE_MAX];
    size_t  len;
    bool    overflow;
    char    last_char;
    uint8_t esc_state;
};

void cli_init(cli_t *cli, const cli_command_t *commands, size_t num_commands,
              cli_write_t write, void *write_ctx, const char *prompt);

/* Feed one received character. Executes the command when a line ends. */
void cli_input(cli_t *cli, char c);

/* Tokenise and run one line (modified in place). Prints errors itself. */
int cli_execute_line(cli_t *cli, char *line);

/* Split on spaces/tabs in place. Returns argc, or -1 if > max_args. */
int cli_tokenize(char *line, char *argv[], int max_args);

/* Decimal or 0x-prefixed hex; rejects signs, junk and values > 32 bits. */
bool cli_parse_u32(const char *str, uint32_t *out);

void cli_write(cli_t *cli, const char *data, size_t len);
void cli_puts(cli_t *cli, const char *str);
void cli_printf(cli_t *cli, const char *fmt, ...) __attribute__((format(printf, 2, 3)));
void cli_print_prompt(cli_t *cli);

#endif /* CLI_H */
