# SPDX-FileCopyrightText: 2026 Core Devices LLC
# SPDX-License-Identifier: Apache-2.0

"""A day of the phone's health history, as a phone app that keeps it sends it:
one ``dayHistory_NN`` record in the health blob DB (see DayHistoryData in
pebble/src/services/blob_db/health_db.c)."""

import struct
import time

from feeds import BlobDb, Feed

VERSION = 1
DAYS = 30
MAX_SPANS = 6

MOVEMENT = 1 << 0
SLEEP = 1 << 1
MANUAL_MOVEMENT = 1 << 2
MANUAL_SLEEP = 1 << 3

FIXED = struct.Struct("<12I")


def local_midnight(days_ago, now=None):
    """UTC time of the local midnight starting the day ``days_ago`` days back."""
    t = time.localtime(time.time() if now is None else now)
    return int(
        time.mktime((t.tm_year, t.tm_mon, t.tm_mday - days_ago, 0, 0, 0, 0, 0, -1))
    )


def key(day_start):
    """The record's key: the day's local epoch day modulo the days kept."""
    epoch_day = (day_start + time.localtime(day_start).tm_gmtoff) // 86400
    return f"dayHistory_{epoch_day % DAYS:02d}".encode()


def parse_clock(day_start, text):
    """A time of the night ending on ``day_start``'s day: from 18:00 the evening before."""
    hours, minutes = (int(part) for part in text.split(":"))
    minute = hours * 60 + minutes
    if minute >= 18 * 60:
        minute -= 24 * 60
    return day_start + minute * 60


def parse_spans(text):
    spans = []
    for item in filter(None, (text or "").split(",")):
        start, length = (int(part) for part in item.split("+"))
        spans.append((start, length))
    if len(spans) > MAX_SPANS:
        raise ValueError(f"at most {MAX_SPANS} deep sleep stretches")
    return spans


def record(day_start, flags, steps=0, sleep=None, deep_spans=()):
    """The record's value. ``sleep`` is (start_utc, end_utc), asleep all along."""
    start, end = sleep or (0, 0)
    deep = sum(length for _, length in deep_spans) * 60
    fixed = FIXED.pack(
        VERSION,
        day_start,
        flags,
        steps,
        steps // 25,
        1500 if steps else 0,
        steps * 7 // 10,
        steps // 100 * 60,
        end - start,
        deep,
        start,
        end,
    )
    spans = list(deep_spans) + [(0, 0)] * (MAX_SPANS - len(deep_spans))
    return fixed + b"".join(struct.pack("<HH", s, n) for s, n in spans)


class Health(Feed):
    name = "health"
    help = "A day of the phone's health history"
    description = (
        "Write one day of the history a phone app keeps: a night of sleep, "
        "entered on the phone unless --measured, and the day's steps."
    )

    def add_arguments(self, parser):
        parser.add_argument(
            "--days-ago",
            type=int,
            default=0,
            help="The day, 0 for today and last night (default: %(default)s)",
        )
        parser.add_argument(
            "--sleep",
            default="23:00-04:00",
            help="Fell asleep and woke up, HH:MM-HH:MM; 'none' for a night removed "
            "on the phone (default: %(default)s)",
        )
        parser.add_argument(
            "--deep",
            default="60+30,200+30",
            help="Deep sleep stretches, START+LENGTH in minutes of sleep (default: %(default)s)",
        )
        parser.add_argument(
            "--measured",
            action="store_true",
            help="A night the phone has from a watch, not one entered on it",
        )
        parser.add_argument(
            "--steps", type=int, default=0, help="The day's steps (not for today)"
        )

    def run(self, args, watch, inf):
        if not 0 <= args.days_ago < DAYS:
            raise ValueError(f"--days-ago must be from 0 to {DAYS - 1}")
        day_start = local_midnight(args.days_ago)
        flags = 0 if args.measured else MANUAL_SLEEP
        sleep = None
        spans = []
        if args.sleep != "none":
            fell, woke = args.sleep.split("-")
            sleep = (parse_clock(day_start, fell), parse_clock(day_start, woke))
            spans = parse_spans(args.deep)
            flags |= SLEEP
        if args.steps and args.days_ago:
            flags |= MOVEMENT
        value = record(day_start, flags, args.steps, sleep, spans)
        watch.blobdb_insert(BlobDb.HEALTH, key(day_start), value)
        inf(
            f"{key(day_start).decode()}: {args.days_ago} days ago, flags 0x{flags:x}, "
            f"sleep {args.sleep}, deep {args.deep if sleep else 'none'}"
        )
