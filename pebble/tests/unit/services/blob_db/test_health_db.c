/* SPDX-FileCopyrightText: 2024 Google LLC */
/* SPDX-License-Identifier: Apache-2.0 */

#include <limits.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include <pbl/fs/fs.h>
#include <pbl/kernel/time.h>
#include <pbl/util/size.h>

#include <fake_settings.h>
#include <pbl_test.h>
#include <pebble/services/activity/activity_private.h>
#include <pebble/services/blob_db/health_db.h>

// Stubs
////////////////////////////////////////////////////////////////
#include <pbl/util/time.h>
#include <pbl/util/units.h>

int pbl_fs_unlink(const char *path) {
  fake_settings_reset();
  return 0;
}

int blob_db_insert(BlobDBId db_id, const uint8_t *key, int key_len, const uint8_t *val,
                   int val_len) {
  return pbl_settings_set(nullptr, key, key_len, val, val_len);
}

static uint64_t s_uptime_ticks;
uint64_t pbl_uptime_ticks(void) {
  return s_uptime_ticks;
}

//! Warnings logged, and the last one
static int s_warnings;
static char s_last_warning[160];
void stub_log_internal(uint8_t log_level, const char *src_filename, int src_line_number,
                       const char *fmt, va_list args) {
  if (log_level == LOG_LEVEL_WARNING) {
    s_warnings++;
    vsnprintf(s_last_warning, sizeof(s_last_warning), fmt, args);
  }
}

// Fakes
////////////////////////////////////////////////////////////////
static const time_t NOW = 1471269600; // Mon, 15 Aug 2016 14:00:00 GMT
time_t pbl_realtime(void) {
  return NOW;
}

//! What the watch counted itself on each day before today
static int32_t s_watch_history_value;

bool activity_get_metric(ActivityMetric metric, uint32_t history_len, int32_t *history) {
  for (uint32_t i = 0; i < history_len; i++) {
    history[i] = i ? s_watch_history_value : 0;
  }
  return true;
}

int s_metric_updated_count = 0;
static ActivityMetric s_metric_updated;
static int32_t s_metric_updated_value;
void activity_metrics_prv_set_metric(ActivityMetric metric, enum pbl_weekday day, int32_t value) {
  printf("s_metric_updated_count: %d\n", s_metric_updated_count);
  s_metric_updated_count++;
  s_metric_updated = metric;
  s_metric_updated_value = value;
}

bool activity_metrics_prv_set_metric_on_day(ActivityMetric metric, int days_ago, int32_t value,
                                            ActivityMetricSetMode mode) {
  if (mode == ActivityMetricSetRaise && days_ago > 0 && s_watch_history_value >= value) {
    return false;
  }
  activity_metrics_prv_set_metric(metric, 0, value);
  return true;
}

//! Days ago whose night (bit 0) or movement (bit 1) was entered on the phone
static uint32_t s_manual_days[2];
bool activity_phone_day_is_manual(int days_ago, bool sleep) {
  return s_manual_days[sleep ? 0 : 1] & (1u << days_ago);
}

static int s_phone_days_count;
static ActivityPhoneDay s_phone_day;
static ActivityPhoneDayResult s_phone_day_result;
ActivityPhoneDayResult activity_set_phone_day(const ActivityPhoneDay *day) {
  s_phone_days_count++;
  s_phone_day = *day;
  return s_phone_day_result;
}

// Setup
////////////////////////////////////////////////////////////////

PBL_TEST_SETUP(health_db) {
  fake_settings_reset();
  health_db_init();
  s_metric_updated_count = 0;
  s_watch_history_value = 0;
  s_manual_days[0] = s_manual_days[1] = 0;
  s_phone_days_count = 0;
  s_phone_day = (ActivityPhoneDay){};
  s_phone_day_result = ActivityPhoneDayTaken;
  s_uptime_ticks = 0;
  s_warnings = 0;
  s_last_warning[0] = '\0';
}

PBL_TEST_TEARDOWN(health_db) {
}

// Dummy Data
////////////////////////////////////////////////////////////////

#define NUM_CURRENT_MOVEMENT_METRICS 5
#define NUM_CURRENT_SLEEP_METRICS    4
#define NUM_CURRENT_HR_ZONE_METRICS  3

typedef enum MovementDataFields {
  MD_Version,
  MD_Timestamp,
  MD_Steps,
  MD_ActiveKCalories,
  MD_RestingKCalories,
  MD_Distance,
  MD_ActiveTime
} MovementDataFields;

static uint32_t s_movement_data[] = {
  1,    // Version
  NOW,  // Timestamp
  1234, // Steps
  1111, // Active K Calories
  2222, // Resting K Calories
  3333, // Distance
  4444, // Active Time
};

static uint32_t s_old_movement_data[] = {
  1, // Version
  NOW - (7 * PBL_SEC_PER_DAY),
  1234, // Steps
  1111, // Active K Calories
  2222, // Resting K Calories
  3333, // Distance
  4444, // Active Time
};

static uint32_t s_future_movement_data[] = {
  1, // Version
  NOW + PBL_SEC_PER_DAY,
  1234, // Steps
  1111, // Active K Calories
  2222, // Resting K Calories
  3333, // Distance
  4444, // Active Time
};

typedef enum SleepDataFields {
  SD_Version,
  SD_Timestamp,
  SD_SleepDuration,
  SD_DeepSleepDuration,
  SD_FallAsleepTime,
  SD_WakeupTime,
  SD_TypicalSleepDuration,
  SD_TypicalDeepSleepDuration,
  SD_TypicalFallAsleepTime,
  SD_TypicalWakeupTime,
} SleepDataFields;

static uint32_t s_sleep_data[] = {
  1,    // Version
  NOW,  // Timestamp
  1234, // Sleep Duration
  1111, // Deep Sleep Duration
  2222, // Fall Asleep Time
  3333, // Wakeup Time
  4444, // Active Time

  5555, // Typical sleep duration
  6666, // Typical deep sleep duration
  7777, // Typical fall asleep time
  8888, // Typical wakeup time
};

static uint32_t s_old_sleep_data[] = {
  1, // Version
  NOW - (7 * PBL_SEC_PER_DAY),
  1234, // Sleep Duration
  1111, // Deep Sleep Duration
  2222, // Fall Asleep Time
  3333, // Wakeup Time
  4444, // Active Time

  5555, // Typical sleep duration
  6666, // Typical deep sleep duration
  7777, // Typical fall asleep time
  8888, // Typical wakeup time
};

static uint32_t s_invalid_sleep_data[] = {
  5,    // Version
  NOW,  // Timestamp
  1234, // Sleep Duration
  1111, // Deep Sleep Duration
  2222, // Fall Asleep Time
  3333, // Wakeup Time
  4444, // Active Time

  5555, // Typical sleep duration
  6666, // Typical deep sleep duration
  7777, // Typical fall asleep time
  8888, // Typical wakeup time
};

static uint32_t s_hr_zone_data[] = {
  1,   // Version
  NOW, // Timestamp
  3,   // Number of zones
  60,  // Minutes in zone 1
  30,  // Minutes in zone 2
  15,  // Minutes in zone 3
};

// Tests
////////////////////////////////////////////////////////////////

PBL_TEST(health_db, blob_db_api) {
  const char *key = "monday_sleepData";

  // insert one
  pbl_test_assert_eq(
      health_db_insert((uint8_t *)key, strlen(key), (uint8_t *)s_sleep_data, sizeof(s_sleep_data)),
      0);

  // check
  int32_t val_out;
  pbl_test_assert(
      health_db_get_typical_value(ActivityMetricSleepTotalSeconds, PBL_MONDAY, &val_out));
  pbl_test_assert_eq(val_out, s_sleep_data[SD_TypicalSleepDuration]);

  // delete
  pbl_test_assert_eq(health_db_delete((uint8_t *)key, strlen(key)), 0);

  // check
  pbl_test_assert(
      !health_db_get_typical_value(ActivityMetricSleepTotalSeconds, PBL_MONDAY, &val_out));

  // insert again
  pbl_test_assert_eq(
      health_db_insert((uint8_t *)key, strlen(key), (uint8_t *)s_sleep_data, sizeof(s_sleep_data)),
      0);

  // check
  pbl_test_assert(
      health_db_get_typical_value(ActivityMetricSleepTotalSeconds, PBL_MONDAY, &val_out));
  pbl_test_assert_eq(val_out, s_sleep_data[SD_TypicalSleepDuration]);

  // flush
  pbl_test_assert_eq(health_db_flush(), 0);

  // check
  pbl_test_assert(
      !health_db_get_typical_value(ActivityMetricSleepTotalSeconds, PBL_MONDAY, &val_out));

  // insert something with an older version (this will succeed)
  pbl_test_assert_eq(health_db_insert((uint8_t *)key, strlen(key), (uint8_t *)s_invalid_sleep_data,
                                      sizeof(s_sleep_data)),
                     0);
  // check
  pbl_test_assert(
      !health_db_get_typical_value(ActivityMetricSleepTotalSeconds, PBL_MONDAY, &val_out));
}

PBL_TEST(health_db, movement_data) {
  const char *key = "monday_movementData";
  pbl_test_assert_eq(health_db_insert((uint8_t *)key, strlen(key), (uint8_t *)s_movement_data,
                                      sizeof(s_movement_data)),
                     0);

  pbl_test_assert_eq(s_metric_updated_count, NUM_CURRENT_MOVEMENT_METRICS);

  // check typicals (not stored)
  int32_t val_out;

  pbl_test_assert(!health_db_get_typical_value(ActivityMetricStepCount, PBL_MONDAY, &val_out));

  pbl_test_assert(!health_db_get_typical_value(ActivityMetricActiveSeconds, PBL_MONDAY, &val_out));

  pbl_test_assert(
      !health_db_get_typical_value(ActivityMetricRestingKCalories, PBL_MONDAY, &val_out));

  pbl_test_assert(
      !health_db_get_typical_value(ActivityMetricActiveKCalories, PBL_MONDAY, &val_out));

  pbl_test_assert(!health_db_get_typical_value(ActivityMetricDistanceMeters, PBL_MONDAY, &val_out));
}

PBL_TEST(health_db, movement_data_keeps_what_the_watch_counted_more_of) {
  // Yesterday the watch counted 3000 of each, more than the phone has of all but two
  s_watch_history_value = 3000;
  const char *key = "sunday_movementData";
  pbl_test_assert_eq(health_db_insert((uint8_t *)key, strlen(key), (uint8_t *)s_movement_data,
                                      sizeof(s_movement_data)),
                     0);
  pbl_test_assert_eq(s_metric_updated_count, 2);
  pbl_test_assert_eq(s_metric_updated, ActivityMetricDistanceMeters);
  pbl_test_assert_eq(s_metric_updated_value, s_movement_data[MD_Distance]);

  // Today's values are the activity service's to keep, as before
  s_metric_updated_count = 0;
  key = "monday_movementData";
  pbl_test_assert_eq(health_db_insert((uint8_t *)key, strlen(key), (uint8_t *)s_movement_data,
                                      sizeof(s_movement_data)),
                     0);
  pbl_test_assert_eq(s_metric_updated_count, NUM_CURRENT_MOVEMENT_METRICS);
}

PBL_TEST(health_db, sleep_data) {
  const char *key = "monday_sleepData";
  pbl_test_assert_eq(
      health_db_insert((uint8_t *)key, strlen(key), (uint8_t *)s_sleep_data, sizeof(s_sleep_data)),
      0);

  pbl_test_assert_eq(s_metric_updated_count, NUM_CURRENT_SLEEP_METRICS);

  // check typicals
  int32_t val_out;

  pbl_test_assert(
      health_db_get_typical_value(ActivityMetricSleepTotalSeconds, PBL_MONDAY, &val_out));
  pbl_test_assert_eq(val_out, s_sleep_data[SD_TypicalSleepDuration]);

  pbl_test_assert(
      health_db_get_typical_value(ActivityMetricSleepRestfulSeconds, PBL_MONDAY, &val_out));
  pbl_test_assert_eq(val_out, s_sleep_data[SD_TypicalDeepSleepDuration]);

  pbl_test_assert(
      health_db_get_typical_value(ActivityMetricSleepEnterAtSeconds, PBL_MONDAY, &val_out));
  pbl_test_assert_eq(val_out, s_sleep_data[SD_TypicalFallAsleepTime]);

  pbl_test_assert(
      health_db_get_typical_value(ActivityMetricSleepExitAtSeconds, PBL_MONDAY, &val_out));
  pbl_test_assert_eq(val_out, s_sleep_data[SD_TypicalWakeupTime]);
}

PBL_TEST(health_db, hr_zone_data) {
  const char *key = "monday_heartRateZoneData";
  pbl_test_assert_eq(health_db_insert((uint8_t *)key, strlen(key), (uint8_t *)s_hr_zone_data,
                                      sizeof(s_hr_zone_data)),
                     0);

  pbl_test_assert_eq(s_metric_updated_count, NUM_CURRENT_HR_ZONE_METRICS);

  // check typicals (not stored)
  int32_t val_out;

  pbl_test_assert(
      !health_db_get_typical_value(ActivityMetricHeartRateZone1Minutes, PBL_MONDAY, &val_out));
  pbl_test_assert(
      !health_db_get_typical_value(ActivityMetricHeartRateZone2Minutes, PBL_MONDAY, &val_out));
  pbl_test_assert(
      !health_db_get_typical_value(ActivityMetricHeartRateZone3Minutes, PBL_MONDAY, &val_out));
}

PBL_TEST(health_db, step_averages) {
  const struct {
    const char *key;
    const char *val;
  } entries[] = {
    {
      .key = "sunday_steps",
      .val =
          "l4tHpFsFGE6UINneFPMnf2lgINlYuXlDS6xh6vizK9jbDen5mHQgWF6E8jOzBVnEdV0j2DNOzONfJbsWoSWH0QoQpPmm1NSW"
          "l4tHpFsFGE6UINneFPMnf2lgINlYuXlDS6xh6vizK9jbDen5mHQgWF6E8jOzBVnEdV0j2DNOzONfJbsWoSWH0QoQpPmm1NSW",
    },
    {
      .key = "monday_steps",
      .val =
          "Rhgc3Q7ajjydH8CA9qxVJH0FpVDjdGwwoKCLE2F55x62EZZ6MCIjUMynVq13U8vOHhaWoygDf0zwOIdAEUOrZRwvJmYVzW7J"
          "Rhgc3Q7ajjydH8CA9qxVJH0FpVDjdGwwoKCLE2F55x62EZZ6MCIjUMynVq13U8vOHhaWoygDf0zwOIdAEUOrZRwvJmYVzW7J",
    },
    {
      .key = "tuesday_steps",
      .val =
          "V6PrBVc4suqCYjLceUl6a1UXYO8qwL5w3WZY00KeGoHAcuST7OxGnMBVCEskty0q4OIdTeyyZOljrGif09kZOFldu3BjJqJO"
          "V6PrBVc4suqCYjLceUl6a1UXYO8qwL5w3WZY00KeGoHAcuST7OxGnMBVCEskty0q4OIdTeyyZOljrGif09kZOFldu3BjJqJO",
    },
    {
      .key = "wednesday_steps",
      .val =
          "wufD6hzhFUrkZkLObfn2dFKUDs0kNNWp6CFiS2XBS3spSFDQUnFLuxWPEq7Dql2HjdkVobMcOA8DiOcanhZvziN6hbteMbg8"
          "wufD6hzhFUrkZkLObfn2dFKUDs0kNNWp6CFiS2XBS3spSFDQUnFLuxWPEq7Dql2HjdkVobMcOA8DiOcanhZvziN6hbteMbg8",
    },
    {
      .key = "thursday_steps",
      .val =
          "FXKAfWwOueL4jLJfZRxzINDITxaThvFIpOrzYfgPVmqbbYoCZKkKkbgyvP1UaCEstr9WjptLszgMocgGSEsqmoipqqWdk7dq"
          "FXKAfWwOueL4jLJfZRxzINDITxaThvFIpOrzYfgPVmqbbYoCZKkKkbgyvP1UaCEstr9WjptLszgMocgGSEsqmoipqqWdk7dq",
    },
    {
      .key = "friday_steps",
      .val =
          "uxFhoWTzJxDOmyBX2g3n7wdoPKxeleBR7iwKGn7utn8qTEj0tB7aw65EEFZ5QldgAkg6lctSmamf2p95l2CpHXNgVL22hQFx"
          "uxFhoWTzJxDOmyBX2g3n7wdoPKxeleBR7iwKGn7utn8qTEj0tB7aw65EEFZ5QldgAkg6lctSmamf2p95l2CpHXNgVL22hQFx",
    },
    {
      .key = "saturday_steps",
      .val =
          "SSxw7WtwGnhobAOXwqbvGDDwElpRG6cll8CwM9Wysh01Mj0aFWxEVN0z5w7yQHt8bwiWVabrMeUUAek2J5zCoXiGIkav4cW8"
          "SSxw7WtwGnhobAOXwqbvGDDwElpRG6cll8CwM9Wysh01Mj0aFWxEVN0z5w7yQHt8bwiWVabrMeUUAek2J5zCoXiGIkav4cW8",
    },
  };

  for (int i = 0; i < PBL_ARRAY_SIZE(entries); ++i) {
    pbl_test_assert_eq(health_db_insert((uint8_t *)entries[i].key, strlen(entries[i].key),
                                        (uint8_t *)entries[i].val, strlen(entries[i].val)),
                       0);

    ActivityMetricAverages averages;
    health_db_get_typical_step_averages(i, &averages);

    int idx = i * 10;
    uint16_t val_expected = ((uint16_t *)entries[i].val)[idx];
    pbl_test_assert_eq(averages.average[idx], val_expected);
  }
}

PBL_TEST(health_db, monthly_averages) {
  int32_t val_out;

  const char *average_step_key = "average_dailySteps";
  int32_t average_steps_val = 123456;
  pbl_test_assert_eq(health_db_insert((uint8_t *)average_step_key, strlen(average_step_key),
                                      (uint8_t *)&average_steps_val, sizeof(average_steps_val)),
                     0);

  pbl_test_assert(health_db_get_monthly_average_value(ActivityMetricStepCount, &val_out));
  pbl_test_assert_eq(val_out, average_steps_val);

  const char *average_sleep_key = "average_sleepDuration";
  int32_t average_sleep_val = 654321;
  pbl_test_assert_eq(health_db_insert((uint8_t *)average_sleep_key, strlen(average_sleep_key),
                                      (uint8_t *)&average_sleep_val, sizeof(average_sleep_val)),
                     0);

  pbl_test_assert(health_db_get_monthly_average_value(ActivityMetricSleepTotalSeconds, &val_out));
  pbl_test_assert_eq(val_out, average_sleep_val);
}

PBL_TEST(health_db, notify_listeners) {
  char *key;

  s_metric_updated_count = 0;
  key = "tuesday_sleepData";
  pbl_test_assert_eq(
      health_db_insert((uint8_t *)key, strlen(key), (uint8_t *)s_sleep_data, sizeof(s_sleep_data)),
      0);
  pbl_test_assert_eq(s_metric_updated_count, NUM_CURRENT_SLEEP_METRICS);

  s_metric_updated_count = 0;
  key = "wednesday_movementData";
  pbl_test_assert_eq(health_db_insert((uint8_t *)key, strlen(key), (uint8_t *)s_movement_data,
                                      sizeof(s_movement_data)),
                     0);
  pbl_test_assert_eq(s_metric_updated_count, NUM_CURRENT_MOVEMENT_METRICS);

  s_metric_updated_count = 0;
  key = "thursday_sleepData";
  pbl_test_assert_eq(
      health_db_insert((uint8_t *)key, strlen(key), (uint8_t *)s_sleep_data, sizeof(s_sleep_data)),
      0);
  pbl_test_assert_eq(s_metric_updated_count, NUM_CURRENT_SLEEP_METRICS);

  s_metric_updated_count = 0;
  key = "friday_movementData";
  pbl_test_assert_eq(health_db_insert((uint8_t *)key, strlen(key), (uint8_t *)s_movement_data,
                                      sizeof(s_movement_data)),
                     0);
  pbl_test_assert_eq(s_metric_updated_count, NUM_CURRENT_MOVEMENT_METRICS);

  s_metric_updated_count = 0;
  key = "saturday_sleepData";
  pbl_test_assert_eq(
      health_db_insert((uint8_t *)key, strlen(key), (uint8_t *)s_sleep_data, sizeof(s_sleep_data)),
      0);
  pbl_test_assert_eq(s_metric_updated_count, NUM_CURRENT_SLEEP_METRICS);

  s_metric_updated_count = 0;
  key = "sunday_movementData";
  pbl_test_assert_eq(health_db_insert((uint8_t *)key, strlen(key), (uint8_t *)s_movement_data,
                                      sizeof(s_movement_data)),
                     0);
  pbl_test_assert_eq(s_metric_updated_count, NUM_CURRENT_MOVEMENT_METRICS);

  s_metric_updated_count = 0;
  key = "monday_movementData";
  pbl_test_assert_eq(health_db_insert((uint8_t *)key, strlen(key), (uint8_t *)s_movement_data,
                                      sizeof(s_movement_data)),
                     0);
  pbl_test_assert_eq(s_metric_updated_count, NUM_CURRENT_MOVEMENT_METRICS);

  s_metric_updated_count = 0;
  key = "monday_sleepData";
  pbl_test_assert_eq(
      health_db_insert((uint8_t *)key, strlen(key), (uint8_t *)s_sleep_data, sizeof(s_sleep_data)),
      0);
  pbl_test_assert_eq(s_metric_updated_count, NUM_CURRENT_SLEEP_METRICS);

  // Test inserting something which is more than a week old.
  // We shouldn't update our internal storage
  s_metric_updated_count = 0;
  key = "monday_movementData";
  pbl_test_assert_eq(health_db_insert((uint8_t *)key, strlen(key), (uint8_t *)s_old_movement_data,
                                      sizeof(s_old_movement_data)),
                     0);
  pbl_test_assert_eq(s_metric_updated_count, 0);

  s_metric_updated_count = 0;
  key = "monday_sleepData";
  pbl_test_assert_eq(health_db_insert((uint8_t *)key, strlen(key), (uint8_t *)s_old_sleep_data,
                                      sizeof(s_old_sleep_data)),
                     0);
  pbl_test_assert_eq(s_metric_updated_count, 0);

  // Insert something which has a future timestamp
  s_metric_updated_count = 0;
  key = "monday_movementData";
  pbl_test_assert_eq(health_db_insert((uint8_t *)key, strlen(key),
                                      (uint8_t *)s_future_movement_data, sizeof(s_movement_data)),
                     0);
  pbl_test_assert_eq(s_metric_updated_count, 0);
}

// Days of the phone's history
////////////////////////////////////////////////////////////////

//! A day of the phone's history: its fields as the phone sends them
typedef struct {
  uint32_t version;
  uint32_t day_start_utc;
  uint32_t flags;
  uint32_t steps;
  uint32_t active_kcalories;
  uint32_t resting_kcalories;
  uint32_t distance_meters;
  uint32_t active_seconds;
  uint32_t sleep_duration;
  uint32_t deep_sleep_duration;
  uint32_t sleep_start_utc;
  uint32_t sleep_end_utc;
  uint16_t deep_spans[6][2];
} DayHistory;
_Static_assert(sizeof(DayHistory) == 72, "the phone sends 72 bytes");

static DayHistory prv_day_history(int days_ago) {
  const time_t midnight = NOW - NOW % PBL_SEC_PER_DAY - days_ago * PBL_SEC_PER_DAY;
  return (DayHistory){
    .version = 1,
    .day_start_utc = midnight,
    .flags =
        ACTIVITY_PHONE_DAY_MOVEMENT | ACTIVITY_PHONE_DAY_SLEEP | ACTIVITY_PHONE_DAY_MANUAL_SLEEP,
    .steps = 4321,
    .active_kcalories = 210,
    .resting_kcalories = 1500,
    .distance_meters = 3900,
    .active_seconds = 2400,
    .sleep_duration = 5 * PBL_SEC_PER_HOUR,
    .deep_sleep_duration = PBL_SEC_PER_HOUR,
    .sleep_start_utc = midnight - PBL_SEC_PER_HOUR,
    .sleep_end_utc = midnight + 4 * PBL_SEC_PER_HOUR,
    .deep_spans = {{60, 30}, {200, 30}},
  };
}

static int prv_insert_day(const char *key, const void *val, int val_len) {
  return health_db_insert((const uint8_t *)key, strlen(key), val, val_len);
}

PBL_TEST(health_db, day_history) {
  // A day before today goes to the activity service with all it has
  const DayHistory day = prv_day_history(2);
  pbl_test_assert_eq(prv_insert_day("dayHistory_07", &day, sizeof(day)), 0);
  pbl_test_assert_eq(s_phone_days_count, 1);
  pbl_test_assert_eq(s_phone_day.days_ago, 2);
  pbl_test_assert_eq(s_phone_day.flags, day.flags);
  pbl_test_assert_eq(s_phone_day.steps, 4321);
  pbl_test_assert_eq(s_phone_day.active_kcalories, 210);
  pbl_test_assert_eq(s_phone_day.resting_kcalories, 1500);
  pbl_test_assert_eq(s_phone_day.distance_meters, 3900);
  pbl_test_assert_eq(s_phone_day.active_seconds, 2400);
  pbl_test_assert_eq(s_phone_day.sleep_seconds, 5 * PBL_SEC_PER_HOUR);
  pbl_test_assert_eq(s_phone_day.deep_sleep_seconds, PBL_SEC_PER_HOUR);
  pbl_test_assert_eq(s_phone_day.sleep_start_utc, day.sleep_start_utc);
  pbl_test_assert_eq(s_phone_day.sleep_end_utc, day.sleep_end_utc);
  pbl_test_assert_eq(s_phone_day.deep_spans.spans[0].start_min, 60);
  pbl_test_assert_eq(s_phone_day.deep_spans.spans[0].length_min, 30);
  pbl_test_assert_eq(s_phone_day.deep_spans.spans[1].start_min, 200);
  pbl_test_assert_eq(s_phone_day.deep_spans.spans[1].length_min, 30);
  pbl_test_assert_eq(s_phone_day.deep_spans.spans[2].length_min, 0);
  // Kept by the activity service, not in the health database
  pbl_test_assert_eq(s_metric_updated_count, 0);
  pbl_test_assert_eq(health_db_get_len((const uint8_t *)"dayHistory_07", 13), 0);

  // Today's, and the oldest day the watch keeps
  DayHistory other = prv_day_history(0);
  pbl_test_assert_eq(prv_insert_day("dayHistory_08", &other, sizeof(other)), 0);
  pbl_test_assert_eq(s_phone_day.days_ago, 0);
  other = prv_day_history(ACTIVITY_HISTORY_DAYS - 1);
  pbl_test_assert_eq(prv_insert_day("dayHistory_09", &other, sizeof(other)), 0);
  pbl_test_assert_eq(s_phone_day.days_ago, ACTIVITY_HISTORY_DAYS - 1);
  pbl_test_assert_eq(s_phone_days_count, 3);

  // A newer version's longer record is read as far as it is known
  uint8_t longer[sizeof(DayHistory) + 8] = {};
  memcpy(longer, &day, sizeof(day));
  pbl_test_assert_eq(prv_insert_day("dayHistory_07", longer, sizeof(longer)), 0);
  pbl_test_assert_eq(s_phone_days_count, 4);
  pbl_test_assert_eq(s_phone_day.days_ago, 2);
}

PBL_TEST(health_db, day_history_ignored) {
  // Days the watch does not keep, and records it cannot read, are taken and dropped
  DayHistory day = prv_day_history(ACTIVITY_HISTORY_DAYS);
  pbl_test_assert_eq(prv_insert_day("dayHistory_00", &day, sizeof(day)), 0);
  day = prv_day_history(-1);
  pbl_test_assert_eq(prv_insert_day("dayHistory_01", &day, sizeof(day)), 0);
  day = prv_day_history(1);
  pbl_test_assert_eq(prv_insert_day("dayHistory_02", &day, sizeof(day) - 4), 0);
  day.version = 2;
  pbl_test_assert_eq(prv_insert_day("dayHistory_02", &day, sizeof(day)), 0);
  pbl_test_assert_eq(s_phone_days_count, 0);
}

PBL_TEST(health_db, day_history_entered_kept) {
  // Yesterday's night and movement were entered on the phone: the weekday syncs leave them
  s_manual_days[0] = s_manual_days[1] = 1u << 1;
  pbl_test_assert_eq(prv_insert_day("sunday_sleepData", s_sleep_data, sizeof(s_sleep_data)), 0);
  pbl_test_assert_eq(
      prv_insert_day("sunday_movementData", s_movement_data, sizeof(s_movement_data)), 0);
  pbl_test_assert_eq(s_metric_updated_count, 0);

  // Other days' still come through
  pbl_test_assert_eq(prv_insert_day("saturday_sleepData", s_sleep_data, sizeof(s_sleep_data)), 0);
  pbl_test_assert_eq(s_metric_updated_count, NUM_CURRENT_SLEEP_METRICS);
}

PBL_TEST(health_db, day_history_not_taken_warns) {
  // A day the watch did not take in full is warned of, with why
  s_phone_day_result = ActivityPhoneDayHealthOff;
  const DayHistory day = prv_day_history(2);
  pbl_test_assert_eq(prv_insert_day("dayHistory_07", &day, sizeof(day)), 0);
  pbl_test_assert_eq(s_warnings, 1);
  pbl_test_assert(strstr(s_last_warning, "Phone day 2 ago dropped: Health is off, 0 more since"));

  // Those soon after it are counted in the next warning, not each warned of
  pbl_test_assert_eq(prv_insert_day("dayHistory_07", &day, sizeof(day)), 0);
  s_phone_day_result = ActivityPhoneDayDeepWithoutSleep;
  pbl_test_assert_eq(prv_insert_day("dayHistory_07", &day, sizeof(day)), 0);
  pbl_test_assert_eq(s_warnings, 1);
  s_uptime_ticks += 10 * PBL_SEC_PER_MIN * PBL_TICK_HZ;
  const DayHistory too_old = prv_day_history(ACTIVITY_HISTORY_DAYS);
  pbl_test_assert_eq(prv_insert_day("dayHistory_00", &too_old, sizeof(too_old)), 0);
  pbl_test_assert_eq(s_warnings, 2);
  pbl_test_assert(
      strstr(s_last_warning, "Phone day 30 ago dropped: not a day kept, time zone?, 2 more since"));

  // Partly taken
  s_uptime_ticks += 10 * PBL_SEC_PER_MIN * PBL_TICK_HZ;
  pbl_test_assert_eq(prv_insert_day("dayHistory_07", &day, sizeof(day)), 0);
  pbl_test_assert(strstr(s_last_warning, "Phone day 2 ago partly taken: deep sleep without sleep"));

  // A day taken in full is not warned of
  s_uptime_ticks += 10 * PBL_SEC_PER_MIN * PBL_TICK_HZ;
  s_phone_day_result = ActivityPhoneDayTaken;
  pbl_test_assert_eq(prv_insert_day("dayHistory_07", &day, sizeof(day)), 0);
  pbl_test_assert_eq(s_warnings, 3);
}
