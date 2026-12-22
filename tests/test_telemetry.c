#include "crc16.h"
#include "telemetry.h"
#include "test.h"

static const telemetry_sample_t k_sample = {
    .seq = 42, .uptime_ms = 123456, .temperature_centi_c = 2508,
    .pressure_pa = 100653, .humidity_milli_pct = 45123,
};

static void test_format_layout(void)
{
    char line[TELEMETRY_LINE_MAX];
    const int n = telemetry_format(line, sizeof(line), &k_sample);
    ASSERT_TRUE(n > 0);
    ASSERT_EQ(strlen(line), n);
    ASSERT_TRUE(strncmp(line, "$TLM,42,123456,2508,100653,45123*", 33) == 0);
    ASSERT_TRUE(strcmp(&line[n - 2], "\r\n") == 0);

    char expected_crc[8];
    snprintf(expected_crc, sizeof(expected_crc), "*%04X",
             (unsigned)crc16_ccitt("TLM,42,123456,2508,100653,45123", 31));
    ASSERT_CONTAINS(line, expected_crc);
}

static void test_round_trip_including_negative_temperature(void)
{
    telemetry_sample_t in = k_sample;
    in.temperature_centi_c = -1234;
    char line[TELEMETRY_LINE_MAX];
    ASSERT_TRUE(telemetry_format(line, sizeof(line), &in) > 0);

    telemetry_sample_t out;
    ASSERT_TRUE(telemetry_parse(line, &out));
    ASSERT_EQ(in.seq, out.seq);
    ASSERT_EQ(in.uptime_ms, out.uptime_ms);
    ASSERT_EQ(-1234, out.temperature_centi_c);
    ASSERT_EQ(in.pressure_pa, out.pressure_pa);
    ASSERT_EQ(in.humidity_milli_pct, out.humidity_milli_pct);
}

static void test_corrupted_line_rejected(void)
{
    char line[TELEMETRY_LINE_MAX];
    telemetry_sample_t out;
    ASSERT_TRUE(telemetry_format(line, sizeof(line), &k_sample) > 0);

    line[10] = (line[10] == '1') ? '2' : '1'; /* flip one digit */
    ASSERT_FALSE(telemetry_parse(line, &out));
}

static void test_malformed_lines_rejected(void)
{
    telemetry_sample_t out;
    ASSERT_FALSE(telemetry_parse("", &out));
    ASSERT_FALSE(telemetry_parse("node> read", &out));
    ASSERT_FALSE(telemetry_parse("$TLM,1,2,3,4,5", &out));      /* no CRC */
    ASSERT_FALSE(telemetry_parse("$TLM,1,2,3,4,5*12", &out));   /* short CRC */
    ASSERT_FALSE(telemetry_parse("$TLM,1,2,3,4,5*ZZZZ", &out)); /* bad hex */
}

static void test_buffer_too_small(void)
{
    char line[20];
    ASSERT_EQ(-1, telemetry_format(line, sizeof(line), &k_sample));
}

void run_telemetry_tests(void)
{
    test_suite("telemetry");
    RUN_TEST(test_format_layout);
    RUN_TEST(test_round_trip_including_negative_temperature);
    RUN_TEST(test_corrupted_line_rejected);
    RUN_TEST(test_malformed_lines_rejected);
    RUN_TEST(test_buffer_too_small);
}
