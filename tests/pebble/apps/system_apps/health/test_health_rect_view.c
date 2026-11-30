/* SPDX-FileCopyrightText: 2026 Core Devices LLC */
/* SPDX-License-Identifier: Apache-2.0 */

#include "fake_pfs.h"
#include "test_health_app_includes.h"

#include <pbl/services/activity/workout_service.h>

#include <apps/system/health/data_private.h>

// The rect view is the round one's, with the tab in place of the sidebar, driven from the inside
// as the round one's tests do
#include "test_health_orbit_view_fakes.h"

// Fakes
////////////////////////////////////

static bool s_hrm_present;
static bool s_heart_rate_enabled;
static int s_heart_detail_pushes;

bool activity_is_hrm_present(void) {
  return s_hrm_present;
}

bool activity_prefs_heart_rate_is_enabled(void) {
  return s_heart_rate_enabled;
}

uint8_t activity_prefs_heart_get_max_hr(void) {
  return 190;
}

void health_hr_detail_card_push(HealthData *health_data) {
  s_heart_detail_pushes++;
}

void clock_get_until_time_without_fulltime(char *buffer, int buf_size, time_t timestamp,
                                           int max_relative_hrs) {
  strncpy(buffer, "3 min ago", buf_size);
}

void test_health_rect_view__initialize(void) {
  prv_initialize();
  s_hrm_present = true;
  s_heart_rate_enabled = true;
  s_heart_detail_pushes = 0;
}

void test_health_rect_view__cleanup(void) {
  prv_cleanup();
}

// Helpers
//////////////////////

//! The sample data, with a heart rate of 72 read a few minutes ago, a resting 58, and minutes in
//! the zones
static HealthData prv_sample_data_with_heart(void) {
  HealthData data = prv_sample_data();
  data.hr_last_updated = NOW_UTC - 3 * PBL_SEC_PER_MIN;
  data.current_hr_bpm = 72;
  data.resting_hr_bpm = 58;
  data.hr_zone1_minutes = 21;
  data.hr_zone2_minutes = 13;
  data.hr_zone3_minutes = 6;
  return data;
}

static void prv_render_again(void) {
  window_render(&s_view->window, &s_ctx);
}

// Tests
//////////////////////

void test_health_rect_view__render_today(void) {
  s_data = prv_sample_data();
  prv_render(&s_data, HealthOrbitSectionToday);
  cl_check(gbitmap_pbi_eq(&s_ctx.dest_bitmap, TEST_PBI_FILE));
}

void test_health_rect_view__render_today_no_data(void) {
  s_data = (HealthData){};
  prv_render(&s_data, HealthOrbitSectionToday);
  cl_check(gbitmap_pbi_eq(&s_ctx.dest_bitmap, TEST_PBI_FILE));
}

void test_health_rect_view__render_today_sweeping(void) {
  // As the rings sweep in round the bezel, the walks and the deep sleep show as far as they have
  // come
  s_data = prv_sample_data();
  prv_render(&s_data, HealthOrbitSectionToday);
  s_view->card.sweep[0] = 300;
  s_view->card.sweep[1] = 160;
  prv_render_again();
  cl_check(gbitmap_pbi_eq(&s_ctx.dest_bitmap, TEST_PBI_FILE));
}

void test_health_rect_view__render_steps(void) {
  s_data = prv_sample_data();
  prv_render(&s_data, HealthOrbitSectionSteps);
  cl_check(gbitmap_pbi_eq(&s_ctx.dest_bitmap, TEST_PBI_FILE));
}

void test_health_rect_view__render_steps_no_data(void) {
  s_data = (HealthData){};
  prv_render(&s_data, HealthOrbitSectionSteps);
  cl_check(gbitmap_pbi_eq(&s_ctx.dest_bitmap, TEST_PBI_FILE));
}

void test_health_rect_view__render_sleep(void) {
  s_data = prv_sample_data();
  prv_render(&s_data, HealthOrbitSectionSleep);
  cl_check(gbitmap_pbi_eq(&s_ctx.dest_bitmap, TEST_PBI_FILE));
}

void test_health_rect_view__render_sleep_no_data(void) {
  s_data = (HealthData){};
  prv_render(&s_data, HealthOrbitSectionSleep);
  cl_check(gbitmap_pbi_eq(&s_ctx.dest_bitmap, TEST_PBI_FILE));
}

void test_health_rect_view__render_heart(void) {
  s_data = prv_sample_data_with_heart();
  prv_render(&s_data, HealthOrbitSectionHeart);
  cl_check(gbitmap_pbi_eq(&s_ctx.dest_bitmap, TEST_PBI_FILE));
}

void test_health_rect_view__render_heart_no_data(void) {
  s_data = (HealthData){};
  prv_render(&s_data, HealthOrbitSectionHeart);
  cl_check(gbitmap_pbi_eq(&s_ctx.dest_bitmap, TEST_PBI_FILE));
}

void test_health_rect_view__render_heart_off(void) {
  // With heart rate monitoring off, how to turn it on, as the stock card says
  s_heart_rate_enabled = false;
  s_data = prv_sample_data_with_heart();
  prv_render(&s_data, HealthOrbitSectionHeart);
  cl_check(gbitmap_pbi_eq(&s_ctx.dest_bitmap, TEST_PBI_FILE));
}

void test_health_rect_view__render_steps_paging(void) {
  // Half way down from Today to Steps: the cards sliding, the tab's bubble rolling and Steps' green
  // sweeping up over Today's blue from below
  s_data = prv_sample_data();
  prv_render(&s_data, HealthOrbitSectionToday);
  prv_up_down(s_view, true /* down */);
  const int16_t h = PBL_DISPLAY_HEIGHT;
  s_view->leaving.offset_y = -h / 2;
  s_view->card.offset_y = h / 2;
  s_view->orbit_offset = (s_view->orbit_from + s_view->orbit_target) / 2;
  prv_render_again();
  cl_check(gbitmap_pbi_eq(&s_ctx.dest_bitmap, TEST_PBI_FILE));
}

void test_health_rect_view__render_steps_week(void) {
  s_data = prv_sample_data();
  prv_render(&s_data, HealthOrbitSectionSteps);
  prv_show_week(s_view);
  prv_render_again();
  cl_check(gbitmap_pbi_eq(&s_ctx.dest_bitmap, TEST_PBI_FILE));
}

void test_health_rect_view__render_steps_week_selected(void) {
  s_data = prv_sample_data();
  prv_render(&s_data, HealthOrbitSectionSteps);
  prv_show_week(s_view);
  prv_move_selection(s_view, true /* down */);
  prv_move_selection(s_view, true /* down */);
  prv_rest(s_view);
  prv_render_again();
  cl_check(gbitmap_pbi_eq(&s_ctx.dest_bitmap, TEST_PBI_FILE));
}

void test_health_rect_view__render_steps_week_no_data(void) {
  s_data = (HealthData){};
  prv_render(&s_data, HealthOrbitSectionSteps);
  prv_show_week(s_view);
  prv_render_again();
  cl_check(gbitmap_pbi_eq(&s_ctx.dest_bitmap, TEST_PBI_FILE));
}

void test_health_rect_view__render_sleep_week(void) {
  s_data = prv_sample_data();
  prv_render(&s_data, HealthOrbitSectionSleep);
  prv_show_week(s_view);
  prv_render_again();
  cl_check(gbitmap_pbi_eq(&s_ctx.dest_bitmap, TEST_PBI_FILE));
}

void test_health_rect_view__render_steps_week_moving(void) {
  // On the way in: the rows coming out of the tab, the first ones landing, the line above them
  // coming out from under the tab
  s_data = prv_sample_data();
  prv_render(&s_data, HealthOrbitSectionSteps);
  prv_select_click_handler(nullptr, s_view);
  for (int i = 0; i < HEALTH_ORBIT_LIST_MAX_ROWS; i++) {
    s_view->row_travel[i] = PBL_MAX(prv_row_path_length(s_view, i) * (6 - 2 * i) / 6, 0);
  }
  s_view->week_header_offset_y = -20;
  s_view->card_shown = false;
  prv_render_again();
  cl_check(gbitmap_pbi_eq(&s_ctx.dest_bitmap, TEST_PBI_FILE));
}

void test_health_rect_view__render_day(void) {
  // Select on Monday in the week of steps: Monday's Steps card, its weekday in the tab
  s_data = prv_sample_data();
  prv_render(&s_data, HealthOrbitSectionSteps);
  prv_show_week(s_view);
  s_view->week_selection = 2;
  prv_select_click_handler(nullptr, s_view);
  prv_rest(s_view);
  prv_render_again();
  cl_check(gbitmap_pbi_eq(&s_ctx.dest_bitmap, TEST_PBI_FILE));
}

void test_health_rect_view__render_sleep_day(void) {
  s_data = prv_sample_data();
  prv_render(&s_data, HealthOrbitSectionSleep);
  prv_show_week(s_view);
  s_view->week_selection = 2;
  prv_select_click_handler(nullptr, s_view);
  prv_rest(s_view);
  prv_render_again();
  cl_check(gbitmap_pbi_eq(&s_ctx.dest_bitmap, TEST_PBI_FILE));
}

void test_health_rect_view__render_days_today(void) {
  // Select on Today: the card stays, the tab rolls to today's dot, Up no longer pages
  s_data = prv_sample_data();
  prv_render(&s_data, HealthOrbitSectionToday);
  prv_select_click_handler(nullptr, s_view);
  prv_rest(s_view);
  prv_render_again();
  cl_check(gbitmap_pbi_eq(&s_ctx.dest_bitmap, TEST_PBI_FILE));
}

void test_health_rect_view__render_day_before_today(void) {
  s_data = prv_sample_data();
  prv_render(&s_data, HealthOrbitSectionToday);
  prv_select_click_handler(nullptr, s_view);
  prv_rest(s_view);
  prv_up_down(s_view, true /* down */);
  prv_rest(s_view);
  prv_render_again();
  cl_check(gbitmap_pbi_eq(&s_ctx.dest_bitmap, TEST_PBI_FILE));
}

void test_health_rect_view__sections_page_today_steps_sleep_heart(void) {
  s_data = prv_sample_data();
  s_view = health_orbit_view_create(&s_data);
  cl_assert_equal_i(s_view->section, HealthOrbitSectionToday);
  const HealthOrbitSection down[] = {
    HealthOrbitSectionSteps, HealthOrbitSectionSleep, HealthOrbitSectionHeart,
    HealthOrbitSectionToday
  };
  for (size_t i = 0; i < PBL_ARRAY_SIZE(down); i++) {
    prv_up_down(s_view, true /* down */);
    prv_rest(s_view);
    cl_assert_equal_i(s_view->section, down[i]);
  }
  // Up from Today wraps round to Heart, a step back along the orbit, not round it
  const int16_t from = s_view->orbit_offset;
  prv_up_down(s_view, false /* down */);
  cl_assert_equal_i(s_view->orbit_target, from - HEALTH_ORBIT_STEP);
  prv_rest(s_view);
  cl_assert_equal_i(s_view->section, HealthOrbitSectionHeart);
  cl_assert_equal_i(s_num_pops, 0);
}

void test_health_rect_view__no_heart_without_a_monitor(void) {
  s_hrm_present = false;
  s_data = prv_sample_data();
  s_view = health_orbit_view_create(&s_data);
  cl_assert_equal_i(s_view->num_sections, 3);
  prv_up_down(s_view, false /* down */);
  prv_rest(s_view);
  cl_assert_equal_i(s_view->section, HealthOrbitSectionSleep);
}

void test_health_rect_view__no_workout_section(void) {
  // Emery keeps the Workout app, with its heart rate page
  s_data = prv_sample_data();
  s_view = health_orbit_view_create(&s_data);
  for (int i = 0; i < s_view->num_sections; i++) {
    cl_assert(s_view->order[i] != HealthOrbitSectionWorkout);
  }
  // A launch for the workout opens on Today
  s_launch_args = (HealthLaunchArgs){.card_type = HealthCardType_Workout}.args;
  health_orbit_view_destroy(s_view);
  s_view = health_orbit_view_create(&s_data);
  cl_assert_equal_i(s_view->section, HealthOrbitSectionToday);
  cl_assert(!s_view->week);
  cl_assert_equal_i(s_workout_opens, 0);
}

void test_health_rect_view__select_on_heart_opens_its_detail(void) {
  s_data = prv_sample_data_with_heart();
  s_view = health_orbit_view_create(&s_data);
  prv_show_section(s_view, HealthOrbitSectionHeart);
  prv_select_click_handler(nullptr, s_view);
  cl_assert_equal_i(s_heart_detail_pushes, 1);
  cl_assert(!s_view->week);
}

void test_health_rect_view__arrows_show_where_up_and_down_page(void) {
  s_data = prv_sample_data();
  s_view = health_orbit_view_create(&s_data);
  // From the launcher the sections wrap, so both ways page
  cl_assert_equal_i(s_view->arrow_up, HEALTH_ARROW_HEIGHT);
  cl_assert_equal_i(s_view->arrow_down, HEALTH_ARROW_HEIGHT);
  // In the week Up and Down move its selection: no arrows
  prv_show_section(s_view, HealthOrbitSectionSteps);
  prv_show_week(s_view);
  cl_assert_equal_i(s_view->arrow_up, 0);
  cl_assert_equal_i(s_view->arrow_down, 0);
  // On today's day there is no day after it
  prv_show_section(s_view, HealthOrbitSectionToday);
  s_view->week = false;
  prv_select_click_handler(nullptr, s_view);
  prv_rest(s_view);
  cl_assert_equal_i(s_view->arrow_up, 0);
  cl_assert_equal_i(s_view->arrow_down, HEALTH_ARROW_HEIGHT);
  // Nor one before the oldest kept
  for (int i = 0; i < HEALTH_DATA_NUM_DAYS; i++) {
    prv_up_down(s_view, true /* down */);
    prv_rest(s_view);
  }
  cl_assert_equal_i(s_view->day, HEALTH_DATA_NUM_DAYS - 1);
  cl_assert_equal_i(s_view->arrow_up, HEALTH_ARROW_HEIGHT);
  cl_assert_equal_i(s_view->arrow_down, 0);
}

void test_health_rect_view__quick_launch_arrows_include_leaving(void) {
  // Quick launched with Down, Today is on top and Up on it leaves the app, so its arrow shows as
  // the stock cards' does; Heart at the bottom stops
  prv_quick_launch(BUTTON_ID_DOWN);
  cl_assert_equal_i(s_view->section, HealthOrbitSectionToday);
  cl_assert_equal_i(s_view->arrow_up, HEALTH_ARROW_HEIGHT);
  prv_show_section(s_view, HealthOrbitSectionHeart);
  cl_assert_equal_i(s_view->arrow_down, 0);
  cl_assert_equal_i(s_view->arrow_up, HEALTH_ARROW_HEIGHT);
  prv_up_down(s_view, true /* down */);
  cl_assert_equal_i(s_num_pops, 0);
}

void test_health_rect_view__arrows_slide_as_the_week_opens(void) {
  // They slide out of their slots with the transition rather than vanish at once
  s_data = prv_sample_data();
  prv_render(&s_data, HealthOrbitSectionSteps);
  prv_select_click_handler(nullptr, s_view);
  cl_assert(s_view->week);
  cl_assert_equal_i(s_view->arrow_up, HEALTH_ARROW_HEIGHT);
  cl_assert(s_view->animation != nullptr);
}

void test_health_rect_view__held_down_pages_on_each_step_done_by_the_next(void) {
  // Held, Down pages on through the sections every STEP_REPEAT_MS, round past Heart, each step's
  // motion, the arrows' with it, over by the next
  s_data = prv_sample_data();
  prv_render(&s_data, HealthOrbitSectionToday);
  for (int i = 0; i < s_view->num_sections + 1; i++) {
    prv_step(s_view, true /* down */, true /* repeating */);
    cl_assert(s_last_transition_ms > 0);
    cl_assert(s_last_transition_ms <= STEP_REPEAT_MS);
    prv_rest(s_view);
  }
  cl_assert_equal_i(s_view->section, HealthOrbitSectionSteps);
}
