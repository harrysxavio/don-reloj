#include "don_imu.h"
#include "bsp/esp-bsp.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

static const int bus_val = 1, addr_high = 0x6b, addr_low = 0x6a;
static unsigned appended, removed, accessed, writes;
static int64_t now;
static bool no_bus, fail_io;
static uint8_t status;
static uint8_t hw_register[256];

i2c_master_bus_handle_t bsp_i2c_get_handle(void) { return no_bus ? NULL : (void *)&bus_val; }
int64_t esp_timer_get_time(void) { return now; }
int i2c_master_bus_add_device(i2c_master_bus_handle_t bus, const i2c_device_config_t *cfg, i2c_master_dev_handle_t *out)
{
    assert(bus == &bus_val);
    assert(cfg->dev_addr_length == 7 && cfg->scl_speed_hz == 100000);
    ++appended;
    *out = cfg->device_address == 0x6b ? (void *)&addr_high : (void *)&addr_low;
    return ESP_OK;
}
int i2c_master_bus_rm_device(i2c_master_dev_handle_t dev)
{
    ++removed;
    assert(dev == &addr_high);
    return ESP_OK;
}
int i2c_master_transmit(i2c_master_dev_handle_t dev, const uint8_t *data, size_t count, int timeout)
{
    assert(dev == &addr_low && count == 2 && timeout <= 20);
    ++accessed;
    ++writes;
    if (fail_io) return 1;
    hw_register[data[0]] = data[1];
    return ESP_OK;
}
int i2c_master_transmit_receive(i2c_master_dev_handle_t dev, const uint8_t *cmd, size_t cmd_count,
  uint8_t *out, size_t count, int timeout)
{
    ++accessed;
    assert(cmd_count == 1 && timeout <= 20 && count > 0);
    if (fail_io) return 1;
    if (*cmd == 0) {
        *out = dev == &addr_low ? 0x05 : 0x77; /* don't write to unrelated address */
        return ESP_OK;
    }
    assert(dev == &addr_low);
    if (*cmd == 0x2e) { assert(count == 1); *out = status; return ESP_OK; }
    assert(*cmd == 0x35 && count == 12);
    const uint8_t reading[] = {0x00,0xe0, 0x00,0x10, 0x00,0x20, 0x00,0x40, 0x00,0xc0, 0xff,0x7f};
    memcpy(out, reading, count);
    return ESP_OK;
}
static void hardware(void)
{
    don_imu_sample_t s = {.ax = 321};
    no_bus = true;
    assert(don_imu_read(&s) == DON_IMU_UNAVAILABLE && s.ax == 321 && !appended);
    no_bus = false;
    now += 500000;
    assert(don_imu_read(&s) == DON_IMU_UNAVAILABLE && !appended);
    now += 500001;
    assert(don_imu_read(&s) == DON_IMU_NO_DATA);
    assert(appended == 2 && removed == 1 && writes == 6);
    assert(hw_register[0x02] == 0x40 && hw_register[0x03] == 0x16 &&
           hw_register[0x04] == 0x66 && hw_register[0x08] == 0x83);
    assert(don_imu_read(&s) == DON_IMU_NO_DATA && s.ax == 321);
    status = 1;
    unsigned one_sensor_accesses = accessed;
    assert(don_imu_read(&s) == DON_IMU_NO_DATA);
    assert(accessed == one_sensor_accesses + 2); /* releases synchronous latch */
    status = 3;
    assert(don_imu_read(&s) == DON_IMU_OK);
    assert(s.ax == -1000 && s.ay == 500 && s.az == 1000);
    assert(s.gx == 512 && s.gy == -512 && s.gz == 1023);
    fail_io = true;
    assert(don_imu_read(&s) == DON_IMU_IO_ERROR);
    unsigned seen = accessed;
    assert(don_imu_read(&s) == DON_IMU_IO_ERROR && accessed == seen);
    now += 1000001;
    fail_io = false;
    assert(don_imu_read(&s) == DON_IMU_NO_DATA);
    assert(don_imu_read(&s) == DON_IMU_OK && appended == 2);
    don_imu_sleep();
    assert(hw_register[0x08] == 0);
    assert(don_imu_read(&s) == DON_IMU_NO_DATA);
}
static void gestures(void)
{
    don_imu_gesture_t f = {0};
    const don_imu_sample_t still = {.az = 1000};
    const don_imu_sample_t walking = {.az = 1170, .gx = 180};
    const don_imu_sample_t spin = {.az = 1000, .gx = 620};
    const don_imu_sample_t impulse = {.az = 2000};
    const don_imu_sample_t both = {.az = 1800, .gy = 500};
    assert(!don_imu_gesture_update(&f, &both, 0)); /* unarmed */
    assert(!don_imu_gesture_update(&f, &still, 25));
    for (uint64_t t = 50; t <= 175; t += 25) assert(!don_imu_gesture_update(&f, &still, t));
    assert(f.armed);
    for (uint64_t t = 200; t <= 400; t += 25) assert(!don_imu_gesture_update(&f, &walking, t));
    assert(!don_imu_gesture_update(&f, &spin, 420));
    assert(!don_imu_gesture_update(&f, &still, 490));
    assert(don_imu_gesture_update(&f, &impulse, 520));
    for (uint64_t t = 545; t < 1350; t += 25) assert(!don_imu_gesture_update(&f, &both, t));
    for (uint64_t t = 1370; t <= 1520; t += 25) assert(!don_imu_gesture_update(&f, &still, t));
    assert(!don_imu_gesture_update(&f, &impulse, 1545));
    assert(!don_imu_gesture_update(&f, &spin, 1700)); /* peaks too far apart */
    assert(!don_imu_gesture_update(&f, &both, 2500)); /* interruption clears arming */
    assert(!don_imu_gesture_update(&f, NULL, 2500));
    assert(!don_imu_gesture_update(NULL, &both, 2500));
    don_imu_gesture_t over = {0};
    const don_imu_sample_t full = {.ax=INT16_MIN,.ay=INT16_MIN,.az=INT16_MIN,
                                   .gx=INT16_MAX,.gy=INT16_MAX,.gz=INT16_MAX};
    assert(!don_imu_gesture_update(&over, &full, 2500));
}
int main(void) { hardware(); gestures(); puts("IMU: bus, register order, signed scaling, recovery and gesture passed"); }
