/*
 * SPDX-License-Identifier: 0BSD
 */

#pragma once

#include <stdint.h>

typedef int32_t fw_status_t;

#define FW_STATUS_OK (0)
#define FW_STATUS_ERR_INVALID_ARG (-1)
#define FW_STATUS_ERR_INVALID_STATE (-2)
#define FW_STATUS_ERR_TIMEOUT (-3)
#define FW_STATUS_ERR_IO (-4)
#define FW_STATUS_ERR_CRC (-5)
#define FW_STATUS_ERR_NO_MEM (-6)
