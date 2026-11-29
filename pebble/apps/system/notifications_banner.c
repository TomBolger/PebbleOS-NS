/* SPDX-FileCopyrightText: 2026 Core Devices LLC */
/* SPDX-License-Identifier: Apache-2.0 */

#include "notifications_banner.h"

int16_t notifications_banner_height(int16_t display_height, int16_t cell_height,
                                    int16_t leading_height) {
  const int16_t second_row_top = display_height / 2 - cell_height / 2 - cell_height;
  const int16_t height = second_row_top - leading_height;
  return (height > NOTIFICATIONS_BANNER_MIN_HEIGHT) ? height : NOTIFICATIONS_BANNER_MIN_HEIGHT;
}

int16_t notifications_banner_center_y(int16_t cap_height, int16_t radius) {
  return cap_height - radius;
}
