/* SPDX-FileCopyrightText: 2026 Core Devices LLC */
/* SPDX-License-Identifier: Apache-2.0 */

#include "pebble_asserts.h"

#include <pbl/util/math.h>
#include <pbl/util/trig.h>

#include <apps/system/health/orbit_layout.h>
#include <pbl_test.h>

#define DISPLAY GSize(PBL_DISPLAY_WIDTH, PBL_DISPLAY_HEIGHT)
#define MID_Y   (PBL_DISPLAY_HEIGHT / 2)

#define QUARTER (TRIG_MAX_ANGLE / 4)

static int32_t prv_distance(GPoint a, GPoint b) {
  const int32_t dx = a.x - b.x;
  const int32_t dy = a.y - b.y;
  return integer_sqrt(dx * dx + dy * dy);
}

//! Point \a radius from the middle of the display at \a angle, clockwise from the top
static GPoint prv_polar(int32_t radius, int32_t angle) {
  return GPoint(PBL_DISPLAY_WIDTH / 2 + (radius * sin_lookup(angle)) / TRIG_MAX_RATIO,
                MID_Y - (radius * cos_lookup(angle)) / TRIG_MAX_RATIO);
}

PBL_TEST(health_orbit_layout, sidebar_is_the_timeline_sidebar) {
  // Unnotched, it reaches as deep as the round banner does, notched its notch cuts into it
  const TimelineListSidebar plain = health_orbit_sidebar(DISPLAY, 0);
  const int16_t depth = HEALTH_ORBIT_CENTER_INSET + HEALTH_ORBIT_RADIUS + 1;
  pbl_test_assert_eq(timeline_list_sidebar_depth(&plain, MID_Y), depth);
  pbl_test_assert_eq(depth, LAYOUT_TOP_BANNER_HEIGHT_ROUND);
  const TimelineListSidebar notched = health_orbit_sidebar(DISPLAY, HEALTH_ORBIT_NOTCH_WIDTH);
  pbl_test_assert_eq(timeline_list_sidebar_depth(&notched, MID_Y),
                     depth - HEALTH_ORBIT_NOTCH_WIDTH);
  pbl_test_assert_eq(timeline_list_sidebar_depth(&notched, MID_Y + HEALTH_ORBIT_NOTCH_HEIGHT),
                     timeline_list_sidebar_depth(&plain, MID_Y + HEALTH_ORBIT_NOTCH_HEIGHT));
}

PBL_TEST(health_orbit_layout, quarter_turn_maps_the_display_onto_itself) {
  pbl_test_assert_gpoint_eq(health_orbit_turn(DISPLAY, GPoint(0, 0), QUARTER),
                            GPoint(PBL_DISPLAY_WIDTH - 1, 0));
  pbl_test_assert_gpoint_eq(health_orbit_turn(DISPLAY, GPoint(0, 0), -QUARTER),
                            GPoint(0, PBL_DISPLAY_HEIGHT - 1));
  pbl_test_assert_gpoint_eq(health_orbit_turn(DISPLAY, GPoint(12, 34), 0), GPoint(12, 34));
  pbl_test_assert_gpoint_eq(health_orbit_turn(DISPLAY, GPoint(12, 34), 4 * QUARTER),
                            GPoint(12, 34));
}

PBL_TEST(health_orbit_layout, sidebar_turns_into_the_banner) {
  // On the right of the display at rest, on the middle row
  const GPoint rest = health_orbit_center(DISPLAY, 0);
  pbl_test_assert_eq(rest.y, MID_Y);
  pbl_test_assert_eq(PBL_DISPLAY_WIDTH - 1 - rest.x, HEALTH_ORBIT_CENTER_INSET);
  // A quarter turn back, it is the round notification banner at the top
  const GPoint top = health_orbit_center(DISPLAY, -QUARTER);
  pbl_test_assert_eq(top.y, LAYOUT_TOP_BANNER_CENTER_Y_ROUND);
  pbl_test_assert_eq(top.x, PBL_DISPLAY_WIDTH / 2);
  // On the way it stays as far from the middle of the display
  const int32_t distance = prv_distance(rest, GPoint(PBL_DISPLAY_WIDTH / 2, MID_Y));
  for (int32_t turn = 0; turn >= -QUARTER; turn -= QUARTER / 9) {
    const GPoint center = health_orbit_center(DISPLAY, turn);
    pbl_test_assert(
        PBL_ABS(prv_distance(center, GPoint(PBL_DISPLAY_WIDTH / 2, MID_Y)) - distance) <= 1);
  }
}

PBL_TEST(health_orbit_layout, notch_points_at_the_middle_row) {
  const TimelineListSidebar notched = health_orbit_sidebar(DISPLAY, HEALTH_ORBIT_NOTCH_WIDTH);
  const GPoint tip = health_orbit_notch_tip(DISPLAY, 0);
  pbl_test_assert_eq(tip.y, MID_Y);
  pbl_test_assert_eq(tip.x, PBL_DISPLAY_WIDTH - timeline_list_sidebar_depth(&notched, MID_Y));
  // Turned to the top, it points up at the middle column from the banner's edge, closed
  const GPoint top = health_orbit_notch_tip(DISPLAY, -QUARTER);
  pbl_test_assert_eq(top.x, PBL_DISPLAY_WIDTH / 2);
  pbl_test_assert_eq(top.y, LAYOUT_TOP_BANNER_HEIGHT_ROUND - 1);
}

PBL_TEST(health_orbit_layout, notch_closes_as_the_sidebar_turns_up) {
  pbl_test_assert_eq(health_orbit_notch_width(0), HEALTH_ORBIT_NOTCH_WIDTH);
  pbl_test_assert_eq(health_orbit_notch_width(-QUARTER / 2), HEALTH_ORBIT_NOTCH_WIDTH / 2);
  pbl_test_assert_eq(health_orbit_notch_width(-QUARTER), 0);
  // Past the top, as the turn overshoots, it stays closed
  pbl_test_assert_eq(health_orbit_notch_width(-QUARTER - QUARTER / 10), 0);
  int16_t last = HEALTH_ORBIT_NOTCH_WIDTH;
  for (int32_t turn = 0; turn >= -QUARTER; turn -= QUARTER / 16) {
    const int16_t width = health_orbit_notch_width(turn);
    pbl_test_assert(width <= last);
    last = width;
  }
}

PBL_TEST(health_orbit_layout, bubbles_orbit_the_sidebar) {
  const GPoint center = health_orbit_center(DISPLAY, 0);
  const GPoint selected = health_orbit_bubble_center(DISPLAY, 0, 0);
  // At the notch, inside the sidebar, the gap clear of the notch's tip
  pbl_test_assert_eq(selected.y, MID_Y);
  pbl_test_assert_eq(center.x - selected.x, HEALTH_ORBIT_BUBBLE_DISTANCE);
  pbl_test_assert_eq(
      selected.x - HEALTH_ORBIT_SELECTED_RADIUS - health_orbit_notch_tip(DISPLAY, 0).x,
      HEALTH_ORBIT_NOTCH_GAP);
  // Neighbours a step along above and below, on the same circle, further right as it curves
  const GPoint above = health_orbit_bubble_center(DISPLAY, -HEALTH_ORBIT_STEP, 0);
  const GPoint below = health_orbit_bubble_center(DISPLAY, HEALTH_ORBIT_STEP, 0);
  pbl_test_assert_eq(above.y, MID_Y - 42);
  pbl_test_assert_eq(below.y - MID_Y, MID_Y - above.y);
  pbl_test_assert_eq(above.x, below.x);
  pbl_test_assert(below.x > selected.x);
  for (int16_t offset = -2 * HEALTH_ORBIT_STEP; offset <= 2 * HEALTH_ORBIT_STEP; offset += 7) {
    const GPoint bubble = health_orbit_bubble_center(DISPLAY, offset, 0);
    pbl_test_assert(PBL_ABS(prv_distance(bubble, center) - HEALTH_ORBIT_BUBBLE_DISTANCE) <= 1);
  }
  // The neighbours stay inside the bezel
  const int32_t neighbour_radius = 12;
  const GPoint display_center = GPoint(PBL_DISPLAY_WIDTH / 2, MID_Y);
  pbl_test_assert(prv_distance(below, display_center) + neighbour_radius <= PBL_DISPLAY_WIDTH / 2);
  // They turn with the sidebar
  const GPoint top = health_orbit_bubble_center(DISPLAY, 0, -QUARTER);
  pbl_test_assert_eq(top.x, PBL_DISPLAY_WIDTH / 2);
  pbl_test_assert_eq(top.y, PBL_DISPLAY_WIDTH - 1 - selected.x);
}

PBL_TEST(health_orbit_layout, orbit_goes_all_the_way_round) {
  // A full turn round the sidebar's center is the orbit's length
  pbl_test_assert(
      PBL_ABS(prv_distance(health_orbit_bubble_center(DISPLAY, 0, 0),
                           health_orbit_bubble_center(DISPLAY, HEALTH_ORBIT_LENGTH / 2, 0)) -
              2 * HEALTH_ORBIT_BUBBLE_DISTANCE) <= 1);
  for (int16_t offset = -HEALTH_ORBIT_STEP; offset <= HEALTH_ORBIT_STEP; offset += 5) {
    pbl_test_assert_gpoint_eq(health_orbit_bubble_center(DISPLAY, offset + HEALTH_ORBIT_LENGTH, 0),
                              health_orbit_bubble_center(DISPLAY, offset, 0));
    pbl_test_assert_gpoint_eq(health_orbit_bubble_center(DISPLAY, offset - HEALTH_ORBIT_LENGTH, 0),
                              health_orbit_bubble_center(DISPLAY, offset, 0));
  }
  // Half way round, behind the sidebar, off the display
  pbl_test_assert(health_orbit_bubble_center(DISPLAY, HEALTH_ORBIT_LENGTH / 2, 0).x >=
                  PBL_DISPLAY_WIDTH);
  // Offsets the shorter way round
  pbl_test_assert_eq(health_orbit_wrap_offset(HEALTH_ORBIT_STEP), HEALTH_ORBIT_STEP);
  pbl_test_assert_eq(health_orbit_wrap_offset(-HEALTH_ORBIT_STEP), -HEALTH_ORBIT_STEP);
  pbl_test_assert_eq(health_orbit_wrap_offset(HEALTH_ORBIT_LENGTH - HEALTH_ORBIT_STEP),
                     -HEALTH_ORBIT_STEP);
  pbl_test_assert_eq(health_orbit_wrap_offset(2 * HEALTH_ORBIT_STEP - HEALTH_ORBIT_LENGTH),
                     2 * HEALTH_ORBIT_STEP);
}

//! Whether a bubble \a radius big \a offset along the orbit is all off the display
static bool prv_bubble_out_of_sight(int16_t offset, int16_t radius) {
  const GPoint bubble = health_orbit_bubble_center(DISPLAY, health_orbit_wrap_offset(offset), 0);
  // In half pixels, as the middle of an even display is between pixels
  const int32_t dx = 2 * bubble.x - (PBL_DISPLAY_WIDTH - 1);
  const int32_t dy = 2 * bubble.y - (PBL_DISPLAY_HEIGHT - 1);
  return integer_sqrt(dx * dx + dy * dy) >= PBL_DISPLAY_WIDTH + 2 * radius;
}

PBL_TEST(health_orbit_layout, days_without_bubbles_are_out_of_sight) {
  // A day comes into reach, or leaves it, out of sight, as big as it can be
  pbl_test_assert(prv_bubble_out_of_sight(HEALTH_ORBIT_DAY_REACH, HEALTH_ORBIT_SELECTED_RADIUS));
  pbl_test_assert(prv_bubble_out_of_sight(-HEALTH_ORBIT_DAY_REACH, HEALTH_ORBIT_SELECTED_RADIUS));
  // Not so near that a day in sight has none: the days a step along show
  pbl_test_assert(!prv_bubble_out_of_sight(HEALTH_ORBIT_STEP, 12));
  pbl_test_assert(!prv_bubble_out_of_sight(-HEALTH_ORBIT_STEP, 12));
}

PBL_TEST(health_orbit_layout, swap_keeps_each_set_out_of_sight_of_the_other) {
  // Whichever section is on the notch, and however many are below it
  for (int below = 0; below < HEALTH_ORBIT_NUM_SECTIONS; below++) {
    const int16_t swap = health_orbit_swap(below);
    // Before the swap the days in reach are round the back
    for (int16_t offset = -HEALTH_ORBIT_DAY_REACH; offset <= HEALTH_ORBIT_DAY_REACH; offset++) {
      pbl_test_assert(prv_bubble_out_of_sight(offset + swap, HEALTH_ORBIT_SELECTED_RADIUS));
    }
    // and after it the sections, those above as well as those below
    const int above = HEALTH_ORBIT_NUM_SECTIONS - 1 - below;
    for (int16_t offset = -above * HEALTH_ORBIT_STEP; offset <= below * HEALTH_ORBIT_STEP;
         offset++) {
      pbl_test_assert(prv_bubble_out_of_sight(offset - swap, HEALTH_ORBIT_SELECTED_RADIUS));
    }
    // On the way, the days in reach a step after the last section, as the sections are apart,
    // once there are sections below to follow
    if (below > 0) {
      pbl_test_assert_eq(swap - HEALTH_ORBIT_DAY_REACH - below * HEALTH_ORBIT_STEP,
                         HEALTH_ORBIT_STEP);
    }
  }
}

PBL_TEST(health_orbit_layout, sidebar_reach) {
  // Where a line from the sidebar's center at the reach meets its edge is on the display's edge
  const int32_t reach = health_orbit_sidebar_reach(DISPLAY);
  const GPoint center = health_orbit_center(DISPLAY, 0);
  for (int side = -1; side <= 1; side += 2) {
    const GPoint edge =
        GPoint(center.x - (HEALTH_ORBIT_RADIUS * cos_lookup(reach)) / TRIG_MAX_RATIO,
               center.y + side * (HEALTH_ORBIT_RADIUS * sin_lookup(reach)) / TRIG_MAX_RATIO);
    pbl_test_assert(PBL_ABS(prv_distance(edge, GPoint(PBL_DISPLAY_WIDTH / 2, MID_Y)) -
                            PBL_DISPLAY_WIDTH / 2) <= 1);
  }
  // Less than a quarter turn, as the sidebar's center is off the display
  pbl_test_assert(reach > 0 && reach < QUARTER);
}

PBL_TEST(health_orbit_layout, banner_bubble_is_centered_in_the_banner) {
  // Turned up into the banner, the selected bubble is as far from the top of the display as from
  // the banner's edge, across its width
  const GPoint top = health_orbit_bubble_center(DISPLAY, 0, -QUARTER);
  const TimelineListSidebar banner = health_orbit_sidebar(DISPLAY, 0);
  const int16_t r = HEALTH_ORBIT_SELECTED_RADIUS;
  for (int16_t dx = -r; dx <= r; dx += r) {
    const int16_t x = top.x + dx;
    const int16_t bezel_y =
        MID_Y - integer_sqrt((PBL_DISPLAY_WIDTH / 2) * (PBL_DISPLAY_WIDTH / 2) -
                             (x - PBL_DISPLAY_WIDTH / 2) * (x - PBL_DISPLAY_WIDTH / 2));
    const int16_t edge_y = timeline_list_sidebar_depth(&banner, x);
    const int32_t above = top.y - bezel_y;
    const int32_t below = edge_y - top.y;
    pbl_test_assert(PBL_ABS(above - below) <= ((dx == 0) ? 2 : 3));
  }
}

PBL_TEST(health_orbit_layout, text_runs_inside_the_ring_and_clear_of_the_sidebar) {
  const int16_t inner = 113;
  const GRangeHorizontal middle = health_orbit_text_range(DISPLAY, inner, MID_Y, MID_Y);
  pbl_test_assert_eq(middle.origin_x, PBL_DISPLAY_WIDTH / 2 - inner);
  const TimelineListSidebar plain = health_orbit_sidebar(DISPLAY, 0);
  pbl_test_assert_eq(middle.origin_x + middle.size_w,
                     PBL_DISPLAY_WIDTH - timeline_list_sidebar_depth(&plain, MID_Y));
  // Higher up, the ring narrows it on the left and the sidebar less so on the right
  const GRangeHorizontal high = health_orbit_text_range(DISPLAY, inner, 46, 58);
  pbl_test_assert(high.origin_x > middle.origin_x);
  pbl_test_assert(high.size_w < middle.size_w);
  // Rows outside the ring have no room
  pbl_test_assert_eq(health_orbit_text_range(DISPLAY, inner, 0, 10).size_w, 0);
}

//! Column of the sidebar's edge on \a row, or of the display's on its other side
static int32_t prv_sidebar_edge_x(int16_t row) {
  const TimelineListSidebar plain = health_orbit_sidebar(DISPLAY, 0);
  return PBL_DISPLAY_WIDTH - timeline_list_sidebar_depth(&plain, row);
}

PBL_TEST(health_orbit_layout, middle_arc_is_midway_between_ring_and_sidebar) {
  const int16_t inners[] = {100, 113};
  for (size_t i = 0; i < PBL_ARRAY_SIZE(inners); i++) {
    const int16_t inner = inners[i];
    // On the middle row, halfway from the ring's inside to the sidebar's edge
    const int32_t ring_x = PBL_DISPLAY_WIDTH / 2 - inner;
    pbl_test_assert(PBL_ABS(2 * health_orbit_middle_x(DISPLAY, inner, MID_Y) -
                            (ring_x + prv_sidebar_edge_x(MID_Y))) <= 2);
    // And close to halfway on the rows the text is on above and below, where both curve away
    for (int16_t dy = -75; dy <= 75; dy += 15) {
      const int16_t row = MID_Y + dy;
      const int32_t ring_left =
          PBL_DISPLAY_WIDTH / 2 - integer_sqrt((int32_t)inner * inner - (int32_t)dy * dy);
      const int32_t halfway = (ring_left + prv_sidebar_edge_x(row)) / 2;
      pbl_test_assert(PBL_ABS(health_orbit_middle_x(DISPLAY, inner, row) - halfway) <= 2);
    }
    // Mirrored about the sidebar's middle row
    pbl_test_assert_eq(health_orbit_middle_x(DISPLAY, inner, MID_Y - 40),
                       health_orbit_middle_x(DISPLAY, inner, MID_Y + 40));
  }
  // Higher up, where the sidebar curves away, it is right of the display's middle
  pbl_test_assert(health_orbit_middle_x(DISPLAY, 113, MID_Y - 78) > PBL_DISPLAY_WIDTH / 2);
}

//! A ring's round end at \a angle keeps the gap from the sidebar, and not much more
static void prv_check_ring_end(int16_t outer, int16_t thickness, int32_t angle) {
  const GPoint cap = prv_polar(outer - thickness / 2, angle);
  const int32_t clearance =
      prv_distance(cap, health_orbit_center(DISPLAY, 0)) - thickness / 2 - HEALTH_ORBIT_RADIUS;
  pbl_test_assert(clearance >= HEALTH_RING_GAP - 1);
  pbl_test_assert(clearance <= HEALTH_RING_GAP + 2);
}

PBL_TEST(health_orbit_layout, rings_stop_short_of_the_sidebar) {
  const int16_t rings[][2] = {{127, 14}, {127, 12}, {112, 12}};
  for (size_t i = 0; i < PBL_ARRAY_SIZE(rings); i++) {
    int32_t start;
    int32_t end;
    health_orbit_ring_angles(DISPLAY, rings[i][0], rings[i][1], &start, &end);
    // Below the sidebar round the left to above it, mirrored about the middle row
    pbl_test_assert(start > QUARTER && start < 2 * QUARTER);
    pbl_test_assert(end > 4 * QUARTER && end < 5 * QUARTER);
    pbl_test_assert(PBL_ABS((start + end) - 6 * QUARTER) <= 2);
    prv_check_ring_end(rings[i][0], rings[i][1], start);
    prv_check_ring_end(rings[i][0], rings[i][1], end);
  }
  // The sidebar curves away from the display's middle, so a ring further in runs further round
  int32_t outer_start, outer_end, inner_start, inner_end;
  health_orbit_ring_angles(DISPLAY, 127, 12, &outer_start, &outer_end);
  health_orbit_ring_angles(DISPLAY, 112, 12, &inner_start, &inner_end);
  pbl_test_assert(inner_start < outer_start);
  pbl_test_assert(inner_end > outer_end);
}

PBL_TEST(health_orbit_layout, ring_sweep) {
  const int32_t start = 100;
  const int32_t end = 1100;
  pbl_test_assert_eq(health_orbit_ring_sweep(start, end, 0, 500), 0);
  pbl_test_assert_eq(health_orbit_ring_sweep(start, end, 250, 500), 500);
  pbl_test_assert_eq(health_orbit_ring_sweep(start, end, 500, 500), 1000);
  pbl_test_assert_eq(health_orbit_ring_sweep(start, end, 900, 500), 1000);
  // Nothing to fill toward
  pbl_test_assert_eq(health_orbit_ring_sweep(start, end, 900, 0), 0);
}

PBL_TEST(health_orbit_layout, week_rows_fit_below_the_banner) {
  const int16_t banner_bottom = LAYOUT_TOP_BANNER_CENTER_Y_ROUND + HEALTH_ORBIT_RADIUS;
  const int16_t display_radius = PBL_DISPLAY_WIDTH / 2;
  int16_t last_bottom = banner_bottom;
  for (int i = 0; i < 7; i++) {
    MenuRoundShape pill;
    pbl_test_assert(health_orbit_week_row(DISPLAY, i, &pill));
    // Rows are as tall as their pills, one under the other, clear of the banner
    pbl_test_assert_eq(pill.box.size.h, HEALTH_WEEK_ROW_HEIGHT);
    pbl_test_assert_eq(pill.radius, HEALTH_WEEK_ROW_HEIGHT / 2);
    pbl_test_assert(pill.box.origin.y > last_bottom);
    last_bottom = grect_get_max_y(&pill.box);
    pbl_test_assert_eq(pill.box.origin.y + pill.box.size.h / 2, health_orbit_week_row_center_y(i));
    // Centered, their round ends inside the bezel
    pbl_test_assert(PBL_ABS(pill.box.origin.x + grect_get_max_x(&pill.box) - PBL_DISPLAY_WIDTH) <=
                    1);
    const GPoint end_center =
        GPoint(grect_get_max_x(&pill.box) - pill.radius, pill.box.origin.y + pill.radius);
    const int16_t far_y = PBL_MAX(PBL_ABS(pill.box.origin.y + pill.radius - MID_Y),
                                  PBL_ABS(grect_get_max_y(&pill.box) - pill.radius - MID_Y));
    const int32_t reach =
        prv_distance(GPoint(end_center.x, MID_Y + far_y), GPoint(display_radius, MID_Y));
    pbl_test_assert(reach + pill.radius <= display_radius - MENU_ROUND_PILL_BEZEL_MARGIN + 1);
  }
  pbl_test_assert(last_bottom < PBL_DISPLAY_HEIGHT);
}

//! Checks the rows of \a list are as tall as \a height, one under the other clear of the banner,
//! centered, their round ends inside the bezel
static void prv_check_list_rows(HealthOrbitList list, int16_t height, bool centered) {
  const int16_t display_radius = PBL_DISPLAY_WIDTH / 2;
  int16_t last_bottom = LAYOUT_TOP_BANNER_CENTER_Y_ROUND + HEALTH_ORBIT_RADIUS;
  for (int i = 0; i < health_orbit_list_num_rows(list); i++) {
    MenuRoundShape pill;
    pbl_test_assert(health_orbit_list_row(DISPLAY, list, i, &pill));
    pbl_test_assert_eq(pill.box.size.h, height);
    pbl_test_assert(pill.box.origin.y > last_bottom);
    last_bottom = grect_get_max_y(&pill.box);
    if (centered) {
      pbl_test_assert(PBL_ABS(pill.box.origin.x + grect_get_max_x(&pill.box) - PBL_DISPLAY_WIDTH) <=
                      1);
    }
    const GPoint end_center =
        GPoint(grect_get_max_x(&pill.box) - pill.radius, pill.box.origin.y + pill.radius);
    const int16_t far_y = PBL_MAX(PBL_ABS(pill.box.origin.y + pill.radius - MID_Y),
                                  PBL_ABS(grect_get_max_y(&pill.box) - pill.radius - MID_Y));
    const int32_t reach =
        prv_distance(GPoint(end_center.x, MID_Y + far_y), GPoint(display_radius, MID_Y));
    pbl_test_assert(reach + pill.radius <= display_radius - MENU_ROUND_PILL_BEZEL_MARGIN + 1);
  }
  pbl_test_assert(last_bottom < PBL_DISPLAY_HEIGHT);
  // None past the last
  MenuRoundShape none;
  pbl_test_assert(!health_orbit_list_row(DISPLAY, list, health_orbit_list_num_rows(list), &none));
  pbl_test_assert_eq(none.box.size.w, 0);
}

PBL_TEST(health_orbit_layout, workout_rows_fit_below_the_banner) {
  // The kinds of workout are three tall rows, room for their icons
  pbl_test_assert_eq(health_orbit_list_num_rows(HealthOrbitListWorkoutKinds), 3);
  prv_check_list_rows(HealthOrbitListWorkoutKinds, HEALTH_WORKOUT_KIND_ROW_HEIGHT, true);
  // The workout's measures are the week's rows below the two its time takes, narrowed to one
  // column
  prv_check_list_rows(HealthOrbitListWorkout, HEALTH_WEEK_ROW_HEIGHT, false);
  const GRangeHorizontal span = health_orbit_workout_rows_span(DISPLAY);
  int16_t widest_left = 0;
  for (int i = 0; i < health_orbit_list_num_rows(HealthOrbitListWorkout); i++) {
    MenuRoundShape measure;
    MenuRoundShape week;
    health_orbit_list_row(DISPLAY, HealthOrbitListWorkout, i, &measure);
    health_orbit_week_row(DISPLAY, i + HEALTH_WORKOUT_FIRST_ROW, &week);
    pbl_test_assert_eq(measure.box.origin.y, week.box.origin.y);
    pbl_test_assert_eq(measure.box.size.h, week.box.size.h);
    pbl_test_assert_eq(measure.box.origin.x, span.origin_x);
    pbl_test_assert_eq(measure.box.size.w, span.size_w);
    // Inside the week's row, which keeps the bezel margin at both ends
    pbl_test_assert(measure.box.origin.x >= week.box.origin.x);
    pbl_test_assert(grect_get_max_x(&measure.box) <= grect_get_max_x(&week.box));
    widest_left = PBL_MAX(widest_left, week.box.origin.x);
  }
  // As wide as the narrowest of them lets it be on the left
  pbl_test_assert_eq(span.origin_x, widest_left);
  // The week is as it was
  prv_check_list_rows(HealthOrbitListWeek, HEALTH_WEEK_ROW_HEIGHT, true);
  pbl_test_assert_eq(health_orbit_list_num_rows(HealthOrbitListWeek), 7);
}

PBL_TEST(health_orbit_layout, workout_buttons_are_by_their_buttons) {
  const GPoint select = health_orbit_workout_button_center(DISPLAY, false /* down */);
  const GPoint down = health_orbit_workout_button_center(DISPLAY, true /* down */);
  // Level with the buttons, as the round action bar's icons are: Select's in the middle, Down's
  // its height and margin above the bottom on gabbro
  pbl_test_assert_eq(select.y, PBL_DISPLAY_HEIGHT / 2);
  pbl_test_assert_eq(down.y, PBL_DISPLAY_HEIGHT - 80 - 18 / 2);
  pbl_test_assert(down.x < select.x);
  // Inside the bezel, the gap from it, and apart from each other
  const GPoint display_center = GPoint(PBL_DISPLAY_WIDTH / 2, MID_Y);
  for (int i = 0; i < 2; i++) {
    const GPoint center = i ? down : select;
    const int32_t reach = prv_distance(center, display_center) + HEALTH_WORKOUT_BUTTON_RADIUS;
    pbl_test_assert(reach <= PBL_DISPLAY_WIDTH / 2 - HEALTH_WORKOUT_BUTTON_BEZEL_GAP + 1);
    pbl_test_assert(reach >= PBL_DISPLAY_WIDTH / 2 - HEALTH_WORKOUT_BUTTON_BEZEL_GAP - 1);
  }
  pbl_test_assert(prv_distance(select, down) > 2 * HEALTH_WORKOUT_BUTTON_RADIUS);
  // The rows, one centered column, keep the gap from both
  const GRangeHorizontal span = health_orbit_workout_rows_span(DISPLAY);
  pbl_test_assert(PBL_ABS(2 * span.origin_x + span.size_w - PBL_DISPLAY_WIDTH) <= 1);
  MenuRoundShape widest;
  health_orbit_week_row(DISPLAY, HEALTH_WORKOUT_FIRST_ROW, &widest);
  pbl_test_assert(span.size_w < widest.box.size.w);
  for (int i = 0; i < health_orbit_list_num_rows(HealthOrbitListWorkout); i++) {
    MenuRoundShape pill;
    pbl_test_assert(health_orbit_list_row(DISPLAY, HealthOrbitListWorkout, i, &pill));
    const GPoint end_center =
        GPoint(grect_get_max_x(&pill.box) - pill.radius, pill.box.origin.y + pill.box.size.h / 2);
    for (int b = 0; b < 2; b++) {
      const GPoint button = b ? down : select;
      pbl_test_assert(prv_distance(end_center, button) >=
                      HEALTH_WORKOUT_BUTTON_RADIUS + HEALTH_WORKOUT_BUTTON_ROWS_GAP + pill.radius);
    }
    // Still wide enough for a measure
    pbl_test_assert(pill.box.size.w >= 140);
  }
}

PBL_TEST(health_orbit_layout, ring_span_is_where_its_value_came_along_the_fill) {
  // A ring from 1000 to 4000 for a value of 0 to 300, filled to 240
  const int32_t start = 1000;
  const int32_t end = 4000;
  const int32_t full = 300;
  const int32_t rest = health_orbit_ring_sweep(start, end, 240, full);
  pbl_test_assert_eq(rest, 2400);
  int32_t from;
  int32_t to;
  // The steps of a walk from 60 to 150 of the day's are a fifth to a half of the way round
  pbl_test_assert(health_orbit_ring_span(start, end, full, rest, 60, 150, &from, &to));
  pbl_test_assert_eq(from, 600);
  pbl_test_assert_eq(to, 1500);
  // As the ring sweeps in, the stretch shows as far as the fill has come
  pbl_test_assert(health_orbit_ring_span(start, end, full, 1000, 60, 150, &from, &to));
  pbl_test_assert_eq(from, 600);
  pbl_test_assert_eq(to, 1000);
  pbl_test_assert(!health_orbit_ring_span(start, end, full, 600, 60, 150, &from, &to));
  pbl_test_assert(!health_orbit_ring_span(start, end, full, 0, 60, 150, &from, &to));
  // From the very start, and past a full ring, it keeps to the ring
  pbl_test_assert(health_orbit_ring_span(start, end, full, 3000, 0, 450, &from, &to));
  pbl_test_assert_eq(from, 0);
  pbl_test_assert_eq(to, 3000);
  // Nothing of nothing
  pbl_test_assert(!health_orbit_ring_span(start, end, full, rest, 100, 100, &from, &to));
  pbl_test_assert(!health_orbit_ring_span(start, end, 0, rest, 10, 100, &from, &to));
}

PBL_TEST(health_orbit_layout, bar_span_is_where_its_value_came_along_the_fill) {
  int16_t from;
  int16_t to;
  // 7h of sleep filling 140 columns, deep from 1h 30m to 2h 15m of it
  pbl_test_assert(health_orbit_bar_span(140, 420, 90, 135, &from, &to));
  pbl_test_assert_eq(from, 30);
  pbl_test_assert_eq(to, 45);
  // As the row grows from the notch, the stretch keeps its share of the fill
  pbl_test_assert(health_orbit_bar_span(28, 420, 90, 135, &from, &to));
  pbl_test_assert_eq(from, 6);
  pbl_test_assert_eq(to, 9);
  // Clamped to the fill, and none for nothing
  pbl_test_assert(health_orbit_bar_span(140, 420, -10, 500, &from, &to));
  pbl_test_assert_eq(from, 0);
  pbl_test_assert_eq(to, 140);
  pbl_test_assert(!health_orbit_bar_span(140, 0, 0, 10, &from, &to));
  pbl_test_assert(!health_orbit_bar_span(0, 420, 0, 10, &from, &to));
  // Under a column, nothing
  pbl_test_assert(!health_orbit_bar_span(140, 420, 300, 302, &from, &to));
}
