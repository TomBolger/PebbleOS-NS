/* SPDX-FileCopyrightText: 2026 Core Devices LLC */
/* SPDX-License-Identifier: Apache-2.0 */

#pragma once

#include <stdint.h>

//! Round lists start under a banner: the cap of a circle hanging from above the screen, like the
//! one on a notification card. It pushes the first notification from the first row position,
//! where the rim narrows it, into the second.

//! Smallest cap, when headers above the first notification take the room.
#define NOTIFICATIONS_BANNER_MIN_HEIGHT 30

//! Height of the cap, so that the first notification, under `leading_height` of headers, starts
//! where the second row does: one row above the row that rests in the middle of the screen.
int16_t notifications_banner_height(int16_t display_height, int16_t cell_height,
                                    int16_t leading_height);

//! Distance from the top of the list to the middle of the circle that makes a cap this high.
int16_t notifications_banner_center_y(int16_t cap_height, int16_t radius);
