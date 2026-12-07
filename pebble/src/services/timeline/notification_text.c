/* SPDX-FileCopyrightText: 2026 Core Devices LLC */
/* SPDX-License-Identifier: Apache-2.0 */

#include <string.h>

#include <pbl/util/math.h>
#include <pbl/util/size.h>

#include <applib/applib_malloc.auto.h>
#include <pebble/applib/fonts/fonts.h>
#include <pebble/applib/graphics/gcontext.h>
#include <pebble/services/timeline/notification_text.h>

#if PBL_ROUND

static const GSize s_display = {PBL_DISPLAY_WIDTH, PBL_DISPLAY_HEIGHT};

static bool prv_is_break(char c) {
  return (c == ' ') || (c == '\n');
}

static uint16_t prv_next_char(const char *text, uint16_t pos, uint16_t length) {
  do {
    pos++;
  } while ((pos < length) && ((text[pos] & 0xC0) == 0x80));
  return pos;
}

static uint16_t prv_prev_char(const char *text, uint16_t pos) {
  do {
    pos--;
  } while ((pos > 0) && ((text[pos] & 0xC0) == 0x80));
  return pos;
}

bool notification_text_init(NotificationText *nt, const char *str, GFont font,
                            int16_t line_spacing_delta, GTextAlignment alignment) {
  const size_t length = strlen(str);
  char *copy = applib_malloc(length + 1);
  if (!copy) {
    return false;
  }
  memcpy(copy, str, length + 1);
  const int16_t font_h = fonts_get_font_height(font);
  *nt = (NotificationText){
    .text = copy,
    .length = length,
    .font = font,
    .font_h = font_h,
    .line_h = font_h + line_spacing_delta,
    .line_spacing_delta = line_spacing_delta,
    .alignment = alignment,
  };
  return true;
}

void notification_text_deinit(NotificationText *nt) {
  applib_free(nt->text);
  nt->text = nullptr;
}

//! Ends the text at `to` while laying out text[from, to) on one row in `box`, drawing it or only
//! telling whether it fits on that one row.
static bool prv_row(NotificationText *nt, GContext *ctx, uint16_t from, uint16_t to,
                    const GRect *box, bool render) {
  while ((to > from) && prv_is_break(nt->text[to - 1])) {
    to--;
  }
  if (to == from) {
    return true;
  }
  if (box->size.w <= 0) {
    return false;
  }
  const char end = nt->text[to];
  nt->text[to] = '\0';
  TextLayoutExtended layout = {.line_spacing_delta = nt->line_spacing_delta};
  bool fits = true;
  if (render) {
    graphics_draw_text(ctx, nt->text + from, nt->font, *box, GTextOverflowModeWordWrap,
                       nt->alignment, (TextLayout *)&layout);
  } else {
    graphics_text_layout_get_max_used_size(ctx, nt->text + from, nt->font, *box,
                                           GTextOverflowModeWordWrap, nt->alignment,
                                           (TextLayout *)&layout);
    fits = (layout.max_used_size.h <= nt->line_h);
  }
  nt->text[to] = end;
  return fits;
}

bool notification_text_fits(NotificationText *nt, GContext *ctx, uint16_t from, uint16_t to,
                            int16_t width) {
  const GRect box = {GPointZero, {width, 4 * nt->line_h}};
  return prv_row(nt, ctx, from, to, &box, false /* render */);
}

void notification_text_draw_row(NotificationText *nt, GContext *ctx, uint16_t from, uint16_t to,
                                const GRect *box) {
  prv_row(nt, ctx, from, to, box, true /* render */);
}

uint16_t notification_text_wrap_forward(NotificationText *nt, GContext *ctx, uint16_t start,
                                        int16_t width) {
  const char *text = nt->text;
  uint16_t end = start;
  while ((end < nt->length) && (text[end] != '\n')) {
    uint16_t next = end;
    while ((next < nt->length) && (text[next] == ' ')) {
      next++;
    }
    while ((next < nt->length) && !prv_is_break(text[next])) {
      next++;
    }
    if (!notification_text_fits(nt, ctx, start, next, width)) {
      if (end == start) {
        // A word wider than the row is broken where it overflows
        end = prv_next_char(text, start, nt->length);
        while (end < next) {
          const uint16_t more = prv_next_char(text, end, nt->length);
          if (!notification_text_fits(nt, ctx, start, more, width)) {
            break;
          }
          end = more;
        }
      }
      break;
    }
    end = next;
  }
  return end;
}

uint16_t notification_text_wrap_backward(NotificationText *nt, GContext *ctx, uint16_t end,
                                         int16_t width) {
  const char *text = nt->text;
  // Not the spaces, nor the one line break, between the row and what follows it
  while ((end > 0) && (text[end - 1] == ' ')) {
    end--;
  }
  if ((end > 0) && (text[end - 1] == '\n')) {
    end--;
  }
  uint16_t start = end;
  while ((start > 0) && (text[start - 1] != '\n')) {
    uint16_t prev = start;
    while ((prev > 0) && (text[prev - 1] == ' ')) {
      prev--;
    }
    while ((prev > 0) && !prv_is_break(text[prev - 1])) {
      prev--;
    }
    if (!notification_text_fits(nt, ctx, prev, end, width)) {
      if (start == end) {
        // A word wider than the row keeps as much of its end as fits
        start = prv_prev_char(text, end);
        while (start > prev) {
          const uint16_t more = prv_prev_char(text, start);
          if (!notification_text_fits(nt, ctx, more, end, width)) {
            break;
          }
          start = more;
        }
      }
      break;
    }
    start = prev;
  }
  return start;
}

uint16_t notification_text_next_row(const NotificationText *nt, uint16_t end) {
  while ((end < nt->length) && (nt->text[end] == ' ')) {
    end++;
  }
  if ((end < nt->length) && (nt->text[end] == '\n')) {
    end++;
  }
  return end;
}

GRangeHorizontal notification_text_row_room(const NotificationText *nt, int16_t top,
                                            uint8_t inset) {
  // Text flow fits the lower half of each row
  const GRangeVertical rows = {top + nt->font_h / 2, nt->font_h - nt->font_h / 2};
  return g_perimeter_for_display->callback(g_perimeter_for_display, &s_display, rows, inset);
}

// Fitted to the display where the card ends
/////////////////////////////////////////////

int16_t notification_text_fit_row_width(const NotificationTextFit *fit, int16_t top) {
  const NotificationText *nt = &fit->text;
  // Only the bottom of the message is fitted: above the middle of the display it keeps its column,
  // and below it runs edge to edge
  if (top + nt->font_h / 2 <= s_display.h / 2) {
    return fit->column.size_w;
  }
  const int16_t room = notification_text_row_room(nt, top, fit->inset).size_w;
  return PBL_MAX(room, NOTIFICATION_TEXT_MIN_ROW_WIDTH);
}

int16_t notification_text_fit_end_scroll(const NotificationTextFitPlace *place, int16_t height) {
  return PBL_MAX(place->top + height + place->after - place->frame_h, 0);
}

int16_t notification_text_fit_height(const NotificationTextFit *fit) {
  return fit->num_rows * fit->text.line_h;
}

//! Wraps the message into rows whose widths are where they are with its first row's top at
//! `first_top` on screen, or all in its column for INT16_MAX.
static bool prv_fit_wrap(NotificationTextFit *fit, GContext *ctx, int16_t first_top) {
  NotificationText *nt = &fit->text;
  const uint16_t chunk = 16;
  uint16_t capacity = 0;
  fit->num_rows = 0;
  uint16_t start = 0;
  while (start < nt->length) {
    if (fit->num_rows == capacity) {
      capacity += chunk;
      uint16_t *starts = applib_realloc(fit->starts, capacity * sizeof(*starts));
      if (starts) {
        fit->starts = starts;
      }
      int16_t *widths = applib_realloc(fit->widths, capacity * sizeof(*widths));
      if (widths) {
        fit->widths = widths;
      }
      if (!starts || !widths) {
        fit->num_rows = 0;
        return false;
      }
    }
    const int16_t width =
        (first_top == INT16_MAX)
            ? fit->column.size_w
            : notification_text_fit_row_width(fit, first_top + fit->num_rows * nt->line_h);
    fit->starts[fit->num_rows] = start;
    fit->widths[fit->num_rows++] = width;
    start = notification_text_next_row(nt, notification_text_wrap_forward(nt, ctx, start, width));
  }
  return true;
}

bool notification_text_fit_init(NotificationTextFit *fit, GContext *ctx, const char *str,
                                GFont font, int16_t line_spacing_delta, GTextAlignment alignment,
                                GRangeHorizontal column, uint8_t inset) {
  *fit = (NotificationTextFit){.column = column, .inset = inset};
  if (!notification_text_init(&fit->text, str, font, line_spacing_delta, alignment)) {
    return false;
  }
  if (!prv_fit_wrap(fit, ctx, INT16_MAX)) {
    notification_text_fit_deinit(fit);
    return false;
  }
  return true;
}

void notification_text_fit_deinit(NotificationTextFit *fit) {
  notification_text_deinit(&fit->text);
  applib_free(fit->starts);
  applib_free(fit->widths);
  fit->starts = nullptr;
  fit->widths = nullptr;
  fit->num_rows = 0;
}

int16_t notification_text_fit_lay_out(NotificationTextFit *fit, GContext *ctx,
                                      const NotificationTextFitPlace *place) {
  // Where the card ends depends on how tall the message is, which depends on how it is wrapped
  // there. Rows fitted for an end no lower than where it turns out to be only get more room there,
  // so the message is wrapped again until its height settles, else as for the last height that
  // was no taller than it came out.
  const int16_t first_top = place->card_top + place->top;
  int16_t assumed = notification_text_fit_height(fit);
  int16_t fits = assumed;
  for (int i = 0; i < 4; i++) {
    prv_fit_wrap(fit, ctx, first_top - notification_text_fit_end_scroll(place, assumed));
    const int16_t height = notification_text_fit_height(fit);
    if (height == assumed) {
      return height;
    }
    if (height > assumed) {
      fits = assumed;
    }
    assumed = height;
  }
  prv_fit_wrap(fit, ctx, first_top - notification_text_fit_end_scroll(place, fits));
  return notification_text_fit_height(fit);
}

void notification_text_fit_draw(NotificationTextFit *fit, GContext *ctx, GPoint origin) {
  NotificationText *nt = &fit->text;
  const GRect *clip = &ctx->draw_state.clip_box;
  const int16_t to_global = ctx->draw_state.drawing_box.origin.y + origin.y;
  for (uint16_t row = 0; row < fit->num_rows; row++) {
    const int16_t y = row * nt->line_h;
    if ((to_global + y + nt->line_h <= clip->origin.y) ||
        (to_global + y >= clip->origin.y + clip->size.h)) {
      continue;
    }
    const int16_t w = fit->widths[row];
    const GRect box = {
      {fit->column.origin_x + (fit->column.size_w - w) / 2, origin.y + y},
      {w, nt->font_h}
    };
    const uint16_t end = (row + 1 < fit->num_rows) ? fit->starts[row + 1] : nt->length;
    notification_text_draw_row(nt, ctx, fit->starts[row], end, &box);
  }
}

// Rewrapped only where it would clip
//////////////////////////////////////

static uint16_t prv_wrap_line_start(const NotificationTextWrap *wrap, int line) {
  return (line < wrap->num_lines) ? wrap->line_starts[line] : wrap->text.length;
}

//! How wide a row whose top is at `top` on screen can run: as wide as the display is there, at
//! most as wide as the column
static int16_t prv_wrap_room(const NotificationTextWrap *wrap, int16_t top) {
  const int16_t room = notification_text_row_room(&wrap->text, top, wrap->inset).size_w;
  return PBL_MIN(room, wrap->column.size_w);
}

bool notification_text_wrap_init(NotificationTextWrap *wrap, GContext *ctx, const char *str,
                                 GFont font, int16_t line_spacing_delta, GTextAlignment alignment,
                                 GRangeHorizontal column, uint8_t inset) {
  *wrap = (NotificationTextWrap){
    .column = column,
    .inset = inset,
    .height = INT16_MAX,
    .layout.scroll = INT16_MIN,
  };
  NotificationText *nt = &wrap->text;
  if (!notification_text_init(nt, str, font, line_spacing_delta, alignment)) {
    return false;
  }
  const uint16_t chunk = 16;
  uint16_t start = 0;
  while (start < nt->length) {
    if ((wrap->num_lines % chunk) == 0) {
      uint16_t *starts =
          applib_realloc(wrap->line_starts, (wrap->num_lines + chunk) * sizeof(*starts));
      if (!starts) {
        notification_text_wrap_deinit(wrap);
        return false;
      }
      wrap->line_starts = starts;
    }
    wrap->line_starts[wrap->num_lines++] = start;
    start = notification_text_next_row(
        nt, notification_text_wrap_forward(nt, ctx, start, column.size_w));
  }
  return true;
}

void notification_text_wrap_deinit(NotificationTextWrap *wrap) {
  notification_text_deinit(&wrap->text);
  applib_free(wrap->line_starts);
  wrap->line_starts = nullptr;
  wrap->num_lines = 0;
}

bool notification_text_wrap_in_band(const NotificationTextWrap *wrap, int16_t top) {
  return notification_text_row_room(&wrap->text, top, wrap->inset).size_w >= wrap->column.size_w;
}

void notification_text_wrap_band(const NotificationTextWrap *wrap, int16_t scroll, uint16_t *first,
                                 uint16_t *below) {
  const NotificationText *nt = &wrap->text;
  const int16_t first_top = wrap->first_top - scroll;
  uint16_t line = 0;
  // Above it: out of it, above the middle of the display
  while ((line < wrap->num_lines) &&
         !notification_text_wrap_in_band(wrap, first_top + line * nt->line_h) &&
         (first_top + line * nt->line_h + nt->font_h / 2 <= s_display.h / 2)) {
    line++;
  }
  *first = line;
  while ((line < wrap->num_lines) &&
         notification_text_wrap_in_band(wrap, first_top + line * nt->line_h)) {
    line++;
  }
  *below = line;
}

int16_t notification_text_wrap_measure(NotificationTextWrap *wrap, GContext *ctx, int16_t scroll) {
  NotificationText *nt = &wrap->text;
  uint16_t first;
  uint16_t below;
  notification_text_wrap_band(wrap, scroll, &first, &below);
  const int16_t first_top = wrap->first_top - scroll;
  int line = below;
  uint16_t start = prv_wrap_line_start(wrap, below);
  while (start < nt->length) {
    int16_t width = prv_wrap_room(wrap, first_top + line * nt->line_h);
    if (width < NOTIFICATION_TEXT_MIN_ROW_WIDTH) {
      // Past the display: as in its column
      width = wrap->column.size_w;
    }
    start = notification_text_next_row(nt, notification_text_wrap_forward(nt, ctx, start, width));
    line++;
  }
  return line * nt->line_h;
}

int16_t notification_text_wrap_lay_out(NotificationTextWrap *wrap, GContext *ctx,
                                       const NotificationTextFitPlace *place) {
  wrap->first_top = place->card_top + place->top;
  wrap->visible_top = place->card_top;
  wrap->height = INT16_MAX;
  wrap->layout.scroll = INT16_MIN;
  // Laid out where the card ends, the message is never shorter than its lines in the column, and
  // only shorter where the card is taller, ending higher on screen, where rows are wider: the
  // least height that holds it is searched for from its height in the column.
  const int16_t line_h = wrap->text.line_h;
  int16_t too_short = wrap->num_lines * line_h - 1;
  int16_t fits = too_short + 1;
  const int max_tries = PBL_DISPLAY_HEIGHT / line_h + 1;
  for (int i = 0; i < max_tries; i++) {
    if (notification_text_wrap_measure(wrap, ctx, notification_text_fit_end_scroll(place, fits)) <=
        fits) {
      break;
    }
    too_short = fits;
    fits += line_h;
  }
  while (fits - too_short > 1) {
    const int16_t mid = (fits + too_short) / 2;
    if (notification_text_wrap_measure(wrap, ctx, notification_text_fit_end_scroll(place, mid)) <=
        mid) {
      fits = mid;
    } else {
      too_short = mid;
    }
  }
  wrap->height = fits;
  return fits;
}

static bool prv_wrap_add_row(NotificationTextWrapLayout *layout, uint16_t start, uint16_t end,
                             int line, int16_t w) {
  if (layout->num_rows >= NOTIFICATION_TEXT_WRAP_MAX_ROWS) {
    return false;
  }
  layout->rows[layout->num_rows++] = (NotificationTextWrapRow){
    .start = start,
    .end = end,
    .line = line,
    .w = w,
  };
  return true;
}

static void prv_wrap_add_lines(const NotificationTextWrap *wrap, NotificationTextWrapLayout *layout,
                               uint16_t from, uint16_t to) {
  for (uint16_t line = from; line < to; line++) {
    prv_wrap_add_row(layout, prv_wrap_line_start(wrap, line), prv_wrap_line_start(wrap, line + 1),
                     line, wrap->column.size_w);
  }
}

//! Whether the lines above the middle band that show fit inside the display's edge as they are
static bool prv_wrap_lines_fit_display(NotificationTextWrap *wrap, GContext *ctx, uint16_t below,
                                       int16_t first_top) {
  NotificationText *nt = &wrap->text;
  for (uint16_t line = 0; line < below; line++) {
    const int16_t top = first_top + line * nt->line_h;
    if ((top + nt->line_h > wrap->visible_top) &&
        !notification_text_fits(nt, ctx, prv_wrap_line_start(wrap, line),
                                prv_wrap_line_start(wrap, line + 1),
                                notification_text_row_room(nt, top, 0).size_w)) {
      return false;
    }
  }
  return true;
}

//! Rewraps the text before the middle band back from its first word, into rows that fit inside
//! the display, up to the top of the screen. Rewrapped, the text can take more rows than its
//! lines. While what is above the message shows, the rows can't run into it: the lines keep their
//! column where that fits inside the display's edge, else the rows that would run into it don't
//! show, as rows past the top of the screen don't.
static void prv_wrap_lay_out_above(NotificationTextWrap *wrap, GContext *ctx,
                                   NotificationTextWrapLayout *layout, int16_t first_top) {
  NotificationText *nt = &wrap->text;
  NotificationTextWrapRow rows[NOTIFICATION_TEXT_WRAP_MAX_ROWS / 2];
  int num_rows = 0;
  uint16_t end = prv_wrap_line_start(wrap, layout->first);
  for (int line = layout->first - 1; (end > 0) && (num_rows < (int)PBL_ARRAY_SIZE(rows)); line--) {
    const int16_t top = first_top + line * nt->line_h;
    if (top + nt->line_h <= wrap->visible_top) {
      break;
    }
    if (line < 0) {
      if (prv_wrap_lines_fit_display(wrap, ctx, layout->first, first_top)) {
        prv_wrap_add_lines(wrap, layout, 0, layout->first);
        return;
      }
      break;
    }
    const int16_t width = prv_wrap_room(wrap, top);
    if (width < NOTIFICATION_TEXT_MIN_ROW_WIDTH) {
      break;
    }
    const uint16_t start = notification_text_wrap_backward(nt, ctx, end, width);
    rows[num_rows++] = (NotificationTextWrapRow){start, end, line, width};
    end = start;
  }
  for (int row = num_rows - 1; row >= 0; row--) {
    prv_wrap_add_row(layout, rows[row].start, rows[row].end, rows[row].line, rows[row].w);
  }
}

//! Rewraps the text after the middle band on from its first word, into rows that fit inside the
//! display, down to the bottom of the screen or of the message: where it ends, or at least where
//! it ends at the end of scrolling.
static void prv_wrap_lay_out_below(NotificationTextWrap *wrap, GContext *ctx,
                                   NotificationTextWrapLayout *layout, int16_t first_top) {
  NotificationText *nt = &wrap->text;
  uint16_t start = prv_wrap_line_start(wrap, layout->below);
  int line = layout->below;
  for (; start < nt->length; line++) {
    const int16_t top = first_top + line * nt->line_h;
    const int16_t width = prv_wrap_room(wrap, top);
    if ((top >= s_display.h) || (width < NOTIFICATION_TEXT_MIN_ROW_WIDTH)) {
      // What is left runs on past the bottom of the screen
      layout->height = PBL_MAX(wrap->height, (line + 1) * nt->line_h);
      return;
    }
    const uint16_t end = notification_text_wrap_forward(nt, ctx, start, width);
    if (!prv_wrap_add_row(layout, start, end, line, width)) {
      layout->height = PBL_MAX(wrap->height, (line + 1) * nt->line_h);
      return;
    }
    start = notification_text_next_row(nt, end);
  }
  layout->height = line * nt->line_h;
}

const NotificationTextWrapLayout *notification_text_wrap_layout(NotificationTextWrap *wrap,
                                                                GContext *ctx, int16_t scroll) {
  NotificationTextWrapLayout *layout = &wrap->layout;
  if (layout->scroll == scroll) {
    return layout;
  }
  *layout = (NotificationTextWrapLayout){.scroll = scroll};
  notification_text_wrap_band(wrap, scroll, &layout->first, &layout->below);
  const int16_t first_top = wrap->first_top - scroll;
  prv_wrap_lay_out_above(wrap, ctx, layout, first_top);
  prv_wrap_add_lines(wrap, layout, layout->first, layout->below);
  prv_wrap_lay_out_below(wrap, ctx, layout, first_top);
  return layout;
}

void notification_text_wrap_draw(NotificationTextWrap *wrap, GContext *ctx, GPoint origin,
                                 int16_t scroll) {
  NotificationText *nt = &wrap->text;
  const NotificationTextWrapLayout *layout = notification_text_wrap_layout(wrap, ctx, scroll);
  const GRect *clip = &ctx->draw_state.clip_box;
  const int16_t to_global = ctx->draw_state.drawing_box.origin.y + origin.y;
  for (uint8_t i = 0; i < layout->num_rows; i++) {
    const NotificationTextWrapRow *row = &layout->rows[i];
    const int16_t y = row->line * nt->line_h;
    if ((to_global + y + nt->line_h <= clip->origin.y) ||
        (to_global + y >= clip->origin.y + clip->size.h)) {
      continue;
    }
    const GRect box = {
      {wrap->column.origin_x + (wrap->column.size_w - row->w) / 2, origin.y + y},
      {row->w, nt->font_h}
    };
    notification_text_draw_row(nt, ctx, row->start, row->end, &box);
  }
}
#endif
