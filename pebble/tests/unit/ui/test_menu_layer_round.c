/* SPDX-FileCopyrightText: 2026 Core Devices LLC */
/* SPDX-License-Identifier: Apache-2.0 */

#include <pbl/util/math.h>
#include <pbl/util/size.h>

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

// 10 rows of ROW_H in a 260 px frame
#define CONTENT_H (10 * ROW_H)
#define SPACE     (130 - ROW_H - ROW_H / 2)

static int16_t prv_rest(int16_t row, int16_t space) {
  return menu_round_rest_offset(260, CONTENT_H, row * ROW_H, ROW_H, space, space);
}

//! \a point is inside \a shape, \a margin clear of its edge
static bool prv_inside_shape(const MenuRoundShape *shape, GPoint point, int32_t margin) {
  const GRect *box = &shape->box;
  const int32_t r = shape->radius;
  const int32_t cy = PBL_CLAMP(point.y, box->origin.y + r, grect_get_max_y(box) - r);
  const int32_t cx = PBL_CLAMP(point.x, box->origin.x + r, grect_get_max_x(box) - r);
  return prv_distance(point.x - cx, point.y - cy) + margin <= r;
}

PBL_TEST(menu_layer_round, row_end_in_the_middle) {
  const GRect row = GRect(0, 104, 260, ROW_H);
  pbl_test_assert_eq(menu_round_row_end_x(DISPLAY, row, 130, 130, MENU_ROUND_PILL_END_GAP),
                     260 - MENU_ROUND_PILL_BEZEL_MARGIN - MENU_ROUND_PILL_END_GAP);
  // A span off the middle of the pill ends further in, inside its round end
  pbl_test_assert(menu_round_row_end_x(DISPLAY, row, 120, 140, MENU_ROUND_PILL_END_GAP) <
                  menu_round_row_end_x(DISPLAY, row, 130, 130, MENU_ROUND_PILL_END_GAP));
}

//! Right-aligned icons, such as radio buttons, follow the curve of the bezel: every row's is as far
//! from it, give or take the round end of a tall pill, and stays inside the end of the pill of a
//! row the selection rests on
PBL_TEST(menu_layer_round, icons_follow_the_bezel_inside_the_pill) {
  const int16_t heights[] = {44, 52, 60, 68};
  const int16_t icon_sizes[] = {14, 18, 22};
  for (unsigned h = 0; h < PBL_ARRAY_SIZE(heights); h++) {
    const int16_t row_h = heights[h];
    for (unsigned i = 0; i < PBL_ARRAY_SIZE(icon_sizes); i++) {
      const int16_t size = icon_sizes[i];
      const int16_t half = size / 2;
      int32_t middle_from_bezel = 0;
      int16_t middle_x = 0;
      // The selection rests at most a row from the middle
      for (int16_t row = 0; row <= 1; row++) {
        for (int16_t side = -1; side <= 1; side += 2) {
          const int16_t top = 130 - (row_h / 2) + (side * row * row_h);
          const int16_t center_y = top + (row_h / 2);
          const GRect frame = GRect(0, top, 260, row_h);
          const int16_t end_x =
              menu_round_row_end_x(DISPLAY, frame, center_y, center_y, MENU_ROUND_PILL_END_GAP);
          const int16_t center_x = end_x - half;
          const int32_t from_bezel = 130 - prv_distance(center_x - 130, center_y - 130);
          if (row == 0) {
            middle_from_bezel = from_bezel;
            middle_x = end_x;
          } else {
            // Further in than the middle row's, about as far from the bezel: a little further in a
            // tall row, whose pill has rounder ends
            pbl_test_assert(end_x < middle_x);
            pbl_test_assert(PBL_ABS(from_bezel - middle_from_bezel) <= ((row_h <= 52) ? 2 : 5));
          }
          MenuRoundShape pill;
          pbl_test_assert(menu_round_pill(DISPLAY, BOUNDS, frame, row_h, 0, &pill));
          // The icon's box, corners and all, keeps clear of the pill's end
          const GPoint corners[] = {
            GPoint(end_x, center_y - half),
            GPoint(end_x, center_y + half),
            GPoint(end_x, center_y),
          };
          for (unsigned c = 0; c < PBL_ARRAY_SIZE(corners); c++) {
            pbl_test_assert(prv_inside_shape(&pill, corners[c], 1));
          }
          pbl_test_assert(
              prv_inside_shape(&pill, GPoint(end_x, center_y), MENU_ROUND_PILL_END_GAP - 1));
        }
      }
    }
  }
}

//! Right-aligned text keeps its whole line inside the end of the pill, the line off its middle
PBL_TEST(menu_layer_round, text_stays_inside_the_pill) {
  for (int16_t row_h = 60; row_h <= 72; row_h += 2) {
    for (int16_t row = -1; row <= 1; row++) {
      const int16_t top = 130 - (row_h / 2) + (row * row_h);
      const GRect frame = GRect(0, top, 260, row_h);
      MenuRoundShape pill;
      pbl_test_assert(menu_round_pill(DISPLAY, BOUNDS, frame, row_h, 0, &pill));
      // A value on the title's line, over a subtitle: the top of 42 px of lines centred in the row
      const int16_t line_top = top + ((row_h - 42) / 2);
      const int16_t line_bottom = line_top + 19;
      const int16_t end_x =
          menu_round_row_end_x(DISPLAY, frame, line_top, line_bottom, MENU_ROUND_PILL_END_GAP);
      pbl_test_assert(
          prv_inside_shape(&pill, GPoint(end_x, line_top), MENU_ROUND_PILL_END_GAP - 1));
      pbl_test_assert(
          prv_inside_shape(&pill, GPoint(end_x, line_bottom), MENU_ROUND_PILL_END_GAP - 1));
      // ... further in than a line in the middle
      pbl_test_assert(end_x < menu_round_row_end_x(DISPLAY, frame, top + (row_h / 2),
                                                   top + (row_h / 2), MENU_ROUND_PILL_END_GAP));
    }
  }
}

PBL_TEST(menu_layer_round, end_space) {
  pbl_test_assert_eq(menu_round_end_space(260, ROW_H, ROW_H), SPACE);
  // A header tall enough to put the next row in the middle needs no space
  pbl_test_assert_eq(menu_round_end_space(260, 130 - ROW_H / 2, ROW_H), 0);
  pbl_test_assert_eq(menu_round_end_space(260, 200, ROW_H), 0);
}

//! Rows keep one height whatever is selected, as many fitting as on a stock round menu
PBL_TEST(menu_layer_round, row_height_fits_five_rows) {
  pbl_test_assert_eq(menu_round_row_height(260, 68, 32, 0), 52);
  pbl_test_assert(MENU_ROUND_VISIBLE_ROWS * menu_round_row_height(244, 84, 24, 0) <= 244);
  // A row shorter than that keeps its height
  pbl_test_assert_eq(menu_round_row_height(260, 40, 30, 0), 40);
  // A card, taller than that even unselected, keeps its height selected
  pbl_test_assert_eq(menu_round_row_height(260, 120, 100, 0), 120);
  pbl_test_assert_eq(menu_round_row_height(260, 120, 120, 0), 120);
  // So does a page, taller than half the frame selected
  pbl_test_assert_eq(menu_round_row_height(260, 260, 0, 0), 260);
}

PBL_TEST(menu_layer_round, row_height_with_a_subtitle) {
  // A list whose rows show a subtitle adds its line to the height of a single line, so the title
  // and subtitle keep the padding a single line has
  pbl_test_assert_eq(menu_round_row_height(260, 68, 32, 18), 52 + 18);
  pbl_test_assert_eq(menu_round_row_height(228, 68, 32, 18), 45 + 18);
  // Rows shorter than fit grow by the line too
  pbl_test_assert_eq(menu_round_row_height(260, 40, 30, 18), 40 + 18);
  // Cards and pages keep their height
  pbl_test_assert_eq(menu_round_row_height(260, 120, 100, 18), 120);
  pbl_test_assert_eq(menu_round_row_height(260, 260, 0, 18), 260);
}

PBL_TEST(menu_layer_round, rest_offset_centres_the_middle) {
  pbl_test_assert_eq(prv_rest(4, SPACE), 130 - 4 * ROW_H - ROW_H / 2);
}

PBL_TEST(menu_layer_round, rest_offset_stops_at_the_ends) {
  pbl_test_assert_eq(prv_rest(0, 0), 0);
  pbl_test_assert_eq(prv_rest(1, 0), 0);
  pbl_test_assert_eq(prv_rest(9, 0), 260 - CONTENT_H);
}

PBL_TEST(menu_layer_round, rest_offset_near_the_middle) {
  // The first row rests with the second one in the middle...
  const int16_t first = prv_rest(0, SPACE);
  pbl_test_assert_eq(first + ROW_H + ROW_H / 2, 130);
  // ... where the second one rests too, so moving between them doesn't move the list
  pbl_test_assert_eq(prv_rest(1, SPACE), first);
  // Likewise at the bottom
  const int16_t last = prv_rest(9, SPACE);
  pbl_test_assert_eq(last + 8 * ROW_H + ROW_H / 2, 130);
  pbl_test_assert_eq(prv_rest(8, SPACE), last);
  // Rows in between scroll a row at a time
  for (int16_t row = 2; row < 8; row++) {
    pbl_test_assert_eq(prv_rest(row, SPACE), first - (row - 1) * ROW_H);
  }
}

PBL_TEST(menu_layer_round, rest_offset_under_a_header) {
  const int16_t header_h = 130 - ROW_H / 2;
  const int16_t content_h = header_h + 9 * ROW_H;
  const int16_t top = menu_round_end_space(260, header_h, ROW_H);
  // The header at the top, and the row under it in the middle, rest without moving the list
  pbl_test_assert_eq(menu_round_rest_offset(260, content_h, 0, header_h, top, SPACE), 0);
  pbl_test_assert_eq(menu_round_rest_offset(260, content_h, header_h, ROW_H, top, SPACE), 0);
}

PBL_TEST(menu_layer_round, rest_offset_under_a_banner) {
  // A header as tall as the space past the top takes its place: the first row rests under it,
  // with the second one in the middle, and selecting the second one doesn't move the list
  const int16_t header_h = SPACE;
  const int16_t content_h = header_h + 10 * ROW_H;
  const int16_t top = menu_round_end_space(260, header_h + ROW_H, ROW_H);
  pbl_test_assert_eq(top, 0);
  pbl_test_assert_eq(menu_round_rest_offset(260, content_h, header_h, ROW_H, top, SPACE), 0);
  pbl_test_assert_eq(menu_round_rest_offset(260, content_h, header_h + ROW_H, ROW_H, top, SPACE),
                     0);
  // The third one scrolls a row to the middle
  pbl_test_assert_eq(
      menu_round_rest_offset(260, content_h, header_h + 2 * ROW_H, ROW_H, top, SPACE), -ROW_H);
}

PBL_TEST(menu_layer_round, rest_offset_centres_a_list_that_fits) {
  pbl_test_assert_eq(menu_round_rest_offset(260, 3 * ROW_H, ROW_H, ROW_H, 0, 0),
                     (260 - 3 * ROW_H) / 2);
  pbl_test_assert_eq(menu_round_rest_offset(260, 2 * ROW_H, 0, ROW_H, 40, 40),
                     (260 - 2 * ROW_H) / 2);
}

PBL_TEST(menu_layer_round, list_fits_up_to_filling_the_frame) {
  // Three rows and a row's space past either end fill the frame exactly: the list fits, and rests
  // in one place whatever is selected
  pbl_test_assert(menu_round_list_fits(260, 3 * ROW_H, SPACE, SPACE));
  for (int16_t row = 0; row < 3; row++) {
    pbl_test_assert_eq(menu_round_rest_offset(260, 3 * ROW_H, row * ROW_H, ROW_H, SPACE, SPACE),
                       SPACE);
  }
  // A pixel more and it scrolls between its ends
  pbl_test_assert(!menu_round_list_fits(260, 3 * ROW_H + 1, SPACE, SPACE));
  pbl_test_assert(menu_round_rest_offset(260, 3 * ROW_H + 1, 0, ROW_H, SPACE, SPACE) !=
                  menu_round_rest_offset(260, 3 * ROW_H + 1, 2 * ROW_H, ROW_H + 1, SPACE, SPACE));
  // A list without the space, stopping at its ends, fits as long as it is no taller than the frame
  pbl_test_assert(menu_round_list_fits(260, 260, 0, 0));
  pbl_test_assert(!menu_round_list_fits(260, 261, 0, 0));
}

PBL_TEST(menu_layer_round, list_wraps_only_when_longer_than_the_frame) {
  // Four and five rows of a round list fill the frame at most: they bounce
  pbl_test_assert(!menu_round_list_wraps(260, 4 * ROW_H));
  pbl_test_assert(!menu_round_list_wraps(260, 5 * ROW_H));
  // Content exactly as tall as the frame bounces, a pixel more goes round
  pbl_test_assert(!menu_round_list_wraps(260, 260));
  pbl_test_assert(menu_round_list_wraps(260, 261));
  pbl_test_assert(menu_round_list_wraps(260, 6 * ROW_H));
}

PBL_TEST(menu_layer_round, rest_offset_measures_from_the_selection) {
  // Content measured before the last row grew still ends the list at that row's bottom
  pbl_test_assert_eq(menu_round_rest_offset(260, CONTENT_H - 10, 9 * ROW_H, ROW_H, 0, 0),
                     260 - CONTENT_H);
}

#define FOCUSED_H 68
#define MAX_ROWS  12

//! Lays out \a count rows with \a selected selected, as a round list with the pill does: every
//! row at its focused height, whatever is selected. Fills \a screen_y with where each row starts
//! on screen and returns the content offset.
static int16_t prv_layout(uint16_t count, uint16_t selected, int16_t *screen_y) {
  const int16_t space = menu_round_end_space(260, FOCUSED_H, (count > 1) ? FOCUSED_H : 0);
  const int16_t offset =
      menu_round_rest_offset(260, count * FOCUSED_H, selected * FOCUSED_H, FOCUSED_H, space, space);
  for (uint16_t i = 0; i < count; i++) {
    screen_y[i] = offset + i * FOCUSED_H;
  }
  return offset;
}

static void prv_assert_still(uint16_t count, uint16_t from, uint16_t to) {
  int16_t before[MAX_ROWS];
  int16_t after[MAX_ROWS];
  prv_layout(count, from, before);
  prv_layout(count, to, after);
  for (uint16_t i = 0; i < count; i++) {
    pbl_test_assert_eq(before[i], after[i]);
  }
}

PBL_TEST(menu_layer_round, rows_stay_still_in_a_list_that_fits) {
  for (uint16_t count = 1; count <= 3; count++) {
    for (uint16_t row = 1; row < count; row++) {
      prv_assert_still(count, 0, row);
    }
  }
  // Centred
  int16_t y[MAX_ROWS];
  prv_layout(3, 0, y);
  pbl_test_assert_eq(y[0], (260 - 3 * FOCUSED_H) / 2);
}

PBL_TEST(menu_layer_round, rows_stay_still_at_the_ends) {
  prv_assert_still(10, 0, 1);
  prv_assert_still(10, 8, 9);
  // Past them, the selected row scrolls to the middle
  for (uint16_t row = 1; row <= 8; row++) {
    int16_t y[MAX_ROWS];
    prv_layout(10, row, y);
    pbl_test_assert_eq(y[row] + FOCUSED_H / 2, 130);
  }
}

//! Rows above the middle are spaced as the rows below it, wherever the list rests
PBL_TEST(menu_layer_round, rows_are_spaced_alike_above_and_below) {
  for (uint16_t selected = 0; selected < 10; selected++) {
    int16_t y[MAX_ROWS];
    prv_layout(10, selected, y);
    for (uint16_t i = 1; i < 10; i++) {
      pbl_test_assert_eq(y[i] - y[i - 1], FOCUSED_H);
    }
  }
}

//! Every step either leaves the list where it is, moving only the highlight, or scrolls the
//! newly selected row to the middle from a row that was there: never a part of a row
PBL_TEST(menu_layer_round, every_step_keeps_the_list_or_centres) {
  for (uint16_t count = 2; count <= MAX_ROWS; count++) {
    for (uint16_t row = 0; row + 1 < count; row++) {
      int16_t before[MAX_ROWS];
      int16_t after[MAX_ROWS];
      const int16_t from = prv_layout(count, row, before);
      const int16_t to = prv_layout(count, row + 1, after);
      if (from != to) {
        pbl_test_assert_eq(before[row] + FOCUSED_H / 2, 130);
        pbl_test_assert_eq(after[row + 1] + FOCUSED_H / 2, 130);
        pbl_test_assert_eq(from - to, FOCUSED_H);
      }
    }
  }
}

static const MenuRoundShape s_pill = {.box = {{4, 100}, {252, 62}}, .radius = 31};
static const MenuRoundShape s_circle = {.box = {{-221, -10}, {280, 280}}, .radius = 140};

PBL_TEST(menu_layer_round, morph_starts_and_ends_on_its_shapes) {
  const MenuRoundShape start = menu_round_morph(&s_pill, &s_circle, 0);
  pbl_test_assert(grect_equal(&start.box, &s_pill.box));
  pbl_test_assert_eq(start.radius, s_pill.radius);
  const MenuRoundShape end = menu_round_morph(&s_pill, &s_circle, 1000);
  pbl_test_assert(grect_equal(&end.box, &s_circle.box));
  pbl_test_assert_eq(end.radius, s_circle.radius);
}

//! Every step is a single pill or circle: corners as round as half the shorter side
PBL_TEST(menu_layer_round, morph_is_one_round_shape_every_step) {
  int16_t prev_left = s_pill.box.origin.x;
  for (int32_t progress = 0; progress <= 1000; progress += 50) {
    const MenuRoundShape shape = menu_round_morph(&s_pill, &s_circle, progress);
    pbl_test_assert_eq(shape.radius, PBL_MIN(shape.box.size.w, shape.box.size.h) / 2);
    // It moves left all the way
    pbl_test_assert(shape.box.origin.x <= prev_left);
    prev_left = shape.box.origin.x;
  }
}

PBL_TEST(menu_layer_round, morph_overshoot_keeps_the_size) {
  const MenuRoundShape past = menu_round_morph(&s_pill, &s_circle, 1100);
  pbl_test_assert_eq(past.box.size.w, s_circle.box.size.w);
  pbl_test_assert_eq(past.box.size.h, s_circle.box.size.h);
  pbl_test_assert_eq(past.radius, s_circle.radius);
  // ... and carries on left, past the circle
  pbl_test_assert(past.box.origin.x < s_circle.box.origin.x);
}

PBL_TEST(menu_layer_round, list_scroll) {
  // The selection walks down to the middle from two rows above it...
  pbl_test_assert_eq(menu_round_list_scroll(0, 8, 38, 2), 0);
  pbl_test_assert_eq(menu_round_list_scroll(2, 8, 38, 2), 0);
  // ... then the list scrolls a row at a time...
  pbl_test_assert_eq(menu_round_list_scroll(3, 8, 38, 2), 38);
  // ... and stops with the last row two below the middle
  pbl_test_assert_eq(menu_round_list_scroll(7, 8, 38, 2), 3 * 38);
  pbl_test_assert_eq(menu_round_list_scroll(5, 8, 38, 2), 3 * 38);
  // A short list never scrolls, up to five rows
  pbl_test_assert_eq(menu_round_list_scroll(2, 3, 38, 2), 0);
  pbl_test_assert_eq(menu_round_list_scroll(4, 5, 38, 2), 0);
}

// A banner: the cap of a circle hanging into the top of the display, as over the launcher's apps,
// with its icon and label
#define BANNER_RADIUS  140
#define BANNER_CAP     48
#define BANNER_CONTENT GRect(94, 15, 72, 24)

static MenuRoundBanner prv_banner(int16_t drop) {
  MenuRoundBanner banner;
  pbl_test_assert(
      menu_round_banner(DISPLAY, BANNER_RADIUS, 0, BANNER_CAP, BANNER_CONTENT, drop, &banner));
  return banner;
}

static bool prv_banner_shows(int16_t drop) {
  MenuRoundBanner banner;
  return menu_round_banner(DISPLAY, BANNER_RADIUS, 0, BANNER_CAP, BANNER_CONTENT, drop, &banner);
}

static bool prv_box_contains(const GRect *outer, const GRect *inner) {
  return (inner->origin.x >= outer->origin.x) && (inner->origin.y >= outer->origin.y) &&
         (grect_get_max_x(inner) <= grect_get_max_x(outer)) &&
         (grect_get_max_y(inner) <= grect_get_max_y(outer));
}

//! Every corner of \a box is inside the circle at \a x, \a y of \a r
static void prv_assert_box_in_circle(const GRect *box, int32_t x, int32_t y, int32_t r) {
  const int32_t xs[] = {box->origin.x, grect_get_max_x(box)};
  const int32_t ys[] = {box->origin.y, grect_get_max_y(box)};
  for (unsigned i = 0; i < 2; i++) {
    for (unsigned j = 0; j < 2; j++) {
      pbl_test_assert(prv_distance(xs[i] - x, ys[j] - y) <= r + 1);
    }
  }
}

PBL_TEST(menu_layer_round, banner_at_rest_hangs_from_the_top) {
  const MenuRoundBanner banner = prv_banner(0);
  pbl_test_assert_eq(banner.center.x, 130);
  // The circle's lowest point is the cap's bottom edge
  pbl_test_assert_eq(banner.center.y + BANNER_RADIUS, BANNER_CAP);
  pbl_test_assert(grect_equal(&banner.content, &BANNER_CONTENT));
  // All of the content shows
  pbl_test_assert(grect_equal(&banner.box, &BANNER_CONTENT));
}

PBL_TEST(menu_layer_round, banner_taken_up_goes_off_the_top) {
  for (int16_t drop = 0; drop > -BANNER_CAP; drop--) {
    const MenuRoundBanner banner = prv_banner(drop);
    pbl_test_assert_eq(banner.center.x, 130);
    pbl_test_assert_eq(banner.center.y, BANNER_CAP - BANNER_RADIUS + drop);
    pbl_test_assert_eq(banner.content.origin.x, BANNER_CONTENT.origin.x);
    pbl_test_assert_eq(banner.content.origin.y, BANNER_CONTENT.origin.y + drop);
    // All of it, as it goes
    pbl_test_assert(grect_equal(&banner.box, &banner.content));
  }
  pbl_test_assert(!prv_banner_shows(-BANNER_CAP));
  pbl_test_assert(!prv_banner_shows(-500));
}

PBL_TEST(menu_layer_round, banner_taken_down_turns_down_the_left_side) {
  int32_t last_distance = 130 + BANNER_RADIUS - BANNER_CAP;
  for (int16_t drop = 1; drop < 260; drop++) {
    const MenuRoundBanner banner = prv_banner(drop);
    // Counterclockwise, on the left of the middle and never below it
    pbl_test_assert(banner.center.x <= 130);
    pbl_test_assert(banner.center.y <= 130);
    // Sinking out of the display as it turns
    const int32_t distance = prv_distance(banner.center.x - 130, banner.center.y - 130);
    pbl_test_assert(distance >= last_distance - 1);
    last_distance = distance;
    // The content keeps where it is on the banner
    const GPoint content = grect_center_point(&banner.content);
    pbl_test_assert(PBL_ABS(prv_distance(content.x - banner.center.x, content.y - banner.center.y) -
                            (27 - (BANNER_CAP - BANNER_RADIUS))) <= 1);
    pbl_test_assert_eq(banner.content.size.w, BANNER_CONTENT.size.w);
    pbl_test_assert_eq(banner.content.size.h, BANNER_CONTENT.size.h);
    // What shows of it, of content that fits at rest, is inside the banner and the display
    pbl_test_assert(prv_box_contains(&banner.content, &banner.box));
    if (!grect_is_empty(&banner.box)) {
      prv_assert_box_in_circle(&banner.box, banner.center.x, banner.center.y, BANNER_RADIUS);
      prv_assert_box_in_circle(&banner.box, 130, 130, 130);
    }
  }
  // A quarter turn round: on the left, level with the middle
  const MenuRoundBanner last = prv_banner(259);
  pbl_test_assert(last.center.x < 0);
  pbl_test_assert(PBL_ABS(last.center.y - 130) <= 2);
}

PBL_TEST(menu_layer_round, banner_content_narrows_away) {
  // Less and less of it shows as the banner turns, until none does
  int32_t last_area = BANNER_CONTENT.size.w * BANNER_CONTENT.size.h;
  bool gone = false;
  for (int16_t drop = 1; drop < 260; drop++) {
    const MenuRoundBanner banner = prv_banner(drop);
    const int32_t area = banner.box.size.w * banner.box.size.h;
    // Give or take rounding to pixels
    pbl_test_assert(area <= last_area + 2 * (BANNER_CONTENT.size.w + BANNER_CONTENT.size.h));
    last_area = area;
    gone = gone || (area == 0);
  }
  pbl_test_assert(gone);
}

PBL_TEST(menu_layer_round, banner_content_too_large_shows_at_rest) {
  // Larger text spills past the cap at rest: it all shows there, and is cut down steadily from it
  const GRect large = GRect(60, 0, 140, 50);
  MenuRoundBanner banner;
  pbl_test_assert(menu_round_banner(DISPLAY, BANNER_RADIUS, 0, BANNER_CAP, large, 0, &banner));
  pbl_test_assert(grect_equal(&banner.box, &large));
  GRect last = banner.box;
  for (int16_t drop = 1; drop < 260; drop++) {
    pbl_test_assert(menu_round_banner(DISPLAY, BANNER_RADIUS, 0, BANNER_CAP, large, drop, &banner));
    pbl_test_assert(PBL_ABS(banner.box.size.w - last.size.w) <= 6);
    pbl_test_assert(PBL_ABS(banner.box.size.h - last.size.h) <= 3);
    last = banner.box;
  }
  pbl_test_assert(grect_is_empty(&last));
}

PBL_TEST(menu_layer_round, banner_of_a_list_resting_lower) {
  // A short list rests lower: its banner hangs down to its top, and is out of view as its top
  // reaches the bottom of the display
  MenuRoundBanner banner;
  const GRect content = GRect(94, 35, 72, 24);
  pbl_test_assert(menu_round_banner(DISPLAY, BANNER_RADIUS, 20, BANNER_CAP, content, 0, &banner));
  pbl_test_assert_eq(banner.center.y + BANNER_RADIUS, 20 + BANNER_CAP);
  pbl_test_assert(grect_equal(&banner.box, &content));
  pbl_test_assert(menu_round_banner(DISPLAY, BANNER_RADIUS, 20, BANNER_CAP, content, 235, &banner));
  pbl_test_assert(
      !menu_round_banner(DISPLAY, BANNER_RADIUS, 20, BANNER_CAP, content, 240, &banner));
  // Taken up, it goes off the top as the cap's edge does
  pbl_test_assert(menu_round_banner(DISPLAY, BANNER_RADIUS, 20, BANNER_CAP, content,
                                    1 - 20 - BANNER_CAP, &banner));
  pbl_test_assert(!menu_round_banner(DISPLAY, BANNER_RADIUS, 20, BANNER_CAP, content,
                                     -20 - BANNER_CAP, &banner));
}

PBL_TEST(menu_layer_round, banner_out_of_view_once_taken_the_display_down) {
  pbl_test_assert(prv_banner_shows(250));
  pbl_test_assert(!prv_banner_shows(260));
  pbl_test_assert(!prv_banner_shows(400));
  pbl_test_assert(!prv_banner_shows(INT16_MAX));
}

PBL_TEST(menu_layer_round, banner_moves_smoothly) {
  // A pixel of the list's travel never moves it more than a few, either way through rest
  MenuRoundBanner last = prv_banner(1 - BANNER_CAP);
  for (int16_t drop = 2 - BANNER_CAP; drop < 255; drop++) {
    const MenuRoundBanner banner = prv_banner(drop);
    pbl_test_assert(PBL_ABS(banner.center.x - last.center.x) <= 3);
    pbl_test_assert(PBL_ABS(banner.center.y - last.center.y) <= 3);
    pbl_test_assert(PBL_ABS(banner.content.origin.x - last.content.origin.x) <= 3);
    pbl_test_assert(PBL_ABS(banner.content.origin.y - last.content.origin.y) <= 3);
    last = banner;
  }
}
