/* SPDX-FileCopyrightText: 2026 Core Devices LLC */
/* SPDX-License-Identifier: Apache-2.0 */

#include "orbit_layout.h"

#include <pbl/util/math.h>
#include <pbl/util/trig.h>

#if PBL_ROUND
//! \a num / \a den rounded to the nearest integer
static int32_t prv_round_div(int64_t num, int64_t den) {
  return (int32_t)((num >= 0) ? ((num + den / 2) / den) : -((-num + den / 2) / den));
}

//! The sidebar's circle as a TimelineListArc, with text keeping inside a ring whose inside is
//! \a inner_radius from the middle of the display
static TimelineListArc prv_arc(GSize display, int16_t inner_radius) {
  return (TimelineListArc){
    .display_radius = display.w / 2,
    .text_inset = display.w / 2 - inner_radius,
    .center_inset = HEALTH_ORBIT_CENTER_INSET,
    .radius = HEALTH_ORBIT_RADIUS,
  };
}

TimelineListSidebar health_orbit_sidebar(GSize display, int16_t notch_width) {
  return (TimelineListSidebar){
    .height = display.h,
    .center_inset = HEALTH_ORBIT_CENTER_INSET,
    .radius = HEALTH_ORBIT_RADIUS,
    .notch_width = notch_width,
    .notch_height = HEALTH_ORBIT_NOTCH_HEIGHT,
  };
}

int16_t health_orbit_notch_width(int32_t turn) {
  const int32_t quarter = TRIG_MAX_ANGLE / 4;
  const int32_t left = quarter - PBL_MIN(PBL_ABS(turn), quarter);
  return prv_round_div((int64_t)HEALTH_ORBIT_NOTCH_WIDTH * left, quarter);
}

GPoint health_orbit_turn(GSize display, GPoint point, int32_t angle) {
  // In half pixels, about the middle of the display
  const int32_t mid_x = display.w - 1;
  const int32_t mid_y = display.h - 1;
  const int64_t dx = 2 * point.x - mid_x;
  const int64_t dy = 2 * point.y - mid_y;
  const int64_t cos = cos_lookup(angle);
  const int64_t sin = sin_lookup(angle);
  const int32_t x = prv_round_div(dx * cos - dy * sin, TRIG_MAX_RATIO) + mid_x;
  const int32_t y = prv_round_div(dx * sin + dy * cos, TRIG_MAX_RATIO) + mid_y;
  return GPoint(prv_round_div(x, 2), prv_round_div(y, 2));
}

GPoint health_orbit_center(GSize display, int32_t turn) {
  // As the timeline's sidebar on the right, its edge in the column the circle covers last
  const GPoint center = GPoint(display.w - 1 - HEALTH_ORBIT_CENTER_INSET, display.h / 2);
  return health_orbit_turn(display, center, turn);
}

GPoint health_orbit_notch_tip(GSize display, int32_t turn) {
  const TimelineListSidebar sidebar = health_orbit_sidebar(display, health_orbit_notch_width(turn));
  const int16_t depth = timeline_list_sidebar_depth(&sidebar, display.h / 2);
  return health_orbit_turn(display, GPoint(display.w - depth, display.h / 2), turn);
}

GPoint health_orbit_bubble_center(GSize display, int16_t offset, int32_t turn) {
  const TimelineListArc arc = prv_arc(display, 0);
  // Rounded down, so a full turn along lands on the same angle
  const int32_t turned = (int32_t)offset * TRIG_MAX_ANGLE;
  const int32_t angle = (turned >= 0)
                            ? (turned / HEALTH_ORBIT_LENGTH)
                            : -((-turned + HEALTH_ORBIT_LENGTH - 1) / HEALTH_ORBIT_LENGTH);
  int16_t y;
  const int16_t inset = timeline_list_arc_icon_inset(&arc, HEALTH_ORBIT_BUBBLE_DISTANCE, angle, &y);
  return health_orbit_turn(display, GPoint(display.w - 1 - inset, y), turn);
}

int16_t health_orbit_wrap_offset(int16_t offset) {
  return health_orbit_wrap_offset_in(offset, HEALTH_ORBIT_LENGTH);
}

int32_t health_orbit_sidebar_reach(GSize display) {
  // The triangle of the two centers and where the circles meet, in half pixels
  const GPoint center = health_orbit_center(display, 0);
  const int64_t d = 2 * center.x - (display.w - 1);
  const int64_t r = 2 * HEALTH_ORBIT_RADIUS;
  const int64_t display_r = display.w;
  // Along the line between the centers from the sidebar's, and across it, to where they meet
  const int64_t along = (d * d + r * r - display_r * display_r) / (2 * d);
  const int64_t across = (along < r) ? integer_sqrt(r * r - along * along) : 0;
  return atan2_lookup((int16_t)across, (int16_t)along);
}

GRangeHorizontal health_orbit_text_range(GSize display, int16_t inner_radius, int16_t top,
                                         int16_t bottom) {
  const TimelineListArc arc = prv_arc(display, inner_radius);
  int16_t end;
  const int16_t start = timeline_list_arc_text_range(&arc, top, bottom, &end);
  const int16_t middle = display.h / 2;
  const bool inside = (PBL_MAX(middle - top, bottom - middle) < inner_radius);
  if (!inside || end <= start) {
    return (GRangeHorizontal){.origin_x = start};
  }
  return (GRangeHorizontal){.origin_x = start, .size_w = end - start};
}

int16_t health_orbit_middle_x(GSize display, int16_t inner_radius, int16_t row) {
  // In quarter pixels: the middle of an even display is between its middle pixels
  const int64_t middle_x = 2 * (display.w - 1);
  const int64_t middle_y = 2 * (display.h - 1);
  const GPoint sidebar = health_orbit_center(display, 0);
  const int64_t center_x = (middle_x + 4 * sidebar.x) / 2;
  const int64_t center_y = (middle_y + 4 * sidebar.y) / 2;
  const int64_t radius = 2 * (inner_radius + HEALTH_ORBIT_RADIUS);
  const int64_t dy = 4 * row - center_y;
  const int64_t dx = (PBL_ABS(dy) < radius) ? integer_sqrt(radius * radius - dy * dy) : 0;
  return prv_round_div(center_x - dx, 4);
}

void health_orbit_ring_angles(GSize display, int16_t outer_radius, int16_t thickness,
                              int32_t *start_out, int32_t *end_out) {
  // The middle of the band meets a circle about the sidebar's center that keeps the gap, half
  // the band out from the sidebar. In sixteenths of a pixel, with the distance between the
  // centers doubled as the middle of an even display is between pixels.
  const int64_t r = outer_radius - thickness / 2;
  const int64_t clear = HEALTH_ORBIT_RADIUS + thickness / 2 + HEALTH_RING_GAP;
  const int64_t distance2 = display.w - 1 - 2 * HEALTH_ORBIT_CENTER_INSET;
  // Distance from the middle of the display toward the sidebar, and up, to where they meet
  const int64_t across = 4 * (4 * r * r - 4 * clear * clear + distance2 * distance2) / distance2;
  const int64_t r16 = 16 * r;
  const int64_t up = (across < r16) ? integer_sqrt(r16 * r16 - across * across) : 0;
  // Clockwise from the top of the display
  const int32_t top = atan2_lookup((int16_t)across, (int16_t)up);
  *start_out = TRIG_MAX_ANGLE / 2 - top;
  *end_out = TRIG_MAX_ANGLE + top;
}

//! The frame a round menu insets a pill \a height tall centered on \a center_y from
static GRect prv_frame(GSize display, int16_t center_y, int16_t height) {
  const int16_t frame_h = height + 2 * MENU_ROUND_PILL_INSET_Y;
  return GRect(0, center_y - frame_h / 2, display.w, frame_h);
}

int16_t health_orbit_pill_radius(int16_t height) {
  return height / 2;
}

int health_orbit_bubble_outline(GPoint center, int16_t radius, GPoint points_out[]) {
  return 0;
}

int16_t health_orbit_bubble_half_width(int16_t radius, int16_t dy) {
  const int32_t r = radius;
  return (PBL_ABS(dy) < r) ? integer_sqrt(r * r - (int32_t)dy * dy) : 0;
}

bool health_orbit_pill(GSize display, int16_t center_y, int16_t height, MenuRoundShape *pill) {
  const GRect frame = prv_frame(display, center_y, height);
  return menu_round_pill(display, GRect(0, 0, display.w, display.h), frame, frame.size.h, 0, pill);
}

GPoint health_orbit_workout_button_center(GSize display, bool down) {
  const int16_t y =
      down ? display.h - HEALTH_WORKOUT_BUTTON_ICON_MARGIN - HEALTH_WORKOUT_BUTTON_ICON_HEIGHT / 2
           : display.h / 2;
  // In half pixels from the middle of the display, on a circle keeping the gap from the bezel
  const int32_t distance =
      2 * (display.w / 2 - HEALTH_WORKOUT_BUTTON_BEZEL_GAP - HEALTH_WORKOUT_BUTTON_RADIUS);
  const int32_t dy = 2 * y - (display.h - 1);
  const int32_t dx = integer_sqrt(distance * distance - dy * dy);
  return GPoint(prv_round_div(display.w - 1 + dx, 2), y);
}

#endif

int16_t health_orbit_wrap_offset_in(int16_t offset, int16_t length) {
  int16_t wrapped = offset % length;
  if (wrapped > length / 2) {
    wrapped -= length;
  } else if (wrapped <= -length / 2) {
    wrapped += length;
  }
  return wrapped;
}

int32_t health_orbit_ring_sweep(int32_t start, int32_t end, int32_t value, int32_t full) {
  if (full <= 0 || value <= 0) {
    return 0;
  }
  const int64_t span = end - start;
  return (int32_t)((span * PBL_MIN(value, full)) / full);
}

bool health_orbit_ring_span(int32_t start, int32_t end, int32_t full, int32_t sweep, int32_t from,
                            int32_t to, int32_t *from_out, int32_t *to_out) {
  *from_out = health_orbit_ring_sweep(start, end, from, full);
  *to_out = PBL_MIN(health_orbit_ring_sweep(start, end, to, full), sweep);
  return *to_out > *from_out;
}

bool health_orbit_bar_span(int16_t fill_width, int32_t value, int32_t from, int32_t to,
                           int16_t *from_out, int16_t *to_out) {
  if (value <= 0 || fill_width <= 0) {
    return false;
  }
  *from_out = (int64_t)fill_width * PBL_CLAMP(from, 0, value) / value;
  *to_out = (int64_t)fill_width * PBL_CLAMP(to, 0, value) / value;
  return *to_out > *from_out;
}

int16_t health_orbit_week_row_center_y(int index) {
  return HEALTH_WEEK_ROW_TOP + index * HEALTH_WEEK_ROW_PITCH + HEALTH_WEEK_ROW_PITCH / 2;
}

bool health_orbit_week_row(GSize display, int index, MenuRoundShape *pill) {
  return health_orbit_week_row_scrolled(display, index, 0, pill);
}

bool health_orbit_week_row_scrolled(GSize display, int index, int16_t scroll,
                                    MenuRoundShape *pill) {
  return health_orbit_pill(display, health_orbit_week_row_center_y(index) - scroll,
                           HEALTH_WEEK_ROW_HEIGHT, pill);
}

int health_orbit_week_top_day(int selected, int num_days) {
  return menu_round_list_scroll(PBL_MAX(selected, 0), PBL_MAX(num_days, 0), 1,
                                HEALTH_WEEK_EDGE_ROWS);
}

//! Rightmost end of \a pill that keeps the rows' gap between its round end and the bubble of the
//! button by Select, or by Down if \a down
static int16_t prv_clear_of_button(GSize display, const MenuRoundShape *pill, bool down) {
  const GPoint button = health_orbit_workout_button_center(display, down);
  const int32_t end_y = pill->box.origin.y + pill->box.size.h / 2;
  const int32_t clear =
      HEALTH_WORKOUT_BUTTON_RADIUS + HEALTH_WORKOUT_BUTTON_ROWS_GAP + pill->radius;
  const int32_t dy = PBL_ABS(button.y - end_y);
  if (dy >= clear) {
    return grect_get_max_x(&pill->box);
  }
  const int64_t dx2 = (int64_t)clear * clear - (int64_t)dy * dy;
  int32_t dx = integer_sqrt(dx2);
  if ((int64_t)dx * dx < dx2) {
    dx++;
  }
  return button.x - dx + pill->radius;
}

GRangeHorizontal health_orbit_workout_rows_span(GSize display) {
  int16_t left = 0;
  int16_t right = display.w;
  for (int i = 0; i < HEALTH_WORKOUT_MAX_ROWS; i++) {
    MenuRoundShape pill;
    if (!health_orbit_week_row(display, i + HEALTH_WORKOUT_FIRST_ROW, &pill)) {
      continue;
    }
    left = PBL_MAX(left, pill.box.origin.x);
    right = PBL_MIN(right, grect_get_max_x(&pill.box));
    right = PBL_MIN(right, prv_clear_of_button(display, &pill, false /* down */));
    right = PBL_MIN(right, prv_clear_of_button(display, &pill, true /* down */));
  }
  return (GRangeHorizontal){.origin_x = left, .size_w = PBL_MAX(right - left, 0)};
}

int health_orbit_list_num_rows(HealthOrbitList list) {
  switch (list) {
    case HealthOrbitListWorkoutKinds:
      return HEALTH_WORKOUT_NUM_KINDS;
    case HealthOrbitListWorkout:
      return HEALTH_WORKOUT_MAX_ROWS;
    case HealthOrbitListWeek:
      break;
  }
  return HEALTH_ORBIT_LIST_MAX_ROWS;
}

//! Center row of the kind of workout \a index
static int16_t prv_kind_row_center_y(int index) {
  return HEALTH_WORKOUT_KIND_ROW_TOP + index * HEALTH_WORKOUT_KIND_ROW_PITCH +
         HEALTH_WORKOUT_KIND_ROW_HEIGHT / 2;
}

int16_t health_orbit_swap(int sections_below) {
  // The days in reach start out of sight even with no section below to follow
  const int16_t after = PBL_MAX((sections_below + 1) * HEALTH_ORBIT_STEP, HEALTH_ORBIT_DAY_REACH);
  return after + HEALTH_ORBIT_DAY_REACH;
}

GRect health_orbit_kind_row_frame(GSize display, int index) {
  const int16_t frame_h = HEALTH_WORKOUT_KIND_ROW_HEIGHT + 2 * MENU_ROUND_PILL_INSET_Y;
  return GRect(0, prv_kind_row_center_y(index) - frame_h / 2, display.w, frame_h);
}

bool health_orbit_list_row(GSize display, HealthOrbitList list, int index, MenuRoundShape *pill) {
  if (index < 0 || index >= health_orbit_list_num_rows(list)) {
    *pill = (MenuRoundShape){};
    return false;
  }
  switch (list) {
    case HealthOrbitListWorkoutKinds:
      return health_orbit_pill(display, prv_kind_row_center_y(index),
                               HEALTH_WORKOUT_KIND_ROW_HEIGHT, pill);
    case HealthOrbitListWorkout: {
      // The week's row, narrowed to the column all the rows share
      const bool fits = health_orbit_week_row(display, index + HEALTH_WORKOUT_FIRST_ROW, pill);
      const GRangeHorizontal span = health_orbit_workout_rows_span(display);
      pill->box.origin.x = span.origin_x;
      pill->box.size.w = span.size_w;
      return fits;
    }
    case HealthOrbitListWeek:
      break;
  }
  return health_orbit_week_row(display, index, pill);
}
