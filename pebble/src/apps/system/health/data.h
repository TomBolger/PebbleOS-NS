/* SPDX-FileCopyrightText: 2024 Google LLC */
/* SPDX-License-Identifier: Apache-2.0 */

#pragma once

#include <pbl/util/units.h>

#include <pebble/applib/platform.h>
#include <pebble/services/activity/activity.h>

typedef struct {
  int32_t sum;
  int32_t avg;
  int32_t max;
} BasicHealthStats;

typedef struct {
  BasicHealthStats weekday;
  BasicHealthStats weekend;
  BasicHealthStats daily;
} WeeklyStats;

//! The Health app of the cards chosen on the orbit, round and on colour rect displays, for which
//! the health data also finds when the walks and the deep sleep were; the stock cards elsewhere
#define HEALTH_ORBIT_VIEW (PBL_ROUND || PBL_COLOR)

typedef struct HealthData HealthData;

//! Days the health data has the history of, today and the days before it: all the watch keeps
#define HEALTH_DATA_NUM_DAYS ACTIVITY_HISTORY_DAYS

//! A stretch of a day's value, from how much of it there was when the stretch began to how much
//! there was when it ended
typedef struct HealthSpan {
  uint16_t from;
  uint16_t to;
} HealthSpan;

//! Most stretches a day keeps of a kind, the closest ones merged past it
#define HEALTH_DATA_MAX_SPANS 6

//! Stretches of a day's value, in the order they happened
typedef struct HealthSpans {
  uint8_t count;
  HealthSpan spans[HEALTH_DATA_MAX_SPANS];
} HealthSpans;

//! Days the walks are read for, today and the days of the week before it: the minute file they
//! are found in holds about five and a half days of minutes
#define HEALTH_DATA_WALK_DAYS 7

//! What the round cards show of a day
typedef struct HealthDayData {
  //! How many days before today the day is
  int days_ago;
  int32_t steps;
  //! Typical steps of the day's weekday: by now for today, over the whole day before it
  int32_t typical_steps_by_now;
  int32_t typical_steps;
  int32_t distance_meters;
  int32_t active_seconds;
  int32_t calories;
  //! Sleep of the night that ended on the day, and its deep sleep
  int32_t sleep;
  int32_t deep_sleep;
  //! When the night's sleep started and ended, in seconds from midnight of the day, 0 if unknown
  int32_t sleep_start;
  int32_t sleep_end;
  //! Typical sleep of a night ending on the day's weekday
  int32_t typical_sleep;
  //! The day's walks and runs, in its steps, as far as the watch has its minutes, none for a day
  //! before the week
  HealthSpans walks;
  //! The night's deep sleep, in minutes of its sleep, if the watch kept when it came
  HealthSpans deep_sleep_spans;
} HealthDayData;

//! What the workout going on is at
typedef enum HealthWorkoutState {
  //! No workout, nor a walk or run the watch has detected
  HealthWorkoutStateNone,
  //! A walk, run or open workout the watch detected and is still going on, not yet a workout
  HealthWorkoutStateDetected,
  HealthWorkoutStateRunning,
  HealthWorkoutStatePaused,
} HealthWorkoutState;

//! The workout going on, or the session the watch detected
typedef struct HealthWorkoutData {
  HealthWorkoutState state;
  ActivitySessionType type;
  //! Whether the watch detected it, as far as the health data has seen it go from a detected
  //! session to a workout
  bool auto_detected;
  //! Time it has gone on, without its pauses
  int32_t duration_s;
  int32_t distance_m;
  int32_t steps;
  int32_t active_kcal;
  //! The detected session, to turn into a workout
  ActivitySession session;
} HealthWorkoutData;

////////////////////////////////////////////////////////////////////////////////////////////////////
// API Functions
//

//! Create a health data structure
//! @return A pointer to the new HealthData structure
HealthData *health_data_create(void);

//! Destroy a health data structure
//! @param health_data A pointer to an existing health data structure
void health_data_destroy(HealthData *health_data);

//! Fetch the current activity data from the system
//! @param health_data A pointer to the health data to use
void health_data_update(HealthData *health_data);

//! Fetch only the data required to display the initial card.
//! This helps reduce lag when opening the app
//! @param health_data A pointer to the health data to use
void health_data_update_quick(HealthData *health_data);

//! Fetch the current data for step derived metrics (distance, active time, calories)
//! @param health_data A pointer to the health data to use
void health_data_update_step_derived_metrics(HealthData *health_data);

//! Update the number of steps the user has taken today
//! @param health_data A pointer to the health data to use
//! @param new_steps the new value of the steps for today
void health_data_update_steps(HealthData *health_data, uint32_t new_steps);

//! Update the number of seconds the user has slept today
//! @param health_data A pointer to the health data to use
//! @param new_sleep the new value of the seconds of sleep today
//! @param new_deep_sleep the new value of the seconds of deep sleep today
void health_data_update_sleep(HealthData *health_data, uint32_t new_sleep, uint32_t new_deep_sleep);

//! Update the current HR BPM
//! @param health_data A pointer to the health data to use
void health_data_update_current_bpm(HealthData *health_data);

//! Get the current step count
//! @param health_data A pointer to the health data to use
//! @return the current step count
int32_t health_data_current_steps_get(HealthData *health_data);

//! Get the historical step data
//! @param health_data A pointer to the health data to use
//! @return A pointer to historical step data
int32_t *health_data_steps_get(HealthData *health_data);

//! Get the current distance traveled in meters
//! @param health_data A pointer to the health data to use
//! @return the current distance traveled in meters
int32_t health_data_current_distance_meters_get(HealthData *health_data);

//! Get the current calories
//! @param health_data A pointer to the health data to use
//! @return the current calories
int32_t health_data_current_calories_get(HealthData *health_data);

//! Get current number of steps that should be taken by this time today
//! @param health_data A pointer to the health data to use
//! @return The integer number of steps that should be taken by this time today
int32_t health_data_steps_get_current_average(HealthData *health_data);

//! Get the minute-of-day of the latest completed step-average bin. Reflects the
//! value cached by the most recent health_data_steps_get_current_average() call.
//! @param health_data A pointer to the health data to use
//! @return The minute-of-day (0..1439) of the latest completed step-average bin
int32_t health_data_steps_get_current_average_minute(HealthData *health_data);

//! Get the step average for the current day of the week
//! @param health_data A pointer to the health data to use
//! @return An integer value for the number of steps that are typically taken on this week day
int32_t health_data_steps_get_cur_wday_average(HealthData *health_data);

//! Get the step average over the past month
//! @param health_data A pointer to the health data to use
//! @return An integer value for the average number of steps that we taken over the past month
int32_t health_data_steps_get_monthly_average(HealthData *health_data);

//! Get the historical sleep data
//! @param health_data A pointer to the health data to use
//! @return A pointer to historical sleep data
int32_t *health_data_sleep_get(HealthData *health_data);

//! Get last night's sleep length, none if there was no sleep in the night that ended today
//! @param health_data A pointer to the health data to use
//! @return last night's sleep length
int32_t health_data_current_sleep_get(HealthData *health_data);

//! Gets the typical sleep duration for the current weekday
int32_t health_data_sleep_get_cur_wday_average(HealthData *health_data);

//! Get the current deep sleep data
//! @param health_data A pointer to the health data to use
//! @return the current deep sleep length
int32_t health_data_current_deep_sleep_get(HealthData *health_data);

//! Get what the round cards show of a day, from today to HEALTH_DATA_NUM_DAYS - 1 days before it.
//! Today's is what the health data has; a day before it reads its history and typical values.
//! @param health_data A pointer to the health data to use
//! @param days_ago How many days before today the day is
//! @param[out] day_out What the round cards show of the day
void health_data_day_get(HealthData *health_data, int days_ago, HealthDayData *day_out);

//! Reads today's walks and runs again if there have been steps since they were last read, and
//! forgets those of the days before it once it is a new day
//! @param health_data A pointer to the health data to use
void health_data_update_walks(HealthData *health_data);

//! Reads the walks and runs of the days of the week before today not yet read
//! @param health_data A pointer to the health data to use
void health_data_read_week_walks(HealthData *health_data);

//! Get the walks and runs of a day of the week as read
//! @param health_data A pointer to the health data to use
//! @param days_ago How many days before today the day is, less than HEALTH_DATA_WALK_DAYS
//! @return The day's walks and runs, nullptr if not read
const HealthSpans *health_data_walks_get(HealthData *health_data, int days_ago);

//! Reads when the deep sleep of the nights before last night came, once a day
//! @param health_data A pointer to the health data to use
void health_data_read_past_deep_sleep(HealthData *health_data);

//! Get the deep sleep of a night of health_data_sleep_get()
//! @param health_data A pointer to the health data to use
//! @param days_ago How many days before today the night ended
//! @return Its deep sleep in minutes of its sleep, none if the watch did not keep when it came,
//! nullptr past the history or for a night before last night not yet read
const HealthSpans *health_data_deep_sleep_spans_get(HealthData *health_data, int days_ago);

//! Read the workout going on from the workout service, or else the walk, run or open workout the
//! watch has detected and is still going on
//! @param health_data A pointer to the health data to use
void health_data_update_workout(HealthData *health_data);

//! Get the workout going on as last read
//! @param health_data A pointer to the health data to use
//! @return The workout, its state none if there is none
const HealthWorkoutData *health_data_workout_get(HealthData *health_data);

//! Get the sleep average over the past month
//! @param health_data A pointer to the health data to use
//! @return The average daily sleep over the past month
int32_t health_data_sleep_get_monthly_average(HealthData *health_data);

// Get the sleep start time
int32_t health_data_sleep_get_start_time(HealthData *health_data);

// Get the sleep end time
int32_t health_data_sleep_get_end_time(HealthData *health_data);

// Get the typical sleep start time
int32_t health_data_sleep_get_typical_start_time(HealthData *health_data);

// Get the typical sleep end time
int32_t health_data_sleep_get_typical_end_time(HealthData *health_data);

// Get the number of sleep sessions
int32_t health_data_sleep_get_num_sessions(HealthData *health_data);

// Get today's sleep sessions
ActivitySession *health_data_sleep_get_sessions(HealthData *health_data);

// Get current BPM
uint32_t health_data_hr_get_current_bpm(HealthData *health_data);

// Get resting BPM
uint32_t health_data_hr_get_resting_bpm(HealthData *health_data);

// Get HR last updated timestamp
time_t health_data_hr_get_last_updated_timestamp(HealthData *health_data);

// Get number of minutes in Zone 1
int32_t health_data_hr_get_zone1_minutes(HealthData *health_data);

// Get number of minutes in Zone 2
int32_t health_data_hr_get_zone2_minutes(HealthData *health_data);

// Get number of minutes in Zone 3
int32_t health_data_hr_get_zone3_minutes(HealthData *health_data);

//! Read today's heart rate for each minute of the local day
//! @param minute_bpm Filled with PBL_MIN_PER_DAY entries, 0 where there is no reading
//! @return Number of minutes of today so far, including the current one
uint16_t health_data_hr_get_today_bpm(uint8_t *minute_bpm);

//! Adds a stretch to stretches in the order they happened, merged with those it touches, and the
//! two closest merged if there are then too many
void health_data_spans_add(HealthSpans *spans, int32_t from, int32_t to);

//! Finds the walks and runs in the steps of each minute of a day as the activity algorithm detects
//! them, at least 10 minutes of 40 steps or more a minute, without 8 minutes in a row below that
//! @param minute_steps The steps of each minute of the day, in order
//! @param num_minutes Number of minutes in \a minute_steps
//! @param day_steps The day's steps, which the minutes' are scaled down to if they have more
//! @param day_over Whether the day is over: the steps the minutes lack came before them, as the
//! watch drops a day's first minutes, rather than after them, as it is yet to store today's last
//! @param[out] walks_out Each walk or run, from the day's steps before it to those by its end
void health_data_find_walks(const uint8_t *minute_steps, uint32_t num_minutes, int32_t day_steps,
                            bool day_over, HealthSpans *walks_out);

//! Health data model, defined once the types it holds are
struct HealthData {
  //!< Current step / activity info
  int32_t step_data[HEALTH_DATA_NUM_DAYS]; //!< Step history for today and the days before it
  int32_t current_distance_meters;
  int32_t current_calories;
  int32_t current_active_seconds;

  //!< Typical step info
  ActivityMetricAverages step_averages;   //!< The step averages for the current day
  int32_t current_step_average;           //!< The current step average so far
  int32_t step_average_last_updated_time; //!< The time at which current_step_average was updated

  int32_t monthly_step_average;

  int32_t sleep_data[HEALTH_DATA_NUM_DAYS];      //!< Sleep history of the nights ending each day
  int32_t typical_sleep;                         //! Typical sleep for the current week day
  int32_t deep_sleep;                            //!< Amount of deep sleep last night
  int32_t deep_sleep_data[HEALTH_DATA_NUM_DAYS]; //!< Deep sleep history of those nights

  int32_t sleep_start;         //!< When the user went to sleep (seconds after midnight)
  int32_t sleep_end;           //!< When the user woke up (seconds after midnight)
  int32_t typical_sleep_start; //!< When the user typically goes to sleep
  int32_t typical_sleep_end;   //!< When the user typically wakes up

  int32_t monthly_sleep_average;

  uint32_t num_activity_sessions; //!< Number of activity sessions returned by the API
  ActivitySession activity_sessions[ACTIVITY_MAX_ACTIVITY_SESSIONS_COUNT]; //!< Activity sessions

  int32_t current_hr_bpm; //!< Current BPM
  int32_t resting_hr_bpm; //!< Resting BPM
  time_t hr_last_updated; //!< Time at which HR data was last updated

  HealthWorkoutData workout; //!< The workout going on

#if HEALTH_ORBIT_VIEW
  HealthSpans walks[HEALTH_DATA_WALK_DAYS]; //!< Walks and runs of today and the days before it
  uint8_t walks_read;                       //!< Bit per day of those read
  time_t walks_midnight;                    //!< Today's midnight when they were read
  int32_t walks_steps;                      //!< Today's steps when its walks were read
  HealthSpans deep_sleep_spans[HEALTH_DATA_NUM_DAYS]; //!< Deep sleep of the nights of sleep_data
  time_t deep_sleep_midnight; //!< Today's midnight when the nights before last were read
#endif

  int32_t hr_zone1_minutes;
  int32_t hr_zone2_minutes;
  int32_t hr_zone3_minutes;
};
