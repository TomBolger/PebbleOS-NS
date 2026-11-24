/* SPDX-FileCopyrightText: 2026 Core Devices LLC */
/* SPDX-License-Identifier: Apache-2.0 */

#include <pbl/util/math.h>
#include <pbl/util/trig.h>

#include <pbl_test.h>
#include <pebble/apps/system/timeline/list_layout.h>

#define HEIGHT 228
#define MARGIN 4

static const TimelineListGeometry s_centered = {
  .height = HEIGHT,
  .anchor_y = HEIGHT / 2,
  .margin = MARGIN,
  .align = TimelineListAlignAnchor,
};

static const TimelineListGeometry s_top = {
  .height = HEIGHT,
  .margin = MARGIN,
  .align = TimelineListAlignTop,
};

//! Pins anchored at their middle, as when the selected pin is centered
static TimelineListPin prv_pin(int16_t height) {
  return (TimelineListPin){.height = height, .anchor_y = height / 2};
}

static void prv_assert_stacked(const TimelineListPin *pins, int num_pins, const int16_t *tops) {
  for (int i = 1; i < num_pins; i++) {
    pbl_test_assert_eq(tops[i], tops[i - 1] + pins[i - 1].height);
  }
}

PBL_TEST(timeline_list_layout, selected_rests_on_anchor) {
  const TimelineListPin pins[] = {prv_pin(30), prv_pin(60), prv_pin(30)};
  int16_t tops[3];
  timeline_list_layout(&s_centered, pins, 3, 1, tops);
  pbl_test_assert_eq(tops[1], HEIGHT / 2 - 30);
  prv_assert_stacked(pins, 3, tops);
}

PBL_TEST(timeline_list_layout, anchor_inside_pin) {
  const TimelineListPin pins[] = {prv_pin(40), {.height = 70, .anchor_y = 25}, prv_pin(40)};
  int16_t tops[3];
  timeline_list_layout(&s_centered, pins, 3, 1, tops);
  pbl_test_assert_eq(tops[1] + 25, HEIGHT / 2);
  prv_assert_stacked(pins, 3, tops);
}

PBL_TEST(timeline_list_layout, top) {
  const TimelineListPin pins[] = {prv_pin(30), prv_pin(60), prv_pin(30)};
  int16_t tops[3];
  // The first pin rests on the margin, whichever is selected
  timeline_list_layout(&s_top, pins, 3, 1, tops);
  pbl_test_assert_eq(tops[0], MARGIN);
  prv_assert_stacked(pins, 3, tops);
  timeline_list_layout(&s_top, pins, 2, 0, tops);
  pbl_test_assert_eq(tops[0], MARGIN);
  // Space can be kept above the top pin
  TimelineListGeometry geometry = s_top;
  geometry.top_space = 20;
  timeline_list_layout(&geometry, pins, 3, 1, tops);
  pbl_test_assert_eq(tops[0], MARGIN + 20);
}

PBL_TEST(timeline_list_layout, tall_selected_pushes_neighbours_off) {
  const TimelineListPin pins[] = {prv_pin(30), prv_pin(HEIGHT + 40), prv_pin(30)};
  int16_t tops[3];
  timeline_list_layout(&s_centered, pins, 3, 1, tops);
  // The selected pin shows from its top, its neighbours are off screen
  pbl_test_assert_eq(tops[1], MARGIN);
  pbl_test_assert(tops[0] + pins[0].height <= MARGIN);
  pbl_test_assert(tops[2] >= HEIGHT);
  prv_assert_stacked(pins, 3, tops);
}

PBL_TEST(timeline_list_layout, page_bottom) {
  const TimelineListPin pins[] = {prv_pin(30), prv_pin(HEIGHT), prv_pin(40)};
  // The page ends above the next pin, so that pin stays on screen
  pbl_test_assert_eq(timeline_list_page_bottom(&s_top, pins, 3, 1, 34, 60), HEIGHT - MARGIN - 40);
  // Unless that leaves the page too short
  pbl_test_assert_eq(timeline_list_page_bottom(&s_top, pins, 3, 1, 34, 160), HEIGHT - MARGIN);
  // Nothing after the selected pin: the page goes down to the margin
  pbl_test_assert_eq(timeline_list_page_bottom(&s_top, pins, 2, 1, 34, 60), HEIGHT - MARGIN);
}

PBL_TEST(timeline_list_layout, max_scroll) {
  // Text that fits on a page does not scroll
  pbl_test_assert_eq(timeline_list_max_scroll(100, 120), 0);
  pbl_test_assert_eq(timeline_list_max_scroll(120, 120), 0);
  // One line past the page is a whole page more, so that pages line up with the page frame
  pbl_test_assert_eq(timeline_list_max_scroll(121, 120), 120);
  pbl_test_assert_eq(timeline_list_max_scroll(240, 120), 120);
  pbl_test_assert_eq(timeline_list_max_scroll(241, 120), 240);
}

PBL_TEST(timeline_list_layout, stack_around_run) {
  const TimelineListPin pins[] = {prv_pin(10), prv_pin(20), prv_pin(30), prv_pin(40), prv_pin(50)};
  int16_t tops[5] = {0, 0, 100, 130, 0};
  timeline_list_stack(pins, 5, 2, 3, tops);
  pbl_test_assert_eq(tops[1], 80);
  pbl_test_assert_eq(tops[0], 70);
  pbl_test_assert_eq(tops[4], 170);
}

PBL_TEST(timeline_list_layout, round_edge_inset) {
  // The middle row reaches the sides, the top and bottom rows are a point in the middle
  pbl_test_assert_eq(timeline_list_round_edge_inset(130, 0), 0);
  pbl_test_assert_eq(timeline_list_round_edge_inset(130, 130), 130);
  pbl_test_assert_eq(timeline_list_round_edge_inset(130, -200), 130);
  // 3-4-5 triangle: 50 rows up, the edge is 120 from the middle
  pbl_test_assert_eq(timeline_list_round_edge_inset(130, -50), 10);
}

//! A round display 260 wide with a circle of radius 140 reaching 60 into it from the right, as
//! the notification banner hangs off the top
static const TimelineListArc s_arc = {
  .display_radius = 130,
  .text_inset = 8,
  .min_inset = 13,
  .center_inset = -81,
  .radius = 140,
  .gap = 13,
};

//! Width of text that starts at the minimum inset and ends the gap away from the circle's middle
#define WIDEST_TEXT (260 - 13 - 60 - 13)

PBL_TEST(timeline_list_layout, arc_depth) {
  // Deepest on rows spanning the middle, or touching it
  pbl_test_assert_eq(timeline_list_arc_depth(&s_arc, 100, 160), 60);
  pbl_test_assert_eq(timeline_list_arc_depth(&s_arc, 130, 130), 60);
  pbl_test_assert_eq(timeline_list_arc_depth(&s_arc, 0, 130), 60);
  // Shallower away from the middle, alike above and below: 60 rows away, the circle is
  // sqrt(140^2 - 60^2) = 126 wide
  pbl_test_assert_eq(timeline_list_arc_depth(&s_arc, 10, 70), 46);
  pbl_test_assert_eq(timeline_list_arc_depth(&s_arc, 190, 250), 46);
  // Rows the circle misses are not reached
  pbl_test_assert(timeline_list_arc_depth(&s_arc, -40, -20) <= 0);
  pbl_test_assert(timeline_list_arc_depth(&s_arc, 300, 320) <= 0);
}

PBL_TEST(timeline_list_layout, arc_edge_inset) {
  // Where the display is widest, text keeps the minimum inset
  pbl_test_assert_eq(timeline_list_arc_edge_inset(&s_arc, 110, 140), 13);
  // Away from the middle, it starts inside the display where the rows are narrowest: 90 rows up,
  // the display inset by 8 is sqrt(122^2 - 90^2) = 82 wide, so its edge is 8 + 122 - 82 in
  pbl_test_assert_eq(timeline_list_arc_edge_inset(&s_arc, 40, 60), 48);
  pbl_test_assert_eq(timeline_list_arc_edge_inset(&s_arc, 200, 220), 48);
  // Off the display it goes to the middle, as the edge does
  pbl_test_assert_eq(timeline_list_arc_edge_inset(&s_arc, -40, -20), 130);
}

PBL_TEST(timeline_list_layout, arc_text_width) {
  // Beside the circle's middle, text ends the gap before it
  pbl_test_assert_eq(timeline_list_arc_text_width(&s_arc, 110, 140, 100, 150), WIDEST_TEXT);
  // Above the circle, it goes on to the display's edge on the other side: 110 rows up, the
  // display inset by 8 is sqrt(122^2 - 110^2) = 52 wide, so its edges are 8 + 122 - 52 in
  pbl_test_assert_eq(timeline_list_arc_text_width(&s_arc, 20, 40, 10, 40), 260 - 2 * 78);
  // Text reaching down beside the circle's middle ends before it, wherever its head is
  pbl_test_assert_eq(timeline_list_arc_text_width(&s_arc, 40, 60, 40, 200), 260 - 48 - 73);
}

PBL_TEST(timeline_list_layout, arc_text_inset) {
  // Text rests at the edge inset across its head
  pbl_test_assert_eq(timeline_list_arc_text_inset(&s_arc, 110, 140, 100, 150, WIDEST_TEXT), 13);
  const int16_t width = timeline_list_arc_text_width(&s_arc, 40, 60, 40, 70);
  pbl_test_assert_eq(timeline_list_arc_text_inset(&s_arc, 40, 60, 40, 70, width), 48);
  // Text laid out in the middle keeps where it starts while any of it is beside the circle's
  // middle, even with its head up where the display is narrower
  pbl_test_assert_eq(timeline_list_arc_text_inset(&s_arc, 40, 60, 40, 150, WIDEST_TEXT), 13);
  // Moving away, it follows the display's edge as far as the circle allows
  const int16_t inset = timeline_list_arc_text_inset(&s_arc, 40, 60, 40, 80, WIDEST_TEXT);
  pbl_test_assert(inset > 13);
  pbl_test_assert(inset < 48);
  // Wherever it is, it never comes closer to the circle than the gap
  for (int16_t top = -60; top <= 260; top += 5) {
    for (int16_t w = 40; w <= WIDEST_TEXT + 20; w += 20) {
      const int16_t bottom = top + 60;
      const int16_t start = timeline_list_arc_text_inset(&s_arc, top, top + 20, top, bottom, w);
      pbl_test_assert(start + w + s_arc.gap + timeline_list_arc_depth(&s_arc, top, bottom) <= 260);
    }
  }
}

PBL_TEST(timeline_list_layout, arc_angle) {
  // A quarter of a circle of radius 100 is 157 long
  pbl_test_assert(PBL_ABS(timeline_list_arc_angle(100, 157) - TRIG_MAX_ANGLE / 4) < 20);
  pbl_test_assert_eq(timeline_list_arc_angle(100, 0), 0);
  pbl_test_assert(timeline_list_arc_angle(100, -50) == -timeline_list_arc_angle(100, 50));
}

PBL_TEST(timeline_list_layout, arc_icon) {
  int16_t y;
  // On the circle's middle row, the icon is its distance in from the circle's center
  pbl_test_assert_eq(timeline_list_arc_icon_inset(&s_arc, 119, 0, &y), 38);
  pbl_test_assert_eq(y, 130);
  // It turns about the center, down for a positive angle, alike both ways
  int16_t y_up;
  const int16_t up = timeline_list_arc_icon_inset(&s_arc, 119, -TRIG_MAX_ANGLE / 12, &y_up);
  const int16_t down = timeline_list_arc_icon_inset(&s_arc, 119, TRIG_MAX_ANGLE / 12, &y);
  pbl_test_assert_eq(up, down);
  pbl_test_assert_eq(y - 130, 130 - y_up);
  // 30 degrees: half the distance down, cos 30 of it in
  pbl_test_assert(PBL_ABS(y - (130 + 119 / 2)) <= 1);
  pbl_test_assert(PBL_ABS(up - (-81 + 103)) <= 1);
  // A quarter turn puts it the distance below the center, behind the side of the display
  pbl_test_assert_eq(timeline_list_arc_icon_inset(&s_arc, 119, TRIG_MAX_ANGLE / 4, &y), -81);
  pbl_test_assert_eq(y, 130 + 119);
}
