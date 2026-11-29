/* SPDX-FileCopyrightText: 2026 Core Devices LLC */
/* SPDX-License-Identifier: Apache-2.0 */

#include <apps/system/notifications_banner.h>
#include <clar.h>

// Gabbro: 260 px display; a row is 24 + 14 + 8 = 46 px at the default text size.
#define DISPLAY 260
#define CELL    46
#define HEADER  26
#define RADIUS  140

//! The row resting in the middle of the screen is the third; the second starts one row above.
static int16_t prv_second_row_top(void) {
  return DISPLAY / 2 - CELL / 2 - CELL;
}

void test_notifications_banner__first_notification_lands_in_second_position(void) {
  cl_assert_equal_i(notifications_banner_height(DISPLAY, CELL, 0), prv_second_row_top());
  cl_assert_equal_i(prv_second_row_top(), 61);
}

void test_notifications_banner__header_takes_room_from_the_banner(void) {
  const int16_t height = notifications_banner_height(DISPLAY, CELL, HEADER);
  cl_assert_equal_i(height + HEADER, prv_second_row_top());
}

void test_notifications_banner__never_smaller_than_the_minimum(void) {
  cl_assert_equal_i(notifications_banner_height(DISPLAY, CELL, 2 * CELL),
                    NOTIFICATIONS_BANNER_MIN_HEIGHT);
  cl_assert_equal_i(notifications_banner_height(DISPLAY, CELL, 1000),
                    NOTIFICATIONS_BANNER_MIN_HEIGHT);
}

void test_notifications_banner__follows_the_row_height(void) {
  // Larger text makes taller rows, which moves the second position up
  const int16_t small = notifications_banner_height(DISPLAY, 40, 0);
  const int16_t large = notifications_banner_height(DISPLAY, 60, 0);
  cl_assert(small > large);
  cl_assert_equal_i(small, 130 - 20 - 40);
  cl_assert_equal_i(large, 130 - 30 - 60);
}

void test_notifications_banner__circle_is_a_cap_hanging_from_above(void) {
  const int16_t height = notifications_banner_height(DISPLAY, CELL, 0);
  const int16_t center_y = notifications_banner_center_y(height, RADIUS);
  cl_assert(center_y < 0);
  // The circle's lowest point is the banner's bottom edge
  cl_assert_equal_i(center_y + RADIUS, height);
}
