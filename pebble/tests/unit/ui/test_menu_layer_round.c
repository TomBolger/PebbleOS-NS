/* SPDX-FileCopyrightText: 2026 Core Devices LLC */
/* SPDX-License-Identifier: Apache-2.0 */

#include <pbl/util/math.h>

#include <pbl_test.h>
#include <pebble/applib/ui/menu_layer_round.h>

#define DISPLAY GSize(260, 260)
#define BOUNDS  GRect(0, 0, 260, 260)
#define ROW_H   52

static int32_t prv_distance(int32_t dx, int32_t dy) {
  return integer_sqrt((int64_t)dx * dx + (int64_t)dy * dy);
}

//! Both end circles of \a pill stay \a margin clear of the bezel
static void prv_assert_ends_inside(const MenuRoundShape *pill, int32_t left_margin) {
  const int32_t r = pill->radius;
  const int32_t top_y = pill->box.origin.y + r;
  const int32_t bottom_y = grect_get_max_y(&pill->box) - r;
  const int32_t left_x = pill->box.origin.x + r;
  const int32_t right_x = grect_get_max_x(&pill->box) - r;
  for (int32_t y = top_y; y <= bottom_y; y++) {
    pbl_test_assert(prv_distance(left_x - 130, y - 130) + r <=
                    130 - MENU_ROUND_PILL_BEZEL_MARGIN - left_margin);
    pbl_test_assert(prv_distance(right_x - 130, y - 130) + r <= 130 - MENU_ROUND_PILL_BEZEL_MARGIN);
  }
}

PBL_TEST(menu_layer_round, pill_in_the_middle_spans_the_display) {
  MenuRoundShape pill;
  pbl_test_assert(menu_round_pill(DISPLAY, BOUNDS, GRect(0, 104, 260, ROW_H), ROW_H, 0, &pill));
  pbl_test_assert_eq(pill.box.origin.y, 104 + MENU_ROUND_PILL_INSET_Y);
  pbl_test_assert_eq(pill.box.size.h, ROW_H - 2 * MENU_ROUND_PILL_INSET_Y);
  pbl_test_assert_eq(pill.radius, pill.box.size.h / 2);
  pbl_test_assert_eq(pill.box.origin.x, MENU_ROUND_PILL_BEZEL_MARGIN);
  pbl_test_assert_eq(grect_get_max_x(&pill.box), 260 - MENU_ROUND_PILL_BEZEL_MARGIN);
}

PBL_TEST(menu_layer_round, pill_follows_the_bezel) {
  for (int16_t y = 10; y < 200; y += 7) {
    MenuRoundShape pill;
    pbl_test_assert(menu_round_pill(DISPLAY, BOUNDS, GRect(0, y, 260, ROW_H), ROW_H, 0, &pill));
    prv_assert_ends_inside(&pill, 0);
    // Symmetric about the middle
    pbl_test_assert_eq(pill.box.origin.x, 260 - grect_get_max_x(&pill.box));
  }
}

PBL_TEST(menu_layer_round, pill_left_margin) {
  MenuRoundShape plain;
  MenuRoundShape inset;
  const GRect frame = GRect(0, 60, 260, ROW_H);
  pbl_test_assert(menu_round_pill(DISPLAY, BOUNDS, frame, ROW_H, 0, &plain));
  pbl_test_assert(menu_round_pill(DISPLAY, BOUNDS, frame, ROW_H, 7, &inset));
  pbl_test_assert(inset.box.origin.x > plain.box.origin.x);
  pbl_test_assert_eq(grect_get_max_x(&inset.box), grect_get_max_x(&plain.box));
  prv_assert_ends_inside(&inset, 7);
}

PBL_TEST(menu_layer_round, stretched_pill_keeps_its_radius) {
  MenuRoundShape pill;
  pbl_test_assert(menu_round_pill(DISPLAY, BOUNDS, GRect(0, 90, 260, 2 * ROW_H), ROW_H, 0, &pill));
  pbl_test_assert_eq(pill.radius, (ROW_H - 2 * MENU_ROUND_PILL_INSET_Y) / 2);
  pbl_test_assert_eq(pill.box.size.h, 2 * ROW_H - 2 * MENU_ROUND_PILL_INSET_Y);
  prv_assert_ends_inside(&pill, 0);
}

PBL_TEST(menu_layer_round, pill_stays_in_bounds) {
  MenuRoundShape pill;
  pbl_test_assert(
      menu_round_pill(DISPLAY, GRect(40, 0, 180, 260), GRect(0, 104, 260, ROW_H), ROW_H, 0, &pill));
  pbl_test_assert_eq(pill.box.origin.x, 40);
  pbl_test_assert_eq(grect_get_max_x(&pill.box), 220);
}

PBL_TEST(menu_layer_round, no_pill_without_room) {
  MenuRoundShape pill;
  pbl_test_assert(!menu_round_pill(DISPLAY, BOUNDS, GRect(0, 0, 260, 6), 6, 0, &pill));
}
