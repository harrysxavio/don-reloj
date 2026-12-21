/* Run: cc -std=c99 -Wall -Wextra -Werror tests/test_timers.c -o /tmp/don-tests-timers && /tmp/don-tests-timers */
#include <assert.h>
#include <stdio.h>
#include "../firmware/main/don_timers.h"

#define SEC DON_TIMER_US_PER_SECOND

static void test_stopwatch(void)
{
    don_timer_t t;
    don_timer_init(&t, false);
    assert(!don_timer_set(&t, 0, 0, 1));
    assert(don_timer_display(&t, 99) == 0);
    assert(don_timer_start(&t, 100));
    assert(!don_timer_start(&t, 101));
    assert(don_timer_display(&t, SEC + 99) == 0);
    assert(don_timer_display(&t, SEC + 100) == 1);
    don_timer_pause(&t, SEC + SEC / 2 + 100);
    assert(!t.running);
    assert(don_timer_display(&t, SEC * 42) == 1);
    assert(don_timer_start(&t, SEC * 42));
    assert(don_timer_display(&t, SEC * 42 + SEC / 2 - 1) == 1);
    assert(don_timer_display(&t, SEC * 42 + SEC / 2) == 2);
    assert(!don_timer_poll(&t, UINT64_MAX));
    assert(don_timer_display(&t, UINT64_MAX) == DON_TIMER_MAX_SECONDS);
    don_timer_reset(&t);
    assert(don_timer_display(&t, UINT64_MAX) == 0);
    assert(!t.running);
}

static void test_countdown(void)
{
    don_timer_t t;
    don_timer_init(&t, true);
    assert(!don_timer_start(&t, 0));
    assert(!don_timer_set(&t, 100, 0, 0));
    assert(!don_timer_set(&t, 0, 60, 0));
    assert(!don_timer_set(&t, 0, 0, 60));
    assert(don_timer_set(&t, 99, 59, 59));
    assert(don_timer_display(&t, 0) == DON_TIMER_MAX_SECONDS);
    assert(don_timer_set(&t, 0, 0, 2));
    assert(don_timer_start(&t, 0));
    assert(!don_timer_set(&t, 0, 0, 60));
    assert(t.running);
    assert(don_timer_display(&t, SEC - 1) == 2);
    assert(don_timer_display(&t, SEC) == 1);
    assert(!don_timer_poll(&t, SEC));
    don_timer_pause(&t, SEC + SEC / 2);
    assert(don_timer_display(&t, 99 * SEC) == 1);
    assert(don_timer_start(&t, 99 * SEC));
    assert(!don_timer_poll(&t, 99 * SEC + SEC / 2 - 1));
    assert(don_timer_display(&t, 99 * SEC + SEC / 2) == 0);
    don_timer_pause(&t, 99 * SEC + SEC / 2);
    assert(t.finished && !t.running);
    assert(don_timer_poll(&t, 99 * SEC + SEC / 2));
    assert(!don_timer_poll(&t, 99 * SEC + SEC / 2 + 1));
    assert(!don_timer_start(&t, 99 * SEC + SEC / 2 + 1));
    don_timer_reset(&t);
    assert(!t.finished && !t.running);
    assert(don_timer_display(&t, UINT64_MAX) == 2);
    assert(don_timer_set(&t, 0, 0, 0));
    assert(!don_timer_start(&t, 0));
    assert(!don_timer_poll(&t, UINT64_MAX));
}

static void test_wrap_and_saturation(void)
{
    don_timer_t t;
    don_timer_init(&t, true);
    assert(don_timer_set(&t, 0, 0, 1));
    assert(don_timer_start(&t, UINT64_MAX - SEC + 10));
    assert(!don_timer_poll(&t, 8));
    assert(don_timer_poll(&t, 9));
    assert(!don_timer_poll(&t, 10));

    don_timer_init(&t, false);
    assert(don_timer_start(&t, 0));
    don_timer_pause(&t, UINT64_MAX - 10);
    assert(don_timer_start(&t, UINT64_MAX - 5));
    assert(don_timer_elapsed(&t, 19) == UINT64_MAX);
    assert(don_timer_display(&t, 19) == DON_TIMER_MAX_SECONDS);
}

int main(void)
{
    test_stopwatch();
    test_countdown();
    test_wrap_and_saturation();
    puts("Don timers: stopwatch, countdown, one-shot completion, limits, and wrap passed");
    return 0;
}
