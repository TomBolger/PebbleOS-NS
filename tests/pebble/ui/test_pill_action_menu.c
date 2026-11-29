/* SPDX-FileCopyrightText: 2026 Core Devices LLC */
/* SPDX-License-Identifier: Apache-2.0 */

#include <stdlib.h>
#include <string.h>

#include <applib/dark_mode_service.h>
#include <applib/graphics/gdraw_command_image.h>
#include <applib/graphics/graphics_private.h>
#include <applib/graphics/text.h>
#include <applib/ui/action_menu_hierarchy.h>
#include <applib/ui/action_menu_window.h>
#include <applib/ui/action_menu_window_private.h>
#include <applib/ui/animation_interpolate.h>
#include <applib/ui/click.h>
#include <applib/ui/crumbs_layer.h>
#include <applib/ui/menu_layer.h>
#include <applib/ui/menu_layer_private.h>
#include <applib/ui/menu_text_scroll.h>
#include <applib/ui/pill_action_menu.h>
#include <applib/ui/shadows.h>
#include <applib/ui/vibes.h>
#include <applib/ui/window_private.h>
#include <applib/ui/window_stack.h>
#include <applib/ui/window_stack_private.h>
#include <clar.h>
#include <process_state/app_state/app_state.h>
#include <shell/prefs.h>
#include <stubs_compiled_with_legacy2_sdk.h>

// Stubs for what these tests never reach: the ActionMenu window, drawing and animation curves
/////////////////////

void action_menu_layer_click_config_provider(ActionMenuLayer *aml) {
}
void action_menu_layer_deinit(ActionMenuLayer *aml) {
}
void action_menu_layer_init(ActionMenuLayer *aml, const GRect *frame) {
}
void action_menu_layer_notify_selection_changed(ActionMenuLayer *aml) {
}
void action_menu_layer_set_align(ActionMenuLayer *aml, ActionMenuAlign align) {
}
void action_menu_layer_set_callbacks(ActionMenuLayer *aml, ActionMenuLayerCallbacks callbacks,
                                     void *context) {
}
void action_menu_layer_set_content_size(ActionMenuLayer *aml, PreferredContentSize size) {
}
void action_menu_layer_set_glyph_grid(ActionMenuLayer *aml, bool glyph_grid) {
}
void action_menu_layer_set_items(ActionMenuLayer *aml, const ActionMenuItem *items, int num_items,
                                 unsigned default_selected_item, unsigned separator_index) {
}
void action_menu_layer_set_short_items(ActionMenuLayer *aml, const ActionMenuItem *items,
                                       int num_items, unsigned default_selected_item) {
}
void crumbs_layer_deinit(CrumbsLayer *crumbs_layer) {
}
Animation *crumbs_layer_get_animation(CrumbsLayer *crumbs_layer) {
  return nullptr;
}
void crumbs_layer_init(CrumbsLayer *crumbs_layer, const GRect *frame, GColor fg_color,
                       GColor bg_color) {
}
void crumbs_layer_set_level(CrumbsLayer *crumbs_layer, int level) {
}
int crumbs_layer_width(void) {
  return 0;
}
GDrawCommandImage *gdraw_command_image_clone(GDrawCommandImage *image) {
  return nullptr;
}
GDrawCommandImage *gdraw_command_image_create_with_resource(uint32_t resource_id) {
  return nullptr;
}
GDrawCommandImage *gdraw_command_image_create_with_resource_system(ResAppNum app_num,
                                                                   uint32_t resource_id) {
  return nullptr;
}
void gdraw_command_image_destroy(GDrawCommandImage *image) {
}
void gdraw_command_image_draw(GContext *ctx, GDrawCommandImage *image, GPoint offset) {
}
GSize gdraw_command_image_get_bounds_size(GDrawCommandImage *image) {
  return GSizeZero;
}
size_t gdraw_command_image_get_data_size(GDrawCommandImage *image) {
  return 0;
}
GDrawState graphics_context_get_drawing_state(GContext *ctx) {
  return ctx->draw_state;
}
void graphics_context_set_drawing_state(GContext *ctx, GDrawState draw_state) {
  ctx->draw_state = draw_state;
}
void graphics_draw_bitmap_in_rect(GContext *ctx, const GBitmap *bitmap, const GRect *rect) {
}
void graphics_fill_radial_capped_internal(GContext *ctx, GPoint center, uint16_t radius_inner,
                                          uint16_t radius_outer, int32_t angle_start,
                                          int32_t angle_end) {
}
void graphics_private_draw_horizontal_line_prepared(GContext *ctx, GBitmap *framebuffer,
                                                    GRect *clip_box, int16_t y, Fixed_S16_3 x1,
                                                    Fixed_S16_3 x2, GColor color) {
}
int16_t interpolate_int16(int32_t normalized, int16_t from, int16_t to) {
  return to;
}
int64_t interpolate_moook(int32_t normalized, int64_t from, int64_t to) {
  return to;
}
uint32_t interpolate_moook_duration() {
  return 0;
}
int16_t menu_cell_basic_cell_height(void) {
  return 44;
}
void menu_text_scroll_layer_deinit(const Layer *content_layer) {
}
GBitmap *shadow_get_bottom(void) {
  return nullptr;
}
GBitmap *shadow_get_top(void) {
  return nullptr;
}
void window_init(Window *window, const char *debug_name) {
}
bool window_is_loaded(Window *window) {
  return false;
}
void window_long_click_subscribe(ButtonId button_id, uint16_t delay_ms, ClickHandler down_handler,
                                 ClickHandler up_handler) {
}
void window_set_background_color(Window *window, GColor background_color) {
}
void window_set_click_context(ButtonId button_id, void *context) {
}
void window_set_fullscreen(Window *window, bool enabled) {
}
void window_set_window_handlers(Window *window, const WindowHandlers *handlers) {
  window->window_handlers = *handlers;
}

// Animations never run: the action menu opens and closes at once, unless a window transition
// plays the motion, which the tests end by hand
bool animation_schedule(Animation *animation) {
  return false;
}

bool animation_set_handlers(Animation *animation, AnimationHandlers handlers, void *context) {
  ((AnimationPrivate *)animation)->handlers = handlers;
  ((AnimationPrivate *)animation)->context = context;
  return true;
}

// The app's window stack, for an action menu in a window of its own
/////////////////////

static WindowStack s_stack;
static Window *s_top_window;
static Window *s_pushed_window;
static const WindowTransitionImplementation *s_pop_transition;
static int s_num_renders;

WindowStack *app_state_get_window_stack(void) {
  return &s_stack;
}

Window *window_stack_get_top_window(WindowStack *window_stack) {
  return s_pushed_window ?: s_top_window;
}

bool window_stack_contains_window(WindowStack *window_stack, Window *window) {
  return window && (window == s_pushed_window);
}

void window_stack_push_with_transition(WindowStack *window_stack, Window *window,
                                       const WindowTransitionImplementation *push_transition,
                                       const WindowTransitionImplementation *pop_transition) {
  window->parent_window_stack = window_stack;
  s_pushed_window = window;
  s_pop_transition = pop_transition;
  s_stack.transition_context = (WindowTransitioningContext){
    .window_from = s_top_window,
    .window_to = window,
    .implementation = push_transition,
  };
  s_stack.transition_context.animation =
      push_transition->create_animation(&s_stack.transition_context);
}

static const WindowTransitionImplementation *s_removed_with;

bool window_stack_remove_with_transition(Window *window,
                                         const WindowTransitionImplementation *transition) {
  s_pushed_window = nullptr;
  s_removed_with = transition;
  s_stack.transition_context = (WindowTransitioningContext){
    .window_from = window,
    .window_to = s_top_window,
    .implementation = transition,
  };
  if (transition->create_animation) {
    s_stack.transition_context.animation =
        transition->create_animation(&s_stack.transition_context);
  }
  return true;
}

const WindowTransitionImplementation g_window_transition_none_implementation = {};

void window_render(Window *window, GContext *ctx) {
  s_num_renders++;
}

static int s_num_appears;

void window_transition_context_appear(WindowTransitioningContext *context) {
  s_num_appears++;
}

//! The window moved away from leaves, which unloads the menu's own
void window_transition_context_disappear(WindowTransitioningContext *context) {
  Window *window = context->window_from;
  context->window_from = nullptr;
  if (window && (window != s_top_window) && window->window_handlers.unload) {
    window->window_handlers.unload(window);
  }
}

//! Plays the transition running on the stack to its end, as the window stack would
static void prv_finish_transition(void) {
  Animation *animation = s_stack.transition_context.animation;
  if (!animation) {
    // None: the windows swap at once
    window_transition_context_disappear(&s_stack.transition_context);
    return;
  }
  AnimationPrivate *private = (AnimationPrivate *)animation;
  private->implementation->setup(animation);
  private->implementation->update(animation, ANIMATION_NORMALIZED_MAX);
  private->handlers.stopped(animation, true, private->context);
  animation_destroy(animation);
}

bool animation_set_implementation(Animation *animation,
                                  const AnimationImplementation *implementation) {
  ((AnimationPrivate *)animation)->implementation = implementation;
  return true;
}

// The framebuffer the app draws to: an app built for a smaller display draws to one that size
static GSize s_framebuffer_size;

GSize graphics_context_get_framebuffer_size(GContext *ctx) {
  return s_framebuffer_size;
}

static bool s_dark_mode;

bool dark_mode_service_peek(void) {
  return s_dark_mode;
}

// The window the menu is on, and the clicks its click config provider subscribes
/////////////////////

static Window s_window;
static MenuLayer s_menu_layer;
// A card the menu opens over from its banner, instead of out of the menu
static Layer s_card;

typedef struct {
  ClickHandler handler;
  uint16_t repeat_interval_ms;
} Subscription;

static Subscription s_clicks[NUM_BUTTONS];
// The window clicks go to: the menu's, or the action menu's own
static Window *s_click_window;

static void prv_load_click_config(void) {
  memset(s_clicks, 0, sizeof(s_clicks));
  if (s_click_window->click_config_provider) {
    s_click_window->click_config_provider(s_click_window->click_config_context);
  }
}

static void prv_click(ButtonId button) {
  prv_load_click_config();
  cl_assert(s_clicks[button].handler);
  s_clicks[button].handler(nullptr, s_click_window->click_config_context);
}

void window_set_click_config_provider_with_context(Window *window, ClickConfigProvider provider,
                                                   void *context) {
  window->click_config_provider = provider;
  window->click_config_context = context;
}

void window_set_click_config_provider(Window *window, ClickConfigProvider provider) {
  window_set_click_config_provider_with_context(window, provider, nullptr);
}

void window_single_click_subscribe(ButtonId button_id, ClickHandler handler) {
  s_clicks[button_id] = (Subscription){.handler = handler};
  if (button_id == BUTTON_ID_BACK) {
    s_click_window->overrides_back_button = true;
  }
}

void window_single_repeating_click_subscribe(ButtonId button_id, uint16_t repeat_interval_ms,
                                             ClickHandler handler) {
  s_clicks[button_id] =
      (Subscription){.handler = handler, .repeat_interval_ms = repeat_interval_ms};
}

void window_set_overrides_back_button(Window *window, bool overrides_back_button) {
  window->overrides_back_button = overrides_back_button;
}

struct Layer *window_get_root_layer(const Window *window) {
  return (struct Layer *)&window->layer;
}

void window_set_user_data(Window *window, void *data) {
  window->user_data = data;
}

void *window_get_user_data(const Window *window) {
  return window->user_data;
}

// What the action menu measures and plays
/////////////////////

static int s_num_measures;
static int s_num_vibes;

GSize graphics_text_layout_get_max_used_size(GContext *ctx, const char *text, GFont const font,
                                             const GRect box, const GTextOverflowMode overflow_mode,
                                             const GTextAlignment alignment,
                                             GTextLayoutCacheRef layout) {
  s_num_measures++;
  return GSize(60, 24);
}

void vibes_enqueue_custom_pattern(VibePattern pattern) {
  s_num_vibes++;
}

// What the action menu tells its client
/////////////////////

#define MAX_EVENTS 16

static const ActionMenuItem *s_selections[MAX_EVENTS];
static int s_num_selections;
static int s_num_did_close;
static const ActionMenuItem *s_performed;
static const ActionMenuItem *s_closed_with;

static void prv_selection_changed(const ActionMenuItem *item, void *context) {
  cl_assert(s_num_selections < MAX_EVENTS);
  s_selections[s_num_selections++] = item;
}

static ActionMenu *prv_push(void);

static ActionMenuConfig s_config;
// The menu to open from did_close, as apps chain menus
static ActionMenuLevel *s_next_root;

static void prv_did_close(ActionMenu *action_menu, const ActionMenuItem *item, void *context) {
  s_num_did_close++;
  s_closed_with = item;
  // An action is performed before the menu closes with it
  cl_assert(!item || (item == s_performed));
  if (s_next_root) {
    s_config.root_level = s_next_root;
    s_next_root = nullptr;
    cl_assert(prv_push());
  }
}

static void prv_perform(ActionMenu *action_menu, const ActionMenuItem *item, void *context) {
  s_performed = item;
}

// A root of three actions and a submenu of two whose highlight is followed, as the alarm's sound
// submenu plays the highlighted tone
static ActionMenuLevel *s_root;
static ActionMenuLevel *s_sub;

static ActionMenuLevel *prv_create_level(uint16_t num_items) {
  ActionMenuLevel *level = calloc(1, sizeof(ActionMenuLevel) + num_items * sizeof(ActionMenuItem));
  level->num_items = num_items;
  return level;
}

// MenuLayer callbacks: one row, selected
/////////////////////

static uint16_t prv_num_rows(MenuLayer *menu_layer, uint16_t section_index, void *context) {
  return 1;
}

static void prv_draw_row(GContext *ctx, const Layer *cell_layer, MenuIndex *cell_index,
                         void *context) {
}

// Setup and Teardown
/////////////////////

void test_pill_action_menu__initialize(void) {
  s_window = (Window){};
  s_click_window = &s_window;
  s_stack = (WindowStack){};
  s_top_window = nullptr;
  s_pushed_window = nullptr;
  s_pop_transition = nullptr;
  s_removed_with = nullptr;
  s_num_renders = 0;
  s_num_appears = 0;
  s_dark_mode = false;
  s_framebuffer_size = GSize(PBL_DISPLAY_WIDTH, PBL_DISPLAY_HEIGHT);
  s_performed = nullptr;
  s_closed_with = nullptr;
  s_next_root = nullptr;
  layer_init(&s_window.layer, &GRect(0, 0, PBL_DISPLAY_WIDTH, PBL_DISPLAY_HEIGHT));
  menu_layer_init(&s_menu_layer, &GRect(0, 0, PBL_DISPLAY_WIDTH, PBL_DISPLAY_HEIGHT));
  menu_layer_set_callbacks(&s_menu_layer, nullptr,
                           &(MenuLayerCallbacks){
                             .get_num_rows = prv_num_rows,
                             .draw_row = prv_draw_row,
                           });
  menu_layer_set_selected_index(&s_menu_layer, MenuIndex(0, 0), MenuRowAlignNone, false);
  // As in system UI
  s_menu_layer.round_pill_highlight = true;
  layer_add_child(&s_window.layer, menu_layer_get_layer(&s_menu_layer));
  menu_layer_set_click_config_onto_window(&s_menu_layer, &s_window);

  s_num_selections = 0;
  s_num_did_close = 0;
  s_num_measures = 0;
  s_num_vibes = 0;
  shell_prefs_set_menu_scroll_vibe_behavior(MenuScrollNoVibe);
  s_root = prv_create_level(4);
  s_sub = prv_create_level(2);
  for (int i = 0; i < 3; i++) {
    s_root->items[i] = (ActionMenuItem){.label = "Action", .perform_action = prv_perform};
  }
  s_root->items[3] = (ActionMenuItem){.label = "Sound", .next_level = s_sub};
  s_sub->parent_level = s_root;
  s_sub->selection_changed = prv_selection_changed;
  for (int i = 0; i < 2; i++) {
    s_sub->items[i] = (ActionMenuItem){.label = "Tone", .perform_action = prv_perform};
  }
  s_config = (ActionMenuConfig){
    .root_level = s_root,
    .did_close = prv_did_close,
  };
}

void test_pill_action_menu__cleanup(void) {
  menu_layer_deinit(&s_menu_layer);
  free(s_root);
  free(s_sub);
}

static ActionMenu *prv_open(void) {
  const PillActionMenuConfig config = {
    .menu_layer = &s_menu_layer,
    .window = &s_window,
  };
  return pill_action_menu_open(&config, &s_config);
}

static ActionMenu *prv_open_from_banner(void) {
  layer_init(&s_card, &GRect(0, 0, PBL_DISPLAY_WIDTH, PBL_DISPLAY_HEIGHT));
  layer_add_child(&s_window.layer, &s_card);
  const PillActionMenuBannerConfig config = {
    .window = &s_window,
    .banner =
        {
          .bottom = 60,
          .icon_center_y = 30,
          .card = &s_card,
        },
    .color = GColorRed,
    .text_color = GColorWhite,
    .background = GColorWhite,
    .foreground = GColorBlack,
    .font = {.points = 24},
    .small_font = {.points = 18},
  };
  return pill_action_menu_open_from_banner(&config, &s_config);
}

//! Draws a frame of the action menu, the window's last layer
static void prv_draw(void) {
  Layer *layer = s_window.layer.first_child;
  while (layer->next_sibling) {
    layer = layer->next_sibling;
  }
  GContext ctx = {};
  layer->update_proc(layer, &ctx);
}

// Tests
/////////////////////

void test_pill_action_menu__hides_menu_pill_without_touching_colors(void) {
  menu_layer_set_highlight_colors(&s_menu_layer, GColorJaegerGreen, GColorWhite);
  cl_assert(prv_open());
  cl_assert(s_menu_layer.round_pill_hidden);
  // The highlight keeps its colours, which a theme refresh could otherwise overwrite
  cl_assert(
      gcolor_equal(s_menu_layer.highlight_colors[MenuLayerColorBackground], GColorJaegerGreen));
  cl_assert(!s_menu_layer.highlight_colors_follow_theme);

  prv_click(BUTTON_ID_BACK);
  cl_assert_equal_i(s_num_did_close, 1);
  cl_assert(!s_menu_layer.round_pill_hidden);
  MenuRoundShape pill;
  cl_assert(menu_layer_get_round_highlight(&s_menu_layer, &pill));
}

void test_pill_action_menu__held_buttons_repeat(void) {
  cl_assert(prv_open());
  prv_load_click_config();
  cl_assert(s_clicks[BUTTON_ID_UP].repeat_interval_ms > 0);
  cl_assert(s_clicks[BUTTON_ID_DOWN].repeat_interval_ms > 0);
}

void test_pill_action_menu__leaving_a_level_tells_it(void) {
  cl_assert(prv_open());
  // Into the submenu: it is told what it has selected
  for (int i = 0; i < 3; i++) {
    prv_click(BUTTON_ID_DOWN);
  }
  prv_click(BUTTON_ID_SELECT);
  cl_assert_equal_i(s_num_selections, 1);
  cl_assert(s_selections[0] == &s_sub->items[0]);
  prv_click(BUTTON_ID_DOWN);
  cl_assert_equal_i(s_num_selections, 2);
  cl_assert(s_selections[1] == &s_sub->items[1]);

  // Back out of it: it is told nothing is selected any more, e.g. to stop a preview
  prv_click(BUTTON_ID_BACK);
  cl_assert_equal_i(s_num_selections, 3);
  cl_assert(s_selections[2] == nullptr);
  cl_assert_equal_i(s_num_did_close, 0);
}

void test_pill_action_menu__back_restores_the_window_clicks(void) {
  const ClickConfigProvider provider = s_window.click_config_provider;
  const bool overrides_back = s_window.overrides_back_button;
  cl_assert(prv_open());
  cl_assert(s_window.click_config_provider != provider);
  prv_click(BUTTON_ID_BACK);
  cl_assert(s_window.click_config_provider == provider);
  cl_assert(s_window.click_config_context == &s_menu_layer);
  cl_assert_equal_b(s_window.overrides_back_button, overrides_back);
}

void test_pill_action_menu__pulses_at_the_ends_as_menus_do(void) {
  cl_assert(prv_open());
  // Menus are quiet at their ends unless asked
  prv_click(BUTTON_ID_UP);
  cl_assert_equal_i(s_num_vibes, 0);

  shell_prefs_set_menu_scroll_vibe_behavior(MenuScrollVibeOnLocked);
  prv_click(BUTTON_ID_UP);
  cl_assert_equal_i(s_num_vibes, 1);
  // Moving on is not an end
  prv_click(BUTTON_ID_DOWN);
  cl_assert_equal_i(s_num_vibes, 1);
}

void test_pill_action_menu__labels_are_measured_once_per_level(void) {
  cl_assert(prv_open());
  prv_draw();
  // Four labels, each measured once, whatever is drawn after
  cl_assert_equal_i(s_num_measures, 4);
  for (int i = 0; i < 3; i++) {
    prv_click(BUTTON_ID_DOWN);
    prv_draw();
  }
  cl_assert_equal_i(s_num_measures, 4);

  // The submenu's two, then the root's four again
  prv_click(BUTTON_ID_SELECT);
  prv_draw();
  prv_draw();
  cl_assert_equal_i(s_num_measures, 6);
  prv_click(BUTTON_ID_BACK);
  prv_draw();
  cl_assert_equal_i(s_num_measures, 10);
}

void test_pill_action_menu__opens_from_a_banner_as_out_of_a_menu(void) {
  const ClickConfigProvider provider = s_window.click_config_provider;
  s_root->selection_changed = prv_selection_changed;
  cl_assert(prv_open_from_banner());
  // Its first item is announced, as an ActionMenu does on opening
  cl_assert_equal_i(s_num_selections, 1);
  cl_assert(s_selections[0] == &s_root->items[0]);
  // Open at once (animations never run here): the card slid out, the menu left alone
  cl_assert_equal_i(s_card.frame.origin.x, -PBL_DISPLAY_WIDTH);
  cl_assert(!s_menu_layer.round_pill_hidden);
  prv_load_click_config();
  cl_assert(s_clicks[BUTTON_ID_DOWN].repeat_interval_ms > 0);
  prv_draw();
  cl_assert_equal_i(s_num_measures, 4);

  prv_click(BUTTON_ID_BACK);
  cl_assert_equal_i(s_num_did_close, 1);
  // The card is back, and the window has its clicks back
  cl_assert_equal_i(s_card.frame.origin.x, 0);
  cl_assert(s_window.click_config_provider == provider);
  layer_remove_from_parent(&s_card);
}

void test_pill_action_menu__a_level_of_short_items_is_a_grid(void) {
  // Seven emoji: rows of three, each item a step down the list
  ActionMenuLevel *emoji = prv_create_level(7);
  emoji->display_mode = ActionMenuLevelDisplayModeThin;
  for (int i = 0; i < 7; i++) {
    emoji->items[i] = (ActionMenuItem){.label = "E", .perform_action = prv_perform};
  }
  s_config.root_level = emoji;
  cl_assert(prv_open());
  prv_draw();
  // Each label is measured once, to fit it in its cell
  cl_assert_equal_i(s_num_measures, 7);
  for (int i = 0; i < 4; i++) {
    prv_click(BUTTON_ID_DOWN);
  }
  prv_click(BUTTON_ID_SELECT);
  cl_assert(s_performed == &emoji->items[4]);
  cl_assert_equal_i(s_num_did_close, 1);
  free(emoji);
}

// An action menu in a window of its own
/////////////////////

//! Pushes the menu over \a top_window
static ActionMenu *prv_push_over(Window *top_window) {
  s_top_window = top_window;
  ActionMenu *action_menu = pill_action_menu_push(&s_stack, &s_config);
  if (s_pushed_window) {
    // Its clicks are its window's
    s_click_window = s_pushed_window;
  }
  return action_menu;
}

static ActionMenu *prv_push(void) {
  return prv_push_over(&s_window);
}

void test_pill_action_menu__opens_in_a_window_of_its_own(void) {
  const ClickConfigProvider provider = s_window.click_config_provider;
  ActionMenu *action_menu = prv_push();
  cl_assert(action_menu && action_menu_is_hosted(action_menu));
  // Its window comes in over the one on top as the menu opens, and both are drawn as it moves
  cl_assert(s_pushed_window && (s_pushed_window != &s_window));
  s_stack.transition_context.implementation->render(&s_stack.transition_context, nullptr);
  cl_assert_equal_i(s_num_renders, 2);
  prv_finish_transition();
  cl_assert_equal_i(s_num_appears, 1);
  // The window under is back where it was, and keeps its clicks
  cl_assert_equal_i(s_window.layer.frame.origin.x, 0);
  cl_assert(s_window.click_config_provider == provider);

  prv_click(BUTTON_ID_DOWN);
  prv_click(BUTTON_ID_SELECT);
  cl_assert(s_performed == &s_root->items[1]);
  // Closing takes its window off the stack as the opening played backwards, and the menu ends
  // as the window goes, telling the app what was performed
  cl_assert(s_removed_with == s_pop_transition);
  cl_assert_equal_i(s_num_did_close, 0);
  prv_finish_transition();
  cl_assert_equal_i(s_num_did_close, 1);
  cl_assert(s_closed_with == &s_root->items[1]);
  cl_assert_equal_i(s_window.layer.frame.origin.x, 0);
}

void test_pill_action_menu__another_can_open_from_did_close(void) {
  cl_assert(prv_push());
  prv_finish_transition();
  s_next_root = s_sub;
  prv_click(BUTTON_ID_SELECT);
  // The first ends as its window goes, and the second comes in over the same window
  prv_finish_transition();
  cl_assert_equal_i(s_num_did_close, 1);
  cl_assert(s_closed_with == &s_root->items[0]);
  cl_assert(s_pushed_window);
  cl_assert(s_stack.transition_context.window_from == &s_window);
  prv_finish_transition();
  prv_click(BUTTON_ID_SELECT);
  prv_finish_transition();
  cl_assert_equal_i(s_num_did_close, 2);
  cl_assert(s_closed_with == &s_sub->items[0]);
}

void test_pill_action_menu__closes_at_once_without_animation(void) {
  ActionMenu *action_menu = prv_push();
  prv_finish_transition();
  action_menu_close(action_menu, false /* animated */);
  cl_assert(s_removed_with == &g_window_transition_none_implementation);
  prv_finish_transition();
  cl_assert_equal_i(s_num_did_close, 1);
}

void test_pill_action_menu__ends_with_its_window(void) {
  cl_assert(prv_push());
  prv_finish_transition();
  // Taken off the stack from elsewhere, e.g. as the app exits
  s_pushed_window->window_handlers.unload(s_pushed_window);
  cl_assert_equal_i(s_num_did_close, 1);
  cl_assert(!s_closed_with);
}

void test_pill_action_menu__needs_a_window_to_open_over(void) {
  cl_assert(!prv_push_over(nullptr));
  cl_assert(!s_pushed_window);
  cl_assert_equal_i(s_num_did_close, 0);
}

// As apps open action menus
/////////////////////

void test_pill_action_menu__apps_get_it_from_the_action_menu_api(void) {
  s_top_window = &s_window;
  ActionMenu *action_menu = app_action_menu_open(&s_config);
  cl_assert(action_menu && action_menu_is_hosted(action_menu));
  cl_assert(s_pushed_window && (s_pushed_window != &s_window));
  s_click_window = s_pushed_window;
  prv_finish_transition();
  prv_click(BUTTON_ID_BACK);
  prv_finish_transition();
  cl_assert_equal_i(s_num_did_close, 1);
}

void test_pill_action_menu__apps_get_the_action_menu_window_with_nothing_to_open_over(void) {
  ActionMenu *action_menu = app_action_menu_open(&s_config);
  cl_assert(action_menu && !action_menu_is_hosted(action_menu));
  cl_assert(!s_pushed_window);
  // The ActionMenu window ends as it unloads
  Window *window = (Window *)action_menu;
  window->window_handlers.unload(window);
  cl_assert_equal_i(s_num_did_close, 1);
}

void test_pill_action_menu__apps_built_for_a_smaller_display_get_the_action_menu_window(void) {
  // A Chalk app on a bigger round display draws to a 180 px framebuffer
  s_framebuffer_size = GSize(180, 180);
  s_top_window = &s_window;
  ActionMenu *action_menu = app_action_menu_open(&s_config);
  cl_assert(action_menu && !action_menu_is_hosted(action_menu));
  cl_assert(!s_pushed_window);
  Window *window = (Window *)action_menu;
  window->window_handlers.unload(window);
  cl_assert_equal_i(s_num_did_close, 1);
}

void test_pill_action_menu__apps_can_nest_levels_deeply(void) {
  // A chain of eight levels, each the only item of the one above
  ActionMenuLevel *levels[8];
  for (int i = 0; i < 8; i++) {
    levels[i] = prv_create_level(1);
    if (i > 0) {
      levels[i - 1]->items[0] = (ActionMenuItem){.label = "More", .next_level = levels[i]};
      levels[i]->parent_level = levels[i - 1];
    }
  }
  levels[7]->items[0] = (ActionMenuItem){.label = "Action", .perform_action = prv_perform};
  s_config.root_level = levels[0];
  cl_assert(prv_open());
  for (int i = 0; i < 8; i++) {
    prv_click(BUTTON_ID_SELECT);
  }
  cl_assert(s_performed == &levels[7]->items[0]);
  for (int i = 0; i < 8; i++) {
    free(levels[i]);
  }
}
