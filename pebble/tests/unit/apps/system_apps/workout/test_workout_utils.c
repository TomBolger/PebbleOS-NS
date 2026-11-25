/* SPDX-FileCopyrightText: 2024 Google LLC */
/* SPDX-License-Identifier: Apache-2.0 */

#include <string.h>

#include <pbl_test.h>
#include <pebble/apps/system/workout/utils.h>
#include <pebble/popups/health_tracking_ui.h>
#include <pebble/services/activity/activity.h>
#include <pebble/services/activity/activity_private.h>

// ---------------------------------------------------------------------------------------

// Stubs
///////////////////////////////////////////////////////////

bool workout_service_is_workout_type_supported(ActivitySessionType type) {
  return true;
}

// Fakes
///////////////////////////////////////////////////////////

static bool s_hrm_present;
static uint8_t s_opened_version;
static int s_tips_shown;

bool activity_is_hrm_present(void) {
  return s_hrm_present;
}

uint8_t activity_prefs_get_workout_app_opened_version(void) {
  return s_opened_version;
}

void activity_prefs_set_workout_app_opened_version(uint8_t version) {
  s_opened_version = version;
}

void health_tracking_ui_show_message(uint32_t res_id, const char *text, bool show_action_bar) {
  s_tips_shown++;
  pbl_test_assert(strstr(text, "Wear your watch snug") ||
                  strstr(text, "double-press the pause button"));
}

static ActivitySession s_sessions[ACTIVITY_MAX_ACTIVITY_SESSIONS_COUNT];
static uint32_t s_num_sessions = 0;

static void prv_add_session(ActivitySession *session) {
  memcpy(&s_sessions[s_num_sessions++], session, sizeof(ActivitySession));
}

// ---------------------------------------------------------------------------------------
bool activity_get_sessions(uint32_t *session_entries, ActivitySession *sessions) {
  memcpy(sessions, s_sessions, s_num_sessions * sizeof(ActivitySession));
  *session_entries = s_num_sessions;
  return true;
}

// ---------------------------------------------------------------------------------------
PBL_TEST_SETUP(workout_utils) {
  s_num_sessions = 0;
  s_hrm_present = true;
  s_opened_version = 0;
  s_tips_shown = 0;
}

PBL_TEST_TEARDOWN(workout_utils) {
}

// ---------------------------------------------------------------------------------------
// Tests
// ---------------------------------------------------------------------------------------
PBL_TEST(workout_utils, find_ongoing_activity_session) {
  bool found_session;

  // Check if it can handle NULL session
  found_session = workout_utils_find_ongoing_activity_session(nullptr);
  pbl_test_assert(!found_session);

  // Make sure there are no sessions
  pbl_test_assert_eq(s_num_sessions, 0);

  // Add a non-ongoing walk session
  prv_add_session(&(ActivitySession){
    .type = ActivitySessionType_Walk,
    .ongoing = false,
  });

  // Make sure the session was added
  pbl_test_assert_eq(s_num_sessions, 1);

  // Find the session we just added
  ActivitySession walk_session = {};
  found_session = workout_utils_find_ongoing_activity_session(&walk_session);

  // Made sure non-ongoing sessions are not returned
  pbl_test_assert(!found_session);

  // Add an ongoing run session
  prv_add_session(&(ActivitySession){
    .type = ActivitySessionType_Run,
    .ongoing = true,
  });

  // Make sure the session was added
  pbl_test_assert_eq(s_num_sessions, 2);

  // Find the session we just added
  ActivitySession run_session = {};
  found_session = workout_utils_find_ongoing_activity_session(&run_session);

  // Make sure the function returned true and the returned session is of type run
  pbl_test_assert(found_session);
  pbl_test_assert_eq(run_session.type, ActivitySessionType_Run);
}

PBL_TEST(workout_utils, note_app_opened) {
  // The first time, the tips on pausing and on wearing the watch, and the version the phone syncs
  // written
  workout_utils_note_app_opened();
  pbl_test_assert_eq(s_tips_shown, 2);
  pbl_test_assert_eq(s_opened_version, 2);
  // Not again
  workout_utils_note_app_opened();
  pbl_test_assert_eq(s_tips_shown, 2);
  pbl_test_assert_eq(s_opened_version, 2);
  // Without a heart rate monitor, only the tip on pausing, but the app was still opened
  s_hrm_present = false;
  s_opened_version = 0;
  workout_utils_note_app_opened();
  pbl_test_assert_eq(s_tips_shown, 3);
  pbl_test_assert_eq(s_opened_version, 2);
}
