/* SPDX-FileCopyrightText: 2026 Core Devices LLC */
/* SPDX-License-Identifier: Apache-2.0 */

#include "orbit_view.h"

#include "hr_detail_card.h"
#include "orbit_card.h"
#include "orbit_draw.h"
#include "orbit_layout.h"
#include "orbit_week.h"
#include "orbit_workout.h"

#include <string.h>

#include <pbl/i18n/i18n.h>
#include <pbl/util/math.h>
#include <pbl/util/size.h>
#include <pbl/util/trig.h>

#include <pebble/applib/app_launch_button.h>
#include <pebble/applib/app_launch_reason.h>
#include <pebble/applib/app_malloc.h>
#include <pebble/applib/app_timer.h>
#include <pebble/applib/graphics/gdraw_command_image.h>
#include <pebble/applib/graphics/gdraw_command_transforms.h>
#include <pebble/applib/graphics/gpath.h>
#include <pebble/applib/graphics/graphics.h>
#include <pebble/applib/graphics/graphics_private.h>
#include <pebble/applib/ui/animation_interpolate.h>
#include <pebble/applib/ui/animation_timing.h>
#include <pebble/applib/ui/app_window_stack.h>
#include <pebble/applib/ui/property_animation.h>
#include <pebble/applib/ui/ui.h>
#include <pebble/apps/system/timeline/animations.h>
#include <pebble/apps/system/workout/utils.h>
#include <pebble/services/activity/activity_private.h>
#include <pebble/services/activity/workout_service.h>
#include <pebble/services/timeline/health_layout.h>
#include <resource/resource_ids.auto.h>

#if HEALTH_ORBIT_VIEW

//! The section bubbles: the selected one at the notch, HEALTH_ORBIT_SELECTED_RADIUS big and white
//! with the section's icon in its color, the others black with their icon in their color
#define NEIGHBOUR_BUBBLE_RADIUS 12
#define SELECTED_ICON_SIZE      PBL_IF_ROUND_ELSE(21, 15)

//! The kinds of workout's icons, on the rows to start one
#define KIND_ICON_SIZE 28

//! The crown by the best day of the week
#define CROWN_SIZE GSize(13, 11)

//! A quarter turn of the sidebar, back from the right to the top
#define QUARTER_TURN (TRIG_MAX_ANGLE / 4)

//! How the app was opened, which sets the sections' order round the orbit and what Up and Down do
//! past its ends
typedef enum HealthOrbitLaunch {
  //! From the launcher: Workout, Today, Steps and Sleep from the top, wrapping round past the ends
  HealthOrbitLaunchLauncher,
  //! A quick launch with Up: Today at the bottom, Steps, Sleep and Workout above it, stopping at
  //! Workout, and Down on Today leaving the app
  HealthOrbitLaunchQuickUp,
  //! A quick launch with Down: Today at the top, Steps, Sleep and Workout below it, stopping at
  //! Workout, and Up on Today leaving the app
  HealthOrbitLaunchQuickDown,
  HealthOrbitLaunchCount,
} HealthOrbitLaunch;

//! The sections round the orbit from the top, each way the app is opened. On rect the Workout app
//! keeps the workouts, and Heart is where Workout is on round, past Sleep, wherever there is a
//! heart rate monitor.
static const HealthOrbitSection s_orbit_order[HealthOrbitLaunchCount][HEALTH_ORBIT_NUM_SECTIONS] = {
#if PBL_ROUND
  [HealthOrbitLaunchLauncher] =
      {HealthOrbitSectionWorkout, HealthOrbitSectionToday, HealthOrbitSectionSteps,
       HealthOrbitSectionSleep},
  [HealthOrbitLaunchQuickUp] =
      {HealthOrbitSectionWorkout, HealthOrbitSectionSleep, HealthOrbitSectionSteps,
       HealthOrbitSectionToday},
  [HealthOrbitLaunchQuickDown] = {
    HealthOrbitSectionToday, HealthOrbitSectionSteps, HealthOrbitSectionSleep,
    HealthOrbitSectionWorkout
  },
#else
  [HealthOrbitLaunchLauncher] =
      {HealthOrbitSectionToday, HealthOrbitSectionSteps, HealthOrbitSectionSleep,
       HealthOrbitSectionHeart},
  [HealthOrbitLaunchQuickUp] =
      {HealthOrbitSectionHeart, HealthOrbitSectionSleep, HealthOrbitSectionSteps,
       HealthOrbitSectionToday},
  [HealthOrbitLaunchQuickDown] = {
    HealthOrbitSectionToday, HealthOrbitSectionSteps, HealthOrbitSectionSleep,
    HealthOrbitSectionHeart
  },
#endif
};

//! Whether the watch has \a section to show
static bool prv_has_section(HealthOrbitSection section) {
  if (section == HealthOrbitSectionHeart) {
#ifdef CONFIG_HRM
    return activity_is_hrm_present();
#else
    return false;
#endif
  }
  return true;
}

struct HealthOrbitView {
  Window window;
  Layer layer;
  HealthData *health_data;
  //! The section's icon on the selected bubble, or nullptr if it has none
  GDrawCommandImage *icons[HealthOrbitSectionCount];
  GDrawCommandImage *crown;
  //! Section of the card shown, or coming in; with the days, the section they were opened from
  HealthOrbitSection section;
  HealthOrbitCard card;
  //! The card going out as another comes in
  HealthOrbitCard leaving;
  bool leaving_shown;
  //! Section whose colors the background has
  HealthOrbitSection color_section;
  //! Section whose color the sidebar had as the orbit started turning, as the section's color
  //! sweeps in over it
  HealthOrbitSection sidebar_from;
  //! When in the transition the background takes the new colors, the new card's rings their tracks
  //! from the leaving card's, and whether they have
  uint32_t color_swap_ms;
  bool colors_swapped;
  Animation *animation;
  //! How the app was opened: the sections' order, and what Up and Down do past its ends
  HealthOrbitLaunch launch;
  //! The sections round the orbit from the top, as the app was opened, those the watch has
  HealthOrbitSection order[HEALTH_ORBIT_NUM_SECTIONS];
  int num_sections;

  //! How far along the orbit the sections have turned, HEALTH_ORBIT_STEP per section from the
  //! top one, which is past a full turn when it goes on round to wrap
  int16_t orbit_offset;
  //! The turn of the orbit the sidebar's color sweeps in with: the sections', the days', or the
  //! swap between them, where it turns from and to, and whether as for Down, the bubbles coming up
  //! from below
  int16_t *orbit_motion;
  int16_t orbit_from;
  int16_t orbit_target;
  bool orbit_down;
  //! Angle the sidebar is turned by, back to the top as the week shows
  int16_t turn;
  //! Radius of the bubbles of the sections away from the notch
  int16_t neighbour_radius;

  //! Whether a day's card shows, chosen on the orbit of days in place of the sections, or is
  //! coming in
  bool days;
  //! Day shown, how many days before today, or coming in
  int16_t day;
  //! What a day before today shows, the card's and the leaving card's in turn, and which is the
  //! card's
  HealthDayData day_data[2];
  uint8_t day_slot;
  //! How far along the orbit the days have turned, HEALTH_ORBIT_STEP per day from today
  int16_t day_offset;
  //! How far the orbit has turned clockwise from the sections to the days, to prv_swap()
  int16_t swap;

  //! Whether the week of the section shows, in place of its card, or is coming in, or one of the
  //! workout's screens below the banner as the week is, and which
  bool week;
  HealthOrbitList list;
  //! What the workout screens show, and the icons of the kinds of workout
  HealthOrbitWorkoutScreen workout;
  GDrawCommandImage *kind_icons[HEALTH_WORKOUT_NUM_KINDS];
  //! The Workout card's large run shoe
  GDrawCommandImage *run_icon;
  //! Ticks every second the Workout section shows, to read the workout going on, and to count down
  //! to one
  AppTimer *workout_timer;
  //! Row of the week selected, the one it was on as the selection moves, and how far it has
  //! moved, down the rows from it; for the kinds of workout, how long it has been moving
  int16_t week_selection;
  int16_t selection_from;
  int16_t selection_travel;
  //! The week's day on its top row, the one that was as the days scroll, and how far up they have
  //! scrolled from today's
  int16_t list_top;
  int16_t list_top_from;
  int16_t list_scroll;
  //! Whether the card and the week are drawn, both as one turns into the other
  bool card_shown;
  bool week_shown;
  //! How far each row of the week has come from where it leaves the notch, or ROW_AT_REST
  int16_t row_travel[HEALTH_ORBIT_LIST_MAX_ROWS];
  GPoint row_start[HEALTH_ORBIT_LIST_MAX_ROWS];
  //! How far the line above the rows is below where it rests
  int16_t week_header_offset_y;
#if !PBL_ROUND
  //! How far the up and down arrows are out of their slots, to HEALTH_ARROW_HEIGHT
  int16_t arrow_up;
  int16_t arrow_down;
#endif
};

//! A week row where it rests
#define ROW_AT_REST INT16_MAX

_Static_assert(HealthOrbitSectionCount <= HEALTH_ORBIT_NUM_SECTIONS + 1, "orbit sections");
_Static_assert(HEALTH_ORBIT_WEEK_NUM_ROWS <= HEALTH_ORBIT_LIST_MAX_ROWS, "week rows");

//! Place of \a section round the orbit from the top, as the app was opened
static int prv_position(const HealthOrbitView *view, HealthOrbitSection section) {
  for (int i = 0; i < view->num_sections; i++) {
    if (view->order[i] == section) {
      return i;
    }
  }
  return 0;
}

//! Length of the orbit, all the way round: on round round the sidebar, on rect a step a section, so
//! the tab rolls a step to wrap round
static int16_t prv_orbit_length(const HealthOrbitView *view) {
  return PBL_IF_ROUND_ELSE(HEALTH_ORBIT_LENGTH, view->num_sections * HEALTH_ORBIT_STEP);
}

//! How far the orbit turns to swap the sections for the days opened from the section on it
static int16_t prv_swap(const HealthOrbitView *view) {
#if PBL_ROUND
  return health_orbit_swap(view->num_sections - 1 - prv_position(view, view->section));
#else
  // The tab shows the bubble on the notch alone, so the day's comes right after the section's
  return HEALTH_ORBIT_STEP;
#endif
}

//! A section's card at rest
static void prv_init_section_card(HealthOrbitView *view, HealthOrbitCard *card,
                                  HealthOrbitSection section) {
  health_orbit_card_init(card, section, nullptr);
  card->run_icon = view->run_icon;
}

//! Whether the days were opened from the section's week, to go back to
static bool prv_days_from_week(const HealthOrbitView *view) {
  return view->days && health_orbit_week_has_section(view->section);
}

//! The card of the day: the section's, today's as it is at rest, a day before it filled with the
//! day read
static void prv_init_day_card(HealthOrbitView *view, HealthOrbitCard *card) {
  health_orbit_card_init(card, view->section,
                         (view->day > 0) ? &view->day_data[view->day_slot] : nullptr);
}

////////////////////////////////////////////////////////////////////////////////////////////////////
// The sidebar and the orbit

static uint32_t prv_icon_resource(HealthOrbitSection section) {
  switch (section) {
    case HealthOrbitSectionSteps:
      return RESOURCE_ID_ACTIVITY_TINY;
    case HealthOrbitSectionSleep:
      return RESOURCE_ID_MOON_TINY;
    case HealthOrbitSectionWorkout:
    case HealthOrbitSectionToday:
    case HealthOrbitSectionHeart:
    case HealthOrbitSectionCount:
      break;
  }
  return RESOURCE_ID_INVALID;
}

//! A resource's image in RAM, to recolor and scale: a system resource may be read in place from
//! flash, which cannot be written
static GDrawCommandImage *prv_create_editable_image(uint32_t resource) {
  GDrawCommandImage *mapped = gdraw_command_image_create_with_resource(resource);
  if (!mapped) {
    return nullptr;
  }
  GDrawCommandImage *image = gdraw_command_image_clone(mapped);
  gdraw_command_image_destroy(mapped);
  return image;
}

//! Scales \a icon to fit a square \a size big, keeping its shape
static void prv_scale_to_fit(GDrawCommandImage *icon, int16_t size) {
  const GSize bounds = gdraw_command_image_get_bounds_size(icon);
  if (bounds.w <= 0 || bounds.h <= 0) {
    return;
  }
  const int16_t longest = PBL_MAX(bounds.w, bounds.h);
  gdraw_command_image_scale(icon, GSize((bounds.w * size + longest / 2) / longest,
                                        (bounds.h * size + longest / 2) / longest));
}

//! The section's icon, as big as \a size: its lines in the section's color, for a selected bubble
static GDrawCommandImage *prv_create_icon(HealthOrbitSection section, int16_t size) {
  const uint32_t resource = prv_icon_resource(section);
  if (resource == RESOURCE_ID_INVALID) {
    return nullptr;
  }
  GDrawCommandImage *icon = prv_create_editable_image(resource);
  if (!icon) {
    return nullptr;
  }
  GDrawCommandList *list = gdraw_command_image_get_command_list(icon);
  const GColor color = health_orbit_section_color(section);
  gdraw_command_list_replace_color(list, GColorBlack, color);
  gdraw_command_image_scale(icon, GSize(size, size));
  return icon;
}

//! A kind of workout's icon \a width wide, its lines in \a color, the rest clear
static GDrawCommandImage *prv_create_kind_icon(ActivitySessionType type, int16_t width,
                                               GColor color) {
  const uint32_t resource = (type == ActivitySessionType_Run)    ? RESOURCE_ID_WORKOUT_APP_RUN
                            : (type == ActivitySessionType_Walk) ? RESOURCE_ID_WORKOUT_APP_WALK
                                                                 : RESOURCE_ID_WORKOUT_APP_WORKOUT;
  GDrawCommandImage *icon = prv_create_editable_image(resource);
  if (!icon) {
    return nullptr;
  }
  GDrawCommandList *list = gdraw_command_image_get_command_list(icon);
  gdraw_command_list_replace_color(list, GColorWhite, GColorClear);
  gdraw_command_list_replace_color(list, GColorBlack, color);
  prv_scale_to_fit(icon, width);
  return icon;
}

#if PBL_ROUND
//! Fills from \a start to \a end, in eighths of a pixel, along row \a at, or column \a at if
//! \a columns, in \a color, the pixels at the ends blended with what is there as far as the span
//! covers them
static void prv_fill_span(GContext *ctx, bool columns, int16_t at, int32_t start, int32_t end,
                          GColor color) {
  if (end - start < 8) {
    // Less than a pixel: the pixel it is in, as much as it covers
    if (end <= start) {
      return;
    }
    const int16_t pixel = (start + end) / 16;
    const GPoint offset = ctx->draw_state.drawing_box.origin;
    GBitmap *framebuffer = graphics_capture_frame_buffer(ctx);
    if (framebuffer) {
      const uint16_t covered = ((end - start) * MAX_PLOT_BRIGHTNESS + 4) / 8;
      graphics_private_plot_pixel(
          framebuffer, &ctx->draw_state.clip_box, offset.x + (columns ? at : pixel),
          offset.y + (columns ? pixel : at), MAX_PLOT_BRIGHTNESS - covered, color);
      graphics_release_frame_buffer(ctx, framebuffer);
    }
    return;
  }
  graphics_context_set_stroke_color(ctx, color);
  // The end is the start of the last pixel, which is covered as far as its fraction
  const Fixed_S16_3 from = {.raw_value = (int16_t)start};
  const Fixed_S16_3 to = {.raw_value = (int16_t)(end - 8)};
  if (columns) {
    graphics_private_draw_vertical_line(ctx, at, from, to);
  } else {
    graphics_private_draw_horizontal_line(ctx, at, from, to);
  }
}

//! Half the chord of a circle \a radius8 big, in eighths of a pixel, \a dy8 from its center
static int32_t prv_half_chord(int32_t radius8, int32_t dy8) {
  return (PBL_ABS(dy8) < radius8) ? integer_sqrt(radius8 * radius8 - dy8 * dy8) : -1;
}

//! The section's color sweeping in over the sidebar's as the orbit turns: a line from the sidebar's
//! center turns across it from the side the bubbles come in from, the new color behind it
typedef struct SidebarSweep {
  GColor from;
  GColor to;
  //! Angle of the line from the sidebar's middle row, down positive
  int32_t angle;
  //! Whether the new color is above the line, as the bubbles come in from above
  bool from_above;
} SidebarSweep;

//! Fills columns \a x0 to \a x1, in eighths of a pixel, of row \a y in the colors of the sweep's
//! two sides of the line, the pixel it crosses in a blend of them
static void prv_fill_swept_span(GContext *ctx, int16_t y, int16_t x0, int16_t x1, int32_t edge8,
                                GColor left, GColor right) {
  const int16_t edge = PBL_CLAMP(edge8 >> 3, x0, x1);
  graphics_context_set_fill_color(ctx, left);
  graphics_fill_rect(ctx, &GRect(x0, y, edge - x0, 1));
  graphics_context_set_fill_color(ctx, right);
  graphics_fill_rect(ctx, &GRect(edge, y, x1 - edge, 1));
  if ((edge8 >> 3) >= x0 && (edge8 >> 3) < x1) {
    // How much of the pixel is right of the line, in quarters, as antialiasing blends
    const uint8_t right_share = ((8 - (edge8 & 7)) * 3 + 4) / 8;
    GColor blend = right;
    blend.a = right_share;
    graphics_context_set_fill_color(ctx, gcolor_alpha_blend(blend, left));
    graphics_fill_rect(ctx, &GRect(edge, y, 1, 1));
  }
}

//! Fills row \a y of the sidebar, from column \a x0 to the display's edge, as the sweep has it
static void prv_fill_swept_row(GContext *ctx, GSize display, int16_t y, int16_t x0,
                               const SidebarSweep *sweep) {
  const GPoint center = health_orbit_center(display, 0);
  const int32_t dy = y - center.y;
  const int32_t angle = sweep->angle;
  // The part of the row above the line, all, none, or one side of where the line crosses it
  bool all_above;
  bool none_above;
  if (dy == 0) {
    all_above = (angle > 0);
    none_above = !all_above;
  } else {
    all_above = (dy < 0 && angle >= 0);
    none_above = (dy > 0 && angle <= 0);
  }
  const GColor above = sweep->from_above ? sweep->to : sweep->from;
  const GColor below = sweep->from_above ? sweep->from : sweep->to;
  if (all_above || none_above) {
    graphics_context_set_fill_color(ctx, all_above ? above : below);
    graphics_fill_rect(ctx, &GRect(x0, y, display.w - x0, 1));
    return;
  }
  // Where the line crosses the row, in eighths of a pixel, as far left as it can usefully be
  const int32_t abs_angle = PBL_ABS(angle);
  const int32_t sin = sin_lookup(abs_angle);
  const int64_t run8 = ((int64_t)PBL_ABS(dy) * 8 * cos_lookup(abs_angle)) / PBL_MAX(sin, 1);
  const int32_t edge8 = 8 * center.x + 4 - (int32_t)PBL_MIN(run8, 8 * 2 * display.w);
  if (dy < 0) {
    prv_fill_swept_span(ctx, y, x0, display.w, edge8, below, above);
  } else {
    prv_fill_swept_span(ctx, y, x0, display.w, edge8, above, below);
  }
}

//! Fills the sidebar's circle turned by \a turn as the sweep has it: the new color in the half of
//! it on the new color's side of the line, turned with it, the old in the other, both halves filled
//! alike for their edges to meet the circle's
static void prv_fill_swept_circle(GContext *ctx, GSize display, int32_t turn,
                                  const SidebarSweep *sweep) {
  const GPoint center = health_orbit_center(display, turn);
  if (gcolor_equal(sweep->from, sweep->to)) {
    graphics_context_set_fill_color(ctx, sweep->to);
    graphics_fill_circle(ctx, center, HEALTH_ORBIT_RADIUS);
    return;
  }
  // Clockwise from the top: the line points left at no angle, and is above it as it turns up
  const int32_t half = TRIG_MAX_ANGLE / 2;
  const int32_t line =
      positive_modulo(3 * TRIG_MAX_ANGLE / 4 - sweep->angle + turn, TRIG_MAX_ANGLE);
  const int32_t start = sweep->from_above ? line : (line + half);
  graphics_context_set_fill_color(ctx, sweep->to);
  graphics_fill_radial_internal(ctx, center, 0, HEALTH_ORBIT_RADIUS, start, start + half);
  graphics_context_set_fill_color(ctx, sweep->from);
  graphics_fill_radial_internal(ctx, center, 0, HEALTH_ORBIT_RADIUS, start + half,
                                start + TRIG_MAX_ANGLE);
}

//! Which side of the sweep's line through the sidebar's \a center, turned by \a turn, a point is
//! on, both in eighths of a pixel: positive on the new color's side
static int64_t prv_sweep_side(const SidebarSweep *sweep, int32_t turn, GPoint center8, int32_t x8,
                              int32_t y8) {
  // As the circle's halves are filled, clockwise from the top, the new color's half clockwise
  // from the line's start
  const int32_t half = TRIG_MAX_ANGLE / 2;
  const int32_t line =
      positive_modulo(3 * TRIG_MAX_ANGLE / 4 - sweep->angle + turn, TRIG_MAX_ANGLE);
  const int32_t start = sweep->from_above ? line : (line + half);
  const int64_t vx = sin_lookup(start);
  const int64_t vy = -cos_lookup(start);
  return vx * (y8 - center8.y) - vy * (x8 - center8.x);
}

//! Fills from \a start to \a end along line \a at of the sidebar, as \a prv_fill_span, in the
//! sweep's colors either side of its line, the pixel the line crosses in a blend of them
static void prv_fill_sweep_span(GContext *ctx, bool columns, int16_t at, int32_t start, int32_t end,
                                const SidebarSweep *sweep, int32_t turn, GPoint center8) {
  if (gcolor_equal(sweep->from, sweep->to)) {
    prv_fill_span(ctx, columns, at, start, end, sweep->to);
    return;
  }
  const int32_t at8 = 8 * at + 4;
  const int64_t side_start = columns ? prv_sweep_side(sweep, turn, center8, at8, start)
                                     : prv_sweep_side(sweep, turn, center8, start, at8);
  const int64_t side_end = columns ? prv_sweep_side(sweep, turn, center8, at8, end)
                                   : prv_sweep_side(sweep, turn, center8, end, at8);
  const GColor first = (side_start > 0) ? sweep->to : sweep->from;
  const GColor second = (side_end > 0) ? sweep->to : sweep->from;
  if (gcolor_equal(first, second)) {
    prv_fill_span(ctx, columns, at, start, end, first);
    return;
  }
  // Where the line crosses, and the pixel it is in
  const int32_t cross =
      start + (int32_t)(((int64_t)(end - start) * side_start) / (side_start - side_end));
  const int16_t pixel = cross >> 3;
  if (8 * pixel <= start || 8 * (pixel + 1) >= end) {
    prv_fill_span(ctx, columns, at, start, cross, first);
    prv_fill_span(ctx, columns, at, cross, end, second);
    return;
  }
  prv_fill_span(ctx, columns, at, start, 8 * pixel, first);
  GColor blend = second;
  blend.a = ((8 * (pixel + 1) - cross) * 3 + 4) / 8;
  graphics_context_set_fill_color(ctx, gcolor_alpha_blend(blend, first));
  graphics_fill_rect(ctx, columns ? &GRect(at, pixel, 1, 1) : &GRect(pixel, at, 1, 1));
  prv_fill_span(ctx, columns, at, 8 * (pixel + 1), end, second);
}

//! Fills the lines of the sidebar's circle turned by \a turn that the notch, the convex polygon
//! \a notch, crosses, from \a first to \a last: rows, or columns if \a columns, whichever runs
//! more across the circle's edge there: each the circle's chord, less where the notch crosses it.
static void prv_fill_notched_lines(GContext *ctx, GSize display, int32_t turn,
                                   const SidebarSweep *sweep, const GPoint *notch, int num_points,
                                   bool columns, int16_t first, int16_t last) {
  const GPoint center = health_orbit_center(display, turn);
  // In eighths of a pixel, as a filled circle is: centered in its pixel, half a pixel past its
  // radius
  const GPoint center8 = GPoint(8 * center.x + 4, 8 * center.y + 4);
  const int32_t radius8 = 8 * HEALTH_ORBIT_RADIUS + 4;
  const int32_t length8 = 8 * (columns ? display.h : display.w);
  for (int16_t at = first; at <= last; at++) {
    const int32_t at8 = 8 * at + 4;
    const int32_t half = prv_half_chord(radius8, at8 - (columns ? center8.x : center8.y));
    if (half < 0) {
      continue;
    }
    // The pixels whose middles the circle covers, as the rest of it is filled without
    // antialiasing
    const int32_t middle = columns ? center8.y : center8.x;
    const int32_t start = PBL_MAX(8 * ((middle - half + 3) >> 3), 0);
    const int32_t end = PBL_MIN(8 * (((middle + half - 4) >> 3) + 1), length8);
    // Where the line crosses the notch's sides
    int32_t notch_start = INT32_MAX;
    int32_t notch_end = INT32_MIN;
    for (int i = 0; i < num_points; i++) {
      const GPoint a = notch[i];
      const GPoint b = notch[(i + 1) % num_points];
      const int32_t a_at = 8 * (columns ? a.x : a.y) + 4;
      const int32_t b_at = 8 * (columns ? b.x : b.y) + 4;
      if ((at8 < a_at) == (at8 < b_at)) {
        continue;
      }
      const int32_t a_along = 8 * (columns ? a.y : a.x) + 4;
      const int32_t b_along = 8 * (columns ? b.y : b.x) + 4;
      const int32_t along = a_along + ((b_along - a_along) * (at8 - a_at)) / (b_at - a_at);
      notch_start = PBL_MIN(notch_start, along);
      notch_end = PBL_MAX(notch_end, along);
    }
    if (notch_start >= notch_end) {
      prv_fill_sweep_span(ctx, columns, at, start, end, sweep, turn, center8);
      continue;
    }
    prv_fill_sweep_span(ctx, columns, at, start, PBL_MIN(end, notch_start), sweep, turn, center8);
    prv_fill_sweep_span(ctx, columns, at, PBL_MAX(start, notch_end), end, sweep, turn, center8);
  }
}

//! Fills the sidebar turned by \a turn. At rest on the right and at the top it is filled as the
//! timeline fills it, a row or a column at a time, notched on the right, where the section's color
//! can sweep in; on the way, its circle, the color sweeping in over it as well, with the notch
//! closing as it turns up left out of the lines it crosses.
static void prv_fill_sidebar(GContext *ctx, GSize display, int32_t turn,
                             const SidebarSweep *sweep) {
  graphics_context_set_fill_color(ctx, sweep->to);
  const int16_t notch_width = health_orbit_notch_width(turn);
  const bool swept = !gcolor_equal(sweep->from, sweep->to);
  if (turn == 0 || (turn == -QUARTER_TURN && !swept)) {
    const TimelineListSidebar sidebar = health_orbit_sidebar(display, notch_width);
    for (int16_t i = 0; i < display.h; i++) {
      const int16_t depth = timeline_list_sidebar_depth(&sidebar, i);
      if (depth <= 0) {
        continue;
      }
      if (swept) {
        prv_fill_swept_row(ctx, display, i, display.w - depth, sweep);
        continue;
      }
      const GRect span =
          (turn == 0) ? GRect(display.w - depth, i, depth, 1) : GRect(i, 0, 1, depth);
      graphics_fill_rect(ctx, &span);
    }
    return;
  }
  if (notch_width <= 0) {
    prv_fill_swept_circle(ctx, display, turn, sweep);
    return;
  }
  // The notch as it is at rest, its sides from where they meet the circle's edge to its tip, and
  // out past where the edge bulges between them
  const TimelineListSidebar plain = health_orbit_sidebar(display, 0);
  const int16_t half = HEALTH_ORBIT_NOTCH_HEIGHT / 2;
  const int16_t middle = display.h / 2;
  const int16_t base_x = display.w - timeline_list_sidebar_depth(&plain, middle + half);
  const int16_t out_x = display.w - timeline_list_sidebar_depth(&plain, middle) - 2;
  const GPoint notch[] = {
    health_orbit_turn(display, GPoint(out_x, middle - half), turn),
    health_orbit_turn(display, GPoint(base_x, middle - half), turn),
    health_orbit_notch_tip(display, turn),
    health_orbit_turn(display, GPoint(base_x, middle + half), turn),
    health_orbit_turn(display, GPoint(out_x, middle + half), turn),
  };
  // The lines the notch crosses are filled a line at a time, less the notch, across the circle's
  // edge there: rows while the sidebar is still more on the right than at the top, columns after
  const bool columns = (PBL_ABS(turn) > QUARTER_TURN / 2);
  int16_t first = INT16_MAX;
  int16_t last = INT16_MIN;
  for (size_t i = 0; i < PBL_ARRAY_SIZE(notch); i++) {
    first = PBL_MIN(first, columns ? notch[i].x : notch[i].y);
    last = PBL_MAX(last, columns ? notch[i].x : notch[i].y);
  }
  const int16_t length = columns ? display.w : display.h;
  first = PBL_MAX(first, 0);
  last = PBL_MIN(last, length - 1);
  graphics_context_set_antialiased(ctx, true);
  prv_fill_notched_lines(ctx, display, turn, sweep, notch, PBL_ARRAY_SIZE(notch), columns, first,
                         last);
  graphics_context_set_antialiased(ctx, false);
  // The rest of the circle either side of them
  const GRect parts[] = {
    columns ? GRect(0, 0, first, display.h) : GRect(0, 0, display.w, first),
    columns ? GRect(last + 1, 0, length - last - 1, display.h)
            : GRect(0, last + 1, display.w, length - last - 1),
  };
  for (size_t i = 0; i < PBL_ARRAY_SIZE(parts); i++) {
    if (parts[i].size.w <= 0 || parts[i].size.h <= 0) {
      continue;
    }
    const GDrawState state = health_orbit_clip(ctx, parts[i]);
    prv_fill_swept_circle(ctx, display, turn, sweep);
    graphics_context_set_drawing_state(ctx, state);
  }
}

#endif

//! The Today icon: its two rings, small
//! One of the rect's Today icon's tracks: a hexagon's band \a thickness thick inside \a radius,
//! open from \a sweep clockwise from the top round to it, over \a bg
static void prv_fill_hexagon_track(GContext *ctx, GPoint center, int16_t radius, int16_t thickness,
                                   int32_t sweep, GColor color, GColor bg) {
  health_orbit_fill_bubble(ctx, center, radius, color);
  health_orbit_fill_bubble(ctx, center, radius - thickness, bg);
  // The open stretch, cut out of it from the center, just past its corners
  const int32_t reach = radius + 1;
  GPoint gap[5] = {center};
  for (int i = 0; i < 4; i++) {
    const int32_t angle = sweep + ((TRIG_MAX_ANGLE - sweep) * i) / 3;
    gap[i + 1] = GPoint(center.x + (reach * sin_lookup(angle)) / TRIG_MAX_RATIO,
                        center.y - (reach * cos_lookup(angle)) / TRIG_MAX_RATIO);
  }
  graphics_context_set_fill_color(ctx, bg);
  GPath path = {.num_points = PBL_ARRAY_SIZE(gap), .points = gap};
  gpath_draw_filled(ctx, &path);
}

//! The Today icon: its two rings, small, over \a bg; on rect, as the bubbles are, two hexagons'
static void prv_draw_today_icon(GContext *ctx, GPoint center, int16_t radius, GColor color,
                                GColor bg) {
  const int16_t outer = radius / 2;
  const int16_t thickness = 3;
  const int16_t inner = outer - thickness - 2;
  GPoint outline[HEALTH_ORBIT_BUBBLE_MAX_POINTS];
  if (health_orbit_bubble_outline(center, outer, outline) > 0) {
    prv_fill_hexagon_track(ctx, center, outer, thickness, TRIG_MAX_ANGLE * 78 / 100, color, bg);
    if (inner > thickness) {
      prv_fill_hexagon_track(ctx, center, inner, thickness, TRIG_MAX_ANGLE * 86 / 100, color, bg);
    }
    return;
  }
  graphics_context_set_fill_color(ctx, color);
  graphics_fill_radial_capped_internal(ctx, center, outer - thickness, outer, 0,
                                       TRIG_MAX_ANGLE * 78 / 100);
  if (inner > thickness) {
    graphics_fill_radial_capped_internal(ctx, center, inner - thickness, inner, 0,
                                         TRIG_MAX_ANGLE * 86 / 100);
  }
}

#if PBL_ROUND
//! The Today icon on a neighbour's bubble \a radius big: two open rings on the bubble's center,
//! as far apart as they are thick, open alike
static void prv_draw_small_today_icon(GContext *ctx, GPoint center, int16_t radius, GColor color) {
  const int16_t thickness = PBL_MAX(radius / 6, 1);
  const int16_t outer = (radius * 5) / 6;
  const int16_t inner = outer - 2 * thickness;
  const int32_t sweep = (TRIG_MAX_ANGLE * 3) / 4;
  graphics_context_set_fill_color(ctx, color);
  graphics_fill_radial_capped_internal(ctx, center, outer - thickness, outer, 0, sweep);
  if (inner > thickness) {
    graphics_fill_radial_capped_internal(ctx, center, inner - thickness, inner, 0, sweep);
  }
}

//! The Sleep icon on a neighbour's bubble \a radius big: a crescent moon, the part of a disc out of
//! a smaller one over its top right, filled a row at a time
static void prv_draw_small_moon_icon(GContext *ctx, GPoint center, int16_t radius, GColor color) {
  const int16_t moon = (radius * 7) / 12;
  const int16_t shift = (radius + 6) / 12;
  // In eighths of a pixel, centered in their pixels and reaching half a pixel past their radius,
  // as filled circles do
  const int32_t moon_x = 8 * (center.x - shift) + 4;
  const int32_t moon_y = 8 * (center.y + shift) + 4;
  const int32_t moon_r = 8 * moon + 4;
  const int32_t bite_x = 8 * (center.x + 2 * shift) + 4;
  const int32_t bite_y = 8 * (center.y - 2 * shift) + 4;
  const int32_t bite_r = 8 * (moon - shift) + 4;
  for (int16_t y = center.y + shift - moon; y <= center.y + shift + moon; y++) {
    const int32_t y8 = 8 * y + 4;
    const int32_t moon_half = prv_half_chord(moon_r, y8 - moon_y);
    if (moon_half < 0) {
      continue;
    }
    const int32_t left = moon_x - moon_half;
    const int32_t right = moon_x + moon_half;
    const int32_t bite_half = prv_half_chord(bite_r, y8 - bite_y);
    if (bite_half < 0) {
      prv_fill_span(ctx, false /* columns */, y, left, right, color);
      continue;
    }
    // What the bite leaves of the row, either side of it
    prv_fill_span(ctx, false /* columns */, y, left, PBL_MIN(right, bite_x - bite_half), color);
    prv_fill_span(ctx, false /* columns */, y, PBL_MAX(left, bite_x + bite_half), right, color);
  }
}

//! Squared distance from \a p to the segment \a a to \a b, in sixteenths
static int32_t prv_segment_distance_squared(GPoint p, GPoint a, GPoint b) {
  const int32_t abx = b.x - a.x;
  const int32_t aby = b.y - a.y;
  const int32_t length_squared = abx * abx + aby * aby;
  int32_t along = (p.x - a.x) * abx + (p.y - a.y) * aby;
  along = PBL_CLAMP(along, 0, length_squared);
  // The nearest point of the segment, in the segment's own length
  const int32_t nearest_x =
      length_squared ? (a.x * 16 + abx * 16 * along / length_squared) : a.x * 16;
  const int32_t nearest_y =
      length_squared ? (a.y * 16 + aby * 16 * along / length_squared) : a.y * 16;
  const int32_t dx = p.x * 16 - nearest_x;
  const int32_t dy = p.y * 16 - nearest_y;
  return dx * dx + dy * dy;
}

//! The Steps icon on a neighbour's bubble \a radius big: the shoe's outline, as thick as the
//! stopwatch's ring, with its sole's line across the bottom when a gap of the same thickness
//! fits between it and the outline above it. Each pixel within half the thickness of the
//! outline is filled, so its lines are as thick as that all round.
static void prv_draw_small_shoe_icon(GContext *ctx, GPoint center, int16_t radius, GColor color) {
  // The Steps icon's shoe in tenths of its units, its outline running along the middle of its
  // line
  static const GPoint shoe[] = {
    {10, 18}, {10, 142}, {234, 142}, {229, 102}, {169, 68}, {153, 63}, {100, 13}, {64, 45},
  };
  const int16_t thickness = PBL_MAX(radius / 6, 2);
  const int32_t width = (radius * 7) / 6;
  const int num_points = PBL_ARRAY_SIZE(shoe);
  GPoint points[PBL_ARRAY_SIZE(shoe)];
  for (size_t i = 0; i < PBL_ARRAY_SIZE(shoe); i++) {
    const int32_t x = (shoe[i].x - 122) * width;
    const int32_t y = (shoe[i].y - 78) * width;
    points[i] = GPoint(center.x + (x + ((x < 0) ? -112 : 112)) / 224,
                       center.y + (y + ((y < 0) ? -112 : 112)) / 224);
  }
  // The sole's line, a gap above the bottom and a gap below the outline above it, as far as the
  // shoe's upper
  const int16_t line_y = points[1].y - 2 * thickness;
  const bool sole = (line_y - points[0].y >= 2 * thickness);
  // The outline's segments, then the sole's
  GPoint segments[PBL_ARRAY_SIZE(shoe) + 1][2];
  for (int i = 0; i < num_points; i++) {
    segments[i][0] = points[i];
    segments[i][1] = points[(i + 1) % num_points];
  }
  int num_segments = num_points;
  if (sole) {
    const GPoint toe = points[3];
    const GPoint arch = points[4];
    const int16_t end_x =
        arch.x + (toe.x - arch.x) * (line_y - arch.y) / PBL_MAX(toe.y - arch.y, 1);
    segments[num_segments][0] = GPoint(points[0].x, line_y);
    segments[num_segments][1] = GPoint(end_x, line_y);
    num_segments++;
  }
  graphics_context_set_stroke_color(ctx, color);
  // Doubled, a pixel's middle is on a whole number and half the thickness is the thickness
  const int32_t reach = thickness * 16;
  for (int16_t y = center.y - radius; y <= center.y + radius; y++) {
    for (int16_t x = center.x - radius; x <= center.x + radius; x++) {
      const GPoint middle = GPoint(2 * x + 1, 2 * y + 1);
      for (int i = 0; i < num_segments; i++) {
        const int32_t distance =
            prv_segment_distance_squared(middle, GPoint(2 * segments[i][0].x, 2 * segments[i][0].y),
                                         GPoint(2 * segments[i][1].x, 2 * segments[i][1].y));
        if (distance <= reach * reach) {
          graphics_draw_pixel(ctx, GPoint(x, y));
          break;
        }
      }
    }
  }
}

#endif

//! The Workout icon on a bubble \a radius big: a stopwatch, a ring with its button on top and its
//! hand. The Workout app's own icon is the Steps shoe, and its run shoe is a blur this small.
static void prv_draw_stopwatch_icon(GContext *ctx, GPoint center, int16_t radius, GColor color) {
  const int16_t thickness = PBL_MAX(radius / 6, 2);
  const int16_t outer = (radius * 7) / 12;
  // A little below the middle, to make room for the button
  const GPoint watch = GPoint(center.x, center.y + thickness / 2);
  graphics_context_set_fill_color(ctx, color);
  graphics_fill_radial_internal(ctx, watch, outer - thickness, outer, 0, TRIG_MAX_ANGLE);
  const int16_t button_w = thickness + 2;
  graphics_fill_rect(
      ctx, &GRect(watch.x - button_w / 2, watch.y - outer - thickness - 1, button_w, thickness));
  const int16_t hand = outer - thickness - 1;
  const int32_t angle = TRIG_MAX_ANGLE / 8;
  graphics_context_set_stroke_color(ctx, color);
  graphics_context_set_stroke_width(ctx, thickness);
  graphics_draw_line(ctx, watch,
                     GPoint(watch.x + (hand * sin_lookup(angle)) / TRIG_MAX_RATIO,
                            watch.y - (hand * cos_lookup(angle)) / TRIG_MAX_RATIO));
  graphics_context_set_stroke_width(ctx, 1);
}

#ifdef CONFIG_HRM
//! The Heart icon on a bubble \a radius big: a heart, two discs over a point
static void prv_draw_heart_icon(GContext *ctx, GPoint center, int16_t radius, GColor color) {
  const int16_t lobe = (radius * 3) / 10;
  const int16_t top = center.y - lobe / 2;
  graphics_context_set_fill_color(ctx, color);
  graphics_fill_circle(ctx, GPoint(center.x - lobe, top), lobe);
  graphics_fill_circle(ctx, GPoint(center.x + lobe, top), lobe);
  GPoint points[] = {
    GPoint(center.x - 2 * lobe, top + 1),
    GPoint(center.x + 2 * lobe, top + 1),
    GPoint(center.x, top + 2 * lobe + lobe / 2 + 1),
  };
  GPath heart = {.num_points = PBL_ARRAY_SIZE(points), .points = points};
  gpath_draw_filled(ctx, &heart);
}
#endif

static void prv_draw_bubble(GContext *ctx, HealthOrbitView *view, HealthOrbitSection section,
                            GPoint center, int16_t radius, bool selected) {
  if (radius <= 0) {
    return;
  }
  graphics_context_set_fill_color(ctx, selected ? GColorWhite : GColorBlack);
  graphics_fill_circle(ctx, center, radius);
  const GColor color = health_orbit_section_color(section);
  if (section == HealthOrbitSectionToday) {
#if PBL_ROUND
    if (!selected) {
      prv_draw_small_today_icon(ctx, center, radius, color);
      return;
    }
#endif
    prv_draw_today_icon(ctx, center, radius * 2 - radius / 10, color,
                        selected ? GColorWhite : GColorBlack);
    return;
  }
#if PBL_ROUND
  if (section == HealthOrbitSectionSteps && !selected) {
    prv_draw_small_shoe_icon(ctx, center, radius, color);
    return;
  }
  if (section == HealthOrbitSectionSleep && !selected) {
    prv_draw_small_moon_icon(ctx, center, radius, color);
    return;
  }
#endif
#ifdef CONFIG_HRM
  if (section == HealthOrbitSectionHeart) {
    prv_draw_heart_icon(ctx, center, radius, color);
    return;
  }
#endif
  if (section == HealthOrbitSectionWorkout) {
    prv_draw_stopwatch_icon(ctx, center, radius, color);
    return;
  }
  GDrawCommandImage *icon = view->icons[section];
  if (!icon) {
    return;
  }
  // A shrinking bubble shrinks its icon's view with it
  const GDrawState state =
      health_orbit_clip(ctx, GRect(center.x - radius, center.y - radius, 2 * radius, 2 * radius));
  const GSize size = gdraw_command_image_get_bounds_size(icon);
  gdraw_command_image_draw(ctx, icon, GPoint(center.x - size.w / 2, center.y - size.h / 2));
  graphics_context_set_drawing_state(ctx, state);
}

//! A day's bubble: its weekday in two letters, or a dot for today
static void prv_draw_day_bubble(GContext *ctx, HealthOrbitView *view, int day, GPoint center,
                                int16_t radius, bool selected) {
  health_orbit_fill_bubble(ctx, center, radius, selected ? GColorWhite : GColorBlack);
  const GColor color = health_orbit_section_color(view->section);
  if (day == 0) {
    health_orbit_fill_bubble(ctx, center, radius / 3, color);
    return;
  }
  struct pbl_tm local_tm;
  health_orbit_section_day_time(view->section, day, &local_tm);
  // A shrinking bubble shrinks its letters' view with it
  const GDrawState state =
      health_orbit_clip(ctx, GRect(center.x - radius, center.y - radius, 2 * radius, 2 * radius));
  // The rect's bubble is smaller, its letters with it
  const HealthOrbitFont *selected_font =
      PBL_IF_ROUND_ELSE(&health_orbit_font_gothic_18_bold, &health_orbit_font_gothic_14_bold);
  health_orbit_draw_text(ctx, health_orbit_short_weekday(local_tm.tm_wday, view),
                         selected ? selected_font : &health_orbit_font_gothic_14_bold, color,
                         center.x, center.y);
  graphics_context_set_drawing_state(ctx, state);
}

//! How close a bubble \a offset along the orbit from the notch is to it, from none a step away to
//! HEALTH_ORBIT_STEP on it
static int16_t prv_closeness(int16_t offset) {
  return PBL_MAX(HEALTH_ORBIT_STEP - PBL_ABS(offset), 0);
}

#if PBL_ROUND
//! Radius of a bubble as close to the notch as \a closeness, from \a neighbour_radius to the
//! selected one's
static int16_t prv_bubble_radius(int16_t closeness, int16_t neighbour_radius) {
  return neighbour_radius +
         (HEALTH_ORBIT_SELECTED_RADIUS - neighbour_radius) * closeness / HEALTH_ORBIT_STEP;
}

//! The bubbles on the orbit, each growing as it nears the notch: the sections', in their order as
//! the app was opened, and the days' prv_swap() along from them. As the orbit swaps one set for the
//! other, both turn as they are, the swap not taking either nearer the notch.
static void prv_draw_orbit(GContext *ctx, HealthOrbitView *view, GSize display) {
  graphics_context_set_antialiased(ctx, true);
  const int16_t swap = prv_swap(view);
  for (int i = 0; view->swap < swap && i < view->num_sections; i++) {
    const int16_t offset = health_orbit_wrap_offset(i * HEALTH_ORBIT_STEP - view->orbit_offset);
    const int16_t closeness = prv_closeness(offset);
    const GPoint center = health_orbit_bubble_center(
        display, health_orbit_wrap_offset(offset - view->swap), view->turn);
    prv_draw_bubble(ctx, view, view->order[i], center,
                    prv_bubble_radius(closeness, view->neighbour_radius),
                    2 * closeness > HEALTH_ORBIT_STEP);
  }
  for (int day = 0; view->swap > 0 && day < HEALTH_DATA_NUM_DAYS; day++) {
    const int16_t offset = day * HEALTH_ORBIT_STEP - view->day_offset;
    if (PBL_ABS(offset) > HEALTH_ORBIT_DAY_REACH) {
      continue;
    }
    const int16_t closeness = prv_closeness(offset);
    const GPoint center = health_orbit_bubble_center(
        display, health_orbit_wrap_offset(offset + swap - view->swap), view->turn);
    prv_draw_day_bubble(ctx, view, day, center,
                        prv_bubble_radius(closeness, NEIGHBOUR_BUBBLE_RADIUS),
                        2 * closeness > HEALTH_ORBIT_STEP);
  }
  graphics_context_set_antialiased(ctx, false);
}

#endif

//! Distance between the rows of the list shown, as the selection moves between them
static int16_t prv_list_pitch(HealthOrbitView *view) {
  return (view->list == HealthOrbitListWorkoutKinds) ? HEALTH_WORKOUT_KIND_ROW_PITCH
                                                     : HEALTH_WEEK_ROW_PITCH;
}

//! Distance from where a week row leaves the notch to where it rests
static int32_t prv_row_path_length(HealthOrbitView *view, int index) {
  MenuRoundShape rest;
  health_orbit_list_row(view->layer.bounds.size, view->list, index, &rest);
  const int32_t dx = rest.box.origin.x + rest.box.size.w / 2 - view->row_start[index].x;
  const int32_t dy = rest.box.origin.y + rest.box.size.h / 2 - view->row_start[index].y;
  return integer_sqrt(dx * dx + dy * dy);
}

//! The pill each row of the week is in: a ball leaving the notch, stretching into its pill on the
//! way to its row
static void prv_get_week_rows(HealthOrbitView *view,
                              MenuRoundShape rows_out[HEALTH_ORBIT_LIST_MAX_ROWS + 1]) {
  const GSize display = view->layer.bounds.size;
  for (int i = 0; i <= HEALTH_ORBIT_LIST_MAX_ROWS; i++) {
    health_orbit_list_row(display, view->list, i, &rows_out[i]);
  }
  for (int i = 0; i < HEALTH_ORBIT_LIST_MAX_ROWS; i++) {
    const int16_t travel = view->row_travel[i];
    if (travel == ROW_AT_REST) {
      continue;
    }
    if (travel <= 0) {
      rows_out[i] = (MenuRoundShape){};
      continue;
    }
    const GPoint start = view->row_start[i];
    const int16_t h = rows_out[i].box.size.h;
    const MenuRoundShape ball = {
      GRect(start.x - h / 2, start.y - h / 2, h, h), health_orbit_pill_radius(h)
    };
    const int32_t length = prv_row_path_length(view, i);
    rows_out[i] = menu_round_morph(&ball, &rows_out[i], (travel * 1000) / PBL_MAX(length, 1));
  }
}

//! The pills of the days of the week, from the day returned, as the days scroll by: the rows where
//! they are while the days rest, and \a clip_out set to where the rows show as they scroll
static int prv_get_day_rows(HealthOrbitView *view,
                            const MenuRoundShape rows[HEALTH_ORBIT_LIST_MAX_ROWS + 1],
                            MenuRoundShape day_rows_out[HEALTH_ORBIT_WEEK_DRAWN_ROWS],
                            GRect *clip_out) {
  const int16_t pitch = HEALTH_WEEK_ROW_PITCH;
  if (view->list_scroll == view->list_top * pitch) {
    for (int i = 0; i < HEALTH_ORBIT_WEEK_DRAWN_ROWS; i++) {
      day_rows_out[i] = rows[i];
    }
    *clip_out = GRect(0, 0, 0, 0);
    return view->list_top;
  }
  // The day on the top row as far as they have scrolled, and how far past it
  const int first = (view->list_scroll >= 0) ? (view->list_scroll / pitch)
                                             : -((pitch - 1 - view->list_scroll) / pitch);
  const int16_t past = view->list_scroll - first * pitch;
  // Only the days on the rows before and after the scroll, none it overshoots to
  const int shown_from = PBL_MIN(view->list_top_from, view->list_top);
  const int shown_to = PBL_MAX(view->list_top_from, view->list_top) + HEALTH_ORBIT_WEEK_NUM_ROWS;
  const GSize display = view->layer.bounds.size;
  for (int i = 0; i < HEALTH_ORBIT_WEEK_DRAWN_ROWS; i++) {
    const int day = first + i;
    if (day < shown_from || day >= shown_to ||
        !health_orbit_week_row_scrolled(display, i, past, &day_rows_out[i])) {
      day_rows_out[i] = (MenuRoundShape){};
    }
  }
  // The days scroll in and out under the edges of the rows at rest
  const int16_t top = rows[0].box.origin.y;
  const int16_t bottom = grect_get_max_y(&rows[HEALTH_ORBIT_WEEK_NUM_ROWS - 1].box);
  *clip_out = GRect(0, top, display.w, bottom - top);
  return first;
}

//! Draws the cards, the leaving one's rings with their tracks until the colors swap
static void prv_draw_cards(GContext *ctx, HealthOrbitView *view) {
  const bool leaving_tracks = view->leaving_shown && !view->colors_swapped;
  if (view->leaving_shown) {
    health_orbit_card_draw_content(ctx, &view->leaving, view->health_data, view);
  }
  health_orbit_card_draw_content(ctx, &view->card, view->health_data, view);
  if (view->leaving_shown) {
    health_orbit_card_draw_rings(ctx, &view->leaving, view->health_data, leaving_tracks);
  }
  health_orbit_card_draw_rings(ctx, &view->card, view->health_data, !leaving_tracks);
}

//! How far the orbit has turned on its way, from none to ANIMATION_NORMALIZED_MAX all the way
static int32_t prv_orbit_progress(HealthOrbitView *view) {
  const int32_t travel = PBL_ABS(view->orbit_target - view->orbit_from);
  const int32_t at = *view->orbit_motion;
  const int32_t remaining =
      view->orbit_down ? (view->orbit_target - at) : (at - view->orbit_target);
  return (travel > 0) ? PBL_CLAMP((travel - remaining) * ANIMATION_NORMALIZED_MAX / travel, 0,
                                  ANIMATION_NORMALIZED_MAX)
                      : ANIMATION_NORMALIZED_MAX;
}

#if PBL_ROUND
//! The sidebar's colors as the orbit turns: the section's sweeping in from the side its bubble
//! comes in from as the orbit turns, all of it by the time the bubble is at the notch
static SidebarSweep prv_get_sidebar_sweep(HealthOrbitView *view, GSize display) {
  const int32_t progress = prv_orbit_progress(view);
  // Once it has swept all of the sidebar, the sidebar is in the section's color
  const GColor to = health_orbit_section_color(view->section);
  if (progress == ANIMATION_NORMALIZED_MAX) {
    return (SidebarSweep){.from = to, .to = to};
  }
  // The line starts and ends a little past where the sidebar leaves the display
  const int32_t reach = health_orbit_sidebar_reach(display) + TRIG_MAX_ANGLE / 64;
  const int32_t angle = -reach + (2 * reach * progress) / ANIMATION_NORMALIZED_MAX;
  return (SidebarSweep){
    .from = health_orbit_section_color(view->sidebar_from),
    .to = to,
    .angle = view->orbit_down ? -angle : angle,
    .from_above = !view->orbit_down,
  };
}
#else
//! The row the section's color has swept the tab to as the orbit turns, from the side its bubble
//! comes in from, all of it by the time the bubble is in place; and which side of it is the new
//! color's, below for Down
static int16_t prv_tab_sweep_row(HealthOrbitView *view, bool *new_below_out) {
  const int32_t progress = prv_orbit_progress(view);
  const int16_t swept = (HEALTH_TAB_DEPTH * progress) / ANIMATION_NORMALIZED_MAX;
  *new_below_out = view->orbit_down;
  return view->orbit_down ? (HEALTH_TAB_DEPTH - swept) : swept;
}

//! Color of the tab on \a row, as its sweep has it
static GColor prv_tab_color(HealthOrbitView *view, int16_t row) {
  bool new_below;
  const int16_t line = prv_tab_sweep_row(view, &new_below);
  return ((row >= line) == new_below) ? health_orbit_section_color(view->section)
                                      : health_orbit_section_color(view->sidebar_from);
}

//! The tab: the round banner in small, a hexagon round the bubble, in the section's color sweeping
//! in over the last's from the side its bubble comes in from, the bubbles rolling through it as
//! the orbit turns, as through a window: shown within the rows the tab is wider than a bubble on
static void prv_draw_tab(GContext *ctx, HealthOrbitView *view, GSize display) {
  graphics_context_set_antialiased(ctx, true);
  const GPoint center = health_orbit_tab_center(display);
  bool new_below;
  const int16_t line = prv_tab_sweep_row(view, &new_below);
  const GColor color = health_orbit_section_color(view->section);
  const GColor from = health_orbit_section_color(view->sidebar_from);
  const GRect above = GRect(0, 0, display.w, line);
  const GRect below = GRect(0, line, display.w, HEALTH_TAB_DEPTH + 1 - line);
  for (int half = 0; half < 2; half++) {
    const GRect part = half ? below : above;
    if (part.size.h <= 0) {
      continue;
    }
    const GDrawState state = health_orbit_clip(ctx, part);
    health_orbit_fill_bubble(ctx, center, HEALTH_TAB_RADIUS, (half == new_below) ? color : from);
    graphics_context_set_drawing_state(ctx, state);
  }

  // The bubbles show in the tab, the string of the sections' and the days' as on round, of each
  // only those the orbit is between, the rest being out of the tab's sight
  const int16_t top = 2 * center.y - HEALTH_TAB_DEPTH;
  const GDrawState state = health_orbit_clip(
      ctx, GRect(0, top, display.w, HEALTH_TAB_DEPTH - HEALTH_ORBIT_NOTCH_GAP + 1 - top));
  const int16_t length = prv_orbit_length(view);
  const int16_t swap = prv_swap(view);
  for (int i = 0; view->swap < swap && i < view->num_sections; i++) {
    const int16_t offset =
        health_orbit_wrap_offset_in(i * HEALTH_ORBIT_STEP - view->orbit_offset, length);
    if (prv_closeness(offset) > 0) {
      prv_draw_bubble(ctx, view, view->order[i],
                      health_orbit_bubble_center(display, offset - view->swap, 0),
                      HEALTH_ORBIT_SELECTED_RADIUS, true /* selected */);
    }
  }
  for (int day = 0; view->swap > 0 && day < HEALTH_DATA_NUM_DAYS; day++) {
    const int16_t offset = day * HEALTH_ORBIT_STEP - view->day_offset;
    if (prv_closeness(offset) > 0) {
      prv_draw_day_bubble(ctx, view, day,
                          health_orbit_bubble_center(display, offset + swap - view->swap, 0),
                          HEALTH_ORBIT_SELECTED_RADIUS, true /* selected */);
    }
  }
  graphics_context_set_drawing_state(ctx, state);
  graphics_context_set_antialiased(ctx, false);
}

//! Draws the up arrow in the tab, or the down one above the rings at the bottom, as far out of its
//! slot as \a shown, the stock cards' arrows
static void prv_draw_arrow(GContext *ctx, HealthOrbitView *view, GSize display, bool down,
                           int16_t shown) {
  if (shown <= 0) {
    return;
  }
  const int16_t height = HEALTH_ARROW_HEIGHT;
  const int16_t slot_y = down ? (display.h - HEALTH_ARROW_BOTTOM - height) : HEALTH_TAB_ARROW_TOP;
  // It slides out of its slot toward its edge
  const int16_t y = slot_y + (down ? (height - shown) : (shown - height));
  const GColor bg = down ? health_orbit_section_bg_color(view->color_section)
                         : prv_tab_color(view, slot_y + height / 2);
  // The stock arrow's shape, over what is behind it, as the cards slide past
  const int16_t left = display.w / 2 - height;
  GPoint points[] = {
    GPoint(left, down ? y : (y + height - 1)),
    GPoint(left + height, down ? (y + height - 1) : y),
    GPoint(left + 2 * height - 1, down ? y : (y + height - 1)),
  };
  GPath arrow = {.num_points = PBL_ARRAY_SIZE(points), .points = points};
  const GDrawState state = health_orbit_clip(ctx, GRect(0, slot_y, display.w, height));
  graphics_context_set_antialiased(ctx, false);
  graphics_context_set_fill_color(ctx, gcolor_legible_over(bg));
  gpath_draw_filled(ctx, &arrow);
  graphics_context_set_drawing_state(ctx, state);
}
#endif

//! The selection's pill: round its row as it comes and goes with it, and moving between the rows
//! as the list's selection moves
static MenuRoundShape prv_selection_pill(
    HealthOrbitView *view, const MenuRoundShape rows[HEALTH_ORBIT_LIST_MAX_ROWS + 1]) {
  const GSize display = view->layer.bounds.size;
  if (view->list == HealthOrbitListWorkoutKinds && view->selection_from != view->week_selection) {
    GRect frame = health_orbit_kind_row_frame(display, view->selection_from);
    frame.origin.y += view->selection_travel;
    MenuRoundShape pill = {};
    menu_round_pill(display, GRect(0, 0, display.w, display.h), frame, frame.size.h, 0, &pill);
    return pill;
  }
  // How far it is from the row it was on, as it moves along the days less as far as they scrolled
  const int16_t pitch = prv_list_pitch(view);
  const int from = view->selection_from - view->list_top_from;
  const int to = view->week_selection - view->list_top;
  const int32_t moved =
      view->selection_travel - (view->list_scroll - view->list_top_from * HEALTH_WEEK_ROW_PITCH);
  if (to != from) {
    return menu_round_morph(&rows[from], &rows[to], moved * 1000 / ((to - from) * pitch));
  }
  // On the row it stays on as the days scroll: ahead of them towards the next row, and back
  const int next = PBL_CLAMP(from + ((moved < 0) ? -1 : 1), 0, HEALTH_ORBIT_LIST_MAX_ROWS);
  return menu_round_morph(&rows[from], &rows[next], PBL_ABS(moved) * 1000 / pitch);
}

static void prv_layer_update_proc(Layer *layer, GContext *ctx) {
  HealthOrbitView *view = window_get_user_data(layer_get_window(layer));
  const GSize display = layer->bounds.size;
  const GColor bg = health_orbit_section_bg_color(view->color_section);
  graphics_context_set_fill_color(ctx, bg);
  graphics_fill_rect(ctx, &layer->bounds);

  if (view->card_shown) {
    prv_draw_cards(ctx, view);
  }
  if (view->week_shown) {
    MenuRoundShape rows[HEALTH_ORBIT_LIST_MAX_ROWS + 1];
    prv_get_week_rows(view, rows);
    const MenuRoundShape highlight = prv_selection_pill(view, rows);
    switch (view->list) {
      case HealthOrbitListWeek: {
        MenuRoundShape day_rows[HEALTH_ORBIT_WEEK_DRAWN_ROWS];
        GRect clip;
        const int first_day = prv_get_day_rows(view, rows, day_rows, &clip);
        health_orbit_week_draw(ctx, view->section, view->health_data, first_day, day_rows,
                               (clip.size.h > 0) ? &clip : nullptr, view->week_header_offset_y,
                               &highlight, view->crown, view);
        break;
      }
      case HealthOrbitListWorkoutKinds:
        health_orbit_workout_draw_kinds(ctx, &view->workout, rows, view->week_header_offset_y,
                                        &highlight, view->kind_icons, view);
        break;
      case HealthOrbitListWorkout:
        health_orbit_workout_draw(ctx, &view->workout, rows, view->week_header_offset_y, view);
        break;
    }
  }
#if PBL_ROUND
  const SidebarSweep sweep = prv_get_sidebar_sweep(view, display);
  prv_fill_sidebar(ctx, display, view->turn, &sweep);
  prv_draw_orbit(ctx, view, display);
#else
  prv_draw_tab(ctx, view, display);
  prv_draw_arrow(ctx, view, display, false /* down */, view->arrow_up);
  prv_draw_arrow(ctx, view, display, true /* down */, view->arrow_down);
#endif
}

////////////////////////////////////////////////////////////////////////////////////////////////////
// Animations

//! Delays and lengths in frames, as the Moook curves count them
#define FRAMES(n) ((n) * ANIMATION_TARGET_FRAME_INTERVAL_MS)

//! The orbit turns and the cards slide as the timeline scrolls
#define SLIDE_MS TIMELINE_UP_DOWN_ANIMATION_DURATION_MS

//! The background's color changes as the slide bounces back, as the rect cards do
#define COLOR_SWAP_MS (SLIDE_MS - interpolate_moook_out_duration())

//! On rect the tab does not turn as the round sidebar does to the top and back, so what waits for
//! the turn in and out of the week comes this many frames sooner
#define TURN_LEAD PBL_IF_ROUND_ELSE(0, 2)

//! From the week, the orbit swaps the section's bubble for the days' as the banner nears the right
#define DAYS_FROM_WEEK_DELAY FRAMES(5 - TURN_LEAD)

//! Held, Up and Down step on at 150 a minute, as quickly as each step can be followed
#define STEP_REPEAT_MS 400

//! As a card slides in, its rings sweep in and its bubbles pop one after another, all of it done
//! before Up or Down held steps on
#define CARD_SWEEP_DELAY  FRAMES(2)
#define CARD_BUBBLE_DELAY FRAMES(3)

//! A ring sweeps in with a Moook curve in degrees, overshooting by 12
static const int32_t s_sweep_in[] = {0, PBL_DEG_TO_TRIGANGLE(4), PBL_DEG_TO_TRIGANGLE(30)};
static const int32_t s_sweep_out[] = {
  PBL_DEG_TO_TRIGANGLE(12), PBL_DEG_TO_TRIGANGLE(6), PBL_DEG_TO_TRIGANGLE(2), 0
};
static const MoookConfig s_sweep = {
  .frames_in = s_sweep_in,
  .num_frames_in = PBL_ARRAY_SIZE(s_sweep_in),
  .frames_out = s_sweep_out,
  .num_frames_out = PBL_ARRAY_SIZE(s_sweep_out),
  .num_frames_mid = TIMELINE_NUM_MOOOK_FRAMES_MID,
};

//! A ring snaps back from the same anticipation, straight to its start
static const int32_t s_retract_out[] = {0};
static const MoookConfig s_retract = {
  .frames_in = s_sweep_in,
  .num_frames_in = PBL_ARRAY_SIZE(s_sweep_in),
  .frames_out = s_retract_out,
  .num_frames_out = PBL_ARRAY_SIZE(s_retract_out),
  .num_frames_mid = 1,
};

//! Coming back from the week, the rings sweep in with one middle frame
static const MoookConfig s_sweep_back = {
  .frames_in = s_sweep_in,
  .num_frames_in = PBL_ARRAY_SIZE(s_sweep_in),
  .frames_out = s_sweep_out,
  .num_frames_out = PBL_ARRAY_SIZE(s_sweep_out),
  .num_frames_mid = 1,
};

//! The sidebar turns to the top and back on the Moook soft curve in degrees, overshooting by 4
static const int32_t s_turn_in[] = {0, PBL_DEG_TO_TRIGANGLE(1), PBL_DEG_TO_TRIGANGLE(20)};
static const int32_t s_turn_out[] = {
  PBL_DEG_TO_TRIGANGLE(4), PBL_DEG_TO_TRIGANGLE(2), PBL_DEG_TO_TRIGANGLE(1), 0
};
static const MoookConfig s_turn = {
  .frames_in = s_turn_in,
  .num_frames_in = PBL_ARRAY_SIZE(s_turn_in),
  .frames_out = s_turn_out,
  .num_frames_out = PBL_ARRAY_SIZE(s_turn_out),
  .num_frames_mid = TIMELINE_NUM_MOOOK_FRAMES_MID,
};
static const MoookConfig s_turn_back = {
  .frames_in = s_turn_in,
  .num_frames_in = PBL_ARRAY_SIZE(s_turn_in),
  .frames_out = s_turn_out,
  .num_frames_out = PBL_ARRAY_SIZE(s_turn_out),
  .num_frames_mid = 1,
};

//! The kinds of workout's selection glides to its row in Moook steps: easing in, quick, easing
//! out onto the row from behind rather than past it, where it would show round the kinds' pills
static const int32_t s_glide_in[] = {0, 4};
static const int32_t s_glide_out[] = {9, 3, 1, 0};
static const MoookConfig s_glide = {
  .frames_in = s_glide_in,
  .num_frames_in = PBL_ARRAY_SIZE(s_glide_in),
  .frames_out = s_glide_out,
  .num_frames_out = PBL_ARRAY_SIZE(s_glide_out),
  .num_frames_mid = 1,
  .no_bounce_back = true,
};

//! As the days scroll, the rows follow the selection's outline a beat behind, so it leads the
//! way they go
#define ROWS_FOLLOW_DELAY FRAMES(2)

static int64_t prv_sweep_back_curve(int32_t normalized, int64_t from, int64_t to) {
  return interpolate_moook_custom(normalized, from, to, &s_sweep_back);
}

static int64_t prv_turn_curve(int32_t normalized, int64_t from, int64_t to) {
  return interpolate_moook_custom(normalized, from, to, &s_turn);
}

static int64_t prv_turn_back_curve(int32_t normalized, int64_t from, int64_t to) {
  return interpolate_moook_custom(normalized, from, to, &s_turn_back);
}

static int64_t prv_in_only_curve(int32_t normalized, int64_t from, int64_t to) {
  return interpolate_moook_in_only(normalized, from, to);
}

static int64_t prv_sweep_curve(int32_t normalized, int64_t from, int64_t to) {
  return interpolate_moook_custom(normalized, from, to, &s_sweep);
}

static int64_t prv_retract_curve(int32_t normalized, int64_t from, int64_t to) {
  return interpolate_moook_custom(normalized, from, to, &s_retract);
}

//! A bubble shrinks away easing in, all the way: Moook's anticipation would take it past nothing
//! in one frame
static int64_t prv_shrink_curve(int32_t normalized, int64_t from, int64_t to) {
  return interpolate_int64_linear(animation_timing_curve(normalized, AnimationCurveEaseIn), from,
                                  to);
}

static int64_t prv_glide_curve(int32_t normalized, int64_t from, int64_t to) {
  return interpolate_moook_custom(normalized, from, to, &s_glide);
}

static int64_t prv_moook_curve(int32_t normalized, int64_t from, int64_t to) {
  return interpolate_moook(normalized, from, to);
}

static void prv_set_int16(void *subject, int16_t value) {
  *(int16_t *)subject = value;
}

static int16_t prv_get_int16(void *subject) {
  return *(int16_t *)subject;
}

static void prv_set_uint32(void *subject, uint32_t value) {
  *(uint32_t *)subject = value;
}

static uint32_t prv_get_uint32(void *subject) {
  return *(uint32_t *)subject;
}

static const PropertyAnimationImplementation s_int16_implementation = {
  .base.update = (AnimationUpdateImplementation)property_animation_update_int16,
  .accessors = {.setter.int16 = prv_set_int16, .getter.int16 = prv_get_int16},
};

static const PropertyAnimationImplementation s_uint32_implementation = {
  .base.update = (AnimationUpdateImplementation)property_animation_update_uint32,
  .accessors = {.setter.uint32 = prv_set_uint32, .getter.uint32 = prv_get_uint32},
};

//! The animations of a transition, played together
typedef struct Transition {
  Animation *animations[28];
  int count;
  uint32_t duration;
} Transition;

static void prv_add(Transition *transition, Animation *animation, uint32_t delay, uint32_t duration,
                    InterpolateInt64Function curve) {
  // The last place is the frame animation's
  if (!animation || transition->count >= (int)PBL_ARRAY_SIZE(transition->animations) - 1) {
    animation_destroy(animation);
    return;
  }
  animation_set_delay(animation, delay);
  animation_set_duration(animation, duration);
  animation_set_custom_interpolation(animation, curve);
  transition->animations[transition->count++] = animation;
  transition->duration = PBL_MAX(transition->duration, delay + duration);
}

//! Animates \a field from what it is to \a to
static void prv_add_int16(Transition *transition, int16_t *field, int16_t to, uint32_t delay,
                          uint32_t duration, InterpolateInt64Function curve) {
  int16_t from = *field;
  PropertyAnimation *animation =
      property_animation_create(&s_int16_implementation, field, &from, &to);
  prv_add(transition, property_animation_get_animation(animation), delay, duration, curve);
}

static void prv_add_uint32(Transition *transition, uint32_t *field, uint32_t to, uint32_t delay,
                           uint32_t duration, InterpolateInt64Function curve) {
  uint32_t from = *field;
  PropertyAnimation *animation =
      property_animation_create(&s_uint32_implementation, field, &from, &to);
  prv_add(transition, property_animation_get_animation(animation), delay, duration, curve);
}

static void prv_schedule_workout_tick(HealthOrbitView *view);

#if !PBL_ROUND
//! Whether Up and Down page anywhere, to the section or day above or below, or out of the app, for
//! the arrows to show it, as the stock cards' do; not in a list, where they move its selection
static void prv_get_arrows(const HealthOrbitView *view, bool *up_out, bool *down_out) {
  if (view->week) {
    *up_out = *down_out = false;
  } else if (view->days) {
    *up_out = (view->day > 0);
    *down_out = (view->day < HEALTH_DATA_NUM_DAYS - 1);
  } else if (view->launch == HealthOrbitLaunchLauncher) {
    *up_out = *down_out = (view->num_sections > 1);
  } else {
    const int position = prv_position(view, view->section);
    *up_out = (position > 0) || (view->launch == HealthOrbitLaunchQuickDown);
    *down_out = (position < view->num_sections - 1) || (view->launch == HealthOrbitLaunchQuickUp);
  }
}
#endif

//! Whether the bubbles of the buttons show: on the workout going on, after its countdown
static bool prv_buttons_shown(const HealthOrbitView *view) {
  return view->week && (view->list == HealthOrbitListWorkout) && (view->workout.countdown <= 0) &&
         (view->workout.status != HealthOrbitWorkoutStatusComplete);
}

//! Sets everything where it rests for the section, and the week or its card, or the day
static void prv_rest(HealthOrbitView *view) {
  view->animation = nullptr;
  view->leaving_shown = false;
  view->color_section = view->section;
  view->sidebar_from = view->color_section;
  view->color_swap_ms = COLOR_SWAP_MS;
  view->colors_swapped = true;
  if (view->days) {
    prv_init_day_card(view, &view->card);
  } else {
    prv_init_section_card(view, &view->card, view->section);
  }
  view->orbit_offset = prv_position(view, view->section) * HEALTH_ORBIT_STEP;
  view->day_offset = view->day * HEALTH_ORBIT_STEP;
  view->swap = view->days ? prv_swap(view) : 0;
  view->orbit_motion = &view->orbit_offset;
  view->orbit_from = view->orbit_offset;
  view->orbit_target = view->orbit_offset;
  view->turn = view->week ? -QUARTER_TURN : 0;
  // The week, and the days opened from it, keep the section's bubble alone
  view->neighbour_radius = (view->week || prv_days_from_week(view)) ? 0 : NEIGHBOUR_BUBBLE_RADIUS;
  view->card_shown = !view->week;
  view->week_shown = view->week;
  // Counting down to a workout, its rows are yet to come out of the notch
  const bool rows_hidden = (view->workout.countdown > 0);
  for (int i = 0; i < HEALTH_ORBIT_LIST_MAX_ROWS; i++) {
    view->row_travel[i] = rows_hidden ? 0 : ROW_AT_REST;
  }
  view->week_header_offset_y = 0;
  view->selection_from = view->week_selection;
  view->selection_travel = 0;
  view->list_top_from = view->list_top;
  view->list_scroll = view->list_top * HEALTH_WEEK_ROW_PITCH;
  view->workout.status_from = view->workout.status;
  view->workout.status_roll = 0;
  view->workout.countdown_from = view->workout.countdown;
  view->workout.time_roll = 0;
  view->workout.button_radius = prv_buttons_shown(view) ? HEALTH_WORKOUT_BUTTON_RADIUS : 0;
#if !PBL_ROUND
  bool up;
  bool down;
  prv_get_arrows(view, &up, &down);
  view->arrow_up = up ? HEALTH_ARROW_HEIGHT : 0;
  view->arrow_down = down ? HEALTH_ARROW_HEIGHT : 0;
#endif
  prv_schedule_workout_tick(view);
  layer_mark_dirty(&view->layer);
}

//! Redraws every frame, and changes the colors at their time
static void prv_frame_update(Animation *animation, AnimationProgress progress) {
  HealthOrbitView *view = animation_get_context(animation);
  const uint32_t elapsed = (int64_t)progress * animation_get_duration(animation, false, false) /
                           ANIMATION_NORMALIZED_MAX;
  if (elapsed >= view->color_swap_ms) {
    view->color_section = view->section;
    view->colors_swapped = true;
  }
  layer_mark_dirty(&view->layer);
}

static const AnimationImplementation s_frame_implementation = {
  .update = prv_frame_update,
};

static void prv_transition_stopped(Animation *animation, bool finished, void *context) {
  prv_rest(context);
}

static void prv_play(HealthOrbitView *view, Transition *transition) {
#if !PBL_ROUND
  // The arrows slide out of their slots as the transition starts, and into them for where it goes
  // as it ends
  bool up;
  bool down;
  prv_get_arrows(view, &up, &down);
  const uint32_t arrive = (transition->duration > (uint32_t)interpolate_moook_duration())
                              ? (transition->duration - interpolate_moook_duration())
                              : 0;
  prv_add_int16(transition, &view->arrow_up, up ? HEALTH_ARROW_HEIGHT : 0,
                (up && view->arrow_up == 0) ? arrive : 0, interpolate_moook_duration(),
                prv_moook_curve);
  prv_add_int16(transition, &view->arrow_down, down ? HEALTH_ARROW_HEIGHT : 0,
                (down && view->arrow_down == 0) ? arrive : 0, interpolate_moook_duration(),
                prv_moook_curve);
#endif
  view->colors_swapped = false;
  Animation *frame = animation_create();
  animation_set_implementation(frame, &s_frame_implementation);
  animation_set_handlers(frame, (AnimationHandlers){}, view);
  animation_set_duration(frame, transition->duration);
  transition->animations[transition->count++] = frame;
  view->animation = animation_spawn_create_from_array(transition->animations, transition->count);
  animation_set_handlers(view->animation, (AnimationHandlers){.stopped = prv_transition_stopped},
                         view);
  animation_schedule(view->animation);
}

//! Ends a transition at once, where it was going
static void prv_finish(HealthOrbitView *view) {
  if (view->animation) {
    animation_unschedule(view->animation);
  }
}

////////////////////////////////////////////////////////////////////////////////////////////////////
// Transitions

//! The card slides out the way the button goes as \a card slides in: the old rings snap back, the
//! new ones sweep in and its bubbles pop one after another
static void prv_add_card_slide(HealthOrbitView *view, Transition *transition,
                               const HealthOrbitCard *card, bool down) {
  const int16_t height = view->layer.bounds.size.h;
  view->leaving = view->card;
  view->leaving_shown = true;
  uint32_t sweeps[HEALTH_ORBIT_CARD_MAX_RINGS];
  uint32_t spans[HEALTH_ORBIT_CARD_MAX_RINGS];
  const int num_rings =
      health_orbit_card_get_sweeps(&view->leaving, view->health_data, sweeps, spans);
  for (int i = 0; i < num_rings; i++) {
    view->leaving.sweep[i] = sweeps[i];
    prv_add_uint32(transition, &view->leaving.sweep[i], 0, 0,
                   interpolate_moook_custom_duration(&s_retract), prv_retract_curve);
  }
  prv_add_int16(transition, &view->leaving.offset_y, down ? -height : height, 0, SLIDE_MS,
                timeline_animation_interpolate_moook_soft);

  view->card = *card;
  view->card.offset_y = down ? height : -height;
  prv_add_int16(transition, &view->card.offset_y, 0, 0, SLIDE_MS,
                timeline_animation_interpolate_moook_soft);
  const int num_new_rings =
      health_orbit_card_get_sweeps(&view->card, view->health_data, sweeps, nullptr);
  for (int i = 0; i < num_new_rings; i++) {
    view->card.sweep[i] = 0;
    prv_add_uint32(transition, &view->card.sweep[i], sweeps[i], CARD_SWEEP_DELAY,
                   interpolate_moook_custom_duration(&s_sweep), prv_sweep_curve);
  }
  for (int i = 0; i < health_orbit_card_get_num_bubbles(&view->card); i++) {
    view->card.bubble_radius[i] = 0;
    prv_add_int16(transition, &view->card.bubble_radius[i], HEALTH_ORBIT_CARD_BUBBLE_RADIUS,
                  CARD_BUBBLE_DELAY + FRAMES(i), interpolate_moook_duration(), prv_moook_curve);
  }
}

//! Turns \a motion, the sections', the days' or the swap between them, to \a target after \a delay
//! as the timeline scrolls, the colors of the section now showing sweeping in over the sidebar with
//! it from the side its bubble comes in from, over the colors it has as it starts: none if they
//! are the same section's
static void prv_add_orbit_turn(HealthOrbitView *view, Transition *transition, int16_t *motion,
                               int16_t target, uint32_t delay) {
  view->sidebar_from = view->color_section;
  view->orbit_motion = motion;
  view->orbit_from = *motion;
  view->orbit_target = target;
  view->orbit_down = (target > *motion);
  view->color_swap_ms = delay + COLOR_SWAP_MS;
  prv_add_int16(transition, motion, target, delay, SLIDE_MS,
                timeline_animation_interpolate_moook_soft);
}

//! Up or Down: the orbit turns a step, Up counterclockwise and Down clockwise, going on round the
//! way it turns to wrap past the ends, as the section's color sweeps in over the sidebar from the
//! side its bubble comes in from, and the cards slide
static void prv_animate_section(HealthOrbitView *view, HealthOrbitSection section, bool down) {
  prv_finish(view);
  Transition transition = {};
  view->section = section;
  if (section == HealthOrbitSectionWorkout) {
    workout_utils_note_app_opened();
    // Its card shows the workout going on from its first frame
    health_data_update_workout(view->health_data);
  }
  HealthOrbitCard card;
  prv_init_section_card(view, &card, section);
  prv_add_card_slide(view, &transition, &card, down);

  // The orbit keeps turning the way the button turns it, on round past the ends to wrap
  int16_t target = prv_position(view, section) * HEALTH_ORBIT_STEP;
  if (down && target < view->orbit_offset) {
    target += prv_orbit_length(view);
  } else if (!down && target > view->orbit_offset) {
    target -= prv_orbit_length(view);
  }
  prv_add_orbit_turn(view, &transition, &view->orbit_offset, target, 0);
  prv_play(view, &transition);
}

//! Reads the day the days are to show, for the card to have it all before its first frame
static void prv_load_day(HealthOrbitView *view, int day) {
  view->day = day;
  if (day > 0) {
    // Into the other slot, the leaving card's day keeping its own
    view->day_slot = !view->day_slot;
    health_data_day_get(view->health_data, day, &view->day_data[view->day_slot]);
  }
}

//! Up or Down on a day: the orbit of days turns a step, Down clockwise to the day before, Up
//! counterclockwise to the day after, and the cards slide, as between sections
static void prv_animate_day(HealthOrbitView *view, int day, bool down) {
  prv_finish(view);
  Transition transition = {};
  prv_load_day(view, day);
  HealthOrbitCard card;
  prv_init_day_card(view, &card);
  prv_add_card_slide(view, &transition, &card, down);
  prv_add_orbit_turn(view, &transition, &view->day_offset, day * HEALTH_ORBIT_STEP, 0);
  prv_play(view, &transition);
}

//! Select on the Today card: the orbit turns clockwise, the sections' bubbles going out
//! at the top as the days' come in from the bottom, today's to the notch. The card is today's
//! either way.
static void prv_animate_days_in(HealthOrbitView *view) {
  prv_finish(view);
  Transition transition = {};
  view->days = true;
  prv_load_day(view, 0);
  prv_init_day_card(view, &view->card);
  view->day_offset = 0;
  prv_add_orbit_turn(view, &transition, &view->swap, prv_swap(view), 0);
  prv_play(view, &transition);
}

//! Back on a day opened from the Today card: the orbit turns back counterclockwise, the
//! days' bubbles going out at the bottom as the sections' come back from the top, and the Today
//! card slides back in from above unless the day is today, as for Up
static void prv_animate_days_out_to_today(HealthOrbitView *view) {
  prv_finish(view);
  Transition transition = {};
  view->days = false;
  if (view->day > 0) {
    HealthOrbitCard card;
    prv_init_section_card(view, &card, view->section);
    prv_add_card_slide(view, &transition, &card, false /* down */);
  } else {
    prv_init_section_card(view, &view->card, view->section);
  }
  prv_add_orbit_turn(view, &transition, &view->swap, 0, 0);
  prv_play(view, &transition);
}

////////////////////////////////////////////////////////////////////////////////////////////////////
// Navigation

//! How far the line above the week rows is moved up to be off the display, under the banner
#define HEADER_HIDDEN_OFFSET (-(HEALTH_WEEK_ROW_TOP + 2))

//! How far up the line under the banner goes to be off the display: with the workout's time below
//! it, the time off the top as well, as the banner turns away from it
static int16_t prv_header_hidden_offset(HealthOrbitView *view) {
  return (view->list == HealthOrbitListWorkout)
             ? -(HEALTH_WORKOUT_TIME_Y + HEALTH_WORKOUT_TIME_ROLL / 2 + 4)
             : HEADER_HIDDEN_OFFSET;
}

//! On the workout going on, the bubbles of its buttons pop up after \a delay, as a card's do
static void prv_add_buttons_in(HealthOrbitView *view, Transition *transition, uint32_t delay) {
  if (view->list != HealthOrbitListWorkout || view->workout.countdown > 0 ||
      view->workout.status == HealthOrbitWorkoutStatusComplete) {
    return;
  }
  view->workout.button_radius = 0;
  prv_add_int16(transition, &view->workout.button_radius, HEALTH_WORKOUT_BUTTON_RADIUS, delay,
                interpolate_moook_duration(), prv_moook_curve);
}

//! The line under the banner, with the workout's time below it, slides out from under the banner
//! and back as cards slide, through the middle frames, rather than coming or leaving at once
static void prv_add_header_slide(HealthOrbitView *view, Transition *transition, int16_t to,
                                 uint32_t delay) {
  prv_add_int16(transition, &view->week_header_offset_y, to, delay, SLIDE_MS,
                timeline_animation_interpolate_moook_soft);
}

//! Each row leaves the notch where the notch is when it starts: the first two four frames into the
//! turn, then two more a frame
static uint32_t prv_row_out_delay(int index) {
  return FRAMES(4 - TURN_LEAD + index / 2);
}

//! Select, or Back from the days opened from the week: the card's rings snap back and its bubbles
//! pop out as it drops away, the sidebar turns a quarter round back to the top into the banner, and
//! the week's rows drop out of its notch, the most recent first, each a ball stretching into its
//! pill, the selected one's outline round it. From the days, the orbit turns back as it
//! turns up, the days' bubbles going out as the section's comes back, alone.
static void prv_animate_week_in(HealthOrbitView *view) {
  prv_finish(view);
  if (view->section != HealthOrbitSectionWorkout) {
    view->list = HealthOrbitListWeek;
  }
  // Its rows shade the walks and runs, or the deep sleep, from their first frame
  if (view->section == HealthOrbitSectionSteps) {
    health_data_read_week_walks(view->health_data);
  } else if (view->section == HealthOrbitSectionSleep) {
    health_data_read_past_deep_sleep(view->health_data);
  }
  const GSize display = view->layer.bounds.size;
  Transition transition = {};
  if (view->days) {
    // The week comes back with the day selected, scrolled as far as it takes
    view->week_selection = view->day;
    view->days = false;
    prv_add_orbit_turn(view, &transition, &view->swap, 0, 0);
  } else {
    // From the card, on today
    view->week_selection = 0;
  }
  view->selection_from = view->week_selection;
  view->list_top = (view->list == HealthOrbitListWeek)
                       ? health_orbit_week_top_day(view->week_selection, HEALTH_ORBIT_WEEK_NUM_DAYS)
                       : 0;
  view->list_top_from = view->list_top;
  view->list_scroll = view->list_top * HEALTH_WEEK_ROW_PITCH;
  view->week = true;
  view->week_shown = true;

  uint32_t sweeps[HEALTH_ORBIT_CARD_MAX_RINGS];
  uint32_t spans[HEALTH_ORBIT_CARD_MAX_RINGS];
  const int num_rings = health_orbit_card_get_sweeps(&view->card, view->health_data, sweeps, spans);
  for (int i = 0; i < num_rings; i++) {
    view->card.sweep[i] = sweeps[i];
    prv_add_uint32(&transition, &view->card.sweep[i], 0, 0,
                   interpolate_moook_custom_duration(&s_retract), prv_retract_curve);
    // The track snaps back with it
    view->card.track[i] = spans[i];
    prv_add_uint32(&transition, &view->card.track[i], 0, 0,
                   interpolate_moook_custom_duration(&s_retract), prv_retract_curve);
  }
  for (int i = 0; i < health_orbit_card_get_num_bubbles(&view->card); i++) {
    prv_add_int16(&transition, &view->card.bubble_radius[i], 0, 0, interpolate_moook_in_duration(),
                  prv_in_only_curve);
  }
  // The card drops away as cards slide, through the middle frames, rather than leaving at once
  prv_add_int16(&transition, &view->card.offset_y, display.h, 0, SLIDE_MS,
                timeline_animation_interpolate_moook_soft);
  prv_add_int16(&transition, &view->neighbour_radius, 0, 0, interpolate_moook_in_duration(),
                prv_in_only_curve);

  const uint32_t turn_duration = interpolate_moook_custom_duration(&s_turn);
  prv_add_int16(&transition, &view->turn, -QUARTER_TURN, 0, turn_duration, prv_turn_curve);
  for (int i = 0; i < HEALTH_ORBIT_LIST_MAX_ROWS; i++) {
    const uint32_t delay = prv_row_out_delay(i);
    const int32_t turn = prv_turn_curve(
        (int64_t)PBL_MIN(delay, turn_duration) * ANIMATION_NORMALIZED_MAX / turn_duration, 0,
        -QUARTER_TURN);
    view->row_start[i] = health_orbit_notch_tip(display, turn);
    view->row_travel[i] = 0;
    prv_add_int16(&transition, &view->row_travel[i], prv_row_path_length(view, i), delay,
                  interpolate_moook_duration(), prv_moook_curve);
  }
  // The line above the rows comes out from under the banner as the first rows land
  view->week_header_offset_y = prv_header_hidden_offset(view);
  prv_add_header_slide(view, &transition, 0, prv_row_out_delay(0) + FRAMES(3));
  prv_add_buttons_in(view, &transition, prv_row_out_delay(0) + FRAMES(5));
  prv_play(view, &transition);
}

//! Back, or Select on a day: the rows fold into balls and slip back into the notch, the oldest
//! first, the banner turns back down into the sidebar, and the section's card, or its card of
//! the day selected, comes back up as its rings sweep in and its bubbles pop. To the day, the orbit
//! then turns clockwise, the section's bubble going out at the top as the days' come in
//! from the bottom, the day's to the notch.
static void prv_animate_week_out(HealthOrbitView *view, bool to_day) {
  prv_finish(view);
  const GSize display = view->layer.bounds.size;
  Transition transition = {};
  view->week = false;
  view->card_shown = true;

  const GPoint notch = health_orbit_notch_tip(display, -QUARTER_TURN);
  for (int i = 0; i < HEALTH_ORBIT_LIST_MAX_ROWS; i++) {
    view->row_start[i] = notch;
    // From where it is, if it is yet to come out
    if (view->row_travel[i] == ROW_AT_REST) {
      view->row_travel[i] = prv_row_path_length(view, i);
    }
    // Three rows a frame
    const uint32_t delay = FRAMES((HEALTH_ORBIT_LIST_MAX_ROWS - 1 - i) / 3);
    prv_add_int16(&transition, &view->row_travel[i], 0, delay, interpolate_moook_duration(),
                  prv_moook_curve);
  }
  prv_add_header_slide(view, &transition, prv_header_hidden_offset(view), 0);
  // The bubbles of the buttons shrink away
  prv_add_int16(&transition, &view->workout.button_radius, 0, 0, interpolate_moook_duration(),
                prv_shrink_curve);

  const uint32_t turn_delay = FRAMES(3 - TURN_LEAD);
  prv_add_int16(&transition, &view->turn, 0, turn_delay,
                interpolate_moook_custom_duration(&s_turn_back), prv_turn_back_curve);

  if (to_day) {
    view->days = true;
    prv_load_day(view, view->week_selection);
    prv_init_day_card(view, &view->card);
    view->day_offset = view->day * HEALTH_ORBIT_STEP;
    prv_add_orbit_turn(view, &transition, &view->swap, prv_swap(view), DAYS_FROM_WEEK_DELAY);
  } else {
    prv_init_section_card(view, &view->card, view->section);
  }
  view->card.offset_y = display.h;
  // It rises as cards slide, its text coming up through the middle frames rather than at once
  prv_add_int16(&transition, &view->card.offset_y, 0, turn_delay, SLIDE_MS,
                timeline_animation_interpolate_moook_soft);
  uint32_t sweeps[HEALTH_ORBIT_CARD_MAX_RINGS];
  uint32_t spans[HEALTH_ORBIT_CARD_MAX_RINGS];
  const int num_rings = health_orbit_card_get_sweeps(&view->card, view->health_data, sweeps, spans);
  for (int i = 0; i < num_rings; i++) {
    view->card.sweep[i] = 0;
    prv_add_uint32(&transition, &view->card.sweep[i], sweeps[i], FRAMES(5 - TURN_LEAD),
                   interpolate_moook_custom_duration(&s_sweep_back), prv_sweep_back_curve);
    // The track sweeps in with it
    view->card.track[i] = 0;
    prv_add_uint32(&transition, &view->card.track[i], spans[i], FRAMES(5 - TURN_LEAD),
                   interpolate_moook_custom_duration(&s_sweep_back), prv_sweep_back_curve);
  }
  for (int i = 0; i < health_orbit_card_get_num_bubbles(&view->card); i++) {
    view->card.bubble_radius[i] = 0;
    prv_add_int16(&transition, &view->card.bubble_radius[i], HEALTH_ORBIT_CARD_BUBBLE_RADIUS,
                  FRAMES(6 - TURN_LEAD + i), interpolate_moook_duration(), prv_moook_curve);
  }
  if (!to_day) {
    prv_add_int16(&transition, &view->neighbour_radius, NEIGHBOUR_BUBBLE_RADIUS, FRAMES(6),
                  interpolate_moook_duration(), prv_moook_curve);
  }
  prv_play(view, &transition);
}

static void prv_show_section(HealthOrbitView *view, HealthOrbitSection section) {
  prv_finish(view);
  view->section = section;
  if (section == HealthOrbitSectionWorkout) {
    workout_utils_note_app_opened();
    health_data_update_workout(view->health_data);
  }
  prv_rest(view);
}

//! Up or Down in the week: the outline moves to the day above or below as the timeline's selection
//! moves, the days scrolling up under it once it is on the middle row as a round list's do, until
//! the oldest is on the bottom row, and stopping at the ends
static void prv_move_selection(HealthOrbitView *view, bool down) {
  const bool week = (view->list == HealthOrbitListWeek);
  const int num_rows = week ? HEALTH_ORBIT_WEEK_NUM_DAYS : health_orbit_list_num_rows(view->list);
  const int next = view->week_selection + (down ? 1 : -1);
  if (next < 0 || next >= num_rows) {
    return;
  }
  prv_finish(view);
  Transition transition = {};
  view->selection_from = view->week_selection;
  view->week_selection = next;
  view->selection_travel = 0;
  const int16_t travel = (next - view->selection_from) * prv_list_pitch(view);
  if (view->list == HealthOrbitListWorkoutKinds) {
    prv_add_int16(&transition, &view->selection_travel, travel, 0,
                  interpolate_moook_custom_duration(&s_glide), prv_glide_curve);
    prv_play(view, &transition);
    return;
  }
  view->list_top_from = view->list_top;
  if (week) {
    view->list_top = health_orbit_week_top_day(next, num_rows);
  }
  // The outline goes the way the button does, the days scrolling after it if they do
  prv_add_int16(&transition, &view->selection_travel, travel, 0, SLIDE_MS,
                timeline_animation_interpolate_moook_soft);
  if (view->list_top != view->list_top_from) {
    prv_add_int16(&transition, &view->list_scroll, view->list_top * HEALTH_WEEK_ROW_PITCH,
                  ROWS_FOLLOW_DELAY, SLIDE_MS, timeline_animation_interpolate_moook_soft);
  }
  prv_play(view, &transition);
}

//! Up or Down on a day: Down to the day before, Up to the day after, stopping at today and at the
//! oldest day the watch keeps, as time does not wrap
static void prv_move_day(HealthOrbitView *view, bool down) {
  const int next = view->day + (down ? 1 : -1);
  if (next < 0 || next >= HEALTH_DATA_NUM_DAYS) {
    return;
  }
  prv_animate_day(view, next, down);
}

////////////////////////////////////////////////////////////////////////////////////////////////////
// Workout

//! Reads the workout going on every second while the Workout section shows
#define WORKOUT_TICK_MS 1000

static void prv_workout_tick(void *context);

static void prv_schedule_workout_tick(HealthOrbitView *view) {
  if (!view->workout_timer && view->section == HealthOrbitSectionWorkout && !view->days) {
    view->workout_timer = app_timer_register(WORKOUT_TICK_MS, prv_workout_tick, view);
  }
}

static void prv_cancel_workout_tick(HealthOrbitView *view) {
  if (view->workout_timer) {
    app_timer_cancel(view->workout_timer);
    view->workout_timer = nullptr;
  }
}

//! The line under the banner rolls up to say \a status, the time with it when its color changes
static void prv_roll_status(HealthOrbitView *view, HealthOrbitWorkoutStatus status) {
  if (view->workout.status == status) {
    return;
  }
  prv_finish(view);
  Transition transition = {};
  view->workout.status_from = view->workout.status;
  view->workout.status = status;
  view->workout.status_roll = HEALTH_WORKOUT_STATUS_ROLL;
  prv_add_int16(&transition, &view->workout.status_roll, 0, 0, interpolate_moook_duration(),
                prv_moook_curve);
  if (status == HealthOrbitWorkoutStatusComplete) {
    // Its buttons are done with: their bubbles shrink away
    prv_add_int16(&transition, &view->workout.button_radius, 0, 0, interpolate_moook_duration(),
                  prv_shrink_curve);
  }
  prv_play(view, &transition);
}

//! What the line under the banner says for the workout going on
static HealthOrbitWorkoutStatus prv_workout_status(const HealthWorkoutData *workout) {
  return (workout->state == HealthWorkoutStatePaused) ? HealthOrbitWorkoutStatusPaused
                                                      : HealthOrbitWorkoutStatusRunning;
}

//! Shows the workout going on as the health data has it
static void prv_show_workout_data(HealthOrbitView *view) {
  const HealthWorkoutData *workout = health_data_workout_get(view->health_data);
  view->workout.workout = *workout;
  view->workout.type = workout->type;
}

//! Every second: the workout going on as it is now, or the next second of the countdown
static void prv_count_down(HealthOrbitView *view);

static void prv_workout_tick(void *context) {
  HealthOrbitView *view = context;
  view->workout_timer = nullptr;
  if (view->section != HealthOrbitSectionWorkout || view->days) {
    return;
  }
  if (view->workout.countdown > 0) {
    prv_count_down(view);
    prv_schedule_workout_tick(view);
    return;
  }
  const HealthWorkoutData last = *health_data_workout_get(view->health_data);
  health_data_update_workout(view->health_data);
  const HealthWorkoutData *workout = health_data_workout_get(view->health_data);
  const HealthOrbitWorkoutStatus status = view->workout.status;
  if (view->week && view->list == HealthOrbitListWorkout &&
      status != HealthOrbitWorkoutStatusComplete) {
    if (workout->state == HealthWorkoutStateRunning || workout->state == HealthWorkoutStatePaused) {
      prv_show_workout_data(view);
      // Paused or resumed elsewhere
      const HealthOrbitWorkoutStatus now = prv_workout_status(workout);
      if (now != status && status != HealthOrbitWorkoutStatusEnd) {
        prv_roll_status(view, now);
      }
    } else {
      // Ended elsewhere: its summary, as it was last
      prv_roll_status(view, HealthOrbitWorkoutStatusComplete);
    }
  }
  // Redrawn as the workout changes, each second while one goes on
  if (memcmp(&last, workout, sizeof(last)) != 0) {
    layer_mark_dirty(&view->layer);
  }
  prv_schedule_workout_tick(view);
}

//! Starts the workout counted down to, or shows the one another client started meanwhile
static void prv_start_workout(HealthOrbitView *view) {
  workout_service_start_workout(view->workout.type);
  health_data_update_workout(view->health_data);
  if (health_data_workout_get(view->health_data)->state != HealthWorkoutStateNone) {
    prv_show_workout_data(view);
  }
}

//! The next second of the countdown rolls up into place; after the last, the workout starts, its
//! time rolling up in its place as its rows drop out of the notch
static void prv_count_down(HealthOrbitView *view) {
  prv_finish(view);
  const GSize display = view->layer.bounds.size;
  Transition transition = {};
  HealthOrbitWorkoutScreen *screen = &view->workout;
  view->list = HealthOrbitListWorkout;
  screen->countdown_from = screen->countdown;
  screen->countdown--;
  screen->time_roll = HEALTH_WORKOUT_TIME_ROLL;
  prv_add_int16(&transition, &screen->time_roll, 0, 0, interpolate_moook_duration(),
                prv_moook_curve);
  if (screen->countdown == 0) {
    prv_start_workout(view);
    const GPoint notch = health_orbit_notch_tip(display, -QUARTER_TURN);
    for (int i = 0; i < HEALTH_ORBIT_LIST_MAX_ROWS; i++) {
      view->row_start[i] = notch;
      view->row_travel[i] = 0;
      prv_add_int16(&transition, &view->row_travel[i], prv_row_path_length(view, i),
                    FRAMES(2 + i / 2), interpolate_moook_duration(), prv_moook_curve);
    }
    prv_add_buttons_in(view, &transition, FRAMES(6));
  }
  prv_play(view, &transition);
}

//! Select on a kind of workout: the rows fold into the notch as the line under the banner rolls up
//! to the kind's name, and the countdown to it rolls up below it
static void prv_animate_workout_countdown(HealthOrbitView *view) {
  prv_finish(view);
  const GSize display = view->layer.bounds.size;
  Transition transition = {};
  HealthOrbitWorkoutScreen *screen = &view->workout;
  screen->type = health_orbit_workout_kinds[view->week_selection];
  screen->workout = (HealthWorkoutData){.type = screen->type};
  const GPoint notch = health_orbit_notch_tip(display, -QUARTER_TURN);
  for (int i = 0; i < HEALTH_ORBIT_LIST_MAX_ROWS; i++) {
    view->row_start[i] = notch;
    view->row_travel[i] = prv_row_path_length(view, i);
    prv_add_int16(&transition, &view->row_travel[i], 0, FRAMES(HEALTH_WORKOUT_NUM_KINDS - 1 - i),
                  interpolate_moook_duration(), prv_moook_curve);
  }
  screen->status_from = screen->status;
  screen->status = HealthOrbitWorkoutStatusRunning;
  screen->status_roll = HEALTH_WORKOUT_STATUS_ROLL;
  prv_add_int16(&transition, &screen->status_roll, 0, 0, interpolate_moook_duration(),
                prv_moook_curve);
  screen->countdown_from = -1;
  screen->countdown = HEALTH_WORKOUT_COUNTDOWN;
  screen->time_roll = HEALTH_WORKOUT_TIME_ROLL;
  prv_add_int16(&transition, &screen->time_roll, 0, FRAMES(2), interpolate_moook_duration(),
                prv_moook_curve);
  prv_play(view, &transition);
  // Each second from now
  prv_cancel_workout_tick(view);
  prv_schedule_workout_tick(view);
}

//! Select on the Workout card: the kinds of workout to start, or the workout going on, turning the
//! one the watch detected into a workout, come out below the banner as the week does
static void prv_open_workout(HealthOrbitView *view) {
  health_data_update_workout(view->health_data);
  const HealthWorkoutData *workout = health_data_workout_get(view->health_data);
  if (workout->state == HealthWorkoutStateDetected) {
    ActivitySession session = workout->session;
    workout_service_takeover_activity_session(&session);
    health_data_update_workout(view->health_data);
  }
  HealthOrbitWorkoutScreen *screen = &view->workout;
  if (workout->state == HealthWorkoutStateNone) {
    view->list = HealthOrbitListWorkoutKinds;
    *screen = (HealthOrbitWorkoutScreen){
      .status = HealthOrbitWorkoutStatusKinds,
      .countdown = -1,
      .countdown_from = -1
    };
  } else {
    view->list = HealthOrbitListWorkout;
    *screen = (HealthOrbitWorkoutScreen){.status = prv_workout_status(workout)};
    prv_show_workout_data(view);
  }
  prv_animate_week_in(view);
}

//! Select on a kind of workout counts down to it; on the workout, pause or resume it, end it once
//! asked, or after its summary, back to the card
static void prv_workout_select(HealthOrbitView *view) {
  if (view->workout.countdown > 0) {
    return;
  }
  if (view->list == HealthOrbitListWorkoutKinds) {
    prv_animate_workout_countdown(view);
    return;
  }
  switch (view->workout.status) {
    case HealthOrbitWorkoutStatusRunning:
    case HealthOrbitWorkoutStatusPaused:
      workout_service_pause_workout(!workout_service_is_paused());
      health_data_update_workout(view->health_data);
      prv_show_workout_data(view);
      prv_roll_status(view, prv_workout_status(health_data_workout_get(view->health_data)));
      return;
    case HealthOrbitWorkoutStatusEnd:
      workout_service_stop_workout();
      health_data_update_workout(view->health_data);
      prv_roll_status(view, HealthOrbitWorkoutStatusComplete);
      return;
    case HealthOrbitWorkoutStatusComplete:
      prv_animate_week_out(view, false /* to_day */);
      return;
    case HealthOrbitWorkoutStatusKinds:
      break;
  }
}

//! Takes back asking whether to end the workout: the line rolls back to how it is going
static void prv_cancel_end(HealthOrbitView *view) {
  health_data_update_workout(view->health_data);
  prv_roll_status(view, prv_workout_status(health_data_workout_get(view->health_data)));
}

//! Up or Down on the kinds of workout moves the selection, on as it is held; on the workout, Down,
//! by the End bubble, asks whether to end it, paused or not, and Up or Down takes that back, once
//! however long it is held
static void prv_workout_up_down(HealthOrbitView *view, bool down, bool repeating) {
  if (view->workout.countdown > 0) {
    return;
  }
  if (view->list == HealthOrbitListWorkoutKinds) {
    prv_move_selection(view, down);
    return;
  }
  if (repeating) {
    return;
  }
  const HealthOrbitWorkoutStatus status = view->workout.status;
  if (status == HealthOrbitWorkoutStatusEnd) {
    prv_cancel_end(view);
  } else if (down && (status == HealthOrbitWorkoutStatusRunning ||
                      status == HealthOrbitWorkoutStatusPaused)) {
    prv_roll_status(view, HealthOrbitWorkoutStatusEnd);
  }
}

//! Back on the workout: takes back asking to end it, or goes back to the card, the countdown
//! called off
static void prv_workout_back(HealthOrbitView *view) {
  if (view->workout.status == HealthOrbitWorkoutStatusEnd) {
    prv_cancel_end(view);
    return;
  }
  if (view->workout.countdown > 0) {
    prv_finish(view);
    view->workout.countdown = -1;
  }
  prv_animate_week_out(view, false /* to_day */);
}

//! Opened on the Workout section, as the Workout app does: the workout going on if there is one,
//! ended first and its summary shown if asked, or else the Workout card
static void prv_show_workout(HealthOrbitView *view, bool end) {
  prv_finish(view);
  view->section = HealthOrbitSectionWorkout;
  // Opened as the Workout app, with what the app does as it opens
  workout_utils_note_app_opened();
  health_data_update_workout(view->health_data);
  const HealthWorkoutData *workout = health_data_workout_get(view->health_data);
  if (workout->state == HealthWorkoutStateRunning || workout->state == HealthWorkoutStatePaused) {
    view->week = true;
    view->list = HealthOrbitListWorkout;
    view->workout = (HealthOrbitWorkoutScreen){.status = prv_workout_status(workout)};
    prv_show_workout_data(view);
    if (end) {
      workout_service_stop_workout();
      health_data_update_workout(view->health_data);
      view->workout.status = HealthOrbitWorkoutStatusComplete;
    }
  }
  prv_rest(view);
}

//! Up or Down, pressed or held: held, it steps on as pressed again, stopping where a press would
//! leave the app
static void prv_step(HealthOrbitView *view, bool down, bool repeating) {
  if (view->week && view->section == HealthOrbitSectionWorkout) {
    prv_workout_up_down(view, down, repeating);
    return;
  }
  if (view->week) {
    prv_move_selection(view, down);
    return;
  }
  if (view->days) {
    prv_move_day(view, down);
    return;
  }
  int next = prv_position(view, view->section) + (down ? 1 : -1);
  if (next < 0 || next >= view->num_sections) {
    switch (view->launch) {
      case HealthOrbitLaunchQuickUp:
      case HealthOrbitLaunchQuickDown:
        // Past Today, the way the app came in, it leaves; past Workout it stops
        if (!repeating && down == (view->launch == HealthOrbitLaunchQuickUp)) {
          app_window_stack_pop_all(true);
        }
        return;
      case HealthOrbitLaunchLauncher:
      case HealthOrbitLaunchCount:
        break;
    }
    next = (next < 0) ? (view->num_sections - 1) : 0;
  }
  prv_animate_section(view, view->order[next], down);
}

static void prv_up_down_click_handler(ClickRecognizerRef recognizer, void *context) {
  prv_step(context, click_recognizer_get_button_id(recognizer) == BUTTON_ID_DOWN,
           click_recognizer_is_repeating(recognizer));
}

static void prv_select_click_handler(ClickRecognizerRef recognizer, void *context) {
  HealthOrbitView *view = context;
  if (view->week && view->section == HealthOrbitSectionWorkout) {
    prv_workout_select(view);
  } else if (view->week) {
    prv_animate_week_out(view, true /* to_day */);
  } else if (view->days) {
    return;
  } else if (view->section == HealthOrbitSectionWorkout) {
    prv_open_workout(view);
  } else if (view->section == HealthOrbitSectionToday) {
    prv_animate_days_in(view);
  } else if (health_orbit_week_has_section(view->section)) {
    prv_animate_week_in(view);
#ifdef CONFIG_HRM
  } else if (view->section == HealthOrbitSectionHeart) {
    // The stock heart rate card's detail, its chart and zones
    health_hr_detail_card_push(view->health_data);
#endif
  }
}

static void prv_back_click_handler(ClickRecognizerRef recognizer, void *context) {
  HealthOrbitView *view = context;
  // Back to where the days were opened from, as it was
  if (view->week && view->section == HealthOrbitSectionWorkout) {
    prv_workout_back(view);
  } else if (prv_days_from_week(view)) {
    prv_animate_week_in(view);
  } else if (view->days) {
    prv_animate_days_out_to_today(view);
  } else if (view->week) {
    prv_animate_week_out(view, false /* to_day */);
  } else {
    app_window_stack_pop(true);
  }
}

static void prv_click_config_provider(void *context) {
  window_single_repeating_click_subscribe(BUTTON_ID_UP, STEP_REPEAT_MS, prv_up_down_click_handler);
  window_single_repeating_click_subscribe(BUTTON_ID_DOWN, STEP_REPEAT_MS,
                                          prv_up_down_click_handler);
  window_single_click_subscribe(BUTTON_ID_SELECT, prv_select_click_handler);
  window_single_click_subscribe(BUTTON_ID_BACK, prv_back_click_handler);
}

////////////////////////////////////////////////////////////////////////////////////////////////////
// API Functions

//! How the app was opened: with Up or Down as a quick launch, as the shell tells them apart, or
//! otherwise as from the launcher
static HealthOrbitLaunch prv_launch(void) {
  if (app_launch_reason() != APP_LAUNCH_QUICK_LAUNCH) {
    return HealthOrbitLaunchLauncher;
  }
  const AppQuickLaunchAction action = app_launch_get_quick_launch_action();
  if (action != APP_QUICK_LAUNCH_ACTION_TAP && action != APP_QUICK_LAUNCH_ACTION_HOLD) {
    return HealthOrbitLaunchLauncher;
  }
  switch (app_launch_button()) {
    case BUTTON_ID_UP:
      return HealthOrbitLaunchQuickUp;
    case BUTTON_ID_DOWN:
      return HealthOrbitLaunchQuickDown;
    default:
      return HealthOrbitLaunchLauncher;
  }
}

HealthOrbitView *health_orbit_view_create(HealthData *health_data) {
  HealthOrbitView *view = app_zalloc_check(sizeof(HealthOrbitView));
  *view = (HealthOrbitView){
    .health_data = health_data,
    .launch = prv_launch(),
    .neighbour_radius = NEIGHBOUR_BUBBLE_RADIUS,
  };
  for (int i = 0; i < HEALTH_ORBIT_NUM_SECTIONS; i++) {
    const HealthOrbitSection section = s_orbit_order[view->launch][i];
    if (prv_has_section(section)) {
      view->order[view->num_sections++] = section;
    }
  }
  for (int i = 0; i < HealthOrbitSectionCount; i++) {
    view->icons[i] = prv_create_icon(i, SELECTED_ICON_SIZE);
  }

  for (int i = 0; i < HEALTH_WORKOUT_NUM_KINDS; i++) {
    const ActivitySessionType type = health_orbit_workout_kinds[i];
    view->kind_icons[i] =
        prv_create_kind_icon(type, KIND_ICON_SIZE, health_orbit_workout_ink(type));
  }
  view->run_icon = prv_create_kind_icon(ActivitySessionType_Run, HEALTH_ORBIT_WORKOUT_SHOE_WIDTH,
                                        health_orbit_workout_color(ActivitySessionType_Run));

  view->crown = prv_create_editable_image(RESOURCE_ID_HEALTH_APP_CROWN);
  if (view->crown) {
    gdraw_command_image_scale(view->crown, CROWN_SIZE);
  }

  window_init(&view->window, WINDOW_NAME("Health Orbit"));
  window_set_user_data(&view->window, view);
  window_set_click_config_provider_with_context(&view->window, prv_click_config_provider, view);
  Layer *root = window_get_root_layer(&view->window);
  layer_init(&view->layer, &root->bounds);
  layer_set_update_proc(&view->layer, prv_layer_update_proc);
  layer_add_child(root, &view->layer);

  const HealthLaunchArgs launch_args = {.args = app_launch_get_args()};
  if (launch_args.card_type == HealthCardType_Sleep) {
    prv_show_section(view, HealthOrbitSectionSleep);
  } else if (HEALTH_ORBIT_WORKOUT && launch_args.card_type == HealthCardType_Workout) {
    prv_show_workout(view, launch_args.end_workout);
  } else {
    prv_show_section(view, HealthOrbitSectionToday);
  }
  return view;
}

void health_orbit_view_destroy(HealthOrbitView *view) {
  prv_finish(view);
  prv_cancel_workout_tick(view);
  for (int i = 0; i < HEALTH_WORKOUT_NUM_KINDS; i++) {
    gdraw_command_image_destroy(view->kind_icons[i]);
  }
  gdraw_command_image_destroy(view->run_icon);
  for (int i = 0; i < HealthOrbitSectionCount; i++) {
    gdraw_command_image_destroy(view->icons[i]);
  }
  gdraw_command_image_destroy(view->crown);
  layer_deinit(&view->layer);
  window_deinit(&view->window);
  pbl_i18n_free_all(view);
  app_free(view);
}

void health_orbit_view_push(HealthOrbitView *view) {
  app_window_stack_push(&view->window, true);
}

void health_orbit_view_mark_dirty(HealthOrbitView *view) {
  layer_mark_dirty(&view->layer);
}

#endif
