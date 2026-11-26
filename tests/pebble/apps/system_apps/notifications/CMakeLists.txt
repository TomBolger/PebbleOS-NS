# SPDX-FileCopyrightText: 2026 Aliaksandr Karnilovich
# SPDX-License-Identifier: Apache-2.0

pbl_clar_test(test_notifications_shade
  SOURCES
    pebble/apps/system/notifications_shade.c
  OVERRIDES dummy_board applib_malloc
)

pbl_clar_test(test_notifications_clear
  SOURCES
    pebble/apps/system/notifications_clear.c
  DEFINES CONFIG_NOTIFICATION_MIRROR=1
  OVERRIDES dummy_board
)

pbl_clar_test(test_notifications_clear_stock
  SOURCE test_notifications_clear.c
  SOURCES
    pebble/apps/system/notifications_clear.c
  OVERRIDES dummy_board
)

pbl_clar_test(test_notifications_round_path
  SOURCES
    pebble/apps/system/notifications_round_path.c
  OVERRIDES dummy_board
)
