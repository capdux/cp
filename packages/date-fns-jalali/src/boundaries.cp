// Jalali calendar boundary, navigation, rounding, clamping, and comparison functions.
// Ported from date-fns-jalali@4.4.0-2 (startOf*.js, endOf*.js, lastDayOf*.js, next*.js,
// previous*.js, roundToNearest*.js, clamp.js, closestTo.js, closestIndexTo.js, min.js, max.js,
// compareAsc.js, compareDesc.js).

const std = @import("std");
import {
    DateTime,
    Interval,
    WeekOptions,
    RoundingMethod,
    NearestOptions,
    FullJalaliParts,
    millisecondsInDay,
    millisecondsInHour,
    millisecondsInMinute,
    millisecondsInSecond,
    isValid,
    invalidDate,
    toDate,
    now,
    fromJalaliWithOffset,
    fromEpochMsWithOffset,
    decomposeJalali,
    epochMsToJdn,
    epochMsToTimeParts,
    jdnAndTimeToEpochMs,
    jdnToWeekday,
    j2d,
    d2j,
    jalaaliMonthLength,
    resolveWeekStartsOn,
    resolveFirstWeekContainsDate,
    applyRounding,
    divFloor,
    divTrunc,
    modFloor,
    absI64,
} from "./core.cp";
import {
    getDay,
    getWeekYear,
    getISOWeekYear,
} from "./getters.cp";
import {
    addDays,
    subDays,
} from "./arithmetic.cp";

// ============================================================================
// startOf* Functions (Jalali Calendar)
// ============================================================================

/// Returns the start of the second for the given `DateTime` (milliseconds set to `0`).
pub fn startOfSecond(dt: DateTime): DateTime {
    if (!isValid(dt)) return invalidDate();
    const jdn = epochMsToJdn(dt.epoch_ms, dt.tz_offset_min);
    const t = epochMsToTimeParts(dt.epoch_ms, dt.tz_offset_min);
    const ms = jdnAndTimeToEpochMs(jdn, t.hours, t.minutes, t.seconds, 0, dt.tz_offset_min);
    return fromEpochMsWithOffset(ms, dt.tz_offset_min);
}

/// Returns the start of the minute for the given `DateTime` (seconds and milliseconds set to `0`).
pub fn startOfMinute(dt: DateTime): DateTime {
    if (!isValid(dt)) return invalidDate();
    const jdn = epochMsToJdn(dt.epoch_ms, dt.tz_offset_min);
    const t = epochMsToTimeParts(dt.epoch_ms, dt.tz_offset_min);
    const ms = jdnAndTimeToEpochMs(jdn, t.hours, t.minutes, 0, 0, dt.tz_offset_min);
    return fromEpochMsWithOffset(ms, dt.tz_offset_min);
}

/// Returns the start of the hour for the given `DateTime` (minutes, seconds, ms set to `0`).
pub fn startOfHour(dt: DateTime): DateTime {
    if (!isValid(dt)) return invalidDate();
    const jdn = epochMsToJdn(dt.epoch_ms, dt.tz_offset_min);
    const t = epochMsToTimeParts(dt.epoch_ms, dt.tz_offset_min);
    const ms = jdnAndTimeToEpochMs(jdn, t.hours, 0, 0, 0, dt.tz_offset_min);
    return fromEpochMsWithOffset(ms, dt.tz_offset_min);
}

/// Returns the start of the day (`00:00:00.000`) for the given `DateTime`.
pub fn startOfDay(dt: DateTime): DateTime {
    if (!isValid(dt)) return invalidDate();
    const jdn = epochMsToJdn(dt.epoch_ms, dt.tz_offset_min);
    const ms = jdnAndTimeToEpochMs(jdn, 0, 0, 0, 0, dt.tz_offset_min);
    return fromEpochMsWithOffset(ms, dt.tz_offset_min);
}

/// Returns the start of the week (`00:00:00.000` on `week_starts_on`, default Saturday in `fa-IR`).
pub fn startOfWeek(dt: DateTime, options: WeekOptions?): DateTime {
    if (!isValid(dt)) return invalidDate();
    const week_starts_on = resolveWeekStartsOn(options);
    const jdn = epochMsToJdn(dt.epoch_ms, dt.tz_offset_min);
    const day = jdnToWeekday(jdn);
    const diff = modFloor(@as(i64, day - week_starts_on), 7);
    const ms = jdnAndTimeToEpochMs(jdn - diff, 0, 0, 0, 0, dt.tz_offset_min);
    return fromEpochMsWithOffset(ms, dt.tz_offset_min);
}

/// Returns the start of the ISO week (`00:00:00.000` on Monday).
pub fn startOfISOWeek(dt: DateTime): DateTime {
    return startOfWeek(dt, WeekOptions{ .week_starts_on = 1 });
}

/// Returns the start of the Jalali month (`day = 1, 00:00:00.000`).
pub fn startOfMonth(dt: DateTime): DateTime {
    if (!isValid(dt)) return invalidDate();
    const p = decomposeJalali(dt);
    return fromJalaliWithOffset(p.year, p.month, 1, 0, 0, 0, 0, dt.tz_offset_min);
}

/// Returns the start of the Jalali quarter (Farvardin 1, Tir 1, Mehr 1, or Dey 1 at `00:00:00.000`).
pub fn startOfQuarter(dt: DateTime): DateTime {
    if (!isValid(dt)) return invalidDate();
    const p = decomposeJalali(dt);
    const quarter_start_month = @divTrunc(p.month, 3) * 3;
    return fromJalaliWithOffset(p.year, quarter_start_month, 1, 0, 0, 0, 0, dt.tz_offset_min);
}

/// Returns the start of the Jalali year (Farvardin 1, `00:00:00.000`).
pub fn startOfYear(dt: DateTime): DateTime {
    if (!isValid(dt)) return invalidDate();
    const p = decomposeJalali(dt);
    return fromJalaliWithOffset(p.year, 0, 1, 0, 0, 0, 0, dt.tz_offset_min);
}

/// Returns the start of the Jalali decade (e.g. `1403` -> `1400/01/01 00:00:00.000`).
pub fn startOfDecade(dt: DateTime): DateTime {
    if (!isValid(dt)) return invalidDate();
    const p = decomposeJalali(dt);
    const decade_year = @as(i32, @intCast(divFloor(@as(i64, p.year), 10) * 10));
    return fromJalaliWithOffset(decade_year, 0, 1, 0, 0, 0, 0, dt.tz_offset_min);
}

/// Returns the start of the local week-numbering year in the Jalali calendar.
pub fn startOfWeekYear(dt: DateTime, options: WeekOptions?): DateTime {
    if (!isValid(dt)) return invalidDate();
    const week_starts_on = resolveWeekStartsOn(options);
    const first_week_contains_date = resolveFirstWeekContainsDate(options);
    const wy = getWeekYear(dt, options) ?? return invalidDate();
    const first_jdn = j2d(wy, 1, first_week_contains_date);
    const diff = modFloor(@as(i64, jdnToWeekday(first_jdn) - week_starts_on), 7);
    const ms = jdnAndTimeToEpochMs(first_jdn - diff, 0, 0, 0, 0, dt.tz_offset_min);
    return fromEpochMsWithOffset(ms, dt.tz_offset_min);
}

/// Returns the start of the ISO week-numbering year in the Jalali calendar (Monday of the week containing Farvardin 4).
pub fn startOfISOWeekYear(dt: DateTime): DateTime {
    if (!isValid(dt)) return invalidDate();
    const iso_year = getISOWeekYear(dt) ?? return invalidDate();
    const fourth_jdn = j2d(iso_year, 1, 4);
    const diff = modFloor(@as(i64, jdnToWeekday(fourth_jdn) - 1), 7);
    const ms = jdnAndTimeToEpochMs(fourth_jdn - diff, 0, 0, 0, 0, dt.tz_offset_min);
    return fromEpochMsWithOffset(ms, dt.tz_offset_min);
}

/// Returns the start of today (`00:00:00.000` UTC).
pub fn startOfToday(): DateTime {
    return startOfDay(now());
}

/// Returns the start of tomorrow (`00:00:00.000` UTC).
pub fn startOfTomorrow(): DateTime {
    return startOfDay(addDays(now(), 1));
}

/// Returns the start of yesterday (`00:00:00.000` UTC).
pub fn startOfYesterday(): DateTime {
    return startOfDay(subDays(now(), 1));
}

// ============================================================================
// endOf* Functions (Jalali Calendar)
// ============================================================================

/// Returns the end of the second for the given `DateTime` (milliseconds set to `999`).
pub fn endOfSecond(dt: DateTime): DateTime {
    if (!isValid(dt)) return invalidDate();
    const jdn = epochMsToJdn(dt.epoch_ms, dt.tz_offset_min);
    const t = epochMsToTimeParts(dt.epoch_ms, dt.tz_offset_min);
    const ms = jdnAndTimeToEpochMs(jdn, t.hours, t.minutes, t.seconds, 999, dt.tz_offset_min);
    return fromEpochMsWithOffset(ms, dt.tz_offset_min);
}

/// Returns the end of the minute for the given `DateTime` (`ss = 59, ms = 999`).
pub fn endOfMinute(dt: DateTime): DateTime {
    if (!isValid(dt)) return invalidDate();
    const jdn = epochMsToJdn(dt.epoch_ms, dt.tz_offset_min);
    const t = epochMsToTimeParts(dt.epoch_ms, dt.tz_offset_min);
    const ms = jdnAndTimeToEpochMs(jdn, t.hours, t.minutes, 59, 999, dt.tz_offset_min);
    return fromEpochMsWithOffset(ms, dt.tz_offset_min);
}

/// Returns the end of the hour for the given `DateTime` (`mm = 59, ss = 59, ms = 999`).
pub fn endOfHour(dt: DateTime): DateTime {
    if (!isValid(dt)) return invalidDate();
    const jdn = epochMsToJdn(dt.epoch_ms, dt.tz_offset_min);
    const t = epochMsToTimeParts(dt.epoch_ms, dt.tz_offset_min);
    const ms = jdnAndTimeToEpochMs(jdn, t.hours, 59, 59, 999, dt.tz_offset_min);
    return fromEpochMsWithOffset(ms, dt.tz_offset_min);
}

/// Returns the end of the day (`23:59:59.999`) for the given `DateTime`.
pub fn endOfDay(dt: DateTime): DateTime {
    if (!isValid(dt)) return invalidDate();
    const jdn = epochMsToJdn(dt.epoch_ms, dt.tz_offset_min);
    const ms = jdnAndTimeToEpochMs(jdn, 23, 59, 59, 999, dt.tz_offset_min);
    return fromEpochMsWithOffset(ms, dt.tz_offset_min);
}

/// Returns the end of the week (`23:59:59.999` on the last day of the week).
pub fn endOfWeek(dt: DateTime, options: WeekOptions?): DateTime {
    if (!isValid(dt)) return invalidDate();
    const week_starts_on = resolveWeekStartsOn(options);
    const jdn = epochMsToJdn(dt.epoch_ms, dt.tz_offset_min);
    const day = jdnToWeekday(jdn);
    const diff = modFloor(@as(i64, day - week_starts_on), 7);
    const end_jdn = jdn - diff + 6;
    const ms = jdnAndTimeToEpochMs(end_jdn, 23, 59, 59, 999, dt.tz_offset_min);
    return fromEpochMsWithOffset(ms, dt.tz_offset_min);
}

/// Returns the end of the ISO week (`23:59:59.999` on Sunday).
pub fn endOfISOWeek(dt: DateTime): DateTime {
    return endOfWeek(dt, WeekOptions{ .week_starts_on = 1 });
}

/// Returns the end of the Jalali month (`last_day 23:59:59.999`).
/// Correctly handles 31-day months (1..6), 30-day months (7..11), and 29/30-day Esfand (12).
pub fn endOfMonth(dt: DateTime): DateTime {
    if (!isValid(dt)) return invalidDate();
    const p = decomposeJalali(dt);
    const last_day = jalaaliMonthLength(p.year, p.month + 1);
    return fromJalaliWithOffset(p.year, p.month, last_day, 23, 59, 59, 999, dt.tz_offset_min);
}

/// Returns the end of the Jalali quarter (`23:59:59.999` on the last day of the quarter).
pub fn endOfQuarter(dt: DateTime): DateTime {
    if (!isValid(dt)) return invalidDate();
    const p = decomposeJalali(dt);
    const quarter_end_month = @divTrunc(p.month, 3) * 3 + 2;
    const last_day = jalaaliMonthLength(p.year, quarter_end_month + 1);
    return fromJalaliWithOffset(p.year, quarter_end_month, last_day, 23, 59, 59, 999, dt.tz_offset_min);
}

/// Returns the end of the Jalali year (`Esfand 29/30 23:59:59.999`).
pub fn endOfYear(dt: DateTime): DateTime {
    if (!isValid(dt)) return invalidDate();
    const p = decomposeJalali(dt);
    const last_day = jalaaliMonthLength(p.year, 12);
    return fromJalaliWithOffset(p.year, 11, last_day, 23, 59, 59, 999, dt.tz_offset_min);
}

/// Returns the end of the Jalali decade (e.g. `1403` -> `1409/12/29 23:59:59.999`).
pub fn endOfDecade(dt: DateTime): DateTime {
    if (!isValid(dt)) return invalidDate();
    const p = decomposeJalali(dt);
    const decade_end_year = @as(i32, @intCast(divFloor(@as(i64, p.year), 10) * 10 + 9));
    const last_day = jalaaliMonthLength(decade_end_year, 12);
    return fromJalaliWithOffset(decade_end_year, 11, last_day, 23, 59, 59, 999, dt.tz_offset_min);
}

/// Returns the end of the local week-numbering year in the Jalali calendar.
pub fn endOfWeekYear(dt: DateTime, options: WeekOptions?): DateTime {
    if (!isValid(dt)) return invalidDate();
    const week_starts_on = resolveWeekStartsOn(options);
    const first_week_contains_date = resolveFirstWeekContainsDate(options);
    const wy = getWeekYear(dt, options) ?? return invalidDate();
    const next_first = j2d(wy + 1, 1, first_week_contains_date);
    const next_start = next_first - modFloor(@as(i64, jdnToWeekday(next_first) - week_starts_on), 7);
    const ms = jdnAndTimeToEpochMs(next_start - 1, 23, 59, 59, 999, dt.tz_offset_min);
    return fromEpochMsWithOffset(ms, dt.tz_offset_min);
}

/// Returns the end of the ISO week-numbering year in the Jalali calendar.
pub fn endOfISOWeekYear(dt: DateTime): DateTime {
    if (!isValid(dt)) return invalidDate();
    const iso_year = getISOWeekYear(dt) ?? return invalidDate();
    const next_fourth = j2d(iso_year + 1, 1, 4);
    const next_start = next_fourth - modFloor(@as(i64, jdnToWeekday(next_fourth) - 1), 7);
    const ms = jdnAndTimeToEpochMs(next_start - 1, 23, 59, 59, 999, dt.tz_offset_min);
    return fromEpochMsWithOffset(ms, dt.tz_offset_min);
}

/// Returns the end of today (`23:59:59.999` UTC).
pub fn endOfToday(): DateTime {
    return endOfDay(now());
}

/// Returns the end of tomorrow (`23:59:59.999` UTC).
pub fn endOfTomorrow(): DateTime {
    return endOfDay(addDays(now(), 1));
}

/// Returns the end of yesterday (`23:59:59.999` UTC).
pub fn endOfYesterday(): DateTime {
    return endOfDay(subDays(now(), 1));
}

// ============================================================================
// lastDayOf* Functions (return midnight 00:00:00.000 of the last day)
// ============================================================================

/// Returns the last day of the week at `00:00:00.000`.
pub fn lastDayOfWeek(dt: DateTime, options: WeekOptions?): DateTime {
    if (!isValid(dt)) return invalidDate();
    return startOfDay(endOfWeek(dt, options));
}

/// Returns the last day of the ISO week (Sunday at `00:00:00.000`).
pub fn lastDayOfISOWeek(dt: DateTime): DateTime {
    if (!isValid(dt)) return invalidDate();
    return startOfDay(endOfISOWeek(dt));
}

/// Returns the last day of the Jalali month at `00:00:00.000`.
pub fn lastDayOfMonth(dt: DateTime): DateTime {
    if (!isValid(dt)) return invalidDate();
    const p = decomposeJalali(dt);
    const last_day = jalaaliMonthLength(p.year, p.month + 1);
    return fromJalaliWithOffset(p.year, p.month, last_day, 0, 0, 0, 0, dt.tz_offset_min);
}

/// Returns the last day of the Jalali quarter at `00:00:00.000`.
pub fn lastDayOfQuarter(dt: DateTime): DateTime {
    if (!isValid(dt)) return invalidDate();
    const p = decomposeJalali(dt);
    const quarter_end_month = @divTrunc(p.month, 3) * 3 + 2;
    const last_day = jalaaliMonthLength(p.year, quarter_end_month + 1);
    return fromJalaliWithOffset(p.year, quarter_end_month, last_day, 0, 0, 0, 0, dt.tz_offset_min);
}

/// Returns the last day of the Jalali year (`Esfand 29/30 00:00:00.000`).
pub fn lastDayOfYear(dt: DateTime): DateTime {
    if (!isValid(dt)) return invalidDate();
    const p = decomposeJalali(dt);
    const last_day = jalaaliMonthLength(p.year, 12);
    return fromJalaliWithOffset(p.year, 11, last_day, 0, 0, 0, 0, dt.tz_offset_min);
}

/// Returns the last day of the Jalali decade at `00:00:00.000`.
pub fn lastDayOfDecade(dt: DateTime): DateTime {
    if (!isValid(dt)) return invalidDate();
    const p = decomposeJalali(dt);
    const decade_end_year = @as(i32, @intCast(divFloor(@as(i64, p.year), 10) * 10 + 9));
    const last_day = jalaaliMonthLength(decade_end_year, 12);
    return fromJalaliWithOffset(decade_end_year, 11, last_day, 0, 0, 0, 0, dt.tz_offset_min);
}

/// Returns the last day of the ISO week-numbering year at `00:00:00.000`.
pub fn lastDayOfISOWeekYear(dt: DateTime): DateTime {
    if (!isValid(dt)) return invalidDate();
    return startOfDay(endOfISOWeekYear(dt));
}

// ============================================================================
// next* and previous* Weekday Navigation
// ============================================================================

/// Returns the next occurrence of weekday `target_day` (`0` = Sunday .. `6` = Saturday) strictly after `dt`.
/// If `dt` is already on `target_day`, advances by 7 days.
pub fn nextDay(dt: DateTime, target_day: i32): DateTime {
    if (!isValid(dt)) return invalidDate();
    const current_day = getDay(dt) ?? return invalidDate();
    const normalized_target = @as(i32, @intCast(modFloor(@as(i64, target_day), 7)));
    let delta = normalized_target - current_day;
    if (delta <= 0) delta += 7;
    return addDays(dt, @as(i64, delta));
}

/// Returns the next Sunday strictly after `dt`.
pub fn nextSunday(dt: DateTime): DateTime {
    return nextDay(dt, 0);
}

/// Returns the next Monday strictly after `dt`.
pub fn nextMonday(dt: DateTime): DateTime {
    return nextDay(dt, 1);
}

/// Returns the next Tuesday strictly after `dt`.
pub fn nextTuesday(dt: DateTime): DateTime {
    return nextDay(dt, 2);
}

/// Returns the next Wednesday strictly after `dt`.
pub fn nextWednesday(dt: DateTime): DateTime {
    return nextDay(dt, 3);
}

/// Returns the next Thursday strictly after `dt`.
pub fn nextThursday(dt: DateTime): DateTime {
    return nextDay(dt, 4);
}

/// Returns the next Friday strictly after `dt`.
pub fn nextFriday(dt: DateTime): DateTime {
    return nextDay(dt, 5);
}

/// Returns the next Saturday strictly after `dt`.
pub fn nextSaturday(dt: DateTime): DateTime {
    return nextDay(dt, 6);
}

/// Returns the previous occurrence of weekday `target_day` (`0` = Sunday .. `6` = Saturday) strictly before `dt`.
/// If `dt` is already on `target_day`, moves back by 7 days.
pub fn previousDay(dt: DateTime, target_day: i32): DateTime {
    if (!isValid(dt)) return invalidDate();
    const current_day = getDay(dt) ?? return invalidDate();
    const normalized_target = @as(i32, @intCast(modFloor(@as(i64, target_day), 7)));
    let delta = current_day - normalized_target;
    if (delta <= 0) delta += 7;
    return subDays(dt, @as(i64, delta));
}

/// Returns the previous Sunday strictly before `dt`.
pub fn previousSunday(dt: DateTime): DateTime {
    return previousDay(dt, 0);
}

/// Returns the previous Monday strictly before `dt`.
pub fn previousMonday(dt: DateTime): DateTime {
    return previousDay(dt, 1);
}

/// Returns the previous Tuesday strictly before `dt`.
pub fn previousTuesday(dt: DateTime): DateTime {
    return previousDay(dt, 2);
}

/// Returns the previous Wednesday strictly before `dt`.
pub fn previousWednesday(dt: DateTime): DateTime {
    return previousDay(dt, 3);
}

/// Returns the previous Thursday strictly before `dt`.
pub fn previousThursday(dt: DateTime): DateTime {
    return previousDay(dt, 4);
}

/// Returns the previous Friday strictly before `dt`.
pub fn previousFriday(dt: DateTime): DateTime {
    return previousDay(dt, 5);
}

/// Returns the previous Saturday strictly before `dt`.
pub fn previousSaturday(dt: DateTime): DateTime {
    return previousDay(dt, 6);
}

// ============================================================================
// Rounding, Clamping, Closest, Min, Max, Compare
// ============================================================================

/// Rounds `dt` to the nearest multiple of `nearest_to` minutes (default `1`, range `1..30`).
/// Matches `date-fns-jalali/roundToNearestMinutes.js`.
pub fn roundToNearestMinutes(dt: DateTime, options: NearestOptions?): DateTime {
    if (!isValid(dt)) return invalidDate();
    let nearest_to: i64 = 1;
    let method: RoundingMethod = RoundingMethod.Round;
    if (o := options) {
        nearest_to = o.nearest_to;
        method = o.rounding_method;
    }
    if (nearest_to < 1 || nearest_to > 30) return invalidDate();

    const t = epochMsToTimeParts(dt.epoch_ms, dt.tz_offset_min);
    const jdn = epochMsToJdn(dt.epoch_ms, dt.tz_offset_min);

    const seconds_frac = @as(f64, @floatFromInt(t.seconds)) / 60.0 +
        @as(f64, @floatFromInt(t.milliseconds)) / 60000.0;
    const total_minutes = @as(f64, @floatFromInt(t.minutes)) + seconds_frac;
    const step = @as(f64, @floatFromInt(nearest_to));
    const rounded_minutes = applyRounding(total_minutes / step, method) * nearest_to;

    const ms = jdnAndTimeToEpochMs(jdn, t.hours, rounded_minutes, 0, 0, dt.tz_offset_min);
    return fromEpochMsWithOffset(ms, dt.tz_offset_min);
}

/// Rounds `dt` to the nearest multiple of `nearest_to` hours (default `1`, range `1..12`).
/// Matches `date-fns-jalali/roundToNearestHours.js`.
pub fn roundToNearestHours(dt: DateTime, options: NearestOptions?): DateTime {
    if (!isValid(dt)) return invalidDate();
    let nearest_to: i64 = 1;
    let method: RoundingMethod = RoundingMethod.Round;
    if (o := options) {
        nearest_to = o.nearest_to;
        method = o.rounding_method;
    }
    if (nearest_to < 1 || nearest_to > 12) return invalidDate();

    const t = epochMsToTimeParts(dt.epoch_ms, dt.tz_offset_min);
    const jdn = epochMsToJdn(dt.epoch_ms, dt.tz_offset_min);

    const mins_frac = @as(f64, @floatFromInt(t.minutes)) / 60.0 +
        @as(f64, @floatFromInt(t.seconds)) / 3600.0 +
        @as(f64, @floatFromInt(t.milliseconds)) / 3600000.0;
    const total_hours = @as(f64, @floatFromInt(t.hours)) + mins_frac;
    const step = @as(f64, @floatFromInt(nearest_to));
    const rounded_hours = applyRounding(total_hours / step, method) * nearest_to;

    const ms = jdnAndTimeToEpochMs(jdn, rounded_hours, 0, 0, 0, dt.tz_offset_min);
    return fromEpochMsWithOffset(ms, dt.tz_offset_min);
}

/// Clamps `dt` within the inclusive bounds of `interval` (`[interval.start, interval.end]`).
/// Matches `date-fns-jalali/clamp.js`.
pub fn clamp(dt: DateTime, interval: Interval): DateTime {
    if (!isValid(dt) || !isValid(interval.start) || !isValid(interval.end)) {
        return invalidDate();
    }
    if (dt.epoch_ms < interval.start.epoch_ms) {
        return toDate(interval.start);
    }
    if (dt.epoch_ms > interval.end.epoch_ms) {
        return toDate(interval.end);
    }
    return toDate(dt);
}

/// Compares two `DateTime` values in ascending chronological order.
/// Returns `-1` if `left < right`, `1` if `left > right`, `0` if equal, or `null` if either is invalid.
pub fn compareAsc(left: DateTime, right: DateTime): i32? {
    if (!isValid(left) || !isValid(right)) return null;
    if (left.epoch_ms < right.epoch_ms) return -1;
    if (left.epoch_ms > right.epoch_ms) return 1;
    return 0;
}

/// Compares two `DateTime` values in descending chronological order.
/// Returns `1` if `left < right`, `-1` if `left > right`, `0` if equal, or `null` if either is invalid.
pub fn compareDesc(left: DateTime, right: DateTime): i32? {
    if (!isValid(left) || !isValid(right)) return null;
    if (left.epoch_ms < right.epoch_ms) return 1;
    if (left.epoch_ms > right.epoch_ms) return -1;
    return 0;
}

/// Returns the earliest `DateTime` from a slice of dates, or an invalid `DateTime` if empty or any element is invalid.
/// Matches `date-fns-jalali/min.js`.
pub fn min(dates: []const DateTime): DateTime {
    if (dates.len == 0) return invalidDate();
    let best = dates[0];
    if (!isValid(best)) return invalidDate();
    let i: usize = 1;
    while (i < dates.len) : (i += 1) {
        if (!isValid(dates[i])) return invalidDate();
        if (dates[i].epoch_ms < best.epoch_ms) {
            best = dates[i];
        }
    }
    return toDate(best);
}

/// Returns the latest `DateTime` from a slice of dates, or an invalid `DateTime` if empty or any element is invalid.
/// Matches `date-fns-jalali/max.js`.
pub fn max(dates: []const DateTime): DateTime {
    if (dates.len == 0) return invalidDate();
    let best = dates[0];
    if (!isValid(best)) return invalidDate();
    let i: usize = 1;
    while (i < dates.len) : (i += 1) {
        if (!isValid(dates[i])) return invalidDate();
        if (dates[i].epoch_ms > best.epoch_ms) {
            best = dates[i];
        }
    }
    return toDate(best);
}

/// Returns the index of the `DateTime` in `dates` that is closest to `target`, or `null` if `dates` is empty or `target` is invalid.
/// Matches `date-fns-jalali/closestIndexTo.js`.
pub fn closestIndexTo(target: DateTime, dates: []const DateTime): usize? {
    if (!isValid(target) || dates.len == 0) return null;
    let best_idx: usize? = null;
    let min_dist: i64 = 0;
    let i: usize = 0;
    while (i < dates.len) : (i += 1) {
        if (!isValid(dates[i])) return null;
        const dist = absI64(target.epoch_ms - dates[i].epoch_ms);
        if (best_idx == null || dist < min_dist) {
            best_idx = i;
            min_dist = dist;
        }
    }
    return best_idx;
}

/// Returns the `DateTime` from `dates` that is closest to `target`, or `null` if `dates` is empty or invalid.
/// Matches `date-fns-jalali/closestTo.js`.
pub fn closestTo(target: DateTime, dates: []const DateTime): DateTime? {
    const idx = closestIndexTo(target, dates) ?? return null;
    return toDate(dates[idx]);
}
