/* SPDX-FileCopyrightText: 2026 Core Devices LLC */
/* SPDX-License-Identifier: Apache-2.0 */

//! Filling the shade from notification storage, as the preferences say.

#include <string.h>

#include <pbl/util/string.h>
#include <pbl/util/units.h>

#include <pebble/apps/system/notifications_history.h>
#include <pebble/apps/system/notifications_shade.h>
#include <pebble/services/notifications/alerts_preferences_private.h>
#include <pebble/services/notifications/notification_storage.h>
#include <pebble/services/time.h>
#include <pebble/services/timeline/attribute.h>
#include <pebble/services/timeline/item.h>
#include <pebble/services/timeline/timeline.h>

//! FNV-1a of \a text, from \a basis
static uint32_t prv_hash(const char *text, uint32_t basis) {
  uint32_t hash = basis;
  while (*text) {
    hash = (hash ^ (uint8_t)*text++) * 16777619u;
  }
  return hash ? hash : 1;
}

static const char *prv_trimmed(char *text) {
  string_strip_trailing_whitespace(text, text);
  const char *start = string_strip_leading_whitespace(text);
  return PBL_IS_EMPTY_STRING(start) ? nullptr : start;
}

// Apps and senders hash from bases of their own, so that an app and a sender of the same name
// don't stack together.
#define APP_HASH_BASIS    2166136261u
#define SENDER_HASH_BASIS (2166136261u ^ 0x5e4de7u)

// The key a notification is stacked by when the phone doesn't say: its app, else its sender
// (Android only, as with Group by Sender). Under Group by App that is a notification that names no
// app, as the stock Core app sends them.
static uint32_t prv_fallback_stack_key(const NotificationShade *shade, const TimelineItem *item,
                                       char *app_name, char *sender, char *title) {
  if (shade->group_by_app) {
    const char *app = prv_trimmed(app_name);
    if (app) {
      return prv_hash(app, APP_HASH_BASIS);
    }
  }
  static const Uuid s_android_notifications_source = UUID_NOTIFICATIONS_DATA_SOURCE;
  if (!shade->group_by_sender || (item->header.timestamp < shade->grouping_cutoff) ||
      timeline_item_is_ancs_notif(item) ||
      !uuid_equal(&item->header.parent_id, &s_android_notifications_source)) {
    return 0;
  }
  char *from = sender;
  const bool from_title = PBL_IS_EMPTY_STRING(from);
  if (from_title) {
    // "Conversation: Sender" titles group by the conversation
    from = title;
    char *separator = strstr(from, ": ");
    if (separator && (separator != from) && (separator[2] != '\0')) {
      *separator = '\0';
    }
  }
  const char *key = prv_trimmed(from);
  return key ? prv_hash(key, SENDER_HASH_BASIS) : 0;
}

void notification_shade_add_item(NotificationShade *shade, const TimelineItem *item, char *app_name,
                                 char *sender, char *title) {
  if (notifications_history_is_hidden(&item->header)) {
    return;
  }
  const uint8_t section = attribute_get_uint8(&item->attr_list, AttributeIdNotificationSection, 0);
  uint32_t stack_key = attribute_get_uint32(&item->attr_list, AttributeIdStackId, 0);
  if (stack_key == 0) {
    stack_key = prv_fallback_stack_key(shade, item, app_name, sender, title);
  }
  notification_shade_add(shade, &item->header.id, item->header.timestamp,
                         notification_shade_group_for_section(section), stack_key);
}

typedef struct LoadContext {
  NotificationShade *shade;
  char *app_name;
  char *sender;
  char *title;
} LoadContext;

static bool prv_notif_item_iterator_callback(void *context, const CommonTimelineItemHeader *header,
                                             const TimelineItem *item) {
  LoadContext *load = context;
  if (item) {
    notification_shade_add_item(load->shade, item, load->app_name, load->sender, load->title);
  }
  return true;
}

void notification_shade_init_with_prefs(NotificationShade *shade) {
  // Without grouping, notifications are listed one by one, newest first, as stock does
  const bool grouping = alerts_preferences_get_notification_grouping();
  time_t window = 0;
#ifdef CONFIG_NOTIFICATION_MIRROR
  // The phone stacks what its shade groups and names every app: the rest stack by app. Group by
  // and Range are not offered, and what they hold is left alone for a build without the mirror.
  const bool group_by_app = grouping;
  const bool group_by_sender = false;
  const bool sections = grouping;
#else
  const bool group_by_app = grouping && alerts_preferences_get_notification_group_by_app();
  const NotificationGroupingRange range = alerts_preferences_get_notification_grouping_range();
  // Group by App stacks notifications that name no app by sender, whatever their age: the stock
  // Core app names none on Android. The range is Group by Sender's.
  const bool group_by_sender =
      grouping && (group_by_app || (range != NotificationGroupingRange_Never));
  if (!group_by_app && (range == NotificationGroupingRange_OneDay)) {
    window = PBL_SEC_PER_DAY;
  } else if (!group_by_app && (range == NotificationGroupingRange_OneWeek)) {
    window = 7 * PBL_SEC_PER_DAY;
  }
  // Only a phone mirroring its shade files notifications in sections
  const bool sections = false;
#endif
  const time_t now = pbl_realtime();
  // Stacks are on whenever notifications are grouped by app or sender; the phone's own stacks
  // (AttributeIdStackId) take precedence.
  notification_shade_init(shade, sections, group_by_app || group_by_sender,
                          alerts_preferences_get_notification_collapsed_sections());
  shade->group_by_app = group_by_app;
  shade->group_by_sender = group_by_sender;
  shade->grouping_cutoff = ((window > 0) && (now > window)) ? now - window : 0;
#ifdef CONFIG_NOTIFICATION_MIRROR
  if (grouping && alerts_preferences_get_notification_open_groups()) {
    shade->stacks_start_open = true;
    alerts_preferences_get_notification_closed_stacks(shade->toggled_stacks);
  }
#endif
}

#ifdef CONFIG_NOTIFICATION_MIRROR
_Static_assert(NOTIFICATION_SHADE_MAX_OPEN_STACKS == ALERTS_PREFERENCES_CLOSED_STACKS_MAX,
               "Open Groups keeps the shade's toggled stacks");
#endif

void notification_shade_save_folds(const NotificationShade *shade) {
  alerts_preferences_set_notification_collapsed_sections(shade->collapsed_groups);
#ifdef CONFIG_NOTIFICATION_MIRROR
  if (shade->stacks_start_open) {
    alerts_preferences_set_notification_closed_stacks(shade->toggled_stacks);
  }
#endif
}

void notification_shade_forget_emptied_folds(void) {
#ifdef CONFIG_NOTIFICATION_MIRROR
  NotificationShade shade;
  notification_shade_init_with_prefs(&shade);
  bool remembered = shade.sections && (shade.collapsed_groups != 0);
  for (int i = 0; (i < NOTIFICATION_SHADE_MAX_OPEN_STACKS) && !remembered; i++) {
    remembered = (shade.toggled_stacks[i] != 0);
  }
  if (shade.stacks_start_open && remembered) {
    notification_shade_load_storage(&shade);
    // Out of memory, the shade would miss notifications that still hold a group
    const bool complete = (notification_shade_count(&shade) >= notification_storage_get_count());
    if (complete && notification_shade_forget_emptied(&shade)) {
      notification_shade_save_folds(&shade);
    }
  }
  notification_shade_deinit(&shade);
#endif
}

void notification_shade_load_storage(NotificationShade *shade) {
  char sender[ATTRIBUTE_TITLE_MAX_LEN + 1];
  char title[ATTRIBUTE_TITLE_MAX_LEN + 1];
  char app_name[ATTRIBUTE_TITLE_MAX_LEN + 1];
  Attribute attributes[] = {
    {.id = AttributeIdSender, .cstring = sender},
    {.id = AttributeIdTitle, .cstring = title},
    {.id = AttributeIdAppName, .cstring = app_name},
    {.id = AttributeIdNotificationSection},
    {.id = AttributeIdStackId},
  };
  AttributeList attr_list = {
    .num_attributes = PBL_ARRAY_SIZE(attributes),
    .attributes = attributes,
  };
  LoadContext load = {
    .shade = shade,
    .app_name = app_name,
    .sender = sender,
    .title = title,
  };
  notification_storage_iterate_strings_after(0, &attr_list, sizeof(sender),
                                             prv_notif_item_iterator_callback, &load);
  notification_shade_rebuild(shade);
}
