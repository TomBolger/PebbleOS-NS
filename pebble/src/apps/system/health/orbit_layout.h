/* SPDX-FileCopyrightText: 2026 Core Devices LLC */
/* SPDX-License-Identifier: Apache-2.0 */

#pragma once

//! @file orbit_layout.h
//! Geometry of the Health app: on round the orbit sidebar and the section bubbles on it, on rect
//! the tab at the top the section bubbles roll through; the rings round the bezel and the week
//! rows. Pure functions of screen coordinates, so they can be tested without drawing.

#include "data.h"

#include <stdbool.h>
#include <stdint.h>

#include <pebble/applib/graphics/gtypes.h>
#include <pebble/applib/platform.h>
#include <pebble/applib/ui/menu_layer_round.h>
#include <pebble/apps/system/timeline/list_layout.h>
#include <pebble/services/timeline/notification_layout.h>

//! Whether the Health app has the workouts, in place of the Workout app: on round. On rect the
//! Workout app keeps them, with its heart rate page.
#define HEALTH_ORBIT_WORKOUT PBL_ROUND

#if PBL_ROUND
//! The orbit sidebar is the round timeline's sidebar: the notification banner's circle hanging off
//! the right of the display as deep as the banner hangs off the top, with the timeline's notch in
//! its edge, as the timeline cuts it at the display's default text size
#define HEALTH_ORBIT_RADIUS       BANNER_CIRCLE_RADIUS
#define HEALTH_ORBIT_CENTER_INSET LAYOUT_TOP_BANNER_CENTER_Y_ROUND
#define HEALTH_ORBIT_NOTCH_WIDTH  10
#define HEALTH_ORBIT_NOTCH_HEIGHT 40

//! Radius of the selected section's bubble, at the notch
#define HEALTH_ORBIT_SELECTED_RADIUS 17
//! Space between the tip of the notch and the selected section's bubble
#define HEALTH_ORBIT_NOTCH_GAP 3

//! The section bubbles orbit the sidebar's center, the selected one the gap clear of the notch
#define HEALTH_ORBIT_BUBBLE_DISTANCE                                         \
  (HEALTH_ORBIT_RADIUS - HEALTH_ORBIT_NOTCH_WIDTH - HEALTH_ORBIT_NOTCH_GAP - \
   HEALTH_ORBIT_SELECTED_RADIUS)
//! Length of the orbit, all the way round, mostly off the display: a full turn, with pi as
//! 355 / 113, rounded
#define HEALTH_ORBIT_LENGTH ((2 * 355 * HEALTH_ORBIT_BUBBLE_DISTANCE + 113 / 2) / 113)
#else
//! The tab at the top of the rect display: the round banner in small, a circle hanging off the
//! top, the selected section's bubble in it below the up arrow
#define HEALTH_TAB_RADIUS            40
#define HEALTH_TAB_DEPTH             36
//! The bubble in the tab, the gap clear of its edge at the bottom
#define HEALTH_ORBIT_SELECTED_RADIUS 11
#define HEALTH_ORBIT_NOTCH_GAP       3
//! Rows the bubbles in the tab are apart as they roll through it, one step of the orbit
#define HEALTH_TAB_ROLL              (2 * HEALTH_TAB_RADIUS - HEALTH_TAB_DEPTH)
//! Rows of the up arrow in the tab above the bubble, and of the down arrow above the bottom ring
#define HEALTH_TAB_ARROW_TOP         2
#define HEALTH_ARROW_HEIGHT          7
#define HEALTH_ARROW_BOTTOM          24
//! The rings round the rect bezel turn their corners about centers this far in from the display's
//! edges, whatever their size, so the rings inside others keep as far from them all round
#define HEALTH_RECT_RING_CORNER      25
#endif
//! Distance along the orbit between the bubbles of neighbouring sections, which at rest are 42
//! rows apart
#define HEALTH_ORBIT_STEP 43

//! Days further along the orbit than this from the one it is on have no bubble, being out of sight
#define HEALTH_ORBIT_DAY_REACH (2 * HEALTH_ORBIT_STEP)
//! Most sections on the orbit
#define HEALTH_ORBIT_NUM_SECTIONS 4
//! Kinds of workout to start from the Workout section: run, walk and open workout
#define HEALTH_WORKOUT_NUM_KINDS 3

//! Space kept between the round end of a ring and the sidebar, or the tab
#define HEALTH_RING_GAP 4

//! The week rows: the first one's top, the rows' pitch and the height of their pills
#define HEALTH_WEEK_ROW_TOP    PBL_IF_ROUND_ELSE(79, 54)
#define HEALTH_WEEK_ROW_PITCH  23
#define HEALTH_WEEK_ROW_HEIGHT 20
#if !PBL_ROUND
//! Space between the rect's week rows and the sides of the display
#define HEALTH_WEEK_ROW_INSET 6
#endif

//! The rows below the banner the sidebar turns into: the week of a section, the kinds of workout
//! to start, or the measures of the workout going on
typedef enum HealthOrbitList {
  HealthOrbitListWeek,
  HealthOrbitListWorkoutKinds,
  HealthOrbitListWorkout,
} HealthOrbitList;

//! Most rows a list has
#define HEALTH_ORBIT_LIST_MAX_ROWS 7

//! The kinds of workout: three tall rows, room for each kind's icon
#define HEALTH_WORKOUT_KIND_ROW_TOP    PBL_IF_ROUND_ELSE(84, 62)
#define HEALTH_WORKOUT_KIND_ROW_PITCH  46
#define HEALTH_WORKOUT_KIND_ROW_HEIGHT 38

//! The workout's measures are on the week's rows below the two its time takes, narrowed to a
//! column clear of the bezel and the bubbles of the buttons
#define HEALTH_WORKOUT_FIRST_ROW 2
#define HEALTH_WORKOUT_MAX_ROWS  (HEALTH_ORBIT_LIST_MAX_ROWS - HEALTH_WORKOUT_FIRST_ROW)

//! The bubbles of the buttons on the workout, level with the buttons on the right as the round
//! action bar's icons are: pause and resume by Select, at the middle, and end by Down, its icon's
//! height and margin above the bottom; the space they keep from the bezel, and the rows from them
#define HEALTH_WORKOUT_BUTTON_RADIUS      15
#define HEALTH_WORKOUT_BUTTON_ICON_HEIGHT 18
#define HEALTH_WORKOUT_BUTTON_ICON_MARGIN \
  PBL_PLATFORM_SWITCH(PBL_PLATFORM_TYPE_CURRENT, 24, 24, 53, 24, 45, 24, 80)
#define HEALTH_WORKOUT_BUTTON_BEZEL_GAP 5
#define HEALTH_WORKOUT_BUTTON_ROWS_GAP  6

#if PBL_ROUND
//! The sidebar with a notch \a notch_width deep, as the round timeline fills it a row at a time on
//! the right of the \a display. Turned a quarter round, the same circle is the banner at the top,
//! filled a column at a time.
TimelineListSidebar health_orbit_sidebar(GSize display, int16_t notch_width);

//! Depth of the notch with the sidebar turned by \a turn: all of it on the right, closing as the
//! sidebar turns to the top, where the banner has none.
int16_t health_orbit_notch_width(int32_t turn);

//! Center of the sidebar's circle with the sidebar turned by \a turn about the middle of the
//! \a display, clockwise, a negative quarter turn taking it to the top.
GPoint health_orbit_center(GSize display, int32_t turn);

//! Turns \a point by \a angle about the middle of the \a display, clockwise, which on an even
//! display is between its middle pixels, so a quarter turn maps the display onto itself.
GPoint health_orbit_turn(GSize display, GPoint point, int32_t angle);

//! \a offset along the orbit taken the shorter way round, from minus to plus half its length.
int16_t health_orbit_wrap_offset(int16_t offset);

//! Angle round the sidebar's center from its middle row to where its edge meets the edge of the
//! \a display, above and below: as far as a line from its center turns across what shows of it.
int32_t health_orbit_sidebar_reach(GSize display);
#else
//! Center of the circle the rect's tab is part of, above the top of the \a display
GPoint health_orbit_tab_center(GSize display);

//! Center of the bubble at rest in the tab
GPoint health_orbit_tab_bubble_center(GSize display);

//! Length all the way round the middle of a ring round the rect bezel, \a outer in from the edge
//! of the \a display and \a thickness thick, its corners round about the same centers whatever
//! \a outer is
int32_t health_orbit_rect_ring_length(GSize display, int16_t outer, int16_t thickness);

//! A piece of a band of a ring round the rect bezel: a box along one of its sides, or a corner of
//! it about \a center from \a angle_from to \a angle_to, clockwise from the top
typedef struct HealthRectRingPiece {
  bool corner;
  GRect box;
  GPoint center;
  int16_t inner_radius;
  int16_t outer_radius;
  int32_t angle_from;
  int32_t angle_to;
} HealthRectRingPiece;

//! Most pieces a stretch of a ring is in: its four sides, the top's two halves, and its corners
#define HEALTH_RECT_RING_MAX_PIECES 9

//! The pieces of the band of a ring round the rect bezel from \a from to \a to along its middle,
//! clockwise from the top middle of the \a display
//! @return Number of pieces
int health_orbit_rect_ring_pieces(GSize display, int16_t outer, int16_t thickness, int32_t from,
                                  int32_t to, HealthRectRingPiece pieces_out[]);

//! The point \a at along the middle of a ring round the rect bezel, as precise drawing has it, and
//! the way the ring runs on there, as an angle clockwise from the top
GPointPrecise health_orbit_rect_ring_point(GSize display, int16_t outer, int16_t thickness,
                                           int32_t at, int32_t *angle_out);
#endif

//! Tip of the sidebar's notch with the sidebar turned by \a turn, as deep as it is there; on rect,
//! the bottom of the tab, which does not turn.
GPoint health_orbit_notch_tip(GSize display, int32_t turn);

//! Center of a section bubble \a offset along the orbit below the notch, round the sidebar's
//! center as the timeline's pin icons are, with the sidebar turned by \a turn. HEALTH_ORBIT_LENGTH
//! along is all the way round, back where it started. On rect, below the bubble at rest in the
//! tab, a step along for each HEALTH_TAB_ROLL rows, as through a window on the orbit.
GPoint health_orbit_bubble_center(GSize display, int16_t offset, int32_t turn);

//! \a offset along an orbit \a length long taken the shorter way round, from minus to plus half
//! its length.
int16_t health_orbit_wrap_offset_in(int16_t offset, int16_t length);

//! Where text runs across the rows from \a top to \a bottom inside a ring whose inside is
//! \a inner_radius from the middle of the \a display, clear of the sidebar; none on rows that are
//! not all inside the ring. On rect, \a inner_radius is how far in from the bezel the ring's
//! inside is.
GRangeHorizontal health_orbit_text_range(GSize display, int16_t inner_radius, int16_t top,
                                         int16_t bottom);

//! The middle of the usable part of the display, between the inside of a ring \a inner_radius from
//! the middle of the \a display and the sidebar's edge: an arc of the circle centered midway
//! between the middle of the display and the sidebar's center, its radius midway between the ring's
//! inside and the sidebar's. Text and the shapes beside it are centered on it, row by row. On rect,
//! the middle of the display.
//! @return The arc's column on \a row
int16_t health_orbit_middle_x(GSize display, int16_t inner_radius, int16_t row);

//! Angles a ring round the bezel, \a outer_radius from the middle of the \a display and
//! \a thickness thick, ends at for its round ends to keep HEALTH_RING_GAP from the sidebar. It runs
//! clockwise from \a start_out, below the sidebar, round the left to \a end_out, above it, past a
//! full turn. On rect, \a outer_radius is how far in from the bezel the ring's outside is, and
//! the ring runs clockwise from the right of the tab round to its left, its ends lengths along the
//! ring's middle from the top middle of the display.
void health_orbit_ring_angles(GSize display, int16_t outer_radius, int16_t thickness,
                              int32_t *start_out, int32_t *end_out);

//! Angle a ring from \a start to \a end sweeps for \a value of \a full, from none to all of it.
int32_t health_orbit_ring_sweep(int32_t start, int32_t end, int32_t value, int32_t full);

//! Angles from a ring's start a stretch of its value from \a from to \a to covers, of \a full, as
//! far as the ring has swept, to \a sweep: a ring of progress has the value in the order it came,
//! the steps of a walk where the day's steps were at as it went, so the stretch is where it
//! happened along the fill.
//! @return Whether any of it shows
bool health_orbit_ring_span(int32_t start, int32_t end, int32_t full, int32_t sweep, int32_t from,
                            int32_t to, int32_t *from_out, int32_t *to_out);

//! Columns from a bar's start a stretch of its value from \a from to \a to covers, the bar's fill
//! \a fill_width wide for \a value, as for a ring.
//! @return Whether any of it shows
bool health_orbit_bar_span(int16_t fill_width, int32_t value, int32_t from, int32_t to,
                           int16_t *from_out, int16_t *to_out);

//! A list's pill \a height tall centered on \a center_y: on round a round menu's pill, its ends
//! following the bezel, on rect across the display, inset from its sides
//! @return false if the row has no room for a pill
bool health_orbit_pill(GSize display, int16_t center_y, int16_t height, MenuRoundShape *pill);

//! Center row of week row \a index, counted from the top.
int16_t health_orbit_week_row_center_y(int index);

//! The pill of week row \a index, as a round menu's pill on that row, its ends following the bezel.
//! @return false if the row has no room for a pill
bool health_orbit_week_row(GSize display, int index, MenuRoundShape *pill);

//! The pill of week row \a index with the rows moved up by \a scroll, as for
//! health_orbit_week_row().
bool health_orbit_week_row_scrolled(GSize display, int index, int16_t scroll, MenuRoundShape *pill);

//! Rows of the week the selection walks down before the days scroll up under it: to the middle row
#define HEALTH_WEEK_EDGE_ROWS 3

//! The day on the week's top row with the day \a selected of \a num_days selected: the selection
//! walks down to the middle row as a round list's does, the days then scroll up under it, and it
//! walks on down from the middle with the oldest day on the bottom row.
int health_orbit_week_top_day(int selected, int num_days);

//! Center of the bubble of the button by Select, or by Down if \a down, on the workout.
GPoint health_orbit_workout_button_center(GSize display, bool down);

//! The columns the workout's rows all span, one above the other: the widest that every row's pill
//! has room for, clear of the bezel and the rows' gap from the bubbles of the buttons.
GRangeHorizontal health_orbit_workout_rows_span(GSize display);

//! The frame the round menu insets the pill of the kind of workout \a index from, as a MenuLayer's
//! row is
GRect health_orbit_kind_row_frame(GSize display, int index);

//! How far the orbit turns to swap the sections' bubbles for the days' and back, with
//! \a sections_below the section on the notch: as little as keeps each set out of sight while the
//! other shows, the days in reach coming a step after the last section, as if on one string, so
//! they pass the notch as quickly as the sections do
int16_t health_orbit_swap(int sections_below);

//! Number of rows of \a list
int health_orbit_list_num_rows(HealthOrbitList list);

//! The pill of row \a index of \a list, a round menu's pill on its row, its ends following the
//! bezel.
//! @return false if the list has no such row, or it has no room for a pill
bool health_orbit_list_row(GSize display, HealthOrbitList list, int index, MenuRoundShape *pill);
