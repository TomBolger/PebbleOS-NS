/* SPDX-FileCopyrightText: 2026 Core Devices LLC */
/* SPDX-License-Identifier: Apache-2.0 */

//! Built with and without CONFIG_NOTIFICATION_MIRROR.

#include <string.h>

#include <fake_pbl_malloc.h>
#include <pbl_test.h>
#include <pebble/apps/system/notifications_shade.h>
#include <pebble/services/notifications/alerts_preferences_private.h>
#include <pebble/services/timeline/attribute.h>
#include <pebble/services/timeline/timeline.h>

static NotificationShade s_shade;

// Preferences: Grouping on unless a test turns it off, Group by App, Silent closed
static bool s_grouping;
static bool s_group_by_app;
static NotificationGroupingRange s_grouping_range;

bool alerts_preferences_get_notification_grouping(void) {
  return s_grouping;
}

bool alerts_preferences_get_notification_group_by_app(void) {
  return s_group_by_app;
}

static uint8_t s_collapsed_sections;

uint8_t alerts_preferences_get_notification_collapsed_sections(void) {
  return s_collapsed_sections;
}

void alerts_preferences_set_notification_collapsed_sections(uint8_t sections) {
  s_collapsed_sections = sections;
}

#ifdef CONFIG_NOTIFICATION_MIRROR
static bool s_open_groups;
static uint32_t s_closed_stacks[ALERTS_PREFERENCES_CLOSED_STACKS_MAX];

bool alerts_preferences_get_notification_open_groups(void) {
  return s_open_groups;
}

void alerts_preferences_get_notification_closed_stacks(
    uint32_t keys[ALERTS_PREFERENCES_CLOSED_STACKS_MAX]) {
  memcpy(keys, s_closed_stacks, sizeof(s_closed_stacks));
}

void alerts_preferences_set_notification_closed_stacks(
    const uint32_t keys[ALERTS_PREFERENCES_CLOSED_STACKS_MAX]) {
  memcpy(s_closed_stacks, keys, sizeof(s_closed_stacks));
}
#endif

NotificationGroupingRange alerts_preferences_get_notification_grouping_range(void) {
  return s_grouping_range;
}

// Stored notifications: id, section attribute and stack id, iterated as storage does
typedef struct {
  uint8_t id;
  uint8_t section;
  uint32_t stack_id;
} StoredNotification;
static StoredNotification s_stored[8];
static uint16_t s_num_stored;

void notification_storage_iterate_strings_after(
    time_t item_cutoff, AttributeList *attr_list, size_t buffer_size,
    bool (*iter_callback)(void *data, const CommonTimelineItemHeader *header,
                          const TimelineItem *item),
    void *data) {
  for (uint16_t i = 0; i < s_num_stored; i++) {
    for (uint16_t a = 0; a < attr_list->num_attributes; a++) {
      Attribute *attribute = &attr_list->attributes[a];
      if (attribute->id == AttributeIdNotificationSection) {
        attribute->uint8 = s_stored[i].section;
      } else if (attribute->id == AttributeIdStackId) {
        attribute->uint32 = s_stored[i].stack_id;
      } else {
        attribute->cstring[0] = '\0';
      }
    }
    const TimelineItem item = {
      .header =
          {
            .id = UuidMake(s_stored[i].id, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0),
            .parent_id = UUID_NOTIFICATIONS_DATA_SOURCE,
            .timestamp = 100 + s_stored[i].id,
            .type = TimelineItemTypeNotification,
          },
      .attr_list = *attr_list,
    };
    iter_callback(data, &item.header, &item);
  }
}

uint16_t notification_storage_get_count(void) {
  return s_num_stored;
}

//! Adds an Android notification as the phone sends it, from \a from: section and stack id only
//! when given.
static void prv_add_from(uint8_t id, time_t timestamp, const char *app, const char *from,
                         int section) {
  Attribute attributes[1];
  AttributeList attr_list = {.attributes = attributes};
  if (section >= 0) {
    attributes[attr_list.num_attributes++] = (Attribute){
      .id = AttributeIdNotificationSection,
      .uint8 = (uint8_t)section,
    };
  }
  const TimelineItem item = {
    .header =
        {
          .id = UuidMake(id, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0),
          .parent_id = UUID_NOTIFICATIONS_DATA_SOURCE,
          .timestamp = timestamp,
          .type = TimelineItemTypeNotification,
        },
    .attr_list = attr_list,
  };
  char app_name[ATTRIBUTE_TITLE_MAX_LEN + 1];
  char sender[ATTRIBUTE_TITLE_MAX_LEN + 1] = "";
  char title[ATTRIBUTE_TITLE_MAX_LEN + 1] = "Title";
  strncpy(app_name, app, sizeof(app_name) - 1);
  app_name[sizeof(app_name) - 1] = '\0';
  strncpy(sender, from, sizeof(sender) - 1);
  notification_shade_add_item(&s_shade, &item, app_name, sender, title);
}

static void prv_add(uint8_t id, time_t timestamp, const char *app, int section) {
  prv_add_from(id, timestamp, app, "", section);
}

static void prv_assert_row(uint16_t index, NotificationShadeRowKind kind, uint8_t group,
                           uint16_t count) {
  const NotificationShadeRow *row = notification_shade_row(&s_shade, index);
  pbl_test_assert(row);
  pbl_test_assert_eq(row->kind, kind);
  pbl_test_assert_eq(row->group, group);
  pbl_test_assert_eq(row->count, count);
}

static uint8_t prv_row_item_id(uint16_t index) {
  const NotificationShadeRow *row = notification_shade_row(&s_shade, index);
  pbl_test_assert(row);
  return notification_shade_item(&s_shade, row->item)->id.byte0;
}

PBL_TEST_SETUP(notifications_shade_storage) {
  fake_pbl_malloc_clear_tracking();
  s_grouping = true;
  s_group_by_app = true;
  s_grouping_range = NotificationGroupingRange_Never;
  s_collapsed_sections = NOTIFICATION_SHADE_DEFAULT_COLLAPSED;
  s_num_stored = 0;
#ifdef CONFIG_NOTIFICATION_MIRROR
  s_open_groups = false;
  memset(s_closed_stacks, 0, sizeof(s_closed_stacks));
#endif
  notification_shade_init_with_prefs(&s_shade);
}

PBL_TEST_TEARDOWN(notifications_shade_storage) {
  notification_shade_deinit(&s_shade);
  fake_pbl_malloc_check_net_allocs();
}

//! Notifications as the stock Core app sends them: no section, no stack id. They stack by app.
PBL_TEST(notifications_shade_storage, without_sections_stack_by_app) {
  prv_add(1, 100, "WhatsApp", -1);
  prv_add(2, 200, "Gmail", -1);
  prv_add(3, 300, "WhatsApp", -1);
  notification_shade_rebuild(&s_shade);

  uint16_t row = 0;
#ifdef CONFIG_NOTIFICATION_MIRROR
  prv_assert_row(row++, NotificationShadeRowHeader, NotificationShadeGroupNotifications, 3);
#endif
  prv_assert_row(row, NotificationShadeRowStack, NotificationShadeGroupNotifications, 2);
  pbl_test_assert_eq(prv_row_item_id(row++), 3);
  prv_assert_row(row, NotificationShadeRowItem, NotificationShadeGroupNotifications, 1);
  pbl_test_assert_eq(prv_row_item_id(row++), 2);
  pbl_test_assert_eq(notification_shade_row_count(&s_shade), row);

  // Paged through newest first, the stack kept together
  pbl_test_assert_eq(notification_shade_count(&s_shade), 3);
  pbl_test_assert_eq(notification_shade_item(&s_shade, 0)->id.byte0, 3);
  pbl_test_assert_eq(notification_shade_item(&s_shade, 1)->id.byte0, 1);
  pbl_test_assert_eq(notification_shade_item(&s_shade, 2)->id.byte0, 2);
}

//! A phone mirroring its shade has no Group by: notifications it doesn't stack stack by app
//! whatever Group by and Range were left at.
PBL_TEST(notifications_shade_storage, mirror_stacks_by_app_whatever_group_by_holds) {
  notification_shade_deinit(&s_shade);
  s_group_by_app = false;
  s_grouping_range = NotificationGroupingRange_All;
  notification_shade_init_with_prefs(&s_shade);
  prv_add(1, 100, "WhatsApp", -1);
  prv_add(2, 200, "WhatsApp", -1);
  notification_shade_rebuild(&s_shade);

#ifdef CONFIG_NOTIFICATION_MIRROR
  pbl_test_assert(s_shade.group_by_app);
  pbl_test_assert(!s_shade.group_by_sender);
  prv_assert_row(1, NotificationShadeRowStack, NotificationShadeGroupNotifications, 2);
  pbl_test_assert_eq(notification_shade_row_count(&s_shade), 2);
#else
  // Group by Sender, as stock does
  pbl_test_assert(!s_shade.group_by_app);
  pbl_test_assert(s_shade.group_by_sender);
#endif
}

//! Without an app name, as the stock Core app sends them, Group by App stacks by sender. A phone
//! mirroring its shade names every app: there is nothing to stack them by.
PBL_TEST(notifications_shade_storage, without_app_name_stack_by_sender) {
  prv_add_from(1, 100, "", "Anna", -1);
  prv_add_from(2, 200, " ", "Bob", -1);
  prv_add_from(3, 300, "", "Anna", -1);
  notification_shade_rebuild(&s_shade);

  uint16_t row = 0;
#ifdef CONFIG_NOTIFICATION_MIRROR
  row++;
  const uint8_t one_by_one[] = {3, 2, 1};
  for (unsigned i = 0; i < 3; i++) {
    prv_assert_row(row, NotificationShadeRowItem, NotificationShadeGroupNotifications, 1);
    pbl_test_assert_eq(prv_row_item_id(row++), one_by_one[i]);
  }
#else
  prv_assert_row(row, NotificationShadeRowStack, NotificationShadeGroupNotifications, 2);
  pbl_test_assert_eq(prv_row_item_id(row++), 3);
  prv_assert_row(row, NotificationShadeRowItem, NotificationShadeGroupNotifications, 1);
  pbl_test_assert_eq(prv_row_item_id(row++), 2);
#endif
  pbl_test_assert_eq(notification_shade_row_count(&s_shade), row);
}

//! Under Group by App, an app and a sender of the same name are not stacked together.
PBL_TEST(notifications_shade_storage, app_and_sender_stacks_apart) {
  prv_add_from(1, 100, "Anna", "", -1);
  prv_add_from(2, 200, "", "Anna", -1);
  notification_shade_rebuild(&s_shade);

  uint16_t row = 0;
#ifdef CONFIG_NOTIFICATION_MIRROR
  row++;
#endif
  prv_assert_row(row++, NotificationShadeRowItem, NotificationShadeGroupNotifications, 1);
  prv_assert_row(row++, NotificationShadeRowItem, NotificationShadeGroupNotifications, 1);
  pbl_test_assert_eq(notification_shade_row_count(&s_shade), row);
}

//! Sections are listed only for a phone that mirrors its shade.
PBL_TEST(notifications_shade_storage, sections_only_when_mirroring) {
  prv_add(1, 100, "Telegram", 1 /* conversation */);
  prv_add(2, 200, "Shop", 2 | (2 << 2) /* promotions */);
  notification_shade_rebuild(&s_shade);

#ifdef CONFIG_NOTIFICATION_MIRROR
  // Conversations, then Silent closed with Promotions in it
  pbl_test_assert_eq(notification_shade_row_count(&s_shade), 3);
  prv_assert_row(0, NotificationShadeRowHeader, NotificationShadeGroupConversations, 1);
  prv_assert_row(1, NotificationShadeRowItem, NotificationShadeGroupConversations, 1);
  prv_assert_row(2, NotificationShadeRowHeader, NotificationShadeGroupSilent, 1);
#else
  // Newest first, every one shown
  pbl_test_assert_eq(notification_shade_row_count(&s_shade), 2);
  pbl_test_assert_eq(prv_row_item_id(0), 2);
  pbl_test_assert_eq(prv_row_item_id(1), 1);
#endif
}

//! With Grouping off the list is flat, newest first, one row each: no sections, no stacks.
PBL_TEST(notifications_shade_storage, grouping_off_lists_flat) {
  notification_shade_deinit(&s_shade);
  s_grouping = false;
  notification_shade_init_with_prefs(&s_shade);

  prv_add(1, 100, "WhatsApp", 1 /* conversation */);
  prv_add(2, 200, "Gmail", -1);
  prv_add(3, 300, "WhatsApp", 1);
  prv_add(4, 400, "Shop", 2 | (2 << 2) /* promotions */);
  notification_shade_rebuild(&s_shade);

  pbl_test_assert_eq(notification_shade_row_count(&s_shade), 4);
  const uint8_t newest_first[] = {4, 3, 2, 1};
  for (uint16_t row = 0; row < 4; row++) {
    prv_assert_row(row, NotificationShadeRowItem, NotificationShadeGroupNotifications, 1);
    pbl_test_assert_eq(prv_row_item_id(row), newest_first[row]);
  }
}

#ifdef CONFIG_NOTIFICATION_MIRROR
static void prv_store(uint8_t id, uint8_t section, uint32_t stack_id) {
  s_stored[s_num_stored++] =
      (StoredNotification){.id = id, .section = section, .stack_id = stack_id};
}
#endif

//! Open Groups: the list opens with every section and stack open but those closed by hand.
PBL_TEST(notifications_shade_storage, open_groups_start_open) {
#ifdef CONFIG_NOTIFICATION_MIRROR
  notification_shade_deinit(&s_shade);
  s_open_groups = true;
  s_collapsed_sections = 0;
  s_closed_stacks[0] = 0xBB;
  notification_shade_init_with_prefs(&s_shade);
  pbl_test_assert(s_shade.stacks_start_open);

  prv_store(1, 0, 0xAA);
  prv_store(2, 0, 0xAA);
  prv_store(3, 2, 0xBB);
  prv_store(4, 2, 0xBB);
  notification_shade_load_storage(&s_shade);

  // Notifications open, its stack open; Silent open, its stack closed by hand
  prv_assert_row(0, NotificationShadeRowHeader, NotificationShadeGroupNotifications, 2);
  pbl_test_assert(notification_shade_row(&s_shade, 0)->expanded);
  prv_assert_row(1, NotificationShadeRowStack, NotificationShadeGroupNotifications, 2);
  pbl_test_assert(notification_shade_row(&s_shade, 1)->expanded);
  prv_assert_row(4, NotificationShadeRowHeader, NotificationShadeGroupSilent, 2);
  pbl_test_assert(notification_shade_row(&s_shade, 4)->expanded);
  prv_assert_row(5, NotificationShadeRowStack, NotificationShadeGroupSilent, 2);
  pbl_test_assert(!notification_shade_row(&s_shade, 5)->expanded);
  pbl_test_assert_eq(notification_shade_row_count(&s_shade), 6);

  // Closing the first stack is kept for the next time the list opens
  pbl_test_assert(notification_shade_toggle_row(&s_shade, 1));
  notification_shade_save_folds(&s_shade);
  pbl_test_assert_eq(s_closed_stacks[0], 0xBB);
  pbl_test_assert_eq(s_closed_stacks[1], 0xAA);
#endif
}

//! Without Grouping there is nothing to open: Open Groups changes nothing.
PBL_TEST(notifications_shade_storage, open_groups_needs_grouping) {
#ifdef CONFIG_NOTIFICATION_MIRROR
  notification_shade_deinit(&s_shade);
  s_open_groups = true;
  s_grouping = false;
  s_closed_stacks[0] = 0xBB;
  notification_shade_init_with_prefs(&s_shade);
  pbl_test_assert(!s_shade.stacks_start_open);
  pbl_test_assert_eq(s_shade.toggled_stacks[0], 0);
#endif
}

//! Removed while the list is closed: what no stored notification is in any more is forgotten.
PBL_TEST(notifications_shade_storage, forget_emptied_folds) {
#ifdef CONFIG_NOTIFICATION_MIRROR
  s_open_groups = true;
  s_collapsed_sections =
      (1 << NotificationShadeGroupConversations) | (1 << NotificationShadeGroupSilent);
  s_closed_stacks[0] = 0xAA;
  s_closed_stacks[1] = 0xBB;
  prv_store(1, 1 /* conversation */, 0xAA);
  prv_store(2, 0, 0xCC);

  notification_shade_forget_emptied_folds();
  pbl_test_assert_eq(s_collapsed_sections, 1 << NotificationShadeGroupConversations);
  pbl_test_assert_eq(s_closed_stacks[0], 0xAA);
  pbl_test_assert_eq(s_closed_stacks[1], 0);

  s_num_stored = 0;
  notification_shade_forget_emptied_folds();
  pbl_test_assert_eq(s_collapsed_sections, 0);
  pbl_test_assert_eq(s_closed_stacks[0], 0);
#endif
}

//! Off, nothing is forgotten (and storage isn't even read).
PBL_TEST(notifications_shade_storage, forget_emptied_folds_off) {
#ifdef CONFIG_NOTIFICATION_MIRROR
  s_collapsed_sections = NOTIFICATION_SHADE_DEFAULT_COLLAPSED;
  notification_shade_forget_emptied_folds();
  pbl_test_assert_eq(s_collapsed_sections, NOTIFICATION_SHADE_DEFAULT_COLLAPSED);
#endif
}
