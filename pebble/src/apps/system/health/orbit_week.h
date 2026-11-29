/* SPDX-FileCopyrightText: 2026 Core Devices LLC */
/* SPDX-License-Identifier: Apache-2.0 */

#pragma once

//! @file orbit_week.h
//! The week of a section of the round Health app: a row a day below the banner the sidebar turns
//! into, the most recent day on top, each a pill filling with the day's value.

#include "data.h"
#include "orbit_card.h"

#include <pbl/util/units.h>

#include <pebble/applib/graphics/gdraw_command_image.h>
#include <pebble/applib/graphics/graphics.h>
#include <pebble/applib/ui/menu_layer_round.h>

//! Rows the week shows, a week of days
#define HEALTH_ORBIT_WEEK_NUM_ROWS PBL_DAY_PER_WEEK
//! Days the list of the week scrolls through, all the watch keeps
#define HEALTH_ORBIT_WEEK_NUM_DAYS HEALTH_DATA_NUM_DAYS
//! Rows drawn, one more than shows as the days scroll by
#define HEALTH_ORBIT_WEEK_DRAWN_ROWS (HEALTH_ORBIT_WEEK_NUM_ROWS + 1)

//! Whether a section has a week to show
bool health_orbit_week_has_section(HealthOrbitSection section);

//! The pill of each row where it rests
void health_orbit_week_get_rest_rows(MenuRoundShape rows_out[HEALTH_ORBIT_WEEK_NUM_ROWS]);

//! Draws the week of \a section, each row in the pill \a rows has for it, its text showing as far
//! as the pill has grown, and the line above them \a header_offset_y below where it rests. The line
//! has the average of the week, however far back the rows have scrolled.
//! @param first_day The day of the first row, how many days before today
//! @param rows_clip Where the rows show, or nullptr for anywhere
//! @param highlight The pill the selection's outline goes round, over the rows, or nullptr
//! @param crown The crown to put by the best day, or nullptr
void health_orbit_week_draw(GContext *ctx, HealthOrbitSection section, HealthData *health_data,
                            int first_day, const MenuRoundShape rows[HEALTH_ORBIT_WEEK_DRAWN_ROWS],
                            const GRect *rows_clip, int16_t header_offset_y,
                            const MenuRoundShape *highlight, GDrawCommandImage *crown,
                            void *i18n_owner);
