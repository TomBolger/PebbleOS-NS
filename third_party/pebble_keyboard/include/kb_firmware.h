/* SPDX-FileCopyrightText: 2026 Tom Bolger */
/* SPDX-License-Identifier: Apache-2.0 */

// What pebble-keyboard takes from PebbleOS: applib's calls, which it shares with the SDK's, and
// the few that differ. The keyboard includes this when built with KEYBOARD_FIRMWARE: its public
// header for the types, and kb_platform.h, with KB_IMPLEMENTATION, for the rest.

#include <pebble/applib/graphics/gtypes.h>
#include <pebble/applib/ui/window.h>

#if defined(KB_IMPLEMENTATION) && !defined(KB_FIRMWARE_IMPLEMENTATION_H)
#define KB_FIRMWARE_IMPLEMENTATION_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include <applib/applib_malloc.auto.h>
#include <pebble/applib/app_timer.h>
#include <pebble/applib/fonts/fonts.h>
#include <pebble/applib/graphics/gpath.h>
#include <pebble/applib/graphics/graphics.h>
#include <pebble/applib/graphics/text.h>
#include <pebble/applib/platform.h>
#include <pebble/applib/touch_service.h>
#include <pebble/applib/ui/layer.h>
#include <pebble/applib/ui/vibes.h>
#include <pebble/syscall/syscall.h>
#include <pebble/ui/system_ui.h>
#include <resource/resource_ids.auto.h>

// The SDK's signatures take a GRect by value and return it; applib has variants that match them
#define layer_get_bounds(layer)         layer_get_bounds_by_value(layer)
#define layer_set_bounds(layer, bounds) layer_set_bounds_by_value((layer), (bounds))
// Measured in the task's own context: applib's app_ variant takes the app's, also on Main
#define graphics_text_layout_get_content_size(text, font, box, overflow, align)                  \
  graphics_text_layout_get_max_used_size(graphics_context_get_current_context(), (text), (font), \
                                         (box), (overflow), (align), NULL)
#define graphics_fill_rect(ctx, rect, radius, corners) \
  graphics_fill_round_rect_by_value((ctx), (rect), (radius), (corners))
#define graphics_draw_round_rect(ctx, rect, radius) \
  graphics_draw_round_rect_by_value((ctx), (rect), (radius))

#define KB_SUPPORTED 1
#define KB_HAS_WORDS 1
#define KB_ROUND     PBL_ROUND
// The firmware hosts the keyboard layer in windows of its own, so has no keyboard window
#define KB_WINDOW 0

#define kb_alloc(size) applib_malloc(size)
#define kb_free(ptr)   applib_free(ptr)

//! The word list is a system resource
static inline size_t kb_data_read(uint32_t offset, void *buffer, size_t size) {
  return sys_resource_load_range(SYSTEM_APP, RESOURCE_ID_KB_WORDS, offset, buffer, size);
}

static inline bool kb_touch_is_wake_only(const TouchEvent *event) {
  return event->non_navigational;
}

#endif
