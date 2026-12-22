#include "debounce.h"
#include "test.h"

static void test_bounce_shorter_than_threshold_is_ignored(void)
{
    debounce_t db;
    debounce_init(&db, 4, false);

    /* Contact bounce: 1,0,1,1,0 never stays high for 4 samples. */
    const bool noise[] = { true, false, true, true, false, false };
    for (unsigned i = 0; i < sizeof(noise); i++) {
        ASSERT_EQ(DEBOUNCE_NO_EVENT, debounce_update(&db, noise[i]));
    }
    ASSERT_FALSE(debounce_state(&db));
}

static void test_stable_press_and_release_emit_one_event_each(void)
{
    debounce_t db;
    debounce_init(&db, 4, false);

    ASSERT_EQ(DEBOUNCE_NO_EVENT, debounce_update(&db, true));
    ASSERT_EQ(DEBOUNCE_NO_EVENT, debounce_update(&db, true));
    ASSERT_EQ(DEBOUNCE_NO_EVENT, debounce_update(&db, true));
    ASSERT_EQ(DEBOUNCE_ASSERTED, debounce_update(&db, true));
    ASSERT_TRUE(debounce_state(&db));
    for (int i = 0; i < 10; i++) {
        ASSERT_EQ(DEBOUNCE_NO_EVENT, debounce_update(&db, true)); /* held */
    }

    int releases = 0;
    for (int i = 0; i < 10; i++) {
        if (debounce_update(&db, false) == DEBOUNCE_RELEASED) {
            releases++;
        }
    }
    ASSERT_EQ(1, releases);
    ASSERT_FALSE(debounce_state(&db));
}

static void test_zero_threshold_is_clamped(void)
{
    debounce_t db;
    debounce_init(&db, 0, false);
    ASSERT_EQ(DEBOUNCE_ASSERTED, debounce_update(&db, true));
}

void run_debounce_tests(void)
{
    test_suite("debounce");
    RUN_TEST(test_bounce_shorter_than_threshold_is_ignored);
    RUN_TEST(test_stable_press_and_release_emit_one_event_each);
    RUN_TEST(test_zero_threshold_is_clamped);
}
