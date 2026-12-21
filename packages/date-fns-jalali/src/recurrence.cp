// Jalali calendar recurrence engine, interval set algebra, and date collection utilities.

const std = @import("std");
import {
    DateTime,
    Interval,
    Duration,
    WeekOptions,
    DateFnsError,
    millisecondsInDay,
    isValid,
    invalidDate,
    toDate,
    fromJalaliWithOffset,
    decomposeJalali,
    jalaaliMonthLength,
    minI64,
    maxI64,
    minI32,
} from "./core.cp";
import {
    getYear,
    getMonth,
    getDate,
    getDay,
} from "./getters.cp";
import {
    addDays,
    addWeeks,
    addMonths,
    addQuarters,
    addYears,
    subDays,
} from "./arithmetic.cp";
import {
    startOfDay,
    endOfDay,
    startOfMonth,
    endOfMonth,
    compareAsc,
} from "./boundaries.cp";
import {
    isWeekend,
    isIranianWeekend,
    isIranianExtendedWeekend,
    isWithinInterval,
    areIntervalsOverlapping,
} from "./predicates.cp";

// ============================================================================
// Recurrence Rule & Frequency Types
// ============================================================================

/// Frequency for Jalali calendar recurrence rules.
pub enum RecurrenceFrequency {
    Daily,
    Weekly,
    Monthly,
    Quarterly,
    Yearly,
}

/// Bitmask constants for `by_weekday_mask` (bit `d` = `1 << d` where `0` = Sun .. `6` = Sat).
pub const WEEKDAY_SUN: u8 = 1 << 0;
pub const WEEKDAY_MON: u8 = 1 << 1;
pub const WEEKDAY_TUE: u8 = 1 << 2;
pub const WEEKDAY_WED: u8 = 1 << 3;
pub const WEEKDAY_THU: u8 = 1 << 4;
pub const WEEKDAY_FRI: u8 = 1 << 5;
pub const WEEKDAY_SAT: u8 = 1 << 6;
pub const WEEKDAY_ALL: u8 = 0x7F;
pub const WEEKDAY_MON_FRI: u8 = WEEKDAY_MON | WEEKDAY_TUE | WEEKDAY_WED | WEEKDAY_THU | WEEKDAY_FRI;
pub const WEEKDAY_IRAN_WORK: u8 = WEEKDAY_SAT | WEEKDAY_SUN | WEEKDAY_MON | WEEKDAY_TUE | WEEKDAY_WED;

/// Declarative Jalali calendar recurrence rule (RFC 5545 RRULE-inspired, native to Jalali months).
pub struct RecurrenceRule {
    pub frequency: RecurrenceFrequency = RecurrenceFrequency.Daily,
    pub interval: i64 = 1,
    pub count: usize? = null,
    pub until: DateTime? = null,
    pub by_weekday_mask: u8 = WEEKDAY_ALL,
    pub by_month_day: i32? = null, // 1..31, or -1 for last day of Jalali month
    pub by_month: i32? = null,     // 1..12 (1 = Farvardin .. 12 = Esfand)
    pub skip_weekends: bool = false,
    pub skip_iranian_weekends: bool = false,
    pub max_iterations: usize = 10_000,
}

/// Returns `true` if `dt` satisfies the weekday, month, month-day, and weekend filters of `rule`.
pub fn matchesRuleFilters(rule: RecurrenceRule, dt: DateTime): bool {
    if (!isValid(dt)) return false;
    const p = decomposeJalali(dt);
    const bit: u8 = @as(u8, 1) << @as(u3, @intCast(p.weekday));
    if ((rule.by_weekday_mask & bit) == 0) return false;
    if (rule.skip_weekends && isWeekend(dt)) return false;
    if (rule.skip_iranian_weekends && isIranianExtendedWeekend(dt)) return false;

    if (m := rule.by_month) {
        if (p.month + 1 != m) return false;
    }
    if (md := rule.by_month_day) {
        const last_d = jalaaliMonthLength(p.year, p.month + 1);
        const target_d = if (md < 0) last_d + md + 1 else minI32(md, last_d);
        if (p.day != target_d) return false;
    }
    return true;
}

/// Generates recurring Jalali `DateTime` occurrences starting from `start` according to `rule`.
/// Stops when `rule.count` is reached, `rule.until` is exceeded, or `rule.max_iterations` is hit.
pub fn generateOccurrences(
    allocator: std.mem.Allocator,
    rule: RecurrenceRule,
    start: DateTime,
): ([]DateTime)! {
    if (!isValid(start)) return error.InvalidDate;
    if (rule.interval <= 0) return error.InvalidStep;

    let out = std.ArrayList(DateTime).empty;
    errdefer out.deinit(allocator);

    const limit_count = rule.count ?? rule.max_iterations;
    let cursor = toDate(start);
    let iter: usize = 0;

    while (iter < rule.max_iterations && out.items.len < limit_count) : (iter += 1) {
        if (u := rule.until) {
            if (isValid(u) && cursor.epoch_ms > u.epoch_ms) break;
        }

        if (rule.frequency == RecurrenceFrequency.Monthly && rule.by_month_day != null) {
            const p = decomposeJalali(cursor);
            const md = rule.by_month_day ?? p.day;
            const last_d = jalaaliMonthLength(p.year, p.month + 1);
            const target_d = if (md < 0) last_d + md + 1 else minI32(md, last_d);
            const candidate = fromJalaliWithOffset(
                p.year,
                p.month,
                target_d,
                p.hours,
                p.minutes,
                p.seconds,
                p.milliseconds,
                cursor.tz_offset_min,
            );
            if (candidate.epoch_ms >= start.epoch_ms && matchesRuleFilters(rule, candidate)) {
                if (u := rule.until) {
                    if (isValid(u) && candidate.epoch_ms > u.epoch_ms) break;
                }
                try out.append(allocator, candidate);
            }
        } else if (matchesRuleFilters(rule, cursor)) {
            try out.append(allocator, cursor);
        }

        cursor = switch (rule.frequency) {
            RecurrenceFrequency.Daily => addDays(cursor, rule.interval),
            RecurrenceFrequency.Weekly => addWeeks(cursor, rule.interval),
            RecurrenceFrequency.Monthly => addMonths(cursor, rule.interval),
            RecurrenceFrequency.Quarterly => addQuarters(cursor, rule.interval),
            RecurrenceFrequency.Yearly => addYears(cursor, rule.interval),
        };
        if (!isValid(cursor)) break;
    }

    return try out.toOwnedSlice(allocator);
}

/// Finds the first occurrence of `rule` starting from `start` that is strictly after `after`.
pub fn nextOccurrence(rule: RecurrenceRule, start: DateTime, after: DateTime): DateTime? {
    if (!isValid(start) || !isValid(after)) return null;
    if (rule.interval <= 0) return null;

    let cursor = toDate(start);
    let iter: usize = 0;
    while (iter < rule.max_iterations) : (iter += 1) {
        if (u := rule.until) {
            if (isValid(u) && cursor.epoch_ms > u.epoch_ms) return null;
        }
        if (cursor.epoch_ms > after.epoch_ms && matchesRuleFilters(rule, cursor)) {
            return cursor;
        }
        cursor = switch (rule.frequency) {
            RecurrenceFrequency.Daily => addDays(cursor, rule.interval),
            RecurrenceFrequency.Weekly => addWeeks(cursor, rule.interval),
            RecurrenceFrequency.Monthly => addMonths(cursor, rule.interval),
            RecurrenceFrequency.Quarterly => addQuarters(cursor, rule.interval),
            RecurrenceFrequency.Yearly => addYears(cursor, rule.interval),
        };
        if (!isValid(cursor)) return null;
    }
    return null;
}

// ============================================================================
// Interval Set Algebra (Intersection, Union/Merge, Subtraction, Gaps, Splitting)
// ============================================================================

/// Returns the intersection of two intervals, or `null` if they do not overlap (or are invalid).
pub fn intersectIntervals(a: Interval, b: Interval): Interval? {
    if (!isValid(a.start) || !isValid(a.end) || !isValid(b.start) || !isValid(b.end)) return null;
    const a_lo = minI64(a.start.epoch_ms, a.end.epoch_ms);
    const a_hi = maxI64(a.start.epoch_ms, a.end.epoch_ms);
    const b_lo = minI64(b.start.epoch_ms, b.end.epoch_ms);
    const b_hi = maxI64(b.start.epoch_ms, b.end.epoch_ms);

    const lo = maxI64(a_lo, b_lo);
    const hi = minI64(a_hi, b_hi);
    if (lo > hi) return null;

    return Interval{
        .start = DateTime{ .epoch_ms = lo, .valid = true, .tz_offset_min = a.start.tz_offset_min },
        .end = DateTime{ .epoch_ms = hi, .valid = true, .tz_offset_min = a.end.tz_offset_min },
    };
}

/// Returns the gap `Interval` strictly between two non-overlapping intervals, or `null` if they overlap/touch.
pub fn intervalGap(a: Interval, b: Interval): Interval? {
    if (!isValid(a.start) || !isValid(a.end) || !isValid(b.start) || !isValid(b.end)) return null;
    const a_lo = minI64(a.start.epoch_ms, a.end.epoch_ms);
    const a_hi = maxI64(a.start.epoch_ms, a.end.epoch_ms);
    const b_lo = minI64(b.start.epoch_ms, b.end.epoch_ms);
    const b_hi = maxI64(b.start.epoch_ms, b.end.epoch_ms);

    if (a_hi < b_lo) {
        return Interval{
            .start = DateTime{ .epoch_ms = a_hi, .valid = true, .tz_offset_min = a.end.tz_offset_min },
            .end = DateTime{ .epoch_ms = b_lo, .valid = true, .tz_offset_min = b.start.tz_offset_min },
        };
    }
    if (b_hi < a_lo) {
        return Interval{
            .start = DateTime{ .epoch_ms = b_hi, .valid = true, .tz_offset_min = b.end.tz_offset_min },
            .end = DateTime{ .epoch_ms = a_lo, .valid = true, .tz_offset_min = a.start.tz_offset_min },
        };
    }
    return null;
}

/// Sorts and merges overlapping or touching intervals into a minimal disjoint set.
pub fn mergeOverlappingIntervals(
    allocator: std.mem.Allocator,
    intervals: []const Interval,
): ([]Interval)! {
    if (intervals.len == 0) return try unsafe { allocator.alloc(Interval, 0) };

    let sorted = try unsafe { allocator.alloc(Interval, intervals.len) };
    defer { unsafe { allocator.free(sorted); } }

    let valid_count: usize = 0;
    let i: usize = 0;
    while (i < intervals.len) : (i += 1) {
        const iv = intervals[i];
        if (!isValid(iv.start) || !isValid(iv.end)) continue;
        const lo = if (iv.start.epoch_ms <= iv.end.epoch_ms) iv.start else iv.end;
        const hi = if (iv.start.epoch_ms <= iv.end.epoch_ms) iv.end else iv.start;
        sorted[valid_count] = Interval{ .start = lo, .end = hi };
        valid_count += 1;
    }

    // Insertion sort by start.epoch_ms
    let j: usize = 1;
    while (j < valid_count) : (j += 1) {
        const key = sorted[j];
        let k = j;
        while (k > 0 && sorted[k - 1].start.epoch_ms > key.start.epoch_ms) : (k -= 1) {
            sorted[k] = sorted[k - 1];
        }
        sorted[k] = key;
    }

    let out = std.ArrayList(Interval).empty;
    errdefer out.deinit(allocator);

    let idx: usize = 0;
    while (idx < valid_count) : (idx += 1) {
        const cur = sorted[idx];
        if (out.items.len == 0) {
            try out.append(allocator, cur);
        } else {
            const last_idx = out.items.len - 1;
            if (cur.start.epoch_ms <= out.items[last_idx].end.epoch_ms) {
                if (cur.end.epoch_ms > out.items[last_idx].end.epoch_ms) {
                    out.items[last_idx].end = cur.end;
                }
            } else {
                try out.append(allocator, cur);
            }
        }
    }

    return try out.toOwnedSlice(allocator);
}

/// Subtracts interval `cut` from interval `base`, returning 0, 1, or 2 remaining intervals.
pub fn subtractInterval(
    allocator: std.mem.Allocator,
    base: Interval,
    cut: Interval,
): ([]Interval)! {
    let out = std.ArrayList(Interval).empty;
    errdefer out.deinit(allocator);

    if (!isValid(base.start) || !isValid(base.end)) return try out.toOwnedSlice(allocator);
    const b_lo = minI64(base.start.epoch_ms, base.end.epoch_ms);
    const b_hi = maxI64(base.start.epoch_ms, base.end.epoch_ms);
    const tz = base.start.tz_offset_min;

    if (!isValid(cut.start) || !isValid(cut.end)) {
        try out.append(allocator, Interval{
            .start = DateTime{ .epoch_ms = b_lo, .valid = true, .tz_offset_min = tz },
            .end = DateTime{ .epoch_ms = b_hi, .valid = true, .tz_offset_min = tz },
        });
        return try out.toOwnedSlice(allocator);
    }

    const c_lo = minI64(cut.start.epoch_ms, cut.end.epoch_ms);
    const c_hi = maxI64(cut.start.epoch_ms, cut.end.epoch_ms);

    // No overlap
    if (c_hi <= b_lo || c_lo >= b_hi) {
        try out.append(allocator, Interval{
            .start = DateTime{ .epoch_ms = b_lo, .valid = true, .tz_offset_min = tz },
            .end = DateTime{ .epoch_ms = b_hi, .valid = true, .tz_offset_min = tz },
        });
        return try out.toOwnedSlice(allocator);
    }

    if (c_lo > b_lo) {
        try out.append(allocator, Interval{
            .start = DateTime{ .epoch_ms = b_lo, .valid = true, .tz_offset_min = tz },
            .end = DateTime{ .epoch_ms = c_lo, .valid = true, .tz_offset_min = tz },
        });
    }
    if (c_hi < b_hi) {
        try out.append(allocator, Interval{
            .start = DateTime{ .epoch_ms = c_hi, .valid = true, .tz_offset_min = tz },
            .end = DateTime{ .epoch_ms = b_hi, .valid = true, .tz_offset_min = tz },
        });
    }
    return try out.toOwnedSlice(allocator);
}

/// Splits an `Interval` into consecutive Jalali month-aligned sub-intervals.
pub fn splitIntervalByJalaliMonths(
    allocator: std.mem.Allocator,
    iv: Interval,
): ([]Interval)! {
    if (!isValid(iv.start) || !isValid(iv.end)) return error.InvalidDate;
    let out = std.ArrayList(Interval).empty;
    errdefer out.deinit(allocator);

    const lo = if (iv.start.epoch_ms <= iv.end.epoch_ms) iv.start else iv.end;
    const hi = if (iv.start.epoch_ms <= iv.end.epoch_ms) iv.end else iv.start;

    let cursor = toDate(lo);
    while (cursor.epoch_ms <= hi.epoch_ms) {
        const m_end = endOfMonth(cursor);
        const seg_end = if (m_end.epoch_ms < hi.epoch_ms) m_end else hi;
        try out.append(allocator, Interval{ .start = cursor, .end = seg_end });
        if (seg_end.epoch_ms >= hi.epoch_ms) break;
        cursor = startOfMonth(addMonths(cursor, 1));
    }

    return try out.toOwnedSlice(allocator);
}

/// Computes the total combined milliseconds across a slice of intervals (merging overlaps first).
pub fn totalDurationMsOfIntervals(
    allocator: std.mem.Allocator,
    intervals: []const Interval,
): i64! {
    const merged = try mergeOverlappingIntervals(allocator, intervals);
    defer { unsafe { allocator.free(merged); } }

    let total: i64 = 0;
    let i: usize = 0;
    while (i < merged.len) : (i += 1) {
        total += merged[i].end.epoch_ms - merged[i].start.epoch_ms;
    }
    return total;
}

// ============================================================================
// Date Collection Sorting, Deduplication & Filtering
// ============================================================================

/// Returns a newly allocated slice of valid dates sorted in ascending chronological order.
pub fn sortDatesAsc(allocator: std.mem.Allocator, dates: []const DateTime): ([]DateTime)! {
    let out = std.ArrayList(DateTime).empty;
    errdefer out.deinit(allocator);

    let i: usize = 0;
    while (i < dates.len) : (i += 1) {
        if (isValid(dates[i])) {
            try out.append(allocator, dates[i]);
        }
    }

    let j: usize = 1;
    while (j < out.items.len) : (j += 1) {
        const key = out.items[j];
        let k = j;
        while (k > 0 && out.items[k - 1].epoch_ms > key.epoch_ms) : (k -= 1) {
            out.items[k] = out.items[k - 1];
        }
        out.items[k] = key;
    }

    return try out.toOwnedSlice(allocator);
}

/// Returns a newly allocated slice of valid dates sorted in descending chronological order.
pub fn sortDatesDesc(allocator: std.mem.Allocator, dates: []const DateTime): ([]DateTime)! {
    let asc = try sortDatesAsc(allocator, dates);
    let lo: usize = 0;
    let hi: usize = asc.len;
    while (lo + 1 < hi) {
        hi -= 1;
        const tmp = asc[lo];
        asc[lo] = asc[hi];
        asc[hi] = tmp;
        lo += 1;
    }
    return asc;
}

/// Returns a newly allocated sorted slice with duplicate instants removed.
pub fn deduplicateDates(allocator: std.mem.Allocator, dates: []const DateTime): ([]DateTime)! {
    const sorted = try sortDatesAsc(allocator, dates);
    defer { unsafe { allocator.free(sorted); } }

    let out = std.ArrayList(DateTime).empty;
    errdefer out.deinit(allocator);

    let i: usize = 0;
    while (i < sorted.len) : (i += 1) {
        if (out.items.len == 0 || out.items[out.items.len - 1].epoch_ms != sorted[i].epoch_ms) {
            try out.append(allocator, sorted[i]);
        }
    }
    return try out.toOwnedSlice(allocator);
}

/// Filters `dates` to those falling within `iv` (inclusive).
pub fn filterDatesInInterval(
    allocator: std.mem.Allocator,
    dates: []const DateTime,
    iv: Interval,
): ([]DateTime)! {
    let out = std.ArrayList(DateTime).empty;
    errdefer out.deinit(allocator);

    let i: usize = 0;
    while (i < dates.len) : (i += 1) {
        if (isWithinInterval(dates[i], iv)) {
            try out.append(allocator, dates[i]);
        }
    }
    return try out.toOwnedSlice(allocator);
}
