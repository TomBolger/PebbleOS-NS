/* SPDX-FileCopyrightText: 2024 Google LLC */
/* SPDX-License-Identifier: Apache-2.0 */

#include "fake_pfs.h"
#include "test_health_app_includes.h"

#include <pbl/services/time.h>
#include <pbl/util/units.h>

#include <apps/system/health/data.h>
#include <apps/system/health/data_private.h>
#include <apps/system/health/sleep_summary_card.h>

// Setup and Teardown
////////////////////////////////////

static GContext s_ctx;
static FrameBuffer s_fb;

const int s_now_utc = 1467763200; // July 6, 2016

GContext *graphics_context_get_current_context(void) {
  return &s_ctx;
}

void test_health_sleep_summary_card__initialize(void) {
  // Setup graphics context
  framebuffer_init(&s_fb, &(GSize){PBL_DISPLAY_WIDTH, PBL_DISPLAY_HEIGHT});
  framebuffer_clear(&s_fb);
  graphics_context_init(&s_ctx, &s_fb, GContextInitializationMode_App);
  s_app_state_get_graphics_context = &s_ctx;

  // Setup resources
  fake_spi_flash_init(0 /* offset */, 0x1000000 /* length */);
  fake_pfs_mount();
  pbl_fs_format("/");
  load_resource_fixture_in_flash(RESOURCES_FIXTURE_PATH, SYSTEM_RESOURCES_FIXTURE_NAME,
                                 false /* is_next */);
  resource_init();

  // Setup content indicator
  ContentIndicatorsBuffer *buffer = content_indicator_get_current_buffer();
  content_indicator_init_buffer(buffer);
}

void test_health_sleep_summary_card__cleanup(void) {
}

// Helpers
//////////////////////

static void prv_create_card_and_render(HealthData *health_data) {
  Window window;
  window_init(&window, WINDOW_NAME("Health"));
  Layer *window_layer = window_get_root_layer(&window);
  Layer *card_layer = health_sleep_summary_card_create(health_data);
  layer_set_frame(card_layer, &window_layer->bounds);
  layer_add_child(window_layer, card_layer);
  window_set_background_color(&window, health_sleep_summary_card_get_bg_color(card_layer));
  window_set_on_screen(&window, true, true);
  window_render(&window, &s_ctx);
}

// Tests
//////////////////////

void test_health_sleep_summary_card__render_no_data(void) {
  prv_create_card_and_render(&(HealthData){});
  cl_check(gbitmap_pbi_eq(&s_ctx.dest_bitmap, TEST_PBI_FILE));
}

void test_health_sleep_summary_card__render_no_typical(void) {
  HealthData health_data = {
    .monthly_sleep_average = (9 * PBL_SEC_PER_HOUR),
  };

  prv_create_card_and_render(&health_data);
  cl_check(gbitmap_pbi_eq(&s_ctx.dest_bitmap, TEST_PBI_FILE));
}

void test_health_sleep_summary_card__render_no_sleep_last_night(void) {
  HealthData health_data = {
    // Used for text
    .typical_sleep = (10 * PBL_SEC_PER_HOUR),
    .monthly_sleep_average = (300 * PBL_SEC_PER_HOUR),

    // Used for typical
    .typical_sleep_start = -4 * PBL_SEC_PER_HOUR,
    .typical_sleep_end = 7 * PBL_SEC_PER_HOUR,
  };

  prv_create_card_and_render(&health_data);
  cl_check(gbitmap_pbi_eq(&s_ctx.dest_bitmap, TEST_PBI_FILE));
}

void test_health_sleep_summary_card__render_sleep_late_start_early_end1(void) {
  const time_t start_of_today = time_util_get_midnight_of(s_now_utc);

  HealthData health_data = {
    // Used for text
    .sleep_data[0] = (8 * PBL_SEC_PER_HOUR) + (12 * PBL_SEC_PER_MIN),
    .typical_sleep = (10 * PBL_SEC_PER_HOUR),
    .monthly_sleep_average = (300 * PBL_SEC_PER_HOUR),

    // Used for typical
    .sleep_start = -3 * PBL_SEC_PER_HOUR,
    .sleep_end = 5 * PBL_SEC_PER_HOUR,
    .typical_sleep_start = -4 * PBL_SEC_PER_HOUR,
    .typical_sleep_end = 7 * PBL_SEC_PER_HOUR,

    // The sleep ring are filled by sleep sessions
    .num_activity_sessions = 3,
    .activity_sessions[0] =
        {
          .start_utc = start_of_today - (3 * PBL_SEC_PER_HOUR), // 9pm
          .length_min = (3 * PBL_MIN_PER_HOUR),
          .type = ActivitySessionType_Sleep,
        },
    .activity_sessions[1] =
        {
          .start_utc = start_of_today + (1 * PBL_SEC_PER_HOUR), // 1am
          .length_min = (4 * PBL_MIN_PER_HOUR),
          .type = ActivitySessionType_Sleep,
        },
    .activity_sessions[2] = {
      .start_utc = start_of_today + (2 * PBL_SEC_PER_HOUR), // 2am
      .length_min = (1 * PBL_MIN_PER_HOUR) + 30,
      .type = ActivitySessionType_RestfulSleep,
    },
  };

  prv_create_card_and_render(&health_data);
  cl_check(gbitmap_pbi_eq(&s_ctx.dest_bitmap, TEST_PBI_FILE));
}

void test_health_sleep_summary_card__render_sleep_late_start_early_end2(void) {
  const time_t start_of_today = time_util_get_midnight_of(s_now_utc);

  HealthData health_data = {
    // Used for text
    .sleep_data[0] = (8 * PBL_SEC_PER_HOUR) + (12 * PBL_SEC_PER_MIN),
    .typical_sleep = (10 * PBL_SEC_PER_HOUR),
    .monthly_sleep_average = (300 * PBL_SEC_PER_HOUR),

    // Used for typical
    .sleep_start = 0 * PBL_SEC_PER_HOUR,
    .sleep_end = 7 * PBL_SEC_PER_HOUR,
    .typical_sleep_start = -1 * PBL_SEC_PER_HOUR,
    .typical_sleep_end = 8 * PBL_SEC_PER_HOUR,

    // The sleep ring are filled by sleep sessions
    .num_activity_sessions = 3,
    .activity_sessions[0] =
        {
          .start_utc = start_of_today - (0 * PBL_SEC_PER_HOUR), // 12am
          .length_min = (7 * PBL_MIN_PER_HOUR),
          .type = ActivitySessionType_Sleep,
        },
    .activity_sessions[1] =
        {
          .start_utc = start_of_today + (2 * PBL_SEC_PER_HOUR), // 2am
          .length_min = (1 * PBL_MIN_PER_HOUR) + 40,
          .type = ActivitySessionType_RestfulSleep,
        },
    .activity_sessions[2] = {
      .start_utc = start_of_today + (4 * PBL_SEC_PER_HOUR), // 4am
      .length_min = (2 * PBL_MIN_PER_HOUR),
      .type = ActivitySessionType_RestfulSleep,
    },
  };

  prv_create_card_and_render(&health_data);
  cl_check(gbitmap_pbi_eq(&s_ctx.dest_bitmap, TEST_PBI_FILE));
}

void test_health_sleep_summary_card__render_sleep_early_start_early_end1(void) {
  const time_t start_of_today = time_util_get_midnight_of(s_now_utc);

  HealthData health_data = {
    // Used for text
    .sleep_data[0] = (8 * PBL_SEC_PER_HOUR) + (12 * PBL_SEC_PER_MIN),
    .typical_sleep = (10 * PBL_SEC_PER_HOUR),
    .monthly_sleep_average = (300 * PBL_SEC_PER_HOUR),

    // Used for typical
    .sleep_start = -3 * PBL_SEC_PER_HOUR,
    .sleep_end = 7 * PBL_SEC_PER_HOUR,
    .typical_sleep_start = -1 * PBL_SEC_PER_HOUR,
    .typical_sleep_end = 8 * PBL_SEC_PER_HOUR,

    // The sleep ring are filled by sleep sessions
    .num_activity_sessions = 3,
    .activity_sessions[0] =
        {
          .start_utc = start_of_today - (3 * PBL_SEC_PER_HOUR), // 9pm
          .length_min = (10 * PBL_MIN_PER_HOUR),
          .type = ActivitySessionType_Sleep,
        },
    .activity_sessions[1] =
        {
          .start_utc = start_of_today - (2 * PBL_SEC_PER_HOUR), // 10pm
          .length_min = (1 * PBL_MIN_PER_HOUR),
          .type = ActivitySessionType_RestfulSleep,
        },
    .activity_sessions[2] = {
      .start_utc = start_of_today + (3 * PBL_SEC_PER_HOUR), // 3am
      .length_min = (1 * PBL_MIN_PER_HOUR) + 15,
      .type = ActivitySessionType_RestfulSleep,
    },
  };

  prv_create_card_and_render(&health_data);
  cl_check(gbitmap_pbi_eq(&s_ctx.dest_bitmap, TEST_PBI_FILE));
}

void test_health_sleep_summary_card__render_sleep_early_start_late_end1(void) {
  const time_t start_of_today = time_util_get_midnight_of(s_now_utc);

  HealthData health_data = {
    // Used for text
    .sleep_data[0] = (8 * PBL_SEC_PER_HOUR) + (12 * PBL_SEC_PER_MIN),
    .typical_sleep = (10 * PBL_SEC_PER_HOUR),
    .monthly_sleep_average = (300 * PBL_SEC_PER_HOUR),

    // Used for typical
    .sleep_start = -3 * PBL_SEC_PER_HOUR,
    .sleep_end = 7 * PBL_SEC_PER_HOUR,
    .typical_sleep_start = -4 * PBL_SEC_PER_HOUR,
    .typical_sleep_end = 5 * PBL_SEC_PER_HOUR,

    // The sleep ring are filled by sleep sessions
    .num_activity_sessions = 2,
    .activity_sessions[0] =
        {
          .start_utc = start_of_today - (3 * PBL_SEC_PER_HOUR),
          .length_min = (3 * PBL_MIN_PER_HOUR),
          .type = ActivitySessionType_Sleep,
        },
    .activity_sessions[1] = {
      .start_utc = start_of_today + (1 * PBL_SEC_PER_HOUR),
      .length_min = (6 * PBL_MIN_PER_HOUR),
      .type = ActivitySessionType_Sleep,
    },
  };

  prv_create_card_and_render(&health_data);
  cl_check(gbitmap_pbi_eq(&s_ctx.dest_bitmap, TEST_PBI_FILE));
}

void test_health_sleep_summary_card__render_sleep_late_start_late_end1(void) {
  const time_t start_of_today = time_util_get_midnight_of(s_now_utc);

  HealthData health_data = {
    // Used for text
    .sleep_data[0] = (8 * PBL_SEC_PER_HOUR) + (12 * PBL_SEC_PER_MIN),
    .typical_sleep = (10 * PBL_SEC_PER_HOUR),
    .monthly_sleep_average = (300 * PBL_SEC_PER_HOUR),

    // Used for typical
    .sleep_start = -4 * PBL_SEC_PER_HOUR,
    .sleep_end = 4 * PBL_SEC_PER_HOUR,
    .typical_sleep_start = -3 * PBL_SEC_PER_HOUR,
    .typical_sleep_end = 3 * PBL_SEC_PER_HOUR,

    // The sleep ring are filled by sleep sessions
    .num_activity_sessions = 1,
    .activity_sessions[0] = {
      .start_utc = start_of_today - (4 * PBL_SEC_PER_HOUR),
      .length_min = (8 * PBL_MIN_PER_HOUR),
      .type = ActivitySessionType_Sleep,
    }
  };

  prv_create_card_and_render(&health_data);
  cl_check(gbitmap_pbi_eq(&s_ctx.dest_bitmap, TEST_PBI_FILE));
}

// Last night entered on the phone
//////////////////////

extern void prv_use_phone_last_night(HealthData *health_data);

static time_t s_phone_start_utc;
static time_t s_phone_end_utc;
bool activity_get_phone_last_night(time_t *start_utc, time_t *end_utc) {
  *start_utc = s_phone_start_utc;
  *end_utc = s_phone_end_utc;
  return s_phone_end_utc != 0;
}

bool activity_get_sleep_deep_spans(uint32_t history_len, ActivitySleepDeepSpans *history) {
  history[0] = (ActivitySleepDeepSpans){.spans = {{60, 30}, {200, 30}}};
  return true;
}

void test_health_sleep_summary_card__phone_last_night(void) {
  const time_t saved_utc = pbl_realtime();
  fake_rtc_init(0, s_now_utc + 18 * PBL_SEC_PER_HOUR);
  const time_t midnight = time_util_get_midnight_of(s_now_utc);
  HealthData health_data = {
    .activity_sessions =
        {
          // The watch measured an afternoon's sleep, walked, and sleeps again tonight
          {.type = ActivitySessionType_Sleep, .start_utc = midnight + 825 * 60, .length_min = 53},
          {.type = ActivitySessionType_RestfulSleep,
           .start_utc = midnight + 840 * 60,
           .length_min = 10},
          {.type = ActivitySessionType_Walk, .start_utc = midnight + 960 * 60, .length_min = 20},
          {.type = ActivitySessionType_Sleep, .start_utc = midnight + 1290 * 60, .length_min = 40},
        },
    .num_activity_sessions = 4,
  };

  // Without one, the watch's sessions are drawn
  prv_use_phone_last_night(&health_data);
  cl_assert_equal_i(health_data.num_activity_sessions, 4);

  // With one, its sleep from 23:00 to 4:00 and its deep sleep take the place of last night's
  s_phone_start_utc = midnight - PBL_SEC_PER_HOUR;
  s_phone_end_utc = midnight + 4 * PBL_SEC_PER_HOUR;
  prv_use_phone_last_night(&health_data);
  const ActivitySession *sessions = health_data.activity_sessions;
  cl_assert_equal_i(health_data.num_activity_sessions, 5);
  cl_assert_equal_i(sessions[0].type, ActivitySessionType_Walk);
  cl_assert_equal_i(sessions[1].type, ActivitySessionType_Sleep);
  cl_assert_equal_i(sessions[1].start_utc, midnight + 1290 * 60);
  cl_assert_equal_i(sessions[2].type, ActivitySessionType_Sleep);
  cl_assert_equal_i(sessions[2].start_utc, s_phone_start_utc);
  cl_assert_equal_i(sessions[2].length_min, 300);
  cl_assert_equal_i(sessions[3].type, ActivitySessionType_RestfulSleep);
  cl_assert_equal_i(sessions[3].start_utc, s_phone_start_utc + 60 * 60);
  cl_assert_equal_i(sessions[3].length_min, 30);
  cl_assert_equal_i(sessions[4].start_utc, s_phone_start_utc + 200 * 60);

  // One removed on the phone has none
  s_phone_start_utc = 0;
  health_data.num_activity_sessions = 2;
  prv_use_phone_last_night(&health_data);
  cl_assert_equal_i(health_data.num_activity_sessions, 2);
  cl_assert_equal_i(sessions[0].type, ActivitySessionType_Walk);
  cl_assert_equal_i(sessions[1].start_utc, midnight + 1290 * 60);
  s_phone_end_utc = 0;
  fake_rtc_init(0, saved_utc);
}
