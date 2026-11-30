/* SPDX-FileCopyrightText: 2026 Core Devices LLC */
/* SPDX-License-Identifier: Apache-2.0 */

#include "clar.h"
#include "pebble_asserts.h"

#include <pbl/util/math.h>
#include <pbl/util/size.h>
#include <pbl/util/trig.h>

#include <apps/system/health/orbit_layout.h>

#define DISPLAY GSize(PBL_DISPLAY_WIDTH, PBL_DISPLAY_HEIGHT)

//! The cards' rings: the Steps and Sleep cards', and the Today card's two
static const struct {
  int16_t outer;
  int16_t thickness;
} s_rings[] = {{3, 10}, {3, 8}, {13, 8}};

static int32_t prv_distance(GPoint a, GPoint b) {
  const int32_t dx = a.x - b.x;
  const int32_t dy = a.y - b.y;
  return integer_sqrt(dx * dx + dy * dy);
}

//! A precise point in whole pixels, rounded
static GPoint prv_pixel(GPointPrecise point) {
  return GPoint((point.x.raw_value + 4) / 8, (point.y.raw_value + 4) / 8);
}

void test_health_orbit_layout_rect__tab_holds_the_arrow_over_the_bubble(void) {
  const GPoint tab = health_orbit_tab_center(DISPLAY);
  const GPoint bubble = health_orbit_tab_bubble_center(DISPLAY);
  cl_assert_equal_i(tab.x, PBL_DISPLAY_WIDTH / 2);
  cl_assert_equal_i(bubble.x, PBL_DISPLAY_WIDTH / 2);
  // The circle hangs off the top as deep as the tab
  cl_assert_equal_i(tab.y + HEALTH_TAB_RADIUS, HEALTH_TAB_DEPTH);
  // The bubble is inside it, the gap clear of its bottom, below the up arrow
  cl_assert(prv_distance(tab, bubble) + HEALTH_ORBIT_SELECTED_RADIUS <= HEALTH_TAB_RADIUS);
  cl_assert_equal_i(bubble.y + HEALTH_ORBIT_SELECTED_RADIUS + HEALTH_ORBIT_NOTCH_GAP,
                    HEALTH_TAB_DEPTH);
  cl_assert(HEALTH_TAB_ARROW_TOP + HEALTH_ARROW_HEIGHT < bubble.y - HEALTH_ORBIT_SELECTED_RADIUS);
  // The rows leave from its bottom
  cl_assert_equal_gpoint(health_orbit_notch_tip(DISPLAY, 0),
                         GPoint(PBL_DISPLAY_WIDTH / 2, HEALTH_TAB_DEPTH));
}

void test_health_orbit_layout_rect__bubbles_roll_through_the_tab(void) {
  const GPoint rest = health_orbit_tab_bubble_center(DISPLAY);
  cl_assert_equal_gpoint(health_orbit_bubble_center(DISPLAY, 0, 0), rest);
  // A step along, a bubble is below the tab, and one back above the display
  const GPoint below = health_orbit_bubble_center(DISPLAY, HEALTH_ORBIT_STEP, 0);
  const GPoint above = health_orbit_bubble_center(DISPLAY, -HEALTH_ORBIT_STEP, 0);
  cl_assert_equal_i(below.y - rest.y, HEALTH_TAB_ROLL);
  cl_assert_equal_i(rest.y - above.y, HEALTH_TAB_ROLL);
  cl_assert(below.y - HEALTH_ORBIT_SELECTED_RADIUS >= HEALTH_TAB_DEPTH);
  cl_assert(above.y + HEALTH_ORBIT_SELECTED_RADIUS <= 0);
  // Halfway, it is halfway
  cl_assert_equal_i(
      health_orbit_bubble_center(DISPLAY, HEALTH_ORBIT_STEP / 2, 0).y - rest.y,
      (HEALTH_TAB_ROLL * (HEALTH_ORBIT_STEP / 2) + HEALTH_ORBIT_STEP / 2) / HEALTH_ORBIT_STEP);
}

void test_health_orbit_layout_rect__ring_pieces_run_all_the_way_round(void) {
  for (size_t r = 0; r < PBL_ARRAY_SIZE(s_rings); r++) {
    const int16_t outer = s_rings[r].outer;
    const int16_t t = s_rings[r].thickness;
    const int32_t length = health_orbit_rect_ring_length(DISPLAY, outer, t);
    HealthRectRingPiece pieces[HEALTH_RECT_RING_MAX_PIECES];
    const int count = health_orbit_rect_ring_pieces(DISPLAY, outer, t, 0, length, pieces);
    cl_assert_equal_i(count, HEALTH_RECT_RING_MAX_PIECES);
    for (int i = 0; i < count; i++) {
      const HealthRectRingPiece *piece = &pieces[i];
      if (piece->corner) {
        // A quarter turn round a corner, as thick as the band, its outside its outer edge
        cl_assert_equal_i(piece->angle_to - piece->angle_from, TRIG_MAX_ANGLE / 4);
        cl_assert_equal_i(piece->outer_radius - piece->inner_radius, t);
        const bool left = piece->center.x < PBL_DISPLAY_WIDTH / 2;
        cl_assert_equal_i(
            left ? piece->center.x - piece->outer_radius : piece->center.x + piece->outer_radius,
            left ? outer : PBL_DISPLAY_WIDTH - outer);
        continue;
      }
      // Each side is the band, along the edge of the display, as far in as \a outer
      const GRect box = piece->box;
      cl_assert(box.size.w == t || box.size.h == t);
      if (box.size.h == t) {
        cl_assert(box.origin.y == outer || box.origin.y + t == PBL_DISPLAY_HEIGHT - outer);
      } else {
        cl_assert(box.origin.x == outer || box.origin.x + t == PBL_DISPLAY_WIDTH - outer);
      }
    }
    // The top's two halves meet in the middle, the sides between the corners' centers
    cl_assert_equal_i(pieces[0].box.origin.x, PBL_DISPLAY_WIDTH / 2);
    cl_assert_equal_i(grect_get_max_x(&pieces[8].box), PBL_DISPLAY_WIDTH / 2);
    cl_assert_equal_i(pieces[2].box.origin.y, HEALTH_RECT_RING_CORNER);
    cl_assert_equal_i(grect_get_max_y(&pieces[2].box),
                      PBL_DISPLAY_HEIGHT - HEALTH_RECT_RING_CORNER);
  }
}

void test_health_orbit_layout_rect__rings_inside_others_keep_their_corners(void) {
  // The Today card's rings turn about the same centers, the sleep ring inside the steps ring
  HealthRectRingPiece steps[HEALTH_RECT_RING_MAX_PIECES];
  HealthRectRingPiece sleep[HEALTH_RECT_RING_MAX_PIECES];
  health_orbit_rect_ring_pieces(DISPLAY, 3, 8, 0, INT32_MAX, steps);
  health_orbit_rect_ring_pieces(DISPLAY, 13, 8, 0, INT32_MAX, sleep);
  for (int i = 1; i < HEALTH_RECT_RING_MAX_PIECES; i += 2) {
    cl_assert(steps[i].corner && sleep[i].corner);
    cl_assert_equal_gpoint(steps[i].center, sleep[i].center);
    cl_assert_equal_i(steps[i].inner_radius - sleep[i].outer_radius, 13 - 3 - 8);
  }
}

void test_health_orbit_layout_rect__ring_point_follows_the_middle_of_the_band(void) {
  const int16_t outer = 3;
  const int16_t t = 10;
  const int32_t length = health_orbit_rect_ring_length(DISPLAY, outer, t);
  int32_t angle;
  // Along the top to the right, from the middle
  GPoint point = prv_pixel(health_orbit_rect_ring_point(DISPLAY, outer, t, 10, &angle));
  cl_assert_equal_gpoint(point, GPoint(PBL_DISPLAY_WIDTH / 2 + 10, outer + t / 2));
  cl_assert_equal_i(angle, TRIG_MAX_ANGLE / 4);
  // Down the right a quarter of the way round
  const int32_t quarter = length / 4;
  point = prv_pixel(health_orbit_rect_ring_point(DISPLAY, outer, t, quarter, &angle));
  cl_assert_equal_i(point.x, PBL_DISPLAY_WIDTH - outer - t / 2);
  cl_assert_equal_i(angle, TRIG_MAX_ANGLE / 2);
  // Back up the left three quarters of the way round
  point = prv_pixel(health_orbit_rect_ring_point(DISPLAY, outer, t, 3 * quarter, &angle));
  cl_assert_equal_i(point.x, outer + t / 2);
  cl_assert_equal_i(angle, 0);
  // Round a corner it keeps as far from the corner's center
  HealthRectRingPiece pieces[HEALTH_RECT_RING_MAX_PIECES];
  health_orbit_rect_ring_pieces(DISPLAY, outer, t, 0, length, pieces);
  const int32_t corner_middle = pieces[0].box.size.w + 1 + (length / 100);
  point = prv_pixel(health_orbit_rect_ring_point(DISPLAY, outer, t, corner_middle, nullptr));
  const int32_t middle_radius = HEALTH_RECT_RING_CORNER - outer - t / 2;
  cl_assert(PBL_ABS(prv_distance(point, pieces[1].center) - middle_radius) <= 1);
}

void test_health_orbit_layout_rect__rings_stop_short_of_the_tab(void) {
  const GPoint tab = health_orbit_tab_center(DISPLAY);
  for (size_t r = 0; r < PBL_ARRAY_SIZE(s_rings); r++) {
    const int16_t outer = s_rings[r].outer;
    const int16_t t = s_rings[r].thickness;
    int32_t start;
    int32_t end;
    health_orbit_ring_angles(DISPLAY, outer, t, &start, &end);
    // Symmetric about the tab, clockwise from its right to its left
    cl_assert_equal_i(start, health_orbit_rect_ring_length(DISPLAY, outer, t) - end);
    cl_assert(start > 0);
    // Their round ends keep the gap from the tab's circle
    const GPoint start_point =
        prv_pixel(health_orbit_rect_ring_point(DISPLAY, outer, t, start, nullptr));
    const GPoint end_point =
        prv_pixel(health_orbit_rect_ring_point(DISPLAY, outer, t, end, nullptr));
    const int32_t clear = HEALTH_TAB_RADIUS + HEALTH_RING_GAP + t / 2;
    cl_assert(prv_distance(start_point, tab) >= clear - 1);
    cl_assert(prv_distance(end_point, tab) >= clear - 1);
    cl_assert(prv_distance(start_point, tab) <= clear + 1);
    cl_assert(start_point.x > tab.x);
    cl_assert(end_point.x < tab.x);
  }
}

void test_health_orbit_layout_rect__week_rows_fit_below_the_tab(void) {
  MenuRoundShape first;
  MenuRoundShape last;
  cl_assert(health_orbit_week_row(DISPLAY, 0, &first));
  cl_assert(health_orbit_week_row(DISPLAY, HEALTH_ORBIT_LIST_MAX_ROWS - 1, &last));
  // The line above the rows is clear of the tab, the last row on the display
  cl_assert(HEALTH_WEEK_ROW_TOP - 8 - 7 > HEALTH_TAB_DEPTH);
  cl_assert(grect_get_max_y(&last.box) <= PBL_DISPLAY_HEIGHT);
  // Each a pill across the display, inset from its sides
  cl_assert_equal_i(first.box.origin.x, HEALTH_WEEK_ROW_INSET);
  cl_assert_equal_i(first.box.size.w, PBL_DISPLAY_WIDTH - 2 * HEALTH_WEEK_ROW_INSET);
  cl_assert_equal_i(first.radius, HEALTH_WEEK_ROW_HEIGHT / 2);
  cl_assert_equal_i(health_orbit_week_row_center_y(1) - health_orbit_week_row_center_y(0),
                    HEALTH_WEEK_ROW_PITCH);
}

void test_health_orbit_layout_rect__text_runs_inside_the_rings(void) {
  const GRangeHorizontal range = health_orbit_text_range(DISPLAY, 21, 100, 114);
  cl_assert_equal_i(range.origin_x, 21 + HEALTH_RING_GAP);
  cl_assert_equal_i(range.origin_x + range.size_w, PBL_DISPLAY_WIDTH - 21 - HEALTH_RING_GAP);
  cl_assert_equal_i(health_orbit_middle_x(DISPLAY, 21, 50), PBL_DISPLAY_WIDTH / 2);
}
