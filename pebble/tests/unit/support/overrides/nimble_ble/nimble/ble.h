/* SPDX-FileCopyrightText: 2026 Core Devices LLC */
/* SPDX-License-Identifier: Apache-2.0 */

#pragma once

#include <stdint.h>

//! What the link API takes of NimBLE, without NimBLE's configuration and OS headers
typedef struct {
  uint8_t type;
  uint8_t val[6];
} ble_addr_t;
