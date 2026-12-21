#pragma once

#include <stdbool.h>
#include <stdint.h>

/* Signed sensor-frame acceleration in mg and angular speed in degrees/second. */
typedef struct {
    int16_t ax, ay, az;
    int16_t gx, gy, gz;
} don_imu_sample_t;

typedef enum {
    DON_IMU_OK, DON_IMU_NO_DATA, DON_IMU_UNAVAILABLE, DON_IMU_IO_ERROR
} don_imu_result_t;

/* Single caller on the UI thread. Initializes the IMU on first use.
 * Poll about every 25-40 ms only on a screen that needs the data.
 * Output is updated only on DON_IMU_OK. */
don_imu_result_t don_imu_read(don_imu_sample_t *out);
/* Put the chip's sensing axes into standby. Keep the shared I2C bus intact. */
void don_imu_sleep(void);

typedef struct {
    uint64_t last_sample_ms, slow_since_ms, twist_ms, impulse_ms, cooldown_ms;
    bool seen, slow, twist, impulse, armed, throttled;
} don_imu_gesture_t;

/* Use zero initialization each time mode turns on. A short neutral pause is
 * required before the first trigger and before repeat triggers. */
static inline bool don_imu_gesture_update(don_imu_gesture_t *g,
                                          const don_imu_sample_t *s,
                                          uint64_t now_ms)
{
    if (!g || !s) return false;
    if (g->seen && now_ms - g->last_sample_ms > 250u) {
        g->slow = g->twist = g->impulse = g->armed = false;
    }
    g->seen = true;
    g->last_sample_ms = now_ms;
    const int64_t a2 = (int64_t)s->ax*s->ax + (int64_t)s->ay*s->ay + (int64_t)s->az*s->az;
    const int64_t w2 = (int64_t)s->gx*s->gx + (int64_t)s->gy*s->gy + (int64_t)s->gz*s->gz;
    if (g->throttled && now_ms - g->cooldown_ms < 850u) return false;
    g->throttled = false;
    if (!g->armed) {
        const bool quiet = w2 <= 70*70 && a2 >= 720*720 && a2 <= 1270*1270;
        if (!quiet) { g->slow = false; return false; }
        if (!g->slow) { g->slow = true; g->slow_since_ms = now_ms; }
        if (now_ms - g->slow_since_ms >= 140u) g->armed = true;
        return false;
    }
    if (w2 >= 470*470) { g->twist = true; g->twist_ms = now_ms; }
    if (a2 >= 1510*1510 || a2 <= 560*560) {
        g->impulse = true;
        g->impulse_ms = now_ms;
    }
    if (g->twist && g->impulse && now_ms - g->twist_ms <= 105u &&
        now_ms - g->impulse_ms <= 105u) {
        g->armed = g->slow = g->twist = g->impulse = false;
        g->throttled = true;
        g->cooldown_ms = now_ms;
        return true;
    }
    return false;
}
