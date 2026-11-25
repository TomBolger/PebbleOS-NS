/* SPDX-FileCopyrightText: 2026 Core Devices LLC */
/* SPDX-License-Identifier: Apache-2.0 */

#include "fake_pfs.h"
#include "test_health_app_includes.h"

#include <apps/system/health/data.h>

// The view's sections are chosen by its buttons, so the test drives it from the inside
#include <apps/system/health/orbit_view.c>

// Fakes
////////////////////////////////////

static uint32_t s_launch_args;

uint32_t app_launch_get_args(void) {
  return s_launch_args;
}

bool clock_is_24h_style(void) {
  return false;
}

//! What the health data does not keep, from today back: a week, then the same again each week
static const int32_t s_distance_history[] = {5600, 5100, 5750, 3540, 8200, 4430, 7020};
static const int32_t s_active_minutes_history[] = {47, 38, 52, 21, 74, 33, 61};

static int32_t prv_distance_on(int day) {
  return s_distance_history[day % PBL_DAY_PER_WEEK];
}

static int32_t prv_active_seconds_on(int day) {
  return s_active_minutes_history[day % PBL_DAY_PER_WEEK] * PBL_SEC_PER_MIN;
}

bool activity_get_metric(ActivityMetric metric, uint32_t history_len, int32_t *history) {
  pbl_test_assert(history_len <= ACTIVITY_HISTORY_DAYS);
  for (uint32_t i = 0; i < history_len; i++) {
    switch (metric) {
      case ActivityMetricDistanceMeters:
        history[i] = prv_distance_on(i);
        break;
      case ActivityMetricActiveSeconds:
        history[i] = prv_active_seconds_on(i);
        break;
      default:
        history[i] = 0;
        break;
    }
  }
  return true;
}

//! 9,120 steps on a typical day, 95 every quarter hour
bool activity_get_step_averages(enum pbl_weekday day_of_week, ActivityMetricAverages *averages) {
  for (int i = 0; i < ACTIVITY_NUM_METRIC_AVERAGES; i++) {
    averages->average[i] = 95;
  }
  return true;
}

bool activity_get_metric_typical(ActivityMetric metric, enum pbl_weekday day, int32_t *value_out) {
  // 7h 25m of sleep on a typical night
  *value_out = (metric == ActivityMetricSleepTotalSeconds) ? (7 * 60 + 25) * PBL_SEC_PER_MIN : 0;
  return true;
}

// Setup and Teardown
////////////////////////////////////

static GContext s_ctx;
static FrameBuffer s_fb;

GContext *graphics_context_get_current_context(void) {
  return &s_ctx;
}

//! Wednesday 25 November 2026, 15:45
#define NOW_UTC 1795621500

PBL_TEST_SETUP(health_orbit_view) {
  pbl_realtime_set(NOW_UTC);
  s_launch_args = 0;

  framebuffer_init(&s_fb, &(GSize){PBL_DISPLAY_WIDTH, PBL_DISPLAY_HEIGHT});
  framebuffer_clear(&s_fb);
  graphics_context_init(&s_ctx, &s_fb, GContextInitializationMode_App);
  s_app_state_get_graphics_context = &s_ctx;

  fake_spi_flash_init(0 /* offset */, 0x1000000 /* length */);
  fake_pfs_mount();
  pbl_fs_format("/");
  load_resource_fixture_in_flash(RESOURCES_FIXTURE_PATH, SYSTEM_RESOURCES_FIXTURE_NAME,
                                 false /* is_next */);
  resource_init();
}

static HealthOrbitView *s_view;

PBL_TEST_TEARDOWN(health_orbit_view) {
  if (s_view) {
    health_orbit_view_destroy(s_view);
    s_view = nullptr;
  }
}

// Helpers
//////////////////////

//! Sets the typical steps by 15:45, the 63 quarter hours before it, and over the whole day
static void prv_set_typical_steps(HealthData *data, int32_t by_now, int32_t whole_day) {
  const int now_quarter = 63;
  const int rest = ACTIVITY_NUM_METRIC_AVERAGES - now_quarter;
  data->step_averages.average[0] = by_now;
  for (int i = now_quarter; i < ACTIVITY_NUM_METRIC_AVERAGES; i++) {
    data->step_averages.average[i] = (whole_day - by_now) / rest;
  }
  data->step_averages.average[now_quarter] += (whole_day - by_now) % rest;
}

#define HOURS(h, m) (((h) * PBL_MIN_PER_HOUR + (m)) * PBL_SEC_PER_MIN)

//! A Wednesday afternoon's data: steps ahead of typical, a night shorter than typical
static HealthData prv_sample_data(void) {
  HealthData data = {
    .step_data = {7842, 7120, 8015, 4950, 11430, 6204, 9812},
    .current_distance_meters = 5600,
    .current_calories = 312,
    .current_active_seconds = 47 * PBL_SEC_PER_MIN,
    .monthly_step_average = 8455,
    .sleep_data =
        {HOURS(6, 52), HOURS(7, 20), HOURS(5, 56), HOURS(7, 48), HOURS(8, 31), HOURS(6, 15),
         HOURS(7, 2)},
    .typical_sleep = HOURS(7, 25),
    .deep_sleep = HOURS(1, 40),
    .deep_sleep_data =
        {HOURS(1, 40), HOURS(1, 28), HOURS(1, 0), HOURS(1, 45), HOURS(2, 0), HOURS(1, 10),
         HOURS(1, 35)},
    .sleep_start = -HOURS(0, 12),
    .sleep_end = HOURS(6, 40),
    .typical_sleep_start = -HOURS(0, 45),
    .typical_sleep_end = HOURS(6, 50),
    .monthly_sleep_average = HOURS(7, 10),
  };
  prv_set_typical_steps(&data, 6910, 9120);
  return data;
}

static void prv_render(HealthData *health_data, HealthOrbitSection section) {
  s_view = health_orbit_view_create(health_data);
  prv_show_section(s_view, section);
  window_set_on_screen(&s_view->window, true, true);
  window_render(&s_view->window, &s_ctx);
}

//! Shows the week at rest
static void prv_show_week(HealthOrbitView *view) {
  view->week = true;
  prv_rest(view);
}

// Tests
//////////////////////

static HealthData s_data;

PBL_TEST(health_orbit_view, render_today) {
  s_data = prv_sample_data();
  prv_render(&s_data, HealthOrbitSectionToday);
  pbl_test_check(gbitmap_pbi_eq(&s_ctx.dest_bitmap, TEST_PBI_FILE));
}

PBL_TEST(health_orbit_view, render_today_no_data) {
  s_data = (HealthData){};
  prv_render(&s_data, HealthOrbitSectionToday);
  pbl_test_check(gbitmap_pbi_eq(&s_ctx.dest_bitmap, TEST_PBI_FILE));
}

PBL_TEST(health_orbit_view, render_today_large) {
  s_data = prv_sample_data();
  s_data.step_data[0] = 98765;
  s_data.sleep_data[0] = HOURS(11, 58);
  s_data.deep_sleep = HOURS(10, 59);
  s_data.current_distance_meters = 88800;
  s_data.current_active_seconds = 888 * PBL_SEC_PER_MIN;
  prv_render(&s_data, HealthOrbitSectionToday);
  pbl_test_check(gbitmap_pbi_eq(&s_ctx.dest_bitmap, TEST_PBI_FILE));
}

PBL_TEST(health_orbit_view, render_steps) {
  s_data = prv_sample_data();
  prv_render(&s_data, HealthOrbitSectionSteps);
  pbl_test_check(gbitmap_pbi_eq(&s_ctx.dest_bitmap, TEST_PBI_FILE));
}

PBL_TEST(health_orbit_view, render_steps_no_data) {
  s_data = (HealthData){};
  prv_render(&s_data, HealthOrbitSectionSteps);
  pbl_test_check(gbitmap_pbi_eq(&s_ctx.dest_bitmap, TEST_PBI_FILE));
}

PBL_TEST(health_orbit_view, render_steps_large) {
  // The longest numbers fit their lines, pill and bubbles
  s_data = prv_sample_data();
  s_data.step_data[0] = 98765;
  prv_set_typical_steps(&s_data, 12345, 99999);
  s_data.current_distance_meters = 88800;
  s_data.current_calories = 4321;
  s_data.current_active_seconds = 888 * PBL_SEC_PER_MIN;
  prv_render(&s_data, HealthOrbitSectionSteps);
  pbl_test_check(gbitmap_pbi_eq(&s_ctx.dest_bitmap, TEST_PBI_FILE));
}

PBL_TEST(health_orbit_view, render_sleep) {
  s_data = prv_sample_data();
  prv_render(&s_data, HealthOrbitSectionSleep);
  pbl_test_check(gbitmap_pbi_eq(&s_ctx.dest_bitmap, TEST_PBI_FILE));
}

PBL_TEST(health_orbit_view, render_sleep_no_data) {
  s_data = (HealthData){};
  prv_render(&s_data, HealthOrbitSectionSleep);
  pbl_test_check(gbitmap_pbi_eq(&s_ctx.dest_bitmap, TEST_PBI_FILE));
}

PBL_TEST(health_orbit_view, render_sleep_long) {
  // A long night, longer than typical, fits its lines, pill and bubbles
  s_data = prv_sample_data();
  s_data.sleep_data[0] = HOURS(11, 58);
  s_data.deep_sleep = HOURS(10, 59);
  s_data.typical_sleep = HOURS(8, 59);
  s_data.monthly_sleep_average = HOURS(10, 48);
  s_data.sleep_start = HOURS(20, 58);
  s_data.sleep_end = HOURS(8, 56);
  prv_render(&s_data, HealthOrbitSectionSleep);
  pbl_test_check(gbitmap_pbi_eq(&s_ctx.dest_bitmap, TEST_PBI_FILE));
}

PBL_TEST(health_orbit_view, render_sleep_nap) {
  // Under an hour, only the minutes
  s_data = prv_sample_data();
  s_data.sleep_data[0] = HOURS(0, 42);
  s_data.deep_sleep = HOURS(0, 9);
  s_data.sleep_start = HOURS(13, 5);
  s_data.sleep_end = HOURS(13, 47);
  prv_render(&s_data, HealthOrbitSectionSleep);
  pbl_test_check(gbitmap_pbi_eq(&s_ctx.dest_bitmap, TEST_PBI_FILE));
}

PBL_TEST(health_orbit_view, render_steps_week) {
  s_data = prv_sample_data();
  prv_render(&s_data, HealthOrbitSectionSteps);
  prv_show_week(s_view);
  window_render(&s_view->window, &s_ctx);
  pbl_test_check(gbitmap_pbi_eq(&s_ctx.dest_bitmap, TEST_PBI_FILE));
}

PBL_TEST(health_orbit_view, render_sleep_week) {
  s_data = prv_sample_data();
  prv_render(&s_data, HealthOrbitSectionSleep);
  prv_show_week(s_view);
  window_render(&s_view->window, &s_ctx);
  pbl_test_check(gbitmap_pbi_eq(&s_ctx.dest_bitmap, TEST_PBI_FILE));
}

PBL_TEST(health_orbit_view, render_steps_week_no_data) {
  s_data = (HealthData){};
  prv_render(&s_data, HealthOrbitSectionSteps);
  prv_show_week(s_view);
  window_render(&s_view->window, &s_ctx);
  pbl_test_check(gbitmap_pbi_eq(&s_ctx.dest_bitmap, TEST_PBI_FILE));
}

PBL_TEST(health_orbit_view, render_sleep_week_long) {
  // The longest values fit their rows, and the line above them the bezel
  s_data = prv_sample_data();
  for (int i = 0; i < HEALTH_ORBIT_WEEK_NUM_ROWS; i++) {
    s_data.sleep_data[i] = HOURS(11, 58) - i * HOURS(0, 1);
  }
  s_data.typical_sleep = HOURS(10, 59);
  prv_render(&s_data, HealthOrbitSectionSleep);
  prv_show_week(s_view);
  window_render(&s_view->window, &s_ctx);
  pbl_test_check(gbitmap_pbi_eq(&s_ctx.dest_bitmap, TEST_PBI_FILE));
}

PBL_TEST(health_orbit_view, render_steps_week_selected) {
  // Down moves the outline from today to the day before, then to the one before that
  s_data = prv_sample_data();
  prv_render(&s_data, HealthOrbitSectionSteps);
  prv_show_week(s_view);
  prv_move_selection(s_view, true /* down */);
  prv_move_selection(s_view, true /* down */);
  prv_rest(s_view);
  window_render(&s_view->window, &s_ctx);
  pbl_test_check(gbitmap_pbi_eq(&s_ctx.dest_bitmap, TEST_PBI_FILE));
}

PBL_TEST(health_orbit_view, render_day) {
  // Select on Monday in the week of steps opens Monday's overview, laid out as the Today card
  s_data = prv_sample_data();
  prv_render(&s_data, HealthOrbitSectionSteps);
  prv_show_week(s_view);
  s_view->week_selection = 2;
  prv_select_click_handler(nullptr, s_view);
  prv_rest(s_view);
  window_render(&s_view->window, &s_ctx);
  pbl_test_check(gbitmap_pbi_eq(&s_ctx.dest_bitmap, TEST_PBI_FILE));
}

PBL_TEST(health_orbit_view, week_selection_stops_at_the_ends) {
  s_data = prv_sample_data();
  prv_render(&s_data, HealthOrbitSectionSleep);
  prv_select_click_handler(nullptr, s_view);
  prv_rest(s_view);
  pbl_test_assert(s_view->week);
  pbl_test_assert_eq(s_view->week_selection, 0);
  // Up on today stays there
  prv_move_selection(s_view, false /* down */);
  pbl_test_assert_eq(s_view->week_selection, 0);
  for (int i = 0; i < 2 * HEALTH_ORBIT_WEEK_NUM_ROWS; i++) {
    prv_move_selection(s_view, true /* down */);
  }
  pbl_test_assert_eq(s_view->week_selection, HEALTH_ORBIT_WEEK_NUM_ROWS - 1);
  // The outline moves from the row it was on
  prv_rest(s_view);
  prv_move_selection(s_view, false /* down */);
  pbl_test_assert_eq(s_view->selection_from, HEALTH_ORBIT_WEEK_NUM_ROWS - 1);
  pbl_test_assert_eq(s_view->week_selection, HEALTH_ORBIT_WEEK_NUM_ROWS - 2);
  pbl_test_assert_eq(s_view->selection_travel, 0);
}

PBL_TEST(health_orbit_view, day_opens_from_the_week_and_back) {
  s_data = prv_sample_data();
  prv_render(&s_data, HealthOrbitSectionSteps);
  prv_select_click_handler(nullptr, s_view);
  prv_rest(s_view);
  s_view->week_selection = 4;
  // Select opens the day selected
  prv_select_click_handler(nullptr, s_view);
  prv_rest(s_view);
  pbl_test_assert(!s_view->week);
  pbl_test_assert(s_view->day);
  pbl_test_assert(s_view->card.day == &s_view->day_data);
  pbl_test_assert_eq(s_view->day_data.days_ago, 4);
  pbl_test_assert_eq(s_view->day_data.steps, s_data.step_data[4]);
  pbl_test_assert_eq(s_view->day_data.distance_meters, prv_distance_on(4));
  pbl_test_assert_eq(s_view->day_data.active_seconds, prv_active_seconds_on(4));
  pbl_test_assert_eq(s_view->day_data.typical_steps, 9120);
  // Up and Down and Select do nothing on a day
  prv_select_click_handler(nullptr, s_view);
  pbl_test_assert(s_view->day);
  // Back goes back to the week with the day selected
  prv_back_click_handler(nullptr, s_view);
  prv_rest(s_view);
  pbl_test_assert(s_view->week);
  pbl_test_assert(!s_view->day);
  pbl_test_assert_eq(s_view->week_selection, 4);
  // And Back again to the section's card, the week starting on today the next time
  prv_back_click_handler(nullptr, s_view);
  prv_rest(s_view);
  pbl_test_assert(!s_view->week);
  pbl_test_assert(s_view->card.day == nullptr);
  prv_select_click_handler(nullptr, s_view);
  pbl_test_assert_eq(s_view->week_selection, 0);
}

PBL_TEST(health_orbit_view, day_reads_all_the_history_kept) {
  // The oldest day the watch keeps has all its overview, and none before it is read
  s_data = prv_sample_data();
  s_data.step_data[HEALTH_DATA_NUM_DAYS - 1] = 4321;
  s_data.sleep_data[HEALTH_DATA_NUM_DAYS - 1] = HOURS(6, 30);
  s_data.deep_sleep_data[HEALTH_DATA_NUM_DAYS - 1] = HOURS(1, 5);
  pbl_test_assert_eq(HEALTH_DATA_NUM_DAYS, ACTIVITY_HISTORY_DAYS);
  for (int days_ago = HEALTH_DATA_NUM_DAYS - 1; days_ago <= HEALTH_DATA_NUM_DAYS; days_ago++) {
    HealthDayData day;
    health_data_day_get(&s_data, days_ago, &day);
    pbl_test_assert_eq(day.days_ago, HEALTH_DATA_NUM_DAYS - 1);
    pbl_test_assert_eq(day.steps, 4321);
    pbl_test_assert_eq(day.sleep, HOURS(6, 30));
    pbl_test_assert_eq(day.deep_sleep, HOURS(1, 5));
    pbl_test_assert_eq(day.distance_meters, prv_distance_on(HEALTH_DATA_NUM_DAYS - 1));
    pbl_test_assert_eq(day.active_seconds, prv_active_seconds_on(HEALTH_DATA_NUM_DAYS - 1));
    pbl_test_assert_eq(day.typical_steps, 9120);
  }
}

PBL_TEST(health_orbit_view, wrap_keeps_turning_the_same_way) {
  s_data = prv_sample_data();
  prv_render(&s_data, HealthOrbitSectionToday);
  // Up on the first section turns on round counterclockwise to the last
  prv_animate_section(s_view, HealthOrbitSectionSleep, false /* down */);
  pbl_test_assert(s_view->orbit_target < s_view->orbit_from);
  pbl_test_assert_eq(s_view->orbit_target + HEALTH_ORBIT_LENGTH,
                     HealthOrbitSectionSleep * HEALTH_ORBIT_STEP);
  prv_rest(s_view);
  // Down on the last turns on round clockwise to the first
  prv_animate_section(s_view, HealthOrbitSectionToday, true /* down */);
  pbl_test_assert(s_view->orbit_target > s_view->orbit_from);
  pbl_test_assert_eq(s_view->orbit_target - HEALTH_ORBIT_LENGTH, 0);
  prv_rest(s_view);
  pbl_test_assert_eq(s_view->orbit_offset, 0);
}

PBL_TEST(health_orbit_view, select_on_today_keeps_the_card) {
  s_data = prv_sample_data();
  prv_render(&s_data, HealthOrbitSectionToday);
  prv_select_click_handler(nullptr, s_view);
  pbl_test_assert(!s_view->week);
  prv_render(&s_data, HealthOrbitSectionSteps);
}

PBL_TEST(health_orbit_view, launch_on_sleep) {
  s_launch_args = HealthCardType_Sleep;
  HealthOrbitView *view = health_orbit_view_create(&(HealthData){});
  pbl_test_assert_eq(view->section, HealthOrbitSectionSleep);
  pbl_test_assert_eq(view->orbit_offset, HealthOrbitSectionSleep * HEALTH_ORBIT_STEP);
  health_orbit_view_destroy(view);
}
