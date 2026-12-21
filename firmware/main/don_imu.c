#include "don_imu.h"

#include "bsp/esp-bsp.h"
#include "driver/i2c_master.h"
#include "esp_timer.h"

/* QMI8658C Rev 0.9, register map 5.2 and scale table. Waveshare 2.06
 * ESP-IDF example uses the board's BSP bus and HIGH address; its Arduino
 * example uses LOW. Probe these two addresses read-only and require 0x05.
 * No independent pin mux, bus reset, sensor reset or interrupts are needed. */
enum {
    QMI_ID = 0x00, QMI_CTRL1 = 0x02, QMI_STATUS0 = 0x2e, QMI_AX_L = 0x35,
    QMI_TIMEOUT_MS = 12
};
static i2c_master_dev_handle_t dev;
static bool active;
static int64_t retry_at_us;
static don_imu_result_t retry_result = DON_IMU_UNAVAILABLE;

static bool rd(i2c_master_dev_handle_t device, uint8_t reg, uint8_t *out, size_t count)
{
    return i2c_master_transmit_receive(device, &reg, 1, out, count, QMI_TIMEOUT_MS) == ESP_OK;
}

static bool wr(uint8_t reg, uint8_t value)
{
    const uint8_t bytes[] = {reg, value};
    return i2c_master_transmit(dev, bytes, sizeof(bytes), QMI_TIMEOUT_MS) == ESP_OK;
}

static don_imu_result_t delay_retry(don_imu_result_t why, int64_t now)
{
    retry_at_us = now + 1000000;
    return retry_result = why;
}

static don_imu_result_t start_imu(int64_t now)
{
    if (now < retry_at_us) return retry_result;
    if (!dev) {
        i2c_master_bus_handle_t bus = bsp_i2c_get_handle();
        if (!bus) return delay_retry(DON_IMU_UNAVAILABLE, now);
        const uint8_t addresses[] = {0x6b, 0x6a};
        for (size_t i = 0; i < sizeof(addresses); ++i) {
            i2c_master_dev_handle_t candidate = NULL;
            const i2c_device_config_t cfg = {
                .dev_addr_length = I2C_ADDR_BIT_LEN_7,
                .device_address = addresses[i], .scl_speed_hz = 100000
            };
            if (i2c_master_bus_add_device(bus, &cfg, &candidate) != ESP_OK) continue;
            uint8_t id = 0;
            if (rd(candidate, QMI_ID, &id, 1) && id == 0x05) { dev = candidate; break; }
            (void)i2c_master_bus_rm_device(candidate);
        }
        if (!dev) return delay_retry(DON_IMU_UNAVAILABLE, now);
    }
    /* Stop both sensors before reconfiguration, enable register increment
     * and little-endian order. Use ±4g and ±1024dps, ODR register code 6
     * (~112-125Hz depending on the QMI8658 variant). No FIFO/interrupts. */
    if (!wr(0x08, 0) || !wr(QMI_CTRL1, 0x40) ||
        !wr(0x03, 0x16) || !wr(0x04, 0x66) || !wr(0x06, 0x11) ||
        !wr(0x08, 0x83)) return delay_retry(DON_IMU_IO_ERROR, now);
    active = true;
    return DON_IMU_NO_DATA;
}

static int32_t le16(const uint8_t *p)
{
    const uint32_t u = (uint32_t)p[0] | (uint32_t)p[1] << 8;
    return u < 32768 ? (int32_t)u : (int32_t)u - 65536;
}

don_imu_result_t don_imu_read(don_imu_sample_t *out)
{
    if (!out) return DON_IMU_IO_ERROR;
    const int64_t now = esp_timer_get_time();
    if (!active) return start_imu(now);
    uint8_t ready;
    if (!rd(dev, QMI_STATUS0, &ready, 1)) {
        active = false;
        return delay_retry(DON_IMU_IO_ERROR, now);
    }
    if (!(ready & 3)) return DON_IMU_NO_DATA;
    /* Synchronous mode latches registers when STATUS0 is read; drain
     * them through GZ_H even if only one sensor has a fresh value. */
    uint8_t v[12];
    if (!rd(dev, QMI_AX_L, v, sizeof(v))) {
        active = false;
        return delay_retry(DON_IMU_IO_ERROR, now);
    }
    if ((ready & 3) != 3) return DON_IMU_NO_DATA;
    *out = (don_imu_sample_t){
        .ax = (int16_t)(le16(v)*1000/8192), .ay = (int16_t)(le16(v+2)*1000/8192),
        .az = (int16_t)(le16(v+4)*1000/8192),
        .gx = (int16_t)(le16(v+6)/32), .gy = (int16_t)(le16(v+8)/32),
        .gz = (int16_t)(le16(v+10)/32)
    };
    return DON_IMU_OK;
}

void don_imu_sleep(void)
{
    if (dev) (void)wr(0x08, 0);
    active = false;
    retry_at_us = 0;
}
