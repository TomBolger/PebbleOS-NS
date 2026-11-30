/* SPDX-FileCopyrightText: 2026 Core Devices LLC */
/* SPDX-License-Identifier: Apache-2.0 */

#include <fake_pbl_malloc.h>
#include <pbl_test.h>
#include <pebble/apps/system/notifications_shade.h>

static NotificationShade s_shade;

static Uuid prv_id(uint8_t value) {
  return UuidMake(value, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0);
}

static void prv_add(uint8_t id, time_t timestamp, uint8_t group, uint32_t stack_key) {
  const Uuid uuid = prv_id(id);
  notification_shade_add(&s_shade, &uuid, timestamp, group, stack_key);
}

static uint8_t prv_item_id(uint16_t index) {
  return notification_shade_item(&s_shade, index)->id.byte0;
}

static void prv_assert_row(uint16_t index, NotificationShadeRowKind kind, uint8_t group,
                           uint16_t count, bool expanded) {
  const NotificationShadeRow *row = notification_shade_row(&s_shade, index);
  pbl_test_assert(row);
  pbl_test_assert_eq(row->kind, kind);
  pbl_test_assert_eq(row->group, group);
  pbl_test_assert_eq(row->count, count);
  pbl_test_assert_eq(row->expanded, expanded);
}

static void prv_assert_item_row(uint16_t index, uint8_t id, bool in_stack) {
  const NotificationShadeRow *row = notification_shade_row(&s_shade, index);
  pbl_test_assert(row);
  pbl_test_assert_eq(row->kind, NotificationShadeRowItem);
  pbl_test_assert_eq(prv_item_id(row->item), id);
  pbl_test_assert_eq(row->in_stack, in_stack);
}

PBL_TEST_SETUP(notifications_shade) {
  fake_pbl_malloc_clear_tracking();
}

PBL_TEST_TEARDOWN(notifications_shade) {
  notification_shade_deinit(&s_shade);
  fake_pbl_malloc_check_net_allocs();
}

PBL_TEST(notifications_shade, section_attribute_mapping) {
  pbl_test_assert_eq(notification_shade_group_for_section(0), NotificationShadeGroupNotifications);
  pbl_test_assert_eq(notification_shade_group_for_section(1), NotificationShadeGroupConversations);
  pbl_test_assert_eq(notification_shade_group_for_section(2), NotificationShadeGroupSilent);
  pbl_test_assert_eq(notification_shade_group_for_section(3), NotificationShadeGroupNotifications);
  pbl_test_assert_eq(notification_shade_group_for_section((1 << 2) | 2),
                     NotificationShadeGroupSuggested);
  pbl_test_assert_eq(notification_shade_group_for_section((2 << 2) | 2),
                     NotificationShadeGroupPromotions);
  pbl_test_assert_eq(notification_shade_group_for_section((3 << 2) | 2),
                     NotificationShadeGroupNews);
  pbl_test_assert_eq(notification_shade_group_for_section((4 << 2) | 2),
                     NotificationShadeGroupSocial);
  // Unknown categories fall back to the section.
  pbl_test_assert_eq(notification_shade_group_for_section((7 << 2) | 1),
                     NotificationShadeGroupConversations);
}

PBL_TEST(notifications_shade, flat_without_sections) {
  notification_shade_init(&s_shade, false, false, NOTIFICATION_SHADE_DEFAULT_COLLAPSED);
  prv_add(1, 100, NotificationShadeGroupSilent, 0);
  prv_add(2, 300, NotificationShadeGroupConversations, 0);
  prv_add(3, 200, NotificationShadeGroupSocial, 0);
  notification_shade_rebuild(&s_shade);

  // No headers, newest first, even for groups that would be collapsed.
  pbl_test_assert_eq(notification_shade_row_count(&s_shade), 3);
  prv_assert_item_row(0, 2, false);
  prv_assert_item_row(1, 3, false);
  prv_assert_item_row(2, 1, false);
  pbl_test_assert_eq(prv_item_id(0), 2);
}

PBL_TEST(notifications_shade, sections_in_shade_order) {
  notification_shade_init(&s_shade, true, false, NOTIFICATION_SHADE_DEFAULT_COLLAPSED);
  prv_add(1, 400, NotificationShadeGroupSilent, 0);
  prv_add(2, 300, NotificationShadeGroupNotifications, 0);
  prv_add(3, 200, NotificationShadeGroupConversations, 0);
  prv_add(4, 100, NotificationShadeGroupNews, 0);
  prv_add(5, 50, NotificationShadeGroupConversations, 0);
  notification_shade_rebuild(&s_shade);

  // Silent starts closed and holds its categories, so News has no header of its own.
  pbl_test_assert_eq(notification_shade_row_count(&s_shade), 6);
  prv_assert_row(0, NotificationShadeRowHeader, NotificationShadeGroupConversations, 2, true);
  prv_assert_item_row(1, 3, false);
  prv_assert_item_row(2, 5, false);
  prv_assert_row(3, NotificationShadeRowHeader, NotificationShadeGroupNotifications, 1, true);
  prv_assert_item_row(4, 2, false);
  prv_assert_row(5, NotificationShadeRowHeader, NotificationShadeGroupSilent, 2, false);

  // The card order still holds the notifications of closed sections.
  pbl_test_assert_eq(notification_shade_count(&s_shade), 5);
  pbl_test_assert_eq(prv_item_id(0), 3);
  pbl_test_assert_eq(prv_item_id(1), 5);
  pbl_test_assert_eq(prv_item_id(2), 2);
  pbl_test_assert_eq(prv_item_id(3), 1);
  pbl_test_assert_eq(prv_item_id(4), 4);

  // A notification in a closed section maps to its header.
  const Uuid news = prv_id(4);
  pbl_test_assert_eq(notification_shade_row_of(&s_shade, &news), 5);

  // Opening Silent shows its notifications and the News category under it.
  pbl_test_assert_eq(notification_shade_rows_folded_by(&s_shade, 5), 0);
  pbl_test_assert(notification_shade_toggle_row(&s_shade, 5));
  pbl_test_assert_eq(notification_shade_row_count(&s_shade), 9);
  prv_assert_row(5, NotificationShadeRowHeader, NotificationShadeGroupSilent, 2, true);
  prv_assert_item_row(6, 1, false);
  prv_assert_row(7, NotificationShadeRowHeader, NotificationShadeGroupNews, 1, true);
  prv_assert_item_row(8, 4, false);
  pbl_test_assert_eq(notification_shade_row_of(&s_shade, &news), 8);
  pbl_test_assert_eq(notification_shade_rows_folded_by(&s_shade, 5), 3);
  // Measuring changed nothing.
  pbl_test_assert_eq(notification_shade_row_count(&s_shade), 9);
  pbl_test_assert_eq(s_shade.collapsed_groups, 0);

  // Items aren't toggleable.
  pbl_test_assert(!notification_shade_toggle_row(&s_shade, 6));
}

PBL_TEST(notifications_shade, stacks) {
  notification_shade_init(&s_shade, true, true, 0);
  prv_add(1, 500, NotificationShadeGroupNotifications, 0xAA);
  prv_add(2, 400, NotificationShadeGroupNotifications, 0);
  prv_add(3, 300, NotificationShadeGroupNotifications, 0xAA);
  prv_add(4, 200, NotificationShadeGroupNotifications, 0xBB);
  prv_add(5, 100, NotificationShadeGroupSilent, 0xAA);
  notification_shade_rebuild(&s_shade);

  // The stack sits at its newest notification. A lone stack member in another section isn't a
  // stack there.
  pbl_test_assert_eq(notification_shade_row_count(&s_shade), 6);
  prv_assert_row(0, NotificationShadeRowHeader, NotificationShadeGroupNotifications, 4, true);
  prv_assert_row(1, NotificationShadeRowStack, NotificationShadeGroupNotifications, 2, false);
  prv_assert_item_row(2, 2, false);
  prv_assert_item_row(3, 4, false);
  prv_assert_row(4, NotificationShadeRowHeader, NotificationShadeGroupSilent, 1, true);
  prv_assert_item_row(5, 5, false);

  // Stack members are consecutive in the card order.
  pbl_test_assert_eq(prv_item_id(0), 1);
  pbl_test_assert_eq(prv_item_id(1), 3);
  pbl_test_assert_eq(prv_item_id(2), 2);
  const Uuid older_member = prv_id(3);
  pbl_test_assert_eq(notification_shade_row_of(&s_shade, &older_member), 1);

  pbl_test_assert_eq(notification_shade_rows_folded_by(&s_shade, 1), 0);
  pbl_test_assert(notification_shade_toggle_row(&s_shade, 1));
  pbl_test_assert_eq(notification_shade_row_count(&s_shade), 8);
  prv_assert_row(1, NotificationShadeRowStack, NotificationShadeGroupNotifications, 2, true);
  prv_assert_item_row(2, 1, true);
  prv_assert_item_row(3, 3, true);
  prv_assert_item_row(4, 2, false);
  pbl_test_assert_eq(notification_shade_row_of(&s_shade, &older_member), 3);
  pbl_test_assert_eq(notification_shade_rows_folded_by(&s_shade, 1), 2);

  // Removing a member leaves a single notification, which is no longer a stack.
  pbl_test_assert(notification_shade_remove(&s_shade, &older_member));
  pbl_test_assert(!notification_shade_remove(&s_shade, &older_member));
  pbl_test_assert_eq(notification_shade_row_count(&s_shade), 6);
  prv_assert_item_row(1, 1, false);
}

PBL_TEST(notifications_shade, stacks_off_ignores_keys) {
  notification_shade_init(&s_shade, false, false, 0);
  prv_add(1, 200, NotificationShadeGroupNotifications, 0xAA);
  prv_add(2, 100, NotificationShadeGroupNotifications, 0xAA);
  notification_shade_rebuild(&s_shade);
  pbl_test_assert_eq(notification_shade_row_count(&s_shade), 2);
  prv_assert_item_row(0, 1, false);
  prv_assert_item_row(1, 2, false);
}

PBL_TEST(notifications_shade, open_stacks_are_bounded) {
  notification_shade_init(&s_shade, false, true, 0);
  for (uint8_t i = 0; i < NOTIFICATION_SHADE_MAX_OPEN_STACKS + 2; i++) {
    prv_add(2 * i + 1, 1000 - 2 * i, NotificationShadeGroupNotifications, 100 + i);
    prv_add(2 * i + 2, 999 - 2 * i, NotificationShadeGroupNotifications, 100 + i);
  }
  notification_shade_rebuild(&s_shade);
  pbl_test_assert_eq(notification_shade_row_count(&s_shade),
                     NOTIFICATION_SHADE_MAX_OPEN_STACKS + 2);
  // Open every stack, last row first so earlier rows keep their index.
  for (int row = NOTIFICATION_SHADE_MAX_OPEN_STACKS + 1; row >= 0; row--) {
    pbl_test_assert(notification_shade_toggle_row(&s_shade, row));
  }
  // Only the most recently opened stacks stay open.
  uint16_t open = 0;
  for (uint16_t i = 0; i < notification_shade_row_count(&s_shade); i++) {
    const NotificationShadeRow *row = notification_shade_row(&s_shade, i);
    if ((row->kind == NotificationShadeRowStack) && row->expanded) {
      open++;
    }
  }
  pbl_test_assert_eq(open, NOTIFICATION_SHADE_MAX_OPEN_STACKS);
}

//! Open Groups: every stack starts open; one closed by hand stays closed, bounded as open ones are.
PBL_TEST(notifications_shade, stacks_start_open) {
  notification_shade_init(&s_shade, true, true, 0);
  s_shade.stacks_start_open = true;
  prv_add(1, 500, NotificationShadeGroupNotifications, 0xAA);
  prv_add(2, 400, NotificationShadeGroupNotifications, 0xAA);
  prv_add(3, 300, NotificationShadeGroupNotifications, 0xBB);
  prv_add(4, 200, NotificationShadeGroupNotifications, 0xBB);
  notification_shade_rebuild(&s_shade);

  pbl_test_assert_eq(notification_shade_row_count(&s_shade), 7);
  prv_assert_row(1, NotificationShadeRowStack, NotificationShadeGroupNotifications, 2, true);
  prv_assert_item_row(2, 1, true);
  prv_assert_item_row(3, 2, true);
  prv_assert_row(4, NotificationShadeRowStack, NotificationShadeGroupNotifications, 2, true);

  // Closing one remembers it as toggled; the other stays open
  pbl_test_assert_eq(notification_shade_rows_folded_by(&s_shade, 1), 2);
  pbl_test_assert(notification_shade_toggle_row(&s_shade, 1));
  pbl_test_assert_eq(notification_shade_row_count(&s_shade), 5);
  prv_assert_row(1, NotificationShadeRowStack, NotificationShadeGroupNotifications, 2, false);
  prv_assert_row(2, NotificationShadeRowStack, NotificationShadeGroupNotifications, 2, true);
  pbl_test_assert_eq(s_shade.toggled_stacks[0], 0xAA);

  // Opened again, it is no longer remembered
  pbl_test_assert(notification_shade_toggle_row(&s_shade, 1));
  pbl_test_assert_eq(s_shade.toggled_stacks[0], 0);
  pbl_test_assert_eq(notification_shade_row_count(&s_shade), 7);
}

//! Open Groups forgets a closed section or stack only once it holds no notification.
PBL_TEST(notifications_shade, forget_emptied) {
  notification_shade_init(
      &s_shade, true, true,
      (1 << NotificationShadeGroupConversations) | (1 << NotificationShadeGroupSilent));
  s_shade.stacks_start_open = true;
  s_shade.toggled_stacks[0] = 0xAA;
  s_shade.toggled_stacks[1] = 0xBB;
  prv_add(1, 500, NotificationShadeGroupConversations, 0xAA);
  prv_add(2, 400, NotificationShadeGroupConversations, 0xAA);
  prv_add(3, 300, NotificationShadeGroupNotifications, 0xCC);
  prv_add(4, 200, NotificationShadeGroupPromotions, 0);
  notification_shade_rebuild(&s_shade);

  // Conversations and the 0xAA stack still hold notifications; Silent holds Promotions; 0xBB
  // holds none
  pbl_test_assert(notification_shade_forget_emptied(&s_shade));
  pbl_test_assert_eq(s_shade.collapsed_groups, (1 << NotificationShadeGroupConversations) |
                                                   (1 << NotificationShadeGroupSilent));
  pbl_test_assert_eq(s_shade.toggled_stacks[0], 0xAA);
  pbl_test_assert_eq(s_shade.toggled_stacks[1], 0);
  pbl_test_assert(!notification_shade_forget_emptied(&s_shade));

  // One left: still remembered
  const Uuid first = prv_id(1);
  pbl_test_assert(notification_shade_remove(&s_shade, &first));
  pbl_test_assert(!notification_shade_forget_emptied(&s_shade));

  // The group goes away: forgotten, so a new one with the same key starts open
  const Uuid second = prv_id(2);
  const Uuid promotion = prv_id(4);
  pbl_test_assert(notification_shade_remove(&s_shade, &second));
  pbl_test_assert(notification_shade_remove(&s_shade, &promotion));
  pbl_test_assert(notification_shade_forget_emptied(&s_shade));
  pbl_test_assert_eq(s_shade.collapsed_groups, 0);
  pbl_test_assert_eq(s_shade.toggled_stacks[0], 0);
  prv_add(5, 600, NotificationShadeGroupConversations, 0xAA);
  prv_add(6, 700, NotificationShadeGroupConversations, 0xAA);
  notification_shade_rebuild(&s_shade);
  prv_assert_row(0, NotificationShadeRowHeader, NotificationShadeGroupConversations, 2, true);
  prv_assert_row(1, NotificationShadeRowStack, NotificationShadeGroupConversations, 2, true);
}

//! Without Open Groups nothing is forgotten: Silent closed stays closed, as on the phone.
PBL_TEST(notifications_shade, forget_emptied_off) {
  notification_shade_init(&s_shade, true, true, NOTIFICATION_SHADE_DEFAULT_COLLAPSED);
  s_shade.toggled_stacks[0] = 0xAA;
  prv_add(1, 500, NotificationShadeGroupNotifications, 0);
  notification_shade_rebuild(&s_shade);
  pbl_test_assert(!notification_shade_forget_emptied(&s_shade));
  pbl_test_assert_eq(s_shade.collapsed_groups, NOTIFICATION_SHADE_DEFAULT_COLLAPSED);
  pbl_test_assert_eq(s_shade.toggled_stacks[0], 0xAA);
}

PBL_TEST(notifications_shade, same_timestamp_keeps_arrival_order) {
  notification_shade_init(&s_shade, false, false, 0);
  prv_add(1, 100, NotificationShadeGroupNotifications, 0);
  prv_add(2, 100, NotificationShadeGroupNotifications, 0);
  notification_shade_rebuild(&s_shade);
  // The later one is newer.
  pbl_test_assert_eq(prv_item_id(0), 2);
  pbl_test_assert_eq(prv_item_id(1), 1);
}

PBL_TEST(notifications_shade, out_of_memory_keeps_what_it_holds) {
  notification_shade_init(&s_shade, false, true, 0);
  for (uint8_t i = 0; i < 16; i++) {
    prv_add(i + 1, 100 + i, NotificationShadeGroupNotifications, (i % 2) ? 0xAA : 0);
  }
  // Growing past 16 needs a bigger entry array than there is room for: the rest of the growth
  // is let go, and the notification is not added.
  fake_malloc_set_largest_free_block(32 * sizeof(NotificationShadeEntry));
  prv_add(17, 200, NotificationShadeGroupNotifications, 0);
  notification_shade_rebuild(&s_shade);
  pbl_test_assert_eq(notification_shade_count(&s_shade), 16);
  pbl_test_assert_eq(prv_item_id(0), 16);
  // Eight lone notifications and one stack of the other eight
  pbl_test_assert_eq(notification_shade_row_count(&s_shade), 9);

  fake_malloc_set_largest_free_block(~0);
  prv_add(17, 200, NotificationShadeGroupNotifications, 0);
  notification_shade_rebuild(&s_shade);
  pbl_test_assert_eq(notification_shade_count(&s_shade), 17);
  pbl_test_assert_eq(prv_item_id(0), 17);
}
