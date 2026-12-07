/* SPDX-FileCopyrightText: 2026 Core Devices LLC */
/* SPDX-License-Identifier: Apache-2.0 */

#pragma once

#include <pebble/applib/graphics/gtypes.h>
#include <pebble/applib/graphics/perimeter.h>
#include <pebble/applib/graphics/text.h>

#if PBL_ROUND
/**
 * @defgroup services_timeline_notification_text Notification text
 * @ingroup services_timeline
 * @brief A round notification's message, wrapped a row at a time to the shape of the display.
 *
 * Rows are wrapped greedily by word, each as the text engine measures it, so that each can be
 * as wide as the display is where it is, and drawn one by one. A message is laid out once for
 * where its card ends, so that its last lines fit inside the display there: see
 * notification_text_fit_lay_out(). With Word Wrap on, a message that scrolls is instead laid out
 * where it is scrolled to: see NotificationTextWrap.
 * @{
 */

/** @brief Rows narrower than this, at the very top and bottom of the display, are too narrow to
 * hold text. */
#define NOTIFICATION_TEXT_MIN_ROW_WIDTH 60

/** @brief A message, measured and drawn a row at a time. */
typedef struct NotificationText {
  /** Copy of the message, ended at a row while measuring or drawing it. */
  char *text;
  /** Length of the message in bytes. */
  uint16_t length;
  /** Font of the message. */
  GFont font;
  /** Height of the font. */
  int16_t font_h;
  /** Distance between lines. */
  int16_t line_h;
  /** Line spacing delta, so that line_h is the font's height plus it. */
  int16_t line_spacing_delta;
  /** Alignment of each row. */
  GTextAlignment alignment;
} NotificationText;

/**
 * @brief Copy a message to wrap it a row at a time.
 * @return false if out of memory.
 */
bool notification_text_init(NotificationText *text, const char *str, GFont font,
                            int16_t line_spacing_delta, GTextAlignment alignment);

/** @brief Free a message's copy. */
void notification_text_deinit(NotificationText *text);

/** @brief Whether text[from, to) fits on one row `width` wide. */
bool notification_text_fits(NotificationText *text, GContext *ctx, uint16_t from, uint16_t to,
                            int16_t width);

/** @brief Where the row starting at `start` ends, `width` wide: as many words as fit. */
uint16_t notification_text_wrap_forward(NotificationText *text, GContext *ctx, uint16_t start,
                                        int16_t width);

/** @brief Where the row ending at `end` starts, `width` wide: as many words before it as fit. */
uint16_t notification_text_wrap_backward(NotificationText *text, GContext *ctx, uint16_t end,
                                         int16_t width);

/** @brief Where the row after one ending at `end` starts: past its spaces and one line break. */
uint16_t notification_text_next_row(const NotificationText *text, uint16_t end);

/** @brief Draw text[from, to) as one row in `box`. */
void notification_text_draw_row(NotificationText *text, GContext *ctx, uint16_t from, uint16_t to,
                                const GRect *box);

/**
 * @brief Where a row of text whose top is at `top` on screen has room inside the display, `inset`
 * from its edge, as text flow fits it: by the lower half of the row.
 */
GRangeHorizontal notification_text_row_room(const NotificationText *text, int16_t top,
                                            uint8_t inset);

/** @brief A message laid out so that its last lines fit inside the display where its card ends. */
typedef struct NotificationTextFit {
  /** The message. */
  NotificationText text;
  /** Where its rows run above the middle of the display. */
  GRangeHorizontal column;
  /** How far inside the display's edge its last lines run. */
  uint8_t inset;
  /** Number of rows. */
  uint16_t num_rows;
  /** Where each row starts. */
  uint16_t *starts;
  /** How wide each row runs, centered on the column. */
  int16_t *widths;
} NotificationTextFit;

/** @brief Where a message is on its card, and where the card is on screen. */
typedef struct {
  /** Where the card's top is on screen when it is at rest. */
  int16_t card_top;
  /** Where the message's first row is on the card. */
  int16_t top;
  /** The height of the card below the message. */
  int16_t after;
  /** The height the card scrolls in: it scrolls until its end is at the bottom of that. */
  int16_t frame_h;
} NotificationTextFitPlace;

/**
 * @brief How wide a row of a message fitted to the display runs: its column above the middle of
 * the display, and below it edge to edge, as wide as the display is there.
 * @param top Where the row's top is on screen.
 */
int16_t notification_text_fit_row_width(const NotificationTextFit *fit, int16_t top);

/** @brief How far the card of a message `height` tall scrolls at most. */
int16_t notification_text_fit_end_scroll(const NotificationTextFitPlace *place, int16_t height);

/**
 * @brief Copy a message to fit it; it is wrapped in its column until laid out.
 * @return false if out of memory.
 */
bool notification_text_fit_init(NotificationTextFit *fit, GContext *ctx, const char *str,
                                GFont font, int16_t line_spacing_delta, GTextAlignment alignment,
                                GRangeHorizontal column, uint8_t inset);

/** @brief Free a fitted message. */
void notification_text_fit_deinit(NotificationTextFit *fit);

/**
 * @brief Wrap the message once for where its card ends: its rows keep that wrapping wherever the
 * card scrolls, and at the end the rows in the lower half of the display run edge to edge inside
 * it.
 * @return The message's height.
 */
int16_t notification_text_fit_lay_out(NotificationTextFit *fit, GContext *ctx,
                                      const NotificationTextFitPlace *place);

/** @brief The message's height as wrapped. */
int16_t notification_text_fit_height(const NotificationTextFit *fit);

/**
 * @brief Draw the message's rows.
 * @param origin Where its first row is in the drawing box.
 */
void notification_text_fit_draw(NotificationTextFit *fit, GContext *ctx, GPoint origin);

/**
 * @brief Most rows of a message laid out where it is scrolled to: those on screen, and a few
 * beyond its top.
 */
#define NOTIFICATION_TEXT_WRAP_MAX_ROWS 32

/** @brief A row of a message laid out where it is scrolled to. */
typedef struct {
  /** Where its text starts in the message. */
  uint16_t start;
  /** Where its text ends. */
  uint16_t end;
  /** Where it is: its top is this many lines below the top of the message's first line. */
  int16_t line;
  /** How wide it runs, centered on the column. */
  int16_t w;
} NotificationTextWrapRow;

/** @brief A message laid out where it is scrolled to. */
typedef struct {
  /** The scroll offset it is laid out for, or INT16_MIN for none. */
  int16_t scroll;
  /** The first line in the middle band. */
  uint16_t first;
  /** The first line below the middle band. */
  uint16_t below;
  /** Where the message ends as laid out, so that what follows it follows its last row. Past the
   * bottom of the screen, at least where it ends at the end of scrolling. */
  int16_t height;
  /** Number of rows. */
  uint8_t num_rows;
  /** The rows, top first. */
  NotificationTextWrapRow rows[NOTIFICATION_TEXT_WRAP_MAX_ROWS];
} NotificationTextWrapLayout;

/**
 * @brief A message wrapped once in its column, whose lines are rewrapped only where they would
 * clip against the display.
 *
 * A line is in the middle band while it fits inside the display as wide as the column, `inset`
 * from its edge. Those lines always show as wrapped in the column, so that what is read there
 * never moves. Only the text of the lines above and below that band is rewrapped, row by row as
 * wide as the display is where each row is: above it back from the band's first word, below it
 * on from the word after its last line. A line changes from one to the other as it crosses the
 * band's edge, decided by where the card is, so that the same scroll offset always shows the
 * same rows.
 */
typedef struct NotificationTextWrap {
  /** The message. */
  NotificationText text;
  /** Where its lines run. */
  GRangeHorizontal column;
  /** How far inside the display's edge rows run. */
  uint8_t inset;
  /** Where its first line's top is on screen when the card is at rest. */
  int16_t first_top;
  /** Where text stops showing at the top of the screen, beneath the status bar. */
  int16_t visible_top;
  /** Its height as laid out at the end of scrolling, which the card's height holds. */
  int16_t height;
  /** Number of lines wrapped in the column. */
  uint16_t num_lines;
  /** Where each of those lines starts. */
  uint16_t *line_starts;
  /** The layout last drawn. */
  NotificationTextWrapLayout layout;
} NotificationTextWrap;

/**
 * @brief Copy a message and wrap it in its column.
 * @return false if out of memory.
 */
bool notification_text_wrap_init(NotificationTextWrap *wrap, GContext *ctx, const char *str,
                                 GFont font, int16_t line_spacing_delta, GTextAlignment alignment,
                                 GRangeHorizontal column, uint8_t inset);

/** @brief Free a wrapped message. */
void notification_text_wrap_deinit(NotificationTextWrap *wrap);

/**
 * @brief Whether a line whose top is at `top` on screen is in the middle band: inside the display
 * as wide as the column.
 */
bool notification_text_wrap_in_band(const NotificationTextWrap *wrap, int16_t top);

/**
 * @brief The lines in the middle band at a scroll offset.
 * @param[out] first The first line in it, or the first line below it if none is.
 * @param[out] below The first line below it.
 */
void notification_text_wrap_band(const NotificationTextWrap *wrap, int16_t scroll, uint16_t *first,
                                 uint16_t *below);

/** @brief The message's height laid out at a scroll offset, without keeping that layout. */
int16_t notification_text_wrap_measure(NotificationTextWrap *wrap, GContext *ctx, int16_t scroll);

/**
 * @brief Place the message on its card and find its height: the least that holds it as laid out
 * where a card that tall ends.
 * @return The message's height.
 */
int16_t notification_text_wrap_lay_out(NotificationTextWrap *wrap, GContext *ctx,
                                       const NotificationTextFitPlace *place);

/** @brief Lay the message out at a scroll offset, unless it already is. */
const NotificationTextWrapLayout *notification_text_wrap_layout(NotificationTextWrap *wrap,
                                                                GContext *ctx, int16_t scroll);

/**
 * @brief Draw the message as laid out at a scroll offset.
 * @param origin Where its first line is in the drawing box.
 */
void notification_text_wrap_draw(NotificationTextWrap *wrap, GContext *ctx, GPoint origin,
                                 int16_t scroll);

/** @} */
#endif
