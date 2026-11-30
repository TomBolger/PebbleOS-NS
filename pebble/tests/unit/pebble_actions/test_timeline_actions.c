/* SPDX-FileCopyrightText: 2024 Google LLC */
/* SPDX-License-Identifier: Apache-2.0 */

#include <errno.h>

#include <pbl/pp/send.h>

#include <pbl_keyboard.h>
#include <pbl_test.h>
#include <pebble/applib/touch_service.h>
#include <pebble/services/timeline/timeline_actions.h>

// Test Data
///////////////////////////////////////////////////////////
#include "test_data.h"

static TimelineItemAction s_reply_action = {
  .id = 0,
  .type = TimelineItemActionTypeResponse,
  .attr_list = (AttributeList){
    .num_attributes = 1, .attributes = (Attribute[1]){{.id = AttributeIdTitle, .cstring = "Reply"}}
  }
};

// Stubs
///////////////////////////////////////////////////////////
#include "stubs_common.h"

#include <fake_sys_work.h>

// Externs
///////////////////////////////////////////////////////////

typedef struct ActionResultData ActionResultData;
extern ActionResultData *prv_invoke_action(ActionMenu *action_menu,
                                           const TimelineItemAction *action,
                                           const TimelineItem *pin, const char *label);
extern void prv_start_keyboard_reply(ActionMenu *action_menu, const ActionMenuItem *item,
                                     void *context);

// Fakes / Helpers
///////////////////////////////////////////////////////////
static const uint8_t *s_expected_send_data = nullptr;
static bool s_sent_action = false;
static size_t s_sent_length = 0;
static bool s_window_state_supported = false;
static int s_send_count;

#define MAX_LAUNCHER_CALLBACKS 4
static struct {
  void (*callback)(void *data);
  void *data;
} s_launcher_callbacks[MAX_LAUNCHER_CALLBACKS];
static int s_num_launcher_callbacks;

void launcher_task_add_callback(void (*callback)(void *data), void *data) {
  pbl_test_assert(s_num_launcher_callbacks < MAX_LAUNCHER_CALLBACKS);
  s_launcher_callbacks[s_num_launcher_callbacks].callback = callback;
  s_launcher_callbacks[s_num_launcher_callbacks].data = data;
  s_num_launcher_callbacks++;
}

static void prv_run_launcher_callback(void) {
  pbl_test_assert(s_num_launcher_callbacks > 0);
  void (*callback)(void *data) = s_launcher_callbacks[0].callback;
  void *data = s_launcher_callbacks[0].data;
  s_num_launcher_callbacks--;
  memmove(&s_launcher_callbacks[0], &s_launcher_callbacks[1],
          s_num_launcher_callbacks * sizeof(s_launcher_callbacks[0]));
  callback(data);
}

static TimelineItemAction s_dismiss_action = {
  .id = 1,
  .type = TimelineItemActionTypeDismiss,
};

// Stored notifications are numbered by the first byte of their id, from 1
#define MAX_STORED 4
static int s_num_stored;
static uint8_t s_stored_status[MAX_STORED + 1];
static bool s_stored_removed[MAX_STORED + 1];
static int s_removed_events;

static void prv_store(uint8_t status) {
  pbl_test_assert(s_num_stored < MAX_STORED);
  s_stored_status[++s_num_stored] = status;
}

bool notification_storage_get(const Uuid *id, TimelineItem *item_out) {
  *item_out = (TimelineItem){
    .header =
        {
          .id = *id,
          .parent_id = UUID_NOTIFICATIONS_DATA_SOURCE,
          .type = TimelineItemTypeNotification,
          .status = (id->byte0 <= MAX_STORED) ? s_stored_status[id->byte0] : 0,
        },
    .action_group = {.num_actions = 1, .actions = &s_dismiss_action},
  };
  return true;
}

void notification_storage_iterate(bool (*iter_callback)(void *data,
                                                        SerializedTimelineItemHeader *header),
                                  void *data) {
  for (int i = 1; i <= s_num_stored; i++) {
    SerializedTimelineItemHeader header = {
      .common = {.id = {.byte0 = i}, .status = s_stored_status[i]},
    };
    if (!s_stored_removed[i] && !iter_callback(data, &header)) {
      return;
    }
  }
}

void notification_storage_remove(const Uuid *id) {
  pbl_test_assert(id->byte0 >= 1 && id->byte0 <= s_num_stored);
  s_stored_removed[id->byte0] = true;
}

void notifications_handle_notification_removed(Uuid *id) {
  s_removed_events++;
}

bool pbl_pp_session_has_capability(const struct pbl_pp_session *session,
                                   enum pbl_pp_capability capability) {
  return s_window_state_supported && capability == PBL_PP_CAP_NOTIFICATION_WINDOW_STATE;
}

int pbl_pp_send(struct pbl_pp_session *session, uint16_t endpoint_id, const uint8_t *data,
                size_t length, uint32_t timeout_ms) {
  s_send_count++;
  if (s_expected_send_data == nullptr) {
    return -EAGAIN;
  }

  if (endpoint_id != PBL_PP_ENDPOINT_TIMELINE_ACTION) {
    return -EAGAIN;
  }

  pbl_test_assert_mem_eq(s_expected_send_data, data, length);
  s_sent_action = true;
  s_sent_length = length;
  return 0;
}

// The one action menu a test opens, and the keyboard window it shows
static ActionMenu s_menu;
static ActionMenuConfig s_menu_config;
static bool s_menu_open;
static int s_menu_unfreezes;
static KeyboardConfig s_keyboard_config;
static Layer s_keyboard_layer;
static bool s_keyboard_open;
static Window *s_keyboard_window;
static WindowHandlers s_keyboard_window_handlers;

ActionMenu *action_menu_open(WindowStack *window_stack, ActionMenuConfig *config) {
  pbl_test_assert(!s_menu_open);
  s_menu_config = *config;
  s_menu_open = true;
  return &s_menu;
}

void *action_menu_get_context(ActionMenu *action_menu) {
  pbl_test_assert(action_menu == &s_menu && s_menu_open);
  return s_menu_config.context;
}

void action_menu_freeze(ActionMenu *action_menu) {
  pbl_test_assert(action_menu == &s_menu && s_menu_open);
}

void action_menu_unfreeze(ActionMenu *action_menu) {
  pbl_test_assert(action_menu == &s_menu && s_menu_open);
  s_menu_unfreezes++;
}

void action_menu_close(ActionMenu *action_menu, bool animated) {
  pbl_test_assert(action_menu == &s_menu && s_menu_open);
  s_menu_open = false;
  s_menu_config.did_close(action_menu, nullptr, s_menu_config.context);
}

bool keyboard_is_supported(void) {
  return true;
}

KeyboardLayer *keyboard_layer_create(GRect window_bounds, KeyboardLayerStyle style,
                                     const KeyboardConfig *config) {
  pbl_test_assert(!s_keyboard_open);
  pbl_test_assert_eq(style, KeyboardLayerStyleFull);
  s_keyboard_config = *config;
  s_keyboard_open = true;
  return (KeyboardLayer *)&s_keyboard_config;
}

void keyboard_layer_destroy(KeyboardLayer *keyboard) {
  pbl_test_assert(keyboard == (KeyboardLayer *)&s_keyboard_config && s_keyboard_open);
  s_keyboard_open = false;
}

Layer *keyboard_layer_get_layer(KeyboardLayer *keyboard) {
  return &s_keyboard_layer;
}

bool keyboard_layer_handle_touch(KeyboardLayer *keyboard, const TouchEvent *event) {
  return true;
}

void keyboard_layer_cancel_touch(KeyboardLayer *keyboard) {
}

void keyboard_layer_click_config(KeyboardLayer *keyboard) {
}

void touch_service_subscribe(TouchServiceHandler handler, void *context) {
}

void touch_service_unsubscribe(void) {
}

void window_init(Window *window, const char *debug_name) {
  *window = (Window){};
}

void window_set_user_data(Window *window, void *data) {
  window->user_data = data;
}

void *window_get_user_data(const Window *window) {
  return window->user_data;
}

void window_set_window_handlers(Window *window, const WindowHandlers *handlers) {
  s_keyboard_window_handlers = *handlers;
}

void window_set_touch_bridge_disabled(Window *window, bool disabled) {
}

void window_set_click_config_provider_with_context(Window *window,
                                                   ClickConfigProvider click_config_provider,
                                                   void *context) {
}

void window_stack_push(WindowStack *window_stack, Window *window, bool animated) {
  s_keyboard_window = window;
}

Window *window_stack_get_top_window(WindowStack *window_stack) {
  return s_keyboard_window;
}

//! The keyboard's window goes, as it does on Back or once the reply is sent
bool window_stack_remove(Window *window, bool animated) {
  if (!window || window != s_keyboard_window) {
    return false;
  }
  s_keyboard_window = nullptr;
  s_keyboard_window_handlers.unload(window);
  return true;
}

// Setup
/////////////////////////
PBL_TEST_SETUP(timeline_actions) {
  s_menu_open = false;
  s_menu_unfreezes = 0;
  s_keyboard_config = (KeyboardConfig){};
  s_keyboard_open = false;
  s_keyboard_window = nullptr;
  s_expected_send_data = nullptr;
  s_sent_action = false;
  s_sent_length = 0;
  s_window_state_supported = false;
  s_send_count = 0;
  s_num_launcher_callbacks = 0;
  s_num_stored = 0;
  memset(s_stored_status, 0, sizeof(s_stored_status));
  memset(s_stored_removed, 0, sizeof(s_stored_removed));
  s_removed_events = 0;
  s_phone_disconnected = false;
}

PBL_TEST_TEARDOWN(timeline_actions) {
  fake_sys_work_callbacks_cleanup();
}

// Tests
///////////////////////////

// Tests a regular response to a notification
PBL_TEST(timeline_actions, response) {
  const TimelineItem item = {
    .attr_list =
        (AttributeList){
          .num_attributes = 5,
          .attributes =
              (Attribute[5]){
                {.id = AttributeIdTitle, .cstring = "Ian Graham"},
                {.id = AttributeIdBody, .cstring = "this is a test notification"},
                {.id = AttributeIdIconTiny, .uint32 = TIMELINE_RESOURCE_GENERIC_SMS},
                {.id = AttributeIdBgColor, .uint8 = GColorIslamicGreenARGB8}
              }
        },
    .action_group = (TimelineItemActionGroup){.num_actions = 1, .actions = &s_reply_action}
  };

  s_expected_send_data = s_sms_reply_action_data;
  prv_invoke_action(nullptr, &item.action_group.actions[0], &item, "Yo, what's up?");
  pbl_test_assert(s_sent_action);
}

// Tests that we send the required data for the Send Text app and reply to call features
PBL_TEST(timeline_actions, send_text) {
  const TimelineItem item = {
    .header = {.id = UUID_SEND_SMS},
    .attr_list =
        (AttributeList){
          .num_attributes = 2,
          .attributes =
              (Attribute[2]){
                {.id = AttributeIdSender, .cstring = "555-123-4567"},
                {.id = AttributeIdiOSAppIdentifier, .cstring = "com.pebble.android.phone"}
              }
        },
    .action_group = (TimelineItemActionGroup){.num_actions = 1, .actions = &s_reply_action}
  };

  s_expected_send_data = s_send_text_data;
  prv_invoke_action(nullptr, &item.action_group.actions[0], &item, "Yo, what's up?");
  pbl_test_assert(s_sent_action);
}

PBL_TEST(timeline_actions, displayed_item) {
  const Uuid id = {0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08,
                   0x09, 0x0a, 0x0b, 0x0c, 0x0d, 0x0e, 0x0f, 0x10};
  const uint8_t expected[] = {0x04, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08,
                              0x09, 0x0a, 0x0b, 0x0c, 0x0d, 0x0e, 0x0f, 0x10};
  s_window_state_supported = true;
  s_expected_send_data = expected;
  timeline_action_endpoint_send_displayed_item(&id);
  pbl_test_assert(s_sent_action);
  pbl_test_assert_eq(s_sent_length, sizeof(expected));
}

PBL_TEST(timeline_actions, nothing_displayed) {
  const uint8_t expected[] = {0x04, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
                              0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff};
  s_window_state_supported = true;
  s_expected_send_data = expected;
  timeline_action_endpoint_send_displayed_item(nullptr);
  pbl_test_assert(s_sent_action);
  pbl_test_assert_eq(s_sent_length, sizeof(expected));
}

PBL_TEST(timeline_actions, displayed_item_needs_phone_support) {
  const uint8_t expected[] = {0x04};
  s_expected_send_data = expected;
  timeline_action_endpoint_send_displayed_item(nullptr);
  pbl_test_assert(!s_sent_action);
}

// Dismiss all sends one dismiss at a time from the background work queue, never from Main.
PBL_TEST(timeline_actions, dismiss_all_sends_from_sys_work) {
  NotificationInfo notifications[3];
  for (unsigned int i = 0U; i < PBL_ARRAY_SIZE(notifications); i++) {
    notifications[i] = (NotificationInfo){.type = NotificationMobile, .id = {.byte0 = i + 1U}};
  }

  timeline_actions_dismiss_all(notifications, PBL_ARRAY_SIZE(notifications), nullptr, nullptr,
                               nullptr);

  for (unsigned int i = 0U; i < PBL_ARRAY_SIZE(notifications); i++) {
    pbl_test_assert_eq(s_send_count, i);
    pbl_test_assert_eq(list_count(s_sys_work_callback_head), 2);
    pbl_test_assert_eq(s_num_launcher_callbacks, 0);

    fake_sys_work_callbacks_invoke(1);
    pbl_test_assert_eq(s_send_count, i + 1);

    fake_sys_work_callbacks_invoke(1);
    pbl_test_assert_eq(s_num_launcher_callbacks, 1);
    prv_run_launcher_callback();
  }

  pbl_test_assert_eq(s_send_count, PBL_ARRAY_SIZE(notifications));
  pbl_test_assert_eq(list_count(s_sys_work_callback_head), 0);
  pbl_test_assert_eq(s_num_launcher_callbacks, 0);
}

static void prv_run_until_idle(void) {
  while (list_count(s_sys_work_callback_head) || s_num_launcher_callbacks) {
    // Only one dismissal is ever waiting to go out
    pbl_test_assert(list_count(s_sys_work_callback_head) <= 2);
    pbl_test_assert(s_num_launcher_callbacks <= 1);
    if (list_count(s_sys_work_callback_head)) {
      fake_sys_work_callbacks_invoke(1);
    } else {
      prv_run_launcher_callback();
    }
  }
}

// Clearing dismisses each stored notification on the phone, then removes it from the watch.
PBL_TEST(timeline_actions, dismiss_all_stored) {
  prv_store(0);
  prv_store(TimelineItemStatusDismissed);
  prv_store(TimelineItemStatusRead);

  timeline_actions_dismiss_all_stored();
  // Runs on Main
  pbl_test_assert_eq(s_num_launcher_callbacks, 1);
  pbl_test_assert_eq(s_send_count, 0);
  prv_run_until_idle();

  // The phone already knows about the notification dismissed on the watch
  pbl_test_assert_eq(s_send_count, 2);
  for (int i = 1; i <= s_num_stored; i++) {
    pbl_test_assert(s_stored_removed[i]);
  }
  pbl_test_assert_eq(s_removed_events, 3);
}

// Without a phone, clearing only clears the watch.
PBL_TEST(timeline_actions, dismiss_all_stored_disconnected) {
  s_phone_disconnected = true;
  prv_store(0);
  prv_store(0);

  timeline_actions_dismiss_all_stored();
  prv_run_until_idle();

  pbl_test_assert_eq(s_send_count, 0);
  pbl_test_assert(s_stored_removed[1] && s_stored_removed[2]);
  pbl_test_assert_eq(s_removed_events, 2);
}

PBL_TEST(timeline_actions, dismiss_all_stored_empty) {
  timeline_actions_dismiss_all_stored();
  prv_run_until_idle();
  pbl_test_assert_eq(s_send_count, 0);
  pbl_test_assert_eq(s_removed_events, 0);
}

// Item action menus
///////////////////////////

static TimelineItemAction s_open_app_action = {
  .id = 0,
  .type = TimelineItemActionTypeOpenWatchApp,
  .attr_list = (AttributeList){
    .num_attributes = 1, .attributes = (Attribute[1]){{.id = AttributeIdTitle, .cstring = "More"}}
  }
};

static TimelineItemAction s_remote_remove_action = {
  .id = 1,
  .type = TimelineItemActionTypeRemoteRemove,
};

static TimelineItemAction s_generic_action = {
  .id = 2,
  .type = TimelineItemActionTypeGeneric,
};

static TimelineItem prv_item(TimelineItemType type, LayoutId layout, TimelineItemAction *actions,
                             uint8_t num_actions) {
  return (TimelineItem){
    .header = {.type = type, .layout = layout},
    .action_group = {.num_actions = num_actions, .actions = actions},
  };
}

// A pin without actions gets Remove; other items don't
PBL_TEST(timeline_actions, item_menu_never_empty) {
  TimelineItem pin = prv_item(TimelineItemTypePin, LayoutIdGeneric, nullptr, 0);
  pbl_test_assert(timeline_actions_has_item_menu(&pin));
  pbl_test_assert(!timeline_actions_perform_sole_action(&pin));

  TimelineItem notification =
      prv_item(TimelineItemTypeNotification, LayoutIdNotification, nullptr, 0);
  pbl_test_assert(!timeline_actions_has_item_menu(&notification));
}

// A single action that only opens something is performed without a menu
PBL_TEST(timeline_actions, sole_opening_action) {
  TimelineItem weather = prv_item(TimelineItemTypePin, LayoutIdWeather, &s_open_app_action, 1);
  pbl_test_assert(timeline_actions_perform_sole_action(&weather));

  TimelineItem generic = prv_item(TimelineItemTypePin, LayoutIdGeneric, &s_generic_action, 1);
  pbl_test_assert(!timeline_actions_perform_sole_action(&generic));

  TimelineItem remove = prv_item(TimelineItemTypePin, LayoutIdGeneric, &s_remote_remove_action, 1);
  pbl_test_assert(!timeline_actions_perform_sole_action(&remove));
}

// Calendar pins always offer Remove, so a single phone action still opens the menu
PBL_TEST(timeline_actions, calendar_remove) {
  TimelineItem calendar = prv_item(TimelineItemTypePin, LayoutIdCalendar, &s_open_app_action, 1);
  pbl_test_assert(timeline_actions_has_item_menu(&calendar));
  pbl_test_assert(!timeline_actions_perform_sole_action(&calendar));

  TimelineItemAction actions[] = {s_open_app_action, s_remote_remove_action};
  TimelineItem with_remove = prv_item(TimelineItemTypePin, LayoutIdCalendar, actions, 2);
  pbl_test_assert(!timeline_actions_perform_sole_action(&with_remove));
}

// Labels
///////////////////////////

extern const char *prv_action_label(const TimelineItemAction *action, const void *i18n_owner);

//! The label of an action of \a type titled \a title
static const char *prv_label(TimelineItemActionType type, char *title) {
  Attribute attribute = {.id = AttributeIdTitle, .cstring = title};
  const TimelineItemAction action = {
    .type = type,
    .attr_list = {.num_attributes = 1, .attributes = &attribute},
  };
  return prv_action_label(&action, &action);
}

// The phone's Mute Channel action shows without the channel's name, which doesn't fit
PBL_TEST(timeline_actions, mute_channel_label_has_no_name) {
  pbl_test_assert_str_eq(prv_label(TimelineItemActionTypeGeneric, "Mute Channel Messages"),
                         "Mute Channel");
  pbl_test_assert_str_eq(
      prv_label(TimelineItemActionTypeGeneric, "Mute Channel WhatsApp Group Chats"),
      "Mute Channel");
}

// Other actions keep the phone's title
PBL_TEST(timeline_actions, other_labels_kept) {
  pbl_test_assert_str_eq(prv_label(TimelineItemActionTypeGeneric, "Mute WhatsApp"),
                         "Mute WhatsApp");
  pbl_test_assert_str_eq(prv_label(TimelineItemActionTypeGeneric, "Open on phone"),
                         "Open on phone");
  pbl_test_assert_str_eq(prv_label(TimelineItemActionTypeResponse, "Mute Channel Messages"),
                         "Mute Channel Messages");
  const TimelineItemAction untitled = {.type = TimelineItemActionTypeGeneric};
  pbl_test_assert_str_eq(prv_action_label(&untitled, &untitled), "[Action]");
}

// Keyboard replies
///////////////////////////

//! Opens a notification's menu and types a reply in it on the keyboard
static void prv_open_keyboard_reply(TimelineItem *item) {
  ActionMenuConfig config = {.context = item};
  ActionMenu *menu = timeline_actions_push_action_menu(&config, nullptr);
  pbl_test_assert(menu == &s_menu);
  const ActionMenuItem reply = {.action_data = &s_reply_action};
  prv_start_keyboard_reply(menu, &reply, action_menu_get_context(menu));
  pbl_test_assert(s_keyboard_open && s_keyboard_window);
  pbl_test_assert_str_eq(s_keyboard_config.title, "Reply");
}

//! Back pops the keyboard's window
static void prv_back(void) {
  window_stack_remove(s_keyboard_window, true);
  pbl_test_assert(!s_keyboard_open);
}

PBL_TEST(timeline_actions, keyboard_back_unfreezes_menu) {
  TimelineItem item = {.header.type = TimelineItemTypeNotification};
  prv_open_keyboard_reply(&item);
  prv_back();
  pbl_test_assert_eq(s_menu_unfreezes, 1);
  action_menu_close(&s_menu, false);
}

// Send closes the window, which does not cancel the reply sent
PBL_TEST(timeline_actions, keyboard_send_closes_window) {
  TimelineItem item = {.header.type = TimelineItemTypeNotification};
  prv_open_keyboard_reply(&item);
  pbl_test_assert(s_keyboard_config.on_submit("On my way", s_keyboard_config.context));
  pbl_test_assert(s_send_count > 0);
  pbl_test_assert(!s_keyboard_window && !s_keyboard_open);
  pbl_test_assert_eq(s_menu_unfreezes, 0);
  action_menu_close(&s_menu, false);
}

// The menu can close while the keyboard is up, as the notification popup's does with it when the
// phone removes the notification: closing or sending then leaves the menu alone
PBL_TEST(timeline_actions, keyboard_outlives_menu) {
  TimelineItem item = {.header.type = TimelineItemTypeNotification};
  prv_open_keyboard_reply(&item);
  action_menu_close(&s_menu, false);
  prv_back();
  pbl_test_assert_eq(s_menu_unfreezes, 0);

  prv_open_keyboard_reply(&item);
  action_menu_close(&s_menu, false);
  pbl_test_assert(s_keyboard_config.on_submit("On my way", s_keyboard_config.context));
  pbl_test_assert(s_send_count > 0);
  pbl_test_assert(!s_keyboard_window && !s_keyboard_open);
}
