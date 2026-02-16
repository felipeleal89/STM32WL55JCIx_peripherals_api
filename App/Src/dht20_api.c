/*
 * SPDX-License-Identifier: 0BSD
 */

#include "dht20_api.h"

#include <math.h>

#define DHT20_CMD_SOFT_RESET 0xBA
#define DHT20_CMD_STATUS 0x71
#define DHT20_CMD_TRIGGER 0xAC
#define DHT20_ARG_TRIGGER_1 0x33
#define DHT20_ARG_TRIGGER_2 0x00

#define DHT20_STATUS_BUSY_MASK (1U << 7)
#define DHT20_STATUS_CAL_MASK (1U << 3)

#define DHT20_CMD_INIT 0xBE
#define DHT20_ARG_INIT_1 0x08
#define DHT20_ARG_INIT_2 0x00

#define DHT20_DATA_LEN 7
#define DHT20_STATUS_READY_DELAY_MS 10
#define DHT20_SOFT_RESET_DELAY_MS 20
#define DHT20_POWER_ON_DELAY_MS 100

static uint8_t dht20_crc8(const uint8_t *data, size_t len)
{
    uint8_t crc = 0xFF;
    size_t i;
    uint8_t bit;

    for (i = 0; i < len; i++) {
        crc ^= data[i];
        for (bit = 0; bit < 8; bit++) {
            if ((crc & 0x80U) != 0U) {
                crc = (uint8_t)((crc << 1) ^ 0x31U);
            } else {
                crc <<= 1;
            }
        }
    }
    return crc;
}

static float dht20_clampf(float value, float min_v, float max_v)
{
    if (value < min_v) {
        return min_v;
    }
    if (value > max_v) {
        return max_v;
    }
    return value;
}

static fw_status_t dht20_validate_dev(const dht20_t *dev)
{
    if ((dev == 0) || (dev->io.i2c_write == 0) || (dev->io.i2c_read == 0) ||
        (dev->io.delay_ms == 0) || (dev->io.get_time_ms == 0)) {
        return FW_STATUS_ERR_INVALID_ARG;
    }
    return FW_STATUS_OK;
}

static fw_status_t dht20_write(const dht20_t *dev, const uint8_t *tx, size_t tx_len)
{
    return dev->io.i2c_write(dev->io.user_ctx, dev->i2c_addr, tx, tx_len, dev->i2c_timeout_ms);
}

static fw_status_t dht20_read_raw(const dht20_t *dev, uint8_t *rx, size_t rx_len)
{
    return dev->io.i2c_read(dev->io.user_ctx, dev->i2c_addr, rx, rx_len, dev->i2c_timeout_ms);
}

static fw_status_t dht20_read_status(const dht20_t *dev, uint8_t *status)
{
    fw_status_t ret = dht20_write(dev, (const uint8_t[]){DHT20_CMD_STATUS}, 1);
    if (ret != FW_STATUS_OK) {
        return ret;
    }
    return dht20_read_raw(dev, status, 1);
}

static fw_status_t dht20_parse_sample(const dht20_t *dev,
                                      const uint8_t raw[DHT20_DATA_LEN],
                                      dht20_sample_t *sample)
{
    uint32_t humidity_raw;
    uint32_t temperature_raw;

    if ((raw[0] & DHT20_STATUS_BUSY_MASK) != 0U) {
        return FW_STATUS_ERR_INVALID_STATE;
    }

    if (dht20_crc8(raw, DHT20_DATA_LEN - 1U) != raw[DHT20_DATA_LEN - 1U]) {
        return FW_STATUS_ERR_CRC;
    }

    humidity_raw = ((uint32_t)raw[1] << 12) | ((uint32_t)raw[2] << 4) | ((uint32_t)raw[3] >> 4);
    temperature_raw = (((uint32_t)raw[3] & 0x0FU) << 16) | ((uint32_t)raw[4] << 8) | raw[5];

    sample->timestamp_us = ((uint64_t)dev->io.get_time_ms(dev->io.user_ctx)) * 1000ULL;
    sample->humidity_raw = humidity_raw;
    sample->temperature_raw = temperature_raw;
    sample->humidity_rh = ((float)humidity_raw * 100.0f) / 1048576.0f;
    sample->temperature_c = ((float)temperature_raw * 200.0f) / 1048576.0f - 50.0f;

    return FW_STATUS_OK;
}

fw_status_t dht20_soft_reset(const dht20_t *dev)
{
    fw_status_t ret;

    ret = dht20_validate_dev(dev);
    if (ret != FW_STATUS_OK) {
        return ret;
    }

    ret = dht20_write(dev, (const uint8_t[]){DHT20_CMD_SOFT_RESET}, 1);
    if (ret != FW_STATUS_OK) {
        return ret;
    }

    dev->io.delay_ms(dev->io.user_ctx, DHT20_SOFT_RESET_DELAY_MS);
    return FW_STATUS_OK;
}

fw_status_t dht20_init(dht20_t *dev, const dht20_io_t *io, uint8_t i2c_addr, uint32_t i2c_timeout_ms)
{
    fw_status_t ret;
    uint8_t status = 0;

    if ((dev == 0) || (io == 0) || (io->i2c_write == 0) || (io->i2c_read == 0) ||
        (io->delay_ms == 0) || (io->get_time_ms == 0)) {
        return FW_STATUS_ERR_INVALID_ARG;
    }

    dev->io = *io;
    dev->i2c_addr = i2c_addr;
    dev->i2c_timeout_ms = i2c_timeout_ms;

    dev->io.delay_ms(dev->io.user_ctx, DHT20_POWER_ON_DELAY_MS);

    ret = dht20_soft_reset(dev);
    if (ret != FW_STATUS_OK) {
        return ret;
    }

    ret = dht20_read_status(dev, &status);
    if (ret != FW_STATUS_OK) {
        return ret;
    }

    if ((status & DHT20_STATUS_CAL_MASK) == 0U) {
        const uint8_t init_cmd[] = {DHT20_CMD_INIT, DHT20_ARG_INIT_1, DHT20_ARG_INIT_2};
        ret = dht20_write(dev, init_cmd, sizeof(init_cmd));
        if (ret != FW_STATUS_OK) {
            return ret;
        }
        dev->io.delay_ms(dev->io.user_ctx, DHT20_STATUS_READY_DELAY_MS);
    }

    return FW_STATUS_OK;
}

fw_status_t dht20_start_measurement(const dht20_t *dev)
{
    fw_status_t ret;
    const uint8_t trigger_cmd[] = {DHT20_CMD_TRIGGER, DHT20_ARG_TRIGGER_1, DHT20_ARG_TRIGGER_2};

    ret = dht20_validate_dev(dev);
    if (ret != FW_STATUS_OK) {
        return ret;
    }

    return dht20_write(dev, trigger_cmd, sizeof(trigger_cmd));
}

fw_status_t dht20_read_measurement(const dht20_t *dev, dht20_sample_t *sample)
{
    fw_status_t ret;
    uint8_t raw[DHT20_DATA_LEN] = {0};

    ret = dht20_validate_dev(dev);
    if ((ret != FW_STATUS_OK) || (sample == 0)) {
        return FW_STATUS_ERR_INVALID_ARG;
    }

    ret = dht20_read_raw(dev, raw, sizeof(raw));
    if (ret != FW_STATUS_OK) {
        return ret;
    }

    return dht20_parse_sample(dev, raw, sample);
}

fw_status_t dht20_read_measurement_wait(const dht20_t *dev,
                                        dht20_sample_t *sample,
                                        uint32_t timeout_ms,
                                        uint32_t poll_interval_ms)
{
    uint32_t start_ms;

    if ((dht20_validate_dev(dev) != FW_STATUS_OK) || (sample == 0)) {
        return FW_STATUS_ERR_INVALID_ARG;
    }

    start_ms = dev->io.get_time_ms(dev->io.user_ctx);
    if (poll_interval_ms == 0U) {
        poll_interval_ms = 1U;
    }

    while (1) {
        fw_status_t err = dht20_read_measurement(dev, sample);
        uint32_t now_ms;
        uint32_t elapsed;

        if (err == FW_STATUS_OK) {
            return FW_STATUS_OK;
        }
        if (err != FW_STATUS_ERR_INVALID_STATE) {
            return err;
        }

        now_ms = dev->io.get_time_ms(dev->io.user_ctx);
        elapsed = now_ms - start_ms;
        if (elapsed >= timeout_ms) {
            return FW_STATUS_ERR_TIMEOUT;
        }

        dev->io.delay_ms(dev->io.user_ctx, poll_interval_ms);
    }
}

fw_status_t dht20_read_oneshot(const dht20_t *dev,
                               dht20_sample_t *sample,
                               uint32_t timeout_ms,
                               uint32_t poll_interval_ms)
{
    fw_status_t ret = dht20_start_measurement(dev);
    if (ret != FW_STATUS_OK) {
        return ret;
    }
    return dht20_read_measurement_wait(dev, sample, timeout_ms, poll_interval_ms);
}

fw_status_t dht20_read(const dht20_t *dev, dht20_sample_t *sample, uint32_t conversion_wait_ms)
{
    fw_status_t ret = dht20_start_measurement(dev);
    if (ret != FW_STATUS_OK) {
        return ret;
    }

    if (conversion_wait_ms > 0U) {
        dev->io.delay_ms(dev->io.user_ctx, conversion_wait_ms);
    }

    return dht20_read_measurement(dev, sample);
}

fw_status_t dht20_sample_apply_offset(dht20_sample_t *sample,
                                      float temperature_offset_c,
                                      float humidity_offset_rh)
{
    if (sample == 0) {
        return FW_STATUS_ERR_INVALID_ARG;
    }

    sample->temperature_c += temperature_offset_c;
    sample->humidity_rh = dht20_clampf(sample->humidity_rh + humidity_offset_rh, 0.0f, 100.0f);
    return FW_STATUS_OK;
}

fw_status_t dht20_filter_init(dht20_filter_t *filter, float alpha)
{
    if ((filter == 0) || (!isfinite(alpha)) || (alpha <= 0.0f) || (alpha > 1.0f)) {
        return FW_STATUS_ERR_INVALID_ARG;
    }

    filter->initialized = false;
    filter->alpha = alpha;
    filter->humidity_rh = 0.0f;
    filter->temperature_c = 0.0f;
    return FW_STATUS_OK;
}

void dht20_filter_reset(dht20_filter_t *filter)
{
    if (filter == 0) {
        return;
    }
    filter->initialized = false;
}

fw_status_t dht20_filter_apply(dht20_filter_t *filter,
                               const dht20_sample_t *input,
                               dht20_sample_t *output)
{
    if ((filter == 0) || (input == 0) || (output == 0)) {
        return FW_STATUS_ERR_INVALID_ARG;
    }

    if ((filter->alpha <= 0.0f) || (filter->alpha > 1.0f)) {
        return FW_STATUS_ERR_INVALID_STATE;
    }

    *output = *input;

    if (!filter->initialized) {
        filter->temperature_c = input->temperature_c;
        filter->humidity_rh = input->humidity_rh;
        filter->initialized = true;
    } else {
        float one_minus_alpha = 1.0f - filter->alpha;
        filter->temperature_c = (filter->alpha * input->temperature_c) + (one_minus_alpha * filter->temperature_c);
        filter->humidity_rh = (filter->alpha * input->humidity_rh) + (one_minus_alpha * filter->humidity_rh);
    }

    output->temperature_c = filter->temperature_c;
    output->humidity_rh = dht20_clampf(filter->humidity_rh, 0.0f, 100.0f);
    return FW_STATUS_OK;
}
