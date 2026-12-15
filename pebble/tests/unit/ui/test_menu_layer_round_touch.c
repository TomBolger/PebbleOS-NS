/* SPDX-FileCopyrightText: 2026 Core Devices LLC */
/* SPDX-License-Identifier: Apache-2.0 */

#include <applib/ui/scroll_layer.h>
#include <fake_app_timer.h>
#include <fake_rtc.h>
#include <pbl_test.h>
#include <pebble/applib/ui/animation_interpolate.h>
#include <pebble/applib/ui/animation_private.h>
#include <pebble/applib/ui/content_indicator_private.h>
#include <pebble/applib/ui/menu_layer.h>
#include <pebble/applib/ui/menu_layer_private.h>
#include <pebble/applib/ui/property_animation_private.h>
#include <pebble/applib/ui/recognizer/touch_nav.h>
#include <stubs_app_state.h>
#include <stubs_compiled_with_legacy2_sdk.h>

// A round list stops at its ends, where only its selection moves on: a finger drags the
// selection through the list as Up and Down step it, onto the first and last rows too.

// Stubs
/////////////////////

bool sys_touch_nav_enabled(void) {
  return true;
}
bool sys_touch_app_nav_active(void) {
  return false;
}
bool menu_text_scroll_is_allowed(void) {
  return true;
}

static TouchNavState s_touch_nav_state;
struct TouchNavState *touch_nav_get_current_state(void) {
  return &s_touch_nav_state;
}

static Layer s_root_layer;
struct Layer *window_get_root_layer(const Window *window) {
  return &s_root_layer;
}
RecognizerList *window_get_recognizer_list(Window *window) {
  return nullptr;
}
RecognizerManager *window_get_recognizer_manager(Window *window) {
  return nullptr;
}

GDrawState graphics_context_get_drawing_state(GContext *ctx) {
  return (GDrawState){};
}
void graphics_context_set_drawing_state(GContext *ctx, GDrawState draw_state) {
}
void graphics_context_set_fill_color(GContext *ctx, GColor color) {
}
void graphics_context_set_compositing_mode(GContext *ctx, GCompOp mode) {
}
void graphics_draw_bitmap_in_rect(GContext *ctx, const GBitmap *bitmap, const GRect *rect) {
}
void graphics_fill_radial_capped_internal(GContext *ctx, GPoint center, uint16_t radius_inner,
                                          uint16_t radius_outer, int32_t angle_start,
                                          int32_t angle_end) {
}
Layer *inverter_layer_get_layer(InverterLayer *inverter_layer) {
  return &inverter_layer->layer;
}
void inverter_layer_init(InverterLayer *inverter, const GRect *frame) {
}
void window_long_click_subscribe(ButtonId button_id, uint16_t delay_ms, ClickHandler down_handler,
                                 ClickHandler up_handler) {
}
void window_single_click_subscribe(ButtonId button_id, ClickHandler handler) {
}
void window_single_repeating_click_subscribe(ButtonId button_id, uint16_t repeat_interval_ms,
                                             ClickHandler handler) {
}
void window_set_click_config_provider_with_context(Window *window,
                                                   ClickConfigProvider click_config_provider,
                                                   void *context) {
}
void window_set_click_context(ButtonId button_id, void *context) {
}
void content_indicator_destroy_for_scroll_layer(ScrollLayer *scroll_layer) {
}
static ContentIndicator s_content_indicator;
ContentIndicator *content_indicator_get_for_scroll_layer(ScrollLayer *scroll_layer) {
  return &s_content_indicator;
}
ContentIndicator *content_indicator_get_or_create_for_scroll_layer(ScrollLayer *scroll_layer) {
  return &s_content_indicator;
}
void content_indicator_set_content_available(ContentIndicator *content_indicator,
                                             ContentIndicatorDirection direction, bool available) {
}
int16_t menu_cell_basic_cell_height(void) {
  return 44;
}

// Strong overrides of the animation stubs: the scroll animation's target and stopped handler,
// and the interpolation a coast or settle eases with
static GPoint s_anim_to;
static AnimationHandlers s_anim_handlers;
static void *s_anim_handlers_context;
static InterpolateInt64Function s_interpolation;

bool property_animation_init(PropertyAnimation *animation,
                             const PropertyAnimationImplementation *implementation, void *subject,
                             void *from_value, void *to_value) {
  if (!animation) {
    return false;
  }
  *(PropertyAnimationPrivate *)animation = (PropertyAnimationPrivate){
    .animation.implementation = (const AnimationImplementation *)implementation,
    .subject = subject,
  };
  if (to_value) {
    s_anim_to = *(GPoint *)to_value;
  }
  return true;
}

bool animation_set_handlers(Animation *animation, AnimationHandlers callbacks, void *context) {
  if (!animation) {
    return false;
  }
  ((AnimationPrivate *)animation)->context = context;
  s_anim_handlers = callbacks;
  s_anim_handlers_context = context;
  return true;
}

bool animation_set_implementation(Animation *animation,
                                  const AnimationImplementation *implementation) {
  if (!animation) {
    return false;
  }
  ((AnimationPrivate *)animation)->implementation = implementation;
  return true;
}

bool animation_set_custom_interpolation(Animation *animation,
                                        InterpolateInt64Function interpolate_function) {
  s_interpolation = interpolate_function;
  return true;
}

InterpolateInt64Function animation_private_current_interpolate_override(void) {
  return s_interpolation;
}

// Tests
//////////////////////

#define NUM_ROWS  10
#define ROW_H     52
#define FRAME_H   PBL_DISPLAY_HEIGHT
#define CONTENT_H (NUM_ROWS * ROW_H)
//! How far past its ends a system list rests: with its first row selected, the second is in the
//! middle
#define END_SPACE ((FRAME_H / 2) - ROW_H - (ROW_H / 2))
//! Where it rests with its first and last rows selected
#define TOP_OFFSET    END_SPACE
#define BOTTOM_OFFSET (FRAME_H - CONTENT_H - END_SPACE)

static MenuLayer s_menu;

static uint16_t prv_get_num_rows(MenuLayer *menu_layer, uint16_t section_index, void *context) {
  return NUM_ROWS;
}

static int16_t prv_get_cell_height(MenuLayer *menu_layer, MenuIndex *cell_index, void *context) {
  return ROW_H;
}

static void prv_draw_row(GContext *ctx, const Layer *cell_layer, MenuIndex *cell_index,
                         void *context) {
}

PBL_TEST_SETUP(menu_layer_round_touch) {
  fake_app_timer_init();
  fake_rtc_init(0, 0);
  s_anim_to = GPointZero;
  s_anim_handlers = (AnimationHandlers){};
  s_anim_handlers_context = nullptr;
  s_interpolation = nullptr;
  s_touch_nav_state = (TouchNavState){};
  // A system list: center focused, with the pill
  menu_layer_init(&s_menu, &GRect(0, 0, PBL_DISPLAY_WIDTH, FRAME_H));
  menu_layer_set_callbacks(&s_menu, nullptr,
                           &(MenuLayerCallbacks){
                             .get_num_rows = prv_get_num_rows,
                             .get_cell_height = prv_get_cell_height,
                             .draw_row = prv_draw_row,
                           });
  menu_layer_reload_data(&s_menu);
}

PBL_TEST_TEARDOWN(menu_layer_round_touch) {
  menu_layer_deinit(&s_menu);
  fake_app_timer_deinit();
}

static uint16_t prv_row(void) {
  return menu_layer_get_selected_index(&s_menu).row;
}

static int16_t prv_offset(void) {
  return scroll_layer_get_content_offset(&s_menu.scroll_layer).y;
}

static int16_t prv_highlight_y(void) {
  return s_menu.inverter.layer.frame.origin.y;
}

static void prv_select(uint16_t row) {
  menu_layer_set_selected_index(&s_menu, MenuIndex(0, row), MenuRowAlignCenter, false);
}

//! A finger down on the list, then moved by \a dy
static void prv_pan(int16_t dy) {
  menu_layer_touch_handle_pan_started(&s_menu);
  menu_layer_touch_handle_pan_update(&s_menu, GPoint(0, prv_offset()), GPoint(0, dy));
}

//! The finger moves on to \a dy from where it went down
static void prv_pan_on(int16_t dy) {
  menu_layer_touch_handle_pan_update(&s_menu, GPointZero, GPoint(0, dy));
}

//! The finger lifts after \a dy at \a velocity
static void prv_lift(int16_t dy, int16_t velocity) {
  menu_layer_touch_handle_snap(&s_menu, GPointZero, GPoint(0, dy), GPoint(0, velocity));
}

//! A frame of the coast or settle the lift set going
static void prv_settle_frame(AnimationProgress progress) {
  Animation *animation = s_menu.touch_follow_animation;
  pbl_test_assert(animation != nullptr);
  pbl_test_assert(animation_is_scheduled(animation));
  ((AnimationPrivate *)animation)->implementation->update(animation, progress);
}

//! The coast or settle runs to its end
static void prv_settle_end(void) {
  Animation *animation = s_menu.touch_follow_animation;
  prv_settle_frame(ANIMATION_NORMALIZED_MAX);
  animation_unschedule(animation);
  s_anim_handlers.stopped(animation, true /* finished */, s_anim_handlers_context);
  pbl_test_assert(s_menu.touch_follow_animation == nullptr);
}

PBL_TEST(menu_layer_round_touch, a_list_rests_stopped_past_its_ends) {
  pbl_test_assert(menu_layer_get_center_focused(&s_menu));
  pbl_test_assert_eq(prv_row(), 0);
  pbl_test_assert_eq(prv_offset(), TOP_OFFSET);
  // Up and Down move the selection over the rows nearest an end, the list resting where it is
  prv_select(1);
  pbl_test_assert_eq(prv_offset(), TOP_OFFSET);
  prv_select(NUM_ROWS - 2);
  pbl_test_assert_eq(prv_offset(), BOTTOM_OFFSET);
  prv_select(NUM_ROWS - 1);
  pbl_test_assert_eq(prv_offset(), BOTTOM_OFFSET);
}

// A drag moves the selection as Up and Down step it: the list scrolls under it in the middle, and
// once the list stops at its top, the selection goes on over the rows to the first
PBL_TEST(menu_layer_round_touch, a_drag_down_reaches_the_first_row) {
  prv_select(6);
  const int16_t from = prv_offset();
  // Two rows on, the list has scrolled with the selection in the middle
  prv_pan(2 * ROW_H);
  pbl_test_assert_eq(prv_row(), 4);
  pbl_test_assert_eq(prv_offset(), from + 2 * ROW_H);
  // At row 1, in the middle, the list stops at its top
  prv_pan_on(5 * ROW_H);
  pbl_test_assert_eq(prv_row(), 1);
  pbl_test_assert_eq(prv_offset(), TOP_OFFSET);
  // The selection goes on to the first row, the list held where it rests then
  prv_pan_on(6 * ROW_H);
  pbl_test_assert_eq(prv_row(), 0);
  pbl_test_assert_eq(prv_offset(), TOP_OFFSET);
  pbl_test_assert_eq(prv_highlight_y(), 0);

  // Let go there, it stays, as Up leaves it
  prv_lift(6 * ROW_H, 0);
  prv_settle_end();
  pbl_test_assert_eq(prv_row(), 0);
  pbl_test_assert_eq(prv_offset(), TOP_OFFSET);
  pbl_test_assert_eq(prv_highlight_y(), 0);
}

PBL_TEST(menu_layer_round_touch, a_drag_up_reaches_the_last_row) {
  prv_select(3);
  prv_pan(-6 * ROW_H);
  pbl_test_assert_eq(prv_row(), NUM_ROWS - 1);
  pbl_test_assert_eq(prv_offset(), BOTTOM_OFFSET);
  pbl_test_assert_eq(prv_highlight_y(), (NUM_ROWS - 1) * ROW_H);
  prv_lift(-6 * ROW_H, 0);
  prv_settle_end();
  pbl_test_assert_eq(prv_row(), NUM_ROWS - 1);
  pbl_test_assert_eq(prv_offset(), BOTTOM_OFFSET);
  pbl_test_assert_eq(prv_highlight_y(), (NUM_ROWS - 1) * ROW_H);
}

// Pulled on past an end row, the list rubber-bands and springs back to where it rests
PBL_TEST(menu_layer_round_touch, a_pull_past_the_first_row_springs_back) {
  prv_select(2);
  prv_pan(4 * ROW_H);
  pbl_test_assert_eq(prv_row(), 0);
  pbl_test_assert(prv_offset() > TOP_OFFSET);
  pbl_test_assert(prv_offset() < TOP_OFFSET + 2 * ROW_H); // damped
  prv_lift(4 * ROW_H, 0);
  pbl_test_assert(s_menu.touch_follow_animation == nullptr);
  pbl_test_assert_eq(s_anim_to.y, TOP_OFFSET);
  pbl_test_assert_eq(prv_row(), 0);
}

PBL_TEST(menu_layer_round_touch, a_flick_coasts_onto_the_first_row) {
  prv_select(7);
  prv_pan(ROW_H / 2);
  prv_lift(ROW_H / 2, 3000);
  pbl_test_assert(s_menu.touch_fling_active);
  // It coasts as touch lists do, onto the middle of the first row
  pbl_test_assert(s_interpolation == nullptr);
  pbl_test_assert_eq(s_menu.touch_follow_to, ROW_H / 2);
  prv_settle_frame(ANIMATION_NORMALIZED_MAX / 2);
  prv_settle_end();
  pbl_test_assert(!s_menu.touch_fling_active);
  pbl_test_assert_eq(prv_row(), 0);
  pbl_test_assert_eq(prv_offset(), TOP_OFFSET);
  pbl_test_assert_eq(prv_highlight_y(), 0);
}

PBL_TEST(menu_layer_round_touch, a_flick_coasts_onto_the_last_row) {
  prv_select(2);
  prv_pan(-ROW_H / 2);
  prv_lift(-ROW_H / 2, -3000);
  pbl_test_assert(s_menu.touch_fling_active);
  pbl_test_assert_eq(s_menu.touch_follow_to, CONTENT_H - ROW_H / 2);
  prv_settle_frame(ANIMATION_NORMALIZED_MAX / 2);
  prv_settle_end();
  pbl_test_assert_eq(prv_row(), NUM_ROWS - 1);
  pbl_test_assert_eq(prv_offset(), BOTTOM_OFFSET);
  pbl_test_assert_eq(prv_highlight_y(), (NUM_ROWS - 1) * ROW_H);
}

// Let go slowly, the selection settles onto its row with a Moook, whose overshoot past an end
// row pulls nothing
PBL_TEST(menu_layer_round_touch, a_slow_lift_settles_with_a_moook) {
  prv_select(4);
  // A third of a row short of the first row's middle
  prv_pan(4 * ROW_H - ROW_H / 3);
  pbl_test_assert_eq(prv_row(), 0);
  prv_lift(4 * ROW_H - ROW_H / 3, 0);
  pbl_test_assert(!s_menu.touch_fling_active);
  pbl_test_assert(s_interpolation != nullptr);
  pbl_test_assert_eq(animation_get_duration(s_menu.touch_follow_animation, false, false),
                     interpolate_moook_out_duration());
  // Its first frame overshoots the middle of the first row: the list stays where it rests
  prv_settle_frame(ANIMATION_NORMALIZED_MAX / 8);
  pbl_test_assert_eq(prv_offset(), TOP_OFFSET);
  pbl_test_assert_eq(prv_highlight_y(), 0);
  prv_settle_end();
  pbl_test_assert_eq(prv_row(), 0);
  pbl_test_assert_eq(prv_offset(), TOP_OFFSET);
}

// A round list without the pill, as apps have it, stops at its content's ends
PBL_TEST(menu_layer_round_touch, a_plain_round_list_drag_reaches_its_ends) {
  s_menu.round_pill_highlight = false;
  menu_layer_reload_data(&s_menu);
  prv_select(5);
  prv_pan(5 * ROW_H);
  pbl_test_assert_eq(prv_row(), 0);
  pbl_test_assert_eq(prv_offset(), 0);
  prv_lift(5 * ROW_H, 0);
  prv_settle_end();
  pbl_test_assert_eq(prv_row(), 0);
  pbl_test_assert_eq(prv_offset(), 0);

  prv_pan(-(NUM_ROWS - 1) * ROW_H);
  pbl_test_assert_eq(prv_row(), NUM_ROWS - 1);
  pbl_test_assert_eq(prv_offset(), FRAME_H - CONTENT_H);
  prv_lift(-(NUM_ROWS - 1) * ROW_H, 0);
  prv_settle_end();
  pbl_test_assert_eq(prv_row(), NUM_ROWS - 1);
  pbl_test_assert_eq(prv_offset(), FRAME_H - CONTENT_H);
}
