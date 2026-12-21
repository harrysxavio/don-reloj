#ifndef DON_TIMERS_H
#define DON_TIMERS_H

#include <stdbool.h>
#include <stdint.h>

#define DON_TIMER_US_PER_SECOND UINT64_C(1000000)
#define DON_TIMER_MAX_SECONDS UINT32_C(359999)

/*
 * Monotonic timing only. Supply an unsigned microsecond timestamp from the same
 * clock/boot for all operations (e.g. cast esp_timer_get_time()). Unsigned
 * subtraction also handles clock-counter wrap, assuming fewer than 2^64 us
 * between samples. Call from one task; this type has no locking.
 */
typedef struct {
    uint64_t preset_us;
    uint64_t elapsed_us;
    uint64_t anchor_us;
    bool countdown;
    bool running;
    bool finished;
    bool done_pending;
} don_timer_t;

static inline void don_timer_init(don_timer_t *timer, bool countdown)
{
    *timer = (don_timer_t){ .countdown = countdown };
}

static inline void don_timer_reset(don_timer_t *timer)
{
    timer->elapsed_us = 0;
    timer->anchor_us = 0;
    timer->running = false;
    timer->finished = false;
    timer->done_pending = false;
}

/* Invalid settings do not alter any state; a valid setting stops the timer. */
static inline bool don_timer_set(don_timer_t *timer, unsigned hours,
                                 unsigned minutes, unsigned seconds)
{
    if (!timer->countdown || hours > 99 || minutes > 59 || seconds > 59) {
        return false;
    }
    timer->preset_us = ((uint64_t)hours * 3600 + minutes * 60 + seconds)
                       * DON_TIMER_US_PER_SECOND;
    don_timer_reset(timer);
    return true;
}

static inline uint64_t don_timer_elapsed(const don_timer_t *timer, uint64_t now_us)
{
    uint64_t delta_us = timer->running ? now_us - timer->anchor_us : 0;
    return delta_us > UINT64_MAX - timer->elapsed_us ?
        UINT64_MAX : timer->elapsed_us + delta_us;
}

/* A finished countdown must be reset or given a new duration before starting. */
static inline bool don_timer_start(don_timer_t *timer, uint64_t now_us)
{
    if (timer->running || (timer->countdown && (!timer->preset_us || timer->finished))) {
        return false;
    }
    timer->anchor_us = now_us;
    timer->running = true;
    return true;
}

static inline void don_timer_update(don_timer_t *timer, uint64_t now_us)
{
    if (timer->countdown && timer->running &&
        don_timer_elapsed(timer, now_us) >= timer->preset_us) {
        timer->elapsed_us = timer->preset_us;
        timer->running = false;
        timer->finished = true;
        timer->done_pending = true;
    }
}

static inline void don_timer_pause(don_timer_t *timer, uint64_t now_us)
{
    don_timer_update(timer, now_us);
    if (timer->running) {
        timer->elapsed_us = don_timer_elapsed(timer, now_us);
        timer->running = false;
    }
}

/* Returns true on exactly one poll for each completed countdown. */
static inline bool don_timer_poll(don_timer_t *timer, uint64_t now_us)
{
    don_timer_update(timer, now_us);
    bool done = timer->done_pending;
    timer->done_pending = false;
    return done;
}

/* Floor stopwatch elapsed seconds, ceil countdown remaining seconds. */
static inline uint32_t don_timer_display(const don_timer_t *timer, uint64_t now_us)
{
    uint64_t elapsed_us = don_timer_elapsed(timer, now_us);
    uint64_t seconds;
    if (timer->countdown) {
        uint64_t remaining = elapsed_us < timer->preset_us ?
            timer->preset_us - elapsed_us : 0;
        seconds = remaining / DON_TIMER_US_PER_SECOND +
            (remaining % DON_TIMER_US_PER_SECOND != 0);
    } else {
        seconds = elapsed_us / DON_TIMER_US_PER_SECOND;
    }
    return (uint32_t)(seconds > DON_TIMER_MAX_SECONDS ? DON_TIMER_MAX_SECONDS : seconds);
}

#endif
