/* SPDX-FileCopyrightText: 2026 Core Devices LLC */
/* SPDX-License-Identifier: Apache-2.0 */

#include "menu_layer_round.h"

#include <pbl/util/math.h>
#include <pbl/util/size.h>
#include <pbl/util/trig.h>

//! How far the centre of either end of a pill with ends of \a radius, \a dy from the middle of
//! the display, can be from the middle while keeping MENU_ROUND_PILL_BEZEL_MARGIN plus \a margin
//! clear of the bezel.
static int32_t prv_pill_half_span(GSize display, int32_t dy, int32_t radius, int32_t margin) {
  const int32_t reach =
      (PBL_MIN(display.w, display.h) / 2) - MENU_ROUND_PILL_BEZEL_MARGIN - margin - radius;
  return (reach > dy) ? integer_sqrt(((int64_t)reach * reach) - ((int64_t)dy * dy)) : 0;
}

bool menu_round_pill(GSize display, GRect bounds, GRect frame, int16_t rest_h, int16_t left_margin,
                     MenuRoundShape *pill) {
  const int16_t height = frame.size.h - (2 * MENU_ROUND_PILL_INSET_Y);
  if (height <= 0) {
    return false;
  }
  const int16_t top = frame.origin.y + MENU_ROUND_PILL_INSET_Y;
  const int16_t radius = PBL_MAX(PBL_MIN(height, rest_h - (2 * MENU_ROUND_PILL_INSET_Y)) / 2, 1);

  const int32_t middle_y = display.h / 2;
  const int32_t dy =
      PBL_MAX(PBL_ABS(top + radius - middle_y), PBL_ABS(top + height - radius - middle_y));
  const int32_t middle_x = display.w / 2;
  const int32_t left = PBL_MAX(
      middle_x - prv_pill_half_span(display, dy, radius, left_margin) - radius, bounds.origin.x);
  const int32_t right = PBL_MIN(middle_x + prv_pill_half_span(display, dy, radius, 0) + radius,
                                grect_get_max_x(&bounds));
  if (right <= left) {
    return false;
  }
  *pill = (MenuRoundShape){
    .box = GRect(left, top, right - left, height),
    .radius = PBL_MIN(radius, (right - left) / 2),
  };
  return true;
}

int16_t menu_round_row_end_x(GSize display, GRect row, int16_t top, int16_t bottom, int16_t gap) {
  MenuRoundShape pill;
  if (!menu_round_pill(display, GRect(0, 0, display.w, display.h), row, row.size.h, 0, &pill)) {
    return (int16_t)(display.w / 2);
  }
  // The centre of the pill's round end nearest the span, and how far the span reaches past it
  const int32_t r = pill.radius;
  const int32_t center_x = grect_get_max_x(&pill.box) - r;
  const int32_t d =
      PBL_MAX(PBL_MAX((pill.box.origin.y + r) - top, bottom - (grect_get_max_y(&pill.box) - r)), 0);
  const int32_t reach = r - gap;
  const int32_t dx = (reach > d) ? integer_sqrt((reach * reach) - (d * d)) : 0;
  return (int16_t)(center_x + dx);
}

int16_t menu_round_end_space(int16_t frame_h, int16_t end_h, int16_t next_h) {
  return PBL_MAX((int16_t)((frame_h / 2) - end_h - (next_h / 2)), 0);
}

int16_t menu_round_row_height(int16_t frame_h, int16_t focused_h, int16_t unfocused_h,
                              int16_t subtitle_h) {
  const int16_t fitting = (int16_t)(frame_h / MENU_ROUND_VISIBLE_ROWS);
  if ((unfocused_h >= fitting) || (focused_h > (frame_h / 2))) {
    // A card, taller than that even unselected, or a page, taller than half the frame selected:
    // it keeps its full height
    return focused_h;
  }
  return (int16_t)(PBL_MIN(focused_h, fitting) + subtitle_h);
}

bool menu_round_list_fits(int16_t frame_h, int16_t content_h, int16_t top_space,
                          int16_t bottom_space) {
  return (top_space + content_h + bottom_space) <= frame_h;
}

bool menu_round_list_wraps(int16_t frame_h, int16_t content_h) {
  return content_h > frame_h;
}

int16_t menu_round_rest_offset(int16_t frame_h, int16_t content_h, int16_t span_y, int16_t span_h,
                               int16_t top_space, int16_t bottom_space) {
  // The content may have been measured before the selected row took its height
  content_h = PBL_MAX(content_h, (int16_t)(span_y + span_h));
  const int16_t highest = top_space;
  const int16_t lowest = (int16_t)(frame_h - content_h - bottom_space);
  if (menu_round_list_fits(frame_h, content_h, top_space, bottom_space)) {
    return (int16_t)((lowest + highest) / 2);
  }
  const int16_t centred = (int16_t)((frame_h / 2) - span_y - (span_h / 2));
  return PBL_CLAMP(centred, lowest, highest);
}

//! The angle, clockwise from the top, of the point of a circle of \a radius on the given side of
//! its middle, \a dy below the middle, or the top or bottom of it past them
static int32_t prv_side_angle(int32_t radius, int32_t dy, bool right) {
  dy = PBL_CLAMP(dy, -radius, radius);
  const int32_t half_chord = integer_sqrt(((int64_t)radius * radius) - ((int64_t)dy * dy));
  // Down from the top, the right side turns from 0 to half a turn, the left one from a whole turn
  const int32_t angle = atan2_lookup((int16_t)(right ? half_chord : -half_chord), (int16_t)-dy);
  return (!right && (angle == 0)) ? TRIG_MAX_ANGLE : angle;
}

bool menu_round_side_arc(GSize display, int16_t radius, int16_t top, int16_t bottom, bool right,
                         int32_t reach, int32_t *angle_start, int32_t *angle_end) {
  const int32_t middle_y = display.h / 2;
  const int32_t at_top = prv_side_angle(radius, top - middle_y, right);
  const int32_t at_bottom = prv_side_angle(radius, bottom - middle_y, right);
  const int32_t side = right ? (TRIG_MAX_ANGLE / 4) : ((TRIG_MAX_ANGLE * 3) / 4);
  // Clockwise, the right side runs down and the left one up
  const int32_t start = PBL_MAX(right ? at_top : at_bottom, side - reach);
  const int32_t end = PBL_MIN(right ? at_bottom : at_top, side + reach);
  if (end <= start) {
    return false;
  }
  *angle_start = start;
  *angle_end = end;
  return true;
}

static int32_t prv_lerp(int32_t from, int32_t to, int32_t progress) {
  return from + (((to - from) * progress) / 1000);
}

MenuRoundShape menu_round_morph(const MenuRoundShape *from, const MenuRoundShape *to,
                                int32_t progress) {
  // Past either end the shape keeps its size, and only its centre carries on
  const int32_t m = PBL_CLAMP(progress, 0, 1000);
  const GRect *a = &from->box;
  const GRect *b = &to->box;
  const int16_t w = (int16_t)PBL_MAX(prv_lerp(a->size.w, b->size.w, m), 2);
  const int16_t h = (int16_t)PBL_MAX(prv_lerp(a->size.h, b->size.h, m), 2);
  const int32_t center_x =
      prv_lerp(a->origin.x + (a->size.w / 2), b->origin.x + (b->size.w / 2), progress);
  const int32_t center_y =
      prv_lerp(a->origin.y + (a->size.h / 2), b->origin.y + (b->size.h / 2), progress);
  return (MenuRoundShape){
    .box = GRect(center_x - (w / 2), center_y - (h / 2), w, h),
    .radius = PBL_MIN(w, h) / 2,
  };
}

int32_t menu_round_list_scroll(uint16_t selected, uint16_t count, int16_t row_h,
                               uint16_t edge_rows) {
  const int32_t max_scroll = PBL_MAX(((int32_t)count - 1 - (2 * edge_rows)) * row_h, 0);
  const int32_t target = PBL_MAX(((int32_t)selected - edge_rows) * row_h, 0);
  return PBL_MIN(target, max_scroll);
}

//! \a num / \a den rounded to the nearest integer
static int32_t prv_round_div(int64_t num, int64_t den) {
  return (int32_t)((num >= 0) ? ((num + den / 2) / den) : -((-num + den / 2) / den));
}

//! Sixteenths of a pixel, the banner is placed in, so that what is rounded to pixels moves
//! steadily
#define SUB 16

typedef struct {
  int32_t x;
  int32_t y;
} SubPoint;

static SubPoint prv_sub(GPoint point) {
  return (SubPoint){point.x * SUB, point.y * SUB};
}

static int16_t prv_pixel(int32_t sub) {
  return (int16_t)prv_round_div(sub, SUB);
}

//! \a point turned counterclockwise round \a middle by the angle of \a cos and \a sin, then moved
//! \a sink further out the way the angle points from the middle up
static SubPoint prv_turn(SubPoint middle, SubPoint point, int32_t cos, int32_t sin, int32_t sink) {
  const int64_t dx = point.x - middle.x;
  const int64_t dy = point.y - middle.y;
  return (SubPoint){
    middle.x + prv_round_div((dx * cos) + (dy * sin) - ((int64_t)sink * sin), TRIG_MAX_RATIO),
    middle.y + prv_round_div((dy * cos) - (dx * sin) - ((int64_t)sink * cos), TRIG_MAX_RATIO),
  };
}

//! Whether a box \a half_w by \a half_h either side of \a middle is inside the circle at
//! \a center of \a radius
static bool prv_box_in_circle(SubPoint middle, int64_t half_w, int64_t half_h, SubPoint center,
                              int64_t radius) {
  const int64_t dx = PBL_ABS(middle.x - center.x) + half_w;
  const int64_t dy = PBL_ABS(middle.y - center.y) + half_h;
  return ((dx * dx) + (dy * dy)) <= (radius * radius);
}

//! Scales of a content box, in 1/256ths
#define CONTENT_SCALE_ONE 256

//! The banner's circle and the display's
typedef struct {
  SubPoint center;
  int64_t radius;
  SubPoint middle;
  int64_t display_r;
} BannerCircles;

//! How far, up to CONTENT_SCALE_ONE, a box of \a size around \a box_middle can be scaled and stay
//! inside both \a circles, or -1 if not even its middle can
static int32_t prv_fit_scale(const BannerCircles *circles, SubPoint box_middle, GSize size) {
  int32_t low = -1;
  int32_t high = CONTENT_SCALE_ONE + 1;
  while ((high - low) > 1) {
    const int32_t scale = (low + high) / 2;
    const int64_t half_w = ((int64_t)size.w * SUB * scale) / (2 * CONTENT_SCALE_ONE);
    const int64_t half_h = ((int64_t)size.h * SUB * scale) / (2 * CONTENT_SCALE_ONE);
    if (prv_box_in_circle(box_middle, half_w, half_h, circles->center, circles->radius) &&
        prv_box_in_circle(box_middle, half_w, half_h, circles->middle, circles->display_r)) {
      low = scale;
    } else {
      high = scale;
    }
  }
  return low;
}

bool menu_round_banner(GSize display, int16_t radius, int16_t top, int16_t cap_h, GRect content,
                       int16_t drop, MenuRoundBanner *banner) {
  const int64_t display_r = (int64_t)(PBL_MIN(display.w, display.h) / 2) * SUB;
  const int64_t banner_r = (int64_t)radius * SUB;
  const SubPoint middle = prv_sub(GPoint(display.w / 2, display.h / 2));
  // The content's middle, in sixteenths, for an odd size too
  const SubPoint rest_content = {
    (content.origin.x * SUB) + ((content.size.w * SUB) / 2),
    (content.origin.y * SUB) + ((content.size.h * SUB) / 2),
  };
  const SubPoint rest_center = prv_sub(GPoint(display.w / 2, top + cap_h - radius));
  SubPoint center = rest_center;
  SubPoint content_middle = rest_content;
  // Up off the top, the content goes as it is
  int32_t half_w = (content.size.w * SUB) / 2;
  int32_t half_h = (content.size.h * SUB) / 2;
  if (drop <= 0) {
    center.y += drop * SUB;
    content_middle.y += drop * SUB;
  } else {
    // As far round as the list has taken it down towards the bottom of the display, linearly so
    // it keeps to the rows' curve, and as far out of the display
    const int32_t distance = PBL_MAX(display.h - top, 1);
    const int32_t travel = PBL_MIN((int32_t)drop, distance);
    const int32_t angle = ((TRIG_MAX_ANGLE / 4) * travel) / distance;
    const int32_t sink = ((top + cap_h) * travel * SUB) / distance;
    const int32_t cos = cos_lookup(angle);
    const int32_t sin = sin_lookup(angle);
    center = prv_turn(middle, center, cos, sin, sink);
    content_middle = prv_turn(middle, content_middle, cos, sin, sink);

    // The content is cut down around its middle as the banner narrows past it, from all of it at
    // rest, in proportion to how large a box fits inside the banner and the display there now
    const BannerCircles rest = {rest_center, banner_r, middle, display_r};
    const BannerCircles now = {center, banner_r, middle, display_r};
    const int32_t rest_scale = PBL_MAX(prv_fit_scale(&rest, rest_content, content.size), 1);
    const int32_t scale = PBL_MAX(prv_fit_scale(&now, content_middle, content.size), 0);
    const int32_t shown = PBL_MIN(scale, rest_scale);
    half_w = (int32_t)(((int64_t)half_w * shown) / rest_scale);
    half_h = (int32_t)(((int64_t)half_h * shown) / rest_scale);
  }
  // Out of view once the circle only touches the display
  const int64_t dx = center.x - middle.x;
  const int64_t dy = center.y - middle.y;
  const int64_t reach = display_r + banner_r;
  if (((dx * dx) + (dy * dy)) >= (reach * reach)) {
    return false;
  }

  const int16_t box_x = prv_pixel(content_middle.x - half_w);
  const int16_t box_y = prv_pixel(content_middle.y - half_h);
  const int16_t content_x = prv_pixel(content_middle.x - ((content.size.w * SUB) / 2));
  const int16_t content_y = prv_pixel(content_middle.y - ((content.size.h * SUB) / 2));
  *banner = (MenuRoundBanner){
    .center = GPoint(prv_pixel(center.x), prv_pixel(center.y)),
    .content = GRect(content_x, content_y, content.size.w, content.size.h),
    .box = GRect(box_x, box_y, prv_pixel(content_middle.x + half_w) - box_x,
                 prv_pixel(content_middle.y + half_h) - box_y),
  };
  return true;
}
