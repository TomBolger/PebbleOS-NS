/* SPDX-FileCopyrightText: 2026 Core Devices LLC */
/* SPDX-License-Identifier: Apache-2.0 */

#include "notifications.h"

#include <pbl/i18n/i18n.h>
#include <pbl/services/notifications/notification_storage.h>

#ifdef CONFIG_NOTIFICATION_MIRROR
#include <pbl/pp/session.h>
#include <pbl/services/timeline/timeline_actions.h>

#include <comm/ble/gap_le_connect.h>

// Whether a dismissal can reach the phone: over the Pebble protocol, or ANCS on an LE link
static bool prv_phone_is_connected(void) {
  return (pbl_pp_session_get_system() != nullptr) || gap_le_connect_is_connected_as_slave();
}

const char *notifications_clear_row_label(void) {
  return pbl_i18n_noop("Dismiss All");
}

const char *notifications_clear_question(void) {
  return prv_phone_is_connected()
             /// Asked before dismissing every notification on the phone and the watch
             ? pbl_i18n_noop("Dismiss all notifications on your phone and watch?")
             /// Asked before clearing the watch's notifications while the phone is away
             : pbl_i18n_noop("Phone not connected. Clear the watch only?");
}

bool notifications_clear_history(void) {
  // The phone resends the notifications it still has, so dismiss them there too
  timeline_actions_dismiss_all_stored();
  return false;
}
#else
const char *notifications_clear_row_label(void) {
  return pbl_i18n_noop("Clear All");
}

const char *notifications_clear_question(void) {
  return pbl_i18n_noop("Clear history?");
}

bool notifications_clear_history(void) {
  notification_storage_reset_and_init();
  return true;
}
#endif
