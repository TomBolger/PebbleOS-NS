/* SPDX-FileCopyrightText: 2026 Core Devices LLC */
/* SPDX-License-Identifier: Apache-2.0 */

#include <pbl/util/math.h>
#include <pbl/util/size.h>

#include <apps/system/notifications_round_path.h>
#include <pbl_test.h>

// Gabbro and Chalk
static const int16_t s_radii[] = {130, 90};

static int16_t prv_rim(int16_t radius, int16_t dy) {
  return radius - integer_sqrt((int64_t)radius * radius - (int64_t)dy * dy);
}

static int16_t prv_x(int16_t radius, int16_t dy) {
  return notifications_round_path_x(radius, dy);
}

PBL_TEST(notifications_round_path, follows_the_rim_in_the_middle) {
  for (unsigned i = 0; i < PBL_ARRAY_SIZE(s_radii); i++) {
    const int16_t r = s_radii[i];
    for (int16_t dy = 0; dy <= r / 2; dy++) {
      pbl_test_assert_eq(prv_x(r, dy), prv_rim(r, dy));
    }
  }
}

PBL_TEST(notifications_round_path, same_above_and_below) {
  for (unsigned i = 0; i < PBL_ARRAY_SIZE(s_radii); i++) {
    const int16_t r = s_radii[i];
    for (int16_t dy = 0; dy <= 3 * r; dy++) {
      pbl_test_assert_eq(prv_x(r, -dy), prv_x(r, dy));
    }
  }
}

PBL_TEST(notifications_round_path, leaves_the_rim_gently) {
  for (unsigned i = 0; i < PBL_ARRAY_SIZE(s_radii); i++) {
    const int16_t r = s_radii[i];
    for (int16_t dy = 0; dy < r; dy++) {
      // Never outside the rim, give or take rounding, so never thrown sideways where it turns
      // vertical.
      pbl_test_assert(prv_x(r, dy) <= prv_rim(r, dy) + 1);
    }
    // Still on screen where the rim meets the top and bottom, and goes on past them.
    pbl_test_assert(prv_x(r, r) < r * 3 / 4);
    pbl_test_assert(prv_x(r, 2 * r) > prv_x(r, r) + r / 2);
  }
}

PBL_TEST(notifications_round_path, smooth) {
  for (unsigned i = 0; i < PBL_ARRAY_SIZE(s_radii); i++) {
    const int16_t r = s_radii[i];
    const int16_t step = 8;
    for (int16_t dy = step; dy <= 3 * r; dy++) {
      const int16_t before = prv_x(r, dy) - prv_x(r, dy - step);
      const int16_t after = prv_x(r, dy + step) - prv_x(r, dy);
      // Moves outwards, mostly up or down: at most 0.9 px across per px along.
      pbl_test_assert(before >= 0);
      pbl_test_assert(after <= step);
      // No kink anywhere, the join included: the slope changes only a little over a few px, and
      // only up, give or take rounding.
      pbl_test_assert(after - before >= -1);
      pbl_test_assert(after - before <= 3);
    }
  }
}
