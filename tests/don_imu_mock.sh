#!/bin/sh
set -eu
here=$(CDPATH='' cd -- "$(dirname -- "$0")" && pwd)
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT HUP INT TERM
mkdir "$tmp/driver" "$tmp/bsp"
cat > "$tmp/driver/i2c_master.h" <<'EOT'
#pragma once
#include <stddef.h>
#include <stdint.h>
typedef void *i2c_master_dev_handle_t;
typedef void *i2c_master_bus_handle_t;
typedef struct { unsigned dev_addr_length, device_address, scl_speed_hz; } i2c_device_config_t;
#define I2C_ADDR_BIT_LEN_7 7u
#define ESP_OK 0
int i2c_master_transmit_receive(i2c_master_dev_handle_t dev, const uint8_t *cmd,
  size_t cmd_count, uint8_t *out, size_t count, int timeout);
int i2c_master_transmit(i2c_master_dev_handle_t dev, const uint8_t *data, size_t count, int timeout);
int i2c_master_bus_add_device(i2c_master_bus_handle_t bus, const i2c_device_config_t *cfg, i2c_master_dev_handle_t *out);
int i2c_master_bus_rm_device(i2c_master_dev_handle_t dev);
EOT
cat > "$tmp/bsp/esp-bsp.h" <<'EOT'
#pragma once
#include "driver/i2c_master.h"
i2c_master_bus_handle_t bsp_i2c_get_handle(void);
EOT
printf '#include <stdint.h>\nint64_t esp_timer_get_time(void);\n' > "$tmp/esp_timer.h"
${CC:-cc} -std=c11 -Wall -Wextra -Werror -pedantic -I"$tmp" -I"$here/../firmware/main" \
    "$here/../firmware/main/don_imu.c" "$here/don_imu_test.c" -o "$tmp/imu-test"
"$tmp/imu-test"
