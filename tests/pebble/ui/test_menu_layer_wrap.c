/* SPDX-FileCopyrightText: 2026 Core Devices LLC */
/* SPDX-License-Identifier: Apache-2.0 */

#include <applib/graphics/graphics.h>
#include <applib/ui/click.h>
#include <applib/ui/list_wrap.h>
#include <applib/ui/menu_layer.h>
#include <applib/ui/menu_layer_private.h>
#include <applib/ui/window.h>
#include <clar.h>
#include <stubs_compiled_with_legacy2_sdk.h>

// Stubs for what these tests never draw or click
/////////////////////

GDrawState graphics_context_get_drawing_state(GContext *ctx) {
  return ctx->draw_state;
}
void graphics_context_set_drawing_state(GContext *ctx, GDrawState draw_state) {
  ctx->draw_state = draw_state;
}
void graphics_fill_radial_capped_internal(GContext *ctx, GPoint center, uint16_t radius_inner,
                                          uint16_t radius_outer, int32_t angle_start,
                                          int32_t angle_end) {
}
int16_t menu_cell_basic_cell_height(void) {
  return 44;
}
void menu_text_scroll_layer_deinit(const Layer *content_layer) {
}
GBitmap *shadow_get_top(void) {
  return nullptr;
}
GBitmap *shadow_get_bottom(void) {
  return nullptr;
}
void graphics_draw_bitmap_in_rect(GContext *ctx, const GBitmap *bitmap, const GRect *rect) {
}
void window_set_click_context(ButtonId button_id, void *context) {
}
void window_set_click_config_provider_with_context(Window *window, ClickConfigProvider provider,
                                                   void *context) {
}
void window_long_click_subscribe(ButtonId button_id, uint16_t delay_ms, ClickHandler down_handler,
                                 ClickHandler up_handler) {
}
void window_single_click_subscribe(ButtonId button_id, ClickHandler handler) {
}
void window_single_repeating_click_subscribe(ButtonId button_id, uint16_t repeat_interval_ms,
                                             ClickHandler handler) {
}

// Not declared in menu_layer.h; normally reached via the window click config
extern void menu_up_click_handler(ClickRecognizerRef recognizer, void *context);
extern void menu_down_click_handler(ClickRecognizerRef recognizer, void *context);

// The private part of the wrap state the tests look at, see menu_layer.c
typedef struct MenuLayerWrap {
  ListWrap list_wrap;
} MenuLayerWrap;

#define NUM_ROWS 10

static uint16_t s_num_rows;

static uint16_t prv_get_num_rows(MenuLayer *menu_layer, uint16_t section_index, void *context) {
  return s_num_rows;
}

static void prv_draw_row(GContext *ctx, const Layer *cell_layer, MenuIndex *cell_index,
                         void *context) {
}

static MenuLayer s_menu_layer;

void test_menu_layer_wrap__initialize(void) {
  s_num_rows = NUM_ROWS;
  menu_layer_init(&s_menu_layer, &GRect(0, 0, PBL_DISPLAY_WIDTH, PBL_DISPLAY_HEIGHT));
  menu_layer_set_callbacks(&s_menu_layer, nullptr,
                           &(MenuLayerCallbacks){
                             .draw_row = prv_draw_row,
                             .get_num_rows = prv_get_num_rows,
                           });
  menu_layer_set_scroll_wrap_around(&s_menu_layer, true);
}

void test_menu_layer_wrap__cleanup(void) {
  menu_layer_deinit(&s_menu_layer);
}

static int16_t prv_offset(void) {
  return scroll_layer_get_content_offset(&s_menu_layer.scroll_layer).y;
}

//! Where the highlight is on screen
static int16_t prv_highlight_y(void) {
  return s_menu_layer.inverter.layer.frame.origin.y + prv_offset();
}

void test_menu_layer_wrap__down_past_the_last_row_carries_on_round(void) {
  menu_layer_set_selected_index(&s_menu_layer, MenuIndex(0, NUM_ROWS - 1), MenuRowAlignCenter,
                                false);
  const int16_t from_offset = prv_offset();
  const int16_t from_highlight_y = prv_highlight_y();

  menu_down_click_handler(nullptr, &s_menu_layer);

  // The first row is selected and the list rests where it does with it, right away
  cl_assert_equal_i(menu_layer_get_selected_index(&s_menu_layer).row, 0);
  cl_assert(prv_offset() > from_offset);
  // The wrap draws it from where it was, moving it up round the loop
  cl_assert(s_menu_layer.wrap != nullptr);
  const ListWrapLaps *laps = &s_menu_layer.wrap->list_wrap.laps;
  cl_assert(laps->from_shift > 0);
  cl_assert_equal_i(prv_offset() + laps->from_shift + laps->loop, from_offset);
  // The highlight starts on the row left, as it was on screen
  cl_assert_equal_i(prv_highlight_y(), from_highlight_y);

  // Any other move lands it first
  menu_layer_set_selected_next(&s_menu_layer, false, MenuRowAlignCenter, false);
  cl_assert(s_menu_layer.wrap == nullptr);
  cl_assert_equal_i(menu_layer_get_selected_index(&s_menu_layer).row, 1);
}

void test_menu_layer_wrap__up_past_the_first_row_is_the_mirror(void) {
  const int16_t from_offset = prv_offset();
  const int16_t from_highlight_y = prv_highlight_y();

  menu_up_click_handler(nullptr, &s_menu_layer);

  cl_assert_equal_i(menu_layer_get_selected_index(&s_menu_layer).row, NUM_ROWS - 1);
  cl_assert(prv_offset() < from_offset);
  cl_assert(s_menu_layer.wrap != nullptr);
  const ListWrapLaps *laps = &s_menu_layer.wrap->list_wrap.laps;
  cl_assert(laps->from_shift < 0);
  cl_assert_equal_i(prv_offset() + laps->from_shift + laps->loop, from_offset);
  cl_assert_equal_i(prv_highlight_y(), from_highlight_y);

  // Deinit lands it too
  menu_layer_deinit(&s_menu_layer);
  cl_assert(s_menu_layer.wrap == nullptr);
  test_menu_layer_wrap__initialize();
}

void test_menu_layer_wrap__ends_stop_without_wrap_around(void) {
  menu_layer_set_scroll_wrap_around(&s_menu_layer, false);
  menu_up_click_handler(nullptr, &s_menu_layer);
  cl_assert_equal_i(menu_layer_get_selected_index(&s_menu_layer).row, 0);
  cl_assert(s_menu_layer.wrap == nullptr);
}

//! Selects \a row as it rests and gives the content offset the list rests at with it
static int16_t prv_rest_offset(uint16_t row) {
  menu_layer_set_selected_index(&s_menu_layer, MenuIndex(0, row), MenuRowAlignCenter, false);
  return prv_offset();
}

//! Whether a list of \a num_rows rests in one place whatever is selected
static bool prv_list_stays_put(uint16_t num_rows) {
  s_num_rows = num_rows;
  menu_layer_reload_data(&s_menu_layer);
  const int16_t first = prv_rest_offset(0);
  for (uint16_t row = 1; row < num_rows; row++) {
    if (prv_rest_offset(row) != first) {
      return false;
    }
  }
  return true;
}

//! Wraps a list of \a num_rows past its last row and back, checking that it bounces if, and only
//! if, it rests in one place
static void prv_check_wrap(uint16_t num_rows) {
  const bool stays_put = prv_list_stays_put(num_rows);
  for (int down = 0; down < 2; down++) {
    const uint16_t from_row = down ? (num_rows - 1) : 0;
    const uint16_t to_row = down ? 0 : (num_rows - 1);
    menu_layer_set_selected_index(&s_menu_layer, MenuIndex(0, from_row), MenuRowAlignCenter, false);
    const int16_t from_offset = prv_offset();
    const int16_t from_highlight_y = prv_highlight_y();

    (down ? menu_down_click_handler : menu_up_click_handler)(nullptr, &s_menu_layer);

    cl_assert_equal_i(menu_layer_get_selected_index(&s_menu_layer).row, to_row);
    cl_assert(s_menu_layer.wrap != nullptr);
    const ListWrapLaps laps = s_menu_layer.wrap->list_wrap.laps;
    cl_assert_equal_b(list_wrap_bounces(laps), stays_put);
    // Either way the list starts where it was, and the highlight on the row left
    cl_assert_equal_i(prv_offset() + laps.from_shift + (stays_put ? 0 : laps.loop), from_offset);
    cl_assert_equal_i(prv_highlight_y(), from_highlight_y);
    if (stays_put) {
      // The rows stay put and the highlight goes straight to the row at the other end
      cl_assert_equal_i(prv_offset(), from_offset);
      cl_assert_equal_i(laps.from_shift, 0);
    }
    list_wrap_stop(&s_menu_layer.wrap->list_wrap);
    cl_assert(s_menu_layer.wrap == nullptr);
    cl_assert_equal_i(s_menu_layer.inverter.layer.frame.origin.y, s_menu_layer.selection.y);
  }
}

void test_menu_layer_wrap__bounces_exactly_when_the_list_rests_in_one_place(void) {
  // Short lists rest in one place and bounce, longer ones scroll and go round
  cl_assert(prv_list_stays_put(2));
  cl_assert(!prv_list_stays_put(NUM_ROWS));
  for (uint16_t num_rows = 2; num_rows <= NUM_ROWS; num_rows++) {
    prv_check_wrap(num_rows);
  }
}

void test_menu_layer_wrap__the_longest_list_that_fits_bounces(void) {
  // The longest list that rests in one place, filling the frame as far as it can, bounces; a row
  // more and it scrolls, and goes round
  uint16_t longest = 2;
  while (prv_list_stays_put(longest + 1)) {
    longest++;
  }
  cl_assert(prv_list_stays_put(longest));
  prv_check_wrap(longest);
  cl_assert(!prv_list_stays_put(longest + 1));
  prv_check_wrap(longest + 1);
}
