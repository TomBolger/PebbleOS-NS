/* SPDX-FileCopyrightText: 2026 Core Devices LLC */
/* SPDX-License-Identifier: Apache-2.0 */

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
