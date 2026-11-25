/* SPDX-FileCopyrightText: 2026 Core Devices LLC */
/* SPDX-License-Identifier: Apache-2.0 */

#include <string.h>

#include <pbl/pp/session.h>

#include <apps/system/notifications.h>
#include <pbl_test.h>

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

bool bt_link_is_connected(void) {
  return s_le_connected;
}

PBL_TEST_SETUP(notifications_clear) {
  s_storage_resets = 0;
  s_phone_dismissals = 0;
  s_pp_connected = false;
  s_le_connected = false;
}

PBL_TEST_TEARDOWN(notifications_clear) {
}

PBL_TEST(notifications_clear, row_label) {
  pbl_test_assert_str_eq(notifications_clear_row_label(), "Dismiss All");
}

// The phone resends what it still has, so clearing asks to dismiss each notification there too,
// and does
PBL_TEST(notifications_clear, question) {
  s_pp_connected = true;
  pbl_test_assert_str_eq(notifications_clear_question(),
                         "Dismiss all notifications on your phone and watch?");
  s_pp_connected = false;
  s_le_connected = true;
  pbl_test_assert_str_eq(notifications_clear_question(),
                         "Dismiss all notifications on your phone and watch?");
  s_le_connected = false;
  pbl_test_assert_str_eq(notifications_clear_question(),
                         "Phone not connected. Clear the watch only?");
}

PBL_TEST(notifications_clear, clears) {
  for (int connected = 0; connected < 2; connected++) {
    s_pp_connected = s_le_connected = connected;
    // The history empties as the phone is told
    pbl_test_assert(!notifications_clear_history());
  }
  pbl_test_assert_eq(s_phone_dismissals, 2);
  pbl_test_assert_eq(s_storage_resets, 0);
}
