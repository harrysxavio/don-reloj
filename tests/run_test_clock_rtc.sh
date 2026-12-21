#!/usr/bin/env sh
# Build actual driver against a mocked shared I2C bus; no host clock access.
set -eu
root="$(CDPATH='' cd -- "$(dirname -- "$0")/.." && pwd)"
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT
mkdir -p "$tmp/bsp" "$tmp/driver"
cat >"$tmp/bsp/esp-bsp.h" <<'C'
#pragma once
#include "driver/i2c_master.h"
i2c_master_bus_handle_t bsp_i2c_get_handle(void);
C
cat >"$tmp/driver/i2c_master.h" <<'C'
#pragma once
#include <stddef.h>
#include <stdint.h>
typedef void *i2c_master_dev_handle_t;
typedef void *i2c_master_bus_handle_t;
enum { I2C_ADDR_BIT_LEN_7=7, ESP_OK=0 };
typedef struct {
    unsigned dev_addr_length,device_address,scl_speed_hz;
} i2c_device_config_t;
int i2c_master_bus_add_device(i2c_master_bus_handle_t,const i2c_device_config_t *,i2c_master_dev_handle_t *);
int i2c_master_transmit_receive(i2c_master_dev_handle_t,const uint8_t *,size_t,uint8_t *,size_t,int);
int i2c_master_transmit(i2c_master_dev_handle_t,const uint8_t *,size_t,int);
C
cc -std=c11 -Wall -Wextra -Werror -fsanitize=undefined -I"$tmp" "$root/tests/test_clock_rtc.c" -o "$tmp/test_rtc"
"$tmp/test_rtc"
