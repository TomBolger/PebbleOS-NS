/* SPDX-FileCopyrightText: 2026 Core Devices LLC */
/* SPDX-License-Identifier: Apache-2.0 */

//! @file orbit_layout_rect.c
//! The rect's geometry for orbit_layout.h: the tab at the top in place of the sidebar, the rings
//! round the rect bezel, and the rows across the display.

#include "orbit_layout.h"

#include <pbl/util/math.h>
#include <pbl/util/trig.h>

#if !PBL_ROUND

#define QUARTER_TURN (TRIG_MAX_ANGLE / 4)

//! \a num / \a den rounded to the nearest integer
static int32_t prv_round_div(int64_t num, int64_t den) {
  return (int32_t)((num >= 0) ? ((num + den / 2) / den) : -((-num + den / 2) / den));
}

GPoint health_orbit_tab_center(GSize display) {
  return GPoint(display.w / 2, HEALTH_TAB_DEPTH - HEALTH_TAB_RADIUS);
}

GPoint health_orbit_tab_bubble_center(GSize display) {
  return GPoint(display.w / 2,
                HEALTH_TAB_DEPTH - HEALTH_ORBIT_NOTCH_GAP - HEALTH_ORBIT_SELECTED_RADIUS);
}

GPoint health_orbit_notch_tip(GSize display, int32_t turn) {
  return GPoint(display.w / 2, HEALTH_TAB_DEPTH);
}

GPoint health_orbit_bubble_center(GSize display, int16_t offset, int32_t turn) {
  const GPoint rest = health_orbit_tab_bubble_center(display);
  return GPoint(rest.x,
                rest.y + prv_round_div((int32_t)offset * HEALTH_TAB_ROLL, HEALTH_ORBIT_STEP));
}

GRangeHorizontal health_orbit_text_range(GSize display, int16_t inner_radius, int16_t top,
                                         int16_t bottom) {
  const int16_t inset = inner_radius + HEALTH_RING_GAP;
  return (GRangeHorizontal){.origin_x = inset, .size_w = PBL_MAX(display.w - 2 * inset, 0)};
}

int16_t health_orbit_middle_x(GSize display, int16_t inner_radius, int16_t row) {
  return display.w / 2;
}

bool health_orbit_pill(GSize display, int16_t center_y, int16_t height, MenuRoundShape *pill) {
  *pill = (MenuRoundShape){
    .box = GRect(HEALTH_WEEK_ROW_INSET, center_y - height / 2,
                 display.w - 2 * HEALTH_WEEK_ROW_INSET, height),
    .radius = height / 2,
  };
  return true;
}

GPoint health_orbit_workout_button_center(GSize display, bool down) {
  const int16_t y =
      down ? display.h - HEALTH_WORKOUT_BUTTON_ICON_MARGIN - HEALTH_WORKOUT_BUTTON_ICON_HEIGHT / 2
           : display.h / 2;
  return GPoint(display.w - HEALTH_WORKOUT_BUTTON_BEZEL_GAP - HEALTH_WORKOUT_BUTTON_RADIUS, y);
}

////////////////////////////////////////////////////////////////////////////////////////////////////
// Rings round the bezel

//! The sides and corners of a ring, clockwise from the top middle of the display
typedef enum RingSegment {
  RingSegmentTopRight,
  RingSegmentCornerTopRight,
  RingSegmentRight,
  RingSegmentCornerBottomRight,
  RingSegmentBottom,
  RingSegmentCornerBottomLeft,
  RingSegmentLeft,
  RingSegmentCornerTopLeft,
  RingSegmentTopLeft,
  RingSegmentCount,
} RingSegment;

//! Radius of the middle of a ring's corners
static int32_t prv_middle_radius(int16_t outer, int16_t thickness) {
  return HEALTH_RECT_RING_CORNER - outer - thickness / 2;
}

//! Length of the middle of a corner, a quarter turn, with pi as 355 / 113
static int32_t prv_corner_length(int16_t outer, int16_t thickness) {
  return prv_round_div(prv_middle_radius(outer, thickness) * 355, 2 * 113);
}

static int32_t prv_segment_length(GSize display, int16_t outer, int16_t thickness,
                                  RingSegment segment) {
  const int16_t corner = HEALTH_RECT_RING_CORNER;
  switch (segment) {
    case RingSegmentTopRight:
      return display.w - corner - display.w / 2;
    case RingSegmentRight:
    case RingSegmentLeft:
      return display.h - 2 * corner;
    case RingSegmentBottom:
      return display.w - 2 * corner;
    case RingSegmentTopLeft:
      return display.w / 2 - corner;
    case RingSegmentCornerTopRight:
    case RingSegmentCornerBottomRight:
    case RingSegmentCornerBottomLeft:
    case RingSegmentCornerTopLeft:
    case RingSegmentCount:
      break;
  }
  return prv_corner_length(outer, thickness);
}

int32_t health_orbit_rect_ring_length(GSize display, int16_t outer, int16_t thickness) {
  int32_t length = 0;
  for (int i = 0; i < RingSegmentCount; i++) {
    length += prv_segment_length(display, outer, thickness, i);
  }
  return length;
}

//! Center of the corner \a segment turns about
static GPoint prv_corner_center(GSize display, RingSegment segment) {
  const int16_t corner = HEALTH_RECT_RING_CORNER;
  const bool right =
      (segment == RingSegmentCornerTopRight) || (segment == RingSegmentCornerBottomRight);
  const bool bottom =
      (segment == RingSegmentCornerBottomRight) || (segment == RingSegmentCornerBottomLeft);
  return GPoint(right ? display.w - corner : corner, bottom ? display.h - corner : corner);
}

//! Angle clockwise from the top a corner starts at, the way the ring runs into it
static int32_t prv_corner_angle(RingSegment segment) {
  return ((segment - RingSegmentCornerTopRight) / 2) * QUARTER_TURN;
}

//! The piece of \a segment from \a a to \a b along it
static HealthRectRingPiece prv_piece(GSize display, int16_t outer, int16_t thickness,
                                     RingSegment segment, int32_t a, int32_t b) {
  const int16_t corner = HEALTH_RECT_RING_CORNER;
  const int16_t t = thickness;
  switch (segment) {
    case RingSegmentTopRight:
      return (HealthRectRingPiece){.box = GRect(display.w / 2 + a, outer, b - a, t)};
    case RingSegmentRight:
      return (HealthRectRingPiece){.box = GRect(display.w - outer - t, corner + a, t, b - a)};
    case RingSegmentBottom:
      return (HealthRectRingPiece){
        .box = GRect(display.w - corner - b, display.h - outer - t, b - a, t)
      };
    case RingSegmentLeft:
      return (HealthRectRingPiece){.box = GRect(outer, display.h - corner - b, t, b - a)};
    case RingSegmentTopLeft:
      return (HealthRectRingPiece){.box = GRect(corner + a, outer, b - a, t)};
    case RingSegmentCornerTopRight:
    case RingSegmentCornerBottomRight:
    case RingSegmentCornerBottomLeft:
    case RingSegmentCornerTopLeft:
    case RingSegmentCount:
      break;
  }
  const int32_t length = prv_corner_length(outer, thickness);
  const int32_t start = prv_corner_angle(segment);
  return (HealthRectRingPiece){
    .corner = true,
    .center = prv_corner_center(display, segment),
    .inner_radius = corner - outer - t,
    .outer_radius = corner - outer,
    .angle_from = start + (int32_t)((int64_t)QUARTER_TURN * a / PBL_MAX(length, 1)),
    .angle_to = start + (int32_t)((int64_t)QUARTER_TURN * b / PBL_MAX(length, 1)),
  };
}

int health_orbit_rect_ring_pieces(GSize display, int16_t outer, int16_t thickness, int32_t from,
                                  int32_t to, HealthRectRingPiece pieces_out[]) {
  int count = 0;
  int32_t segment_start = 0;
  for (int i = 0; i < RingSegmentCount; i++) {
    const int32_t length = prv_segment_length(display, outer, thickness, i);
    const int32_t a = PBL_MAX(from - segment_start, 0);
    const int32_t b = PBL_MIN(to - segment_start, length);
    if (b > a) {
      pieces_out[count++] = prv_piece(display, outer, thickness, i, a, b);
    }
    segment_start += length;
  }
  return count;
}

GPointPrecise health_orbit_rect_ring_point(GSize display, int16_t outer, int16_t thickness,
                                           int32_t at, int32_t *angle_out) {
  // In eighths of a pixel, the middle of the band between its edges' pixels
  const int32_t corner8 = 8 * HEALTH_RECT_RING_CORNER;
  const int32_t near8 = 8 * outer + 4 * thickness;
  const int32_t w8 = 8 * display.w;
  const int32_t h8 = 8 * display.h;
  int32_t segment_start = 0;
  int i = 0;
  for (; i < RingSegmentCount - 1; i++) {
    const int32_t length = prv_segment_length(display, outer, thickness, i);
    if (at < segment_start + length) {
      break;
    }
    segment_start += length;
  }
  const int32_t a8 = 8 * (at - segment_start);
  int32_t angle = QUARTER_TURN;
  GPointPrecise point = {};
  switch ((RingSegment)i) {
    case RingSegmentTopRight:
      point = (GPointPrecise){.x.raw_value = 8 * (display.w / 2) + a8, .y.raw_value = near8};
      break;
    case RingSegmentRight:
      angle = 2 * QUARTER_TURN;
      point = (GPointPrecise){.x.raw_value = w8 - near8, .y.raw_value = corner8 + a8};
      break;
    case RingSegmentBottom:
      angle = 3 * QUARTER_TURN;
      point = (GPointPrecise){.x.raw_value = w8 - corner8 - a8, .y.raw_value = h8 - near8};
      break;
    case RingSegmentLeft:
      angle = 0;
      point = (GPointPrecise){.x.raw_value = near8, .y.raw_value = h8 - corner8 - a8};
      break;
    case RingSegmentTopLeft:
      point = (GPointPrecise){.x.raw_value = corner8 + a8, .y.raw_value = near8};
      break;
    case RingSegmentCornerTopRight:
    case RingSegmentCornerBottomRight:
    case RingSegmentCornerBottomLeft:
    case RingSegmentCornerTopLeft:
    case RingSegmentCount: {
      const GPoint center = prv_corner_center(display, i);
      const int32_t length = prv_corner_length(outer, thickness);
      const int32_t turned =
          prv_corner_angle(i) + (int32_t)((int64_t)QUARTER_TURN * a8 / (8 * PBL_MAX(length, 1)));
      const int32_t radius8 = 8 * HEALTH_RECT_RING_CORNER - near8;
      angle = turned + QUARTER_TURN;
      point = (GPointPrecise){
        .x.raw_value = 8 * center.x + radius8 * sin_lookup(turned) / TRIG_MAX_RATIO,
        .y.raw_value = 8 * center.y - radius8 * cos_lookup(turned) / TRIG_MAX_RATIO,
      };
      break;
    }
  }
  if (angle_out) {
    *angle_out = angle;
  }
  // From the pixels' edges to their middles, as precise points have them
  point.x.raw_value -= 4;
  point.y.raw_value -= 4;
  return point;
}

void health_orbit_ring_angles(GSize display, int16_t outer_radius, int16_t thickness,
                              int32_t *start_out, int32_t *end_out) {
  // The middle of the band's top keeps the gap from the tab's circle, half the band out from it
  const GPoint tab = health_orbit_tab_center(display);
  const int32_t clear = HEALTH_TAB_RADIUS + HEALTH_RING_GAP + thickness / 2;
  const int32_t dy = outer_radius + thickness / 2 - tab.y;
  const int32_t dx2 = clear * clear - dy * dy;
  int32_t dx = (dx2 > 0) ? integer_sqrt(dx2) : 0;
  if (dx * dx < dx2) {
    dx++;
  }
  *start_out = dx;
  *end_out = health_orbit_rect_ring_length(display, outer_radius, thickness) - dx;
}

#endif
