/* SPDX-FileCopyrightText: 2026 Core Devices LLC */
/* SPDX-License-Identifier: Apache-2.0 */

#include <stddef.h>
#include <string.h>

#include <pbl/util/math.h>
#include <pbl/util/trig.h>

#include <applib/applib_malloc.auto.h>
#include <pebble/applib/dark_mode_service.h>
#include <pebble/applib/graphics/gdraw_command_image.h>
#include <pebble/applib/graphics/gdraw_command_transforms.h>
#include <pebble/applib/graphics/graphics.h>
#include <pebble/applib/graphics/graphics_circle.h>
#include <pebble/applib/graphics/graphics_private.h>
#include <pebble/applib/graphics/text.h>
#include <pebble/applib/ui/action_menu_window_private.h>
#include <pebble/applib/ui/animation.h>
#include <pebble/applib/ui/animation_interpolate.h>
#include <pebble/applib/ui/layer.h>
#include <pebble/applib/ui/menu_layer_private.h>
#include <pebble/applib/ui/pill_action_menu.h>
#include <pebble/applib/ui/window_private.h>
#include <pebble/applib/ui/window_stack.h>
#include <pebble/applib/ui/window_stack_private.h>
#include <pebble/services/timeline/notification_layout.h>
#include <pebble/shell/prefs_syscalls.h>
#include <pebble/ui/system_ui.h>

#ifdef CONFIG_TOUCH
#include "scroll_layer.h"

#include <pebble/applib/ui/recognizer/touch_nav.h>
#include <pebble/core/pebble_tasks.h>
#include <pebble/process_state/app_state/app_state.h>
#endif

#if PBL_ROUND

#define CENTER_X      (PBL_DISPLAY_WIDTH / 2)
#define CENTER_Y      (PBL_DISPLAY_HEIGHT / 2)
#define SCREEN_RADIUS (PBL_DISPLAY_WIDTH / 2)

// The circle the menu settles into: the round notification banner's circle, turned a quarter
// round so it hangs off the left edge as deep as the banner hangs off the top, with the icon where
// the banner has it.
#define BUBBLE_RADIUS     BANNER_CIRCLE_RADIUS
#define BUBBLE_CENTER_X   LAYOUT_TOP_BANNER_CENTER_Y_ROUND
#define BUBBLE_ICON_INSET (LAYOUT_TOP_BANNER_ICON_CENTER_Y_ROUND - BUBBLE_CENTER_X)
// A banner scrolled out of sight starts from a small circle just above the screen.
#define HIDDEN_START_RADIUS  14
#define HIDDEN_START_Y       (-HIDDEN_START_RADIUS - 2)
#define HIDDEN_BANNER_BOTTOM 4

//! The first row starts this many rows above the centre, and the last stops as many below it
#define EDGE_ROWS 2

//! A row is this much taller than its font's size, its pill this much shorter than the row
#define ROW_PADDING      14
#define ROW_PILL_PADDING 6
#define TEXT_LEFT        (BUBBLE_CENTER_X + BUBBLE_RADIUS + 8)
#define TEXT_RIGHT       (PBL_DISPLAY_WIDTH - 10)
#define ROW_EDGE_GAP     8
#define ROW_MIN_WIDTH    60
// A tap this far left of the text column still picks a row.
#define TAP_SLACK_PX 10

//! A shape with corners this round or more is filled a scanline at a time
#define LARGE_SHAPE_RADIUS 64
//! The row's content is clipped to the morphing shape in this many bands
#define CONTENT_BANDS 6

#define OPEN_MS  320
#define GLIDE_MS 150
//! Rows settling further than this take a Moook's lead in; nearer, they cut straight to the end
#define SETTLE_MOOOK_IN_PX 24

#define CLICK_REPEAT_MS 100

//! Levels shown as a grid have this many items to a row, as the ActionMenu draws them on round
#define GRID_COLUMNS 3

#define MAX_DEPTH 8

typedef struct PillActionMenu {
  ActionMenu *action_menu;
  Window *window;
  Layer layer;
  bool closing;
  //! Closing from all the way open, it lands with the bounce it opened with
  bool closing_bounces;
  bool from_banner;
  //! In a window of its own, over the window it opened from (see pill_action_menu_push)
  bool in_window;
  //! That window is going: the menu ends with it
  bool unloading;

  GColor color;
  GColor text_color;
  GColor background;
  GColor foreground;
  PillActionMenuFont font;
  PillActionMenuFont small_font;
  int16_t row_height;
  ClickConfigProvider window_click_config;
  void *window_click_context;
  bool window_overrides_back;

  GDrawCommandImage *icon;
  GDrawCommandImage *scaled_icon;
  size_t icon_size;

  // The level shown and the ones it was reached from, each with its selection
  const ActionMenuLevel *levels[MAX_DEPTH];
  uint16_t selected[MAX_DEPTH];
  uint8_t depth;
  // How wide each label of the level shown is at the large size, -1 until first drawn
  int16_t *label_widths;

  union {
    // Out of a menu: its selected row, on screen with the menu at rest, its pill and its cell
    struct {
      MenuLayer *menu_layer;
      MenuRoundShape pill;
      GRect frame;
    } row;
    // Out of a banner: the circle it starts as, in polar form around the screen centre
    struct {
      int32_t angle;
      int32_t distance;
      int32_t radius;
      int32_t icon_inset;
      int16_t cover_bottom; // rows 0..this are the banner, covered as the motion starts
      Layer *card;          // slid left in step with the actions' edge
      int16_t card_x;       // the card's resting x
    } banner;
  };

  Animation *motion;
  int32_t progress; // 0..1000, linear in time; eased when drawing
  int32_t motion_from;
  int32_t motion_to;

  Animation *glide;
  int32_t list_pos;
  int32_t glide_from;
  int32_t glide_to;

#ifdef CONFIG_TOUCH
  TouchNavWidgetNode touch_node;
  bool touch_registered;
  //! A touchdown stopped the rows moving: the tap it may become is a stop, not a pick
  bool tap_swallow;

  // While a finger moves the rows, and as they settle after, the pill is on its own, over them
  Layer pill_layer;
  //! Where its labels reach below it
  Layer pill_below_layer;
  bool loose;
  bool dragging;
  int32_t pill_y; // its centre, from the middle of the screen
  // Where the list and the pill were as the drag began, and the column it keeps
  int32_t drag_from;
  int32_t pill_from;
  uint16_t drag_column;

  Animation *settle;
  bool settle_coasts;
  bool settle_moooks_in;
  int32_t settle_from;
  int32_t settle_to;
  int32_t settle_pill_from;
  int32_t settle_pill_to;
#endif

  Window own_window;
} PillActionMenu;

// ---------------------------------------------------------------------------------------------
// Helpers

static int32_t prv_lerp(int32_t from, int32_t to, int32_t e) {
  return from + (((to - from) * e) / 1000);
}

//! How far the opening has gone, eased, in thousandths: past 1000 as it overshoots, and closing
//! from all the way open, past 0 as it lands
static int32_t prv_eased(PillActionMenu *menu) {
  if (menu->closing_bounces) {
    return 1000 - interpolate_ease_out_overshoot(1000 - menu->progress);
  }
  return interpolate_ease_out_overshoot(menu->progress);
}

static const ActionMenuLevel *prv_level(PillActionMenu *menu) {
  return menu->levels[menu->depth - 1];
}

static uint16_t prv_count(PillActionMenu *menu) {
  return prv_level(menu)->num_items;
}

static uint16_t prv_selected(PillActionMenu *menu) {
  return menu->selected[menu->depth - 1];
}

//! Items side by side on a row: a level of short items, e.g. emoji, is a grid, with as few columns
//! as items when they fit on one row
static uint16_t prv_columns(PillActionMenu *menu) {
  const ActionMenuLevel *level = prv_level(menu);
  if (level->display_mode == ActionMenuLevelDisplayModeWide) {
    return 1;
  }
  return (uint16_t)PBL_CLAMP(level->num_items, 1, GRID_COLUMNS);
}

static uint16_t prv_row_count(PillActionMenu *menu) {
  const uint16_t columns = prv_columns(menu);
  return (uint16_t)((prv_count(menu) + columns - 1) / columns);
}

static bool prv_accepts_input(PillActionMenu *menu) {
  return !menu->closing && !action_menu_is_frozen(menu->action_menu);
}

static MenuRoundShape prv_bubble(void) {
  return (MenuRoundShape){
    .box = GRect(BUBBLE_CENTER_X - BUBBLE_RADIUS, CENTER_Y - BUBBLE_RADIUS, 2 * BUBBLE_RADIUS,
                 2 * BUBBLE_RADIUS),
    .radius = BUBBLE_RADIUS,
  };
}

//! Where the menu's selected row is now, on screen, with the window's content at rest
static void prv_capture_row(PillActionMenu *menu) {
  MenuLayer *menu_layer = menu->row.menu_layer;
  Layer *root = window_get_root_layer(menu->window);
  const GRect slid = root->bounds;
  root->bounds.origin.x = 0;
  GRect content;
  layer_get_global_frame(&menu_layer->scroll_layer.content_sublayer, &content);
  const GRect highlight = menu_layer->inverter.layer.frame;
  menu->row.frame =
      GRect(content.origin.x + highlight.origin.x, content.origin.y + highlight.origin.y,
            highlight.size.w, highlight.size.h);
  if (!menu_layer_get_round_highlight(menu_layer, &menu->row.pill)) {
    menu->row.pill = (MenuRoundShape){
      .box = grect_inset(menu->row.frame, GEdgeInsets(3)),
      .radius = (menu->row.frame.size.h - 6) / 2,
    };
  }
  root->bounds = slid;
}

//! The circle where \a banner is on screen: a big one whose lower edge is the banner's curve, or,
//! scrolled away, a small one just above the top edge
static void prv_capture_banner(PillActionMenu *menu, const PillActionMenuBanner *banner) {
  int32_t start_y;
  if (banner->bottom > HIDDEN_BANNER_BOTTOM) {
    menu->banner.radius = BANNER_CIRCLE_RADIUS;
    start_y = banner->bottom - BANNER_CIRCLE_RADIUS;
    menu->banner.icon_inset = banner->icon_center_y - start_y;
    menu->banner.cover_bottom = banner->bottom;
  } else {
    menu->banner.radius = HIDDEN_START_RADIUS;
    start_y = HIDDEN_START_Y;
    menu->banner.icon_inset = 0;
    menu->banner.cover_bottom = -1;
  }
  menu->banner.distance = CENTER_Y - start_y;
  menu->banner.angle = atan2_lookup((int16_t)(start_y - CENTER_Y), 0);
  if (menu->banner.angle < TRIG_MAX_ANGLE / 2) {
    menu->banner.angle += TRIG_MAX_ANGLE;
  }
  menu->banner.card = banner->card;
  menu->banner.card_x = banner->card ? banner->card->frame.origin.x : 0;
}

// ---------------------------------------------------------------------------------------------
// Drawing

static void prv_draw_icon(PillActionMenu *menu, GContext *ctx, GPoint center, int32_t scale) {
  GDrawCommandImage *icon = menu->icon;
  if (!icon || (scale <= 0)) {
    return;
  }
  const GSize size = gdraw_command_image_get_bounds_size(icon);
  if ((scale >= 1000) || !menu->scaled_icon) {
    gdraw_command_image_draw(ctx, icon, GPoint(center.x - size.w / 2, center.y - size.h / 2));
    return;
  }
  const GSize scaled = GSize(size.w * scale / 1000, size.h * scale / 1000);
  if ((scaled.w <= 0) || (scaled.h <= 0)) {
    return;
  }
  memcpy(menu->scaled_icon, icon, menu->icon_size);
  gdraw_command_image_scale(menu->scaled_icon, scaled);
  gdraw_command_image_draw(ctx, menu->scaled_icon,
                           GPoint(center.x - scaled.w / 2, center.y - scaled.h / 2));
}

//! How wide label \a i of the level shown is at the large size, measured once per level
static int16_t prv_label_width(PillActionMenu *menu, GContext *ctx, uint16_t i) {
  int16_t *width = menu->label_widths ? &menu->label_widths[i] : nullptr;
  if (width && (*width >= 0)) {
    return *width;
  }
  const GSize size = graphics_text_layout_get_max_used_size(
      ctx, prv_level(menu)->items[i].label ?: "", menu->font.font,
      GRect(0, 0, 400, menu->row_height - ROW_PILL_PADDING), GTextOverflowModeTrailingEllipsis,
      GTextAlignmentLeft, nullptr);
  if (width) {
    *width = size.w;
  }
  return size.w;
}

//! The span of the round screen at \a dy from its centre that rows are laid out in
static void prv_span_at(int32_t dy, int32_t *left, int32_t *right) {
  const int32_t half_chord =
      integer_sqrt(PBL_MAX((int64_t)SCREEN_RADIUS * SCREEN_RADIUS - dy * dy, 0));
  *left = PBL_MAX(CENTER_X - half_chord + ROW_EDGE_GAP, TEXT_LEFT);
  *right = PBL_MIN(CENTER_X + half_chord - ROW_EDGE_GAP, TEXT_RIGHT);
}

//! The columns of a grid, the same on every row so that they line up: as wide as the screen is
//! halfway along the rows next to the middle one
static void prv_grid_span(PillActionMenu *menu, int32_t *left, int32_t *right) {
  prv_span_at((EDGE_ROWS * menu->row_height) - (menu->row_height / 2), left, right);
}

//! The pill moves on its own, over the rows, as a finger moves them
static bool prv_pill_is_loose(PillActionMenu *menu) {
#ifdef CONFIG_TOUCH
  return menu->loose;
#else
  return false;
#endif
}

//! How far the rows are from where they rest, as they come in and go
static int16_t prv_shift(PillActionMenu *menu) {
  return (int16_t)(PBL_DISPLAY_WIDTH * (1000 - prv_eased(menu)) / 1000);
}

//! The font of item \a i in a span \a w across: a step smaller if too long for it
static const PillActionMenuFont *prv_item_font(PillActionMenu *menu, GContext *ctx, uint16_t i,
                                               int16_t w) {
  return (prv_label_width(menu, ctx, i) <= w - 12) ? &menu->font : &menu->small_font;
}

//! How wide the pill is under item \a i in a grid's cell \a w across: as wide as its label, and
//! no narrower than round
static int16_t prv_cell_pill_width(PillActionMenu *menu, GContext *ctx, uint16_t i, int16_t w) {
  const int16_t pill_height = menu->row_height - ROW_PILL_PADDING;
  const PillActionMenuFont *font = prv_item_font(menu, ctx, i, w);
  const int16_t text_w =
      (int16_t)(prv_label_width(menu, ctx, i) * font->points / menu->font.points);
  return (int16_t)PBL_CLAMP(text_w + 12, pill_height, w);
}

//! Item \a i in the span \a x, \a w across, centred on \a center_y. Selected, it is on a pill as
//! wide as the span or, in a grid's cell, as its label. \a on_pill draws it as on the pill, for the
//! pill on its own.
static void prv_draw_item(PillActionMenu *menu, GContext *ctx, uint16_t i, int16_t x, int16_t w,
                          int32_t center_y, bool in_cell, bool on_pill) {
  const PillActionMenuFont *font = prv_item_font(menu, ctx, i, w);
  const bool selected = (i == prv_selected(menu)) && !prv_pill_is_loose(menu);
  if (selected) {
    const int16_t pill_height = menu->row_height - ROW_PILL_PADDING;
    const int16_t pill_w = in_cell ? prv_cell_pill_width(menu, ctx, i, w) : w;
    const GRect pill =
        GRect(x + ((w - pill_w) / 2), center_y - (pill_height / 2), pill_w, pill_height);
    graphics_context_set_fill_color(ctx, menu->color);
    graphics_fill_round_rect(ctx, &pill, pill_height / 2, GCornersAll);
  }
  graphics_context_set_text_color(ctx, (selected || on_pill) ? menu->text_color : menu->foreground);
  const int16_t inset = in_cell ? 2 : 8;
  // Gothic draws its letters about a quarter of its size below the top of the box
  graphics_draw_text(
      ctx, prv_level(menu)->items[i].label ?: "", font->font,
      GRect(x + inset, center_y - (font->points * 7 / 10), w - (2 * inset), font->points + 8),
      GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, nullptr);
}

//! The rows between \a top and \a bottom on screen, moved by \a offset. \a on_pill draws them as
//! on the pill, for the pill on its own.
static void prv_draw_rows(PillActionMenu *menu, GContext *ctx, int16_t shift, GPoint offset,
                          bool on_pill, int16_t top, int16_t bottom) {
  const uint16_t count = prv_count(menu);
  const uint16_t columns = prv_columns(menu);
  const int16_t row_height = menu->row_height;
  // A grid's columns are the same on every row, so that they line up
  int32_t grid_left;
  int32_t grid_right;
  prv_grid_span(menu, &grid_left, &grid_right);
  const int16_t cell_w = (int16_t)((grid_right - grid_left) / columns);
  for (uint16_t row = 0; row < prv_row_count(menu); row++) {
    const int32_t center_y = CENTER_Y + ((int32_t)row - EDGE_ROWS) * row_height - menu->list_pos;
    if ((center_y + (row_height / 2) < 0) || (center_y - (row_height / 2) > PBL_DISPLAY_HEIGHT)) {
      continue;
    }
    if ((center_y + (row_height / 2) <= top) || (center_y - (row_height / 2) >= bottom)) {
      continue;
    }
    // Keep each row inside the round screen at its height
    int32_t left;
    int32_t right;
    prv_span_at(center_y - CENTER_Y, &left, &right);
    if (right - left < ROW_MIN_WIDTH) {
      continue;
    }
    if (columns == 1) {
      prv_draw_item(menu, ctx, row, (int16_t)(left + shift + offset.x), (int16_t)(right - left),
                    center_y + offset.y, false /* in_cell */, on_pill);
      continue;
    }
    for (uint16_t column = 0; (column < columns) && ((row * columns) + column < count); column++) {
      prv_draw_item(menu, ctx, (uint16_t)((row * columns) + column),
                    (int16_t)(grid_left + shift + offset.x + (column * cell_w)), cell_w,
                    center_y + offset.y, true /* in_cell */, on_pill);
    }
  }
}

//! The selected row's content, as the menu draws it highlighted, where the row is now, within
//! \a clip: it stays in the highlight colours inside the morphing shape as the menu slides away
static void prv_draw_row_content(PillActionMenu *menu, GContext *ctx, GRect clip, int16_t shift) {
  MenuLayer *menu_layer = menu->row.menu_layer;
  if (!menu_layer->callbacks.draw_row) {
    return;
  }
  const GDrawState prev_state = graphics_context_get_drawing_state(ctx);
  const GRect row = menu->row.frame;
  Layer cell = {
    .frame = GRect(0, 0, row.size.w, row.size.h),
    .bounds = GRect(0, 0, row.size.w, row.size.h),
    .is_highlighted = true,
  };
  GRect drawing_box = ctx->draw_state.drawing_box;
  drawing_box.origin.x += row.origin.x + shift;
  drawing_box.origin.y += row.origin.y;
  drawing_box.size = row.size;
  ctx->draw_state.drawing_box = drawing_box;
  clip.origin = gpoint_add(clip.origin, prev_state.drawing_box.origin);
  grect_clip(&clip, &prev_state.clip_box);
  ctx->draw_state.clip_box = clip;
  ctx->draw_state.text_color = menu->text_color;
  ctx->draw_state.tint_color = menu->text_color;
  ctx->draw_state.fill_color = menu->color;
  MenuIndex index = menu_layer->selection.index;
  menu_layer->callbacks.draw_row(ctx, &cell, &index, menu_layer->callback_context);
  graphics_context_set_drawing_state(ctx, prev_state);
}

//! Fills \a shape as the menu fills its pill while it is small. Bigger, the round rect and circle
//! fills leave steps along corners that size, so fill it a scanline at a time, from where its
//! round ends cross each one, with antialiased ends.
static void prv_fill_shape(GContext *ctx, const MenuRoundShape *shape) {
  const GRect box = shape->box;
  const int32_t r = shape->radius;
  if (r < LARGE_SHAPE_RADIUS) {
    graphics_fill_round_rect(ctx, &box, (uint16_t)r, GCornersAll);
    return;
  }
  GBitmap *framebuffer = graphics_capture_frame_buffer(ctx);
  if (!framebuffer) {
    return;
  }
  const GPoint origin = ctx->draw_state.drawing_box.origin;
  const GRect clip = ctx->draw_state.clip_box;
  const int32_t one = FIXED_S16_3_ONE.raw_value;
  const int32_t r_fixed = r * one;
  // The centres of the round ends' rows, in fixed point
  const int32_t top_center = (box.origin.y * one) + r_fixed;
  const int32_t bottom_center = (grect_get_max_y(&box) * one) - r_fixed;
  const int16_t first = PBL_MAX(box.origin.y, clip.origin.y - origin.y);
  const int16_t last = PBL_MIN(grect_get_max_y(&box), grect_get_max_y(&clip) - origin.y);
  for (int16_t y = first; y < last; y++) {
    const int32_t row_center = (y * one) + (one / 2);
    int32_t dy = 0;
    if (row_center < top_center) {
      dy = top_center - row_center;
    } else if (row_center > bottom_center) {
      dy = row_center - bottom_center;
    }
    if (dy >= r_fixed) {
      continue;
    }
    const int32_t inset =
        r_fixed - (int32_t)integer_sqrt(((int64_t)r_fixed * r_fixed) - ((int64_t)dy * dy));
    const Fixed_S16_3 left = {.raw_value = (int16_t)(((box.origin.x + origin.x) * one) + inset)};
    const Fixed_S16_3 right = {
      .raw_value = (int16_t)(((grect_get_max_x(&box) + origin.x) * one) - inset - one)
    };
    if (right.raw_value >= left.raw_value) {
      graphics_private_draw_horizontal_line_prepared(ctx, framebuffer, &ctx->draw_state.clip_box,
                                                     y + origin.y, left, right,
                                                     ctx->draw_state.fill_color);
    }
  }
  graphics_release_frame_buffer(ctx, framebuffer);
}

//! The row's pill moves left and morphs into the circle, a single shape on every frame
static void prv_draw_row_morph(PillActionMenu *menu, GContext *ctx, int32_t e) {
  const MenuRoundShape bubble = prv_bubble();
  const MenuRoundShape shape = menu_round_morph(&menu->row.pill, &bubble, e);
  graphics_context_set_fill_color(ctx, menu->color);
  prv_fill_shape(ctx, &shape);
  // The row's content stays in the highlight colours inside the shape, in bands narrowed to its
  // round ends, so none of it shows over the background beside them
  const GRect box = shape.box;
  const int32_t r = shape.radius;
  const int16_t row_top = menu->row.frame.origin.y;
  const int16_t row_bottom = grect_get_max_y(&menu->row.frame);
  const int16_t band_h = (menu->row.frame.size.h + CONTENT_BANDS - 1) / CONTENT_BANDS;
  for (int16_t y0 = row_top; y0 < row_bottom; y0 += band_h) {
    const int16_t top = PBL_MAX(y0, box.origin.y);
    const int16_t bottom = PBL_MIN(PBL_MIN(y0 + band_h, row_bottom), grect_get_max_y(&box));
    if (bottom <= top) {
      continue;
    }
    const int32_t d =
        PBL_CLAMP(PBL_MAX((box.origin.y + r) - top, bottom - (grect_get_max_y(&box) - r)), 0, r);
    const int16_t inset = (int16_t)(r - integer_sqrt((r * r) - (d * d)));
    const GRect band = GRect(box.origin.x + inset, top, box.size.w - (2 * inset), bottom - top);
    if (band.size.w > 0) {
      prv_draw_row_content(menu, ctx, band, (int16_t)(-PBL_DISPLAY_WIDTH * e / 1000));
    }
  }

  // The icon grows in from the pill's left end to where the circle holds it
  const GPoint from = GPoint(menu->row.pill.box.origin.x + menu->row.pill.radius,
                             menu->row.pill.box.origin.y + (menu->row.pill.box.size.h / 2));
  const GPoint to = GPoint(BUBBLE_CENTER_X + BUBBLE_ICON_INSET, CENTER_Y);
  prv_draw_icon(menu, ctx, GPoint(prv_lerp(from.x, to.x, e), prv_lerp(from.y, to.y, e)),
                PBL_CLAMP(e, 0, 1000));
}

//! The banner swings around the screen centre from the top to the left edge
static void prv_draw_banner_swing(PillActionMenu *menu, GContext *ctx, int32_t e) {
  const int32_t angle = prv_lerp(menu->banner.angle, TRIG_MAX_ANGLE / 2, e);
  const int32_t distance = prv_lerp(menu->banner.distance, CENTER_X - BUBBLE_CENTER_X, e);
  const int32_t radius = PBL_MAX(prv_lerp(menu->banner.radius, BUBBLE_RADIUS, e), 1);
  const int32_t cos_a = cos_lookup(angle);
  const int32_t sin_a = sin_lookup(angle);
  const GPoint center = GPoint(CENTER_X + cos_a * distance / TRIG_MAX_RATIO,
                               CENTER_Y + sin_a * distance / TRIG_MAX_RATIO);
  graphics_context_set_fill_color(ctx, menu->color);
  graphics_fill_circle(ctx, center, (uint16_t)radius);

  // The icon sits on the side of the circle facing the screen centre, so it turns with it
  const int32_t inset = prv_lerp(menu->banner.icon_inset, BUBBLE_ICON_INSET, e);
  const GPoint icon_center =
      GPoint(center.x - cos_a * inset / TRIG_MAX_RATIO, center.y - sin_a * inset / TRIG_MAX_RATIO);
  prv_draw_icon(menu, ctx, icon_center, PBL_MIN((radius - 6) * 1000 / 24, 1000));
}

static void prv_update_proc(Layer *layer, GContext *ctx) {
  PillActionMenu *menu = (PillActionMenu *)((uint8_t *)layer - offsetof(PillActionMenu, layer));
  const GRect bounds = layer->bounds;
  const int32_t e = prv_eased(menu);

  // The actions come in from the right behind a sweeping edge, as what was there slides out to
  // the left; a banner on it is covered, as it is now the circle
  graphics_context_set_fill_color(ctx, menu->background);
  if (menu->from_banner && (menu->banner.cover_bottom >= 0)) {
    graphics_fill_rect(ctx, &GRect(0, 0, bounds.size.w, menu->banner.cover_bottom + 1));
  }
  const int32_t edge = PBL_MAX(PBL_DISPLAY_WIDTH - (PBL_DISPLAY_WIDTH * e / 1000), 0);
  if (edge < bounds.size.w) {
    graphics_fill_rect(ctx, &GRect(edge, 0, bounds.size.w - edge, bounds.size.h));
  }
  prv_draw_rows(menu, ctx, prv_shift(menu), GPointZero, false /* on_pill */, 0, PBL_DISPLAY_HEIGHT);

  if (menu->from_banner) {
    prv_draw_banner_swing(menu, ctx, e);
  } else {
    prv_draw_row_morph(menu, ctx, e);
  }
}

// ---------------------------------------------------------------------------------------------
// Touch

static void prv_move(PillActionMenu *menu, int16_t items);
static void prv_activate(PillActionMenu *menu, uint16_t index);
static void prv_close(PillActionMenu *menu);
static void prv_notify_level(PillActionMenu *menu, const ActionMenuItem *item);

#ifdef CONFIG_TOUCH
struct TouchNavState *modal_manager_get_touch_nav_state(void);

static TouchNavState *prv_touch_nav_state(void) {
  return (pebble_task_get_current() == PebbleTask_App) ? app_state_get_touch_nav_state()
                                                       : modal_manager_get_touch_nav_state();
}

static void prv_unschedule(Animation **animation);

static int32_t prv_max_scroll(PillActionMenu *menu) {
  const uint16_t rows = prv_row_count(menu);
  return menu_round_list_scroll(rows - 1, rows, menu->row_height, EDGE_ROWS);
}

//! Where the pill on its own is drawn: \a pill_y from the middle of the screen, as wide as the
//! selected item's pill is on its row, and on down to the bottom of the screen: text only draws
//! whole lines within its clip, so the pill's labels are drawn whole, then covered below the pill
//! by the rows as the menu draws them
static GRect prv_pill_rect(PillActionMenu *menu) {
  GContext *ctx = graphics_context_get_current_context();
  const int16_t pill_height = menu->row_height - ROW_PILL_PADDING;
  const int16_t top = (int16_t)(CENTER_Y + menu->pill_y - (pill_height / 2));
  const int16_t shift = prv_shift(menu);
  int32_t left;
  int32_t right;
  const uint16_t columns = prv_columns(menu);
  if (columns == 1) {
    prv_span_at(menu->pill_y, &left, &right);
    return GRect(left + shift, top, right - left, PBL_DISPLAY_HEIGHT - top);
  }
  prv_grid_span(menu, &left, &right);
  const int16_t cell_w = (int16_t)((right - left) / columns);
  const uint16_t i = prv_selected(menu);
  const int16_t pill_w = prv_cell_pill_width(menu, ctx, i, cell_w);
  const int16_t x = (int16_t)(left + shift + ((i % columns) * cell_w));
  return GRect(x + ((cell_w - pill_w) / 2), top, pill_w, PBL_DISPLAY_HEIGHT - top);
}

//! The pill on its own where it is now, the item under it selected
static void prv_place_pill(PillActionMenu *menu) {
  const uint16_t columns = prv_columns(menu);
  const uint16_t row = menu_round_list_row_at(menu->pill_y, menu->list_pos, menu->row_height,
                                              EDGE_ROWS, prv_row_count(menu));
  const uint16_t index =
      (uint16_t)PBL_MIN((row * columns) + menu->drag_column, (uint16_t)(prv_count(menu) - 1));
  if (index != prv_selected(menu)) {
    menu->selected[menu->depth - 1] = index;
    prv_notify_level(menu, &prv_level(menu)->items[index]);
    // A finger, or the rows it set going, moved the pill onto another item
    menu_layer_touch_haptics_tick();
  }
  const GRect frame = prv_pill_rect(menu);
  layer_set_frame(&menu->pill_layer, &frame);
  const int16_t pill_height = menu->row_height - ROW_PILL_PADDING;
  const GRect below = GRect(0, pill_height, frame.size.w, frame.size.h - pill_height);
  layer_set_frame(&menu->pill_below_layer, &below);
  layer_mark_dirty(&menu->layer);
}

static void prv_set_loose(PillActionMenu *menu, bool loose) {
  menu->loose = loose;
  layer_set_hidden(&menu->pill_layer, !loose);
  if (loose) {
    prv_place_pill(menu);
  }
  layer_mark_dirty(&menu->layer);
}

//! The pill back on its row, the rows where they are
static void prv_touch_stop(PillActionMenu *menu) {
  prv_unschedule(&menu->settle);
  menu->dragging = false;
  if (menu->loose) {
    prv_set_loose(menu, false);
  }
}

static void prv_pill_update_proc(Layer *layer, GContext *ctx) {
  PillActionMenu *menu =
      (PillActionMenu *)((uint8_t *)layer - offsetof(PillActionMenu, pill_layer));
  const GRect frame = layer->frame;
  const int16_t pill_height = menu->row_height - ROW_PILL_PADDING;
  const GRect pill = GRect(0, 0, frame.size.w, pill_height);
  graphics_context_set_fill_color(ctx, menu->color);
  graphics_fill_round_rect(ctx, &pill, pill_height / 2, GCornersAll);
  prv_draw_rows(menu, ctx, prv_shift(menu), GPoint(-frame.origin.x, -frame.origin.y),
                true /* on_pill */, frame.origin.y, frame.origin.y + pill_height);
}

//! Below the pill, over what the pill's labels drew there, the rows as the menu draws them
static void prv_pill_below_update_proc(Layer *layer, GContext *ctx) {
  PillActionMenu *menu =
      (PillActionMenu *)((uint8_t *)layer - offsetof(PillActionMenu, pill_below_layer));
  const GRect pill = menu->pill_layer.frame;
  const GRect frame = layer->frame;
  const GRect bounds = GRect(0, 0, frame.size.w, frame.size.h);
  const int16_t top = pill.origin.y + frame.origin.y;
  graphics_context_set_fill_color(ctx, menu->background);
  graphics_fill_rect(ctx, &bounds);
  prv_draw_rows(menu, ctx, prv_shift(menu), GPoint(-pill.origin.x, -top), false /* on_pill */, top,
                PBL_DISPLAY_HEIGHT);
}

//! \a p of the way from \a from to \a to as the rows settle: coasting on, decelerating from the
//! finger's speed, as touch lists do, or in a Moook
static int32_t prv_settle_value(PillActionMenu *menu, int32_t from, int32_t to, int32_t p) {
  if (menu->settle_coasts) {
    const int64_t left = ANIMATION_NORMALIZED_MAX - p;
    const int64_t eased =
        ANIMATION_NORMALIZED_MAX -
        ((left * left * left) / ((int64_t)ANIMATION_NORMALIZED_MAX * ANIMATION_NORMALIZED_MAX));
    return from + (int32_t)(((int64_t)(to - from) * eased) / ANIMATION_NORMALIZED_MAX);
  }
  return (int32_t)(menu->settle_moooks_in
                       ? interpolate_moook(p, from, to)
                       : interpolate_moook_out(p, from, to, 0, true /* bounce_back */));
}

static void prv_settle_update(Animation *animation, const AnimationProgress p) {
  PillActionMenu *menu = animation_get_context(animation);
  menu->list_pos = prv_settle_value(menu, menu->settle_from, menu->settle_to, p);
  menu->pill_y = prv_settle_value(menu, menu->settle_pill_from, menu->settle_pill_to, p);
  prv_place_pill(menu);
}

static void prv_settle_stopped(Animation *animation, bool finished, void *context) {
  PillActionMenu *menu = context;
  if (animation != menu->settle) {
    return;
  }
  menu->settle = nullptr;
  menu->list_pos = menu->settle_to;
  menu->pill_y = menu->settle_pill_to;
  // At rest the pill is on its row
  prv_place_pill(menu);
  prv_set_loose(menu, false);
}

//! The rows come to rest from where they are, carried on by \a velocity, theirs in px/s, and the
//! pill with them, on its row or where it stays
static void prv_settle(PillActionMenu *menu, int32_t velocity) {
  prv_unschedule(&menu->settle);
  const int16_t row_h = menu->row_height;
  const int32_t max_scroll = prv_max_scroll(menu);
  const int32_t from = menu->list_pos;
  const int32_t v =
      PBL_CLAMP(velocity, -TOUCH_FLING_MAX_VELOCITY_PX_S, TOUCH_FLING_MAX_VELOCITY_PX_S);
  // Pulled past an end, they go back to it
  const bool coast =
      (from >= 0) && (from <= max_scroll) && (PBL_ABS(v) >= TOUCH_FLING_MIN_VELOCITY_PX_S);
  const int32_t to =
      menu_round_list_rest(from + (coast ? (v * TOUCH_FLING_TAU_MS / 1000) : 0), max_scroll, row_h);
  const int32_t edge = EDGE_ROWS * row_h;
  const int32_t pill_to =
      menu_round_list_rest(
          menu_round_list_highlight_at(menu->pill_y, from, to, row_h, EDGE_ROWS) + edge, 2 * edge,
          row_h) -
      edge;
  menu->settle_from = from;
  menu->settle_to = to;
  menu->settle_pill_from = menu->pill_y;
  menu->settle_pill_to = pill_to;
  const int32_t distance = PBL_MAX(PBL_ABS(to - from), PBL_ABS(pill_to - menu->pill_y));
  menu->settle_coasts = coast && (PBL_ABS(to - from) >= TOUCH_FLING_MIN_DISTANCE_PX);
  menu->settle_moooks_in = distance > SETTLE_MOOOK_IN_PX;
  const uint32_t duration =
      menu->settle_coasts
          ? (uint32_t)PBL_CLAMP((3000 * PBL_ABS(to - from)) / PBL_ABS(v),
                                TOUCH_FLING_MIN_DURATION_MS, TOUCH_FLING_MAX_DURATION_MS)
          : (menu->settle_moooks_in ? interpolate_moook_duration()
                                    : interpolate_moook_out_duration());
  Animation *settle = (distance > 0) ? animation_create() : nullptr;
  if (settle) {
    static const AnimationImplementation s_implementation = {
      .update = prv_settle_update,
    };
    menu->settle = settle;
    animation_set_implementation(settle, &s_implementation);
    animation_set_duration(settle, duration);
    animation_set_curve(settle, AnimationCurveLinear);
    animation_set_handlers(settle, (AnimationHandlers){.stopped = prv_settle_stopped}, menu);
    if (animation_schedule(settle)) {
      return;
    }
    menu->settle = nullptr;
    animation_destroy(settle);
  }
  // Already at rest, or no animation: rest at once
  menu->list_pos = to;
  menu->pill_y = pill_to;
  prv_place_pill(menu);
  prv_set_loose(menu, false);
}

//! A finger takes the rows from where they are, if they don't all fit: a glide or a settle stops
//! there, and the pill goes on its own
static void prv_drag_start(PillActionMenu *menu) {
  menu->dragging = prv_max_scroll(menu) > 0;
  if (!menu->dragging) {
    return;
  }
  prv_unschedule(&menu->glide);
  prv_unschedule(&menu->settle);
  const uint16_t columns = prv_columns(menu);
  if (!menu->loose) {
    menu->pill_y =
        ((int32_t)(prv_selected(menu) / columns) - EDGE_ROWS) * menu->row_height - menu->list_pos;
  }
  menu->drag_from = menu->list_pos;
  menu->pill_from = menu->pill_y;
  menu->drag_column = prv_selected(menu) % columns;
  prv_set_loose(menu, true);
}

//! The rows follow the finger, \a dy from where it started: up moves them up. The pill stays on
//! its row, or at the edge that row goes past, on the row under it there.
static void prv_drag(PillActionMenu *menu, int16_t dy) {
  if (!menu->dragging) {
    return;
  }
  const int32_t prev_pos = menu->list_pos;
  const int32_t max_scroll = prv_max_scroll(menu);
  menu->list_pos = menu_round_list_drag(menu->drag_from, dy, max_scroll, PBL_DISPLAY_HEIGHT);
  if ((menu->list_pos != prev_pos) && ((menu->list_pos < 0) || (menu->list_pos > max_scroll))) {
    // Pulled past an end, the rows stretch: as other touch lists, a soft vibration
    menu_layer_touch_haptics_pull();
  }
  menu->pill_y = menu_round_list_highlight_at(menu->pill_from, menu->drag_from, menu->list_pos,
                                              menu->row_height, EDGE_ROWS);
  prv_place_pill(menu);
}

//! The finger lifts at \a velocity, in px/s: the rows settle, nothing is done
static void prv_drag_end(PillActionMenu *menu, int16_t velocity) {
  if (!menu->dragging) {
    return;
  }
  menu->dragging = false;
  prv_settle(menu, -velocity);
}

static bool prv_touch_can_start(void *w) {
  return prv_accepts_input(w);
}

static void prv_touch_down(void *w) {
  PillActionMenu *menu = w;
  // A finger stops rows still moving, as on other touch lists: they settle from where they are
  menu->tap_swallow = (menu->settle != nullptr);
  if (menu->tap_swallow) {
    prv_settle(menu, 0);
  }
}

static void prv_touch_pan_started(void *w) {
  prv_drag_start(w);
}

static GPointReturn prv_touch_base(void *w) {
  return GPointZero;
}

static void prv_touch_pan_update(void *w, GPoint base, GPoint delta) {
  prv_drag(w, delta.y);
}

static void prv_touch_pan_snap(void *w, GPoint base, GPoint delta, GPoint velocity) {
  prv_drag(w, delta.y);
  prv_drag_end(w, velocity.y);
}

static void prv_touch_pan_cancel(void *w) {
  prv_drag_end(w, 0);
}

static void prv_touch_tap(void *w, GPoint point) {
  PillActionMenu *menu = w;
  if (menu->tap_swallow) {
    menu->tap_swallow = false;
    return;
  }
  if (!prv_accepts_input(menu)) {
    return;
  }
  const int16_t row_height = menu->row_height;
  const int32_t from_first =
      point.y - CENTER_Y + (EDGE_ROWS * row_height) + menu->list_pos + (row_height / 2);
  if ((from_first < 0) || (point.x < TEXT_LEFT - TAP_SLACK_PX)) {
    return;
  }
  int32_t index = from_first / row_height;
  const uint16_t columns = prv_columns(menu);
  if (columns > 1) {
    // The item under the finger
    int32_t left;
    int32_t right;
    prv_grid_span(menu, &left, &right);
    if ((point.x < left) || (point.x >= right)) {
      return;
    }
    index = (index * columns) + ((point.x - left) * columns / (right - left));
  }
  if (index < prv_count(menu)) {
    prv_activate(menu, (uint16_t)index);
  }
}

static void prv_touch_swipe(void *w, SwipeDirection dir) {
  if ((dir == SwipeDirection_Right) && prv_accepts_input(w)) {
    prv_close(w);
  }
}

static const TouchNavWidgetOps s_touch_ops = {
  .can_start = prv_touch_can_start,
  .touchdown = prv_touch_down,
  .pan_started = prv_touch_pan_started,
  .get_base_offset = prv_touch_base,
  .pan_update = prv_touch_pan_update,
  .pan_snap = prv_touch_pan_snap,
  .pan_cancel = prv_touch_pan_cancel,
  .tap = prv_touch_tap,
  .swipe = prv_touch_swipe,
};

static void prv_touch_register(PillActionMenu *menu) {
  if (!menu->touch_registered) {
    layer_init(&menu->pill_layer, &GRectZero);
    layer_set_update_proc(&menu->pill_layer, prv_pill_update_proc);
    layer_set_hidden(&menu->pill_layer, true);
    layer_add_child(&menu->layer, &menu->pill_layer);
    layer_init(&menu->pill_below_layer, &GRectZero);
    layer_set_update_proc(&menu->pill_below_layer, prv_pill_below_update_proc);
    layer_add_child(&menu->pill_layer, &menu->pill_below_layer);
  }
  TouchNavState *state = prv_touch_nav_state();
  if (menu->touch_registered || !state || !state->manager) {
    return;
  }
  touch_nav_registry_add(state, TouchNavWidgetType_Swap, &menu->touch_node, &menu->layer,
                         &s_touch_ops, menu);
  menu->touch_registered = true;
}

static void prv_touch_deregister(PillActionMenu *menu) {
  prv_unschedule(&menu->settle);
  layer_remove_from_parent(&menu->pill_below_layer);
  layer_deinit(&menu->pill_below_layer);
  layer_remove_from_parent(&menu->pill_layer);
  layer_deinit(&menu->pill_layer);
  if (!menu->touch_registered) {
    return;
  }
  TouchNavState *state = prv_touch_nav_state();
  if (state) {
    const bool was_target = state->latched_target == &menu->touch_node;
    touch_nav_registry_remove(state, TouchNavWidgetType_Swap, &menu->touch_node);
    if (was_target && state->manager) {
      recognizer_manager_cancel_and_reset(state->manager);
    }
  }
  menu->touch_registered = false;
}
#else
static void prv_touch_register(PillActionMenu *menu) {
}

static void prv_touch_deregister(PillActionMenu *menu) {
}

static void prv_touch_stop(PillActionMenu *menu) {
}
#endif

// ---------------------------------------------------------------------------------------------
// Motion

static void prv_unschedule(Animation **animation) {
  Animation *old = *animation;
  *animation = nullptr;
  if (old) {
    animation_unschedule(old);
  }
}

static const WindowTransitionImplementation s_push_transition;
static const WindowTransitionImplementation s_pop_transition;

//! The transition of the menu's own window that \a animation plays, while it plays it
static WindowTransitioningContext *prv_transition(PillActionMenu *menu, Animation *animation) {
  if (!menu->in_window || !animation) {
    return nullptr;
  }
  WindowTransitioningContext *context = &menu->window->parent_window_stack->transition_context;
  const bool ours = (context->implementation == &s_push_transition) ||
                    (context->implementation == &s_pop_transition);
  return (ours && (context->animation == animation)) ? context : nullptr;
}

//! The window the menu's own window covers or uncovers in \a context, NULL once it has gone
static Window *prv_window_under(const WindowTransitioningContext *context) {
  return (context->implementation == &s_push_transition) ? context->window_from
                                                         : context->window_to;
}

static void prv_set_window_x(Window *window, int16_t x) {
  GRect frame = window->layer.frame;
  frame.origin.x = x;
  layer_set_frame(&window->layer, &frame);
}

static int16_t prv_slide_offset(PillActionMenu *menu) {
  return (int16_t)(PBL_DISPLAY_WIDTH * prv_eased(menu) / 1000);
}

//! Slides the window under the menu's own, which comes back to rest without the bounce: nothing
//! is drawn where it would leave
static void prv_slide_window_under(PillActionMenu *menu, Window *under) {
  prv_set_window_x(under, (int16_t)-PBL_MAX(prv_slide_offset(menu), 0));
}

//! Slides what the menu opened from left, in step with the edge the actions come in behind: the
//! window under the menu's own, the card, or the window's content with the menu among it, keeping
//! the action menu's own layer in place
static void prv_slide(PillActionMenu *menu) {
  const int16_t offset = prv_slide_offset(menu);
  if (menu->in_window) {
    const WindowTransitioningContext *context = prv_transition(menu, menu->motion);
    Window *under = context ? prv_window_under(context) : nullptr;
    if (under) {
      prv_slide_window_under(menu, under);
    }
    return;
  }
  if (menu->from_banner) {
    Layer *card = menu->banner.card;
    if (card) {
      GRect frame = card->frame;
      frame.origin.x = menu->banner.card_x - offset;
      layer_set_frame(card, &frame);
    }
    return;
  }
  Layer *root = window_get_root_layer(menu->window);
  GRect bounds = root->bounds;
  bounds.origin.x = -offset;
  layer_set_bounds(root, &bounds);
  GRect frame = menu->layer.frame;
  frame.origin.x = offset;
  layer_set_frame(&menu->layer, &frame);
}

static void prv_destroy(PillActionMenu *menu) {
  prv_unschedule(&menu->glide);
  prv_unschedule(&menu->motion);
  menu->progress = 0;
  prv_slide(menu);
  if (!menu->from_banner) {
    menu_layer_set_round_pill_hidden(menu->row.menu_layer, false);
  }
  prv_touch_deregister(menu);
  layer_remove_from_parent(&menu->layer);
  layer_deinit(&menu->layer);
  // Subscribing to Back marked the window as handling it; without that the window pops on Back
  window_set_overrides_back_button(menu->window, menu->window_overrides_back);
  window_set_click_config_provider_with_context(menu->window, menu->window_click_config,
                                                menu->window_click_context);
  gdraw_command_image_destroy(menu->scaled_icon);
  gdraw_command_image_destroy(menu->icon);
  applib_free(menu->label_widths);
  ActionMenu *action_menu = menu->action_menu;
  applib_free(menu);
  action_menu_hosted_did_close(action_menu);
}

static void prv_motion_update(Animation *animation, const AnimationProgress p) {
  PillActionMenu *menu = animation_get_context(animation);
  if (animation != menu->motion) {
    // Run to its end as the closing starts: the closing turns back from where it is
    return;
  }
  menu->progress = menu->motion_from +
                   (menu->motion_to - menu->motion_from) * (int32_t)p / ANIMATION_NORMALIZED_MAX;
  prv_slide(menu);
#ifdef CONFIG_TOUCH
  if (menu->loose) {
    // The pill on its own comes and goes with the rows
    prv_place_pill(menu);
  }
#endif
  layer_mark_dirty(&menu->layer);
}

static void prv_motion_stopped(Animation *animation, bool finished, void *context) {
  PillActionMenu *menu = context;
  if (animation != menu->motion) {
    return;
  }
  WindowTransitioningContext *transition = prv_transition(menu, animation);
  menu->motion = nullptr;
  menu->progress = menu->motion_to;
  if (!transition) {
    prv_slide(menu);
    if (menu->closing) {
      prv_destroy(menu);
    } else {
      layer_mark_dirty(&menu->layer);
    }
    return;
  }
  // The window under rests where it was, in sight or not, and the window moved away from leaves:
  // the one under the open menu, or the menu's own, which ends the menu as it unloads
  Window *under = prv_window_under(transition);
  if (under) {
    prv_set_window_x(under, 0);
  }
  layer_mark_dirty(&menu->layer);
  window_transition_context_disappear(transition);
}

//! The window coming in appears as the motion starts, taking the clicks
static void prv_transition_setup(Animation *animation) {
  PillActionMenu *menu = animation_get_context(animation);
  WindowTransitioningContext *transition = prv_transition(menu, animation);
  if (transition) {
    window_transition_context_appear(transition);
  }
}

static Animation *prv_create_motion(PillActionMenu *menu, int32_t to) {
  static const AnimationImplementation s_implementation = {
    .update = prv_motion_update,
  };
  static const AnimationImplementation s_transition_implementation = {
    .setup = prv_transition_setup,
    .update = prv_motion_update,
  };
  menu->motion_from = menu->progress;
  menu->motion_to = to;
  const int32_t distance = PBL_ABS(to - menu->progress);
  Animation *motion = animation_create();
  if (motion) {
    animation_set_implementation(
        motion, menu->in_window ? &s_transition_implementation : &s_implementation);
    animation_set_duration(motion, (uint32_t)(OPEN_MS * distance / 1000) + 1);
    animation_set_curve(motion, AnimationCurveLinear);
    animation_set_handlers(motion, (AnimationHandlers){.stopped = prv_motion_stopped}, menu);
  }
  return motion;
}

static void prv_run_motion(PillActionMenu *menu, int32_t to) {
  prv_unschedule(&menu->motion);
  Animation *motion = prv_create_motion(menu, to);
  if (motion) {
    menu->motion = motion;
    if (animation_schedule(motion)) {
      return;
    }
    menu->motion = nullptr;
    animation_destroy(motion);
  }
  // No animation: jump to the end
  menu->progress = to;
  prv_slide(menu);
  if (menu->closing) {
    prv_destroy(menu);
  }
}

static void prv_glide_update(Animation *animation, const AnimationProgress p) {
  PillActionMenu *menu = animation_get_context(animation);
  menu->list_pos = menu->glide_from +
                   (menu->glide_to - menu->glide_from) * (int32_t)p / ANIMATION_NORMALIZED_MAX;
  layer_mark_dirty(&menu->layer);
}

static void prv_glide_stopped(Animation *animation, bool finished, void *context) {
  PillActionMenu *menu = context;
  if (animation == menu->glide) {
    menu->glide = nullptr;
    menu->list_pos = menu->glide_to;
  }
}

//! Tells the level shown which of its items is selected, nullptr as it is left, as an ActionMenu
//! does
static void prv_notify_level(PillActionMenu *menu, const ActionMenuItem *item) {
  const ActionMenuLevel *level = prv_level(menu);
  if (level->selection_changed) {
    level->selection_changed(item, action_menu_get_context(menu->action_menu));
  }
}

//! Glides the rows to show the selection, and lets the level know it changed
static void prv_selection_changed(PillActionMenu *menu, bool animated) {
  prv_touch_stop(menu);
  prv_notify_level(menu, &prv_level(menu)->items[prv_selected(menu)]);
  const int32_t target = menu_round_list_scroll(prv_selected(menu) / prv_columns(menu),
                                                prv_row_count(menu), menu->row_height, EDGE_ROWS);
  prv_unschedule(&menu->glide);
  layer_mark_dirty(&menu->layer);
  if (animated && (target != menu->list_pos)) {
    static const AnimationImplementation s_implementation = {
      .update = prv_glide_update,
    };
    Animation *glide = animation_create();
    if (glide) {
      menu->glide = glide;
      menu->glide_from = menu->list_pos;
      menu->glide_to = target;
      animation_set_implementation(glide, &s_implementation);
      animation_set_duration(glide, GLIDE_MS);
      animation_set_curve(glide, AnimationCurveEaseOut);
      animation_set_handlers(glide, (AnimationHandlers){.stopped = prv_glide_stopped}, menu);
      if (animation_schedule(glide)) {
        return;
      }
      menu->glide = nullptr;
      animation_destroy(glide);
    }
  }
  menu->list_pos = target;
}

//! Shows the level at the top of the stack, measuring its labels anew
static void prv_show_level(PillActionMenu *menu) {
  applib_free(menu->label_widths);
  const size_t size = prv_count(menu) * sizeof(int16_t);
  menu->label_widths = applib_malloc(size);
  if (menu->label_widths) {
    memset(menu->label_widths, 0xff, size);
  }
  prv_selection_changed(menu, false /* animated */);
}

// ---------------------------------------------------------------------------------------------
// Navigation

//! Moves the selection \a items on, stopping at the ends
static void prv_move(PillActionMenu *menu, int16_t items) {
  uint16_t *selected = &menu->selected[menu->depth - 1];
  const int32_t target = (int32_t)*selected + items;
  if (((target < 0) || (target >= prv_count(menu))) &&
      (sys_shell_prefs_get_menu_scroll_vibe_behavior() == MenuScrollVibeOnLocked)) {
    // Already at the end: a pulse, as menus give there if asked to
    menu_layer_play_scroll_vibe();
  }
  const uint16_t clamped = (uint16_t)PBL_CLAMP(target, 0, (int32_t)prv_count(menu) - 1);
  if (clamped != *selected) {
    *selected = clamped;
    prv_selection_changed(menu, true);
  }
}

static void prv_enter_level(PillActionMenu *menu, const ActionMenuLevel *level) {
  if ((menu->depth >= MAX_DEPTH) || (level->num_items == 0)) {
    return;
  }
  prv_notify_level(menu, nullptr);
  menu->levels[menu->depth] = level;
  menu->selected[menu->depth] =
      (uint16_t)PBL_MIN(level->default_selected_item, (unsigned)level->num_items - 1);
  menu->depth++;
  prv_show_level(menu);
}

static void prv_activate(PillActionMenu *menu, uint16_t index) {
  const ActionMenuLevel *level = prv_level(menu);
  if (index >= level->num_items) {
    return;
  }
  menu->selected[menu->depth - 1] = index;
  prv_selection_changed(menu, true);
  const ActionMenuItem *item = &level->items[index];
  if (item->is_leaf) {
    action_menu_hosted_perform(menu->action_menu, item);
  } else if (item->next_level) {
    // Submenus replace the rows in place
    prv_enter_level(menu, item->next_level);
  }
}

static void prv_close(PillActionMenu *menu) {
  action_menu_close(menu->action_menu, true /* animated */);
}

static void prv_up_click(ClickRecognizerRef recognizer, void *context) {
  if (prv_accepts_input(context)) {
    prv_move(context, -1);
  }
}

static void prv_down_click(ClickRecognizerRef recognizer, void *context) {
  if (prv_accepts_input(context)) {
    prv_move(context, 1);
  }
}

static void prv_select_click(ClickRecognizerRef recognizer, void *context) {
  if (prv_accepts_input(context)) {
    prv_activate(context, prv_selected(context));
  }
}

static void prv_back_click(ClickRecognizerRef recognizer, void *context) {
  PillActionMenu *menu = context;
  if (!prv_accepts_input(menu)) {
    return;
  }
  if (menu->depth > 1) {
    prv_notify_level(menu, nullptr);
    menu->depth--;
    prv_show_level(menu);
  } else {
    prv_close(menu);
  }
}

static void prv_click_config_provider(void *context) {
  // Held, they keep moving, as in an ActionMenu
  window_single_repeating_click_subscribe(BUTTON_ID_UP, CLICK_REPEAT_MS, prv_up_click);
  window_single_repeating_click_subscribe(BUTTON_ID_DOWN, CLICK_REPEAT_MS, prv_down_click);
  window_single_click_subscribe(BUTTON_ID_SELECT, prv_select_click);
  window_single_click_subscribe(BUTTON_ID_BACK, prv_back_click);
}

// ---------------------------------------------------------------------------------------------
// In a window of its own

static Animation *prv_push_create_animation(WindowTransitioningContext *context) {
  PillActionMenu *menu = window_get_user_data(context->window_to);
  menu->motion = prv_create_motion(menu, 1000);
  if (!menu->motion) {
    // No animation: open at once, as the window does
    menu->progress = 1000;
  }
  return menu->motion;
}

static Animation *prv_pop_create_animation(WindowTransitioningContext *context) {
  PillActionMenu *menu = window_get_user_data(context->window_from);
  // Whatever took its window off the stack, the menu is closing
  menu->closing = true;
  menu->motion = prv_create_motion(menu, 0);
  if (!menu->motion) {
    // No animation: close at once, as the window does
    menu->progress = 0;
  }
  // The window under is where the menu has it from the first frame
  prv_slide_window_under(menu, context->window_to);
  return menu->motion;
}

//! The window under the menu's own as the motion has it, with the menu over it
static void prv_transition_render(WindowTransitioningContext *context, GContext *ctx) {
  const bool push = (context->implementation == &s_push_transition);
  Window *under = push ? context->window_from : context->window_to;
  Window *menu_window = push ? context->window_to : context->window_from;
  if (under) {
    window_render(under, ctx);
  }
  if (menu_window) {
    window_render(menu_window, ctx);
  }
}

// Both windows stay on screen while the menu moves, so that both can be drawn: the window coming
// in appears as it starts, the one moved away from disappears once it is over.
static const WindowTransitionImplementation s_push_transition = {
  .create_animation = prv_push_create_animation,
  .render = prv_transition_render,
};

static const WindowTransitionImplementation s_pop_transition = {
  .create_animation = prv_pop_create_animation,
  .render = prv_transition_render,
};

//! The menu ends with its window, closing at once if nothing closed it, e.g. as the app exits
static void prv_window_unload(Window *window) {
  PillActionMenu *menu = window_get_user_data(window);
  menu->unloading = true;
  if (menu->closing) {
    prv_destroy(menu);
  } else {
    action_menu_close(menu->action_menu, false /* animated */);
  }
}

static void prv_init_window(PillActionMenu *menu) {
  Window *window = &menu->own_window;
  window_init(window, WINDOW_NAME("Pill Action Menu"));
  window_set_user_data(window, menu);
  window_set_fullscreen(window, true);
  // What it covers shows until the menu has moved over it
  window_set_background_color(window, GColorClear);
  window_set_window_handlers(window, &(WindowHandlers){
                                       .unload = prv_window_unload,
                                     });
  menu->window = window;
}

//! Takes the menu's window off its stack, playing the opening backwards if the window is on top,
//! and so in sight. The menu ends as the window unloads.
static void prv_close_window(PillActionMenu *menu, bool animated) {
  Window *window = menu->window;
  if (menu->unloading) {
    prv_destroy(menu);
    return;
  }
  if (!window_stack_contains_window(window->parent_window_stack, window)) {
    // Closing already: not animated, end that at once
    if (!animated && menu->motion) {
      animation_set_elapsed(menu->motion, animation_get_duration(menu->motion, true, true));
    }
    return;
  }
  // The opening, if it still plays, is run to its end as the closing starts from where it is, or,
  // not animated, the window under is back at once
  const WindowTransitioningContext *opening = prv_transition(menu, menu->motion);
  menu->motion = nullptr;
  if (opening && !animated && prv_window_under(opening)) {
    prv_set_window_x(prv_window_under(opening), 0);
  }
  window_stack_remove_with_transition(
      window, animated ? &s_pop_transition : &g_window_transition_none_implementation);
}

// ---------------------------------------------------------------------------------------------
// Open / close

//! The action menu is closing: play the opening backwards, out of a menu into the pill of the
//! row it has selected now, which may have changed with what the action did. Not animated, it
//! goes at once, also while it was playing that.
static void prv_host_close(ActionMenu *action_menu, bool animated, void *context) {
  PillActionMenu *menu = context;
  menu->closing = true;
  prv_touch_stop(menu);
  // A banner swings back as it swung out; closed mid-opening, it turns back on the same curve
  menu->closing_bounces = menu->from_banner && (menu->progress >= 1000);
  if (menu->in_window) {
    prv_close_window(menu, animated);
    return;
  }
  if (!animated) {
    prv_destroy(menu);
    return;
  }
  if (!menu->from_banner) {
    prv_capture_row(menu);
  }
  prv_run_motion(menu, 0);
}

static const ActionMenuHost s_host = {
  .close = prv_host_close,
};

//! Opens the action menu of \a menu_config over \a setup's window, or in a window of its own
//! pushed onto \a window_stack, set up as \a setup is, with its result windows on
//! \a window_stack. Takes \a icon, NULL for none.
static ActionMenu *prv_open(const PillActionMenu *setup, WindowStack *window_stack,
                            PillActionMenuOpenHosted open_hosted, ActionMenuConfig *menu_config,
                            GDrawCommandImage *icon) {
  const ActionMenuLevel *root = menu_config->root_level;
  PillActionMenu *menu = nullptr;
  ActionMenu *action_menu = nullptr;
  if (root && (root->num_items > 0) && (setup->window || setup->in_window)) {
    menu = applib_zalloc(sizeof(PillActionMenu));
  }
  if (menu) {
    action_menu =
        (open_hosted ?: action_menu_open_hosted)(window_stack, menu_config, &s_host, menu);
  }
  if (!action_menu) {
    applib_free(menu);
    gdraw_command_image_destroy(icon);
    return nullptr;
  }
  *menu = *setup;
  if (menu->in_window) {
    prv_init_window(menu);
  }
  Window *window = menu->window;
  menu->action_menu = action_menu;
  menu->window_click_config = window->click_config_provider;
  menu->window_click_context = window->click_config_context;
  menu->window_overrides_back = window->overrides_back_button;
  menu->icon = icon;
  if (icon) {
    menu->icon_size = gdraw_command_image_get_data_size(icon);
    menu->scaled_icon = gdraw_command_image_clone(icon);
  }
  menu->levels[0] = root;
  menu->selected[0] = (uint16_t)PBL_MIN(root->default_selected_item, (unsigned)root->num_items - 1);
  menu->depth = 1;

  if (!menu->from_banner) {
    prv_capture_row(menu);
    // The menu's own pill would show under the one that morphs
    menu_layer_set_round_pill_hidden(menu->row.menu_layer, true);
  }

  Layer *root_layer = window_get_root_layer(window);
  layer_init(&menu->layer, &GRect(0, 0, root_layer->frame.size.w, root_layer->frame.size.h));
  layer_set_update_proc(&menu->layer, prv_update_proc);
  layer_add_child(root_layer, &menu->layer);
  prv_show_level(menu);
  window_set_click_config_provider_with_context(window, prv_click_config_provider, menu);
  prv_touch_register(menu);
  if (menu->in_window) {
    // The window comes in as the menu opens
    window_stack_push_with_transition(window_stack, window, &s_push_transition, &s_pop_transition);
  } else {
    prv_run_motion(menu, 1000);
  }
  return action_menu;
}

ActionMenu *pill_action_menu_open(const PillActionMenuConfig *config,
                                  ActionMenuConfig *menu_config) {
  MenuLayer *menu_layer = config->menu_layer;
  Window *window = config->window;
  if (!window) {
    return nullptr;
  }
  const PillActionMenu setup = {
    .window = window,
    .color = menu_layer->highlight_colors[MenuLayerColorBackground],
    .text_color = menu_layer->highlight_colors[MenuLayerColorForeground],
    .background = menu_layer->normal_colors[MenuLayerColorBackground],
    .foreground = menu_layer->normal_colors[MenuLayerColorForeground],
    .font = {fonts_get_system_font(FONT_KEY_GOTHIC_24_BOLD), 24},
    .small_font = {fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD), 18},
    .row_height = 24 + ROW_PADDING,
    .row.menu_layer = menu_layer,
  };
  return prv_open(&setup, window->parent_window_stack, nullptr, menu_config,
                  gdraw_command_image_create_with_resource(config->icon_resource_id));
}

ActionMenu *pill_action_menu_open_from_banner(const PillActionMenuBannerConfig *config,
                                              ActionMenuConfig *menu_config) {
  PillActionMenu setup = {
    .window = config->window,
    .from_banner = true,
    .color = config->color,
    .text_color = config->text_color,
    .background = config->background,
    .foreground = config->foreground,
    .font = config->font,
    .small_font = config->small_font,
    .row_height = config->font.points + ROW_PADDING,
  };
  prv_capture_banner(&setup, &config->banner);
  const AppResourceInfo *icon = &config->banner.icon;
  return prv_open(&setup, config->window_stack, config->open_hosted, menu_config,
                  gdraw_command_image_create_with_resource_system(icon->res_app_num, icon->res_id));
}

ActionMenu *pill_action_menu_push(WindowStack *window_stack, ActionMenuConfig *menu_config) {
  // It opens over the window on top, and its window must go on the stack
  if (!window_stack_get_top_window(window_stack) || window_stack->lock_push) {
    return nullptr;
  }
  // It is laid out for the display: an app built for a smaller one, e.g. 180 px Chalk, draws to a
  // framebuffer that size
  const GSize framebuffer =
      graphics_context_get_framebuffer_size(graphics_context_get_current_context());
  if ((framebuffer.w != PBL_DISPLAY_WIDTH) || (framebuffer.h != PBL_DISPLAY_HEIGHT)) {
    return nullptr;
  }
  // The rows follow the system theme, the circle and highlight take the menu's colours where
  // they show against them
  const GColor background = dark_mode_service_peek() ? GColorBlack : GColorWhite;
  const GColor foreground = gcolor_legible_over(background);
  GColor color = menu_config->colors.background;
  if (gcolor_is_invisible(color) || gcolor_equal(color, background)) {
    color = foreground;
  }
  GColor text_color = menu_config->colors.foreground;
  if (gcolor_is_invisible(text_color) || gcolor_equal(text_color, color)) {
    text_color = gcolor_legible_over(color);
  }
  PillActionMenu setup = {
    .in_window = true,
    .from_banner = true,
    .color = color,
    .text_color = text_color,
    .background = background,
    .foreground = foreground,
    .font = {fonts_get_system_font(FONT_KEY_GOTHIC_24_BOLD), 24},
    .small_font = {fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD), 18},
    .row_height = 24 + ROW_PADDING,
  };
  // With no banner to swing out of, the circle grows in from just above the screen
  prv_capture_banner(&setup, &(PillActionMenuBanner){});
  return prv_open(&setup, window_stack, nullptr, menu_config, nullptr);
}

#endif // PBL_ROUND
