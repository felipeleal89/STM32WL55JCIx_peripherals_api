/*
 * SPDX-License-Identifier: 0BSD
 */

#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "fw_status.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef fw_status_t (*dht20_i2c_write_fn)(void *user_ctx,
                                          uint8_t i2c_addr,
                                          const uint8_t *tx,
                                          size_t tx_len,
                                          uint32_t timeout_ms);

typedef fw_status_t (*dht20_i2c_read_fn)(void *user_ctx,
                                         uint8_t i2c_addr,
                                         uint8_t *rx,
                                         size_t rx_len,
                                         uint32_t timeout_ms);

typedef uint32_t (*dht20_get_time_ms_fn)(void *user_ctx);
typedef void (*dht20_delay_ms_fn)(void *user_ctx, uint32_t delay_ms);

typedef struct {
    dht20_i2c_write_fn i2c_write;
    dht20_i2c_read_fn i2c_read;
    dht20_get_time_ms_fn get_time_ms;
    dht20_delay_ms_fn delay_ms;
    void *user_ctx;
} dht20_io_t;

typedef struct {
    dht20_io_t io;
    uint8_t i2c_addr;
    uint32_t i2c_timeout_ms;
} dht20_t;

typedef struct {
    uint64_t timestamp_us;
    uint32_t humidity_raw;
    uint32_t temperature_raw;
    float humidity_rh;
    float temperature_c;
} dht20_sample_t;

typedef struct {
    bool initialized;
    float alpha;
    float humidity_rh;
    float temperature_c;
} dht20_filter_t;

#define DHT20_I2C_ADDR_DEFAULT 0x38

fw_status_t dht20_init(dht20_t *dev, const dht20_io_t *io, uint8_t i2c_addr, uint32_t i2c_timeout_ms);
fw_status_t dht20_soft_reset(const dht20_t *dev);
fw_status_t dht20_start_measurement(const dht20_t *dev);
fw_status_t dht20_read_measurement(const dht20_t *dev, dht20_sample_t *sample);
fw_status_t dht20_read_measurement_wait(const dht20_t *dev,
                                        dht20_sample_t *sample,
                                        uint32_t timeout_ms,
                                        uint32_t poll_interval_ms);
fw_status_t dht20_read_oneshot(const dht20_t *dev,
                               dht20_sample_t *sample,
                               uint32_t timeout_ms,
                               uint32_t poll_interval_ms);
fw_status_t dht20_read(const dht20_t *dev, dht20_sample_t *sample, uint32_t conversion_wait_ms);
fw_status_t dht20_sample_apply_offset(dht20_sample_t *sample,
                                      float temperature_offset_c,
                                      float humidity_offset_rh);
fw_status_t dht20_filter_init(dht20_filter_t *filter, float alpha);
void dht20_filter_reset(dht20_filter_t *filter);
fw_status_t dht20_filter_apply(dht20_filter_t *filter,
                               const dht20_sample_t *input,
                               dht20_sample_t *output);

#ifdef __cplusplus
}
#endif
