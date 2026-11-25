/* SPDX-FileCopyrightText: 2024 Google LLC */
/* SPDX-License-Identifier: Apache-2.0 */

#include <clar.h>
#include <process_management/app_install_manager.h>
#include <process_management/app_manager.h>
#include <shell/system_app_state_machine.h>

// Stubs
/////////////////////////////////////////////////////////////////////////

bool battery_monitor_critical_lockout(void) {
  return false;
}

bool low_power_is_active(void) {
  return false;
}

uint32_t launcher_panic_get_current_error(void) {
  return 0;
}

bool recovery_first_use_is_complete(void) {
  return true;
}

#include <system/bootbits.h>
bool boot_bit_test(BootBitValue bit) {
  return false;
}

#define TEST_TIMELINE_ID ((AppInstallId)10)
#define TEST_WEATHER_ID  ((AppInstallId)11)
#define TEST_FACE_ID     ((AppInstallId)12)

static AppInstallId s_current_app_id;

AppInstallId app_manager_get_current_app_id(void) {
  return s_current_app_id;
}

bool app_install_is_watchface(AppInstallId app_id) {
  return app_id == TEST_FACE_ID;
}

//! The app manager launches an app, which becomes the current one
static void prv_launch(AppInstallId app_id) {
  system_app_state_machine_register_app_launch(app_id);
  s_current_app_id = app_id;
}

// Use this macro to define a PebbleProcessMd* getter function and an associated constant
// that it will return.
#define DEFINE_STUB_APP(FUNC_NAME, RESULT_VAL)                           \
  static const PebbleProcessMd *FUNC_NAME##_result = (void *)RESULT_VAL; \
  const PebbleProcessMd *FUNC_NAME(void) {                               \
    return FUNC_NAME##_result;                                           \
  }

DEFINE_STUB_APP(battery_critical_get_app_info, 1)
DEFINE_STUB_APP(low_power_face_get_app_info, 2)
DEFINE_STUB_APP(panic_app_get_app_info, 3)
DEFINE_STUB_APP(recovery_first_use_app_get_app_info, 4)
DEFINE_STUB_APP(launcher_menu_app_get_app_info, 5)

// Tests
/////////////////////////////////////////////////////////////////////////
void test_normal_system_app_state_machine__simple(void) {
  const PebbleProcessMd *first_app = system_app_state_machine_system_start();
  cl_assert(first_app == launcher_menu_app_get_app_info_result);
}

// An app the timeline opened from a pin closes back to the timeline, with its arguments, once
void test_normal_system_app_state_machine__return_to_timeline(void) {
  static const int s_args = 1;
  prv_launch(TEST_FACE_ID);
  prv_launch(TEST_TIMELINE_ID);
  system_app_state_machine_return_next_app_to(TEST_TIMELINE_ID, &s_args);
  // Asked from within the timeline, it closes as it would have
  cl_assert(system_app_state_machine_get_last_registered_app_args() == nullptr);

  prv_launch(TEST_WEATHER_ID);
  cl_assert_equal_i(system_app_state_machine_get_last_registered_app(), TEST_TIMELINE_ID);
  cl_assert(system_app_state_machine_get_last_registered_app_args() == &s_args);

  // Back in the timeline the return is over, and it closes to the watchface it is rooted in
  prv_launch(TEST_TIMELINE_ID);
  cl_assert(system_app_state_machine_get_last_registered_app_args() == nullptr);
  prv_launch(TEST_WEATHER_ID);
  cl_assert(system_app_state_machine_get_last_registered_app() != TEST_TIMELINE_ID);
}

// Going to a root instead ends the return
void test_normal_system_app_state_machine__return_ends_at_root(void) {
  prv_launch(TEST_FACE_ID);
  prv_launch(TEST_TIMELINE_ID);
  system_app_state_machine_return_next_app_to(TEST_TIMELINE_ID, nullptr);
  prv_launch(TEST_WEATHER_ID);
  prv_launch(TEST_FACE_ID);
  prv_launch(TEST_WEATHER_ID);
  cl_assert(system_app_state_machine_get_last_registered_app() != TEST_TIMELINE_ID);
}
