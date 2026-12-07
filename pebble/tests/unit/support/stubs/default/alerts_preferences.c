/* SPDX-FileCopyrightText: 2026 Core Devices LLC */
/* SPDX-License-Identifier: Apache-2.0 */

#include <string.h>

#include <pbl/kernel/compiler.h>

#include <pebble/services/notifications/alerts_preferences_private.h>

VibeScoreId PBL_WEAK alerts_preferences_get_vibe_score_for_client(VibeClient client) {
  return VibeScoreId_Invalid;
}

VibeIntensity PBL_WEAK alerts_preferences_get_vibe_intensity(void) {
  return VibeIntensityLow;
}

bool PBL_WEAK alerts_preferences_get_notification_alternative_design(void) {
  return false;
}

DndNotificationMode PBL_WEAK alerts_preferences_dnd_get_show_notifications(void) {
  return DndNotificationModeShow;
}

bool PBL_WEAK alerts_preferences_dnd_get_auto_dismiss(void) {
  return false;
}

bool PBL_WEAK alerts_preferences_get_notification_vibe_delay(void) {
  return false;
}

bool PBL_WEAK alerts_preferences_get_notification_respect_phone_silence(void) {
  return false;
}

bool PBL_WEAK alerts_preferences_get_notification_dismissal_sync(void) {
  return false;
}

bool PBL_WEAK alerts_preferences_get_notification_group_by_app(void) {
  return false;
}

bool PBL_WEAK alerts_preferences_get_notification_grouping(void) {
  return true;
}

uint8_t PBL_WEAK alerts_preferences_get_notification_collapsed_sections(void) {
  return 0;
}

void PBL_WEAK alerts_preferences_set_notification_collapsed_sections(uint8_t sections) {
}

#ifdef CONFIG_NOTIFICATION_MIRROR
bool PBL_WEAK alerts_preferences_get_notification_open_groups(void) {
  return false;
}

void PBL_WEAK alerts_preferences_set_notification_open_groups(bool enable) {
}

void PBL_WEAK alerts_preferences_get_notification_closed_stacks(
    uint32_t keys[ALERTS_PREFERENCES_CLOSED_STACKS_MAX]) {
  memset(keys, 0, ALERTS_PREFERENCES_CLOSED_STACKS_MAX * sizeof(keys[0]));
}

void PBL_WEAK alerts_preferences_set_notification_closed_stacks(
    const uint32_t keys[ALERTS_PREFERENCES_CLOSED_STACKS_MAX]) {
}

void PBL_WEAK alerts_preferences_forget_notification_folds(void) {
}
#endif

bool PBL_WEAK alerts_preferences_get_notification_word_wrap(void) {
  return false;
}

NotificationStatusBarStyle PBL_WEAK alerts_preferences_get_notification_status_bar_style(void) {
  return NotificationStatusBarStyle_Default;
}

PreferredContentSize PBL_WEAK alerts_preferences_get_notification_content_size(void) {
  return NotificationContentSizeSystem;
}
