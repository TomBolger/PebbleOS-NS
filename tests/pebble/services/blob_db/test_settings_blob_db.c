/* SPDX-FileCopyrightText: 2026 Core Devices LLC */
/* SPDX-License-Identifier: Apache-2.0 */

#include <errno.h>
#include <string.h>

#include <pbl/fs/fs.h>
#include <pbl/kernel/malloc.h>
#include <pbl/services/blob_db/settings_blob_db.h>
#include <pbl/services/notifications/alerts_preferences_private.h>
#include <pbl/util/list.h>
#include <pbl/util/size.h>

#include <clar.h>
#include <fake_pfs.h>
#include <fake_spi_flash.h>
#include <shell/prefs_private.h>

// Shell preferences aren't under test
void prefs_private_lock(void) {
}

void prefs_private_unlock(void) {
}

void prefs_private_handle_blob_db_event(PebbleBlobDBEvent *event) {
}

// The notification preferences the phone reads and writes, as stock syncs them
static const char *s_stock_notif_prefs[] = {
  "mask",
  "dndInterruptionsMask",
  "dndShowNotifications",
  "vibeIntensity",
  "vibeScoreNotifications",
  "vibeScoreIncomingCalls",
  "vibeScoreAlarms",
  "dndManuallyEnabled",
  "dndSmartEnabled",
  "dndWeekdaySchedule",
  "dndWeekdayScheduleEnabled",
  "dndWeekendSchedule",
  "dndWeekendScheduleEnabled",
  DND_SCHEDULE_SLOT_KEYS,
  "notifWindowTimeout",
  "notifTextSize",
  "notifDesignStyle",
  "notifVibeDelay",
  "notifBacklight",
  "notifRespectPhoneSilence",
  "notifDismissalSync",
  "dndMotionBacklight",
  "dndTouchBacklight",
  "dndNotificationBacklight",
  "dndAutoDismiss",
};

// Stored on the watch only, as stock stores Group by Sender
static const char *s_watch_only_notif_prefs[] = {
  "notifGroupingRange",
  "notifGrouping",
  "notifGroupByApp",
  "notifCollapsedSections",
  "notifOpenGroups",
  "notifWordWrap",
  // Only a phone mirroring its shade answers it
  "notifSyncRequest",
};

static int prv_insert(const char *key, bool with_nul, const void *val, int val_len) {
  return settings_blob_db_insert((const uint8_t *)key, strlen(key) + (with_nul ? 1 : 0), val,
                                 val_len);
}

static bool prv_is_dirty(const char *key) {
  bool found = false;
  BlobDBDirtyItem *item = settings_blob_db_get_dirty_list();
  while (item) {
    BlobDBDirtyItem *next = (BlobDBDirtyItem *)list_get_next((ListNode *)item);
    found |= (item->key_len == (int)strlen(key)) && (memcmp(item->key, key, item->key_len) == 0);
    pbl_free(item);
    item = next;
  }
  return found;
}

void test_settings_blob_db__initialize(void) {
  fake_spi_flash_init(0, 0x1000000);
  fake_pfs_mount();
  pbl_fs_format("/");
  alerts_preferences_init();
  settings_blob_db_init();
}

void test_settings_blob_db__cleanup(void) {
}

void test_settings_blob_db__phone_writes_stock_notif_prefs(void) {
  const uint8_t value = 0;
  for (size_t i = 0; i < PBL_ARRAY_SIZE(s_stock_notif_prefs); i++) {
    cl_assert(prv_insert(s_stock_notif_prefs[i], true, &value, sizeof(value)) >= 0);
    cl_assert(prv_insert(s_stock_notif_prefs[i], false, &value, sizeof(value)) >= 0);
  }
}

void test_settings_blob_db__phone_cannot_write_watch_only_prefs(void) {
  const uint8_t value = NotificationGroupingRange_OneDay;
  for (size_t i = 0; i < PBL_ARRAY_SIZE(s_watch_only_notif_prefs); i++) {
    cl_assert_equal_i(prv_insert(s_watch_only_notif_prefs[i], true, &value, sizeof(value)),
                      -ENOTSUP);
  }
  cl_assert_equal_i(alerts_preferences_get_notification_grouping_range(),
                    NotificationGroupingRange_Never);
}

// A phone write lands where the watch reads it, and is applied at once
void test_settings_blob_db__phone_write_applies(void) {
  cl_assert(!alerts_preferences_get_notification_dismissal_sync());
  const bool enable = true;
  cl_assert(prv_insert("notifDismissalSync", true, &enable, sizeof(enable)) >= 0);
  cl_assert(alerts_preferences_get_notification_dismissal_sync());

  alerts_preferences_init();
  cl_assert(alerts_preferences_get_notification_dismissal_sync());
  // It came from the phone, so it isn't sent back
  cl_assert(!prv_is_dirty("notifDismissalSync"));
}

// Settings changed on the watch are sent to the phone only if stock sends them
void test_settings_blob_db__watch_changes_synced_as_stock(void) {
  alerts_preferences_set_notification_dismissal_sync(true);
  cl_assert(prv_is_dirty("notifDismissalSync"));

  alerts_preferences_set_notification_grouping_range(NotificationGroupingRange_OneWeek);
  alerts_preferences_set_notification_group_by(NotificationGroupBy_Sender);
  alerts_preferences_set_notification_grouping(false);
  cl_assert(!prv_is_dirty("notifGroupingRange"));
  cl_assert(!prv_is_dirty("notifGroupByApp"));
  cl_assert(!prv_is_dirty("notifGrouping"));
}
