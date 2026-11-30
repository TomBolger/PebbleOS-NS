/* SPDX-FileCopyrightText: 2026 Core Devices LLC */
/* SPDX-License-Identifier: Apache-2.0 */

//! @file test_health_orbit_view_fakes.h
//! The fakes, setup and helpers the round and rect view tests share, with the view itself.

#pragma once

// The view's sections are chosen by its buttons, so the tests drive it from the inside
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
  pbl_test_assert(history_len <= ACTIVITY_HISTORY_DAYS);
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
  pbl_test_assert(num_minutes <= ACTIVITY_MINUTE_STEPS_MAX_MINUTES);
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
  pbl_test_assert(history_len <= ACTIVITY_HISTORY_DAYS);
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

//! Sets up the fakes and the display for a test
static void prv_initialize(void) {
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
static HealthData s_data;

//! Destroys the view a test made
static void prv_cleanup(void) {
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

//! Opens the view as a quick launch with \a button does
static void prv_quick_launch(ButtonId button) {
  s_launch_reason = APP_LAUNCH_QUICK_LAUNCH;
  s_launch_button = button;
  s_quick_launch_action = APP_QUICK_LAUNCH_ACTION_TAP;
  s_data = prv_sample_data();
  s_view = health_orbit_view_create(&s_data);
}
