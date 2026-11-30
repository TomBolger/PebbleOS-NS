/* SPDX-FileCopyrightText: 2026 Core Devices LLC */
/* SPDX-License-Identifier: Apache-2.0 */

#include "fake_pfs.h"
#include "test_health_app_includes.h"

#include <pbl/services/activity/workout_service.h>

#include <apps/system/health/data_private.h>

// The view's sections are chosen by its buttons, so the test drives it from the inside
#include <apps/system/health/orbit_view.c>

//! Up or Down pressed once
static void prv_up_down(HealthOrbitView *view, bool down) {
  prv_step(view, down, false /* repeating */);
}

//! Wednesday 25 November 2026, 15:45
#define NOW_UTC 1795621500

// Fakes
////////////////////////////////////

static uint32_t s_launch_args;
static AppLaunchReason s_launch_reason;
static ButtonId s_launch_button;
static AppQuickLaunchAction s_quick_launch_action;
static int s_num_pops;

uint32_t app_launch_get_args(void) {
  return s_launch_args;
}

AppLaunchReason app_launch_reason(void) {
  return s_launch_reason;
}

ButtonId app_launch_button(void) {
  return s_launch_button;
}

AppQuickLaunchAction app_launch_get_quick_launch_action(void) {
  return s_quick_launch_action;
}

void app_window_stack_pop_all(const bool animated) {
  s_num_pops++;
}

//! How many times the workouts were opened, as the Workout app notes it
static int s_workout_opens;

void workout_utils_note_app_opened(void) {
  s_workout_opens++;
}

bool clock_is_24h_style(void) {
  return false;
}

//! What the health data does not keep, from today back: a week, then the same again each week
static const int32_t s_distance_history[] = {5600, 5100, 5750, 3540, 8200, 4430, 7020};
static const int32_t s_active_minutes_history[] = {47, 38, 52, 21, 74, 33, 61};

//! A day whose distance a phone's sync left in kilometres, or -1
static int s_distance_in_km_day;

static int32_t prv_distance_on(int day) {
  return (day == s_distance_in_km_day) ? 4 : s_distance_history[day % PBL_DAY_PER_WEEK];
}

//! 1.70 m tall, 70 kg
uint16_t activity_prefs_get_height_mm(void) {
  return 1700;
}

uint16_t activity_prefs_get_weight_dag(void) {
  return 7000;
}

ActivityGender activity_prefs_get_gender(void) {
  return ActivityGenderOther;
}

static int32_t prv_active_seconds_on(int day) {
  return s_active_minutes_history[day % PBL_DAY_PER_WEEK] * PBL_SEC_PER_MIN;
}

static int32_t prv_calories_on(int day) {
  return 1650 + (day % PBL_DAY_PER_WEEK) * 40;
}

//! Whether the watch was worn to bed last night, otherwise only the night before has sleep
static bool s_slept_last_night;

//! The sleep of the nights ending today and each day before it, and their deep sleep
static int32_t prv_sleep_on(int day) {
  static const int32_t seconds[] = {6 * 3600 + 52 * 60, 7 * 3600 + 20 * 60, 5 * 3600 + 56 * 60};
  return (day == 0 && !s_slept_last_night) ? 0 : seconds[day % PBL_ARRAY_SIZE(seconds)];
}

bool health_service_private_get_metric_history(HealthMetric metric, uint32_t history_len,
                                               int32_t *history) {
  for (uint32_t i = 0; i < history_len; i++) {
    history[i] = (metric == HealthMetricSleepSeconds) ? prv_sleep_on(i) : 0;
  }
  return true;
}

bool activity_get_metric(ActivityMetric metric, uint32_t history_len, int32_t *history) {
  cl_assert(history_len <= ACTIVITY_HISTORY_DAYS);
  for (uint32_t i = 0; i < history_len; i++) {
    switch (metric) {
      case ActivityMetricSleepRestfulSeconds:
        history[i] = prv_sleep_on(i) / 4;
        break;
      case ActivityMetricSleepEnterAtSeconds:
        history[i] = prv_sleep_on(i) ? -(i + 1) * PBL_SEC_PER_HOUR : 0;
        break;
      case ActivityMetricSleepExitAtSeconds:
        history[i] = prv_sleep_on(i) ? (i + 6) * PBL_SEC_PER_HOUR : 0;
        break;
      case ActivityMetricDistanceMeters:
        history[i] = prv_distance_on(i);
        break;
      case ActivityMetricActiveSeconds:
        history[i] = prv_active_seconds_on(i);
        break;
      case ActivityMetricActiveKCalories:
        history[i] = prv_calories_on(i) - 1500;
        break;
      case ActivityMetricRestingKCalories:
        history[i] = 1500;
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

//! The workout service, and the sessions the watch detected
static struct {
  bool ongoing;
  bool paused;
  ActivitySessionType type;
  WorkoutServiceMetrics metrics;
  int starts;
  int stops;
  int takeovers;
} s_workout;
static ActivitySession s_sessions[1];
static uint32_t s_num_sessions;

bool workout_service_is_workout_ongoing(void) {
  return s_workout.ongoing;
}

bool workout_service_is_workout_type_supported(ActivitySessionType type) {
  return (type == ActivitySessionType_Walk) || (type == ActivitySessionType_Run) ||
         (type == ActivitySessionType_Open);
}

bool workout_service_start_workout(ActivitySessionType type) {
  if (s_workout.ongoing) {
    return false;
  }
  s_workout.ongoing = true;
  s_workout.paused = false;
  s_workout.type = type;
  s_workout.metrics = (WorkoutServiceMetrics){};
  s_workout.starts++;
  return true;
}

bool workout_service_pause_workout(bool should_be_paused) {
  if (!s_workout.ongoing) {
    return false;
  }
  s_workout.paused = should_be_paused;
  return true;
}

bool workout_service_stop_workout(void) {
  if (!s_workout.ongoing) {
    return false;
  }
  s_workout.ongoing = false;
  s_workout.paused = false;
  s_workout.stops++;
  return true;
}

bool workout_service_takeover_activity_session(ActivitySession *session) {
  s_workout.takeovers++;
  s_num_sessions = 0;
  if (!workout_service_start_workout(session->type)) {
    return false;
  }
  s_workout.metrics = (WorkoutServiceMetrics){
    .duration_s = session->length_min * PBL_SEC_PER_MIN,
    .steps = session->step_data.steps,
    .distance_m = session->step_data.distance_meters,
    .active_kcal = session->step_data.active_kcalories,
  };
  return true;
}

bool workout_service_is_paused(void) {
  return s_workout.ongoing && s_workout.paused;
}

bool workout_service_get_current_workout_type(ActivitySessionType *type_out) {
  if (s_workout.ongoing) {
    *type_out = s_workout.type;
  }
  return s_workout.ongoing;
}

bool workout_service_get_current_workout_metrics(WorkoutServiceMetrics *metrics_out) {
  if (s_workout.ongoing) {
    *metrics_out = s_workout.metrics;
  }
  return s_workout.ongoing;
}

bool activity_get_sessions(uint32_t *session_entries, ActivitySession *sessions) {
  *session_entries = PBL_MIN(*session_entries, s_num_sessions);
  memcpy(sessions, s_sessions, *session_entries * sizeof(ActivitySession));
  return true;
}

//! Days of minutes the watch keeps, about as many as its minute file holds
#define MINUTE_HISTORY_DAYS 5

//! Steps of a minute of the sample days: about the house from 7:00 to 22:00, a walk each morning,
//! one at lunch with a stop at the shop, and a run every other evening
static uint8_t prv_minute_steps(time_t utc) {
  const int day = utc / PBL_SEC_PER_DAY;
  const int minute = (utc % PBL_SEC_PER_DAY) / PBL_SEC_PER_MIN;
  const int walk_start = 7 * PBL_MIN_PER_HOUR + 50 + (day % 3) * 25;
  const int walk_length = 30 + (day % 4) * 8;
  if (minute >= walk_start && minute < walk_start + walk_length) {
    return 104;
  }
  if ((minute >= 12 * PBL_MIN_PER_HOUR + 30 && minute < 12 * PBL_MIN_PER_HOUR + 45) ||
      (minute >= 12 * PBL_MIN_PER_HOUR + 50 && minute < 13 * PBL_MIN_PER_HOUR + 5)) {
    return 96;
  }
  if (day % 2 == 0 && minute >= 18 * PBL_MIN_PER_HOUR + 5 && minute < 18 * PBL_MIN_PER_HOUR + 35) {
    return 152;
  }
  if (minute >= 7 * PBL_MIN_PER_HOUR && minute < 22 * PBL_MIN_PER_HOUR && minute % 4 == 0) {
    return 25;
  }
  return 0;
}

static int s_minute_steps_reads;

bool activity_get_minute_steps(uint8_t *steps, uint32_t num_minutes, time_t utc_start) {
  s_minute_steps_reads++;
  cl_assert(num_minutes <= ACTIVITY_MINUTE_STEPS_MAX_MINUTES);
  utc_start -= utc_start % PBL_SEC_PER_MIN;
  const time_t oldest = pbl_realtime() - MINUTE_HISTORY_DAYS * PBL_SEC_PER_DAY;
  for (uint32_t i = 0; i < num_minutes; i++) {
    const time_t utc = utc_start + i * PBL_SEC_PER_MIN;
    steps[i] = (utc < oldest || utc > pbl_realtime()) ? 0 : prv_minute_steps(utc);
  }
  return true;
}

#define HOURS(h, m) (((h) * PBL_MIN_PER_HOUR + (m)) * PBL_SEC_PER_MIN)

//! Nights the watch kept the deep sleep of: those since it was updated to keep them
#define DEEP_SLEEP_KEPT_NIGHTS 5

//! When the deep sleep of the nights came, in minutes of their sleep, whether or not the health
//! data has sleep for them: last night's from 23:48 to 6:40, 6h 52m of sleep with 1h 40m of it
//! deep at 0:40, 2:30 and 4:10
//! A night before those kept whose deep sleep the phone filled in, 0 for none
static int s_phone_night;

static void prv_night_deep_spans(int night, ActivitySleepDeepSpans *spans_out) {
  *spans_out = (ActivitySleepDeepSpans){};
  if (night > 0 && night == s_phone_night) {
    *spans_out = (ActivitySleepDeepSpans){{{30, 60}, {200, 25}}};
  } else if (night == 0) {
    *spans_out = (ActivitySleepDeepSpans){{{52, 45}, {162, 35}, {262, 20}}};
  } else if (night > 0 && night < DEEP_SLEEP_KEPT_NIGHTS) {
    *spans_out = (ActivitySleepDeepSpans){
      {{40 + 7 * (night % 4), 40}, {150 + 9 * (night % 3), 30}, {250 + 6 * (night % 5), 20}}
    };
  }
}

//! Reads of the nights before last night kept in the activity settings file
static int s_past_nights_reads;

bool activity_get_sleep_deep_spans(uint32_t history_len, ActivitySleepDeepSpans *history) {
  cl_assert(history_len <= ACTIVITY_HISTORY_DAYS);
  s_past_nights_reads += (history_len > 1);
  for (uint32_t i = 0; i < history_len; i++) {
    prv_night_deep_spans(i, &history[i]);
  }
  return true;
}

//! How long the last transition played takes, all its animations done
static uint32_t s_last_transition_ms;

Animation *animation_spawn_create_from_array(Animation **animation_array, uint32_t array_len) {
  s_last_transition_ms = 0;
  for (uint32_t i = 0; i < array_len; i++) {
    const AnimationPrivate *animation = (AnimationPrivate *)animation_array[i];
    s_last_transition_ms =
        PBL_MAX(s_last_transition_ms, animation->delay_ms + animation->duration_ms);
  }
  return animation_create();
}

// Setup and Teardown
////////////////////////////////////

static GContext s_ctx;
static FrameBuffer s_fb;

GContext *graphics_context_get_current_context(void) {
  return &s_ctx;
}

void test_health_orbit_view__initialize(void) {
  pbl_realtime_set(NOW_UTC);
  s_launch_args = 0;
  s_launch_reason = APP_LAUNCH_SYSTEM;
  s_launch_button = BUTTON_ID_BACK;
  s_quick_launch_action = APP_QUICK_LAUNCH_ACTION_NONE;
  s_num_pops = 0;
  s_workout_opens = 0;
  s_workout = (typeof(s_workout)){};
  s_phone_night = 0;
  s_num_sessions = 0;
  s_minute_steps_reads = 0;
  s_slept_last_night = true;
  s_distance_in_km_day = -1;
  s_last_transition_ms = 0;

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

void test_health_orbit_view__cleanup(void) {
  time_util_update_timezone(&(TimezoneInfo){.tm_zone = "GMT"}, 0, 0);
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
  // Where the deep sleep and today's walks were, as the data is read
  for (int i = 0; i < HEALTH_DATA_NUM_DAYS; i++) {
    ActivitySleepDeepSpans night;
    prv_night_deep_spans(i, &night);
    for (int j = 0; data.sleep_data[i] > 0 && j < ACTIVITY_SLEEP_DEEP_SPANS_MAX; j++) {
      health_data_spans_add(&data.deep_sleep_spans[i], night.spans[j].start_min,
                            night.spans[j].start_min + night.spans[j].length_min);
    }
  }
  data.deep_sleep_midnight = time_start_of_today();
  health_data_update_walks(&data);
  return data;
}

static void prv_render(HealthData *health_data, HealthOrbitSection section) {
  s_view = health_orbit_view_create(health_data);
  prv_show_section(s_view, section);
  window_set_on_screen(&s_view->window, true, true);
  window_render(&s_view->window, &s_ctx);
}

//! Shows the week at rest, with what it reads as it comes in
static void prv_show_week(HealthOrbitView *view) {
  if (view->section == HealthOrbitSectionSteps) {
    health_data_read_week_walks(view->health_data);
  }
  view->week = true;
  prv_rest(view);
}

// Tests
//////////////////////

static HealthData s_data;

void test_health_orbit_view__render_today(void) {
  s_data = prv_sample_data();
  prv_render(&s_data, HealthOrbitSectionToday);
  cl_check(gbitmap_pbi_eq(&s_ctx.dest_bitmap, TEST_PBI_FILE));
}

void test_health_orbit_view__render_today_sweeping(void) {
  // As the rings sweep in, the walks and the deep sleep show as far as the fills have come, the
  // fills' ends round in the color of the stretch they are in
  s_data = prv_sample_data();
  prv_render(&s_data, HealthOrbitSectionToday);
  s_view->card.sweep[0] = TRIG_MAX_ANGLE / 5;
  s_view->card.sweep[1] = TRIG_MAX_ANGLE / 8;
  window_render(&s_view->window, &s_ctx);
  cl_check(gbitmap_pbi_eq(&s_ctx.dest_bitmap, TEST_PBI_FILE));
}

void test_health_orbit_view__render_today_no_data(void) {
  s_data = (HealthData){};
  prv_render(&s_data, HealthOrbitSectionToday);
  cl_check(gbitmap_pbi_eq(&s_ctx.dest_bitmap, TEST_PBI_FILE));
}

void test_health_orbit_view__render_today_no_sleep_last_night(void) {
  // Only the night before last has sleep, which the Today card must not show for last night
  s_slept_last_night = false;
  s_data = (HealthData){};
  health_data_update(&s_data);
  cl_assert_equal_i(s_data.sleep_data[1], prv_sleep_on(1));
  cl_assert_equal_i(health_data_current_sleep_get(&s_data), 0);
  cl_assert_equal_i(health_data_current_deep_sleep_get(&s_data), 0);
  cl_assert_equal_i(health_data_sleep_get_start_time(&s_data), 0);
  cl_assert_equal_i(health_data_sleep_get_end_time(&s_data), 0);
  cl_assert_equal_i(s_data.deep_sleep_spans[0].count, 0);
  HealthDayData day;
  health_data_day_get(&s_data, 0, &day);
  cl_assert_equal_i(day.sleep, 0);
  cl_assert_equal_i(day.deep_sleep, 0);
  cl_assert_equal_i(day.deep_sleep_spans.count, 0);
  // The night before last is still its own day's night
  health_data_day_get(&s_data, 1, &day);
  cl_assert_equal_i(day.sleep, prv_sleep_on(1));
  prv_render(&s_data, HealthOrbitSectionToday);
  cl_check(gbitmap_pbi_eq(&s_ctx.dest_bitmap, TEST_PBI_FILE));
}

void test_health_orbit_view__render_today_large(void) {
  s_data = prv_sample_data();
  s_data.step_data[0] = 98765;
  s_data.sleep_data[0] = HOURS(11, 58);
  s_data.deep_sleep = HOURS(10, 59);
  s_data.current_distance_meters = 88800;
  s_data.current_active_seconds = 888 * PBL_SEC_PER_MIN;
  prv_render(&s_data, HealthOrbitSectionToday);
  cl_check(gbitmap_pbi_eq(&s_ctx.dest_bitmap, TEST_PBI_FILE));
}

void test_health_orbit_view__render_steps(void) {
  s_data = prv_sample_data();
  prv_render(&s_data, HealthOrbitSectionSteps);
  cl_check(gbitmap_pbi_eq(&s_ctx.dest_bitmap, TEST_PBI_FILE));
}

//! The sidebar turning up into the banner, \a eighths of the way, its notch closing as it goes
static void prv_render_turning(int eighths) {
  s_data = prv_sample_data();
  s_view = health_orbit_view_create(&s_data);
  prv_show_section(s_view, HealthOrbitSectionSteps);
  s_view->turn = -QUARTER_TURN * eighths / 8;
  window_set_on_screen(&s_view->window, true, true);
  window_render(&s_view->window, &s_ctx);
}

void test_health_orbit_view__render_steps_turning(void) {
  // Filled a row at a time across the notch
  prv_render_turning(2);
  cl_check(gbitmap_pbi_eq(&s_ctx.dest_bitmap, TEST_PBI_FILE));
}

void test_health_orbit_view__render_steps_turned(void) {
  // Filled a column at a time across the notch, nearer the top
  prv_render_turning(6);
  cl_check(gbitmap_pbi_eq(&s_ctx.dest_bitmap, TEST_PBI_FILE));
}

void test_health_orbit_view__render_steps_no_data(void) {
  s_data = (HealthData){};
  prv_render(&s_data, HealthOrbitSectionSteps);
  cl_check(gbitmap_pbi_eq(&s_ctx.dest_bitmap, TEST_PBI_FILE));
}

void test_health_orbit_view__render_steps_large(void) {
  // The longest numbers fit their lines, pill and bubbles
  s_data = prv_sample_data();
  s_data.step_data[0] = 98765;
  prv_set_typical_steps(&s_data, 12345, 99999);
  s_data.current_distance_meters = 88800;
  s_data.current_calories = 4321;
  s_data.current_active_seconds = 888 * PBL_SEC_PER_MIN;
  prv_render(&s_data, HealthOrbitSectionSteps);
  cl_check(gbitmap_pbi_eq(&s_ctx.dest_bitmap, TEST_PBI_FILE));
}

void test_health_orbit_view__render_sleep(void) {
  s_data = prv_sample_data();
  prv_render(&s_data, HealthOrbitSectionSleep);
  cl_check(gbitmap_pbi_eq(&s_ctx.dest_bitmap, TEST_PBI_FILE));
}

void test_health_orbit_view__render_sleep_no_data(void) {
  s_data = (HealthData){};
  prv_render(&s_data, HealthOrbitSectionSleep);
  cl_check(gbitmap_pbi_eq(&s_ctx.dest_bitmap, TEST_PBI_FILE));
}

void test_health_orbit_view__render_sleep_long(void) {
  // A long night, longer than typical, fits its lines, pill and bubbles
  s_data = prv_sample_data();
  s_data.sleep_data[0] = HOURS(11, 58);
  s_data.deep_sleep = HOURS(10, 59);
  s_data.typical_sleep = HOURS(8, 59);
  s_data.monthly_sleep_average = HOURS(10, 48);
  s_data.sleep_start = HOURS(20, 58);
  s_data.sleep_end = HOURS(8, 56);
  s_data.deep_sleep_spans[0] = (HealthSpans){1, {{30, 30 + 10 * 60 + 59}}};
  prv_render(&s_data, HealthOrbitSectionSleep);
  cl_check(gbitmap_pbi_eq(&s_ctx.dest_bitmap, TEST_PBI_FILE));
}

void test_health_orbit_view__render_sleep_nap(void) {
  // Under an hour, only the minutes
  s_data = prv_sample_data();
  s_data.sleep_data[0] = HOURS(0, 42);
  s_data.deep_sleep = HOURS(0, 9);
  s_data.sleep_start = HOURS(13, 5);
  s_data.sleep_end = HOURS(13, 47);
  s_data.deep_sleep_spans[0] = (HealthSpans){1, {{18, 27}}};
  prv_render(&s_data, HealthOrbitSectionSleep);
  cl_check(gbitmap_pbi_eq(&s_ctx.dest_bitmap, TEST_PBI_FILE));
}

void test_health_orbit_view__render_steps_week(void) {
  s_data = prv_sample_data();
  prv_render(&s_data, HealthOrbitSectionSteps);
  prv_show_week(s_view);
  window_render(&s_view->window, &s_ctx);
  cl_check(gbitmap_pbi_eq(&s_ctx.dest_bitmap, TEST_PBI_FILE));
}

void test_health_orbit_view__render_sleep_week(void) {
  s_data = prv_sample_data();
  prv_render(&s_data, HealthOrbitSectionSleep);
  prv_show_week(s_view);
  window_render(&s_view->window, &s_ctx);
  cl_check(gbitmap_pbi_eq(&s_ctx.dest_bitmap, TEST_PBI_FILE));
}

void test_health_orbit_view__render_steps_week_no_data(void) {
  s_data = (HealthData){};
  prv_render(&s_data, HealthOrbitSectionSteps);
  prv_show_week(s_view);
  window_render(&s_view->window, &s_ctx);
  cl_check(gbitmap_pbi_eq(&s_ctx.dest_bitmap, TEST_PBI_FILE));
}

void test_health_orbit_view__render_sleep_week_long(void) {
  // The longest values fit their rows, and the line above them the bezel
  s_data = prv_sample_data();
  for (int i = 0; i < HEALTH_ORBIT_WEEK_NUM_ROWS; i++) {
    s_data.sleep_data[i] = HOURS(11, 58) - i * HOURS(0, 1);
  }
  s_data.typical_sleep = HOURS(10, 59);
  prv_render(&s_data, HealthOrbitSectionSleep);
  prv_show_week(s_view);
  window_render(&s_view->window, &s_ctx);
  cl_check(gbitmap_pbi_eq(&s_ctx.dest_bitmap, TEST_PBI_FILE));
}

void test_health_orbit_view__render_steps_week_selected(void) {
  // Down moves the outline from today to the day before, then to the one before that
  s_data = prv_sample_data();
  prv_render(&s_data, HealthOrbitSectionSteps);
  prv_show_week(s_view);
  prv_move_selection(s_view, true /* down */);
  prv_move_selection(s_view, true /* down */);
  prv_rest(s_view);
  window_render(&s_view->window, &s_ctx);
  cl_check(gbitmap_pbi_eq(&s_ctx.dest_bitmap, TEST_PBI_FILE));
}

void test_health_orbit_view__render_day(void) {
  // Select on Monday in the week of steps opens the days on Monday: the Steps card with Monday's
  // steps, and the orbit of days with Monday's bubble at the notch
  s_data = prv_sample_data();
  prv_render(&s_data, HealthOrbitSectionSteps);
  prv_show_week(s_view);
  s_view->week_selection = 2;
  prv_select_click_handler(nullptr, s_view);
  prv_rest(s_view);
  window_render(&s_view->window, &s_ctx);
  cl_check(gbitmap_pbi_eq(&s_ctx.dest_bitmap, TEST_PBI_FILE));
}

//! Opens the day \a row of the \a section's week, at rest
static void prv_render_week_day(HealthOrbitSection section, int row) {
  prv_render(&s_data, section);
  prv_show_week(s_view);
  s_view->week_selection = row;
  prv_select_click_handler(nullptr, s_view);
  prv_rest(s_view);
  window_render(&s_view->window, &s_ctx);
}

void test_health_orbit_view__render_sleep_day(void) {
  // Select on a night in the Sleep week opens the Sleep card with that night's sleep, in the
  // Sleep colors
  s_data = prv_sample_data();
  prv_render_week_day(HealthOrbitSectionSleep, 2);
  cl_check(gbitmap_pbi_eq(&s_ctx.dest_bitmap, TEST_PBI_FILE));
}

void test_health_orbit_view__render_steps_day_before_the_week(void) {
  // A day whose walks the watch no longer has shows its steps with none shaded
  s_data = prv_sample_data();
  prv_render(&s_data, HealthOrbitSectionSteps);
  prv_show_week(s_view);
  prv_select_click_handler(nullptr, s_view);
  prv_rest(s_view);
  for (int i = 0; i < HEALTH_DATA_WALK_DAYS; i++) {
    prv_move_day(s_view, true /* down */);
    prv_rest(s_view);
  }
  window_render(&s_view->window, &s_ctx);
  cl_assert_equal_i(s_view->card.day->walks.count, 0);
  cl_check(gbitmap_pbi_eq(&s_ctx.dest_bitmap, TEST_PBI_FILE));
}

void test_health_orbit_view__render_sleep_day_no_data(void) {
  // A night with no sleep shows the empty Sleep card
  s_data = prv_sample_data();
  s_data.sleep_data[3] = 0;
  s_data.deep_sleep_data[3] = 0;
  prv_render_week_day(HealthOrbitSectionSleep, 3);
  cl_assert_equal_i(s_view->card.day->sleep, 0);
  cl_check(gbitmap_pbi_eq(&s_ctx.dest_bitmap, TEST_PBI_FILE));
}

void test_health_orbit_view__render_steps_day_no_data(void) {
  s_data = prv_sample_data();
  s_data.step_data[3] = 0;
  prv_render_week_day(HealthOrbitSectionSteps, 3);
  cl_assert_equal_i(s_view->card.day->steps, 0);
  cl_check(gbitmap_pbi_eq(&s_ctx.dest_bitmap, TEST_PBI_FILE));
}

void test_health_orbit_view__day_data_has_calories_and_sleep_times(void) {
  s_data = prv_sample_data();
  HealthDayData day;
  health_data_day_get(&s_data, 0, &day);
  cl_assert_equal_i(day.calories, 312);
  cl_assert_equal_i(day.sleep_start, -HOURS(0, 12));
  cl_assert_equal_i(day.sleep_end, HOURS(6, 40));
  // Days before keep what the history has, and a night with no sleep has no times
  health_data_day_get(&s_data, 2, &day);
  cl_assert_equal_i(day.calories, prv_calories_on(2));
  cl_assert_equal_i(day.sleep_start, -3 * PBL_SEC_PER_HOUR);
  cl_assert_equal_i(day.sleep_end, 8 * PBL_SEC_PER_HOUR);
  s_data.sleep_data[2] = 0;
  health_data_day_get(&s_data, 2, &day);
  cl_assert_equal_i(day.sleep_start, 0);
  cl_assert_equal_i(day.sleep_end, 0);
}

void test_health_orbit_view__render_days_today(void) {
  // Select on the Today card keeps the card and swaps the sections for the days, today's a dot
  s_data = prv_sample_data();
  prv_render(&s_data, HealthOrbitSectionToday);
  prv_select_click_handler(nullptr, s_view);
  prv_rest(s_view);
  window_render(&s_view->window, &s_ctx);
  cl_check(gbitmap_pbi_eq(&s_ctx.dest_bitmap, TEST_PBI_FILE));
}

void test_health_orbit_view__week_selection_stops_at_the_ends(void) {
  s_data = prv_sample_data();
  prv_render(&s_data, HealthOrbitSectionSleep);
  prv_select_click_handler(nullptr, s_view);
  prv_rest(s_view);
  cl_assert(s_view->week);
  cl_assert_equal_i(s_view->week_selection, 0);
  // Up on today stays there
  prv_move_selection(s_view, false /* down */);
  cl_assert_equal_i(s_view->week_selection, 0);
  for (int i = 0; i < 2 * HEALTH_ORBIT_WEEK_NUM_DAYS; i++) {
    prv_move_selection(s_view, true /* down */);
  }
  cl_assert_equal_i(s_view->week_selection, HEALTH_ORBIT_WEEK_NUM_DAYS - 1);
  // The outline moves from the row it was on
  prv_rest(s_view);
  prv_move_selection(s_view, false /* down */);
  cl_assert_equal_i(s_view->selection_from, HEALTH_ORBIT_WEEK_NUM_DAYS - 1);
  cl_assert_equal_i(s_view->week_selection, HEALTH_ORBIT_WEEK_NUM_DAYS - 2);
  cl_assert_equal_i(s_view->selection_travel, 0);
}

//! Presses a button and lets what it does finish
static void prv_press(void (*handler)(ClickRecognizerRef, void *), int times) {
  for (int i = 0; i < times; i++) {
    handler(nullptr, s_view);
    prv_rest(s_view);
  }
}

static void prv_down(ClickRecognizerRef recognizer, void *context) {
  HealthOrbitView *view = context;
  prv_move_day(view, true /* down */);
}

static void prv_up(ClickRecognizerRef recognizer, void *context) {
  HealthOrbitView *view = context;
  prv_move_day(view, false /* down */);
}

static void prv_up_down_down(ClickRecognizerRef recognizer, void *context) {
  prv_up_down(context, true /* down */);
}

void test_health_orbit_view__days_open_from_today_and_back(void) {
  s_data = prv_sample_data();
  prv_render(&s_data, HealthOrbitSectionToday);
  prv_press(prv_select_click_handler, 1);
  cl_assert(s_view->days);
  cl_assert_equal_i(s_view->day, 0);
  cl_assert_equal_i(s_view->swap, prv_swap(s_view));
  // Today is the Today card itself
  cl_assert(s_view->card.day == nullptr);
  cl_assert_equal_i(s_view->card.section, HealthOrbitSectionToday);
  // Down goes back a day, the orbit of days turning a step
  prv_press(prv_down, 1);
  cl_assert_equal_i(s_view->day, 1);
  cl_assert_equal_i(s_view->day_offset, HEALTH_ORBIT_STEP);
  cl_assert(s_view->card.day == &s_view->day_data[s_view->day_slot]);
  cl_assert_equal_i(s_view->card.day->days_ago, 1);
  cl_assert_equal_i(s_view->card.day->steps, s_data.step_data[1]);
  // Select does nothing on a day
  prv_press(prv_select_click_handler, 1);
  cl_assert(s_view->days);
  cl_assert_equal_i(s_view->day, 1);
  // Up comes forward a day, and stops at today
  prv_press(prv_up, 3);
  cl_assert_equal_i(s_view->day, 0);
  cl_assert_equal_i(s_view->day_offset, 0);
  // Back swaps the days for the sections again, on the Today card
  prv_press(prv_back_click_handler, 1);
  cl_assert(!s_view->days);
  cl_assert_equal_i(s_view->section, HealthOrbitSectionToday);
  cl_assert_equal_i(s_view->swap, 0);
  cl_assert_equal_i(s_view->neighbour_radius, NEIGHBOUR_BUBBLE_RADIUS);
  cl_assert(s_view->card.day == nullptr);
}

void test_health_orbit_view__days_swap_turns_as_the_buttons_say(void) {
  s_data = prv_sample_data();
  prv_render(&s_data, HealthOrbitSectionToday);
  // In, clockwise, the days coming up from below with Today's colors
  prv_select_click_handler(nullptr, s_view);
  cl_assert(s_view->orbit_motion == &s_view->swap);
  cl_assert(s_view->orbit_down);
  cl_assert_equal_i(s_view->orbit_target, prv_swap(s_view));
  // The card stays today's, so nothing slides
  cl_assert(!s_view->leaving_shown);
  prv_rest(s_view);
  // Down and Up turn the days as the sections turn
  prv_move_day(s_view, true /* down */);
  cl_assert(s_view->orbit_motion == &s_view->day_offset);
  cl_assert(s_view->orbit_down);
  cl_assert(s_view->leaving_shown);
  cl_assert(s_view->leaving.day == nullptr);
  prv_rest(s_view);
  prv_move_day(s_view, true /* down */);
  // The leaving card keeps its day as the next one is read
  cl_assert(s_view->leaving.day != s_view->card.day);
  cl_assert_equal_i(s_view->leaving.day->days_ago, 1);
  cl_assert_equal_i(s_view->card.day->days_ago, 2);
  prv_rest(s_view);
  // Back out, counterclockwise, the Today card sliding in from above as for Up
  prv_back_click_handler(nullptr, s_view);
  cl_assert(s_view->orbit_motion == &s_view->swap);
  cl_assert(!s_view->orbit_down);
  cl_assert_equal_i(s_view->orbit_target, 0);
  cl_assert(s_view->leaving_shown);
  cl_assert(s_view->card.offset_y < 0);
}

void test_health_orbit_view__days_keep_their_dates_after_the_clock_goes_forward(void) {
  // The clock went forward at 2:00 yesterday, Tuesday. Half an hour into Wednesday, now less a
  // whole day is still Monday, but yesterday is Tuesday
  const time_t wednesday = NOW_UTC - HOURS(15, 45);
  const TimezoneInfo tz_info = {
    .tm_zone = "GMT",
    .dst_start = wednesday - PBL_SEC_PER_DAY + HOURS(2, 0),
    .dst_end = INT32_MAX,
  };
  time_util_update_timezone(&tz_info, 0, 0);
  pbl_realtime_set(wednesday + HOURS(0, 30) - PBL_SEC_PER_HOUR);
  const int weekdays[] = {PBL_WEDNESDAY, PBL_TUESDAY, PBL_MONDAY};
  for (size_t i = 0; i < PBL_ARRAY_SIZE(weekdays); i++) {
    struct pbl_tm local_tm;
    health_orbit_day_time(i, &local_tm);
    cl_assert_equal_i(local_tm.tm_wday, weekdays[i]);
  }
}

void test_health_orbit_view__days_stop_at_the_oldest_day_kept(void) {
  s_data = prv_sample_data();
  s_data.step_data[HEALTH_DATA_NUM_DAYS - 1] = 4321;
  s_data.sleep_data[HEALTH_DATA_NUM_DAYS - 1] = HOURS(6, 30);
  prv_render(&s_data, HealthOrbitSectionToday);
  prv_press(prv_select_click_handler, 1);
  prv_press(prv_down, HEALTH_DATA_NUM_DAYS + 5);
  cl_assert_equal_i(s_view->day, HEALTH_DATA_NUM_DAYS - 1);
  cl_assert_equal_i(HEALTH_DATA_NUM_DAYS, ACTIVITY_HISTORY_DAYS);
  // The oldest day has all its overview
  const HealthDayData *day = s_view->card.day;
  cl_assert_equal_i(day->days_ago, HEALTH_DATA_NUM_DAYS - 1);
  cl_assert_equal_i(day->steps, 4321);
  cl_assert_equal_i(day->sleep, HOURS(6, 30));
  cl_assert_equal_i(day->distance_meters, prv_distance_on(HEALTH_DATA_NUM_DAYS - 1));
  cl_assert_equal_i(day->active_seconds, prv_active_seconds_on(HEALTH_DATA_NUM_DAYS - 1));
  cl_assert_equal_i(day->typical_steps, 9120);
  // Down there turns nothing
  prv_move_day(s_view, true /* down */);
  cl_assert(s_view->animation == nullptr);
  // Up on today neither
  prv_press(prv_up, HEALTH_DATA_NUM_DAYS + 5);
  cl_assert_equal_i(s_view->day, 0);
  prv_move_day(s_view, false /* down */);
  cl_assert(s_view->animation == nullptr);
}

void test_health_orbit_view__day_opens_from_the_week_and_back(void) {
  s_data = prv_sample_data();
  prv_render(&s_data, HealthOrbitSectionSteps);
  prv_press(prv_select_click_handler, 1);
  s_view->week_selection = 4;
  // Select opens the days on the day selected, as the section's card, in the section's colors
  prv_press(prv_select_click_handler, 1);
  cl_assert(!s_view->week);
  cl_assert(s_view->days);
  cl_assert_equal_i(s_view->day, 4);
  cl_assert_equal_i(s_view->swap, prv_swap(s_view));
  cl_assert_equal_i(s_view->color_section, HealthOrbitSectionSteps);
  cl_assert_equal_i(s_view->card.section, HealthOrbitSectionSteps);
  cl_assert(s_view->card.day == &s_view->day_data[s_view->day_slot]);
  cl_assert_equal_i(s_view->card.day->days_ago, 4);
  cl_assert_equal_i(s_view->card.day->steps, s_data.step_data[4]);
  cl_assert_equal_i(s_view->card.day->distance_meters, prv_distance_on(4));
  cl_assert_equal_i(s_view->card.day->active_seconds, prv_active_seconds_on(4));
  cl_assert_equal_i(s_view->card.day->typical_steps, 9120);
  cl_assert_equal_i(s_view->card.day->calories, prv_calories_on(4));
  // Up and Down go on between the days, on the Steps card
  prv_press(prv_down, 1);
  cl_assert_equal_i(s_view->day, 5);
  cl_assert_equal_i(s_view->card.section, HealthOrbitSectionSteps);
  // Back goes back to the week with the day shown selected
  prv_press(prv_back_click_handler, 1);
  cl_assert(s_view->week);
  cl_assert(!s_view->days);
  cl_assert_equal_i(s_view->swap, 0);
  cl_assert_equal_i(s_view->color_section, HealthOrbitSectionSteps);
  cl_assert_equal_i(s_view->week_selection, 5);
  cl_assert_equal_i(s_view->neighbour_radius, 0);
  // And Back again to the section's card, the week starting on today the next time
  prv_press(prv_back_click_handler, 1);
  cl_assert(!s_view->week);
  cl_assert(s_view->card.day == nullptr);
  cl_assert_equal_i(s_view->card.section, HealthOrbitSectionSteps);
  prv_select_click_handler(nullptr, s_view);
  cl_assert_equal_i(s_view->week_selection, 0);
}

void test_health_orbit_view__back_from_a_day_before_the_week_selects_it_scrolled_to(void) {
  s_data = prv_sample_data();
  prv_render(&s_data, HealthOrbitSectionSteps);
  prv_press(prv_select_click_handler, 1);
  prv_press(prv_up_down_down, HEALTH_ORBIT_WEEK_NUM_ROWS - 1);
  prv_press(prv_select_click_handler, 1);
  prv_press(prv_down, 3);
  cl_assert_equal_i(s_view->day, HEALTH_ORBIT_WEEK_NUM_ROWS + 2);
  // Back on the week, the day selected on the middle row, the days scrolled up under it
  prv_press(prv_back_click_handler, 1);
  cl_assert(s_view->week);
  cl_assert_equal_i(s_view->week_selection, HEALTH_ORBIT_WEEK_NUM_ROWS + 2);
  cl_assert_equal_i(s_view->list_top, HEALTH_ORBIT_WEEK_NUM_ROWS + 2 - HEALTH_WEEK_EDGE_ROWS);
  cl_assert_equal_i(s_view->list_scroll, s_view->list_top * HEALTH_WEEK_ROW_PITCH);
  // Today's row for today, the days back on today
  prv_press(prv_select_click_handler, 1);
  prv_press(prv_up, HEALTH_DATA_NUM_DAYS);
  prv_press(prv_back_click_handler, 1);
  cl_assert_equal_i(s_view->week_selection, 0);
  cl_assert_equal_i(s_view->list_top, 0);
}

void test_health_orbit_view__sleep_week_opens_the_day_the_night_ended(void) {
  // Row 2 of the Sleep week is the night that started on the evening three days ago, Sunday, and
  // ended on Monday morning: it opens Monday, its sleep that night's
  s_data = prv_sample_data();
  prv_render(&s_data, HealthOrbitSectionSleep);
  prv_press(prv_select_click_handler, 1);
  s_view->week_selection = 2;
  struct pbl_tm evening;
  health_orbit_day_time(2 + 1, &evening);
  cl_assert_equal_i(evening.tm_wday, PBL_SUNDAY);
  prv_press(prv_select_click_handler, 1);
  cl_assert(s_view->days);
  cl_assert_equal_i(s_view->day, 2);
  struct pbl_tm morning;
  health_orbit_day_time(s_view->day, &morning);
  cl_assert_equal_i(morning.tm_wday, PBL_MONDAY);
  cl_assert_equal_i(s_view->card.day->sleep, s_data.sleep_data[2]);
  cl_assert_equal_i(s_view->card.day->deep_sleep, s_data.deep_sleep_data[2]);
  cl_assert_equal_i(s_view->card.section, HealthOrbitSectionSleep);
  // And back on the same row, in the Sleep week's colors, which the sidebar keeps
  prv_back_click_handler(nullptr, s_view);
  cl_assert_equal_i(s_view->sidebar_from, HealthOrbitSectionSleep);
  prv_rest(s_view);
  cl_assert(s_view->week);
  cl_assert_equal_i(s_view->week_selection, 2);
  cl_assert_equal_i(s_view->color_section, HealthOrbitSectionSleep);
}

//! Checks the sidebar is all in \a section's color as the orbit turns, and lets it finish
static void prv_check_sidebar_keeps_its_color(HealthOrbitSection section) {
  const GColor color = health_orbit_section_color(section);
  const GSize display = s_view->layer.bounds.size;
  const int16_t from = s_view->orbit_from;
  for (int i = 0; i <= 4; i++) {
    *s_view->orbit_motion = from + (s_view->orbit_target - from) * i / 4;
    const SidebarSweep sweep = prv_get_sidebar_sweep(s_view, display);
    cl_assert(gcolor_equal(sweep.from, color));
    cl_assert(gcolor_equal(sweep.to, color));
  }
  cl_assert_equal_i(s_view->color_section, section);
  prv_rest(s_view);
}

void test_health_orbit_view__days_of_a_week_keep_its_color(void) {
  // A day opened from the Steps or Sleep week keeps the section's color coming in, moving between
  // days and going back to the week
  const HealthOrbitSection sections[] = {HealthOrbitSectionSteps, HealthOrbitSectionSleep};
  for (size_t i = 0; i < PBL_ARRAY_SIZE(sections); i++) {
    s_data = prv_sample_data();
    prv_render(&s_data, sections[i]);
    prv_press(prv_select_click_handler, 1);
    s_view->week_selection = 2;
    prv_select_click_handler(nullptr, s_view);
    prv_check_sidebar_keeps_its_color(sections[i]);
    prv_down(nullptr, s_view);
    prv_check_sidebar_keeps_its_color(sections[i]);
    prv_up(nullptr, s_view);
    prv_check_sidebar_keeps_its_color(sections[i]);
    prv_up(nullptr, s_view);
    prv_check_sidebar_keeps_its_color(sections[i]);
    prv_back_click_handler(nullptr, s_view);
    prv_check_sidebar_keeps_its_color(sections[i]);
    cl_assert(s_view->week);
    health_orbit_view_destroy(s_view);
    s_view = nullptr;
  }
}

void test_health_orbit_view__day_reads_all_the_history_kept(void) {
  // The oldest day the watch keeps has all its overview, and none before it is read
  s_data = prv_sample_data();
  s_data.step_data[HEALTH_DATA_NUM_DAYS - 1] = 4321;
  s_data.sleep_data[HEALTH_DATA_NUM_DAYS - 1] = HOURS(6, 30);
  s_data.deep_sleep_data[HEALTH_DATA_NUM_DAYS - 1] = HOURS(1, 5);
  cl_assert_equal_i(HEALTH_DATA_NUM_DAYS, ACTIVITY_HISTORY_DAYS);
  for (int days_ago = HEALTH_DATA_NUM_DAYS - 1; days_ago <= HEALTH_DATA_NUM_DAYS; days_ago++) {
    HealthDayData day;
    health_data_day_get(&s_data, days_ago, &day);
    cl_assert_equal_i(day.days_ago, HEALTH_DATA_NUM_DAYS - 1);
    cl_assert_equal_i(day.steps, 4321);
    cl_assert_equal_i(day.sleep, HOURS(6, 30));
    cl_assert_equal_i(day.deep_sleep, HOURS(1, 5));
    cl_assert_equal_i(day.distance_meters, prv_distance_on(HEALTH_DATA_NUM_DAYS - 1));
    cl_assert_equal_i(day.active_seconds, prv_active_seconds_on(HEALTH_DATA_NUM_DAYS - 1));
    cl_assert_equal_i(day.typical_steps, 9120);
  }
}

//! Checks stretches are \a count of the pairs in \a expected
static void prv_check_spans(const HealthSpans *spans, const uint16_t expected[][2], int count) {
  cl_assert_equal_i(spans->count, count);
  for (int i = 0; i < count; i++) {
    cl_assert_equal_i(spans->spans[i].from, expected[i][0]);
    cl_assert_equal_i(spans->spans[i].to, expected[i][1]);
  }
}

void test_health_orbit_view__spans_keep_their_order_and_merge_the_closest(void) {
  HealthSpans spans = {};
  health_data_spans_add(&spans, 500, 600);
  health_data_spans_add(&spans, 100, 200);
  // Touching and overlapping stretches become one
  health_data_spans_add(&spans, 200, 250);
  health_data_spans_add(&spans, 550, 700);
  // Nothing, and backwards, add nothing; values past what a span holds are clamped
  health_data_spans_add(&spans, 300, 300);
  health_data_spans_add(&spans, 400, 350);
  health_data_spans_add(&spans, 70000, 80000);
  prv_check_spans(&spans, (const uint16_t[][2]){{100, 250}, {500, 700}}, 2);

  // Past the most kept, the two closest together are merged, wherever they are
  spans = (HealthSpans){};
  const uint16_t apart[][2] = {{0, 10}, {100, 110}, {200, 210}, {300, 310}, {400, 410}, {500, 510}};
  for (size_t i = 0; i < PBL_ARRAY_SIZE(apart); i++) {
    health_data_spans_add(&spans, apart[i][0], apart[i][1]);
  }
  health_data_spans_add(&spans, 215, 220);
  prv_check_spans(
      &spans,
      (const uint16_t[][2]){{0, 10}, {100, 110}, {200, 220}, {300, 310}, {400, 410}, {500, 510}},
      HEALTH_DATA_MAX_SPANS);
  health_data_spans_add(&spans, 600, 650);
  prv_check_spans(
      &spans,
      (const uint16_t[][2]){{0, 10}, {100, 110}, {200, 310}, {400, 410}, {500, 510}, {600, 650}},
      HEALTH_DATA_MAX_SPANS);
}

//! Sets minutes from \a start to \a end to \a steps a minute
static void prv_set_minutes(uint8_t *minutes, int start, int end, uint8_t steps) {
  memset(&minutes[start], steps, end - start);
}

void test_health_orbit_view__walks_are_found_as_the_activity_algorithm_detects_them(void) {
  uint8_t minutes[200] = {};
  HealthSpans walks;
  // 9 minutes of walking is no walk, 10 is
  prv_set_minutes(minutes, 20, 29, 100);
  health_data_find_walks(minutes, PBL_ARRAY_SIZE(minutes), 900, false /* day_over */, &walks);
  cl_assert_equal_i(walks.count, 0);
  prv_set_minutes(minutes, 20, 30, 100);
  health_data_find_walks(minutes, PBL_ARRAY_SIZE(minutes), 1000, false /* day_over */, &walks);
  prv_check_spans(&walks, (const uint16_t[][2]){{0, 1000}}, 1);

  // Slow minutes, under 40 steps, are not walking but count toward the steps before and after
  memset(minutes, 10, sizeof(minutes));
  prv_set_minutes(minutes, 0, 20, 39);
  prv_set_minutes(minutes, 20, 40, 40);
  // A stop of 7 minutes goes on with the walk, one of 8 ends it
  prv_set_minutes(minutes, 47, 60, 130);
  prv_set_minutes(minutes, 68, 80, 120);
  // A run, faster than 130 a minute, right after a walk, is one stretch with it
  prv_set_minutes(minutes, 80, 95, 160);
  // Still going on at the end of the minutes, as the algorithm reports it
  prv_set_minutes(minutes, 189, 200, 50);
  const int32_t total =
      20 * 39 + 20 * 40 + 7 * 10 + 13 * 130 + 8 * 10 + 12 * 120 + 15 * 160 + 94 * 10 + 11 * 50;
  cl_assert_equal_i(total, 8750);
  health_data_find_walks(minutes, PBL_ARRAY_SIZE(minutes), total, false /* day_over */, &walks);
  prv_check_spans(&walks, (const uint16_t[][2]){{780, 3340}, {3420, 7260}, {8200, 8750}}, 3);

  // The minutes' steps are scaled to the day's, which counts them all
  health_data_find_walks(minutes, PBL_ARRAY_SIZE(minutes), total / 2, false /* day_over */, &walks);
  prv_check_spans(&walks, (const uint16_t[][2]){{390, 1670}, {1710, 3630}, {4100, 4375}}, 3);

  // Short of the day's, the minutes lack today's last steps, yet to be stored, or the first steps
  // of a day that is over, which the watch no longer has
  health_data_find_walks(minutes, PBL_ARRAY_SIZE(minutes), total + 1000, false /* day_over */,
                         &walks);
  prv_check_spans(&walks, (const uint16_t[][2]){{780, 3340}, {3420, 7260}, {8200, 8750}}, 3);
  health_data_find_walks(minutes, PBL_ARRAY_SIZE(minutes), total + 1000, true /* day_over */,
                         &walks);
  prv_check_spans(&walks, (const uint16_t[][2]){{1780, 4340}, {4420, 8260}, {9200, 9750}}, 3);

  // Without steps, or minutes, there are none
  health_data_find_walks(minutes, PBL_ARRAY_SIZE(minutes), 0, false /* day_over */, &walks);
  cl_assert_equal_i(walks.count, 0);
  memset(minutes, 0, sizeof(minutes));
  health_data_find_walks(minutes, PBL_ARRAY_SIZE(minutes), 1000, false /* day_over */, &walks);
  cl_assert_equal_i(walks.count, 0);
}

void test_health_orbit_view__nights_have_the_deep_sleep_the_watch_kept(void) {
  // Last night's is read with the data, from the sessions, without the settings file
  s_past_nights_reads = 0;
  s_data = (HealthData){};
  health_data_update(&s_data);
  HealthDayData day;
  health_data_day_get(&s_data, 0, &day);
  prv_check_spans(&day.deep_sleep_spans, (const uint16_t[][2]){{52, 97}, {162, 197}, {262, 282}},
                  3);
  cl_assert_equal_i(s_past_nights_reads, 0);
  cl_assert(!health_data_deep_sleep_spans_get(&s_data, 1));
  // The nights before it once a day, as they are first shown, for the nights with sleep
  health_data_read_past_deep_sleep(&s_data);
  health_data_read_past_deep_sleep(&s_data);
  cl_assert_equal_i(s_past_nights_reads, 1);
  // And again with an update once read, as the phone may have brought one of them
  health_data_update(&s_data);
  cl_assert_equal_i(s_past_nights_reads, 2);
  cl_assert_equal_p(health_data_deep_sleep_spans_get(&s_data, 1), &s_data.deep_sleep_spans[1]);
  prv_check_spans(health_data_deep_sleep_spans_get(&s_data, 1),
                  (const uint16_t[][2]){{47, 87}, {159, 189}, {256, 276}}, 3);
  cl_assert(!health_data_deep_sleep_spans_get(&s_data, HEALTH_DATA_NUM_DAYS));

  // The nights from before the watch kept it have the deep sleep figures only
  health_data_day_get(&s_data, DEEP_SLEEP_KEPT_NIGHTS, &day);
  cl_assert(day.sleep > 0);
  cl_assert(day.deep_sleep > 0);
  cl_assert_equal_i(day.deep_sleep_spans.count, 0);

  // A night with no sleep has none drawn
  s_slept_last_night = false;
  health_data_update(&s_data);
  health_data_day_get(&s_data, 0, &day);
  cl_assert_equal_i(day.deep_sleep_spans.count, 0);

  // A new day reads them again as they are shown
  pbl_realtime_set(NOW_UTC + PBL_SEC_PER_DAY);
  health_data_update(&s_data);
  cl_assert(!health_data_deep_sleep_spans_get(&s_data, 1));
  health_data_day_get(&s_data, 1, &day);
  cl_assert_equal_i(s_past_nights_reads, 4);
}

void test_health_orbit_view__a_night_from_the_phone_shows_as_it_comes(void) {
  s_data = (HealthData){};
  health_data_update(&s_data);
  health_data_read_past_deep_sleep(&s_data);
  HealthDayData day;
  health_data_day_get(&s_data, DEEP_SLEEP_KEPT_NIGHTS, &day);
  cl_assert(day.deep_sleep > 0);
  cl_assert_equal_i(day.deep_sleep_spans.count, 0);

  // The phone fills in when its deep sleep came, then the update it posts reads it the same day
  s_phone_night = DEEP_SLEEP_KEPT_NIGHTS;
  health_data_update(&s_data);
  health_data_day_get(&s_data, DEEP_SLEEP_KEPT_NIGHTS, &day);
  prv_check_spans(&day.deep_sleep_spans, (const uint16_t[][2]){{30, 90}, {200, 225}}, 2);
}

void test_health_orbit_view__sleep_week_reads_the_nights_before_last_as_it_opens(void) {
  s_data = (HealthData){};
  health_data_update(&s_data);
  prv_render(&s_data, HealthOrbitSectionSleep);
  s_past_nights_reads = 0;
  prv_press(prv_select_click_handler, 1);
  cl_assert(s_view->week);
  cl_assert_equal_i(s_past_nights_reads, 1);
  cl_assert(health_data_deep_sleep_spans_get(&s_data, 1));
}

void test_health_orbit_view__days_have_their_walks_and_nights_their_deep_sleep(void) {
  s_data = prv_sample_data();
  // Today's walks were read with the data, as was the deep sleep of the nights
  HealthDayData day;
  health_data_day_get(&s_data, 0, &day);
  cl_assert_equal_i(s_minute_steps_reads, 1);
  cl_assert_equal_i(day.walks.count, 2);
  cl_assert(day.walks.spans[0].to <= day.walks.spans[1].from);
  cl_assert(day.walks.spans[1].to <= day.steps);
  prv_check_spans(&day.deep_sleep_spans, (const uint16_t[][2]){{52, 97}, {162, 197}, {262, 282}},
                  3);

  // Read again only once there are new steps
  health_data_update_walks(&s_data);
  cl_assert_equal_i(s_minute_steps_reads, 1);
  s_data.step_data[0] += 100;
  health_data_update_walks(&s_data);
  cl_assert_equal_i(s_minute_steps_reads, 2);

  // A day of the week reads its walks once, as the week does; a night before last night has the
  // deep sleep the watch kept of it
  health_data_day_get(&s_data, 2, &day);
  cl_assert_equal_i(s_minute_steps_reads, 3);
  cl_assert(day.walks.count >= 2);
  cl_assert(day.walks.spans[day.walks.count - 1].to <= day.steps);
  prv_check_spans(&day.deep_sleep_spans, (const uint16_t[][2]){{54, 94}, {168, 198}, {262, 282}},
                  3);
  cl_assert(health_data_walks_get(&s_data, 2));
  cl_assert(!health_data_walks_get(&s_data, 3));
  health_data_read_week_walks(&s_data);
  cl_assert_equal_i(s_minute_steps_reads, 3 + HEALTH_DATA_WALK_DAYS - 2);
  health_data_day_get(&s_data, 2, &day);
  cl_assert_equal_i(s_minute_steps_reads, 3 + HEALTH_DATA_WALK_DAYS - 2);

  // A day of the week before the minutes the watch keeps has none, nor is one before the week read
  health_data_day_get(&s_data, MINUTE_HISTORY_DAYS + 1, &day);
  cl_assert_equal_i(day.walks.count, 0);
  s_data.step_data[8] = 6000;
  health_data_day_get(&s_data, 8, &day);
  cl_assert_equal_i(day.walks.count, 0);
  cl_assert_equal_i(s_minute_steps_reads, 3 + HEALTH_DATA_WALK_DAYS - 2);

  // A new day forgets the days the walks were read for
  pbl_realtime_set(NOW_UTC + PBL_SEC_PER_DAY);
  cl_assert(health_data_walks_get(&s_data, 2));
  health_data_update_walks(&s_data);
  cl_assert(!health_data_walks_get(&s_data, 2));
  cl_assert(health_data_walks_get(&s_data, 0));
}

void test_health_orbit_view__wrap_keeps_turning_the_same_way(void) {
  s_data = prv_sample_data();
  prv_render(&s_data, HealthOrbitSectionWorkout);
  // Up on the first section, Workout, turns on round counterclockwise to the last, Sleep
  prv_up_down(s_view, false /* down */);
  cl_assert_equal_i(s_view->section, HealthOrbitSectionSleep);
  cl_assert(s_view->orbit_target < s_view->orbit_from);
  cl_assert_equal_i(s_view->orbit_target + HEALTH_ORBIT_LENGTH,
                    HealthOrbitSectionSleep * HEALTH_ORBIT_STEP);
  prv_rest(s_view);
  // Down on the last turns on round clockwise to the first
  prv_up_down(s_view, true /* down */);
  cl_assert_equal_i(s_view->section, HealthOrbitSectionWorkout);
  cl_assert(s_view->orbit_target > s_view->orbit_from);
  cl_assert_equal_i(s_view->orbit_target - HEALTH_ORBIT_LENGTH, 0);
  prv_rest(s_view);
  cl_assert_equal_i(s_view->orbit_offset, 0);
}

//! Opens the app as a quick launch with \a button
static void prv_quick_launch(ButtonId button) {
  s_launch_reason = APP_LAUNCH_QUICK_LAUNCH;
  s_launch_button = button;
  s_quick_launch_action = APP_QUICK_LAUNCH_ACTION_TAP;
  s_data = prv_sample_data();
  s_view = health_orbit_view_create(&s_data);
}

//! Up or Down to \a section, the orbit turning a step the way the button turns it
static void prv_check_step(bool down, HealthOrbitSection section) {
  prv_up_down(s_view, down);
  cl_assert_equal_i(s_view->section, section);
  cl_assert_equal_b(s_view->orbit_down, down);
  cl_assert_equal_i(s_view->orbit_target,
                    s_view->orbit_from + (down ? HEALTH_ORBIT_STEP : -HEALTH_ORBIT_STEP));
  prv_rest(s_view);
}

void test_health_orbit_view__launch_modes(void) {
  // From the launcher, and quick launches that are not Up or Down, as the launcher
  s_data = prv_sample_data();
  s_view = health_orbit_view_create(&s_data);
  cl_assert_equal_i(s_view->launch, HealthOrbitLaunchLauncher);
  s_launch_reason = APP_LAUNCH_QUICK_LAUNCH;
  s_launch_button = BUTTON_ID_UP;
  cl_assert_equal_i(prv_launch(), HealthOrbitLaunchLauncher);
  s_quick_launch_action = APP_QUICK_LAUNCH_ACTION_HOLD;
  cl_assert_equal_i(prv_launch(), HealthOrbitLaunchQuickUp);
  s_launch_button = BUTTON_ID_DOWN;
  cl_assert_equal_i(prv_launch(), HealthOrbitLaunchQuickDown);
  s_launch_button = BUTTON_ID_SELECT;
  cl_assert_equal_i(prv_launch(), HealthOrbitLaunchLauncher);
}

void test_health_orbit_view__quick_launch_up_climbs_from_today(void) {
  // Opened on Today at the bottom of the orbit, Steps, Sleep and Workout above it
  prv_quick_launch(BUTTON_ID_UP);
  cl_assert_equal_i(s_view->launch, HealthOrbitLaunchQuickUp);
  cl_assert_equal_i(s_view->section, HealthOrbitSectionToday);
  cl_assert_equal_i(s_view->orbit_offset, (HealthOrbitSectionCount - 1) * HEALTH_ORBIT_STEP);
  // Up climbs through them, the bubbles coming in from above
  prv_check_step(false /* down */, HealthOrbitSectionSteps);
  prv_check_step(false /* down */, HealthOrbitSectionSleep);
  prv_check_step(false /* down */, HealthOrbitSectionWorkout);
  // and stops at Workout
  prv_up_down(s_view, false /* down */);
  cl_assert_equal_i(s_view->section, HealthOrbitSectionWorkout);
  cl_assert_equal_i(s_view->orbit_offset, 0);
  cl_assert_equal_i(s_num_pops, 0);
  // Down comes back to Today, and Down on Today leaves
  prv_check_step(true /* down */, HealthOrbitSectionSleep);
  prv_check_step(true /* down */, HealthOrbitSectionSteps);
  prv_check_step(true /* down */, HealthOrbitSectionToday);
  cl_assert_equal_i(s_num_pops, 0);
  prv_up_down(s_view, true /* down */);
  cl_assert_equal_i(s_num_pops, 1);
  cl_assert_equal_i(s_view->section, HealthOrbitSectionToday);
}

void test_health_orbit_view__quick_launch_down_descends_from_today(void) {
  // Opened on Today at the top of the orbit, Steps, Sleep and Workout below it
  prv_quick_launch(BUTTON_ID_DOWN);
  cl_assert_equal_i(s_view->launch, HealthOrbitLaunchQuickDown);
  cl_assert_equal_i(s_view->section, HealthOrbitSectionToday);
  cl_assert_equal_i(s_view->orbit_offset, 0);
  // Down descends through them, the bubbles coming in from below
  prv_check_step(true /* down */, HealthOrbitSectionSteps);
  prv_check_step(true /* down */, HealthOrbitSectionSleep);
  prv_check_step(true /* down */, HealthOrbitSectionWorkout);
  // and stops at Workout
  prv_up_down(s_view, true /* down */);
  cl_assert_equal_i(s_view->section, HealthOrbitSectionWorkout);
  cl_assert_equal_i(s_num_pops, 0);
  // Up comes back to Today, and Up on Today leaves
  prv_check_step(false /* down */, HealthOrbitSectionSleep);
  prv_check_step(false /* down */, HealthOrbitSectionSteps);
  prv_check_step(false /* down */, HealthOrbitSectionToday);
  cl_assert_equal_i(s_num_pops, 0);
  prv_up_down(s_view, false /* down */);
  cl_assert_equal_i(s_num_pops, 1);
  cl_assert_equal_i(s_view->section, HealthOrbitSectionToday);
}

void test_health_orbit_view__launcher_never_leaves_on_up_or_down(void) {
  s_data = prv_sample_data();
  s_view = health_orbit_view_create(&s_data);
  for (int i = 0; i < 2 * HealthOrbitSectionCount; i++) {
    prv_up_down(s_view, i % 3 != 0);
    prv_rest(s_view);
  }
  cl_assert_equal_i(s_num_pops, 0);
}

//! Opens the days from Today and the week from Steps and goes back from each, landing on the
//! section each time
static void prv_check_days_and_week(void) {
  prv_press(prv_select_click_handler, 1);
  cl_assert(s_view->days);
  cl_assert_equal_i(s_view->swap, prv_swap(s_view));
  prv_press(prv_back_click_handler, 1);
  cl_assert(!s_view->days);
  cl_assert_equal_i(s_view->section, HealthOrbitSectionToday);
  cl_assert_equal_i(s_view->swap, 0);
  cl_assert_equal_i(s_view->orbit_offset,
                    prv_position(s_view, HealthOrbitSectionToday) * HEALTH_ORBIT_STEP);
  prv_show_section(s_view, HealthOrbitSectionSteps);
  prv_press(prv_select_click_handler, 1);
  cl_assert(s_view->week);
  // A day of the week, and back to the week, then to Steps
  prv_press(prv_select_click_handler, 1);
  cl_assert(s_view->days);
  cl_assert_equal_i(s_view->swap, prv_swap(s_view));
  prv_press(prv_back_click_handler, 1);
  cl_assert(s_view->week);
  prv_press(prv_back_click_handler, 1);
  cl_assert(!s_view->week);
  cl_assert_equal_i(s_view->section, HealthOrbitSectionSteps);
  cl_assert_equal_i(s_view->orbit_offset,
                    prv_position(s_view, HealthOrbitSectionSteps) * HEALTH_ORBIT_STEP);
  cl_assert_equal_i(s_num_pops, 0);
}

void test_health_orbit_view__quick_launch_up_keeps_days_and_weeks(void) {
  prv_quick_launch(BUTTON_ID_UP);
  prv_check_days_and_week();
}

void test_health_orbit_view__quick_launch_down_keeps_days_and_weeks(void) {
  prv_quick_launch(BUTTON_ID_DOWN);
  prv_check_days_and_week();
}

void test_health_orbit_view__render_today_quick_launch_up(void) {
  // Today at the bottom, Steps above it and nothing below
  prv_quick_launch(BUTTON_ID_UP);
  window_set_on_screen(&s_view->window, true, true);
  window_render(&s_view->window, &s_ctx);
  cl_check(gbitmap_pbi_eq(&s_ctx.dest_bitmap, TEST_PBI_FILE));
}

void test_health_orbit_view__render_today_quick_launch_down(void) {
  // Today at the top, Steps below it and nothing above
  prv_quick_launch(BUTTON_ID_DOWN);
  window_set_on_screen(&s_view->window, true, true);
  window_render(&s_view->window, &s_ctx);
  cl_check(gbitmap_pbi_eq(&s_ctx.dest_bitmap, TEST_PBI_FILE));
}

void test_health_orbit_view__launch_on_sleep(void) {
  s_launch_args = HealthCardType_Sleep;
  HealthOrbitView *view = health_orbit_view_create(&(HealthData){});
  cl_assert_equal_i(view->section, HealthOrbitSectionSleep);
  cl_assert_equal_i(view->orbit_offset, HealthOrbitSectionSleep * HEALTH_ORBIT_STEP);
  health_orbit_view_destroy(view);
}

// Workout
//////////////////////

//! A run 23 minutes 45 seconds in
static void prv_set_run(void) {
  workout_service_start_workout(ActivitySessionType_Run);
  s_workout.metrics = (WorkoutServiceMetrics){
    .duration_s = 23 * PBL_SEC_PER_MIN + 45,
    .steps = 3912,
    .distance_m = 4180,
    .active_kcal = 287,
  };
  s_workout.starts = 0;
}

//! A walk the watch detected, started 18 minutes ago
static void prv_set_detected_walk(void) {
  s_sessions[0] = (ActivitySession){
    .start_utc = NOW_UTC - 18 * PBL_SEC_PER_MIN,
    .length_min = 17,
    .type = ActivitySessionType_Walk,
    .ongoing = true,
    .step_data = {.steps = 1874, .active_kcalories = 64, .distance_meters = 1350},
  };
  s_num_sessions = 1;
}

static void prv_render_workout(void) {
  s_data = prv_sample_data();
  s_launch_args = 0;
  prv_render(&s_data, HealthOrbitSectionWorkout);
}

static void prv_rerender(void) {
  prv_rest(s_view);
  window_render(&s_view->window, &s_ctx);
}

void test_health_orbit_view__render_workout(void) {
  // No workout: the minutes active today and the three kinds of workout to start
  prv_render_workout();
  cl_check(gbitmap_pbi_eq(&s_ctx.dest_bitmap, TEST_PBI_FILE));
}

void test_health_orbit_view__render_workout_run(void) {
  prv_set_run();
  prv_render_workout();
  cl_check(gbitmap_pbi_eq(&s_ctx.dest_bitmap, TEST_PBI_FILE));
}

void test_health_orbit_view__render_workout_detected(void) {
  prv_set_detected_walk();
  prv_render_workout();
  cl_check(gbitmap_pbi_eq(&s_ctx.dest_bitmap, TEST_PBI_FILE));
}

void test_health_orbit_view__render_workout_open_paused(void) {
  workout_service_start_workout(ActivitySessionType_Open);
  workout_service_pause_workout(true);
  s_workout.metrics = (WorkoutServiceMetrics){
    .duration_s = PBL_SEC_PER_HOUR + 4 * PBL_SEC_PER_MIN + 9,
    .steps = 5210,
    .active_kcal = 402
  };
  prv_render_workout();
  cl_check(gbitmap_pbi_eq(&s_ctx.dest_bitmap, TEST_PBI_FILE));
}

void test_health_orbit_view__render_workout_kinds(void) {
  // Select with no workout: the kinds to start, Walk selected
  prv_render_workout();
  prv_select_click_handler(nullptr, s_view);
  prv_rest(s_view);
  cl_assert(s_view->week);
  cl_assert_equal_i(s_view->list, HealthOrbitListWorkoutKinds);
  prv_up_down(s_view, true /* down */);
  prv_rerender();
  cl_check(gbitmap_pbi_eq(&s_ctx.dest_bitmap, TEST_PBI_FILE));
}

//! The color of the pixel at \a x, \a y of the display
static GColor prv_pixel(int16_t x, int16_t y) {
  const GBitmapDataRowInfo row = gbitmap_get_data_row_info(&s_ctx.dest_bitmap, y);
  cl_assert(x >= row.min_x && x <= row.max_x);
  return ((const GColor *)row.data)[x];
}

//! Renders the list with its selection's outline \a eighths of the way from row \a from to row
//! \a to
static void prv_render_selection_moving(int from, int to, int eighths) {
  s_view->selection_from = from;
  s_view->week_selection = to;
  s_view->selection_travel = (to - from) * prv_list_pitch(s_view) * eighths / 8;
  window_render(&s_view->window, &s_ctx);
}

//! Checks the selection's outline is drawn over the rows, white along the top and bottom of the
//! shape it is round
static void prv_check_outline_on_top(void) {
  MenuRoundShape rows[HEALTH_ORBIT_LIST_MAX_ROWS + 1];
  prv_get_week_rows(s_view, rows);
  const MenuRoundShape outline = prv_selection_pill(s_view, rows);
  const int16_t x = outline.box.origin.x + outline.box.size.w / 2;
  cl_assert(gcolor_equal(prv_pixel(x, outline.box.origin.y), GColorWhite));
  cl_assert(gcolor_equal(prv_pixel(x, grect_get_max_y(&outline.box) - 1), GColorWhite));
}

void test_health_orbit_view__render_steps_week_moving(void) {
  // The outline between today and the day before, over the rows going Down and going Up
  s_data = prv_sample_data();
  prv_render(&s_data, HealthOrbitSectionSteps);
  prv_show_week(s_view);
  for (int eighths = 1; eighths < 8; eighths++) {
    prv_render_selection_moving(0, 1, eighths);
    prv_check_outline_on_top();
    prv_render_selection_moving(1, 0, eighths);
    prv_check_outline_on_top();
  }
  prv_render_selection_moving(0, 1, 4);
  cl_check(gbitmap_pbi_eq(&s_ctx.dest_bitmap, TEST_PBI_FILE));
}

void test_health_orbit_view__kinds_selection_glides_without_passing_its_row(void) {
  // Down and Up a row, frame by frame: it eases in, goes most of the way in the middle frames,
  // and eases out onto the row from behind, never back or past it
  const int16_t pitch = HEALTH_WORKOUT_KIND_ROW_PITCH;
  const uint32_t duration = interpolate_moook_custom_duration(&s_glide);
  const int num_frames = duration / ANIMATION_TARGET_FRAME_INTERVAL_MS;
  for (int sign = -1; sign <= 1; sign += 2) {
    int16_t last = 0;
    int16_t steps[16] = {};
    for (int i = 1; i <= num_frames; i++) {
      const int32_t normalized = (int64_t)i * ANIMATION_NORMALIZED_MAX / num_frames;
      const int16_t at = prv_glide_curve(normalized, 0, sign * pitch);
      cl_assert(sign * at >= sign * last);
      cl_assert(sign * at <= pitch);
      steps[i - 1] = sign * (at - last);
      last = at;
    }
    cl_assert_equal_i(last, sign * pitch);
    int biggest = 0;
    for (int i = 1; i < num_frames; i++) {
      biggest = (steps[i] > steps[biggest]) ? i : biggest;
    }
    // Slow off the row and onto the next, quick between
    cl_assert(biggest > 0 && biggest < num_frames - 1);
    cl_assert(steps[0] < steps[biggest] / 4);
    cl_assert(steps[num_frames - 1] < steps[biggest] / 4);
  }
}

//! Renders the kinds with their selection \a eighths of the way from \a from to \a to, and
//! checks the kinds' pills are drawn over it
static void prv_render_kinds_moving(int from, int to, int eighths) {
  s_view->selection_from = from;
  s_view->week_selection = to;
  s_view->selection_travel = (to - from) * HEALTH_WORKOUT_KIND_ROW_PITCH * eighths / 8;
  window_render(&s_view->window, &s_ctx);
  const GSize display = GSize(PBL_DISPLAY_WIDTH, PBL_DISPLAY_HEIGHT);
  for (int i = 0; i < HEALTH_WORKOUT_NUM_KINDS; i++) {
    MenuRoundShape pill;
    health_orbit_list_row(display, HealthOrbitListWorkoutKinds, i, &pill);
    // Just inside the top and bottom of each pill's left end, where it has no text
    const int16_t x = pill.box.origin.x + pill.radius + 2;
    cl_assert(gcolor_equal(prv_pixel(x, pill.box.origin.y + 1), GColorWhite));
    cl_assert(gcolor_equal(prv_pixel(x, grect_get_max_y(&pill.box) - 2), GColorWhite));
  }
}

void test_health_orbit_view__render_workout_kinds_moving_down(void) {
  // The selection's pill under the kinds' pills, on its way down from Run to Walk
  prv_render_workout();
  prv_select_click_handler(nullptr, s_view);
  prv_rest(s_view);
  for (int eighths = 0; eighths <= 8; eighths++) {
    prv_render_kinds_moving(0, 1, eighths);
  }
  prv_render_kinds_moving(0, 1, 4);
  cl_check(gbitmap_pbi_eq(&s_ctx.dest_bitmap, TEST_PBI_FILE));
}

void test_health_orbit_view__render_workout_kinds_moving_up(void) {
  // and up from Walk to Run
  prv_render_workout();
  prv_select_click_handler(nullptr, s_view);
  prv_rest(s_view);
  for (int eighths = 0; eighths <= 8; eighths++) {
    prv_render_kinds_moving(1, 0, eighths);
  }
  prv_render_kinds_moving(1, 0, 4);
  cl_check(gbitmap_pbi_eq(&s_ctx.dest_bitmap, TEST_PBI_FILE));
}

void test_health_orbit_view__kinds_selection_shows_round_the_selected_kind(void) {
  // At rest, in the Workout section's color just outside the selected kind's pill only
  prv_render_workout();
  prv_select_click_handler(nullptr, s_view);
  prv_up_down(s_view, true /* down */);
  prv_rerender();
  const GSize display = GSize(PBL_DISPLAY_WIDTH, PBL_DISPLAY_HEIGHT);
  for (int i = 0; i < HEALTH_WORKOUT_NUM_KINDS; i++) {
    MenuRoundShape pill;
    health_orbit_list_row(display, HealthOrbitListWorkoutKinds, i, &pill);
    const GColor above = prv_pixel(pill.box.origin.x + pill.box.size.w / 2, pill.box.origin.y - 2);
    cl_assert_equal_b(gcolor_equal(above, GColorChromeYellow), i == 1);
  }
}

void test_health_orbit_view__render_workout_active(void) {
  // Select with a run going on: the run, its time over its measures
  prv_set_run();
  prv_render_workout();
  prv_select_click_handler(nullptr, s_view);
  prv_rerender();
  cl_assert_equal_i(s_view->list, HealthOrbitListWorkout);
  cl_check(gbitmap_pbi_eq(&s_ctx.dest_bitmap, TEST_PBI_FILE));
}

void test_health_orbit_view__small_moon_leaves_its_bite_as_it_was(void) {
  // The crescent is drawn as it is, not as a disc with a disc of the bubble's color over it
  s_data = prv_sample_data();
  prv_render(&s_data, HealthOrbitSectionToday);
  graphics_context_set_default_drawing_state(&s_ctx, GContextInitializationMode_App);
  graphics_context_set_fill_color(&s_ctx, GColorRed);
  graphics_fill_rect(&s_ctx, &GRect(0, 0, PBL_DISPLAY_WIDTH, PBL_DISPLAY_HEIGHT));
  const GPoint center = GPoint(PBL_DISPLAY_WIDTH / 2, PBL_DISPLAY_HEIGHT / 2);
  const int16_t radius = 24;
  graphics_context_set_antialiased(&s_ctx, true);
  prv_draw_small_moon_icon(&s_ctx, center, radius, GColorBlue);
  // The moon's middle, its bite's, and its outer edge's
  const int16_t shift = (radius + 6) / 12;
  cl_assert(gcolor_equal(prv_pixel(center.x - shift - 6, center.y + shift + 6), GColorBlue));
  cl_assert(gcolor_equal(prv_pixel(center.x + 2 * shift, center.y - 2 * shift), GColorRed));
  cl_assert(gcolor_equal(prv_pixel(center.x - radius, center.y), GColorRed));
}

void test_health_orbit_view__turning_notch_leaves_what_is_under_it(void) {
  // The notch is left out of the sidebar as it turns, not painted over it in the background color
  const GSize display = GSize(PBL_DISPLAY_WIDTH, PBL_DISPLAY_HEIGHT);
  for (int eighths = 1; eighths < 8; eighths++) {
    s_data = prv_sample_data();
    prv_render(&s_data, HealthOrbitSectionSteps);
    graphics_context_set_default_drawing_state(&s_ctx, GContextInitializationMode_App);
    graphics_context_set_fill_color(&s_ctx, GColorRed);
    graphics_fill_rect(&s_ctx, &GRect(0, 0, PBL_DISPLAY_WIDTH, PBL_DISPLAY_HEIGHT));
    const int32_t turn = -QUARTER_TURN * eighths / 8;
    const SidebarSweep sweep = {.from = GColorBlue, .to = GColorBlue};
    prv_fill_sidebar(&s_ctx, display, turn, &sweep);
    // Along the line from the sidebar's center through the tip of the notch: in the notch short
    // of the tip, in the sidebar past it
    const GPoint center = health_orbit_center(display, turn);
    const GPoint tip = health_orbit_notch_tip(display, turn);
    const int32_t dx = tip.x - center.x;
    const int32_t dy = tip.y - center.y;
    const int32_t length = integer_sqrt(dx * dx + dy * dy);
    const int16_t notch_width = health_orbit_notch_width(turn);
    const int16_t in = PBL_MAX(notch_width / 2, 1) + 1;
    cl_assert(
        gcolor_equal(prv_pixel(tip.x + dx * in / length, tip.y + dy * in / length), GColorRed));
    cl_assert(
        gcolor_equal(prv_pixel(tip.x - dx * 3 / length, tip.y - dy * 3 / length), GColorBlue));
  }
}

void test_health_orbit_view__workout_rows_show_beside_the_header(void) {
  // A row passing behind the line under the banner and the time shows above and below them, what
  // is behind them left as it is between, not painted over
  prv_set_run();
  prv_render_workout();
  prv_select_click_handler(nullptr, s_view);
  prv_rerender();
  const int16_t band_top = HEALTH_WEEK_ROW_TOP - 8 - HEALTH_WORKOUT_STATUS_ROLL / 2;
  const int16_t band_bottom = HEALTH_WORKOUT_TIME_Y + HEALTH_WORKOUT_TIME_ROLL / 2;
  MenuRoundShape rows[HEALTH_ORBIT_LIST_MAX_ROWS] = {};
  rows[0] = (MenuRoundShape){GRect(20, band_top - 6, 40, band_bottom - band_top + 12), 6};
  graphics_context_set_default_drawing_state(&s_ctx, GContextInitializationMode_App);
  graphics_context_set_fill_color(&s_ctx, GColorRed);
  graphics_fill_rect(&s_ctx, &GRect(0, 0, PBL_DISPLAY_WIDTH, PBL_DISPLAY_HEIGHT));
  health_orbit_workout_draw(&s_ctx, &s_view->workout, rows, 0, s_view);
  const int16_t x = 40;
  cl_assert(!gcolor_equal(prv_pixel(x, band_top - 3), GColorRed));
  for (int16_t y = band_top; y < band_bottom; y++) {
    cl_assert(gcolor_equal(prv_pixel(x, y), GColorRed));
  }
  cl_assert(!gcolor_equal(prv_pixel(x, band_bottom + 2), GColorRed));
}

void test_health_orbit_view__render_workout_end(void) {
  // Paused, Down asks whether to end it
  prv_set_run();
  prv_render_workout();
  prv_select_click_handler(nullptr, s_view);
  prv_rest(s_view);
  prv_select_click_handler(nullptr, s_view);
  prv_rest(s_view);
  cl_assert(s_workout.paused);
  prv_up_down(s_view, true /* down */);
  prv_rerender();
  cl_assert_equal_i(s_view->workout.status, HealthOrbitWorkoutStatusEnd);
  cl_check(gbitmap_pbi_eq(&s_ctx.dest_bitmap, TEST_PBI_FILE));
}

void test_health_orbit_view__render_workout_complete(void) {
  // An open workout ended: its summary, as it was last
  workout_service_start_workout(ActivitySessionType_Open);
  s_workout.metrics = (WorkoutServiceMetrics){
    .duration_s = 41 * PBL_SEC_PER_MIN + 2,
    .steps = 2310,
    .active_kcal = 254
  };
  prv_render_workout();
  prv_select_click_handler(nullptr, s_view);
  prv_rest(s_view);
  prv_select_click_handler(nullptr, s_view);
  prv_rest(s_view);
  prv_up_down(s_view, true /* down */);
  prv_rest(s_view);
  prv_select_click_handler(nullptr, s_view);
  prv_rerender();
  cl_assert(!s_workout.ongoing);
  cl_assert_equal_i(s_view->workout.status, HealthOrbitWorkoutStatusComplete);
  cl_check(gbitmap_pbi_eq(&s_ctx.dest_bitmap, TEST_PBI_FILE));
}

void test_health_orbit_view__workout_is_above_today(void) {
  // The app opens on Today, Workout's bubble a step above it and Steps' a step below
  s_data = prv_sample_data();
  s_view = health_orbit_view_create(&s_data);
  cl_assert_equal_i(s_view->section, HealthOrbitSectionToday);
  cl_assert_equal_i(s_view->orbit_offset, HEALTH_ORBIT_STEP);
  cl_assert_equal_i(HealthOrbitSectionWorkout * HEALTH_ORBIT_STEP - s_view->orbit_offset,
                    -HEALTH_ORBIT_STEP);
  cl_assert_equal_i(HealthOrbitSectionSteps * HEALTH_ORBIT_STEP - s_view->orbit_offset,
                    HEALTH_ORBIT_STEP);
  // Up on Today turns a step counterclockwise to Workout, and Down back
  prv_up_down(s_view, false /* down */);
  cl_assert_equal_i(s_view->section, HealthOrbitSectionWorkout);
  cl_assert(!s_view->orbit_down);
  cl_assert_equal_i(s_view->orbit_target, s_view->orbit_from - HEALTH_ORBIT_STEP);
  prv_rest(s_view);
  cl_assert_equal_i(s_view->orbit_offset, 0);
  // Its card has the large run shoe, and the kinds to start their icons
  cl_assert(s_view->card.run_icon == s_view->run_icon);
  cl_assert(s_view->run_icon);
  cl_assert_equal_i(gdraw_command_image_get_bounds_size(s_view->run_icon).w,
                    HEALTH_ORBIT_WORKOUT_SHOE_WIDTH);
  cl_assert(s_view->kind_icons[0] && s_view->kind_icons[1] && s_view->kind_icons[2]);
}

void test_health_orbit_view__workout_starts_after_its_countdown(void) {
  prv_render_workout();
  prv_select_click_handler(nullptr, s_view);
  prv_rest(s_view);
  // Walk, then Select counts down to it
  prv_up_down(s_view, true /* down */);
  prv_rest(s_view);
  prv_select_click_handler(nullptr, s_view);
  prv_rest(s_view);
  cl_assert_equal_i(s_view->workout.countdown, HEALTH_WORKOUT_COUNTDOWN);
  cl_assert_equal_i(s_view->workout.type, ActivitySessionType_Walk);
  // Its rows are folded away while it counts down, and the buttons wait
  cl_assert_equal_i(s_view->row_travel[0], 0);
  prv_select_click_handler(nullptr, s_view);
  prv_up_down(s_view, true /* down */);
  cl_assert_equal_i(s_view->workout.countdown, HEALTH_WORKOUT_COUNTDOWN);
  cl_assert_equal_i(s_workout.starts, 0);
  // A second at a time
  for (int i = HEALTH_WORKOUT_COUNTDOWN - 1; i >= 0; i--) {
    prv_workout_tick(s_view);
    prv_rest(s_view);
    cl_assert_equal_i(s_view->workout.countdown, i);
    cl_assert_equal_i(s_workout.starts, (i == 0) ? 1 : 0);
  }
  cl_assert(s_workout.ongoing);
  cl_assert_equal_i(s_workout.type, ActivitySessionType_Walk);
  cl_assert_equal_i(s_view->list, HealthOrbitListWorkout);
  cl_assert_equal_i(s_view->workout.status, HealthOrbitWorkoutStatusRunning);
  cl_assert_equal_i(s_view->row_travel[0], ROW_AT_REST);
}

void test_health_orbit_view__back_calls_off_the_countdown(void) {
  prv_render_workout();
  prv_select_click_handler(nullptr, s_view);
  prv_rest(s_view);
  prv_select_click_handler(nullptr, s_view);
  prv_rest(s_view);
  prv_back_click_handler(nullptr, s_view);
  prv_rest(s_view);
  cl_assert(!s_view->week);
  prv_workout_tick(s_view);
  prv_workout_tick(s_view);
  prv_workout_tick(s_view);
  cl_assert_equal_i(s_workout.starts, 0);
}

void test_health_orbit_view__workout_pauses_ends_and_shows_its_summary(void) {
  prv_set_run();
  prv_render_workout();
  prv_select_click_handler(nullptr, s_view);
  prv_rest(s_view);
  // Its buttons' bubbles show
  cl_assert_equal_i(s_view->workout.button_radius, HEALTH_WORKOUT_BUTTON_RADIUS);
  // Down, by the End bubble, asks to end it while it runs too, and Up takes that back, running
  prv_up_down(s_view, true /* down */);
  prv_rest(s_view);
  cl_assert_equal_i(s_view->workout.status, HealthOrbitWorkoutStatusEnd);
  cl_assert(!s_workout.paused);
  prv_up_down(s_view, false /* down */);
  prv_rest(s_view);
  cl_assert_equal_i(s_view->workout.status, HealthOrbitWorkoutStatusRunning);
  // Select pauses and resumes
  prv_select_click_handler(nullptr, s_view);
  prv_rest(s_view);
  cl_assert(s_workout.paused);
  cl_assert_equal_i(s_view->workout.status, HealthOrbitWorkoutStatusPaused);
  prv_select_click_handler(nullptr, s_view);
  prv_rest(s_view);
  cl_assert(!s_workout.paused);
  cl_assert_equal_i(s_view->workout.status, HealthOrbitWorkoutStatusRunning);
  // Paused, Down asks, Up or Back takes it back, Select ends it
  prv_select_click_handler(nullptr, s_view);
  prv_rest(s_view);
  prv_up_down(s_view, true /* down */);
  prv_rest(s_view);
  cl_assert_equal_i(s_view->workout.status, HealthOrbitWorkoutStatusEnd);
  prv_back_click_handler(nullptr, s_view);
  prv_rest(s_view);
  cl_assert(s_view->week);
  cl_assert_equal_i(s_view->workout.status, HealthOrbitWorkoutStatusPaused);
  prv_up_down(s_view, true /* down */);
  prv_rest(s_view);
  prv_select_click_handler(nullptr, s_view);
  prv_rest(s_view);
  cl_assert_equal_i(s_workout.stops, 1);
  cl_assert_equal_i(s_view->workout.status, HealthOrbitWorkoutStatusComplete);
  // Its buttons are done with
  cl_assert_equal_i(s_view->workout.button_radius, 0);
  cl_assert_equal_i(s_view->workout.workout.steps, 3912);
  // Its summary stays as the ticks go on
  prv_workout_tick(s_view);
  cl_assert_equal_i(s_view->workout.status, HealthOrbitWorkoutStatusComplete);
  // Select goes back to the card, nothing going on
  prv_select_click_handler(nullptr, s_view);
  prv_rest(s_view);
  cl_assert(!s_view->week);
  cl_assert_equal_i(health_data_workout_get(&s_data)->state, HealthWorkoutStateNone);
}

void test_health_orbit_view__workout_ended_elsewhere_shows_its_summary(void) {
  prv_set_run();
  prv_render_workout();
  prv_select_click_handler(nullptr, s_view);
  prv_rest(s_view);
  workout_service_stop_workout();
  prv_workout_tick(s_view);
  prv_rest(s_view);
  cl_assert_equal_i(s_view->workout.status, HealthOrbitWorkoutStatusComplete);
}

void test_health_orbit_view__detected_workout_is_taken_over(void) {
  prv_set_detected_walk();
  prv_render_workout();
  const HealthWorkoutData *workout = health_data_workout_get(&s_data);
  cl_assert_equal_i(workout->state, HealthWorkoutStateDetected);
  cl_assert_equal_i(workout->type, ActivitySessionType_Walk);
  cl_assert_equal_i(workout->duration_s, 18 * PBL_SEC_PER_MIN);
  cl_assert(workout->auto_detected);
  // Select turns it into a workout, still known as detected
  prv_select_click_handler(nullptr, s_view);
  prv_rest(s_view);
  cl_assert_equal_i(s_workout.takeovers, 1);
  cl_assert(s_workout.ongoing);
  cl_assert_equal_i(workout->state, HealthWorkoutStateRunning);
  cl_assert(workout->auto_detected);
  cl_assert_equal_i(s_view->list, HealthOrbitListWorkout);
  cl_assert_equal_i(s_view->workout.workout.steps, 1874);
}

void test_health_orbit_view__workout_app_opens_the_workout_section(void) {
  // Nothing going on: the Workout card
  s_launch_args = ((HealthLaunchArgs){.card_type = HealthCardType_Workout}).args;
  HealthOrbitView *view = health_orbit_view_create(&s_data);
  cl_assert_equal_i(view->section, HealthOrbitSectionWorkout);
  cl_assert(!view->week);
  health_orbit_view_destroy(view);
  // A workout going on: straight to it
  s_data = (HealthData){};
  prv_set_run();
  view = health_orbit_view_create(&s_data);
  cl_assert(view->week);
  cl_assert_equal_i(view->list, HealthOrbitListWorkout);
  cl_assert_equal_i(view->workout.status, HealthOrbitWorkoutStatusRunning);
  health_orbit_view_destroy(view);
  // Asked to end it: ended, its summary shown
  s_launch_args =
      ((HealthLaunchArgs){.card_type = HealthCardType_Workout, .end_workout = true}).args;
  view = health_orbit_view_create(&s_data);
  cl_assert(!s_workout.ongoing);
  cl_assert_equal_i(view->workout.status, HealthOrbitWorkoutStatusComplete);
  cl_assert_equal_i(view->workout.workout.steps, 3912);
  health_orbit_view_destroy(view);
}

void test_health_orbit_view__workout_card_follows_the_workout_every_second(void) {
  prv_render_workout();
  cl_assert_equal_i(health_data_workout_get(&s_data)->state, HealthWorkoutStateNone);
  // With none going on, it is not redrawn each second
  s_view->window.is_render_scheduled = false;
  prv_workout_tick(s_view);
  cl_assert(!s_view->window.is_render_scheduled);
  // Started elsewhere: the next tick shows it, then its time as it goes on
  prv_set_run();
  prv_workout_tick(s_view);
  cl_assert_equal_i(health_data_workout_get(&s_data)->state, HealthWorkoutStateRunning);
  cl_assert(s_view->window.is_render_scheduled);
  s_view->window.is_render_scheduled = false;
  s_workout.metrics.duration_s++;
  prv_workout_tick(s_view);
  cl_assert_equal_i(health_data_workout_get(&s_data)->duration_s, 23 * PBL_SEC_PER_MIN + 46);
  cl_assert(!health_data_workout_get(&s_data)->auto_detected);
  cl_assert(s_view->window.is_render_scheduled);
}

void test_health_orbit_view__workout_ends_while_running(void) {
  // Down then Select ends a running workout, the asking line rolling back if taken back
  prv_set_run();
  prv_render_workout();
  prv_select_click_handler(nullptr, s_view);
  prv_rest(s_view);
  prv_up_down(s_view, true /* down */);
  prv_rest(s_view);
  prv_back_click_handler(nullptr, s_view);
  prv_rest(s_view);
  cl_assert(s_view->week);
  cl_assert_equal_i(s_view->workout.status, HealthOrbitWorkoutStatusRunning);
  prv_up_down(s_view, true /* down */);
  prv_rest(s_view);
  prv_up_down(s_view, true /* down */);
  prv_rest(s_view);
  cl_assert_equal_i(s_view->workout.status, HealthOrbitWorkoutStatusRunning);
  prv_up_down(s_view, true /* down */);
  prv_rest(s_view);
  prv_select_click_handler(nullptr, s_view);
  prv_rest(s_view);
  cl_assert(!s_workout.ongoing);
  cl_assert_equal_i(s_view->workout.status, HealthOrbitWorkoutStatusComplete);
}

void test_health_orbit_view__workout_buttons_wait_for_the_countdown(void) {
  prv_render_workout();
  prv_select_click_handler(nullptr, s_view);
  prv_rest(s_view);
  cl_assert_equal_i(s_view->workout.button_radius, 0);
  prv_select_click_handler(nullptr, s_view);
  prv_rest(s_view);
  cl_assert_equal_i(s_view->workout.button_radius, 0);
  for (int i = 0; i < HEALTH_WORKOUT_COUNTDOWN; i++) {
    prv_workout_tick(s_view);
    prv_rest(s_view);
  }
  cl_assert_equal_i(s_view->workout.button_radius, HEALTH_WORKOUT_BUTTON_RADIUS);
}

void test_health_orbit_view__old_day_has_its_distance_from_its_steps(void) {
  // A day a phone's sync left with its distance in kilometres has the distance its steps took at
  // the pace of its active time, as the activity service measures it; its calories and active
  // time are as kept
  s_data = prv_sample_data();
  const int days_ago = 20;
  s_data.step_data[days_ago] = 6000;
  s_distance_in_km_day = days_ago;
  HealthDayData day;
  health_data_day_get(&s_data, days_ago, &day);
  cl_assert_equal_i(day.active_seconds, 61 * PBL_SEC_PER_MIN);
  cl_assert_equal_i(day.active_seconds, prv_active_seconds_on(days_ago));
  cl_assert_equal_i(day.calories, prv_calories_on(days_ago));
  // 6000 steps in 61 minutes, 98 a minute: a stride of (0.0031 x 98 + 0.1449) x 1.70 m
  cl_assert_equal_i(day.distance_meters, 4588);
  // A day with its distance in metres keeps it, as does a day without steps
  health_data_day_get(&s_data, days_ago - 1, &day);
  cl_assert_equal_i(day.distance_meters, prv_distance_on(days_ago - 1));
  s_data.step_data[days_ago] = 0;
  health_data_day_get(&s_data, days_ago, &day);
  cl_assert_equal_i(day.distance_meters, 4);
}

void test_health_orbit_view__week_scrolls_back_through_all_the_days(void) {
  // Down walks the selection to the middle row, then the days scroll up under it as a round
  // list's do until the oldest day kept is on the bottom row, and the selection walks on to it
  cl_assert_equal_i(HEALTH_ORBIT_WEEK_NUM_DAYS, ACTIVITY_HISTORY_DAYS);
  const int last_top = HEALTH_ORBIT_WEEK_NUM_DAYS - HEALTH_ORBIT_WEEK_NUM_ROWS;
  for (int day = 0; day < HEALTH_ORBIT_WEEK_NUM_DAYS; day++) {
    const int top = health_orbit_week_top_day(day, HEALTH_ORBIT_WEEK_NUM_DAYS);
    cl_assert_equal_i(top, PBL_CLAMP(day - HEALTH_WEEK_EDGE_ROWS, 0, last_top));
    cl_assert(day - top >= 0 && day - top < HEALTH_ORBIT_WEEK_NUM_ROWS);
  }
  s_data = prv_sample_data();
  for (int i = HEALTH_ORBIT_WEEK_NUM_ROWS; i < HEALTH_ORBIT_WEEK_NUM_DAYS; i++) {
    s_data.step_data[i] = 5000 + i * 100;
  }
  prv_render(&s_data, HealthOrbitSectionSteps);
  prv_press(prv_select_click_handler, 1);
  for (int day = 1; day < HEALTH_ORBIT_WEEK_NUM_DAYS; day++) {
    const int16_t from_top = s_view->list_top;
    prv_up_down(s_view, true /* down */);
    cl_assert_equal_i(s_view->week_selection, day);
    cl_assert_equal_i(s_view->list_top, health_orbit_week_top_day(day, HEALTH_ORBIT_WEEK_NUM_DAYS));
    // Either the outline moves a row or the days scroll a row under it, never both
    cl_assert_equal_b(s_view->list_top != from_top,
                      day > HEALTH_WEEK_EDGE_ROWS && day <= last_top + HEALTH_WEEK_EDGE_ROWS);
    prv_rest(s_view);
    cl_assert_equal_i(s_view->list_scroll, s_view->list_top * HEALTH_WEEK_ROW_PITCH);
  }
  cl_assert_equal_i(s_view->list_top, last_top);
  // It stops at the oldest
  prv_up_down(s_view, true /* down */);
  cl_assert(s_view->animation == nullptr);
  cl_assert_equal_i(s_view->week_selection, HEALTH_ORBIT_WEEK_NUM_DAYS - 1);
  // Select opens that day, with its date and data
  prv_press(prv_select_click_handler, 1);
  const HealthDayData *day = s_view->card.day;
  cl_assert_equal_i(s_view->day, HEALTH_ORBIT_WEEK_NUM_DAYS - 1);
  cl_assert_equal_i(day->days_ago, HEALTH_ORBIT_WEEK_NUM_DAYS - 1);
  cl_assert_equal_i(day->steps, s_data.step_data[HEALTH_ORBIT_WEEK_NUM_DAYS - 1]);
  struct pbl_tm local_tm;
  health_orbit_section_day_time(HealthOrbitSectionSteps, day->days_ago, &local_tm);
  // 29 days before Wednesday 25 November
  cl_assert_equal_i(local_tm.tm_mday, 27);
  cl_assert_equal_i(local_tm.tm_mon, 9);
  cl_assert_equal_i(local_tm.tm_wday, PBL_TUESDAY);
  // Only the days in the minute file have their walks
  cl_assert(health_data_walks_get(&s_data, HEALTH_DATA_WALK_DAYS) == nullptr);
  cl_assert_equal_i(day->walks.count, 0);
}

void test_health_orbit_view__render_steps_week_scrolled(void) {
  // Three weeks back: the days on the rows named by their weekday and date, the week's average
  // above them as before
  s_data = prv_sample_data();
  for (int i = HEALTH_ORBIT_WEEK_NUM_ROWS; i < HEALTH_ORBIT_WEEK_NUM_DAYS; i++) {
    s_data.step_data[i] = 5000 + (i % 5) * 1300;
  }
  prv_render(&s_data, HealthOrbitSectionSteps);
  prv_show_week(s_view);
  for (int i = 0; i < 21; i++) {
    prv_up_down(s_view, true /* down */);
    prv_rest(s_view);
  }
  window_render(&s_view->window, &s_ctx);
  cl_check(gbitmap_pbi_eq(&s_ctx.dest_bitmap, TEST_PBI_FILE));
}

void test_health_orbit_view__render_steps_week_scrolling(void) {
  // Halfway through scrolling a row up, the rows going and coming under the edges of the rows
  s_data = prv_sample_data();
  for (int i = HEALTH_ORBIT_WEEK_NUM_ROWS; i < HEALTH_ORBIT_WEEK_NUM_DAYS; i++) {
    s_data.step_data[i] = 5000 + (i % 5) * 1300;
  }
  prv_render(&s_data, HealthOrbitSectionSteps);
  prv_show_week(s_view);
  for (int i = 0; i < 4; i++) {
    prv_up_down(s_view, true /* down */);
    prv_rest(s_view);
  }
  prv_up_down(s_view, true /* down */);
  s_view->selection_travel = HEALTH_WEEK_ROW_PITCH / 2;
  s_view->list_scroll = s_view->list_top_from * HEALTH_WEEK_ROW_PITCH + HEALTH_WEEK_ROW_PITCH / 2;
  window_render(&s_view->window, &s_ctx);
  // Nothing of a row shows above the first row's place, nor below the last's
  const int16_t x = PBL_DISPLAY_WIDTH / 2;
  const GColor bg = health_orbit_section_bg_color(HealthOrbitSectionSteps);
  cl_assert(gcolor_equal(prv_pixel(x, HEALTH_WEEK_ROW_TOP - 1), bg));
  cl_assert(gcolor_equal(
      prv_pixel(x, HEALTH_WEEK_ROW_TOP + HEALTH_ORBIT_WEEK_NUM_ROWS * HEALTH_WEEK_ROW_PITCH), bg));
  cl_check(gbitmap_pbi_eq(&s_ctx.dest_bitmap, TEST_PBI_FILE));
}

//! Where the selection's outline is, as far as the transition is: \a moved of its move a row and
//! \a scrolled of the days' scroll a row, the way they go
static int16_t prv_outline_y_scrolling(int16_t moved, int16_t scrolled) {
  const int sign = s_view->week_selection - s_view->selection_from;
  s_view->selection_travel = sign * moved;
  s_view->list_scroll = s_view->list_top_from * HEALTH_WEEK_ROW_PITCH + sign * scrolled;
  MenuRoundShape rows[HEALTH_ORBIT_LIST_MAX_ROWS + 1];
  prv_get_week_rows(s_view, rows);
  const MenuRoundShape outline = prv_selection_pill(s_view, rows);
  return outline.box.origin.y;
}

void test_health_orbit_view__week_outline_leads_the_days_the_way_they_scroll(void) {
  s_data = prv_sample_data();
  prv_render(&s_data, HealthOrbitSectionSteps);
  prv_show_week(s_view);
  for (int i = 0; i < 5; i++) {
    prv_up_down(s_view, true /* down */);
    prv_rest(s_view);
  }
  MenuRoundShape rows[HEALTH_ORBIT_LIST_MAX_ROWS + 1];
  prv_get_week_rows(s_view, rows);
  const int16_t middle = rows[HEALTH_WEEK_EDGE_ROWS].box.origin.y;
  // Down: the days scroll up after the outline, which goes down ahead of them and comes back
  prv_up_down(s_view, true /* down */);
  cl_assert(s_view->list_top != s_view->list_top_from);
  cl_assert_equal_i(s_last_transition_ms, SLIDE_MS + ROWS_FOLLOW_DELAY);
  const int16_t down_y = prv_outline_y_scrolling(HEALTH_WEEK_ROW_PITCH * 3 / 4, 4);
  cl_assert(down_y > middle + 4);
  cl_assert_equal_i(prv_outline_y_scrolling(HEALTH_WEEK_ROW_PITCH, HEALTH_WEEK_ROW_PITCH), middle);
  prv_rest(s_view);
  // Up: the other way
  prv_up_down(s_view, false /* down */);
  cl_assert(s_view->list_top != s_view->list_top_from);
  const int16_t up_y = prv_outline_y_scrolling(HEALTH_WEEK_ROW_PITCH * 3 / 4, 4);
  cl_assert(up_y < middle - 4);
  cl_assert_equal_i(prv_outline_y_scrolling(HEALTH_WEEK_ROW_PITCH, HEALTH_WEEK_ROW_PITCH), middle);
}

//! Checks the step Up or Down took, held, is done before the next: its animations all end within
//! the repeat
static void prv_check_step_done_by_the_next(void) {
  cl_assert(s_view->animation != nullptr);
  cl_assert(s_last_transition_ms > 0);
  cl_assert(s_last_transition_ms <= STEP_REPEAT_MS);
  prv_rest(s_view);
}

void test_health_orbit_view__held_up_and_down_step_at_150_a_minute(void) {
  // A step every 400 ms, each one's animation over by the next
  cl_assert_equal_i(STEP_REPEAT_MS, PBL_MSEC_PER_SEC * PBL_SEC_PER_MIN / 150);
  s_data = prv_sample_data();
  prv_render(&s_data, HealthOrbitSectionToday);
  // Through the sections, wrapping round as pressed
  for (int i = 0; i < HealthOrbitSectionCount + 1; i++) {
    prv_step(s_view, true /* down */, true /* repeating */);
    prv_check_step_done_by_the_next();
  }
  cl_assert_equal_i(s_view->section, HealthOrbitSectionSteps);
  // Through a week, the selection moving and the days scrolling
  prv_press(prv_select_click_handler, 1);
  for (int i = 0; i < HEALTH_ORBIT_WEEK_NUM_ROWS; i++) {
    prv_step(s_view, true /* down */, true /* repeating */);
    prv_check_step_done_by_the_next();
  }
  cl_assert(s_view->list_top > 0);
  // Through the days of the week, stopping at the oldest as pressed
  prv_press(prv_select_click_handler, 1);
  for (int i = 0; i < 3; i++) {
    prv_step(s_view, true /* down */, true /* repeating */);
    prv_check_step_done_by_the_next();
  }
  cl_assert_equal_i(s_view->day, HEALTH_ORBIT_WEEK_NUM_ROWS + 3);
  for (int i = s_view->day; i < HEALTH_DATA_NUM_DAYS - 1; i++) {
    prv_step(s_view, true /* down */, true /* repeating */);
    prv_rest(s_view);
  }
  prv_step(s_view, true /* down */, true /* repeating */);
  cl_assert(s_view->animation == nullptr);
  health_orbit_view_destroy(s_view);
  s_view = nullptr;
  // Through the kinds of workout
  prv_render_workout();
  prv_press(prv_select_click_handler, 1);
  prv_step(s_view, true /* down */, true /* repeating */);
  prv_check_step_done_by_the_next();
  cl_assert_equal_i(s_view->week_selection, 1);
  health_orbit_view_destroy(s_view);
  s_view = nullptr;
  // On the workout going on, Down asks once whether to end it, however long it is held
  prv_set_run();
  prv_render_workout();
  prv_press(prv_select_click_handler, 1);
  cl_assert_equal_i(s_view->list, HealthOrbitListWorkout);
  prv_step(s_view, true /* down */, false /* repeating */);
  prv_rest(s_view);
  cl_assert_equal_i(s_view->workout.status, HealthOrbitWorkoutStatusEnd);
  prv_step(s_view, true /* down */, true /* repeating */);
  cl_assert_equal_i(s_view->workout.status, HealthOrbitWorkoutStatusEnd);
  health_orbit_view_destroy(s_view);
  s_view = nullptr;
  // Opened with Down, held Up stops at Today rather than leaving the app as a press does
  prv_quick_launch(BUTTON_ID_DOWN);
  prv_step(s_view, false /* down */, true /* repeating */);
  cl_assert_equal_i(s_num_pops, 0);
  cl_assert_equal_i(s_view->section, HealthOrbitSectionToday);
  prv_step(s_view, false /* down */, false /* repeating */);
  cl_assert_equal_i(s_num_pops, 1);
}

void test_health_orbit_view__workout_section_opens_as_the_workout_app(void) {
  // Each way into the Workout section is the Workout app opening: its first use tip the first
  // time, and the phone told it was opened
  s_data = prv_sample_data();
  prv_render(&s_data, HealthOrbitSectionToday);
  cl_assert_equal_i(s_workout_opens, 0);
  // Down through Steps and Sleep, then round to Workout
  for (int i = 0; i < 2; i++) {
    prv_up_down(s_view, true /* down */);
    prv_rest(s_view);
  }
  cl_assert_equal_i(s_workout_opens, 0);
  prv_up_down(s_view, true /* down */);
  cl_assert_equal_i(s_view->section, HealthOrbitSectionWorkout);
  cl_assert_equal_i(s_workout_opens, 1);
  prv_rest(s_view);
  // Not again while it stays there, as its kinds open and close
  prv_press(prv_select_click_handler, 1);
  prv_press(prv_back_click_handler, 1);
  cl_assert_equal_i(s_workout_opens, 1);
  health_orbit_view_destroy(s_view);
  s_view = nullptr;
  // Opened on the section, as the Workout app opens it
  s_launch_args = ((HealthLaunchArgs){.card_type = HealthCardType_Workout}).args;
  s_view = health_orbit_view_create(&s_data);
  cl_assert_equal_i(s_view->section, HealthOrbitSectionWorkout);
  cl_assert_equal_i(s_workout_opens, 2);
}
