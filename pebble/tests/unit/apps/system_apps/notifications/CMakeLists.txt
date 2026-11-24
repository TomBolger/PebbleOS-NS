# SPDX-FileCopyrightText: 2026 Aliaksandr Karnilovich
# SPDX-License-Identifier: Apache-2.0

pebble_unit_test(test_notifications_history
  SOURCES
    pebble/src/apps/system/notifications_history.c
    lib/util/string.c
)

pebble_unit_test(test_notifications_shade
  SOURCES
    pebble/src/apps/system/notifications_shade.c
  OVERRIDES dummy_board
)
