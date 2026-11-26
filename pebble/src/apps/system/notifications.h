/* SPDX-FileCopyrightText: 2024 Google LLC */
/* SPDX-License-Identifier: Apache-2.0 */

#pragma once

#include <stdbool.h>

#include <pebble/process_management/pebble_process_md.h>

// UUID: d9c0d758-54bd-45b1-99ac-2a3a889350c9
#define NOTIFICATIONS_CLEAR_HISTORY_UUID \
  {0xd9, 0xc0, 0xd7, 0x58, 0x54, 0xbd, 0x45, 0xb1, 0x99, 0xac, 0x2a, 0x3a, 0x88, 0x93, 0x50, 0xc9}

const PebbleProcessMd *notifications_app_get_info();
const PebbleProcessMd *notifications_clear_history_app_get_info(void);

//! Clearing the notification history, from the Notifications app or its quick launch action.
//! With a phone mirroring its shade, which resends what it still has, clearing dismisses every
//! notification on the phone too. Otherwise it clears the watch only, as stock does.

//! The label of the Notifications list's last row, which clears it, untranslated.
const char *notifications_clear_row_label(void);

//! The question asked first, untranslated.
const char *notifications_clear_question(void);

//! Clears the history, as asked by notifications_clear_question().
//! @return true if the history is empty already, false if it empties as the phone is told.
bool notifications_clear_history(void);
