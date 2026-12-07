/* SPDX-FileCopyrightText: 2024 Google LLC */
/* SPDX-License-Identifier: Apache-2.0 */

#include "content_size.h"
#include "window.h"

#include <pbl/i18n/i18n.h>
#include <pbl/kernel/assert.h>
#include <pbl/kernel/fatal.h>
#include <pbl/util/size.h>
#include <pbl/util/units.h>

#include <pebble/applib/app_malloc.h>
#include <pebble/applib/event_service_client.h>
#include <pebble/applib/ui/action_menu_window_private.h>
#include <pebble/applib/ui/app_window_stack.h>
#include <pebble/applib/ui/option_menu_window.h>
#include <pebble/applib/ui/ui.h>
#include <pebble/apps/system/settings/menu.h>
#include <pebble/apps/system/settings/option_menu.h>
#include <pebble/services/notifications/alerts_preferences_private.h>
#include <pebble/services/notifications/alerts_private.h>
#include <pebble/services/timeline/notification_layout.h>

// Offset between vibe intensity menu item index and vibe intensity enum values
#define INTENSITY_ROW_OFFSET 1

typedef struct {
  SettingsCallbacks callbacks;
  EventServiceInfo battery_connection_event_info;
} SettingsNotificationsData;

enum NotificationsItem {
  NotificationsItemFilter,
  NotificationsItemTextSize,
#if PBL_ROUND
  NotificationsItemWordWrap,
#endif
  NotificationsItemWindowTimeout,
#if PBL_BW && !NOTIFICATION_LAYOUT_BANNER_TITLE
  NotificationsItemDesignStyle,
#endif
  NotificationsItemVibeDelay,
  NotificationsItemBacklight,
  NotificationsItemGrouping,
#ifdef CONFIG_NOTIFICATION_MIRROR
  NotificationsItemOpenGroups,
#else
  NotificationsItemGroupBy,
  NotificationsItemGroupingRange,
#endif
  NotificationsItemStatusBarStyle,
  NotificationsItem_Count,
};

// Filter Alerts
//////////////////////////

#define NUM_ALERT_MODES_IN_LIST 3

// These aren't all of the values of AlertMask, so to add extra ones you have to update both of
// these arrays

static const AlertMask s_alert_mode_values[NUM_ALERT_MODES_IN_LIST] = {
  AlertMaskAllOn,
  AlertMaskPhoneCalls,
  AlertMaskAllOff,
};

static const char *s_alert_mode_labels[NUM_ALERT_MODES_IN_LIST] = {
  pbl_i18n_noop("Allow All Notifications"),
  pbl_i18n_noop("Allow Phone Calls Only"),
  pbl_i18n_noop("Mute All Notifications"),
};

static const char *prv_alert_mask_to_label(AlertMask mask) {
  for (uint32_t i = 0; i < NUM_ALERT_MODES_IN_LIST; i++) {
    if (s_alert_mode_values[i] == mask) {
      return s_alert_mode_labels[i];
    }
  }
  return "???";
}

static void prv_filter_menu_select(OptionMenu *option_menu, int selection, void *context) {
  alerts_set_mask(s_alert_mode_values[selection]);
  app_window_stack_remove(&option_menu->window, true /* animated */);
}

static void prv_filter_menu_push(SettingsNotificationsData *data) {
  AlertMask mask = alerts_get_mask();
  size_t cycle_len = PBL_ARRAY_SIZE(s_alert_mode_values);
  size_t index = 0;
  for (size_t i = 0; i < cycle_len; i++) {
    if (s_alert_mode_values[i] == mask) {
      index = i;
      break;
    }
  }
  const OptionMenuCallbacks callbacks = {
    .select = prv_filter_menu_select,
  };
  /// The option in the Settings app for filtering notifications by type.
  const char *title = pbl_i18n_noop("Filter");
  settings_option_menu_push(title, OptionMenuContentType_DoubleLine, index, &callbacks, cycle_len,
                            true /* icons_enabled */, s_alert_mode_labels, data);
}

// Text Size
////////////////////////

enum {
  NotificationsTextSizeSystem = SettingsContentSizeCount,
  NotificationsTextSizeCount,
};

static const char *s_text_size_names[NotificationsTextSizeCount] = {
  [SettingsContentSize_Small] = pbl_i18n_noop("Smaller"),
  [SettingsContentSize_Default] = pbl_i18n_ctx_noop("TextSize", "Default"),
  [SettingsContentSize_Large] = pbl_i18n_noop("Larger"),
  /// Notification text size option that follows the system Text Size setting
  [NotificationsTextSizeSystem] = pbl_i18n_noop("Same as System"),
};

static int prv_text_size_get_selection_index(void) {
  const PreferredContentSize size = alerts_preferences_get_notification_content_size();
  return (size == NotificationContentSizeSystem) ? NotificationsTextSizeSystem
                                                 : settings_content_size_from_preferred_size(size);
}

static void prv_text_size_menu_select(OptionMenu *option_menu, int selection, void *context) {
  alerts_preferences_set_notification_content_size(
      (selection == NotificationsTextSizeSystem)
          ? NotificationContentSizeSystem
          : settings_content_size_to_preferred_size(selection));
  app_window_stack_remove(&option_menu->window, true /* animated */);
}

static void prv_text_size_menu_push(SettingsNotificationsData *data) {
  const OptionMenuCallbacks callbacks = {
    .select = prv_text_size_menu_select,
  };
  /// The option in the Settings app for choosing the text size of notifications.
  const char *title = pbl_i18n_noop("Text Size");
  settings_option_menu_push(
      title, OptionMenuContentType_SingleLine, prv_text_size_get_selection_index(), &callbacks,
      NotificationsTextSizeCount, true /* icons_enabled */, s_text_size_names, data);
}

// Window Timeout
////////////////////////

// NOTE: Keep the following two arrays in sync and with the same size.
static const uint32_t s_window_timeouts_ms[] = {
  NOTIF_WINDOW_TIMEOUT_MIN,     30 * PBL_MSEC_PER_SEC, 1 * PBL_MSEC_PER_MIN,
  NOTIF_WINDOW_TIMEOUT_DEFAULT, 10 * PBL_MSEC_PER_MIN, NOTIF_WINDOW_TIMEOUT_INFINITE
};

static const char *s_window_timeouts_labels[] = {
  /// 15 Second Notification Window Timeout
  pbl_i18n_noop("15 Seconds"),
  /// 30 Second Notification Window Timeout
  pbl_i18n_noop("30 Seconds"),
  /// 1 Minute Notification Window Timeout
  pbl_i18n_noop("1 Minute"),
  /// 3 Minute Notification Window Timeout
  pbl_i18n_noop("3 Minutes"),
  /// 10 Minute Notification Window Timeout
  pbl_i18n_noop("10 Minutes"),
  /// No Notification Window Timeout
  pbl_i18n_noop("None"),
};

static_assert(PBL_ARRAY_SIZE(s_window_timeouts_ms) == PBL_ARRAY_SIZE(s_window_timeouts_labels), "");

static int prv_window_timeout_get_selection_index(void) {
  const int DEFAULT_IDX = 3;
  // Double check no one has fudged with the order and the fallback/default
  PBL_ASSERTN(s_window_timeouts_ms[DEFAULT_IDX] == NOTIF_WINDOW_TIMEOUT_DEFAULT);

  const uint32_t timeout_ms = alerts_preferences_get_notification_window_timeout_ms();
  for (size_t i = 0; i < PBL_ARRAY_SIZE(s_window_timeouts_ms); i++) {
    if (s_window_timeouts_ms[i] == timeout_ms) {
      return i;
    }
  }
  // Should never happen (only should happen if we remove a timeout and don't migrate the user
  // to a new setting automatically
  return DEFAULT_IDX;
}

static void prv_window_timeout_menu_select(OptionMenu *option_menu, int selection, void *context) {
  alerts_preferences_set_notification_window_timeout_ms(s_window_timeouts_ms[selection]);
  app_window_stack_remove(&option_menu->window, true /* animated */);
}

static void prv_window_timeout_menu_push(SettingsNotificationsData *data) {
  const int index = prv_window_timeout_get_selection_index();
  const OptionMenuCallbacks callbacks = {
    .select = prv_window_timeout_menu_select,
  };
  /// Status bar title for the Notification Window Timeout settings screen
  const char *title = pbl_i18n_noop("Timeout");
  settings_option_menu_push(title, OptionMenuContentType_SingleLine, index, &callbacks,
                            PBL_ARRAY_SIZE(s_window_timeouts_labels), true /* icons_enabled */,
                            s_window_timeouts_labels, data);
}

// Design Style
////////////////////////

#if PBL_BW && !NOTIFICATION_LAYOUT_BANNER_TITLE
static const char *s_design_style_labels[] = {
  /// Standard notification design option (default)
  pbl_i18n_noop("Classic"),
  /// Alternative notification design option
  pbl_i18n_noop("Flat Black"),
};

static int prv_design_style_get_selection_index(void) {
  return alerts_preferences_get_notification_alternative_design() ? 1 : 0;
}

static void prv_design_style_menu_select(OptionMenu *option_menu, int selection, void *context) {
  alerts_preferences_set_notification_alternative_design(selection == 1);
  app_window_stack_remove(&option_menu->window, true /* animated */);
}

static void prv_design_style_menu_push(SettingsNotificationsData *data) {
  const int index = prv_design_style_get_selection_index();
  const OptionMenuCallbacks callbacks = {
    .select = prv_design_style_menu_select,
  };
  /// Status bar title for the Notification Design Style settings screen
  const char *title = pbl_i18n_noop("Banner Style");
  settings_option_menu_push(title, OptionMenuContentType_SingleLine, index, &callbacks,
                            PBL_ARRAY_SIZE(s_design_style_labels), true /* icons_enabled */,
                            s_design_style_labels, data);
}
#endif /* PBL_BW && !NOTIFICATION_LAYOUT_BANNER_TITLE */

// Vibe Delay
////////////////////////

static const char *s_vibe_delay_labels[] = {
  /// Vibrate at the beginning of notification animation (immediate)
  pbl_i18n_noop("Beginning"),
  /// Vibrate at the end of notification animation (delayed)
  pbl_i18n_noop("End"),
};

static int prv_vibe_delay_get_selection_index(void) {
  return alerts_preferences_get_notification_vibe_delay() ? 1 : 0;
}

static void prv_vibe_delay_menu_select(OptionMenu *option_menu, int selection, void *context) {
  alerts_preferences_set_notification_vibe_delay(selection == 1);
  app_window_stack_remove(&option_menu->window, true /* animated */);
}

static void prv_vibe_delay_menu_push(SettingsNotificationsData *data) {
  const int index = prv_vibe_delay_get_selection_index();
  const OptionMenuCallbacks callbacks = {
    .select = prv_vibe_delay_menu_select,
  };
  /// Status bar title for the Notification Vibe Timing settings screen
  const char *title = pbl_i18n_noop("Vibe Timing");
  settings_option_menu_push(title, OptionMenuContentType_SingleLine, index, &callbacks,
                            PBL_ARRAY_SIZE(s_vibe_delay_labels), true /* icons_enabled */,
                            s_vibe_delay_labels, data);
}

// Status Bar Style
////////////////////////

static const char *s_status_bar_style_labels[] = {
  [NotificationStatusBarStyle_Default] = pbl_i18n_ctx_noop("StatusBar", "Default"),
  [NotificationStatusBarStyle_Bold] = pbl_i18n_noop("Bold"),
  [NotificationStatusBarStyle_LargeBold] = pbl_i18n_noop("Big & Bold"),
  [NotificationStatusBarStyle_ExtraLargeBold] = pbl_i18n_noop("Bigger & Bolder"),
  [NotificationStatusBarStyle_Huge] = pbl_i18n_noop("Huge"),
};

static_assert(PBL_ARRAY_SIZE(s_status_bar_style_labels) == NotificationStatusBarStyleCount, "");

static int prv_status_bar_style_get_selection_index(void) {
  const NotificationStatusBarStyle style = alerts_preferences_get_notification_status_bar_style();
  return (style < NotificationStatusBarStyleCount) ? (int)style : 0;
}

static void prv_status_bar_style_menu_select(OptionMenu *option_menu, int selection,
                                             void *context) {
  alerts_preferences_set_notification_status_bar_style((NotificationStatusBarStyle)selection);
  app_window_stack_remove(&option_menu->window, true /* animated */);
}

static void prv_status_bar_style_menu_push(SettingsNotificationsData *data) {
  const int index = prv_status_bar_style_get_selection_index();
  const OptionMenuCallbacks callbacks = {
    .select = prv_status_bar_style_menu_select,
  };
  /// Status bar title for the Notification Status Bar Style settings screen
  const char *title = pbl_i18n_noop("Clock Style");
  settings_option_menu_push(title, OptionMenuContentType_SingleLine, index, &callbacks,
                            PBL_ARRAY_SIZE(s_status_bar_style_labels), true /* icons_enabled */,
                            s_status_bar_style_labels, data);
}

// Group by
////////////////////////

// A phone mirroring its shade stacks notifications itself and names their apps, so there is
// nothing to choose: Group by and Range are left out.
#ifndef CONFIG_NOTIFICATION_MIRROR
// Without the mirror only iOS names the app of each notification: Group by App stacks by app
// there and by sender on Android, so its label says iOS.
static const char *s_group_by_labels[] = {
  /// Stack notifications by the app that posted them, as an iPhone names it. Notifications that
  /// name no app, as Android phones send them, are stacked by sender. Keep it short.
  [NotificationGroupBy_App] = pbl_i18n_noop("App (iOS)"),
  /// Stack notifications by their sender
  [NotificationGroupBy_Sender] = pbl_i18n_noop("Sender"),
};

static_assert(PBL_ARRAY_SIZE(s_group_by_labels) == NotificationGroupByCount, "");

static void prv_group_by_menu_select(OptionMenu *option_menu, int selection, void *context) {
  alerts_preferences_set_notification_group_by((NotificationGroupBy)selection);
  app_window_stack_remove(&option_menu->window, true /* animated */);
}

static void prv_group_by_menu_push(SettingsNotificationsData *data) {
  const OptionMenuCallbacks callbacks = {
    .select = prv_group_by_menu_select,
  };
  /// Title for the screen choosing what notifications are stacked by
  const char *title = pbl_i18n_noop("Group by");
  settings_option_menu_push(title, OptionMenuContentType_SingleLine,
                            alerts_preferences_get_notification_group_by(), &callbacks,
                            PBL_ARRAY_SIZE(s_group_by_labels), true /* icons_enabled */,
                            s_group_by_labels, data);
}

// Range
////////////////////////

// Stock's Group by Sender ranges, Never aside: that is Grouping off
static const char *s_grouping_range_labels[] = {
  /// Group notifications received within one day
  pbl_i18n_noop("1 Day"),
  /// Group notifications received within one week
  pbl_i18n_noop("1 Week"),
  /// Group all notifications
  pbl_i18n_noop("All"),
};

static_assert(PBL_ARRAY_SIZE(s_grouping_range_labels) == NotificationGroupingRangeCount - 1, "");

static int prv_grouping_range_get_selection_index(void) {
  const NotificationGroupingRange range = alerts_preferences_get_notification_grouping_range();
  return (range > NotificationGroupingRange_Never) ? (int)range - 1
                                                   : (int)NotificationGroupingRange_All - 1;
}

static void prv_grouping_range_menu_select(OptionMenu *option_menu, int selection, void *context) {
  alerts_preferences_set_notification_grouping_range(
      (NotificationGroupingRange)(selection + NotificationGroupingRange_OneDay));
  app_window_stack_remove(&option_menu->window, true /* animated */);
}

static void prv_grouping_range_menu_push(SettingsNotificationsData *data) {
  const OptionMenuCallbacks callbacks = {
    .select = prv_grouping_range_menu_select,
  };
  /// Title for the screen choosing how old notifications grouped by sender can be
  const char *title = pbl_i18n_noop("Range");
  settings_option_menu_push(title, OptionMenuContentType_SingleLine,
                            prv_grouping_range_get_selection_index(), &callbacks,
                            PBL_ARRAY_SIZE(s_grouping_range_labels), true /* icons_enabled */,
                            s_grouping_range_labels, data);
}
#endif

// Menu Layer Callbacks
////////////////////////

// Group by and Open Groups only mean something while notifications are grouped, and Range while
// they are grouped by sender, so each is left out otherwise.
static bool prv_item_is_shown(uint16_t item) {
  switch (item) {
#ifdef CONFIG_NOTIFICATION_MIRROR
    case NotificationsItemOpenGroups:
      return alerts_preferences_get_notification_grouping();
#else
    case NotificationsItemGroupBy:
      return alerts_preferences_get_notification_grouping();
    case NotificationsItemGroupingRange:
      return alerts_preferences_get_notification_grouping() &&
             (alerts_preferences_get_notification_group_by() == NotificationGroupBy_Sender);
#endif
    default:
      return true;
  }
}

static uint16_t prv_num_rows_cb(SettingsCallbacks *context) {
  uint16_t rows = 0;
  for (uint16_t item = 0; item < NotificationsItem_Count; item++) {
    rows += prv_item_is_shown(item) ? 1 : 0;
  }
  return rows;
}

static uint16_t prv_item_for_row(uint16_t row) {
  for (uint16_t item = 0; item < NotificationsItem_Count; item++) {
    if (prv_item_is_shown(item) && (row-- == 0)) {
      return item;
    }
  }
  return NotificationsItem_Count;
}

static void prv_draw_row_cb(SettingsCallbacks *context, GContext *ctx, const Layer *cell_layer,
                            uint16_t row, bool selected) {
  SettingsNotificationsData *data = ((SettingsOptionMenuData *)context)->context;
  const char *subtitle = nullptr;
  const char *title = nullptr;

  switch (prv_item_for_row(row)) {
    case NotificationsItemFilter:
      title = pbl_i18n_noop("Filter");
      subtitle = prv_alert_mask_to_label(alerts_get_mask());
      break;
    case NotificationsItemTextSize:
      /// String within Settings->Notifications that describes the text font size
      title = pbl_i18n_noop("Text Size");
      subtitle = s_text_size_names[prv_text_size_get_selection_index()];
      break;
#if PBL_ROUND
    case NotificationsItemWordWrap:
      /// Notification settings item: rewrap the lines of a long message that would clip against
      /// the round display's top or bottom, keeping the lines read in the middle as they are
      title = pbl_i18n_noop("Word Wrap");
      subtitle = alerts_preferences_get_notification_word_wrap() ? pbl_i18n_noop("On")
                                                                 : pbl_i18n_noop("Off");
      break;
#endif
    case NotificationsItemWindowTimeout: {
      /// String within Settings->Notifications that describes the window timeout setting
      title = pbl_i18n_noop("Timeout");
      subtitle = s_window_timeouts_labels[prv_window_timeout_get_selection_index()];
      break;
    }
#if PBL_BW && !NOTIFICATION_LAYOUT_BANNER_TITLE
    case NotificationsItemDesignStyle: {
      /// String within Settings->Notifications that describes the notification design style
      title = pbl_i18n_noop("Banner Style");
      subtitle = s_design_style_labels[prv_design_style_get_selection_index()];
      break;
    }
#endif /* PBL_BW && !NOTIFICATION_LAYOUT_BANNER_TITLE */
    case NotificationsItemVibeDelay: {
      /// String within Settings->Notifications that describes when vibration happens
      title = pbl_i18n_noop("Vibe Timing");
      subtitle = s_vibe_delay_labels[prv_vibe_delay_get_selection_index()];
      break;
    }
    case NotificationsItemBacklight: {
      /// String within Settings->Notifications that describes backlight setting
      title = pbl_i18n_noop("Backlight");
      subtitle = alerts_preferences_get_notification_backlight() ? pbl_i18n_noop("On")
                                                                 : pbl_i18n_noop("Off");
      break;
    }
    case NotificationsItemGrouping: {
      /// Notification settings item for grouping notifications in sections and stacks, or
      /// listing them one by one
      title = pbl_i18n_noop("Grouping");
      subtitle = alerts_preferences_get_notification_grouping() ? pbl_i18n_noop("On")
                                                                : pbl_i18n_noop("Off");
      break;
    }
#ifndef CONFIG_NOTIFICATION_MIRROR
    case NotificationsItemGroupBy: {
      /// Notification settings item for what notifications are stacked by
      title = pbl_i18n_noop("Group by");
      subtitle = s_group_by_labels[alerts_preferences_get_notification_group_by()];
      break;
    }
    case NotificationsItemGroupingRange: {
      /// Notification settings item for how old notifications grouped by sender can be
      title = pbl_i18n_noop("Range");
      subtitle = s_grouping_range_labels[prv_grouping_range_get_selection_index()];
      break;
    }
#else
    case NotificationsItemOpenGroups: {
      /// Notification settings item: open every section and stack of the notification list,
      /// keeping closed the ones closed by hand until they are empty
      title = pbl_i18n_noop("Open Groups");
      subtitle = alerts_preferences_get_notification_open_groups() ? pbl_i18n_noop("On")
                                                                   : pbl_i18n_noop("Off");
      break;
    }
#endif
    case NotificationsItemStatusBarStyle: {
      /// String within Settings->Notifications that selects the notification status bar style
      title = pbl_i18n_noop("Status Bar");
      subtitle = s_status_bar_style_labels[prv_status_bar_style_get_selection_index()];
      break;
    }
    default:
      pbl_panic();
  }

  menu_cell_basic_draw(ctx, cell_layer, pbl_i18n_get(title, data), pbl_i18n_get(subtitle, data),
                       nullptr);
}

static void prv_deinit_cb(SettingsCallbacks *context) {
  SettingsNotificationsData *data = (SettingsNotificationsData *)context;
  pbl_i18n_free_all(data);
  app_free(data);
}

static void prv_select_click_cb(SettingsCallbacks *context, uint16_t row) {
  SettingsNotificationsData *data = (SettingsNotificationsData *)context;

  switch (prv_item_for_row(row)) {
    case NotificationsItemFilter:
      prv_filter_menu_push(data);
      break;
    case NotificationsItemTextSize:
      prv_text_size_menu_push(data);
      break;
#if PBL_ROUND
    case NotificationsItemWordWrap:
      alerts_preferences_set_notification_word_wrap(
          !alerts_preferences_get_notification_word_wrap());
      break;
#endif
    case NotificationsItemWindowTimeout:
      prv_window_timeout_menu_push(data);
      break;
#if PBL_BW && !NOTIFICATION_LAYOUT_BANNER_TITLE
    case NotificationsItemDesignStyle:
      prv_design_style_menu_push(data);
      break;
#endif /* PBL_BW && !NOTIFICATION_LAYOUT_BANNER_TITLE */
    case NotificationsItemVibeDelay:
      prv_vibe_delay_menu_push(data);
      break;
    case NotificationsItemBacklight:
      // Toggle backlight directly without submenu
      alerts_preferences_set_notification_backlight(
          !alerts_preferences_get_notification_backlight());
      break;
    case NotificationsItemGrouping:
      alerts_preferences_set_notification_grouping(!alerts_preferences_get_notification_grouping());
      break;
#ifndef CONFIG_NOTIFICATION_MIRROR
    case NotificationsItemGroupBy:
      prv_group_by_menu_push(data);
      break;
    case NotificationsItemGroupingRange:
      prv_grouping_range_menu_push(data);
      break;
#else
    case NotificationsItemOpenGroups:
      alerts_preferences_set_notification_open_groups(
          !alerts_preferences_get_notification_open_groups());
      break;
#endif
    case NotificationsItemStatusBarStyle:
      prv_status_bar_style_menu_push(data);
      break;
    default:
      pbl_panic();
  }
  settings_menu_reload_data(SettingsMenuItemNotifications);
}

static void prv_settings_notifications_event_handler(PebbleEvent *event, void *context) {
  switch (event->type) {
    case PEBBLE_BATTERY_CONNECTION_EVENT:
      // Redraw the menu so that the Vibration status will be re-rendered.
      settings_menu_mark_dirty(SettingsMenuItemNotifications);
      break;
    default:
      break;
  }
}

static void prv_expand_cb(SettingsCallbacks *context) {
  SettingsNotificationsData *data = (SettingsNotificationsData *)context;

  data->battery_connection_event_info = (EventServiceInfo){
    .type = PEBBLE_BATTERY_CONNECTION_EVENT,
    .handler = prv_settings_notifications_event_handler,
  };
  event_service_client_subscribe(&data->battery_connection_event_info);
}

static void prv_hide_cb(SettingsCallbacks *context) {
  SettingsNotificationsData *data = (SettingsNotificationsData *)context;

  event_service_client_unsubscribe(&data->battery_connection_event_info);
}

static Window *prv_init(void) {
  SettingsNotificationsData *data = app_malloc_check(sizeof(*data));
  *data = (SettingsNotificationsData){};

  data->callbacks = (SettingsCallbacks){
    .deinit = prv_deinit_cb,
    .draw_row = prv_draw_row_cb,
    .select_click = prv_select_click_cb,
    .num_rows = prv_num_rows_cb,
    .expand = prv_expand_cb,
    .hide = prv_hide_cb,
  };

  return settings_window_create(SettingsMenuItemNotifications, &data->callbacks);
}

const SettingsModuleMetadata *settings_notifications_get_info(void) {
  static const SettingsModuleMetadata s_module_info = {
    .name = pbl_i18n_noop("Notifications"),
    .init = prv_init,
  };

  return &s_module_info;
}
