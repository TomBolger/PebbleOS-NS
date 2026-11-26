# SPDX-FileCopyrightText: 2026 Aliaksandr Karnilovich
# SPDX-License-Identifier: Apache-2.0

pebble_unit_test(test_notifications_shade
  SOURCES
    pebble/src/apps/system/notifications_shade.c
  OVERRIDES applib_malloc
)

pebble_unit_test(test_notifications_clear
  SOURCES
    pebble/src/apps/system/notifications_clear.c
  DEFINES CONFIG_NOTIFICATION_MIRROR=1
  OVERRIDES nimble_ble
)

pebble_unit_test(test_notifications_clear_stock
  SOURCE test_notifications_clear.c
  SOURCES
    pebble/src/apps/system/notifications_clear.c
  OVERRIDES nimble_ble
)

pebble_unit_test(test_notifications_round_path
  SOURCES
    pebble/src/apps/system/notifications_round_path.c
)
