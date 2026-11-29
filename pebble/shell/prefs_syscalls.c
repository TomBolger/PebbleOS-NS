/* SPDX-FileCopyrightText: 2024 Google LLC */
/* SPDX-License-Identifier: Apache-2.0 */

#include "prefs_syscalls.h"

#include <pbl/kernel/syscall.h>

PBL_SYSCALL(UnitsDistance, sys_shell_prefs_get_units_distance) {
  return shell_prefs_get_units_distance();
}

PBL_SYSCALL(MenuScrollVibeBehavior, sys_shell_prefs_get_menu_scroll_vibe_behavior) {
  return shell_prefs_get_menu_scroll_vibe_behavior();
}

#ifdef CONFIG_ORIENTATION_MANAGER
PBL_SYSCALL(bool, sys_display_orientation_is_left) {
  return display_orientation_is_left();
}
#endif
