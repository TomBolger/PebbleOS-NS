/* SPDX-FileCopyrightText: 2026 Core Devices LLC */
/* SPDX-License-Identifier: Apache-2.0 */

#include <errno.h>
#include <inttypes.h>

#include <pbl/analytics/analytics.h>
#include <pbl/drivers/input/touch/driver.h>
#include <pbl/input/input.h>
#include <pbl/kernel/irq.h>
#include <pbl/kernel/time.h>
#include <pbl/logging/logging.h>
#include <pbl/util/math.h>
#include <pbl/util/misc.h>
#include <pbl/util/testing.h>

PBL_LOG_MODULE_DEFINE(driver_touch, CONFIG_DRIVER_TOUCH_LOG_LEVEL);

PBL_DEVICE_CLASS_DEFINE(pbl_touch_class, "touch");

// A read this long after its interrupt is logged, with what its queue ran meanwhile
#define LATE_READ_MS 300U
// At most one such log in this long
#define LATE_READ_LOG_INTERVAL_MS 30000U

// Since the last heartbeat
PBL_T_STATIC uint32_t s_irq_count;
PBL_T_STATIC uint32_t s_read_count;
PBL_T_STATIC uint32_t s_late_read_count;
PBL_T_STATIC uint32_t s_read_latency_max_ms;
static uint64_t s_late_read_logged_ticks;
static uint32_t s_late_reads_unlogged;

//! Drops an interrupt whose read will not come, as the touchscreen powers up or down.
static void prv_irq_forget(struct pbl_touch_state *state) {
  pbl_irq_lock();
  const bool pending = state->irq_pending;
  state->irq_pending = false;
  pbl_irq_unlock();
  if (pending) {
    void *fn;
    uint64_t ran_ticks;
    pbl_workq_watch_get(state->irq_q, &fn, &ran_ticks);
  }
}

void pbl_touch_lock(const struct pbl_touch *touch) {
  pbl_mutex_lock(&touch->state->lock, PBL_FOREVER);
}

void pbl_touch_unlock(const struct pbl_touch *touch) {
  pbl_mutex_unlock(&touch->state->lock);
}

int pbl_touch_dev_init(const struct pbl_device *dev) {
  const struct pbl_touch *touch = PBL_CONTAINER_OF(dev, const struct pbl_touch, dev);
  int ret;

  pbl_touch_lock(touch);
  ret = touch->ops->init(touch);
  pbl_touch_unlock(touch);

  return ret;
}

const struct pbl_touch_props *pbl_touch_get_props(const struct pbl_touch *touch) {
  return &touch->props;
}

int pbl_touch_enable(const struct pbl_touch *touch) {
  int ret = 0;

  if (!pbl_device_is_ready(&touch->dev)) {
    return -ENODEV;
  }

  pbl_touch_lock(touch);
  if (touch->state->users == 0U) {
    prv_irq_forget(touch->state);
    ret = touch->ops->enable(touch);
  }
  if (ret == 0) {
    touch->state->users++;
  }
  pbl_touch_unlock(touch);

  return ret;
}

int pbl_touch_disable(const struct pbl_touch *touch) {
  int ret = 0;

  if (!pbl_device_is_ready(&touch->dev)) {
    return -ENODEV;
  }

  pbl_touch_lock(touch);
  if (touch->state->users == 0U) {
    pbl_touch_unlock(touch);
    return -EALREADY;
  }

  touch->state->users--;
  if (touch->state->users == 0U) {
    ret = touch->ops->disable(touch);
    touch->state->last.down = false;
    prv_irq_forget(touch->state);
  }
  pbl_touch_unlock(touch);

  return ret;
}

bool pbl_touch_is_enabled(const struct pbl_touch *touch) {
  bool enabled;

  pbl_touch_lock(touch);
  enabled = touch->state->users != 0U;
  pbl_touch_unlock(touch);

  return enabled;
}

void pbl_touch_get_last(const struct pbl_touch *touch, struct pbl_touch_sample *sample) {
  pbl_touch_lock(touch);
  *sample = touch->state->last;
  pbl_touch_unlock(touch);
}

static void prv_apply_props(const struct pbl_touch_props *props, uint16_t *x, uint16_t *y) {
  uint16_t tmp;

  if (props->inverted_x) {
    *x = (*x < props->size_x) ? (props->size_x - 1U - *x) : 0U;
  }

  if (props->inverted_y) {
    *y = (*y < props->size_y) ? (props->size_y - 1U - *y) : 0U;
  }

  if (props->swapped_x_y) {
    tmp = *x;
    *x = *y;
    *y = tmp;
  }
}

void pbl_touch_irq(const struct pbl_touch *touch, struct pbl_workq *q) {
  struct pbl_touch_state *state = touch->state;

  pbl_irq_lock();
  s_irq_count++;
  // Time the first interrupt of a read; later ones are coalesced into it
  if (!state->irq_pending) {
    state->irq_pending = true;
    state->irq_ticks = pbl_uptime_ticks();
    state->irq_q = q;
    pbl_workq_watch_start(q);
  }
  pbl_irq_unlock();
}

static void prv_log_late_read(uint32_t latency_ms, struct pbl_workq *q) {
  void *fn;
  uint64_t ran_ticks;
  const uint64_t now = pbl_uptime_ticks();

  pbl_workq_watch_get(q, &fn, &ran_ticks);
  if (s_late_read_logged_ticks != 0U &&
      now - s_late_read_logged_ticks < pbl_ms_to_ticks(LATE_READ_LOG_INTERVAL_MS)) {
    s_late_reads_unlogged++;
    return;
  }
  s_late_read_logged_ticks = now;
  // The function is the work item's or the call's: look its address up in the ELF
  PBL_LOG_WRN("Read %" PRIu32 "ms after IRQ, after %p ran %" PRIu32 "ms (+%" PRIu32 " late)",
              latency_ms, fn, (uint32_t)pbl_ticks_to_ms(ran_ticks), s_late_reads_unlogged);
  s_late_reads_unlogged = 0U;
}

//! Times the read the driver reports from against the interrupt that asked for it.
static void prv_read_done(struct pbl_touch_state *state) {
  pbl_irq_lock();
  const bool pending = state->irq_pending;
  const uint64_t irq_ticks = state->irq_ticks;
  struct pbl_workq *q = state->irq_q;
  state->irq_pending = false;
  pbl_irq_unlock();

  s_read_count++;
  if (!pending) {
    return;
  }
  const uint32_t latency_ms = (uint32_t)pbl_ticks_to_ms(pbl_uptime_ticks() - irq_ticks);
  s_read_latency_max_ms = PBL_MAX(s_read_latency_max_ms, latency_ms);
  if (latency_ms < LATE_READ_MS) {
    // Stop noting the queue's work
    void *fn;
    uint64_t ran_ticks;
    pbl_workq_watch_get(q, &fn, &ran_ticks);
    return;
  }
  s_late_read_count++;
  prv_log_late_read(latency_ms, q);
}

static void prv_collect_stats(void) {
  pbl_irq_lock();
  const uint32_t irqs = s_irq_count;
  s_irq_count = 0U;
  pbl_irq_unlock();

  PBL_ANALYTICS_SET_UNSIGNED(touch_irq_count, irqs);
  PBL_ANALYTICS_SET_UNSIGNED(touch_read_count, s_read_count);
  PBL_ANALYTICS_SET_UNSIGNED(touch_read_late_count, s_late_read_count);
  PBL_ANALYTICS_SET_UNSIGNED(touch_read_latency_max_ms, s_read_latency_max_ms);
  s_read_count = 0U;
  s_late_read_count = 0U;
  s_read_latency_max_ms = 0U;
}
PBL_ANALYTICS_COLLECTOR_DEFINE(prv_collect_stats);

void pbl_touch_report(const struct pbl_touch *touch, bool down, uint16_t x, uint16_t y) {
  prv_read_done(touch->state);
  prv_apply_props(&touch->props, &x, &y);

  pbl_touch_lock(touch);
  // A sample read before a disable must not leave a press behind
  if (touch->state->users == 0U) {
    pbl_touch_unlock(touch);
    return;
  }
  touch->state->last = (struct pbl_touch_sample){.down = down, .x = (int16_t)x, .y = (int16_t)y};
  pbl_touch_unlock(touch);

  pbl_input_report_key(PBL_INPUT_BTN_TOUCH, down, false);
  pbl_input_report_abs(PBL_INPUT_ABS_X, x, false);
  pbl_input_report_abs(PBL_INPUT_ABS_Y, y, true);
}

void pbl_touch_report_gesture(const struct pbl_touch *touch, uint16_t code, uint16_t x,
                              uint16_t y) {
  prv_apply_props(&touch->props, &x, &y);

  pbl_input_report_abs(PBL_INPUT_ABS_X, x, false);
  pbl_input_report_abs(PBL_INPUT_ABS_Y, y, false);
  pbl_input_report_ges(code, true);
}
