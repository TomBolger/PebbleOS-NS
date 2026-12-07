/* SPDX-FileCopyrightText: 2026 Core Devices LLC */
/* SPDX-License-Identifier: Apache-2.0 */

#include <string.h>

#include <pbl/fs/fs.h>
#include <pbl/settings/settings.h>
#include <pbl/util/size.h>
#include <pbl/util/units.h>

#include <fake_pfs.h>
#include <fake_spi_flash.h>
#include <pbl_test.h>
#include <pebble/services/notifications/alerts_preferences_private.h>
#include <pebble/shell/prefs_private.h>

#define NOTIF_PREFS_FILE_NAME         "/notifpref"
#define NOTIF_PREFS_FILE_LEN          1024
#define PREF_KEY_NOTIF_TEXT_SIZE      "notifTextSize"
#define PREF_KEY_TEXT_STYLE           "textStyle"
#define PREF_KEY_NOTIF_WINDOW_TIMEOUT "notifWindowTimeout"

static void prv_set(const char *file_name, int file_len, const char *key, size_t key_len,
                    const void *val, size_t val_len) {
  struct pbl_settings_file file = {};
  pbl_test_assert_eq(pbl_settings_open(&file, file_name, file_len), 0);
  pbl_test_assert_eq(pbl_settings_set(&file, key, key_len, val, val_len), 0);
  pbl_settings_close(&file);
}

// Shell pref keys are stored with their NUL terminator, notification pref keys without.
static void prv_set_system_text_style(uint8_t style) {
  prv_set(SHELL_PREFS_FILE_NAME, SHELL_PREFS_FILE_LEN, PREF_KEY_TEXT_STYLE,
          sizeof(PREF_KEY_TEXT_STYLE), &style, sizeof(style));
}

static void prv_set_notification_text_size(PreferredContentSize size) {
  prv_set(NOTIF_PREFS_FILE_NAME, NOTIF_PREFS_FILE_LEN, PREF_KEY_NOTIF_TEXT_SIZE,
          strlen(PREF_KEY_NOTIF_TEXT_SIZE), &size, sizeof(size));
}

static bool prv_notification_text_size_stored(void) {
  struct pbl_settings_file file = {};
  pbl_test_assert_eq(pbl_settings_open(&file, NOTIF_PREFS_FILE_NAME, NOTIF_PREFS_FILE_LEN), 0);
  const bool exists =
      pbl_settings_exists(&file, PREF_KEY_NOTIF_TEXT_SIZE, strlen(PREF_KEY_NOTIF_TEXT_SIZE));
  pbl_settings_close(&file);
  return exists;
}

static void prv_format(void) {
  fake_spi_flash_init(0, 0x1000000);
  fake_pfs_mount();
  pbl_fs_format("/");
}

PBL_TEST_SETUP(alerts_preferences) {
  prv_format();
  // Preferences without a stored value keep what they had: put the grouping ones back to their
  // defaults, then drop what that stored
  alerts_preferences_init();
  alerts_preferences_set_notification_grouping(true);
  alerts_preferences_set_notification_grouping_range(NotificationGroupingRange_Never);
  alerts_preferences_set_notification_group_by(NotificationGroupBy_App);
  alerts_preferences_set_notification_word_wrap(false);
#ifdef CONFIG_NOTIFICATION_MIRROR
  alerts_preferences_set_notification_open_groups(false);
#endif
  prv_format();
}

PBL_TEST_TEARDOWN(alerts_preferences) {
}

PBL_TEST(alerts_preferences, text_size_defaults_to_platform) {
  alerts_preferences_init();
  pbl_test_assert_eq(alerts_preferences_get_notification_content_size(),
                     PreferredContentSizeDefault);
  pbl_test_assert(prv_notification_text_size_stored());
}

PBL_TEST(alerts_preferences, text_size_migrates_from_system) {
  prv_set_system_text_style(PreferredContentSizeSmall);
  alerts_preferences_init();
  pbl_test_assert_eq(alerts_preferences_get_notification_content_size(), PreferredContentSizeSmall);
  pbl_test_assert(prv_notification_text_size_stored());

  // The migrated value sticks even when the system Text Size changes afterwards.
  prv_set_system_text_style(PreferredContentSizeLarge);
  alerts_preferences_init();
  pbl_test_assert_eq(alerts_preferences_get_notification_content_size(), PreferredContentSizeSmall);
}

PBL_TEST(alerts_preferences, text_size_keeps_existing_pref) {
  prv_set_system_text_style(PreferredContentSizeSmall);
  prv_set_notification_text_size(NotificationContentSizeSystem);
  alerts_preferences_init();
  pbl_test_assert_eq(alerts_preferences_get_notification_content_size(),
                     NotificationContentSizeSystem);
}

PBL_TEST(alerts_preferences, text_size_ignores_invalid_system_value) {
  prv_set_system_text_style(0xff);
  alerts_preferences_init();
  pbl_test_assert_eq(alerts_preferences_get_notification_content_size(),
                     PreferredContentSizeDefault);
}

static void prv_set_notification_window_timeout(uint32_t timeout_ms) {
  prv_set(NOTIF_PREFS_FILE_NAME, NOTIF_PREFS_FILE_LEN, PREF_KEY_NOTIF_WINDOW_TIMEOUT,
          strlen(PREF_KEY_NOTIF_WINDOW_TIMEOUT), &timeout_ms, sizeof(timeout_ms));
}

PBL_TEST(alerts_preferences, window_timeout_below_minimum) {
  prv_set_notification_window_timeout(0);
  alerts_preferences_init();
  pbl_test_assert_eq(alerts_preferences_get_notification_window_timeout_ms(),
                     NOTIF_WINDOW_TIMEOUT_MIN);
}

PBL_TEST(alerts_preferences, window_timeout_keeps_valid_values) {
  prv_set_notification_window_timeout(30 * PBL_MSEC_PER_SEC);
  alerts_preferences_init();
  pbl_test_assert_eq(alerts_preferences_get_notification_window_timeout_ms(),
                     30 * PBL_MSEC_PER_SEC);

  prv_set_notification_window_timeout(NOTIF_WINDOW_TIMEOUT_INFINITE);
  alerts_preferences_init();
  pbl_test_assert(alerts_preferences_get_notification_window_timeout_ms() ==
                  NOTIF_WINDOW_TIMEOUT_INFINITE);
}

#define PREF_KEY_NOTIF_GROUPING       "notifGrouping"
#define PREF_KEY_NOTIF_GROUP_BY_APP   "notifGroupByApp"
#define PREF_KEY_NOTIF_GROUPING_RANGE "notifGroupingRange"

static void prv_set_group_by_app(bool enable) {
  prv_set(NOTIF_PREFS_FILE_NAME, NOTIF_PREFS_FILE_LEN, PREF_KEY_NOTIF_GROUP_BY_APP,
          strlen(PREF_KEY_NOTIF_GROUP_BY_APP), &enable, sizeof(enable));
}

static void prv_set_grouping(bool enable) {
  prv_set(NOTIF_PREFS_FILE_NAME, NOTIF_PREFS_FILE_LEN, PREF_KEY_NOTIF_GROUPING,
          strlen(PREF_KEY_NOTIF_GROUPING), &enable, sizeof(enable));
}

static void prv_set_grouping_range(NotificationGroupingRange range) {
  prv_set(NOTIF_PREFS_FILE_NAME, NOTIF_PREFS_FILE_LEN, PREF_KEY_NOTIF_GROUPING_RANGE,
          strlen(PREF_KEY_NOTIF_GROUPING_RANGE), &range, sizeof(range));
}

static NotificationGroupingRange prv_stored_grouping_range(void) {
  struct pbl_settings_file file = {};
  pbl_test_assert_eq(pbl_settings_open(&file, NOTIF_PREFS_FILE_NAME, NOTIF_PREFS_FILE_LEN), 0);
  NotificationGroupingRange range = NotificationGroupingRangeCount;
  pbl_test_assert_eq(pbl_settings_get_len(&file, PREF_KEY_NOTIF_GROUPING_RANGE,
                                          strlen(PREF_KEY_NOTIF_GROUPING_RANGE)),
                     sizeof(range));
  pbl_test_assert_eq(pbl_settings_get(&file, PREF_KEY_NOTIF_GROUPING_RANGE,
                                      strlen(PREF_KEY_NOTIF_GROUPING_RANGE), &range, sizeof(range)),
                     0);
  pbl_settings_close(&file);
  return range;
}

PBL_TEST(alerts_preferences, group_by_defaults_to_app) {
  alerts_preferences_init();
  pbl_test_assert(alerts_preferences_get_notification_grouping());
  pbl_test_assert_eq(alerts_preferences_get_notification_group_by(), NotificationGroupBy_App);
  pbl_test_assert(alerts_preferences_get_notification_group_by_app());
  pbl_test_assert_eq(alerts_preferences_get_notification_grouping_range(),
                     NotificationGroupingRange_Never);
}

// Stock's Group by Sender stored values keep their meaning: Never lists notifications one by one,
// a range groups them by sender within it
PBL_TEST(alerts_preferences, stock_grouping_range_never) {
  prv_set_grouping_range(NotificationGroupingRange_Never);
  alerts_preferences_init();
  pbl_test_assert(!alerts_preferences_get_notification_grouping());
  pbl_test_assert_eq(alerts_preferences_get_notification_grouping_range(),
                     NotificationGroupingRange_Never);

  // Turning Grouping on afterwards is kept, and stacks by app
  alerts_preferences_set_notification_grouping(true);
  alerts_preferences_init();
  pbl_test_assert(alerts_preferences_get_notification_grouping());
  pbl_test_assert_eq(alerts_preferences_get_notification_group_by(), NotificationGroupBy_App);
}

PBL_TEST(alerts_preferences, stock_grouping_ranges) {
  const NotificationGroupingRange ranges[] = {
    NotificationGroupingRange_OneDay,
    NotificationGroupingRange_OneWeek,
    NotificationGroupingRange_All,
  };
  for (size_t i = 0; i < PBL_ARRAY_SIZE(ranges); i++) {
    test_alerts_preferences__setup();
    prv_set_grouping_range(ranges[i]);
    alerts_preferences_init();
    pbl_test_assert(alerts_preferences_get_notification_grouping());
    pbl_test_assert_eq(alerts_preferences_get_notification_group_by(), NotificationGroupBy_Sender);
    pbl_test_assert(!alerts_preferences_get_notification_group_by_app());
    pbl_test_assert_eq(alerts_preferences_get_notification_grouping_range(), ranges[i]);
  }
}

// Choosing a range stores it as stock does, under the same key, with the same values
PBL_TEST(alerts_preferences, grouping_range_set) {
  alerts_preferences_init();
  alerts_preferences_set_notification_group_by(NotificationGroupBy_Sender);
  pbl_test_assert_eq(prv_stored_grouping_range(), NotificationGroupingRange_All);

  alerts_preferences_set_notification_grouping_range(NotificationGroupingRange_OneDay);
  pbl_test_assert_eq(prv_stored_grouping_range(), 1);
  alerts_preferences_set_notification_grouping_range(NotificationGroupingRange_OneWeek);
  pbl_test_assert_eq(prv_stored_grouping_range(), 2);
  alerts_preferences_init();
  pbl_test_assert_eq(alerts_preferences_get_notification_group_by(), NotificationGroupBy_Sender);
  pbl_test_assert_eq(alerts_preferences_get_notification_grouping_range(),
                     NotificationGroupingRange_OneWeek);

  // App keeps the range for a later return to Sender
  alerts_preferences_set_notification_group_by(NotificationGroupBy_App);
  alerts_preferences_init();
  pbl_test_assert_eq(prv_stored_grouping_range(), NotificationGroupingRange_OneWeek);
  alerts_preferences_set_notification_group_by(NotificationGroupBy_Sender);
  pbl_test_assert_eq(alerts_preferences_get_notification_grouping_range(),
                     NotificationGroupingRange_OneWeek);
}

// A Group by Sender range chosen before Group by existed keeps grouping by sender
PBL_TEST(alerts_preferences, group_by_keeps_sender_range) {
  prv_set_grouping_range(NotificationGroupingRange_OneWeek);
  alerts_preferences_init();
  pbl_test_assert_eq(alerts_preferences_get_notification_group_by(), NotificationGroupBy_Sender);
  pbl_test_assert_eq(alerts_preferences_get_notification_grouping_range(),
                     NotificationGroupingRange_OneWeek);
}

PBL_TEST(alerts_preferences, group_by_reads_stored_app) {
  prv_set_grouping_range(NotificationGroupingRange_OneDay);
  prv_set_group_by_app(true);
  alerts_preferences_init();
  pbl_test_assert_eq(alerts_preferences_get_notification_group_by(), NotificationGroupBy_App);

  prv_set_group_by_app(false);
  alerts_preferences_init();
  pbl_test_assert_eq(alerts_preferences_get_notification_group_by(), NotificationGroupBy_Sender);
}

PBL_TEST(alerts_preferences, grouping_defaults_to_on) {
  alerts_preferences_init();
  pbl_test_assert(alerts_preferences_get_notification_grouping());
}

PBL_TEST(alerts_preferences, grouping_reads_stored) {
  prv_set_grouping(false);
  alerts_preferences_init();
  pbl_test_assert(!alerts_preferences_get_notification_grouping());

  prv_set_grouping(true);
  alerts_preferences_init();
  pbl_test_assert(alerts_preferences_get_notification_grouping());
}

PBL_TEST(alerts_preferences, grouping_set) {
  alerts_preferences_init();
  alerts_preferences_set_notification_grouping(false);
  alerts_preferences_init();
  pbl_test_assert(!alerts_preferences_get_notification_grouping());
  alerts_preferences_set_notification_grouping(true);
  alerts_preferences_init();
  pbl_test_assert(alerts_preferences_get_notification_grouping());
}

// Group by Off, before Grouping replaced it, stored no app and no sender range
PBL_TEST(alerts_preferences, group_by_off_becomes_grouping_off) {
  prv_set_group_by_app(false);
  prv_set_grouping_range(NotificationGroupingRange_Never);
  alerts_preferences_init();
  pbl_test_assert(!alerts_preferences_get_notification_grouping());
  pbl_test_assert_eq(alerts_preferences_get_notification_group_by(), NotificationGroupBy_App);

  // Once Grouping is stored, it is not migrated again, and stacks by app as Group by says
  prv_set_grouping(true);
  alerts_preferences_init();
  pbl_test_assert(alerts_preferences_get_notification_grouping());
  pbl_test_assert_eq(alerts_preferences_get_notification_group_by(), NotificationGroupBy_App);
  pbl_test_assert(alerts_preferences_get_notification_group_by_app());
}

// A sender range cleared later, as the phone does to stop grouping by sender, stacks by app
PBL_TEST(alerts_preferences, group_by_app_without_sender_range) {
  prv_set_group_by_app(false);
  prv_set_grouping_range(NotificationGroupingRange_OneDay);
  prv_set_grouping(true);
  alerts_preferences_init();
  pbl_test_assert(!alerts_preferences_get_notification_group_by_app());

  prv_set_grouping_range(NotificationGroupingRange_Never);
  alerts_preferences_init();
  pbl_test_assert_eq(alerts_preferences_get_notification_group_by(), NotificationGroupBy_App);
  pbl_test_assert(alerts_preferences_get_notification_group_by_app());
}

PBL_TEST(alerts_preferences, group_by_set) {
  alerts_preferences_init();

  // Sender groups notifications of any age when no range was chosen
  alerts_preferences_set_notification_group_by(NotificationGroupBy_Sender);
  alerts_preferences_init();
  pbl_test_assert_eq(alerts_preferences_get_notification_group_by(), NotificationGroupBy_Sender);
  pbl_test_assert_eq(alerts_preferences_get_notification_grouping_range(),
                     NotificationGroupingRange_All);

  alerts_preferences_set_notification_group_by(NotificationGroupBy_App);
  alerts_preferences_init();
  pbl_test_assert_eq(alerts_preferences_get_notification_group_by(), NotificationGroupBy_App);
}

// App keeps a chosen range, so going back to Sender restores it
PBL_TEST(alerts_preferences, group_by_app_keeps_range) {
  prv_set_grouping_range(NotificationGroupingRange_OneDay);
  alerts_preferences_init();
  alerts_preferences_set_notification_group_by(NotificationGroupBy_App);
  alerts_preferences_set_notification_group_by(NotificationGroupBy_Sender);
  pbl_test_assert_eq(alerts_preferences_get_notification_grouping_range(),
                     NotificationGroupingRange_OneDay);
}

PBL_TEST(alerts_preferences, open_groups_defaults_to_off) {
#ifdef CONFIG_NOTIFICATION_MIRROR
  alerts_preferences_init();
  pbl_test_assert(!alerts_preferences_get_notification_open_groups());
  pbl_test_assert_eq(alerts_preferences_get_notification_collapsed_sections(),
                     ALERTS_PREFERENCES_DEFAULT_COLLAPSED_SECTIONS);
#endif
}

// Turned on, every section and stack starts open; off again, Silent starts closed again
PBL_TEST(alerts_preferences, open_groups_set_starts_folds_over) {
#ifdef CONFIG_NOTIFICATION_MIRROR
  alerts_preferences_init();
  const uint32_t closed[ALERTS_PREFERENCES_CLOSED_STACKS_MAX] = {7, 9};
  alerts_preferences_set_notification_closed_stacks(closed);
  alerts_preferences_set_notification_open_groups(true);
  pbl_test_assert(alerts_preferences_get_notification_open_groups());
  pbl_test_assert_eq(alerts_preferences_get_notification_collapsed_sections(), 0);
  uint32_t stacks[ALERTS_PREFERENCES_CLOSED_STACKS_MAX];
  alerts_preferences_get_notification_closed_stacks(stacks);
  for (int i = 0; i < ALERTS_PREFERENCES_CLOSED_STACKS_MAX; i++) {
    pbl_test_assert_eq(stacks[i], 0);
  }

  alerts_preferences_set_notification_closed_stacks(closed);
  alerts_preferences_get_notification_closed_stacks(stacks);
  pbl_test_assert_eq(stacks[0], 7);
  pbl_test_assert_eq(stacks[1], 9);

  alerts_preferences_set_notification_open_groups(false);
  pbl_test_assert_eq(alerts_preferences_get_notification_collapsed_sections(),
                     ALERTS_PREFERENCES_DEFAULT_COLLAPSED_SECTIONS);
  alerts_preferences_get_notification_closed_stacks(stacks);
  pbl_test_assert_eq(stacks[0], 0);
#endif
}

// Notifications don't outlive a reboot, so neither do the sections closed by hand
PBL_TEST(alerts_preferences, open_groups_boot_forgets_closed_sections) {
#ifdef CONFIG_NOTIFICATION_MIRROR
  alerts_preferences_init();
  alerts_preferences_set_notification_open_groups(true);
  alerts_preferences_set_notification_collapsed_sections(1 << 1);
  alerts_preferences_init();
  pbl_test_assert(alerts_preferences_get_notification_open_groups());
  pbl_test_assert_eq(alerts_preferences_get_notification_collapsed_sections(), 0);

  // Every notification cleared (BlobDB clear): forgotten too
  alerts_preferences_set_notification_collapsed_sections(1 << 1);
  const uint32_t closed[ALERTS_PREFERENCES_CLOSED_STACKS_MAX] = {7};
  alerts_preferences_set_notification_closed_stacks(closed);
  alerts_preferences_forget_notification_folds();
  pbl_test_assert_eq(alerts_preferences_get_notification_collapsed_sections(), 0);
  uint32_t stacks[ALERTS_PREFERENCES_CLOSED_STACKS_MAX];
  alerts_preferences_get_notification_closed_stacks(stacks);
  pbl_test_assert_eq(stacks[0], 0);

  // Off, closed sections are kept as before
  alerts_preferences_set_notification_open_groups(false);
  alerts_preferences_set_notification_collapsed_sections(1 << 1);
  alerts_preferences_forget_notification_folds();
  alerts_preferences_init();
  pbl_test_assert_eq(alerts_preferences_get_notification_collapsed_sections(), 1 << 1);
#endif
}

PBL_TEST(alerts_preferences, word_wrap_off_until_set) {
  alerts_preferences_init();
  pbl_test_assert(!alerts_preferences_get_notification_word_wrap());

  alerts_preferences_set_notification_word_wrap(true);
  alerts_preferences_init();
  pbl_test_assert(alerts_preferences_get_notification_word_wrap());

  alerts_preferences_set_notification_word_wrap(false);
  alerts_preferences_init();
  pbl_test_assert(!alerts_preferences_get_notification_word_wrap());
}
