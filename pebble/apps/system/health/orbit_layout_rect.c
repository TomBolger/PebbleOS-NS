/* SPDX-FileCopyrightText: 2026 Core Devices LLC */
/* SPDX-License-Identifier: Apache-2.0 */

//! @file orbit_layout_rect.c
//! The rect's geometry for orbit_layout.h: the tab at the top in place of the sidebar, the tracks
//! round the rect bezel, hexagons for bubbles, and the rows across the display.

#include "orbit_layout.h"

#include <pbl/util/math.h>
#include <pbl/util/trig.h>

#if !PBL_ROUND

//! The square roots of three and of two, over 256 and 128
#define SQRT3_256 443
#define SQRT2_128 181

//! \a num / \a den rounded to the nearest integer
static int32_t prv_round_div(int64_t num, int64_t den) {
  return (int32_t)((num >= 0) ? ((num + den / 2) / den) : -((-num + den / 2) / den));
}

//! Half the height of a hexagon, flat sides top and bottom, its corners \a radius from its center
static int32_t prv_hexagon_half_height(int32_t radius) {
  return prv_round_div(radius * SQRT3_256, 2 * 256);
}

GPoint health_orbit_tab_center(GSize display) {
  return GPoint(display.w / 2, HEALTH_TAB_DEPTH - prv_hexagon_half_height(HEALTH_TAB_RADIUS));
}

int16_t health_orbit_tab_half_width(GSize display, int16_t row) {
  const GPoint center = health_orbit_tab_center(display);
  // The widest of the row, from its top to its bottom
  const int32_t dy = PBL_MIN(PBL_ABS(row - center.y), PBL_ABS(row + 1 - center.y));
  return health_orbit_bubble_half_width(HEALTH_TAB_RADIUS, dy);
}

int16_t health_orbit_pill_radius(int16_t height) {
  return PBL_MIN(HEALTH_RECT_CORNER_RADIUS, height / 2);
}

int health_orbit_bubble_outline(GPoint center, int16_t radius, GPoint points_out[]) {
  // Clockwise from the right corner
  const int16_t half = prv_round_div(radius, 2);
  const int16_t h = prv_hexagon_half_height(radius);
  const GPoint corners[HEALTH_ORBIT_BUBBLE_MAX_POINTS] = {
    {radius, 0}, {half, h}, {-half, h}, {-radius, 0}, {-half, -h}, {half, -h},
  };
  for (int i = 0; i < HEALTH_ORBIT_BUBBLE_MAX_POINTS; i++) {
    points_out[i] = GPoint(center.x + corners[i].x, center.y + corners[i].y);
  }
  return HEALTH_ORBIT_BUBBLE_MAX_POINTS;
}

int16_t health_orbit_bubble_half_width(int16_t radius, int16_t dy) {
  const int32_t ady = PBL_ABS(dy);
  if (ady > prv_hexagon_half_height(radius)) {
    return 0;
  }
  // The slanted sides close in a third of the square root of three for each row from the middle
  return radius - prv_round_div(ady * 256, SQRT3_256);
}

GPoint health_orbit_notch_tip(GSize display, int32_t turn) {
  return GPoint(display.w / 2, HEALTH_TAB_DEPTH);
}

GPoint health_orbit_bubble_center(GSize display, int16_t offset, int32_t turn) {
  const GPoint rest = health_orbit_tab_center(display);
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
    .radius = health_orbit_pill_radius(height),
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
// Tracks round the bezel

//! The sides and cut corners of a track, clockwise from the top middle of the display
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

//! A track's band in eighths of a pixel from the display's edges: its outside, inside and middle
//! along the sides, and the sums of the coordinates from the nearest corner along its cut corners
typedef struct Band {
  int32_t outer;
  int32_t inner;
  int32_t middle;
  int32_t outer_sum;
  int32_t inner_sum;
  int32_t middle_sum;
} Band;

//! The sum of the coordinates, from a corner, of the cut across it of an edge \a inset8 in
static int32_t prv_chamfer_sum(int32_t inset8) {
  return 8 * HEALTH_RECT_TRACK_CHAMFER + prv_round_div(inset8 * SQRT2_128, 128);
}

static Band prv_band(int16_t outer, int16_t thickness) {
  const int32_t outer8 = 8 * outer;
  const int32_t inner8 = 8 * (outer + thickness);
  const int32_t outer_sum = prv_chamfer_sum(outer8);
  const int32_t inner_sum = prv_chamfer_sum(inner8);
  return (Band){
    .outer = outer8,
    .inner = inner8,
    .middle = (outer8 + inner8) / 2,
    .outer_sum = outer_sum,
    .inner_sum = inner_sum,
    .middle_sum = (outer_sum + inner_sum) / 2,
  };
}

static bool prv_is_corner(RingSegment segment) {
  return (segment % 2) == 1;
}

//! Which way the corner of \a segment's ends is from the display's middle: right and down
static void prv_corner_side(RingSegment segment, bool *right_out, bool *bottom_out) {
  *right_out = (segment <= RingSegmentCornerBottomRight);
  *bottom_out = (segment >= RingSegmentCornerBottomRight && segment <= RingSegmentCornerBottomLeft);
}

//! From coordinates from a corner, in eighths of a pixel, to the display's
static GPoint prv_from_corner(GSize display, bool right, bool bottom, GPoint local) {
  return GPoint(right ? (8 * display.w - local.x) : local.x,
                bottom ? (8 * display.h - local.y) : local.y);
}

//! Where the middle of \a segment starts and ends, in eighths of a pixel
static void prv_segment_ends(GSize display, const Band *band, RingSegment segment,
                             GPoint *start_out, GPoint *end_out) {
  const int32_t m = band->middle;
  const int32_t joint = band->middle_sum - m;
  // Where the middle along the top meets the corner, and along the side
  const GPoint top = GPoint(joint, m);
  const GPoint side = GPoint(m, joint);
  const GPoint mid_top = GPoint(4 * display.w, m);
  switch (segment) {
    case RingSegmentTopRight:
      *start_out = mid_top;
      *end_out = prv_from_corner(display, true, false, top);
      return;
    case RingSegmentRight:
      *start_out = prv_from_corner(display, true, false, side);
      *end_out = prv_from_corner(display, true, true, side);
      return;
    case RingSegmentBottom:
      *start_out = prv_from_corner(display, true, true, top);
      *end_out = prv_from_corner(display, false, true, top);
      return;
    case RingSegmentLeft:
      *start_out = prv_from_corner(display, false, true, side);
      *end_out = prv_from_corner(display, false, false, side);
      return;
    case RingSegmentTopLeft:
      *start_out = prv_from_corner(display, false, false, top);
      *end_out = mid_top;
      return;
    case RingSegmentCornerTopRight:
    case RingSegmentCornerBottomLeft:
    case RingSegmentCornerBottomRight:
    case RingSegmentCornerTopLeft:
    case RingSegmentCount:
      break;
  }
  bool right;
  bool bottom;
  prv_corner_side(segment, &right, &bottom);
  // Into the corner from the side the track comes from: the top and the bottom clockwise from the
  // top right and the bottom left, the sides from the bottom right and the top left
  const bool from_top =
      (segment == RingSegmentCornerTopRight) || (segment == RingSegmentCornerBottomLeft);
  *start_out = prv_from_corner(display, right, bottom, from_top ? top : side);
  *end_out = prv_from_corner(display, right, bottom, from_top ? side : top);
}

static int32_t prv_segment_length(GSize display, const Band *band, RingSegment segment) {
  GPoint start;
  GPoint end;
  prv_segment_ends(display, band, segment, &start, &end);
  const int32_t dx = PBL_ABS(end.x - start.x);
  const int32_t dy = PBL_ABS(end.y - start.y);
  if (prv_is_corner(segment)) {
    // Across at 45 degrees
    return prv_round_div(dx * SQRT2_128, 8 * 128);
  }
  return prv_round_div(dx + dy, 8);
}

int32_t health_orbit_rect_ring_length(GSize display, int16_t outer, int16_t thickness) {
  const Band band = prv_band(outer, thickness);
  int32_t length = 0;
  for (int i = 0; i < RingSegmentCount; i++) {
    length += prv_segment_length(display, &band, i);
  }
  return length;
}

//! The display's point, in eighths of a pixel, \a at along \a segment, \a length long
static GPoint prv_segment_point(GSize display, const Band *band, RingSegment segment,
                                int32_t length, int32_t at) {
  GPoint start;
  GPoint end;
  prv_segment_ends(display, band, segment, &start, &end);
  const int32_t l = PBL_MAX(length, 1);
  return GPoint(start.x + prv_round_div((int64_t)(end.x - start.x) * at, l),
                start.y + prv_round_div((int64_t)(end.y - start.y) * at, l));
}

//! Across the band at \a point on \a segment's middle: to its outside and its inside
static void prv_across(GSize display, const Band *band, RingSegment segment, GPoint point,
                       GPoint *outer_out, GPoint *inner_out) {
  bool right;
  bool bottom;
  prv_corner_side(segment, &right, &bottom);
  if (prv_is_corner(segment)) {
    // Along the diagonal toward the corner, as far as the cuts of the band's edges
    const GPoint local = prv_from_corner(display, right, bottom, point);
    const int32_t out = (band->middle_sum - band->outer_sum) / 2;
    const int32_t in = (band->inner_sum - band->middle_sum) / 2;
    *outer_out = prv_from_corner(display, right, bottom, GPoint(local.x - out, local.y - out));
    *inner_out = prv_from_corner(display, right, bottom, GPoint(local.x + in, local.y + in));
    return;
  }
  const int32_t half = band->middle - band->outer;
  switch (segment) {
    case RingSegmentRight:
      *outer_out = GPoint(point.x + half, point.y);
      *inner_out = GPoint(point.x - half, point.y);
      return;
    case RingSegmentBottom:
      *outer_out = GPoint(point.x, point.y + half);
      *inner_out = GPoint(point.x, point.y - half);
      return;
    case RingSegmentLeft:
      *outer_out = GPoint(point.x - half, point.y);
      *inner_out = GPoint(point.x + half, point.y);
      return;
    default:
      *outer_out = GPoint(point.x, point.y - half);
      *inner_out = GPoint(point.x, point.y + half);
      return;
  }
}

//! A point in eighths of a pixel in whole pixels, rounded
static GPoint prv_pixel(GPoint point8) {
  return GPoint(prv_round_div(point8.x, 8), prv_round_div(point8.y, 8));
}

//! Which joint between two segments the joint after \a segment is: one along the top or the bottom
//! of the display, or one along a side, and the cut corner it is the end of
static RingSegment prv_joint_corner(RingSegment segment, bool *across_out) {
  // Clockwise, the joints after the top right's half, the bottom right's corner, the bottom and the
  // top left's corner are along the top or the bottom
  const int k = segment % 4;
  *across_out = (k == 0) || (k == 3);
  return prv_is_corner(segment) ? segment : (segment + 1);
}

//! Where the outsides, or the insides if \a inner, of the two segments meeting after \a segment
//! meet, in eighths of a pixel
static GPoint prv_joint_vertex(GSize display, const Band *band, RingSegment segment, bool inner) {
  bool across;
  const RingSegment corner = prv_joint_corner(segment, &across);
  bool right;
  bool bottom;
  prv_corner_side(corner, &right, &bottom);
  const int32_t edge = inner ? band->inner : band->outer;
  const int32_t sum = inner ? band->inner_sum : band->outer_sum;
  const GPoint local = across ? GPoint(sum - edge, edge) : GPoint(edge, sum - edge);
  return prv_from_corner(display, right, bottom, local);
}

int health_orbit_rect_ring_band(GSize display, int16_t outer, int16_t thickness, int32_t from,
                                int32_t to, GPoint points_out[]) {
  if (to <= from) {
    return 0;
  }
  const Band band = prv_band(outer, thickness);
  // Along the outside from where the stretch starts to where it ends, then back along the inside
  GPoint inside[HEALTH_RECT_RING_MAX_POINTS / 2];
  int num_outside = 0;
  int num_inside = 0;
  int32_t segment_start = 0;
  for (int i = 0; i < RingSegmentCount && segment_start < to; i++) {
    const int32_t length = prv_segment_length(display, &band, i);
    const int32_t segment_end = segment_start + length;
    if (segment_end > from) {
      GPoint outer8;
      GPoint inner8;
      if (num_outside == 0) {
        const int32_t a = PBL_MAX(from - segment_start, 0);
        prv_across(display, &band, i, prv_segment_point(display, &band, i, length, a), &outer8,
                   &inner8);
        points_out[num_outside++] = prv_pixel(outer8);
        inside[num_inside++] = prv_pixel(inner8);
      }
      if (to <= segment_end || i == RingSegmentCount - 1) {
        const int32_t b = PBL_MIN(to - segment_start, length);
        prv_across(display, &band, i, prv_segment_point(display, &band, i, length, b), &outer8,
                   &inner8);
        points_out[num_outside++] = prv_pixel(outer8);
        inside[num_inside++] = prv_pixel(inner8);
        break;
      }
      // On through the bend into the next segment
      points_out[num_outside++] = prv_pixel(prv_joint_vertex(display, &band, i, false /* inner */));
      inside[num_inside++] = prv_pixel(prv_joint_vertex(display, &band, i, true /* inner */));
    }
    segment_start = segment_end;
  }
  if (num_outside < 2) {
    return 0;
  }
  for (int i = num_inside - 1; i >= 0; i--) {
    points_out[num_outside++] = inside[i];
  }
  return num_outside;
}

void health_orbit_rect_ring_across(GSize display, int16_t outer, int16_t thickness, int32_t at,
                                   GPointPrecise *outer_out, GPointPrecise *inner_out) {
  const Band band = prv_band(outer, thickness);
  int32_t segment_start = 0;
  int i = 0;
  int32_t length = 0;
  for (; i < RingSegmentCount; i++) {
    length = prv_segment_length(display, &band, i);
    if (at < segment_start + length || i == RingSegmentCount - 1) {
      break;
    }
    segment_start += length;
  }
  GPoint outer8;
  GPoint inner8;
  prv_across(display, &band, i,
             prv_segment_point(display, &band, i, length, PBL_CLAMP(at - segment_start, 0, length)),
             &outer8, &inner8);
  *outer_out = (GPointPrecise){.x.raw_value = outer8.x, .y.raw_value = outer8.y};
  *inner_out = (GPointPrecise){.x.raw_value = inner8.x, .y.raw_value = inner8.y};
}

void health_orbit_ring_angles(GSize display, int16_t outer_radius, int16_t thickness,
                              int32_t *start_out, int32_t *end_out) {
  // The band's square end keeps the gap from the tab across all the rows it takes
  int16_t clear = 0;
  for (int16_t row = outer_radius; row < outer_radius + thickness; row++) {
    clear = PBL_MAX(clear, health_orbit_tab_half_width(display, row));
  }
  *start_out = clear + HEALTH_RING_GAP;
  *end_out = health_orbit_rect_ring_length(display, outer_radius, thickness) - *start_out;
}

#endif
