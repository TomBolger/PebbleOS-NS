/* SPDX-FileCopyrightText: 2026 Core Devices LLC */
/* SPDX-License-Identifier: Apache-2.0 */

#include <string.h>

#include <pbl/pp/session.h>

#include <apps/system/notifications.h>
#include <clar.h>

static int s_storage_resets;
static int s_phone_dismissals;
static bool s_pp_connected;
static bool s_le_connected;

void notification_storage_reset_and_init(void) {
  s_storage_resets++;
}

void timeline_actions_dismiss_all_stored(void) {
  s_phone_dismissals++;
}

struct pbl_pp_session *pbl_pp_session_get_system(void) {
  return s_pp_connected ? (struct pbl_pp_session *)1 : nullptr;
}

bool gap_le_connect_is_connected_as_slave(void) {
  return s_le_connected;
}

void test_notifications_clear__initialize(void) {
  s_storage_resets = 0;
  s_phone_dismissals = 0;
  s_pp_connected = false;
  s_le_connected = false;
}

void test_notifications_clear__cleanup(void) {
}

void test_notifications_clear__row_label(void) {
  cl_assert_equal_s(notifications_clear_row_label(), "Dismiss All");
}

// The phone resends what it still has, so clearing asks to dismiss each notification there too,
// and does
void test_notifications_clear__question(void) {
  s_pp_connected = true;
  cl_assert_equal_s(notifications_clear_question(),
                    "Dismiss all notifications on your phone and watch?");
  s_pp_connected = false;
  s_le_connected = true;
  cl_assert_equal_s(notifications_clear_question(),
                    "Dismiss all notifications on your phone and watch?");
  s_le_connected = false;
  cl_assert_equal_s(notifications_clear_question(), "Phone not connected. Clear the watch only?");
}

void test_notifications_clear__clears(void) {
  for (int connected = 0; connected < 2; connected++) {
    s_pp_connected = s_le_connected = connected;
    // The history empties as the phone is told
    cl_assert(!notifications_clear_history());
  }
  cl_assert_equal_i(s_phone_dismissals, 2);
  cl_assert_equal_i(s_storage_resets, 0);
}
