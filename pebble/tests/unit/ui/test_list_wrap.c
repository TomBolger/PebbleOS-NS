/* SPDX-FileCopyrightText: 2026 Core Devices LLC */
/* SPDX-License-Identifier: Apache-2.0 */

#include <pbl_test.h>
#include <pebble/applib/ui/animation_interpolate.h>
#include <pebble/applib/ui/list_wrap.h>

#define FRAME_H 260
#define ROW_H   52

//! The laps of a wrap show exactly what the list shows at rest at both ends: the lap landed on is
//! off the frame as the wrap starts, where the lap left is the list as it was, and the lap left is
//! off the frame once done. The laps never overlap.
static void prv_assert_laps(bool down, int16_t content_h, int16_t from_offset, int16_t to_offset) {
  const ListWrapLaps laps = list_wrap_laps(down, FRAME_H, content_h, from_offset, to_offset);
  const int16_t landed_start = to_offset + laps.from_shift;
  const int16_t left_start = landed_start + laps.loop;
  const int16_t left_end = to_offset + laps.loop;
  pbl_test_assert_eq(left_start, from_offset);
  if (down) {
    pbl_test_assert(laps.from_shift > 0);
    pbl_test_assert(laps.loop < 0);
    pbl_test_assert(landed_start >= FRAME_H);
    pbl_test_assert(left_end + content_h <= 0);
  } else {
    pbl_test_assert(laps.from_shift < 0);
    pbl_test_assert(laps.loop > 0);
    pbl_test_assert(landed_start + content_h <= 0);
    pbl_test_assert(left_end >= FRAME_H);
  }
  pbl_test_assert((laps.loop > 0 ? laps.loop : -laps.loop) >= content_h);
}

// A list resting a row past either end, as round lists with the pill do: the first row selected
// a row above the middle, the last a row below it
#define LONG_CONTENT_H (10 * ROW_H)
#define LONG_TOP       ROW_H
#define LONG_BOTTOM    (FRAME_H - LONG_CONTENT_H - ROW_H)

PBL_TEST(list_wrap, down_carries_on_round_a_loop) {
  const ListWrapLaps laps = list_wrap_laps(true, FRAME_H, LONG_CONTENT_H, LONG_BOTTOM, LONG_TOP);
  // The list moves up four rows, from the last row a row below the middle to the first row a row
  // above it, with one row's gap between the last row and the first
  pbl_test_assert_eq(laps.from_shift, 4 * ROW_H);
  pbl_test_assert_eq(laps.loop, -(LONG_CONTENT_H + ROW_H));
  prv_assert_laps(true, LONG_CONTENT_H, LONG_BOTTOM, LONG_TOP);
}

PBL_TEST(list_wrap, up_is_the_mirror_of_down) {
  const ListWrapLaps down = list_wrap_laps(true, FRAME_H, LONG_CONTENT_H, LONG_BOTTOM, LONG_TOP);
  const ListWrapLaps up = list_wrap_laps(false, FRAME_H, LONG_CONTENT_H, LONG_TOP, LONG_BOTTOM);
  pbl_test_assert_eq(up.from_shift, -down.from_shift);
  pbl_test_assert_eq(up.loop, -down.loop);
  prv_assert_laps(false, LONG_CONTENT_H, LONG_TOP, LONG_BOTTOM);
}

static int s_updates;
static int s_stops;
static int16_t s_last_shift;

static void prv_update(ListWrap *wrap, void *context) {
  s_updates++;
  s_last_shift = list_wrap_shift(wrap);
}

static void prv_stopped(ListWrap *wrap, void *context) {
  s_stops++;
  pbl_test_assert_ptr_eq(wrap->animation, nullptr);
}

PBL_TEST(list_wrap, a_short_list_bounces) {
  // A list resting in one place whatever is selected is drawn once, where it rests, and only its
  // highlight moves
  const ListWrapLaps laps = list_wrap_bounce(ROW_H, ROW_H);
  pbl_test_assert(list_wrap_bounces(laps));
  pbl_test_assert_eq(laps.from_shift, 0);
  pbl_test_assert_eq(laps.loop, 0);
  // One that rests a little differently with the other end selected, or that something else left
  // elsewhere, glides from there to where it rests with the same curve
  pbl_test_assert_eq(list_wrap_bounce(ROW_H - 12, ROW_H).from_shift, -12);
  pbl_test_assert(list_wrap_bounces(list_wrap_bounce(-ROW_H, ROW_H)));
  pbl_test_assert_eq(list_wrap_bounce(-ROW_H, ROW_H).from_shift, -2 * ROW_H);
  // A wrap round the loop is never a bounce
  pbl_test_assert(
      !list_wrap_bounces(list_wrap_laps(true, FRAME_H, LONG_CONTENT_H, LONG_BOTTOM, LONG_TOP)));
  pbl_test_assert(
      !list_wrap_bounces(list_wrap_laps(false, FRAME_H, LONG_CONTENT_H, LONG_TOP, LONG_BOTTOM)));
}

PBL_TEST(list_wrap, a_bounce_moves_the_highlight_end_to_end) {
  s_updates = 0;
  s_stops = 0;
  ListWrap wrap;
  pbl_test_assert(
      list_wrap_start(&wrap, list_wrap_bounce(ROW_H, ROW_H), prv_update, prv_stopped, nullptr));
  // The highlight starts on the last row and lands on the first, the list staying put
  pbl_test_assert_eq(list_wrap_shift(&wrap), 0);
  pbl_test_assert_eq(list_wrap_interpolate(&wrap, 2 * ROW_H, 0), 2 * ROW_H);
  wrap.progress = ANIMATION_NORMALIZED_MAX / 2;
  pbl_test_assert_eq(list_wrap_shift(&wrap), 0);
  const int16_t middle = list_wrap_interpolate(&wrap, 2 * ROW_H, 0);
  pbl_test_assert((middle > 0) && (middle < 2 * ROW_H));
  list_wrap_stop(&wrap);
  pbl_test_assert_eq(s_stops, 1);
  pbl_test_assert_eq(s_last_shift, 0);
  pbl_test_assert_eq(list_wrap_interpolate(&wrap, 2 * ROW_H, 0), 0);
}

PBL_TEST(list_wrap, a_list_stopping_at_its_ends_closes_the_loop) {
  // A list whose end spaces are content of its own needs no gap between its laps
  const int16_t content_h = 600;
  const ListWrapLaps laps = list_wrap_laps(true, FRAME_H, content_h, FRAME_H - content_h, 0);
  pbl_test_assert_eq(laps.loop, -content_h);
  prv_assert_laps(true, content_h, FRAME_H - content_h, 0);
  prv_assert_laps(false, content_h, 0, FRAME_H - content_h);
}

PBL_TEST(list_wrap, carries_on_from_a_list_still_moving) {
  // The wrap starts from wherever a step still under way left the list
  for (int16_t from = LONG_BOTTOM - ROW_H; from <= LONG_BOTTOM + ROW_H; from += 7) {
    prv_assert_laps(true, LONG_CONTENT_H, from, LONG_TOP);
  }
  for (int16_t from = LONG_TOP - ROW_H; from <= LONG_TOP + ROW_H; from += 7) {
    prv_assert_laps(false, LONG_CONTENT_H, from, LONG_BOTTOM);
  }
}

PBL_TEST(list_wrap, curve_is_a_round_list_step) {
  pbl_test_assert_eq(list_wrap_duration(), interpolate_moook_soft_duration(3));
  pbl_test_assert_eq(list_wrap_curve(0, 208, 0), 208);
  pbl_test_assert_eq(list_wrap_curve(ANIMATION_NORMALIZED_MAX, 208, 0), 0);
  // Moook: it eases in the way it goes and settles back from a little past the end
  pbl_test_assert(list_wrap_curve(ANIMATION_NORMALIZED_MAX / 4, 208, 0) < 208);
  pbl_test_assert(list_wrap_curve(ANIMATION_NORMALIZED_MAX * 65 / 100, 208, 0) < 0);
}

PBL_TEST(list_wrap, stop_lands_it_once) {
  s_updates = 0;
  s_stops = 0;
  ListWrap wrap;
  const ListWrapLaps laps = list_wrap_laps(true, FRAME_H, LONG_CONTENT_H, LONG_BOTTOM, LONG_TOP);
  pbl_test_assert(list_wrap_start(&wrap, laps, prv_update, prv_stopped, nullptr));
  pbl_test_assert(wrap.animation != nullptr);
  // Before its first frame it shows the list as it was
  pbl_test_assert_eq(list_wrap_shift(&wrap), laps.from_shift);
  pbl_test_assert_eq(list_wrap_interpolate(&wrap, 10, 90), 10);

  list_wrap_stop(&wrap);
  pbl_test_assert_eq(s_updates, 1);
  pbl_test_assert_eq(s_stops, 1);
  pbl_test_assert_eq(s_last_shift, 0);
  pbl_test_assert_eq(list_wrap_interpolate(&wrap, 10, 90), 90);

  list_wrap_stop(&wrap);
  pbl_test_assert_eq(s_updates, 1);
  pbl_test_assert_eq(s_stops, 1);
}
