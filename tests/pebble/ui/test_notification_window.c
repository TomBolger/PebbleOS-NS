/* SPDX-FileCopyrightText: 2024 Google LLC */
/* SPDX-License-Identifier: Apache-2.0 */

#include <stdio.h>
#include <stdlib.h>

#include <pbl/kernel/assert.h>
#include <pbl/services/timeline/notification_layout.h>
#include <pbl/services/timeline/notification_text.h>
#include <pbl/services/timeline/notification_text_block.h>
#include <pbl/util/size.h>
#include <pbl/util/trig.h>

#include <applib/preferred_content_size.h>
#include <applib/ui/window_private.h>
#include <apps/system/notifications_shade.h>
#include <apps/system/settings/notifications_private.h>
#include <clar.h>
#include <popups/notifications/notification_window.h>
#include <popups/notifications/notification_window_private.h>
#include <popups/notifications/notifications_presented_list.h>
#include <resource/timeline_resource_ids.auto.h>

// Stubs
/////////////////////

// stubs_alerts_preferences.h intentionally omitted; see local replacements below
#include <pbl/services/notifications/alerts_preferences_private.h>

#include <stubs_buffer.h>
#include <stubs_imaging.h>

// Local replacements for stubs_alerts_preferences.h so the notification status
// bar style is settable per test (a strong override cannot share a TU with the
// header's PBL_WEAK definition).
static NotificationStatusBarStyle s_notification_status_bar_style =
    NotificationStatusBarStyle_Default;

NotificationStatusBarStyle alerts_preferences_get_notification_status_bar_style(void) {
  return s_notification_status_bar_style;
}

VibeScoreId alerts_preferences_get_vibe_score_for_client(VibeClient client) {
  return VibeScoreId_Invalid;
}

VibeIntensity alerts_preferences_get_vibe_intensity(void) {
  return VibeIntensityLow;
}

bool alerts_preferences_get_notification_alternative_design(void) {
  return false;
}

DndNotificationMode alerts_preferences_dnd_get_show_notifications(void) {
  return DndNotificationModeShow;
}

// The popup pages on into the notifications app's list: none here.
void notification_shade_init_with_prefs(NotificationShade *shade) {
  *shade = (NotificationShade){};
}
void notification_shade_load_storage(NotificationShade *shade) {
}
uint16_t notification_shade_count(const NotificationShade *shade) {
  return 0;
}
const NotificationShadeEntry *notification_shade_item(const NotificationShade *shade,
                                                      uint16_t index) {
  return nullptr;
}
void notification_shade_deinit(NotificationShade *shade) {
}

bool alerts_preferences_dnd_get_auto_dismiss(void) {
  return false;
}

bool alerts_preferences_get_notification_vibe_delay(void) {
  return false;
}

PreferredContentSize alerts_preferences_get_notification_content_size(void) {
  return NotificationContentSizeSystem;
}

static bool s_word_wrap;

bool alerts_preferences_get_notification_word_wrap(void) {
  return s_word_wrap;
}

int16_t interpolate_int16(int32_t normalized, int16_t from, int16_t to) {
  return to;
}

uint32_t interpolate_uint32(int32_t normalized, uint32_t from, uint32_t to) {
  return to;
}

int64_t interpolate_moook(int32_t normalized, int64_t from, int64_t to) {
  return to;
}

uint32_t interpolate_moook_duration() {
  return 0;
}

int64_t interpolate_moook_out(int32_t normalized, int64_t from, int64_t to, int32_t num_frames_from,
                              bool bounce_back) {
  return to;
}

uint32_t interpolate_moook_out_duration() {
  return 0;
}

int64_t interpolate_moook_soft(int32_t normalized, int64_t from, int64_t to,
                               int32_t num_frames_mid) {
  return to;
}

uint32_t interpolate_moook_soft_duration(int32_t num_frames_mid) {
  return 0;
}

// Fakes
/////////////////////

#include "../../fixtures/load_test_resources.h"

#include <fake_animation.h>
#include <fake_app_state.h>
#include <fake_content_indicator.h>
#include <fake_graphics_context.h>
#include <fake_spi_flash.h>

typedef struct NotificationWindowTestData {
  uint32_t icon_id;
  const char *app_name;
  const char *title;
  const char *subtitle;
  const char *location_name;
  const char *body;
  const char *timestamp;
  const char *reminder_timestamp;
  GColor primary_color;
  GColor background_color;
  bool show_notification_timestamp;
  bool is_reminder;
  struct {
    AttributeList attr_list;
    TimelineItem timeline_item;
  } statics;
} NotificationWindowTestData;

static NotificationWindowTestData s_test_data;

void clock_get_since_time(char *buffer, int buf_size, time_t timestamp) {
  if (buffer && s_test_data.timestamp) {
    strncpy(buffer, s_test_data.timestamp, (size_t)buf_size);
    buffer[buf_size - 1] = '\0';
  }
}

void clock_get_until_time(char *buffer, int buf_size, time_t timestamp, int max_relative_hrs) {
  if (buffer && s_test_data.reminder_timestamp) {
    strncpy(buffer, s_test_data.reminder_timestamp, (size_t)buf_size);
    buffer[buf_size - 1] = '\0';
  }
}

void clock_copy_time_string(char *buffer, uint8_t buf_size) {
  if (buffer) {
    strncpy(buffer, "12:00 PM", buf_size);
    buffer[buf_size - 1] = '\0';
  }
}

//! This function overrides the implementation in swap_layer.c as a way of providing the data
//! we want to display in each notification
LayoutLayer *prv_get_layout_handler(SwapLayer *swap_layer, int8_t rel_position, void *context) {
  // Only support one layout at a time for now
  if (rel_position != 0) {
    return nullptr;
  }

  NotificationWindowData *data = context;

  AttributeList *attr_list = &s_test_data.statics.attr_list;
  attribute_list_add_resource_id(attr_list, AttributeIdIconTiny, s_test_data.icon_id);
  if (s_test_data.app_name) {
    attribute_list_add_cstring(attr_list, AttributeIdAppName, s_test_data.app_name);
  }
  if (s_test_data.title) {
    attribute_list_add_cstring(attr_list, AttributeIdTitle, s_test_data.title);
  }
  if (s_test_data.subtitle) {
    attribute_list_add_cstring(attr_list, AttributeIdSubtitle, s_test_data.subtitle);
  }
  if (s_test_data.location_name) {
    attribute_list_add_cstring(attr_list, AttributeIdLocationName, s_test_data.location_name);
  }
  if (s_test_data.body) {
    attribute_list_add_cstring(attr_list, AttributeIdBody, s_test_data.body);
  }
  if (!gcolor_is_invisible(s_test_data.primary_color)) {
    attribute_list_add_uint8(attr_list, AttributeIdPrimaryColor, s_test_data.primary_color.argb);
  }
  if (!gcolor_is_invisible(s_test_data.background_color)) {
    attribute_list_add_uint8(attr_list, AttributeIdBgColor, s_test_data.background_color.argb);
  }

  s_test_data.statics.timeline_item = (TimelineItem){
    .header =
        (CommonTimelineItemHeader){
          .layout = LayoutIdNotification,
          .type = s_test_data.is_reminder ? TimelineItemTypeReminder : TimelineItemTypeNotification,
        },
    .attr_list = *attr_list,
  };

  TimelineItem *item = &s_test_data.statics.timeline_item;

  NotificationLayoutInfo layout_info = (NotificationLayoutInfo){
    .item = item,
    .show_notification_timestamp = s_test_data.show_notification_timestamp,
  };
  const LayoutLayerConfig config = {
    .frame = &data->window.layer.bounds,
    .attributes = &item->attr_list,
    .mode = LayoutLayerModeCard,
    .app_id = &data->notification_app_id,
    .context = &layout_info,
  };
  return notification_layout_create(&config);
}

static void prv_property_animation_grect_update(Animation *animation,
                                                const AnimationProgress progress) {
  PropertyAnimationPrivate *property_animation = (PropertyAnimationPrivate *)animation;
  if (property_animation) {
    layer_set_frame(property_animation->subject, &property_animation->values.to.grect);
  }
}

static const PropertyAnimationImplementation s_frame_layer_implementation = {
  .base.update = prv_property_animation_grect_update,
  .accessors = {
    .setter.grect = (const GRectSetter)layer_set_frame_by_value,
    .getter.grect = (const GRectGetter)layer_get_frame_by_value,
  },
};

//! Overrides the stub in stubs_animation.c to provide the proper plumbing for scrolling
PropertyAnimation *property_animation_create_layer_frame(struct Layer *layer, GRect *from_frame,
                                                         GRect *to_frame) {
  PropertyAnimationPrivate *animation = (PropertyAnimationPrivate *)property_animation_create(
      &s_frame_layer_implementation, layer, from_frame, to_frame);
  if (from_frame) {
    animation->values.from.grect = *from_frame;
    PropertyAnimationImplementation *impl =
        (PropertyAnimationImplementation *)animation->animation.implementation;
    impl->accessors.setter.grect(animation->subject, animation->values.from.grect);
  }
  if (to_frame) {
    animation->values.to.grect = *to_frame;
  }
  return (PropertyAnimation *)animation;
}

// Helper Functions
/////////////////////

#include "../graphics/test_graphics.h"
#include "../graphics/util.h"

// Setup and Teardown
////////////////////////////////////

// To easily render multiple windows in a single canvas, we'll use an 8-bit bitmap for color
// displays (including round), but we can use the native format for black and white displays (1-bit)
#define CANVAS_GBITMAP_FORMAT PBL_IF_COLOR_ELSE(GBitmapFormat8Bit, GBITMAP_NATIVE_FORMAT)

// Overrides same function in graphics.c; we need to do this so we can pass in the GBitmapFormat
// we need to use for the unit test output canvas instead of relying on GBITMAP_NATIVE_FORMAT, which
// wouldn't work for Spalding since it uses GBitmapFormat8BitCircular
GBitmap *graphics_capture_frame_buffer(GContext *ctx) {
  PBL_ASSERTN(ctx);
  return graphics_capture_frame_buffer_format(ctx, CANVAS_GBITMAP_FORMAT);
}

// Overrides same function in graphics.c; we need to do this so we can release the framebuffer we're
// using even though its format doesn't match GBITMAP_NATIVE_FORMAT (see comment for mocked
// graphics_capture_frame_buffer() above)
bool graphics_release_frame_buffer(GContext *ctx, GBitmap *buffer) {
  PBL_ASSERTN(ctx);
  ctx->lock = false;
  framebuffer_dirty_all(ctx->parent_framebuffer);
  return true;
}

extern NotificationWindowData s_notification_window_data;
extern bool s_in_use;

void test_notification_window__initialize(void) {
  fake_app_state_init();
  load_system_resources_fixture();

  attribute_list_destroy_list(&s_test_data.statics.attr_list);
  s_test_data = (NotificationWindowTestData){};
  s_notification_status_bar_style = NotificationStatusBarStyle_Default;
  s_word_wrap = false;
  // Reset the notification window so each test gets a fresh prv_init_notification_window
  // call with the correct status-bar style.  Without this, s_in_use=true from a previous
  // test (e.g. big_bold setting LargeBold mode) would prevent re-initialization and leave
  // both the status-bar mode and swap-layer frame stale.
  s_in_use = false;
}

void test_notification_window__cleanup(void) {
}

// Helpers
//////////////////////

extern NotificationWindowData s_notification_window_data;

//! Static function in swap_layer.c used to scroll
void prv_attempt_scroll(SwapLayer *swap_layer, ScrollDirection direction);

static void prv_render_notification_window(unsigned int num_down_scrolls) {
  Window *window = &s_notification_window_data.window;

  // Set the window on screen so its load/appear handlers will be called
  window_set_on_screen(window, true, true);

  // Trigger a reload of the NotificationWindow's SwapLayer so it will be updated with the content
  // in s_test_data
  swap_layer_reload_data(&s_notification_window_data.swap_layer);

  // Scroll down the specified number of times
  SwapLayer *swap_layer = &s_notification_window_data.swap_layer;
  for (int i = 0; i < num_down_scrolls; i++) {
    prv_attempt_scroll(swap_layer, ScrollDirectionDown);
    fake_animation_complete(swap_layer->animation);
    swap_layer->animation = nullptr;
  }

  // Force the display of the action button
  layer_set_hidden(&s_notification_window_data.action_button_layer, false);

  // Render the window
  window_render(window, fake_graphics_context_get_context());
}

//! @note This must be a multiple of 8 so that we are word-aligned when using a 1-bit bitmap.
#define GRID_CELL_PADDING 8

static void prv_prepare_canvas_and_render_notification_windows(unsigned int num_down_scrolls) {
  // Initialize the notification window module before rendering anything
  notification_window_init(false /* is_modal */);

  const unsigned int num_columns = SettingsContentSizeCount;
  const unsigned int num_rows = num_down_scrolls + 1;

  const int16_t bitmap_width =
      (PBL_DISPLAY_WIDTH * num_columns) + (GRID_CELL_PADDING * (num_columns + 1));
  const int16_t bitmap_height =
      (int16_t)((num_rows == 1)
                    ? PBL_DISPLAY_HEIGHT
                    : ((PBL_DISPLAY_HEIGHT * num_rows) + (GRID_CELL_PADDING * (num_rows + 1))));
  const GSize bitmap_size = GSize(bitmap_width, bitmap_height);
  GBitmap *canvas_bitmap = gbitmap_create_blank(bitmap_size, CANVAS_GBITMAP_FORMAT);
  PBL_ASSERTN(canvas_bitmap);

  GContext *ctx = fake_graphics_context_get_context();
  ctx->dest_bitmap = *canvas_bitmap;
  // We modify the bitmap's data pointer below so save a reference to the original here
  uint8_t *saved_bitmap_addr = ctx->dest_bitmap.addr;
  const uint8_t bitdepth = gbitmap_get_bits_per_pixel(ctx->dest_bitmap.info.format);

  // Fill the bitmap with pink (on color) or white (on b&w) so it's easier to see errors
  const GColor out_of_bounds_color = PBL_IF_COLOR_ELSE(GColorShockingPink, GColorWhite);
  memset(canvas_bitmap->addr, out_of_bounds_color.argb,
         canvas_bitmap->row_size_bytes * canvas_bitmap->bounds.size.h);

  for (int settings_content_size = 0; settings_content_size < SettingsContentSizeCount;
       settings_content_size++) {
    const PreferredContentSize content_size =
        settings_content_size_to_preferred_size((SettingsContentSize)settings_content_size);
    system_theme_set_content_size(content_size);

    const int16_t x_offset =
        (int16_t)(GRID_CELL_PADDING +
                  (settings_content_size * (GRID_CELL_PADDING + PBL_DISPLAY_WIDTH)));

    for (int down_scrolls = 0; down_scrolls <= num_down_scrolls; down_scrolls++) {
      const int16_t y_offset =
          (int16_t)((num_rows == 1) ? 0
                                    : GRID_CELL_PADDING + (down_scrolls * (GRID_CELL_PADDING +
                                                                           PBL_DISPLAY_HEIGHT)));
      // Set the GContext bitmap's data pointer to the position in the larger bitmap where we
      // want to draw this particular notification window
      ctx->dest_bitmap.addr = saved_bitmap_addr + (y_offset * ctx->dest_bitmap.row_size_bytes) +
                              (x_offset * bitdepth / 8);

      prv_render_notification_window((unsigned int)down_scrolls);

      // On Round we end up drawing outside the visible screen bounds, so let's draw a circle where
      // those bounds are to help us visualize each copy of the screen
#if PBL_ROUND
      graphics_context_set_fill_color(ctx, GColorBlack);
      graphics_fill_radial(ctx, DISP_FRAME, GOvalScaleModeFitCircle, 1, 0, TRIG_MAX_ANGLE);
#endif
    }
  }

  // Restore the bitmap's original data pointer
  ctx->dest_bitmap.addr = saved_bitmap_addr;
}

// Tests
//////////////////////

void test_notification_window__title_body(void) {
  s_test_data = (NotificationWindowTestData){
    .icon_id = TIMELINE_RESOURCE_NOTIFICATION_FACEBOOK_MESSENGER,
    .title = "Henry Levak",
    .body = "Nu, Shara. Where are my designs, blat?",
    .show_notification_timestamp = true,
    .timestamp = "Just now",
    .background_color = GColorPictonBlue,
  };
  const unsigned int num_down_scrolls =
      PBL_IF_RECT_ELSE((PreferredContentSizeDefault < PreferredContentSizeLarge) ? 1 : 0, 0);
  prv_prepare_canvas_and_render_notification_windows(num_down_scrolls);
  FAKE_GRAPHICS_CONTEXT_CHECK_DEST_BITMAP_FILE();
}

void test_notification_window__title_subtitle_body(void) {
  s_test_data = (NotificationWindowTestData){
    .icon_id = TIMELINE_RESOURCE_NOTIFICATION_GOOGLE_INBOX,
    .title = "Henry Levak",
    .subtitle = "Henry Levak sent you a 1-1 message",
    .body = "Good morning to you my friend!",
    .background_color = GColorRed,
  };
  prv_prepare_canvas_and_render_notification_windows(PBL_IF_RECT_ELSE(2, 1) /* num_down_scrolls */);
  FAKE_GRAPHICS_CONTEXT_CHECK_DEST_BITMAP_FILE();
}

void test_notification_window__reminder(void) {
  s_test_data = (NotificationWindowTestData){
    .icon_id = TIMELINE_RESOURCE_NOTIFICATION_REMINDER,
    .title = "Feed Humphrey",
    .location_name = "RWC Office",
    .body = "Only the best!",
    .reminder_timestamp = "In 15 minutes",
    .is_reminder = true,
  };
  const unsigned int num_down_scrolls =
      (PreferredContentSizeDefault >= PreferredContentSizeLarge) ? 0 : 1;
  prv_prepare_canvas_and_render_notification_windows(num_down_scrolls);
  FAKE_GRAPHICS_CONTEXT_CHECK_DEST_BITMAP_FILE();
}

void test_notification_window__body_icon(void) {
  s_test_data = (NotificationWindowTestData){
    .icon_id = TIMELINE_RESOURCE_NOTIFICATION_GOOGLE_HANGOUTS,
    .title = "Kevin Conley",
    .subtitle = (PreferredContentSizeDefault >= PreferredContentSizeLarge) ? "New mail!" : nullptr,
    .body = "❤",
    .background_color = GColorIslamicGreen,
  };
  prv_prepare_canvas_and_render_notification_windows(0 /* num_down_scrolls */);
  FAKE_GRAPHICS_CONTEXT_CHECK_DEST_BITMAP_FILE();
}

void test_notification_window__big_bold(void) {
  s_notification_status_bar_style = NotificationStatusBarStyle_LargeBold;
  s_test_data = (NotificationWindowTestData){
    .icon_id = TIMELINE_RESOURCE_NOTIFICATION_FACEBOOK_MESSENGER,
    .title = "Henry Levak",
    .body = "Nu, Shara. Where are my designs, blat?",
    .show_notification_timestamp = true,
    .timestamp = "Just now",
    .background_color = GColorPictonBlue,
  };
  const unsigned int num_down_scrolls =
      PBL_IF_RECT_ELSE((PreferredContentSizeDefault < PreferredContentSizeLarge) ? 1 : 0, 0);
  prv_prepare_canvas_and_render_notification_windows(num_down_scrolls);
  FAKE_GRAPHICS_CONTEXT_CHECK_DEST_BITMAP_FILE();
}

void test_notification_window__emoji(void) {
  s_test_data = (NotificationWindowTestData){
    .icon_id = TIMELINE_RESOURCE_NOTIFICATION_FACEBOOK_MESSENGER,
    .title = "Henry 😎",
    .body = "On my way 😃👍 See you soon 🎉",
    .show_notification_timestamp = true,
    .timestamp = "Just now",
    .background_color = GColorPictonBlue,
  };
  prv_prepare_canvas_and_render_notification_windows(0 /* num_down_scrolls */);
  FAKE_GRAPHICS_CONTEXT_CHECK_DEST_BITMAP_FILE();
}

static const char *s_long_body =
    "Hey, here is the plan for the trip. We go at six on Friday to beat the rush, and Sam will "
    "drive the big car so we can fit the bikes and the cold box. The cabin has a wood stove, two "
    "beds and a loft, so bring a bag if you want the loft. I will get food on Thursday, so send "
    "me a list of what you want, like tea or snacks. On Saturday we hike the ridge if it is dry, "
    "about six miles with a big climb at the start.";

void test_notification_window__long_body(void) {
  s_test_data = (NotificationWindowTestData){
    .icon_id = TIMELINE_RESOURCE_NOTIFICATION_FACEBOOK_MESSENGER,
    .title = "Alex Morgan",
    .body = s_long_body,
    .show_notification_timestamp = true,
    .timestamp = "Just now",
    .background_color = GColorPictonBlue,
  };
  prv_prepare_canvas_and_render_notification_windows(3 /* num_down_scrolls */);
  FAKE_GRAPHICS_CONTEXT_CHECK_DEST_BITMAP_FILE();
}

void test_notification_window__one_line_too_long(void) {
  // As it arrives, without a timestamp, its last rows reach the bottom of the display: a row
  // more than fits clips at rest, where there is more to scroll to, and fits at the end
  s_test_data = (NotificationWindowTestData){
    .icon_id = TIMELINE_RESOURCE_NOTIFICATION_FACEBOOK_MESSENGER,
    .title = "Alex Morgan",
    .body =
        "Running a bit late, be there in ten minutes. Grab us a table by the window if you "
        "can, and order me a flat white with oat milk and a croissant. I will pay you back!",
    .background_color = GColorPictonBlue,
  };
  prv_prepare_canvas_and_render_notification_windows(1 /* num_down_scrolls */);
  FAKE_GRAPHICS_CONTEXT_CHECK_DEST_BITMAP_FILE();
}

void test_notification_window__text_block(void) {
#if PBL_ROUND
  GContext *ctx = fake_graphics_context_get_context();
  GFont font = fonts_get_system_font(FONT_KEY_GOTHIC_24_BOLD);
  const int16_t anchor_top = 67;
  const int16_t rest_top = 92;
  const int16_t top = 20;
  NotificationTextBlock *tb = notification_text_block_create(
      ctx, s_long_body, font, 0, GTextAlignmentCenter, 8, anchor_top, rest_top, top);
  cl_assert(tb);
  cl_assert(tb->num_lines > 8);
  cl_assert(!notification_text_block_shown(tb));

  // Wrapped once at the block's width, as wide as the display is at the anchor
  const int16_t width = tb->block.range.size_w;
  cl_assert(width > PBL_DISPLAY_WIDTH - 2 * 30);
  char line[128];
  for (uint16_t i = 0; i < tb->num_lines; i++) {
    const uint16_t start = tb->line_starts[i];
    const uint16_t end = (i + 1 < tb->num_lines) ? tb->line_starts[i + 1] : tb->text.length;
    cl_assert(start < end);
    cl_assert(end - start < sizeof(line));
    memcpy(line, s_long_body + start, end - start);
    line[end - start] = '\0';
    const GSize size = graphics_text_layout_get_max_used_size(
        ctx, line, font, GRect(0, 0, width, 1000), GTextOverflowModeWordWrap, GTextAlignmentLeft,
        nullptr);
    cl_assert(size.h <= tb->text.line_h);
  }

  // Never shorter than its lines at the block's width, and about as long as at rest, where the
  // most of it is below the block: the card's height starts from there
  const int16_t rest_h = notification_text_block_measure(tb, ctx, 0);
  cl_assert(rest_h >= tb->num_lines * tb->text.line_h);
  for (int16_t scroll = 0; scroll < tb->num_lines * tb->text.line_h; scroll += 3) {
    const int16_t h = notification_text_block_measure(tb, ctx, scroll);
    cl_assert(h >= tb->num_lines * tb->text.line_h);
    cl_assert(h <= rest_h + 2 * tb->text.line_h);

    // Laid out where it rests there: rows top first, each holding the text after the last, as
    // much as fits where it runs, and as long as the text engine measures it
    const NotificationTextLayout *layout = notification_text_block_lay_out(tb, ctx, scroll, true);
    cl_assert_equal_i(layout->scroll, scroll);
    cl_assert(layout->num_rows > 0);
    for (uint8_t r = 0; r < layout->num_rows; r++) {
      const NotificationTextRow *row = &layout->rows[r];
      cl_assert(row->start <= row->end);
      if (r > 0) {
        cl_assert_equal_i(row->y, layout->rows[r - 1].y + tb->text.line_h);
        cl_assert(row->start >= layout->rows[r - 1].end);
        for (uint16_t c = layout->rows[r - 1].end; c < row->start; c++) {
          cl_assert(s_long_body[c] == ' ' || s_long_body[c] == '\n');
        }
      }
      cl_assert(row->w > 0);
      if (row->end > row->start) {
        memcpy(line, s_long_body + row->start, row->end - row->start);
        line[row->end - row->start] = '\0';
        const GSize size = graphics_text_layout_get_max_used_size(
            ctx, line, font, GRect(0, 0, row->w, 1000), GTextOverflowModeWordWrap,
            GTextAlignmentLeft, nullptr);
        cl_assert(size.h <= tb->text.line_h);
      }
    }
    if (layout->height) {
      cl_assert_equal_i(layout->height, h);
    }
  }

  // It keeps the layout shown and the one it moves to, and shows that one when asked
  const NotificationTextLayout *shown = notification_text_block_lay_out(tb, ctx, 0, true);
  const NotificationTextLayout *next = notification_text_block_lay_out(tb, ctx, 48, false);
  cl_assert(next != shown);
  cl_assert_equal_p(notification_text_block_shown(tb), shown);
  cl_assert_equal_p(notification_text_block_lay_out(tb, ctx, 48, true), next);
  cl_assert_equal_p(notification_text_block_shown(tb), next);
  cl_assert_equal_i(next->scroll, 48);
  notification_text_block_destroy(tb);
#endif
}

#if PBL_ROUND
static const char *s_short_body =
    "Running a bit late, be there in ten. Grab us a table by the window?";

//! Checks a message fitted to the display: its rows hold the message in order, each fits where it
//! runs, and at the end of scrolling each fits inside the display where it is.
static void prv_check_fit(NotificationTextFit *fit, GContext *ctx, const char *body,
                          const NotificationTextFitPlace *place) {
  const NotificationText *nt = &fit->text;
  const int16_t end = notification_text_fit_end_scroll(place, notification_text_fit_height(fit));
  char line[128];
  for (uint16_t r = 0; r < fit->num_rows; r++) {
    const uint16_t start = fit->starts[r];
    const uint16_t stop = (r + 1 < fit->num_rows) ? fit->starts[r + 1] : nt->length;
    cl_assert(start < stop);
    cl_assert(stop - start < sizeof(line));
    memcpy(line, body + start, stop - start);
    line[stop - start] = '\0';
    const GSize size = graphics_text_layout_get_max_used_size(
        ctx, line, nt->font, GRect(0, 0, fit->widths[r], 1000), GTextOverflowModeWordWrap,
        GTextAlignmentLeft, nullptr);
    cl_assert(size.h <= nt->line_h);
    // Where the card ends, the row has room for its width: in its column, or inside the display
    const int16_t top = place->card_top + place->top + r * nt->line_h - end;
    const int16_t room = notification_text_row_room(nt, top, 0).size_w;
    cl_assert(fit->widths[r] <= PBL_MAX(notification_text_fit_row_width(fit, top), room));
  }
}
#endif

void test_notification_window__text_fit(void) {
#if PBL_ROUND
  GContext *ctx = fake_graphics_context_get_context();
  GFont font = fonts_get_system_font(FONT_KEY_GOTHIC_24_BOLD);
  const GRangeHorizontal column = {30, 200};
  NotificationTextFit fit;
  cl_assert(
      notification_text_fit_init(&fit, ctx, s_long_body, font, 0, GTextAlignmentCenter, column, 8));

  // Rows keep their column above the middle of the display, and below it run edge to edge,
  // narrowing with the display, never too narrow to hold text
  cl_assert_equal_i(notification_text_fit_row_width(&fit, 20), 200);
  cl_assert_equal_i(notification_text_fit_row_width(&fit, 100), 200);
  cl_assert(notification_text_fit_row_width(&fit, 120) > 200);
  int16_t prev = INT16_MAX;
  for (int16_t top = 120; top < PBL_DISPLAY_HEIGHT + 24; top += 4) {
    const int16_t w = notification_text_fit_row_width(&fit, top);
    cl_assert(w <= prev);
    cl_assert(w >= NOTIFICATION_TEXT_MIN_ROW_WIDTH);
    prev = w;
  }
  cl_assert(notification_text_fit_row_width(&fit, 200) < 200);

  // Until laid out, it is wrapped in its column
  for (uint16_t r = 0; r < fit.num_rows; r++) {
    cl_assert_equal_i(fit.widths[r], 200);
  }
  const int16_t column_h = notification_text_fit_height(&fit);

  // The card scrolls until its end is at the bottom of the frame
  const NotificationTextFitPlace place = {.card_top = 20, .top = 72, .after = 60, .frame_h = 240};
  cl_assert_equal_i(notification_text_fit_end_scroll(&place, 100), 0);
  cl_assert_equal_i(notification_text_fit_end_scroll(&place, 200), 92);

  // A long message: its last lines fit inside the display where the card ends, about as tall as
  // in its column
  const int16_t h = notification_text_fit_lay_out(&fit, ctx, &place);
  cl_assert_equal_i(h, notification_text_fit_height(&fit));
  cl_assert(h >= column_h - 2 * fit.text.line_h);
  cl_assert(h <= column_h + 2 * fit.text.line_h);
  prv_check_fit(&fit, ctx, s_long_body, &place);
  // With nothing below it, its last rows reach the bottom of the display, narrower than the column
  const NotificationTextFitPlace bare = {.card_top = 20, .top = 72, .after = 20, .frame_h = 240};
  notification_text_fit_lay_out(&fit, ctx, &bare);
  prv_check_fit(&fit, ctx, s_long_body, &bare);
  cl_assert(fit.widths[fit.num_rows - 1] < 200);
  notification_text_fit_deinit(&fit);

  // A short message that fits without scrolling fits where it rests
  cl_assert(notification_text_fit_init(&fit, ctx, s_short_body, font, 0, GTextAlignmentCenter,
                                       column, 8));
  const int16_t short_h = notification_text_fit_lay_out(&fit, ctx, &place);
  cl_assert_equal_i(notification_text_fit_end_scroll(&place, short_h), 0);
  prv_check_fit(&fit, ctx, s_short_body, &place);
  notification_text_fit_deinit(&fit);
#endif
}

#if PBL_ROUND
static const char *const s_wrap_font_keys[] = {
  FONT_KEY_GOTHIC_18_BOLD,
  FONT_KEY_GOTHIC_24_BOLD,
  FONT_KEY_GOTHIC_28_BOLD,
};

//! A long message in the round card's column, below the banner and sender, the timestamp after it
static const NotificationTextFitPlace s_wrap_place = {
  .card_top = 20,
  .top = 72,
  .after = 60,
  .frame_h = 240,
};

static void prv_wrap_init(NotificationTextWrap *wrap, GContext *ctx, const char *body,
                          const char *font_key) {
  const GRangeHorizontal column = {20, 220};
  cl_assert(notification_text_wrap_init(wrap, ctx, body, fonts_get_system_font(font_key), 0,
                                        GTextAlignmentCenter, column, 8));
  notification_text_wrap_lay_out(wrap, ctx, &s_wrap_place);
}

static uint16_t prv_wrap_line_start(const NotificationTextWrap *wrap, int line) {
  return (line < wrap->num_lines) ? wrap->line_starts[line] : wrap->text.length;
}

static int16_t prv_wrap_end_scroll(const NotificationTextWrap *wrap) {
  return notification_text_fit_end_scroll(&s_wrap_place, wrap->height);
}

//! Whether text[from, to) fits on one row `w` wide, as the text engine measures it
static bool prv_wrap_fits(const NotificationTextWrap *wrap, GContext *ctx, const char *body,
                          uint16_t from, uint16_t to, int16_t w) {
  char line[128];
  cl_assert(to - from < sizeof(line));
  memcpy(line, body + from, to - from);
  line[to - from] = '\0';
  const GSize size = graphics_text_layout_get_max_used_size(
      ctx, line, wrap->text.font, GRect(0, 0, w, 1000), GTextOverflowModeWordWrap,
      GTextAlignmentLeft, nullptr);
  return size.h <= wrap->text.line_h;
}

static bool prv_is_space(const char *body, uint16_t from, uint16_t to) {
  for (uint16_t c = from; c < to; c++) {
    if ((body[c] != ' ') && (body[c] != '\n')) {
      return false;
    }
  }
  return true;
}

static const NotificationTextWrapRow *prv_wrap_row(const NotificationTextWrapLayout *layout,
                                                   int line) {
  for (uint8_t r = 0; r < layout->num_rows; r++) {
    if (layout->rows[r].line == line) {
      return &layout->rows[r];
    }
  }
  return nullptr;
}

static bool prv_wrap_row_is_line(const NotificationTextWrap *wrap,
                                 const NotificationTextWrapRow *row) {
  return row && (row->start == prv_wrap_line_start(wrap, row->line)) &&
         (row->end == prv_wrap_line_start(wrap, row->line + 1)) && (row->w == wrap->column.size_w);
}
#endif

// The middle band, per text size: the rows inside the display as wide as the column
void test_notification_window__word_wrap_band(void) {
#if PBL_ROUND
  GContext *ctx = fake_graphics_context_get_context();
  // Where the band runs, from the highest row top in it to the lowest, and how many lines it holds
  static const struct {
    int16_t top;
    int16_t bottom;
    int16_t lines;
  } s_expected[] = {
    {69, 164, 6},
    {66, 158, 4},
    {64, 154, 4},
  };
  for (size_t i = 0; i < PBL_ARRAY_SIZE(s_wrap_font_keys); i++) {
    NotificationTextWrap wrap;
    prv_wrap_init(&wrap, ctx, s_long_body, s_wrap_font_keys[i]);
    const NotificationText *nt = &wrap.text;

    // One run of row tops around the middle of the display, as wide as the column there
    int16_t top_in = INT16_MIN;
    int16_t bottom_in = INT16_MIN;
    int runs = 0;
    bool was_in = false;
    for (int16_t top = -60; top < PBL_DISPLAY_HEIGHT + 60; top++) {
      const bool in = notification_text_wrap_in_band(&wrap, top);
      cl_assert_equal_b(in, notification_text_row_room(nt, top, 8).size_w >= 220);
      if (in && !was_in) {
        runs++;
        top_in = top;
      }
      if (in) {
        bottom_in = top;
      }
      was_in = in;
    }
    cl_assert_equal_i(runs, 1);
    cl_assert(top_in + nt->font_h / 2 < PBL_DISPLAY_HEIGHT / 2);
    cl_assert(bottom_in + nt->font_h / 2 > PBL_DISPLAY_HEIGHT / 2);
    cl_assert_equal_i(top_in, s_expected[i].top);
    cl_assert_equal_i(bottom_in, s_expected[i].bottom);
    cl_assert_equal_i((bottom_in - top_in) / nt->line_h + 1, s_expected[i].lines);

    // At each scroll offset, the lines in the band are those whose top is in it, and they only
    // move on one way as the card scrolls one way
    uint16_t prev_first = 0;
    uint16_t prev_below = 0;
    for (int16_t scroll = -LAYOUT_HEIGHT; scroll <= prv_wrap_end_scroll(&wrap) + 40; scroll++) {
      uint16_t first;
      uint16_t below;
      notification_text_wrap_band(&wrap, scroll, &first, &below);
      cl_assert(first <= below);
      cl_assert(below <= wrap.num_lines);
      for (uint16_t line = 0; line < wrap.num_lines; line++) {
        const int16_t top = s_wrap_place.card_top + s_wrap_place.top - scroll + line * nt->line_h;
        cl_assert_equal_b(notification_text_wrap_in_band(&wrap, top),
                          (line >= first) && (line < below));
      }
      cl_assert(first >= prev_first);
      cl_assert(below >= prev_below);
      prev_first = first;
      prev_below = below;
    }
    notification_text_wrap_deinit(&wrap);
  }
#endif
}

// Above the middle band, its text is wrapped back from the band's first word, row by row as wide
// as the display is there, unless that would run into what is above the message on screen
void test_notification_window__word_wrap_top_band(void) {
#if PBL_ROUND
  GContext *ctx = fake_graphics_context_get_context();
  for (size_t i = 0; i < PBL_ARRAY_SIZE(s_wrap_font_keys); i++) {
    NotificationTextWrap wrap;
    prv_wrap_init(&wrap, ctx, s_long_body, s_wrap_font_keys[i]);
    const NotificationText *nt = &wrap.text;
    int rewrapped = 0;
    int kept = 0;
    int hidden = 0;
    for (int16_t scroll = 0; scroll <= prv_wrap_end_scroll(&wrap); scroll++) {
      const NotificationTextWrapLayout *layout = notification_text_wrap_layout(&wrap, ctx, scroll);
      if (layout->first == 0) {
        continue;
      }
      const int16_t first_top = wrap.first_top - scroll;
      const NotificationTextWrapRow *last = prv_wrap_row(layout, layout->first - 1);
      cl_assert(last);
      if (last->w == wrap.column.size_w) {
        // Only while the message's start shows: its lines keep their column, where that fits
        // inside the display's edge
        cl_assert(first_top > wrap.visible_top);
        for (int line = 0; line < layout->first; line++) {
          const NotificationTextWrapRow *row = prv_wrap_row(layout, line);
          cl_assert(prv_wrap_row_is_line(&wrap, row));
          const int16_t top = first_top + line * nt->line_h;
          if (top + nt->line_h > wrap.visible_top) {
            cl_assert(prv_wrap_fits(&wrap, ctx, s_long_body, row->start, row->end,
                                    notification_text_row_room(nt, top, 0).size_w));
          }
        }
        cl_assert(!prv_wrap_row(layout, -1));
        kept++;
        continue;
      }
      // Ends right before the band's first word
      cl_assert(prv_is_space(s_long_body, last->end, prv_wrap_line_start(&wrap, layout->first)));
      rewrapped++;
      for (int line = layout->first - 1;; line--) {
        const NotificationTextWrapRow *row = prv_wrap_row(layout, line);
        if (!row) {
          // Only past the top of the screen, or of the message, or before the message's start
          const int16_t top = first_top + line * nt->line_h;
          if ((line < 0) && (first_top > wrap.visible_top)) {
            hidden++;
          }
          cl_assert(
              (top + nt->line_h <= wrap.visible_top) || (line < 0) ||
              (notification_text_row_room(nt, top, 8).size_w < NOTIFICATION_TEXT_MIN_ROW_WIDTH) ||
              (prv_wrap_row(layout, line + 1)->start == 0));
          break;
        }
        const int16_t top = first_top + line * nt->line_h;
        // As wide as the display is there, narrower than the column
        cl_assert_equal_i(row->w, notification_text_row_room(nt, top, 8).size_w);
        cl_assert(row->w < 220);
        // Holding the text before the row below it, as much of it as fits
        cl_assert(row->start < row->end);
        cl_assert(prv_wrap_fits(&wrap, ctx, s_long_body, row->start, row->end, row->w));
        const NotificationTextWrapRow *next = prv_wrap_row(layout, line + 1);
        if (line + 1 < layout->first) {
          cl_assert(prv_is_space(s_long_body, row->end, next->start));
        }
        if (row->start > 0) {
          uint16_t prev = row->start - 1;
          while ((prev > 0) && (s_long_body[prev] == ' ')) {
            prev--;
          }
          while ((prev > 0) && (s_long_body[prev - 1] != ' ')) {
            prev--;
          }
          cl_assert(!prv_wrap_fits(&wrap, ctx, s_long_body, prev, row->end, row->w));
        }
      }
    }
    // These happen as a long message scrolls
    cl_assert(rewrapped > 0);
    cl_assert(kept > 0);
    cl_assert(hidden > 0);
    notification_text_wrap_deinit(&wrap);
  }
#endif
}

#if PBL_ROUND
//! Checks a message laid out at a scroll offset and returns a digest of its rows
static uint32_t prv_check_wrap_layout(NotificationTextWrap *wrap, GContext *ctx, const char *body,
                                      int16_t scroll) {
  const NotificationText *nt = &wrap->text;
  const NotificationTextWrapLayout *layout = notification_text_wrap_layout(wrap, ctx, scroll);
  cl_assert_equal_i(layout->scroll, scroll);
  const int16_t first_top = wrap->first_top - scroll;

  // The lines in the middle band show as wrapped in the column, where they are
  for (int line = layout->first; line < layout->below; line++) {
    cl_assert(prv_wrap_row_is_line(wrap, prv_wrap_row(layout, line)));
  }
  // and every line whose top is in it is one of them
  for (int line = 0; line < wrap->num_lines; line++) {
    if (notification_text_wrap_in_band(wrap, first_top + line * nt->line_h)) {
      cl_assert((line >= layout->first) && (line < layout->below));
    }
  }

  // What follows the message shows only once all of it does
  const uint16_t shown_end = layout->num_rows ? layout->rows[layout->num_rows - 1].end : 0;
  if (!prv_is_space(body, shown_end, nt->length)) {
    cl_assert(first_top + layout->height >= PBL_DISPLAY_HEIGHT - 12);
  }

  uint32_t digest = 2166136261u;
  for (uint8_t r = 0; r < layout->num_rows; r++) {
    const NotificationTextWrapRow *row = &layout->rows[r];
    const int16_t top = first_top + row->line * nt->line_h;
    // Rows follow one another, the text running on from one to the next
    if (r > 0) {
      cl_assert_equal_i(row->line, layout->rows[r - 1].line + 1);
      cl_assert(prv_is_space(body, layout->rows[r - 1].end, row->start));
    }
    cl_assert(row->start <= row->end);
    cl_assert(prv_wrap_fits(wrap, ctx, body, row->start, row->end, row->w));
    // None below where the message ends, where what follows it is
    cl_assert((row->line + 1) * nt->line_h <= layout->height);
    // A row on screen out of the middle band fits inside the display, unless the lines above the
    // band keep their column while the message's start shows
    const bool on_screen = (top + nt->line_h > wrap->visible_top) && (top < PBL_DISPLAY_HEIGHT);
    const bool in_band = (row->line >= layout->first) && (row->line < layout->below);
    const bool kept = (row->line < layout->first) && prv_wrap_row_is_line(wrap, row) &&
                      (first_top > wrap->visible_top);
    if (on_screen && kept) {
      cl_assert(prv_wrap_fits(wrap, ctx, body, row->start, row->end,
                              notification_text_row_room(nt, top, 0).size_w));
    } else if (on_screen && !in_band) {
      cl_assert(row->w <= notification_text_row_room(nt, top, 8).size_w);
    }
    digest = (digest ^ row->start) * 16777619u;
    digest = (digest ^ row->end) * 16777619u;
    digest = (digest ^ (uint16_t)row->line) * 16777619u;
    digest = (digest ^ (uint16_t)row->w) * 16777619u;
  }
  return digest;
}
#endif

// What is read in the middle band never changes, wherever the card scrolls, either way
void test_notification_window__word_wrap_stable_middle(void) {
#if PBL_ROUND
  GContext *ctx = fake_graphics_context_get_context();
  static uint32_t s_digests[1024];
  for (size_t i = 0; i < PBL_ARRAY_SIZE(s_wrap_font_keys); i++) {
    NotificationTextWrap wrap;
    prv_wrap_init(&wrap, ctx, s_long_body, s_wrap_font_keys[i]);
    const NotificationText *nt = &wrap.text;
    // Never shorter than in its column
    cl_assert(wrap.height >= wrap.num_lines * nt->line_h);
    const int16_t from = -LAYOUT_HEIGHT;
    const int16_t end = prv_wrap_end_scroll(&wrap);
    cl_assert(end > 0);
    cl_assert(end - from < (int)PBL_ARRAY_SIZE(s_digests));
    for (int16_t scroll = from; scroll <= end; scroll++) {
      s_digests[scroll - from] = prv_check_wrap_layout(&wrap, ctx, s_long_body, scroll);
    }
    // At the end of scrolling, its last rows are on screen above what follows it, ending the text:
    // nothing is left that can't be reached
    const NotificationTextWrapLayout *layout = notification_text_wrap_layout(&wrap, ctx, end);
    const NotificationTextWrapRow *last = &layout->rows[layout->num_rows - 1];
    cl_assert(prv_is_space(s_long_body, last->end, wrap.text.length));
    const int16_t last_bottom = wrap.first_top - end + (last->line + 1) * nt->line_h;
    cl_assert(last_bottom <= PBL_DISPLAY_HEIGHT - s_wrap_place.after);
    // and the height is the least that holds it there
    cl_assert(notification_text_wrap_measure(&wrap, ctx, end) <= wrap.height);
    cl_assert(notification_text_wrap_measure(
                  &wrap, ctx, notification_text_fit_end_scroll(&s_wrap_place, wrap.height - 1)) >
              wrap.height - 1);
    cl_assert(layout->height <= wrap.height);
    // Scrolled back up, it shows the same rows as on the way down
    for (int16_t scroll = end; scroll >= from; scroll--) {
      cl_assert_equal_i(prv_check_wrap_layout(&wrap, ctx, s_long_body, scroll),
                        s_digests[scroll - from]);
    }
    notification_text_wrap_deinit(&wrap);
  }
#endif
}

#if PBL_ROUND
//! Renders a notification with Word Wrap off and on, and checks that both look the same
static void prv_check_word_wrap_unchanged(unsigned int num_down_scrolls) {
  s_word_wrap = false;
  prv_prepare_canvas_and_render_notification_windows(num_down_scrolls);
  const GBitmap *bitmap = &fake_graphics_context_get_context()->dest_bitmap;
  const size_t size = bitmap->row_size_bytes * bitmap->bounds.size.h;
  uint8_t *off = malloc(size);
  memcpy(off, bitmap->addr, size);
  s_word_wrap = true;
  prv_prepare_canvas_and_render_notification_windows(num_down_scrolls);
  bitmap = &fake_graphics_context_get_context()->dest_bitmap;
  cl_assert_equal_i(bitmap->row_size_bytes * bitmap->bounds.size.h, size);
  cl_assert(memcmp(off, bitmap->addr, size) == 0);
  free(off);
}
#endif

// A message that fits without scrolling looks as it does with Word Wrap off
void test_notification_window__word_wrap_short_unchanged(void) {
#if PBL_ROUND
  s_test_data = (NotificationWindowTestData){
    .icon_id = TIMELINE_RESOURCE_NOTIFICATION_FACEBOOK_MESSENGER,
    .title = "Henry Levak",
    .body = "Nu, Shara. Where are my designs, blat?",
    .show_notification_timestamp = true,
    .timestamp = "Just now",
    .background_color = GColorPictonBlue,
  };
  prv_check_word_wrap_unchanged(0);
  s_test_data = (NotificationWindowTestData){
    .icon_id = TIMELINE_RESOURCE_NOTIFICATION_GOOGLE_INBOX,
    .title = "Henry Levak",
    .subtitle = "Lunch",
    .body = "Running a bit late, be there in ten.",
    .background_color = GColorRed,
  };
  prv_check_word_wrap_unchanged(1);
#endif
}

// A long message with Word Wrap on, scrolled down to its end
void test_notification_window__word_wrap_long_body(void) {
#if PBL_ROUND
  s_word_wrap = true;
  s_test_data = (NotificationWindowTestData){
    .icon_id = TIMELINE_RESOURCE_NOTIFICATION_FACEBOOK_MESSENGER,
    .title = "Alex Morgan",
    .body = s_long_body,
    .show_notification_timestamp = true,
    .timestamp = "Just now",
    .background_color = GColorPictonBlue,
  };
  prv_prepare_canvas_and_render_notification_windows(9 /* num_down_scrolls */);
  FAKE_GRAPHICS_CONTEXT_CHECK_DEST_BITMAP_FILE();
#endif
}

void test_notification_window__banner_round_geometry(void) {
#if PBL_ROUND
  const int16_t r = BANNER_CIRCLE_RADIUS;
  GPoint center;
  int16_t radius;
  // At rest: the banner hangs from above the card, as stock.
  notification_layout_get_banner_round(0, 0, &center, &radius);
  cl_assert_equal_i(center.x, PBL_DISPLAY_WIDTH / 2);
  cl_assert_equal_i(center.y, LAYOUT_TOP_BANNER_ORIGIN_Y);
  cl_assert_equal_i(radius, r);
  // Scrolled up, it stays with the card.
  notification_layout_get_banner_round(-30, -30, &center, &radius);
  cl_assert_equal_i(center.y, -30 + LAYOUT_TOP_BANNER_ORIGIN_Y);
  cl_assert_equal_i(radius, r);

  // Just below the screen: the cap of the same circle peeks LAYOUT_PEEK_HEIGHT_ROUND above it.
  notification_layout_get_banner_round(LAYOUT_HEIGHT, LAYOUT_HEIGHT, &center, &radius);
  cl_assert_equal_i(radius, r);
  cl_assert_equal_i(center.y - radius, LAYOUT_HEIGHT - LAYOUT_PEEK_HEIGHT_ROUND);
  // Further below, the same cap moved along.
  notification_layout_get_banner_round(LAYOUT_HEIGHT + 20, LAYOUT_HEIGHT + 20, &center, &radius);
  cl_assert_equal_i(center.y - radius, LAYOUT_HEIGHT + 20 - LAYOUT_PEEK_HEIGHT_ROUND);

  // A sixth of the way in, a ball resting just above the bottom of the screen.
  const int16_t ball_below = LAYOUT_HEIGHT - LAYOUT_HEIGHT / 6;
  notification_layout_get_banner_round(ball_below, ball_below, &center, &radius);
  cl_assert_equal_i(radius, LAYOUT_PEEK_BALL_RADIUS_ROUND);
  cl_assert_equal_i(center.y + radius, LAYOUT_HEIGHT - LAYOUT_PEEK_BALL_MARGIN_ROUND);

  // On the way, the circle shrinks into the ball and then grows into the banner, its top always
  // rising with the card.
  int16_t prev_top = INT16_MAX;
  int16_t prev_radius = r + 1;
  for (int16_t below = LAYOUT_HEIGHT; below >= 0; below--) {
    notification_layout_get_banner_round(below, below, &center, &radius);
    cl_assert(center.y - radius <= prev_top);
    prev_top = center.y - radius;
    if (below >= ball_below) {
      cl_assert(radius <= prev_radius);
    } else {
      cl_assert(radius >= prev_radius);
    }
    // The icon stays inside the circle.
    const int16_t icon_center = notification_layout_get_banner_icon_top_round(below) +
                                NOTIFICATION_TINY_RESOURCE_HEIGHT / 2;
    cl_assert(PBL_ABS(below + icon_center - center.y) <= radius);
    prev_radius = radius;
  }

  // The icon: in the peek below its edge, in the middle of the ball, then at rest in the banner.
  cl_assert_equal_i(notification_layout_get_banner_icon_top_round(0), CARD_ICON_UPPER_PADDING);
  const int16_t peek_icon_top = notification_layout_get_banner_icon_top_round(LAYOUT_HEIGHT);
  cl_assert(peek_icon_top > -LAYOUT_PEEK_HEIGHT_ROUND);
  cl_assert(peek_icon_top + NOTIFICATION_TINY_RESOURCE_HEIGHT <= 0);
  notification_layout_get_banner_round(0, ball_below, &center, &radius);
  cl_assert_equal_i(notification_layout_get_banner_icon_top_round(ball_below) +
                        NOTIFICATION_TINY_RESOURCE_HEIGHT / 2,
                    center.y);
#endif
}

void test_notification_window__presented_list_append(void) {
  notifications_presented_list_init();
  Uuid a = {1}, b = {2}, c = {3};
  notifications_presented_list_add(&a, NotificationMobile);
  // The rest of the list goes after what is presented, once each.
  notifications_presented_list_append(&b, NotificationMobile);
  notifications_presented_list_append(&a, NotificationMobile);
  notifications_presented_list_append(&c, NotificationMobile);
  cl_assert_equal_i(notifications_presented_list_count(), 3);
  cl_assert(uuid_equal(notifications_presented_list_first(), &a));
  cl_assert(uuid_equal(notifications_presented_list_relative(&a, 1), &b));
  cl_assert(uuid_equal(notifications_presented_list_last(), &c));
  // A notification arriving again moves to the front.
  notifications_presented_list_add(&c, NotificationMobile);
  cl_assert(uuid_equal(notifications_presented_list_first(), &c));
  cl_assert_equal_i(notifications_presented_list_count(), 3);
  notifications_presented_list_deinit(nullptr, nullptr);
}

#if PBL_ROUND
// The round action menu is drawn over the card, in its window.
static ActionMenu s_round_menu;
static bool s_round_menu_frozen;
static int s_window_removals;
static EventedTimerCallback s_timer_callback;
static Window *s_top_window;

bool action_menu_is_hosted(ActionMenu *action_menu) {
  return true;
}

bool action_menu_is_frozen(ActionMenu *action_menu) {
  return s_round_menu_frozen;
}

bool window_stack_remove(Window *window, bool animated) {
  s_window_removals++;
  return true;
}

EventedTimerID evented_timer_register_or_reschedule(EventedTimerID timer_id, uint32_t timeout_ms,
                                                    EventedTimerCallback callback, void *data) {
  s_timer_callback = callback;
  return 1;
}

Window *app_window_stack_get_top_window(void) {
  return s_top_window;
}

void prv_action_menu_did_close(ActionMenu *action_menu, const ActionMenuItem *item, void *context);
void prv_poof_stopped(Animation *animation, bool finished, void *context);

static void prv_open_history_with_round_menu(Uuid *id) {
  notification_window_init(false /* is_modal */);
  notifications_presented_list_init();
  notifications_presented_list_add(id, NotificationMobile);
  notifications_presented_list_set_current(id);
  s_notification_window_data.action_menu = &s_round_menu;
  s_round_menu_frozen = false;
  s_window_removals = 0;
  s_timer_callback = nullptr;
  s_top_window = &s_notification_window_data.window;
}

#endif

// The last notification going while the menu waits on a reply keeps the window, and with it the
// menu the reply holds, until the menu closes.
void test_notification_window__round_menu_waiting_keeps_window(void) {
#if PBL_ROUND
  Uuid id = {1};
  prv_open_history_with_round_menu(&id);
  s_round_menu_frozen = true;

  app_notification_window_remove_notification_by_id(&id);
  cl_assert_equal_i(s_window_removals, 0);
  cl_assert(s_notification_window_data.action_menu == &s_round_menu);

  s_round_menu_frozen = false;
  prv_action_menu_did_close(&s_round_menu, nullptr, nullptr);
  cl_assert(s_timer_callback);
  s_timer_callback(&s_notification_window_data);
  cl_assert_equal_i(s_window_removals, 1);

  s_notification_window_data.action_menu = nullptr;
  notifications_presented_list_deinit(nullptr, nullptr);
#endif
}

// A notification arriving while the round menu is open waits under it, as under a menu window.
void test_notification_window__round_menu_keeps_card(void) {
#if PBL_ROUND
  Uuid id = {1}, newer = {2};
  prv_open_history_with_round_menu(&id);

  app_notification_window_add_new_notification_by_id(&newer);
  cl_assert(uuid_equal(notifications_presented_list_current(), &id));
  cl_assert(uuid_equal(notifications_presented_list_first(), &newer));

  s_notification_window_data.action_menu = nullptr;
  notifications_presented_list_deinit(nullptr, nullptr);
#endif
}

// Dismissing the last notification lets its poof play before the window goes.
void test_notification_window__poof_plays_before_pop(void) {
#if PBL_ROUND
  Uuid id = {1};
  prv_open_history_with_round_menu(&id);
  s_notification_window_data.action_menu = nullptr;
  Animation *poof = (Animation *)&s_round_menu;
  s_notification_window_data.poof_animation = poof;

  app_notification_window_remove_notification_by_id(&id);
  cl_assert_equal_i(s_window_removals, 0);

  prv_poof_stopped(poof, true /* finished */, &s_notification_window_data);
  cl_assert_equal_i(s_window_removals, 1);
  cl_assert(!s_notification_window_data.poof_animation);

  notifications_presented_list_deinit(nullptr, nullptr);
#endif
}
