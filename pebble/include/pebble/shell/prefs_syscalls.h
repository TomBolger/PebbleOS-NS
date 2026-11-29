/* SPDX-FileCopyrightText: 2024 Google LLC */
/* SPDX-License-Identifier: Apache-2.0 */

#pragma once

#include <pebble/shell/prefs.h>

UnitsDistance sys_shell_prefs_get_units_distance(void);

bool sys_touch_haptics_is_enabled(void);

MenuScrollVibeBehavior sys_shell_prefs_get_menu_scroll_vibe_behavior(void);

#ifdef CONFIG_ORIENTATION_MANAGER
bool sys_display_orientation_is_left(void);
#endif
