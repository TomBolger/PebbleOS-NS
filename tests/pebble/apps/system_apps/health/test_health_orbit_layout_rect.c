/* SPDX-FileCopyrightText: 2026 Core Devices LLC */
/* SPDX-License-Identifier: Apache-2.0 */

#include "clar.h"
#include "pebble_asserts.h"

#include <pbl/util/math.h>
#include <pbl/util/size.h>
#include <pbl/util/trig.h>

#include <apps/system/health/orbit_layout.h>

#define DISPLAY GSize(PBL_DISPLAY_WIDTH, PBL_DISPLAY_HEIGHT)

//! The cards' tracks: the Steps and Sleep cards', and the Today card's two
static const struct {
  int16_t outer;
  int16_t thickness;
} s_rings[] = {{3, 10}, {3, 8}, {13, 8}};

static int32_t prv_distance8(GPointPrecise a, GPointPrecise b) {
  const int32_t dx = a.x.raw_value - b.x.raw_value;
  const int32_t dy = a.y.raw_value - b.y.raw_value;
  return integer_sqrt(dx * dx + dy * dy);
}

//! A point in eighths of a pixel in whole pixels, rounded
static GPoint prv_pixel(GPointPrecise point) {
  return GPoint((point.x.raw_value + 4) / 8, (point.y.raw_value + 4) / 8);
}

void test_health_orbit_layout_rect__hexagons_are_flat_top_and_bottom(void) {
  GPoint points[HEALTH_ORBIT_BUBBLE_MAX_POINTS];
  const GPoint center = GPoint(60, 80);
  cl_assert_equal_i(health_orbit_bubble_outline(center, 23, points), 6);
  for (int i = 0; i < 6; i++) {
    // Each corner the radius from the middle, give or take the rounding
    const int32_t dx = points[i].x - center.x;
    const int32_t dy = points[i].y - center.y;
    cl_assert(PBL_ABS(integer_sqrt(64 * (dx * dx + dy * dy)) - 8 * 23) <= 4);
  }
  // Flat sides top and bottom, the left and right corners on the middle row
  cl_assert_equal_i(points[1].y, points[2].y);
  cl_assert_equal_i(points[4].y, points[5].y);
  cl_assert_equal_gpoint(points[0], GPoint(center.x + 23, center.y));
  // As wide as the corners across the middle, half that across the top and bottom
  cl_assert_equal_i(health_orbit_bubble_half_width(23, 0), 23);
  cl_assert(PBL_ABS(health_orbit_bubble_half_width(23, 19) - 23 / 2) <= 1);
  cl_assert_equal_i(health_orbit_bubble_half_width(23, 21), 0);
}

void test_health_orbit_layout_rect__pills_are_boxes_with_the_stock_corners(void) {
  cl_assert_equal_i(health_orbit_pill_radius(22), HEALTH_RECT_CORNER_RADIUS);
  cl_assert_equal_i(health_orbit_pill_radius(4), 2);
  MenuRoundShape row;
  cl_assert(health_orbit_week_row(DISPLAY, 0, &row));
  cl_assert_equal_i(row.radius, HEALTH_RECT_CORNER_RADIUS);
}

void test_health_orbit_layout_rect__tab_holds_the_arrow_over_the_bubble(void) {
  const GPoint tab = health_orbit_tab_center(DISPLAY);
  cl_assert_equal_i(tab.x, PBL_DISPLAY_WIDTH / 2);
  // The hexagon's flat bottom is the tab's depth, its flat top just below the display's
  const int16_t top = 2 * tab.y - HEALTH_TAB_DEPTH;
  cl_assert(top >= 0 && top <= HEALTH_TAB_ARROW_TOP);
  cl_assert_equal_i(health_orbit_tab_half_width(DISPLAY, HEALTH_TAB_DEPTH + 1), 0);
  // The bubble is inside it, below the up arrow, which is inside the hexagon's top
  cl_assert(HEALTH_TAB_ARROW_TOP + HEALTH_ARROW_HEIGHT <= tab.y - HEALTH_ORBIT_SELECTED_RADIUS);
  cl_assert(health_orbit_tab_half_width(DISPLAY, HEALTH_TAB_ARROW_TOP) >= HEALTH_ARROW_HEIGHT);
  for (int16_t row = tab.y - HEALTH_ORBIT_SELECTED_RADIUS;
       row <= tab.y + HEALTH_ORBIT_SELECTED_RADIUS; row++) {
    cl_assert(health_orbit_tab_half_width(DISPLAY, row) > HEALTH_ORBIT_SELECTED_RADIUS / 2);
  }
  // The rows leave from its bottom
  cl_assert_equal_gpoint(health_orbit_notch_tip(DISPLAY, 0),
                         GPoint(PBL_DISPLAY_WIDTH / 2, HEALTH_TAB_DEPTH));
}

void test_health_orbit_layout_rect__bubbles_roll_through_the_tab(void) {
  const GPoint rest = health_orbit_tab_center(DISPLAY);
  cl_assert_equal_gpoint(health_orbit_bubble_center(DISPLAY, 0, 0), rest);
  // A step along, a bubble is below the tab's window, and one back above the tab
  const GPoint below = health_orbit_bubble_center(DISPLAY, HEALTH_ORBIT_STEP, 0);
  const GPoint above = health_orbit_bubble_center(DISPLAY, -HEALTH_ORBIT_STEP, 0);
  cl_assert_equal_i(below.y - rest.y, HEALTH_TAB_ROLL);
  cl_assert_equal_i(rest.y - above.y, HEALTH_TAB_ROLL);
  cl_assert(below.y - HEALTH_ORBIT_SELECTED_RADIUS >= HEALTH_TAB_DEPTH - HEALTH_ORBIT_NOTCH_GAP);
  cl_assert(above.y + HEALTH_ORBIT_SELECTED_RADIUS <= 2 * rest.y - HEALTH_TAB_DEPTH);
}

void test_health_orbit_layout_rect__track_bands_run_all_the_way_round(void) {
  for (size_t r = 0; r < PBL_ARRAY_SIZE(s_rings); r++) {
    const int16_t outer = s_rings[r].outer;
    const int16_t t = s_rings[r].thickness;
    const int32_t length = health_orbit_rect_ring_length(DISPLAY, outer, t);
    GPoint points[HEALTH_RECT_RING_MAX_POINTS];
    // From the top middle round its eight bends back to it, along the outside and the inside
    cl_assert_equal_i(health_orbit_rect_ring_band(DISPLAY, outer, t, 0, length, points),
                      HEALTH_RECT_RING_MAX_POINTS);
    cl_assert_equal_gpoint(points[0], GPoint(PBL_DISPLAY_WIDTH / 2, outer));
    cl_assert_equal_gpoint(points[9], GPoint(PBL_DISPLAY_WIDTH / 2, outer));
    cl_assert_equal_gpoint(points[10], GPoint(PBL_DISPLAY_WIDTH / 2, outer + t));
    cl_assert_equal_gpoint(points[19], GPoint(PBL_DISPLAY_WIDTH / 2, outer + t));
    // Along the outside: the display's edges, as far in as \a outer, cut at 45 degrees
    for (int i = 1; i < 9; i += 2) {
      const int32_t dx = points[i + 1].x - points[i].x;
      const int32_t dy = points[i + 1].y - points[i].y;
      cl_assert(PBL_ABS(dx) == PBL_ABS(dy) || PBL_ABS(PBL_ABS(dx) - PBL_ABS(dy)) <= 1);
    }
    cl_assert_equal_i(points[1].y, outer);
    cl_assert_equal_i(points[2].x, PBL_DISPLAY_WIDTH - outer);
    // A stretch along a side is a box; one round a corner bends twice each way
    cl_assert_equal_i(health_orbit_rect_ring_band(DISPLAY, outer, t, 5, 10, points), 4);
    cl_assert_equal_i(points[1].x - points[0].x, 5);
    cl_assert_equal_i(points[2].y - points[1].y, t);
    cl_assert_equal_i(health_orbit_rect_ring_band(DISPLAY, outer, t, 70, 110, points), 8);
    cl_assert_equal_i(health_orbit_rect_ring_band(DISPLAY, outer, t, 10, 10, points), 0);
  }
}

void test_health_orbit_layout_rect__across_the_band_is_square_to_it(void) {
  const int16_t outer = 3;
  const int16_t t = 10;
  const int32_t length = health_orbit_rect_ring_length(DISPLAY, outer, t);
  // In the middle of the right side, across it
  GPointPrecise out;
  GPointPrecise in;
  health_orbit_rect_ring_across(DISPLAY, outer, t, length / 4, &out, &in);
  cl_assert_equal_i(out.y.raw_value, in.y.raw_value);
  cl_assert_equal_i(prv_pixel(out).x, PBL_DISPLAY_WIDTH - outer);
  cl_assert_equal_i(prv_pixel(in).x, PBL_DISPLAY_WIDTH - outer - t);
  // Round the top right's cut corner, at 45 degrees, as thick as the band give or take a rounding
  int corners = 0;
  for (int32_t at = 0; at < length / 4; at++) {
    health_orbit_rect_ring_across(DISPLAY, outer, t, at, &out, &in);
    const int32_t dx = in.x.raw_value - out.x.raw_value;
    const int32_t dy = in.y.raw_value - out.y.raw_value;
    if (dx == 0 || dy == 0) {
      continue;
    }
    corners++;
    cl_assert(dx < 0 && dy > 0);
    cl_assert(PBL_ABS(dx + dy) <= 1);
    cl_assert(PBL_ABS(prv_distance8(out, in) - 8 * t) <= 8);
  }
  cl_assert(corners > 5);
}

void test_health_orbit_layout_rect__tracks_inside_others_keep_their_gap(void) {
  // Round the cut corners as along the sides, the Today card's sleep track keeps inside its steps
  // track: at each bend, the sleep track's outside is the gap in from the steps track's inside
  GPoint steps[HEALTH_RECT_RING_MAX_POINTS];
  GPoint sleep[HEALTH_RECT_RING_MAX_POINTS];
  health_orbit_rect_ring_band(DISPLAY, 3, 8, 0, health_orbit_rect_ring_length(DISPLAY, 3, 8),
                              steps);
  health_orbit_rect_ring_band(DISPLAY, 13, 8, 0, health_orbit_rect_ring_length(DISPLAY, 13, 8),
                              sleep);
  for (int i = 1; i <= 8; i++) {
    const GPoint steps_inside = steps[HEALTH_RECT_RING_MAX_POINTS - 1 - i];
    const GPoint sleep_outside = sleep[i];
    const int32_t apart =
        PBL_ABS(sleep_outside.x - steps_inside.x) + PBL_ABS(sleep_outside.y - steps_inside.y);
    cl_assert(apart >= 1 && apart <= 4);
  }
}

void test_health_orbit_layout_rect__tracks_stop_short_of_the_tab(void) {
  for (size_t r = 0; r < PBL_ARRAY_SIZE(s_rings); r++) {
    const int16_t outer = s_rings[r].outer;
    const int16_t t = s_rings[r].thickness;
    int32_t start;
    int32_t end;
    health_orbit_ring_angles(DISPLAY, outer, t, &start, &end);
    // Symmetric about the tab, clockwise from its right to its left
    cl_assert_equal_i(start, health_orbit_rect_ring_length(DISPLAY, outer, t) - end);
    // Their square ends keep the gap from the tab on every row of the band
    GPointPrecise out;
    GPointPrecise in;
    health_orbit_rect_ring_across(DISPLAY, outer, t, start, &out, &in);
    for (int16_t row = outer; row < outer + t; row++) {
      cl_assert(prv_pixel(out).x - PBL_DISPLAY_WIDTH / 2 >=
                health_orbit_tab_half_width(DISPLAY, row) + HEALTH_RING_GAP);
    }
  }
}

void test_health_orbit_layout_rect__week_rows_fit_below_the_tab(void) {
  MenuRoundShape first;
  MenuRoundShape last;
  cl_assert(health_orbit_week_row(DISPLAY, 0, &first));
  cl_assert(health_orbit_week_row(DISPLAY, HEALTH_ORBIT_LIST_MAX_ROWS - 1, &last));
  // The line above the rows is clear of the tab, the last row on the display
  cl_assert(HEALTH_WEEK_ROW_TOP - 8 - 5 > HEALTH_TAB_DEPTH);
  cl_assert(grect_get_max_y(&last.box) <= PBL_DISPLAY_HEIGHT);
  cl_assert_equal_i(first.box.origin.x, HEALTH_WEEK_ROW_INSET);
  cl_assert_equal_i(first.box.size.w, PBL_DISPLAY_WIDTH - 2 * HEALTH_WEEK_ROW_INSET);
  cl_assert_equal_i(health_orbit_week_row_center_y(1) - health_orbit_week_row_center_y(0),
                    HEALTH_WEEK_ROW_PITCH);
}

void test_health_orbit_layout_rect__text_runs_inside_the_tracks(void) {
  const GRangeHorizontal range = health_orbit_text_range(DISPLAY, 21, 100, 114);
  cl_assert_equal_i(range.origin_x, 21 + HEALTH_RING_GAP);
  cl_assert_equal_i(range.origin_x + range.size_w, PBL_DISPLAY_WIDTH - 21 - HEALTH_RING_GAP);
  cl_assert_equal_i(health_orbit_middle_x(DISPLAY, 21, 50), PBL_DISPLAY_WIDTH / 2);
}
