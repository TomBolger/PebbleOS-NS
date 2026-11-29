/* SPDX-FileCopyrightText: 2026 Core Devices LLC */
/* SPDX-License-Identifier: Apache-2.0 */

#include <apps/system/notifications_banner.h>
#include <pbl_test.h>

// Gabbro: 260 px display; a row is 24 + 14 + 8 = 46 px at the default text size.
#define DISPLAY 260
#define CELL    46
#define HEADER  26
#define RADIUS  140

//! The row resting in the middle of the screen is the third; the second starts one row above.
static int16_t prv_second_row_top(void) {
  return DISPLAY / 2 - CELL / 2 - CELL;
}

PBL_TEST(notifications_banner, first_notification_lands_in_second_position) {
  pbl_test_assert_eq(notifications_banner_height(DISPLAY, CELL, 0), prv_second_row_top());
  pbl_test_assert_eq(prv_second_row_top(), 61);
}

PBL_TEST(notifications_banner, header_takes_room_from_the_banner) {
  const int16_t height = notifications_banner_height(DISPLAY, CELL, HEADER);
  pbl_test_assert_eq(height + HEADER, prv_second_row_top());
}

PBL_TEST(notifications_banner, never_smaller_than_the_minimum) {
  pbl_test_assert_eq(notifications_banner_height(DISPLAY, CELL, 2 * CELL),
                     NOTIFICATIONS_BANNER_MIN_HEIGHT);
  pbl_test_assert_eq(notifications_banner_height(DISPLAY, CELL, 1000),
                     NOTIFICATIONS_BANNER_MIN_HEIGHT);
}

PBL_TEST(notifications_banner, follows_the_row_height) {
  // Larger text makes taller rows, which moves the second position up
  const int16_t small = notifications_banner_height(DISPLAY, 40, 0);
  const int16_t large = notifications_banner_height(DISPLAY, 60, 0);
  pbl_test_assert(small > large);
  pbl_test_assert_eq(small, 130 - 20 - 40);
  pbl_test_assert_eq(large, 130 - 30 - 60);
}

PBL_TEST(notifications_banner, circle_is_a_cap_hanging_from_above) {
  const int16_t height = notifications_banner_height(DISPLAY, CELL, 0);
  const int16_t center_y = notifications_banner_center_y(height, RADIUS);
  pbl_test_assert(center_y < 0);
  // The circle's lowest point is the banner's bottom edge
  pbl_test_assert_eq(center_y + RADIUS, height);
}
