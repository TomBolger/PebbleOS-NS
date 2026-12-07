/* SPDX-FileCopyrightText: 2026 Core Devices LLC */
/* SPDX-License-Identifier: Apache-2.0 */

#pragma once

//! @file menu_layer_round.h
//! Geometry of a MenuLayer's highlight on round displays. Pure functions of screen coordinates,
//! so they can be tested without drawing.

#include <stdbool.h>
#include <stdint.h>

#include <pebble/applib/graphics/gtypes.h>

//! Gap between the ends of the highlight pill and the bezel
#define MENU_ROUND_PILL_BEZEL_MARGIN 4
//! Gap between the highlight pill and the top and bottom of its row
#define MENU_ROUND_PILL_INSET_Y 3
//! Gap between right-aligned cell content, such as a radio button, and the end of its row's pill
#define MENU_ROUND_PILL_END_GAP 7

//! The highlight: a box with rounded corners
typedef struct {
  GRect box;
  int16_t radius;
} MenuRoundShape;

//! The pill over a highlight \a frame, in screen coordinates: inset MENU_ROUND_PILL_INSET_Y from
//! the top and bottom, with fully round ends whose centres stay on a circle concentric with the
//! \a display, so both ends keep MENU_ROUND_PILL_BEZEL_MARGIN, plus \a left_margin on the left,
//! clear of the bezel. The ends keep the radius of a pill \a rest_h tall while the highlight
//! stretches between rows. The pill stays within \a bounds horizontally.
//! @return false if there is no room for a pill
bool menu_round_pill(GSize display, GRect bounds, GRect frame, int16_t rest_h, int16_t left_margin,
                     MenuRoundShape *pill);

//! Where right-aligned content of \a row, in screen coordinates, ends: \a gap inside the right end
//! of the pill the row rests with, over its span from \a top to \a bottom. The ends of the pill
//! keep to a circle concentric with the \a display, so the content of every row follows the curve
//! of the bezel as they do, and stays inside the pill when the row is selected.
int16_t menu_round_row_end_x(GSize display, GRect row, int16_t top, int16_t bottom, int16_t gap);

//! How far past one end a round list may rest so that, with the row at that end, \a end_h tall,
//! selected, its neighbour, \a next_h tall, is in the middle of a frame \a frame_h tall. Resting
//! no further out keeps the selection within a row of the middle, where the screen is wide.
int16_t menu_round_end_space(int16_t frame_h, int16_t end_h, int16_t next_h);

//! How many rows of a round list with the pill fit in its frame
#define MENU_ROUND_VISIBLE_ROWS 5

//! The height of a row of a round list with the pill, \a focused_h tall when selected and
//! \a unfocused_h tall otherwise, in a frame \a frame_h tall: every row is as tall whatever is
//! selected: as tall as MENU_ROUND_VISIBLE_ROWS rows fit, or less if it is shorter selected, plus
//! \a subtitle_h for the subtitle line of a list whose rows have one, so they keep the padding of
//! a single line. A card, taller than that even unselected, or a page, taller than half the frame
//! selected, keeps the height it has selected.
int16_t menu_round_row_height(int16_t frame_h, int16_t focused_h, int16_t unfocused_h,
                              int16_t subtitle_h);

//! Whether a round list, \a content_h tall, fits in a frame \a frame_h tall with \a top_space
//! above it and \a bottom_space below: it then rests in one place whatever is selected
bool menu_round_list_fits(int16_t frame_h, int16_t content_h, int16_t top_space,
                          int16_t bottom_space);

//! Whether a round list, \a content_h tall in a frame \a frame_h tall, goes round past its ends
//! with wrap around on, see list_wrap.h: only when it is longer than the frame. One no longer
//! bounces its highlight to the other end instead, its rows gliding with it to where they rest.
bool menu_round_list_wraps(int16_t frame_h, int16_t content_h);

//! Where a round centre-focused list rests, as the content offset, with the row at \a span_y,
//! \a span_h tall, selected: centred, but stopping \a top_space above the content's top and
//! \a bottom_space below its bottom, the content being \a content_h tall in a frame \a frame_h
//! tall. Content that fits with that space is centred as a whole, see menu_round_list_fits().
int16_t menu_round_rest_offset(int16_t frame_h, int16_t content_h, int16_t span_y, int16_t span_h,
                               int16_t top_space, int16_t bottom_space);

//! How many px along a side arc its ends may move for each px an obstacle on its way to the
//! arc's circle moves, see MenuRoundArcHold
#define MENU_ROUND_ARC_HOLD_SPEED 2

//! A point of a side arc's circle that an obstacle, clear of the circle now, will come within the
//! clearance of after moving \a distance px. The end of the arc on that side keeps within
//! MENU_ROUND_ARC_HOLD_SPEED times that distance, along the arc, of the point, so it draws back
//! ahead of the obstacle instead of jumping back when it gets there.
typedef struct {
  int32_t angle; //!< Clockwise from the top
  int16_t distance;
} MenuRoundArcHold;

//! What a side arc keeps clear of, see menu_round_side_arc()
typedef struct {
  //! Boxes of pixels, in screen coordinates, whose centres the arc's middle line keeps
  //! \a clearance from
  const GRect *boxes;
  uint16_t num_boxes;
  int16_t clearance;
  const MenuRoundArcHold *holds;
  uint16_t num_holds;
} MenuRoundArcObstacles;

//! The arc of a circle concentric with the \a display, \a radius big, beside the rows from \a top
//! to \a bottom in screen coordinates, on the display's left side, or its \a right, as angles
//! clockwise from the top for graphics_fill_radial_internal(). It runs from the middle of that
//! side, or the end of the rows nearest it, towards the top and bottom until it would come within
//! the clearance of one of the \a obstacles, if any, so no part of it lies beyond one.
//! @return false if no part of the arc is beside the rows clear of them
bool menu_round_side_arc(GSize display, int16_t radius, int16_t top, int16_t bottom, bool right,
                         const MenuRoundArcObstacles *obstacles, int32_t *angle_start,
                         int32_t *angle_end);

//! Whether \a box, in screen coordinates, keeps \a clearance from the whole circle of \a radius
//! concentric with the \a display, from the circle to its pixels' centres. If not, \a angle is
//! set to where on the circle it comes nearest, clockwise from the top.
bool menu_round_arc_clears(GSize display, int16_t radius, int16_t clearance, GRect box,
                           int32_t *angle);

//! The shape \a progress thousandths of the way from \a from to \a to: the box in between, its
//! corners as round as half its shorter side. A pill and a circle are both such boxes, so every
//! step is a single pill or circle. Past either end, when \a progress overshoots 0 to 1000, the
//! shape keeps its size and only its centre carries on.
MenuRoundShape menu_round_morph(const MenuRoundShape *from, const MenuRoundShape *to,
                                int32_t progress);

//! Scroll position of a list of \a count rows \a row_h tall, with \a selected selected, whose
//! first row starts \a edge_rows rows above the middle: the selection walks down to the middle,
//! the list then scrolls under it and stops with the last row \a edge_rows rows below the middle.
int32_t menu_round_list_scroll(uint16_t selected, uint16_t count, int16_t row_h,
                               uint16_t edge_rows);

//! Scroll position of such a list moved \a dy by a finger from \a from: 1:1 within its ends, and
//! past them rubber-banded as touch lists are, following at half the finger's speed at first and no
//! further than a sixth of \a frame_h. A list that fits, with \a max_scroll 0, doesn't move.
int32_t menu_round_list_drag(int32_t from, int32_t dy, int32_t max_scroll, int16_t frame_h);

//! Where such a list comes to rest from scroll position \a pos: lined up as Up and Down leave it,
//! on the nearest row, within its ends
int32_t menu_round_list_rest(int32_t pos, int32_t max_scroll, int16_t row_h);

//! Where a highlight dragged with such a list is, from the middle, with the list at \a pos: on the
//! row it was on, \a highlight_from from the middle, with the list at \a from, until that row goes
//! further out than the first and last rows rest, \a edge_rows rows from the middle, where it stays
int32_t menu_round_list_highlight_at(int32_t highlight_from, int32_t from, int32_t pos,
                                     int16_t row_h, uint16_t edge_rows);

//! The row of such a list under a highlight \a highlight_y from the middle, with the list at \a pos
uint16_t menu_round_list_row_at(int32_t highlight_y, int32_t pos, int16_t row_h, uint16_t edge_rows,
                                uint16_t count);

//! A banner over a round list: the cap of a circle hanging into the top of the display
typedef struct MenuRoundBanner {
  //! The middle of the circle
  GPoint center;
  //! Where the banner's content is
  GRect content;
  //! The part of the content that shows: all of it at rest, cut down around its middle as the
  //! banner narrows past it
  GRect box;
} MenuRoundBanner;

//! Where the banner of a round list is, in a \a display's coordinates, as the list has taken it
//! \a drop below where it rests. At rest it hangs into the display from above it, its edge
//! \a cap_h below \a top, where the list's top rests: the top of the display, or lower for a list
//! short enough to be centred whole. It is a circle of \a radius, with its \a content, where that
//! is at rest. Taken up, it goes off the top with the list. Taken down, it turns round the middle
//! of the display the way the ends of the rows move along the bezel, counterclockwise down the
//! left side, sinking out of the display as it does: a quarter turn and out of view once the list
//! has taken its top to the bottom of the display. Its content turns with it, and is cut down to
//! nothing, in proportion to how much less of a box like it fits inside the banner and the
//! display than at rest.
//! @return false if no part of the banner is on the display
bool menu_round_banner(GSize display, int16_t radius, int16_t top, int16_t cap_h, GRect content,
                       int16_t drop, MenuRoundBanner *banner);
