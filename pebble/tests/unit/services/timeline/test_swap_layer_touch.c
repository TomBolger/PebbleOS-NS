/* SPDX-FileCopyrightText: 2026 Core Devices LLC */
/* SPDX-License-Identifier: Apache-2.0 */

#include <pbl/kernel/time.h>

#include <fake_rtc.h>
#include <pbl_test.h>
#include <pebble/applib/ui/layer.h>
#include <pebble/applib/ui/property_animation.h>
#include <pebble/applib/ui/recognizer/pan.h>
#include <pebble/applib/ui/recognizer/recognizer.h>
#include <pebble/applib/ui/recognizer/recognizer_list.h>
#include <pebble/applib/ui/recognizer/recognizer_manager.h>
#include <pebble/applib/ui/recognizer/touch_nav.h>
#include <pebble/applib/ui/window.h>
#include <pebble/services/timeline/layout_layer.h>
#include <pebble/services/timeline/swap_layer.h>
#include <pebble/shell/system_theme.h>

// Stubs

// ---------------------------------------------------------------------------------------------
// Light replacements for the heavy swap_layer.c collaborators that these unit tests never exercise
// (no notification is ever loaded, so the layout callbacks are not driven and the animated settle
// produces no real animation). The animation_* primitives come from
// pebble/tests/unit/support/fakes/fake_animation.c.

GContext *graphics_context_get_current_context(void) {
  return nullptr;
}

bool layout_set_scroll(LayoutLayer *layout, int16_t offset, bool show) {
  return false;
}

GSize layout_get_size(GContext *ctx, LayoutLayer *layout) {
  return GSizeZero;
}
const LayoutColors *layout_get_colors(const LayoutLayer *layout) {
  return nullptr;
}
void *layout_get_context(LayoutLayer *layout) {
  return nullptr;
}

void *applib_malloc(size_t bytes) {
  return nullptr;
}
void applib_free(void *ptr) {
}

int64_t interpolate_moook(int32_t normalized, int64_t from, int64_t to) {
  return to;
}
uint32_t interpolate_moook_duration(void) {
  return 0;
}
int64_t interpolate_moook_out(int32_t normalized, int64_t from, int64_t to, int32_t num_frames_from,
                              bool bounce_back) {
  return to;
}
uint32_t interpolate_moook_out_duration(void) {
  return 0;
}

// The animated settle/scroll path records how many times it ran, but produces no real animation.
static int s_scroll_animations;
PropertyAnimation *property_animation_create_layer_frame(struct Layer *layer, GRect *from,
                                                         GRect *to) {
  s_scroll_animations++;
  return nullptr;
}
bool property_animation_to(PropertyAnimation *property_animation, void *to, size_t size, bool set) {
  return false;
}
bool animation_set_duration(Animation *animation, uint32_t duration) {
  return true;
}
bool animation_set_curve(Animation *animation, AnimationCurve curve) {
  return true;
}
bool animation_set_custom_interpolation(Animation *animation,
                                        InterpolateInt64Function interpolate) {
  return true;
}

// Graphics and click/window-subscribe collaborators pulled in by swap_layer.c's render/click paths,
// none of which these tests drive.
void graphics_context_set_fill_color(GContext *ctx, GColor color) {
}
void graphics_context_set_compositing_mode(GContext *ctx, GCompOp mode) {
}
void graphics_fill_rect(GContext *ctx, const GRect *rect) {
}
void graphics_draw_bitmap_in_rect(GContext *ctx, const GBitmap *bitmap, const GRect *rect) {
}
bool graphics_release_frame_buffer(GContext *ctx, GBitmap *buffer) {
  return true;
}

void window_schedule_render(Window *window) {
}
void window_set_click_config_provider_with_context(Window *window, ClickConfigProvider provider,
                                                   void *context) {
}
void window_raw_click_subscribe(ButtonId button_id, ClickHandler down_handler,
                                ClickHandler up_handler, void *context) {
}
void window_single_repeating_click_subscribe(ButtonId button_id, uint16_t repeat_interval_ms,
                                             ClickHandler handler) {
}
void window_multi_click_subscribe(ButtonId button_id, uint8_t min_clicks, uint8_t max_clicks,
                                  uint16_t timeout, bool last_click_only, ClickHandler handler) {
}

// ---------------------------------------------------------------------------------------------
// Touch-nav harness. swap_layer.c resolves the per-task touch-nav state through these accessors and
// the master gate; the recognizer manager needs a couple of window/layer collaborators to link.

static bool s_nav_enabled = true;
bool sys_touch_nav_enabled(void) {
  return s_nav_enabled;
}
bool sys_touch_app_nav_active(void) {
  return false;
}

static TouchNavState s_touch_nav_state;
struct TouchNavState *touch_nav_get_current_state(void) {
  return &s_touch_nav_state;
}

// Counts interaction_handler firings: this is the #1266 auto-close-timer extension. Every touch
// scroll must refresh the timer so a long notification cannot close under the finger mid-read.
static int s_interaction_count;
static void prv_count_interaction(SwapLayer *swap_layer, void *context) {
  s_interaction_count++;
}

static Layer *s_active_layer;
Layer *layer_find_layer_containing_point(const Layer *node, const GPoint *point) {
  return s_active_layer;
}

static Window s_window;
static Layer s_root_layer;
static RecognizerManager s_manager;
static RecognizerList s_global_list;

struct Layer *window_get_root_layer(const Window *window) {
  return &s_root_layer;
}
RecognizerList *window_get_recognizer_list(Window *window) {
  return nullptr;
}
RecognizerManager *window_get_recognizer_manager(Window *window) {
  return &s_manager;
}

static int s_emit_count;
static ButtonId s_last_emit;
static int s_pop_count;
static bool s_ops_animating;
static bool s_overrides_back;
static bool prv_ops_is_animating(void *ctx) {
  return s_ops_animating;
}
static bool prv_ops_overrides_back(void *ctx) {
  return s_overrides_back;
}
static void prv_ops_pop_top(void *ctx) {
  s_pop_count++;
}
static void prv_ops_emit_button(void *ctx, ButtonId button) {
  s_emit_count++;
  s_last_emit = button;
}
static TouchNavOps s_ops;

// Bring up a live per-task touch-nav state with a real recognizer manager so a registered SwapLayer
// threads onto a live registry and is driven end to end through touch_nav_dispatch. Unlike the
// pre-Ф3 harness, this now initialises the FULL touch-nav state (touch_nav_state_init): both the
// Tier-2 system set and the unified widget set are attached to the global list, and the unified set
// drives the migrated SwapLayer through its ops vtable.
static void prv_live_state_setup(void) {
  layer_init(&s_root_layer, &GRect(0, 0, 200, 200));
  recognizer_list_init(&s_global_list);
  recognizer_manager_init(&s_manager);
  s_manager.window = &s_window;
  s_manager.global_list = &s_global_list;

  s_ops = (TouchNavOps){
    .is_animating = prv_ops_is_animating,
    .top_overrides_back = prv_ops_overrides_back,
    .pop_top = prv_ops_pop_top,
    .emit_button = prv_ops_emit_button,
  };
  touch_nav_state_init(&s_touch_nav_state, &s_manager, &s_ops);
}

// Drive a touch event through the dispatcher (the unified routing entry point), not the recognizer
// manager directly, so tests exercise the same Touchdown-latch / tier-exclusion path as production.
static void prv_drive(TouchEventType type, int16_t x, int16_t y) {
  const TouchEvent e = {.type = type, .x = x, .y = y, .non_navigational = false};
  touch_nav_dispatch(&e, &s_touch_nav_state);
}

static void prv_advance_ms(uint32_t ms) {
  fake_rtc_increment_ticks((uint64_t)ms * PBL_TICK_HZ / 1000);
}

PBL_TEST_SETUP(swap_layer_touch) {
  fake_rtc_init(0, 0);
  s_nav_enabled = true;
  s_active_layer = nullptr;
  s_scroll_animations = 0;
  s_interaction_count = 0;
  s_emit_count = 0;
  s_last_emit = NUM_BUTTONS;
  s_pop_count = 0;
  s_ops_animating = false;
  s_overrides_back = false;
  // A zeroed state has a NULL manager, so a register call is inert unless a test opts into the live
  // harness via prv_live_state_setup().
  s_touch_nav_state = (TouchNavState){};
}

PBL_TEST_TEARDOWN(swap_layer_touch) {
}

// ---------------------------------------------------------------------------------------------
// A hand-built SwapLayer: a viewport frame plus current/next layouts, without loading a real
// notification (which would need the whole timeline layout stack).

typedef struct FakeSwap {
  SwapLayer swap;
  LayoutLayer current;
  LayoutLayer next;
} FakeSwap;

// viewport_h: the swap layer frame height. content_h: the current notification height. If has_next,
// a next layout is attached so the peek/max-scroll accounting includes it.
static void prv_build_swap(FakeSwap *fs, int16_t viewport_h, int16_t content_h, bool has_next) {
  *fs = (FakeSwap){};
  layer_init(&fs->swap.layer, &GRect(0, 0, 144, viewport_h));
  // Wire the interaction handler so prv_announce_interaction() is observable (the #1266 timer).
  fs->swap.callbacks.interaction_handler = prv_count_interaction;

  layer_init(&fs->current.layer, &GRect(0, 0, 144, content_h));
  fs->swap.current = &fs->current;

  if (has_next) {
    layer_init(&fs->next.layer, &GRect(0, content_h, 144, viewport_h));
    fs->swap.next = &fs->next;
  }
}

static int16_t prv_offset(const FakeSwap *fs) {
  return -fs->current.layer.frame.origin.y;
}

// =============================================================================================
// The scroll point: 1:1 offset with clamp, and the next-layout peek tracking.
// =============================================================================================

PBL_TEST(swap_layer_touch, scroll_clamp_top) {
  FakeSwap fs;
  prv_build_swap(&fs, 168, 400, false);
  // Already at the top (offset 0). A positive dy scrolls further towards the top: clamp holds it.
  swap_layer_touch_scroll_by(&fs.swap, 50);
  pbl_test_assert_eq(prv_offset(&fs), 0);
}

PBL_TEST(swap_layer_touch, scroll_clamp_bottom) {
  FakeSwap fs;
  prv_build_swap(&fs, 168, 400, false);
  const int16_t max_dy = 400 - 168; // no next => max scroll is content_h - viewport_h
  // Scroll well past the bottom (negative dy scrolls into the content): clamp holds it at max.
  swap_layer_touch_scroll_by(&fs.swap, -1000);
  pbl_test_assert_eq(prv_offset(&fs), max_dy);
  // A further push into the content does not move past the clamped edge.
  swap_layer_touch_scroll_by(&fs.swap, -50);
  pbl_test_assert_eq(prv_offset(&fs), max_dy);
}

PBL_TEST(swap_layer_touch, scroll_1to1_and_next_peek) {
  FakeSwap fs;
  prv_build_swap(&fs, 168, 400, true /* has_next */);
  // A negative dy scrolls into the content 1:1; the offset moves by exactly |dy|.
  swap_layer_touch_scroll_by(&fs.swap, -30);
  pbl_test_assert_eq(prv_offset(&fs), 30);
  // The next layout is pulled right under the current one so its peek tracks the finger.
  pbl_test_assert_eq(fs.next.layer.frame.origin.y,
                     fs.current.layer.frame.origin.y + fs.current.layer.frame.size.h);
}

// =============================================================================================
// The two-threshold liftoff decision (DRAG_THRESHOLD_PX = 10, SWAP_OVERPULL_PX = 56).
// =============================================================================================

// max_dy for a mid-length notification used across the liftoff tests.
#define TEST_MAX_DY 200

PBL_TEST(swap_layer_touch, liftoff_drag_down_settles) {
  // Finger down (positive delta) from the middle, within the edges: a normal scroll -> settle.
  const int16_t base_offset = 100;
  pbl_test_assert_eq(swap_layer_touch_liftoff_action(base_offset, 30, TEST_MAX_DY),
                     SwapTouchLiftoff_Settle);
}

PBL_TEST(swap_layer_touch, liftoff_drag_up_settles) {
  // Finger up (negative delta) from the middle, within the edges: a normal scroll -> settle.
  const int16_t base_offset = 100;
  pbl_test_assert_eq(swap_layer_touch_liftoff_action(base_offset, -30, TEST_MAX_DY),
                     SwapTouchLiftoff_Settle);
}

PBL_TEST(swap_layer_touch, liftoff_subthreshold_noop) {
  // Below DRAG_THRESHOLD_PX (10): not a drag at all, so neither scroll nor swap. This must hold
  // even at the very edge where an over-pull could otherwise trigger.
  pbl_test_assert_eq(swap_layer_touch_liftoff_action(0, -9, TEST_MAX_DY), SwapTouchLiftoff_None);
  pbl_test_assert_eq(swap_layer_touch_liftoff_action(0, 9, TEST_MAX_DY), SwapTouchLiftoff_None);
  // A sub-threshold pull at the top, far enough to clear SWAP_OVERPULL_PX in magnitude were the
  // drag threshold neutered, still stays a no-op because the drag threshold gates first.
  pbl_test_assert_eq(swap_layer_touch_liftoff_action(0, 5, TEST_MAX_DY), SwapTouchLiftoff_None);
  // At EXACTLY the threshold it IS a drag (pins the < vs <= edge that the below-threshold cases
  // leave open): requested = 0 - 10 = -10, within range, so it settles rather than no-ops.
  pbl_test_assert_eq(swap_layer_touch_liftoff_action(0, 10, TEST_MAX_DY), SwapTouchLiftoff_Settle);
}

PBL_TEST(swap_layer_touch, liftoff_overpull_prev) {
  // At the top (offset 0), finger down far enough that requested_offset < -SWAP_OVERPULL_PX.
  // requested_offset = base_offset - delta_y = 0 - 60 = -60 < -56 -> swap to previous.
  pbl_test_assert_eq(swap_layer_touch_liftoff_action(0, 60, TEST_MAX_DY),
                     SwapTouchLiftoff_SwapPrev);
}

PBL_TEST(swap_layer_touch, liftoff_overpull_next) {
  // At the bottom (offset == max_dy), finger up far enough that
  // requested_offset > max_dy + SWAP_OVERPULL_PX. requested_offset = 200 - (-60) = 260 > 256.
  pbl_test_assert_eq(swap_layer_touch_liftoff_action(TEST_MAX_DY, -60, TEST_MAX_DY),
                     SwapTouchLiftoff_SwapNext);
}

PBL_TEST(swap_layer_touch, liftoff_reaching_edge_without_overpull_no_swap) {
  // Reaching the bottom edge WITHOUT over-pulling past SWAP_OVERPULL_PX must NOT swap: a plain
  // scroll to (and a touch beyond) the edge settles. requested_offset = 200 - (-56) = 256, which is
  // exactly max_dy + SWAP_OVERPULL_PX and therefore not strictly greater -> settle, not swap.
  pbl_test_assert_eq(swap_layer_touch_liftoff_action(TEST_MAX_DY, -56, TEST_MAX_DY),
                     SwapTouchLiftoff_Settle);
  // Symmetrically at the top: requested_offset = 0 - 56 = -56 == -SWAP_OVERPULL_PX, not strictly
  // less -> settle.
  pbl_test_assert_eq(swap_layer_touch_liftoff_action(0, 56, TEST_MAX_DY), SwapTouchLiftoff_Settle);
  // Just PAST the threshold DOES swap (pins the just-past side the -60/260 cases leave open):
  // requested = 0 - 57 = -57 < -56; and 200 - (-57) = 257 > 256.
  pbl_test_assert_eq(swap_layer_touch_liftoff_action(0, 57, TEST_MAX_DY),
                     SwapTouchLiftoff_SwapPrev);
  pbl_test_assert_eq(swap_layer_touch_liftoff_action(TEST_MAX_DY, -57, TEST_MAX_DY),
                     SwapTouchLiftoff_SwapNext);
}

// =============================================================================================
// Rubber band, release velocity, momentum and the bottom edge swipe.
// =============================================================================================

PBL_TEST(swap_layer_touch, rubber_band_resists_beyond_edges) {
  // Inside the range the content follows the finger 1:1.
  pbl_test_assert_eq(swap_layer_touch_rubber_band(0, TEST_MAX_DY), 0);
  pbl_test_assert_eq(swap_layer_touch_rubber_band(120, TEST_MAX_DY), 120);
  pbl_test_assert_eq(swap_layer_touch_rubber_band(TEST_MAX_DY, TEST_MAX_DY), TEST_MAX_DY);
  // Beyond either edge it moves a third as far.
  pbl_test_assert_eq(swap_layer_touch_rubber_band(-30, TEST_MAX_DY), -10);
  pbl_test_assert_eq(swap_layer_touch_rubber_band(TEST_MAX_DY + 60, TEST_MAX_DY), TEST_MAX_DY + 20);
}

PBL_TEST(swap_layer_touch, release_velocity_over_last_120ms) {
  // Finger moving up 10 px every 20 ms: -500 px/s.
  const int16_t y[] = {0, -10, -20, -30};
  const uint32_t ms[] = {1000, 1020, 1040, 1060};
  pbl_test_assert_eq(swap_layer_touch_release_velocity(y, ms, 4, 1070), -500);

  // Only the last 120 ms count: an early slow stretch is ignored.
  const int16_t y2[] = {0, 2, 4, 64};
  const uint32_t ms2[] = {0, 100, 200, 300};
  pbl_test_assert_eq(swap_layer_touch_release_velocity(y2, ms2, 4, 300), 600);
}

PBL_TEST(swap_layer_touch, release_velocity_zero_when_finger_rested) {
  const int16_t y[] = {0, -10, -20, -30};
  const uint32_t ms[] = {1000, 1020, 1040, 1060};
  // Still for 90 ms before lifting: still a flick.
  pbl_test_assert_eq(swap_layer_touch_release_velocity(y, ms, 4, 1150), -500);
  // Still for longer: no fling.
  pbl_test_assert_eq(swap_layer_touch_release_velocity(y, ms, 4, 1151), 0);
  // Too few samples.
  pbl_test_assert_eq(swap_layer_touch_release_velocity(y, ms, 1, 1060), 0);
}

PBL_TEST(swap_layer_touch, fling_target_and_duration) {
  uint32_t duration;
  // 1300 px/s finger up: coasts v^2 / (2 * 2600) = 325 px further, over 500 ms.
  pbl_test_assert_eq(swap_layer_touch_fling_target(100, -1300, 1000, &duration), 425);
  pbl_test_assert_eq(duration, 500);
  // Finger down scrolls back toward the top, clamped there.
  pbl_test_assert_eq(swap_layer_touch_fling_target(100, 1300, 1000, &duration), 0);
  // Clamped at the end too.
  pbl_test_assert_eq(swap_layer_touch_fling_target(900, -1300, 1000, &duration), 1000);
  // A slow release still eases for at least 180 ms, a fast one for at most 900 ms.
  pbl_test_assert_eq(swap_layer_touch_fling_target(100, 0, 1000, &duration), 100);
  pbl_test_assert_eq(duration, 180);
  swap_layer_touch_fling_target(100, -5000, 10000, &duration);
  pbl_test_assert_eq(duration, 900);
  // From past an edge (rubber band) it comes back inside.
  pbl_test_assert_eq(swap_layer_touch_fling_target(-20, 0, 1000, &duration), 0);
  pbl_test_assert_eq(swap_layer_touch_fling_target(1020, 0, 1000, &duration), 1000);
}

PBL_TEST(swap_layer_touch, edge_swipe_starts_in_bottom_strip_moving_up) {
  // The strip is the bottom 26 px of the screen.
  pbl_test_assert(swap_layer_touch_is_edge_swipe(200 - 26, -12, 200));
  pbl_test_assert(swap_layer_touch_is_edge_swipe(199, -12, 200));
  pbl_test_assert(!swap_layer_touch_is_edge_swipe(200 - 27, -12, 200));
  // Moving down from the strip is an ordinary drag.
  pbl_test_assert(!swap_layer_touch_is_edge_swipe(190, 12, 200));
}

// =============================================================================================
// Press and hold: the swap curve ends at the hold speed.
// =============================================================================================

PBL_TEST(swap_layer_touch, hold_swap_curve) {
  const int32_t max = ANIMATION_NORMALIZED_MAX;
  // 260 px/s over 240 ms is 62.4 px of travel at the end speed: slope = 62400 / distance.
  pbl_test_assert_eq(swap_layer_hold_swap_end_slope(156), 400);
  // Short distances are capped so the curve never overshoots.
  pbl_test_assert_eq(swap_layer_hold_swap_end_slope(10), 2500);
  pbl_test_assert_eq(swap_layer_hold_swap_end_slope(0), 0);

  for (int32_t slope = 0; slope <= 2500; slope += 500) {
    pbl_test_assert_eq(swap_layer_hold_swap_progress(0, slope), 0);
    pbl_test_assert_eq(swap_layer_hold_swap_progress(max, slope), max);
    // Monotonic.
    int32_t last = 0;
    for (int32_t t = 0; t <= max; t += max / 32) {
      const int32_t p = swap_layer_hold_swap_progress(t, slope);
      pbl_test_assert(p >= last);
      last = p;
    }
  }
  // Starts at rest: the first step moves far less than a linear one would.
  pbl_test_assert(swap_layer_hold_swap_progress(max / 32, 400) < max / 32 / 4);
  // Ends at the requested slope: the last step is about slope / 1000 of a linear step.
  const int32_t last_step = swap_layer_hold_swap_progress(max, 2000) -
                            swap_layer_hold_swap_progress(max - max / 64, 2000);
  pbl_test_assert(last_step > (max / 64) * 19 / 10 && last_step < (max / 64) * 21 / 10);
}

// =============================================================================================
// The settle target of a cancelled pan.
// =============================================================================================

PBL_TEST(swap_layer_touch, settle_offset_is_clamped) {
  pbl_test_assert_eq(swap_layer_touch_settle_offset(100, 30, TEST_MAX_DY), 70);
  pbl_test_assert_eq(swap_layer_touch_settle_offset(100, -30, TEST_MAX_DY), 130);
  // Clamped at both edges.
  pbl_test_assert_eq(swap_layer_touch_settle_offset(0, 30, TEST_MAX_DY), 0);
  pbl_test_assert_eq(swap_layer_touch_settle_offset(TEST_MAX_DY, -30, TEST_MAX_DY), TEST_MAX_DY);
}

// =============================================================================================
// Registration lifecycle.
// =============================================================================================

PBL_TEST(swap_layer_touch, touch_disabled_not_registered) {
  // The default (zeroed) state has a NULL manager: touch is unavailable, so a register is inert and
  // the widget stays on the button path.
  FakeSwap fs;
  prv_build_swap(&fs, 168, 400, false);
  swap_layer_touch_register(&fs.swap);
  pbl_test_assert(s_touch_nav_state.swap_head == nullptr);
  pbl_test_assert(!fs.swap.touch_registered);
}

PBL_TEST(swap_layer_touch, registered_and_deregistered) {
  prv_live_state_setup();
  FakeSwap fs;
  prv_build_swap(&fs, 168, 400, false);

  swap_layer_touch_register(&fs.swap);
  pbl_test_assert(s_touch_nav_state.swap_head != nullptr);
  pbl_test_assert(fs.swap.touch_registered);

  // Re-registering is idempotent: no duplicate node, no second recognizer set.
  swap_layer_touch_register(&fs.swap);
  pbl_test_assert(s_touch_nav_state.swap_head->next == nullptr);

  swap_layer_touch_deregister(&fs.swap);
  pbl_test_assert(s_touch_nav_state.swap_head == nullptr);
  pbl_test_assert(!fs.swap.touch_registered);
}

PBL_TEST(swap_layer_touch, release_deregisters) {
  prv_live_state_setup();
  FakeSwap fs;
  prv_build_swap(&fs, 168, 400, false);
  swap_layer_touch_register(&fs.swap);

  // Covered by a higher modal: release drops the registry membership (which, in the system-slot
  // bridge architecture, is what releases touch — there is no raw subscription to clear).
  swap_layer_touch_release(&fs.swap);
  pbl_test_assert(s_touch_nav_state.swap_head == nullptr);
  pbl_test_assert(!fs.swap.touch_registered);
}

// Criterion 2 (the #1266 fix): a touch scroll must refresh the auto-close timer via the interaction
// handler, so a long notification cannot close under the finger mid-read.
PBL_TEST(swap_layer_touch, scroll_extends_autoclose) {
  FakeSwap fs;
  prv_build_swap(&fs, 168, 400, false);
  pbl_test_assert_eq(s_interaction_count, 0);
  swap_layer_touch_scroll_by(&fs.swap, -30);
  pbl_test_assert(s_interaction_count > 0);
  const int after_first = s_interaction_count;
  swap_layer_touch_scroll_by(&fs.swap, -30);
  pbl_test_assert(s_interaction_count > after_first);
}

// =============================================================================================
// Recognizer-driven integration THROUGH touch_nav_dispatch: the unified widget set drives the
// migrated SwapLayer via its ops vtable (Touchdown latch, tier-exclusion, throttled live pan).
// =============================================================================================

// Parent the current layout under the swap layer and the swap layer under the window root, point
// the hit-test at it, and register it so the dispatcher resolves it as the migrated widget target.
static void prv_attach_and_register(FakeSwap *fs, int16_t viewport_h, int16_t content_h,
                                    bool has_next) {
  prv_build_swap(fs, viewport_h, content_h, has_next);
  layer_add_child(&fs->swap.layer, &fs->current.layer);
  layer_add_child(&s_root_layer, &fs->swap.layer);
  s_active_layer = &fs->swap.layer;
  swap_layer_touch_register(&fs->swap);
}

PBL_TEST(swap_layer_touch, dispatch_pan_scrolls_and_post_liftoff_ignored) {
  prv_live_state_setup();
  FakeSwap fs;
  prv_attach_and_register(&fs, 168, 400, false);

  // The Touchdown latches the swap layer as the unified gesture target (routing fixed for the
  // gesture). The pan Starts on the first update (latch + base) and live-scrolls on the next.
  prv_drive(TouchEvent_Touchdown, 72, 120);
  pbl_test_assert(swap_layer_touch_is_gesture_target(&fs.swap));
  prv_advance_ms(20);
  prv_drive(TouchEvent_PositionUpdate, 72, 90); // 30px up -> pan Started (base latched)
  prv_advance_ms(20);
  prv_drive(TouchEvent_PositionUpdate, 72, 60); // -> Updated -> live scroll
  const int16_t scrolled_offset = prv_offset(&fs);
  // The content scrolled into view (offset increased from 0) as the finger moved up.
  pbl_test_assert(scrolled_offset > 0);
  // The pan refreshed the auto-close timer while the finger was still down (the #1266 fix).
  pbl_test_assert(s_interaction_count > 0);

  prv_drive(TouchEvent_Liftoff, 0, 0);
  // After liftoff the gesture target is cleared and no button was emulated by the pan.
  pbl_test_assert(!swap_layer_touch_is_gesture_target(&fs.swap));
  pbl_test_assert_eq(s_emit_count, 0);

  // A stray position update after liftoff is ignored: the offset does not change further.
  const int16_t after_liftoff = prv_offset(&fs);
  prv_advance_ms(20);
  prv_drive(TouchEvent_PositionUpdate, 72, 20);
  pbl_test_assert_eq(prv_offset(&fs), after_liftoff);

  swap_layer_touch_deregister(&fs.swap);
}

// CRITICAL (round-2/3 F1): a pan on a swap layer whose current notification is not loaded
// (current == NULL) must NOT dereference it. can_start declines the whole gesture BEFORE
// pan_started / get_base_offset (which read current and would crash), so nothing scrolls, no button
// is emulated, and nothing crashes.
PBL_TEST(swap_layer_touch, pan_declined_when_no_current) {
  prv_live_state_setup();
  FakeSwap fs = {};
  layer_init(&fs.swap.layer, &GRect(0, 0, 144, 168));
  fs.swap.callbacks.interaction_handler = prv_count_interaction;
  pbl_test_assert(fs.swap.current ==
                  nullptr); // no notification loaded yet (registration before layout)
  layer_add_child(&s_root_layer, &fs.swap.layer);
  s_active_layer = &fs.swap.layer;
  swap_layer_touch_register(&fs.swap);

  prv_drive(TouchEvent_Touchdown, 72, 120);
  pbl_test_assert(swap_layer_touch_is_gesture_target(&fs.swap)); // the node is latched...
  prv_advance_ms(20);
  prv_drive(TouchEvent_PositionUpdate, 72, 80); // 40px up -> pan Starts -> can_start() == false
  pbl_test_assert(s_touch_nav_state.declined);  // ...but the gesture is declined, not driven
  pbl_test_assert_eq(s_interaction_count, 0);   // pan_started (announce_interaction) never ran
  prv_advance_ms(20);
  prv_drive(TouchEvent_PositionUpdate, 72, 40); // gated by `declined`: drives nothing (no deref)
  prv_drive(TouchEvent_Liftoff, 0, 0);
  pbl_test_assert(!s_touch_nav_state.declined); // reset for the next gesture
  pbl_test_assert(!swap_layer_touch_is_gesture_target(&fs.swap));
  pbl_test_assert_eq(s_emit_count, 0);

  swap_layer_touch_deregister(&fs.swap);
}

// A tap on the notification body is intentionally inert: it must NOT emit SELECT / open the action
// menu. The action menu is reached only by the SELECT button, so a bare tap does nothing (no
// button emitted, no pop).
PBL_TEST(swap_layer_touch, dispatch_tap_is_inert) {
  prv_live_state_setup();
  FakeSwap fs;
  prv_attach_and_register(&fs, 168, 400, false);

  prv_drive(TouchEvent_Touchdown, 72, 120);
  prv_advance_ms(30);
  prv_drive(TouchEvent_Liftoff, 0, 0);
  pbl_test_assert_eq(s_emit_count, 0);
  pbl_test_assert_eq(s_pop_count, 0);
  pbl_test_assert(!swap_layer_touch_is_gesture_target(&fs.swap));

  swap_layer_touch_deregister(&fs.swap);
}

// Drive a straight fast flick from (sx, sy) to (ex, ey) through the dispatcher.
static void prv_swipe(int16_t sx, int16_t sy, int16_t ex, int16_t ey) {
  prv_drive(TouchEvent_Touchdown, sx, sy);
  prv_advance_ms(20);
  prv_drive(TouchEvent_PositionUpdate, (int16_t)((sx + ex) / 2), (int16_t)((sy + ey) / 2));
  prv_advance_ms(20);
  prv_drive(TouchEvent_PositionUpdate, ex, ey);
  prv_advance_ms(20);
  prv_drive(TouchEvent_Liftoff, 0, 0);
}

// A horizontal swipe on the notification body navigates, matching the bridge convention:
// right = BACK, which with no back-override pops the window.
PBL_TEST(swap_layer_touch, dispatch_swipe_right_emits_back) {
  prv_live_state_setup();
  s_overrides_back = false; // no back handler -> BACK pops the window
  FakeSwap fs;
  prv_attach_and_register(&fs, 168, 400, false);

  prv_swipe(20, 120, 90, 120); // left-to-right = right swipe
  pbl_test_assert_eq(s_pop_count, 1);
  pbl_test_assert_eq(s_emit_count, 0);

  swap_layer_touch_deregister(&fs.swap);
}

// A left swipe on the notification body is inert: it must not emit SELECT / open the action menu.
PBL_TEST(swap_layer_touch, dispatch_swipe_left_is_inert) {
  prv_live_state_setup();
  FakeSwap fs;
  prv_attach_and_register(&fs, 168, 400, false);

  prv_swipe(90, 120, 20, 120); // right-to-left = left swipe
  pbl_test_assert_eq(s_emit_count, 0);
  pbl_test_assert_eq(s_pop_count, 0);

  swap_layer_touch_deregister(&fs.swap);
}

// The "no notification loaded" invariant for tap and swipe (symmetric to
// pan_declined_when_no_current). can_start only gates the pan (tap/swipe have no Started), so the
// tap and swipe ops must themselves early-return on current == NULL: a tap or horizontal swipe on a
// swap with no notification loaded must emulate NO button (would otherwise feed a click to a
// not-yet-loaded notification), matching the pre-refactor behaviour of doing nothing.
PBL_TEST(swap_layer_touch, tap_and_swipe_inert_when_no_current) {
  prv_live_state_setup();
  FakeSwap fs = {};
  layer_init(&fs.swap.layer, &GRect(0, 0, 144, 168));
  fs.swap.callbacks.interaction_handler = prv_count_interaction;
  pbl_test_assert(fs.swap.current == nullptr); // no notification loaded yet
  layer_add_child(&s_root_layer, &fs.swap.layer);
  s_active_layer = &fs.swap.layer;
  swap_layer_touch_register(&fs.swap);

  // A tap emulates nothing.
  prv_drive(TouchEvent_Touchdown, 72, 120);
  prv_advance_ms(30);
  prv_drive(TouchEvent_Liftoff, 0, 0);
  pbl_test_assert_eq(s_emit_count, 0);
  pbl_test_assert_eq(s_pop_count, 0);

  // A right swipe (would be BACK -> pop) emulates nothing.
  prv_swipe(20, 120, 90, 120);
  pbl_test_assert_eq(s_emit_count, 0);
  pbl_test_assert_eq(s_pop_count, 0);

  // A left swipe emulates nothing.
  prv_swipe(90, 120, 20, 120);
  pbl_test_assert_eq(s_emit_count, 0);
  pbl_test_assert_eq(s_pop_count, 0);

  swap_layer_touch_deregister(&fs.swap);
}

// UAF-safety: deregistering a swap layer WHILE it is the live gesture target (before liftoff), e.g.
// the notification is torn down under a live window, clears the latched target before cancelling
// the recognizers (the touch_nav_registry_remove UAF hook), so a synchronous Cancelled callback
// cannot re-enter the freed swap layer.
PBL_TEST(swap_layer_touch, deregister_mid_gesture_clears_target) {
  prv_live_state_setup();
  FakeSwap fs;
  prv_attach_and_register(&fs, 168, 400, false);

  // Finger down + a move so the swap layer becomes the live gesture target.
  prv_drive(TouchEvent_Touchdown, 72, 120);
  prv_advance_ms(20);
  prv_drive(TouchEvent_PositionUpdate, 72, 90);
  pbl_test_assert(swap_layer_touch_is_gesture_target(&fs.swap));

  // Deregister mid-gesture: the target is cleared (before the recognizer cancel), and the node is
  // gone from the registry.
  swap_layer_touch_deregister(&fs.swap);
  pbl_test_assert(!swap_layer_touch_is_gesture_target(&fs.swap));
  pbl_test_assert(s_touch_nav_state.swap_head == nullptr);
}

// A pan beyond the bottom edge follows the finger at a third (rubber band) instead of stopping.
PBL_TEST(swap_layer_touch, dispatch_pan_rubber_bands_past_bottom) {
  prv_live_state_setup();
  FakeSwap fs;
  prv_attach_and_register(&fs, 168, 200, false); // max_dy = 32
  prv_drive(TouchEvent_Touchdown, 72, 150);
  prv_advance_ms(20);
  prv_drive(TouchEvent_PositionUpdate, 72, 130); // pan Starts (base 0)
  prv_advance_ms(20);
  prv_drive(TouchEvent_PositionUpdate, 72, 38); // 92 px past the start: raw offset 92
  pbl_test_assert_eq(prv_offset(&fs), 32 + (92 - 32) / 3);
  prv_drive(TouchEvent_Liftoff, 0, 0);
  swap_layer_touch_deregister(&fs.swap);
}

// A pan that starts in the bottom edge strip moving up does not scroll the content.
PBL_TEST(swap_layer_touch, dispatch_edge_swipe_does_not_scroll) {
  prv_live_state_setup();
  FakeSwap fs;
  prv_attach_and_register(&fs, 168, 400, false);
  prv_drive(TouchEvent_Touchdown, 72, PBL_DISPLAY_HEIGHT - 10);
  prv_advance_ms(20);
  prv_drive(TouchEvent_PositionUpdate, 72, PBL_DISPLAY_HEIGHT - 30);
  prv_advance_ms(20);
  prv_drive(TouchEvent_PositionUpdate, 72, PBL_DISPLAY_HEIGHT - 70);
  pbl_test_assert(fs.swap.touch.edge);
  pbl_test_assert_eq(prv_offset(&fs), 0);
  prv_drive(TouchEvent_Liftoff, 0, 0);
  pbl_test_assert(!fs.swap.touch.edge);
  swap_layer_touch_deregister(&fs.swap);
}

// A flick keeps the content moving after liftoff, further than the finger took it.
PBL_TEST(swap_layer_touch, dispatch_flick_coasts) {
  prv_live_state_setup();
  FakeSwap fs;
  prv_attach_and_register(&fs, 168, 1000, false);
  prv_drive(TouchEvent_Touchdown, 72, 150);
  prv_advance_ms(20);
  prv_drive(TouchEvent_PositionUpdate, 72, 130);
  prv_advance_ms(20);
  prv_drive(TouchEvent_PositionUpdate, 72, 100);
  prv_advance_ms(20);
  prv_drive(TouchEvent_PositionUpdate, 72, 70);
  const int16_t at_liftoff = prv_offset(&fs);
  prv_advance_ms(10);
  prv_drive(TouchEvent_Liftoff, 0, 0);
  pbl_test_assert(fs.swap.scrolling);
  pbl_test_assert(fs.swap.scroll_target > at_liftoff + 50);
  swap_layer_touch_deregister(&fs.swap);
}
