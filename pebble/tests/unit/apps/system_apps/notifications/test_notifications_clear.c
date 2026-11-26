/* SPDX-FileCopyrightText: 2026 Core Devices LLC */
/* SPDX-License-Identifier: Apache-2.0 */

#include <string.h>

#include <pbl/pp/session.h>

#include <apps/system/notifications.h>
#include <pbl_test.h>

// Built twice: with CONFIG_NOTIFICATION_MIRROR, and without it as stock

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

#ifdef CONFIG_NOTIFICATION_MIRROR
static const bool s_mirror = true;
#else
static const bool s_mirror = false;
#endif

// Mirroring, the phone resends what it still has, so clearing asks to dismiss each notification
// there too, and does; without it, as stock, the watch's history is cleared only
PBL_TEST(notifications_clear, row_label) {
  pbl_test_assert_str_eq(notifications_clear_row_label(), s_mirror ? "Dismiss All" : "Clear All");
}

PBL_TEST(notifications_clear, question) {
  const char *const connected_question =
      s_mirror ? "Dismiss all notifications on your phone and watch?" : "Clear history?";
  s_pp_connected = true;
  pbl_test_assert_str_eq(notifications_clear_question(), connected_question);
  s_pp_connected = false;
  s_le_connected = true;
  pbl_test_assert_str_eq(notifications_clear_question(), connected_question);
  s_le_connected = false;
  pbl_test_assert_str_eq(
      notifications_clear_question(),
      s_mirror ? "Phone not connected. Clear the watch only?" : "Clear history?");
}

PBL_TEST(notifications_clear, clears) {
  for (int connected = 0; connected < 2; connected++) {
    s_pp_connected = s_le_connected = connected;
    // Stock's history is empty at once, the mirror's as the phone is told
    pbl_test_assert_eq(notifications_clear_history(), !s_mirror);
  }
  pbl_test_assert_eq(s_phone_dismissals, s_mirror ? 2 : 0);
  pbl_test_assert_eq(s_storage_resets, s_mirror ? 0 : 2);
}
