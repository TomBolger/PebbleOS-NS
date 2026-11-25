/* SPDX-FileCopyrightText: 2026 Core Devices LLC */
/* SPDX-License-Identifier: Apache-2.0 */

#include <pbl/util/math.h>

#include <pbl_test.h>
#include <pebble/applib/graphics/graphics.h>
#include <pebble/applib/ui/click.h>
#include <pebble/applib/ui/list_wrap.h>
#include <pebble/applib/ui/menu_layer.h>
#include <pebble/applib/ui/menu_layer_private.h>
#include <pebble/applib/ui/window.h>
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

PBL_TEST_SETUP(menu_layer_wrap) {
  s_num_rows = NUM_ROWS;
  menu_layer_init(&s_menu_layer, &GRect(0, 0, PBL_DISPLAY_WIDTH, PBL_DISPLAY_HEIGHT));
  menu_layer_set_callbacks(&s_menu_layer, nullptr,
                           &(MenuLayerCallbacks){
                             .draw_row = prv_draw_row,
                             .get_num_rows = prv_get_num_rows,
                           });
  menu_layer_set_scroll_wrap_around(&s_menu_layer, true);
}

PBL_TEST_TEARDOWN(menu_layer_wrap) {
  menu_layer_deinit(&s_menu_layer);
}

static int16_t prv_offset(void) {
  return scroll_layer_get_content_offset(&s_menu_layer.scroll_layer).y;
}

//! Where the highlight is on screen
static int16_t prv_highlight_y(void) {
  return s_menu_layer.inverter.layer.frame.origin.y + prv_offset();
}

PBL_TEST(menu_layer_wrap, down_past_the_last_row_carries_on_round) {
  menu_layer_set_selected_index(&s_menu_layer, MenuIndex(0, NUM_ROWS - 1), MenuRowAlignCenter,
                                false);
  const int16_t from_offset = prv_offset();
  const int16_t from_highlight_y = prv_highlight_y();

  menu_down_click_handler(nullptr, &s_menu_layer);

  // The first row is selected and the list rests where it does with it, right away
  pbl_test_assert_eq(menu_layer_get_selected_index(&s_menu_layer).row, 0);
  pbl_test_assert(prv_offset() > from_offset);
  // The wrap draws it from where it was, moving it up round the loop
  pbl_test_assert(s_menu_layer.wrap != nullptr);
  const ListWrapLaps *laps = &s_menu_layer.wrap->list_wrap.laps;
  pbl_test_assert(laps->from_shift > 0);
  pbl_test_assert_eq(prv_offset() + laps->from_shift + laps->loop, from_offset);
  // The highlight starts on the row left, as it was on screen
  pbl_test_assert_eq(prv_highlight_y(), from_highlight_y);

  // Any other move lands it first
  menu_layer_set_selected_next(&s_menu_layer, false, MenuRowAlignCenter, false);
  pbl_test_assert(s_menu_layer.wrap == nullptr);
  pbl_test_assert_eq(menu_layer_get_selected_index(&s_menu_layer).row, 1);
}

PBL_TEST(menu_layer_wrap, up_past_the_first_row_is_the_mirror) {
  const int16_t from_offset = prv_offset();
  const int16_t from_highlight_y = prv_highlight_y();

  menu_up_click_handler(nullptr, &s_menu_layer);

  pbl_test_assert_eq(menu_layer_get_selected_index(&s_menu_layer).row, NUM_ROWS - 1);
  pbl_test_assert(prv_offset() < from_offset);
  pbl_test_assert(s_menu_layer.wrap != nullptr);
  const ListWrapLaps *laps = &s_menu_layer.wrap->list_wrap.laps;
  pbl_test_assert(laps->from_shift < 0);
  pbl_test_assert_eq(prv_offset() + laps->from_shift + laps->loop, from_offset);
  pbl_test_assert_eq(prv_highlight_y(), from_highlight_y);

  // Deinit lands it too
  menu_layer_deinit(&s_menu_layer);
  pbl_test_assert(s_menu_layer.wrap == nullptr);
  test_menu_layer_wrap__setup();
}

PBL_TEST(menu_layer_wrap, ends_stop_without_wrap_around) {
  menu_layer_set_scroll_wrap_around(&s_menu_layer, false);
  menu_up_click_handler(nullptr, &s_menu_layer);
  pbl_test_assert_eq(menu_layer_get_selected_index(&s_menu_layer).row, 0);
  pbl_test_assert(s_menu_layer.wrap == nullptr);
}

//! Selects \a row as it rests and gives the content offset the list rests at with it
static int16_t prv_rest_offset(uint16_t row) {
  menu_layer_set_selected_index(&s_menu_layer, MenuIndex(0, row), MenuRowAlignCenter, false);
  return prv_offset();
}

//! Reloads the list with \a num_rows and gives whether it is longer than its frame
static bool prv_list_is_longer(uint16_t num_rows) {
  s_num_rows = num_rows;
  menu_layer_reload_data(&s_menu_layer);
  return scroll_layer_get_content_size(&s_menu_layer.scroll_layer).h >
         s_menu_layer.scroll_layer.layer.frame.size.h;
}

//! Moves the wrap in progress \a progress of the way, as its animation does
static void prv_wrap_progress(AnimationProgress progress) {
  ListWrap *list_wrap = &s_menu_layer.wrap->list_wrap;
  list_wrap->progress = progress;
  list_wrap->update(list_wrap, list_wrap->context);
}

//! Wraps a list of \a num_rows past its last row and back, checking that it goes round if, and
//! only if, it is longer than its frame, and bounces otherwise
static void prv_check_wrap(uint16_t num_rows) {
  const bool goes_round = prv_list_is_longer(num_rows);
  for (int down = 0; down < 2; down++) {
    const uint16_t from_row = down ? (num_rows - 1) : 0;
    const uint16_t to_row = down ? 0 : (num_rows - 1);
    menu_layer_set_selected_index(&s_menu_layer, MenuIndex(0, from_row), MenuRowAlignCenter, false);
    const int16_t from_offset = prv_offset();
    const int16_t from_highlight_y = prv_highlight_y();

    (down ? menu_down_click_handler : menu_up_click_handler)(nullptr, &s_menu_layer);

    pbl_test_assert_eq(menu_layer_get_selected_index(&s_menu_layer).row, to_row);
    pbl_test_assert(s_menu_layer.wrap != nullptr);
    const ListWrapLaps laps = s_menu_layer.wrap->list_wrap.laps;
    pbl_test_assert_eq(list_wrap_bounces(laps), !goes_round);
    // Either way the list starts where it was, and the highlight on the row left
    pbl_test_assert_eq(prv_offset() + laps.from_shift + (goes_round ? laps.loop : 0), from_offset);
    pbl_test_assert_eq(prv_highlight_y(), from_highlight_y);
    const int16_t to_offset = prv_offset();
    const int16_t to_highlight_y = s_menu_layer.selection.y + to_offset;
    if (!goes_round) {
      // The highlight goes straight to the row at the other end, and the rows glide with it from
      // where they were to where they rest with it, on the same curve: both set off on the same
      // frame and never go back past where they started
      for (AnimationProgress p = 0; p <= ANIMATION_NORMALIZED_MAX;
           p += ANIMATION_NORMALIZED_MAX / 16) {
        prv_wrap_progress(p);
        const int16_t rows_y = prv_offset() + list_wrap_shift(&s_menu_layer.wrap->list_wrap);
        const int16_t highlight_y = prv_highlight_y();
        pbl_test_assert((rows_y - from_offset) * (to_offset - from_offset) >= 0);
        pbl_test_assert((highlight_y - from_highlight_y) * (to_highlight_y - from_highlight_y) >=
                        0);
        if (to_offset != from_offset) {
          pbl_test_assert_eq(rows_y != from_offset, highlight_y != from_highlight_y);
        }
      }
      prv_wrap_progress(ANIMATION_NORMALIZED_MAX);
      pbl_test_assert_eq(prv_offset() + list_wrap_shift(&s_menu_layer.wrap->list_wrap), to_offset);
      pbl_test_assert_eq(prv_highlight_y(), to_highlight_y);
    }
    list_wrap_stop(&s_menu_layer.wrap->list_wrap);
    pbl_test_assert(s_menu_layer.wrap == nullptr);
    pbl_test_assert_eq(s_menu_layer.inverter.layer.frame.origin.y, s_menu_layer.selection.y);
  }
}

PBL_TEST(menu_layer_wrap, bounces_exactly_when_no_longer_than_the_frame) {
  // Short lists bounce, longer ones go round
  pbl_test_assert(!prv_list_is_longer(2));
  pbl_test_assert(prv_list_is_longer(NUM_ROWS));
  for (uint16_t num_rows = 2; num_rows <= NUM_ROWS; num_rows++) {
    prv_check_wrap(num_rows);
  }
}

PBL_TEST(menu_layer_wrap, the_longest_list_no_longer_than_the_frame_bounces) {
  // The longest list no longer than the frame bounces, its rows gliding as it rests a little
  // differently with each end selected; a row more and it goes round
  uint16_t longest = 2;
  while (!prv_list_is_longer(longest + 1)) {
    longest++;
  }
  pbl_test_assert(!prv_list_is_longer(longest));
  prv_check_wrap(longest);
  pbl_test_assert_eq(prv_rest_offset(0) == prv_rest_offset(longest - 1), false);
  pbl_test_assert(prv_list_is_longer(longest + 1));
  prv_check_wrap(longest + 1);
}
