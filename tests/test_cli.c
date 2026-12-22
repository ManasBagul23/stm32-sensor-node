#include <stdint.h>
#include "cli.h"
#include "test.h"

/* ---- capture output -------------------------------------------------------- */
static char   s_out[2048];
static size_t s_out_len;

static void capture(const char *data, size_t len, void *ctx)
{
    (void)ctx;
    if (s_out_len + len < sizeof(s_out)) {
        memcpy(&s_out[s_out_len], data, len);
        s_out_len += len;
        s_out[s_out_len] = '\0';
    }
}

static void clear_output(void)
{
    s_out_len = 0;
    s_out[0] = '\0';
}

/* ---- fake commands --------------------------------------------------------- */
static int  s_calls;
static int  s_argc;
static char s_arg1[CLI_LINE_MAX];

static int h_echo(cli_t *cli, int argc, char *argv[])
{
    (void)cli;
    s_calls++;
    s_argc = argc;
    s_arg1[0] = '\0';
    if (argc > 1) {
        strncpy(s_arg1, argv[1], sizeof(s_arg1) - 1);
    }
    return CLI_OK;
}

static int h_set(cli_t *cli, int argc, char *argv[])
{
    (void)cli;
    (void)argv;
    return (argc == 2) ? CLI_OK : CLI_ERR_ARGS;
}

static const cli_command_t k_cmds[] = {
    { "echo", "echo [args]", "record arguments", h_echo },
    { "set",  "set <value>", "needs one argument", h_set },
};

static cli_t make_cli(void)
{
    cli_t cli;
    cli_init(&cli, k_cmds, 2, capture, NULL, "> ");
    clear_output();
    s_calls = 0;
    s_argc = 0;
    return cli;
}

static void feed(cli_t *cli, const char *s)
{
    while (*s != '\0') {
        cli_input(cli, *s++);
    }
}

/* ---- tests ------------------------------------------------------------------- */
static void test_tokenize(void)
{
    char line[] = "  read   a\tb  ";
    char *argv[4];
    ASSERT_EQ(3, cli_tokenize(line, argv, 4));
    ASSERT_STR_EQ("read", argv[0]);
    ASSERT_STR_EQ("a", argv[1]);
    ASSERT_STR_EQ("b", argv[2]);

    char empty[] = "   ";
    ASSERT_EQ(0, cli_tokenize(empty, argv, 4));

    char many[] = "a b c d e";
    ASSERT_EQ(-1, cli_tokenize(many, argv, 4));
}

static void test_dispatches_command_with_args(void)
{
    cli_t cli = make_cli();
    feed(&cli, "echo hello world\r");
    ASSERT_EQ(1, s_calls);
    ASSERT_EQ(3, s_argc);
    ASSERT_STR_EQ("hello", s_arg1);
    ASSERT_CONTAINS(s_out, "echo hello world"); /* echoed */
    ASSERT_CONTAINS(s_out, "> ");               /* new prompt */
}

static void test_unknown_command(void)
{
    cli_t cli = make_cli();
    char line[] = "bogus";
    ASSERT_EQ(CLI_ERR_UNKNOWN, cli_execute_line(&cli, line));
    ASSERT_CONTAINS(s_out, "unknown command 'bogus'");
}

static void test_bad_args_prints_usage(void)
{
    cli_t cli = make_cli();
    char line[] = "set";
    ASSERT_EQ(CLI_ERR_ARGS, cli_execute_line(&cli, line));
    ASSERT_CONTAINS(s_out, "usage: set <value>");
}

static void test_help_lists_commands(void)
{
    cli_t cli = make_cli();
    feed(&cli, "help\n");
    ASSERT_CONTAINS(s_out, "echo [args]");
    ASSERT_CONTAINS(s_out, "set <value>");
}

static void test_backspace_edits_line(void)
{
    cli_t cli = make_cli();
    feed(&cli, "echx\bo ab\x7f" "c\r");
    ASSERT_EQ(1, s_calls);
    ASSERT_STR_EQ("ac", s_arg1);
}

static void test_crlf_runs_command_once(void)
{
    cli_t cli = make_cli();
    feed(&cli, "echo\r\necho\r\n");
    ASSERT_EQ(2, s_calls);
}

static void test_escape_sequences_ignored(void)
{
    cli_t cli = make_cli();
    feed(&cli, "\x1b[A\x1b[Decho x\x1b[C\r"); /* arrow keys */
    ASSERT_EQ(1, s_calls);
    ASSERT_STR_EQ("x", s_arg1);
}

static void test_overlong_line_rejected(void)
{
    cli_t cli = make_cli();
    feed(&cli, "echo ");
    for (int i = 0; i < 100; i++) {
        cli_input(&cli, 'x');
    }
    cli_input(&cli, '\r');
    ASSERT_EQ(0, s_calls);
    ASSERT_CONTAINS(s_out, "line too long");

    feed(&cli, "echo ok\r"); /* recovers afterwards */
    ASSERT_EQ(1, s_calls);
}

static void test_ctrl_c_discards_line(void)
{
    cli_t cli = make_cli();
    feed(&cli, "echo abc\x03");
    feed(&cli, "\r");
    ASSERT_EQ(0, s_calls);
}

static void test_parse_u32(void)
{
    uint32_t v = 0;
    ASSERT_TRUE(cli_parse_u32("0", &v));
    ASSERT_EQ(0, v);
    ASSERT_TRUE(cli_parse_u32("1000", &v));
    ASSERT_EQ(1000, v);
    ASSERT_TRUE(cli_parse_u32("0x1F", &v));
    ASSERT_EQ(31, v);
    ASSERT_TRUE(cli_parse_u32("4294967295", &v));
    ASSERT_EQ(4294967295LL, v);
    ASSERT_TRUE(cli_parse_u32("010", &v)); /* decimal, not octal */
    ASSERT_EQ(10, v);

    ASSERT_FALSE(cli_parse_u32("", &v));
    ASSERT_FALSE(cli_parse_u32("-1", &v));
    ASSERT_FALSE(cli_parse_u32("+5", &v));
    ASSERT_FALSE(cli_parse_u32(" 5", &v));
    ASSERT_FALSE(cli_parse_u32("12abc", &v));
    ASSERT_FALSE(cli_parse_u32("0x", &v));
    ASSERT_FALSE(cli_parse_u32("4294967296", &v));
}

static void test_printf_truncates_safely(void)
{
    cli_t cli = make_cli();
    char big[CLI_PRINTF_MAX * 2];
    memset(big, 'a', sizeof(big) - 1);
    big[sizeof(big) - 1] = '\0';
    cli_printf(&cli, "%s", big);
    ASSERT_EQ(CLI_PRINTF_MAX - 1, s_out_len);
}

void run_cli_tests(void)
{
    test_suite("cli");
    RUN_TEST(test_tokenize);
    RUN_TEST(test_dispatches_command_with_args);
    RUN_TEST(test_unknown_command);
    RUN_TEST(test_bad_args_prints_usage);
    RUN_TEST(test_help_lists_commands);
    RUN_TEST(test_backspace_edits_line);
    RUN_TEST(test_crlf_runs_command_once);
    RUN_TEST(test_escape_sequences_ignored);
    RUN_TEST(test_overlong_line_rejected);
    RUN_TEST(test_ctrl_c_discards_line);
    RUN_TEST(test_parse_u32);
    RUN_TEST(test_printf_truncates_safely);
}
