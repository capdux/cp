// Jalali calendar predicate functions (all `is*` and `areIntervalsOverlapping` APIs).
// Ported from date-fns-jalali@4.4.0-2 (is*.js, areIntervalsOverlapping.js).

const std = @import("std");
import {
    DateTime,
    Interval,
    WeekOptions,
    OverlapOptions,
    isValid,
    now,
    decomposeJalali,
    epochMsToJdn,
    jdnToWeekday,
    isLeapJalaaliYear,
    isValidJalaaliDate,
    jalaaliMonthLength,
    minI64,
    maxI64,
} from "./core.cp";
import {
    getYear,
    getMonth,
    getDate,
    getDay,
    getQuarter,
    getISOWeekYear,
} from "./getters.cp";
import {
    startOfSecond,
    startOfMinute,
    startOfHour,
    startOfDay,
    startOfWeek,
    startOfISOWeek,
    startOfMonth,
    startOfQuarter,
    startOfYear,
    startOfDecade,
    startOfISOWeekYear,
    startOfToday,
    startOfTomorrow,
    startOfYesterday,
} from "./boundaries.cp";

// ============================================================================
// Ordering & Equality Predicates
// ============================================================================

/// Returns `true` if `date` is strictly after `date_to_compare`.
pub fn isAfter(date: DateTime, date_to_compare: DateTime): bool {
    if (!isValid(date) || !isValid(date_to_compare)) return false;
    return date.epoch_ms > date_to_compare.epoch_ms;
}

/// Returns `true` if `date` is strictly before `date_to_compare`.
pub fn isBefore(date: DateTime, date_to_compare: DateTime): bool {
    if (!isValid(date) || !isValid(date_to_compare)) return false;
    return date.epoch_ms < date_to_compare.epoch_ms;
}

/// Returns `true` if `left` and `right` represent the exact same millisecond instant.
pub fn isEqual(left: DateTime, right: DateTime): bool {
    if (!isValid(left) || !isValid(right)) return false;
    return left.epoch_ms == right.epoch_ms;
}

// ============================================================================
// Same-Unit Predicates (Jalali Calendar)
// ============================================================================

/// Returns `true` if `left` and `right` are in the same second.
pub fn isSameSecond(left: DateTime, right: DateTime): bool {
    if (!isValid(left) || !isValid(right)) return false;
    return startOfSecond(left).epoch_ms == startOfSecond(right).epoch_ms;
}

/// Returns `true` if `left` and `right` are in the same minute.
pub fn isSameMinute(left: DateTime, right: DateTime): bool {
    if (!isValid(left) || !isValid(right)) return false;
    return startOfMinute(left).epoch_ms == startOfMinute(right).epoch_ms;
}

/// Returns `true` if `left` and `right` are in the same hour.
pub fn isSameHour(left: DateTime, right: DateTime): bool {
    if (!isValid(left) || !isValid(right)) return false;
    return startOfHour(left).epoch_ms == startOfHour(right).epoch_ms;
}

/// Returns `true` if `left` and `right` fall on the same calendar day.
pub fn isSameDay(left: DateTime, right: DateTime): bool {
    if (!isValid(left) || !isValid(right)) return false;
    return startOfDay(left).epoch_ms == startOfDay(right).epoch_ms;
}

/// Returns `true` if `left` and `right` are in the same local week (respecting `week_starts_on`).
pub fn isSameWeek(left: DateTime, right: DateTime, options: WeekOptions?): bool {
    if (!isValid(left) || !isValid(right)) return false;
    return startOfWeek(left, options).epoch_ms == startOfWeek(right, options).epoch_ms;
}

/// Returns `true` if `left` and `right` are in the same ISO week (Monday..Sunday).
pub fn isSameISOWeek(left: DateTime, right: DateTime): bool {
    if (!isValid(left) || !isValid(right)) return false;
    return startOfISOWeek(left).epoch_ms == startOfISOWeek(right).epoch_ms;
}

/// Returns `true` if `left` and `right` are in the same ISO week-numbering year (Jalali calendar).
pub fn isSameISOWeekYear(left: DateTime, right: DateTime): bool {
    if (!isValid(left) || !isValid(right)) return false;
    return startOfISOWeekYear(left).epoch_ms == startOfISOWeekYear(right).epoch_ms;
}

/// Returns `true` if `left` and `right` are in the same Jalali month and year.
pub fn isSameMonth(left: DateTime, right: DateTime): bool {
    if (!isValid(left) || !isValid(right)) return false;
    const lp = decomposeJalali(left);
    const rp = decomposeJalali(right);
    return lp.year == rp.year && lp.month == rp.month;
}

/// Returns `true` if `left` and `right` are in the same Jalali quarter and year.
pub fn isSameQuarter(left: DateTime, right: DateTime): bool {
    if (!isValid(left) || !isValid(right)) return false;
    return startOfQuarter(left).epoch_ms == startOfQuarter(right).epoch_ms;
}

/// Returns `true` if `left` and `right` are in the same Jalali year.
pub fn isSameYear(left: DateTime, right: DateTime): bool {
    if (!isValid(left) || !isValid(right)) return false;
    const ly = getYear(left) ?? return false;
    const ry = getYear(right) ?? return false;
    return ly == ry;
}

/// Returns `true` if `left` and `right` are in the same Jalali decade.
pub fn isSameDecade(left: DateTime, right: DateTime): bool {
    if (!isValid(left) || !isValid(right)) return false;
    return startOfDecade(left).epoch_ms == startOfDecade(right).epoch_ms;
}

// ============================================================================
// Calendar Property & Weekday Predicates
// ============================================================================

/// Returns `true` if the Jalali year of `dt` is a leap year (Esfand has 30 days).
/// Matches `date-fns-jalali/isLeapYear.js` (e.g. 1399, 1403 -> true; 1400, 1401, 1402, 1404 -> false).
pub fn isLeapYear(dt: DateTime): bool {
    if (!isValid(dt)) return false;
    const y = getYear(dt) ?? return false;
    return isLeapJalaaliYear(y);
}

/// Returns `true` if `dt` falls on a Saturday (6) or Sunday (0).
/// Matches upstream `date-fns-jalali/isWeekend.js`.
pub fn isWeekend(dt: DateTime): bool {
    if (!isValid(dt)) return false;
    const d = getDay(dt) ?? return false;
    return d == 0 || d == 6;
}

/// Returns `true` if `dt` falls on Friday (official weekly holiday in Iran).
pub fn isIranianWeekend(dt: DateTime): bool {
    if (!isValid(dt)) return false;
    const d = getDay(dt) ?? return false;
    return d == 5;
}

/// Returns `true` if `dt` falls on Thursday or Friday (Iranian banking/government weekend).
pub fn isIranianExtendedWeekend(dt: DateTime): bool {
    if (!isValid(dt)) return false;
    const d = getDay(dt) ?? return false;
    return d == 4 || d == 5;
}

/// Returns `true` if `dt` is Sunday (یک‌شنبه).
pub fn isSunday(dt: DateTime): bool {
    if (!isValid(dt)) return false;
    return (getDay(dt) ?? -1) == 0;
}

/// Returns `true` if `dt` is Monday (دوشنبه).
pub fn isMonday(dt: DateTime): bool {
    if (!isValid(dt)) return false;
    return (getDay(dt) ?? -1) == 1;
}

/// Returns `true` if `dt` is Tuesday (سه‌شنبه).
pub fn isTuesday(dt: DateTime): bool {
    if (!isValid(dt)) return false;
    return (getDay(dt) ?? -1) == 2;
}

/// Returns `true` if `dt` is Wednesday (چهارشنبه).
pub fn isWednesday(dt: DateTime): bool {
    if (!isValid(dt)) return false;
    return (getDay(dt) ?? -1) == 3;
}

/// Returns `true` if `dt` is Thursday (پنج‌شنبه).
pub fn isThursday(dt: DateTime): bool {
    if (!isValid(dt)) return false;
    return (getDay(dt) ?? -1) == 4;
}

/// Returns `true` if `dt` is Friday (جمعه).
pub fn isFriday(dt: DateTime): bool {
    if (!isValid(dt)) return false;
    return (getDay(dt) ?? -1) == 5;
}

/// Returns `true` if `dt` is Saturday (شنبه).
pub fn isSaturday(dt: DateTime): bool {
    if (!isValid(dt)) return false;
    return (getDay(dt) ?? -1) == 6;
}

/// Returns `true` if `dt` is the first day (`1`) of its Jalali month.
pub fn isFirstDayOfMonth(dt: DateTime): bool {
    if (!isValid(dt)) return false;
    return (getDate(dt) ?? 0) == 1;
}

/// Returns `true` if `dt` is the last day (`29`, `30`, or `31`) of its Jalali month.
pub fn isLastDayOfMonth(dt: DateTime): bool {
    if (!isValid(dt)) return false;
    const p = decomposeJalali(dt);
    return p.day == jalaaliMonthLength(p.year, p.month + 1);
}

/// Returns `true` if the given Jalali `(year, month_0based, day)` exists on the Jalali calendar.
/// Matches `date-fns-jalali/isExists.js` (note: `month` is 0-based `0..11`, `day` is 1-based `1..31`).
/// For example: `isExists(1403, 11, 30)` -> `true` (1403 is leap), `isExists(1402, 11, 30)` -> `false`.
pub fn isExists(year: i32, month: i32, day: i32): bool {
    return isValidJalaaliDate(year, month + 1, day);
}

// ============================================================================
// Interval Predicates
// ============================================================================

/// Returns `true` if `dt` is within `interval` (inclusive of both endpoints).
/// Handles reversed intervals (`start > end`) by normalizing bounds, matching `date-fns-jalali/isWithinInterval.js`.
pub fn isWithinInterval(dt: DateTime, interval: Interval): bool {
    if (!isValid(dt) || !isValid(interval.start) || !isValid(interval.end)) return false;
    const lo = minI64(interval.start.epoch_ms, interval.end.epoch_ms);
    const hi = maxI64(interval.start.epoch_ms, interval.end.epoch_ms);
    return dt.epoch_ms >= lo && dt.epoch_ms <= hi;
}

/// Returns `true` if two time intervals overlap.
/// If `options.inclusive == true`, touching endpoints (`left.end == right.start`) count as overlapping.
/// Matches `date-fns-jalali/areIntervalsOverlapping.js`.
pub fn areIntervalsOverlapping(left: Interval, right: Interval, options: OverlapOptions?): bool {
    if (!isValid(left.start) || !isValid(left.end) || !isValid(right.start) || !isValid(right.end)) {
        return false;
    }
    const left_start = minI64(left.start.epoch_ms, left.end.epoch_ms);
    const left_end = maxI64(left.start.epoch_ms, left.end.epoch_ms);
    const right_start = minI64(right.start.epoch_ms, right.end.epoch_ms);
    const right_end = maxI64(right.start.epoch_ms, right.end.epoch_ms);

    const inclusive = if (o := options) o.inclusive else false;
    if (inclusive) {
        return left_start <= right_end && right_start <= left_end;
    }
    return left_start < right_end && right_start < left_end;
}

// ============================================================================
// Relative-to-Now Predicates
// ============================================================================

/// Returns `true` if `dt` is strictly in the future relative to `now()`.
pub fn isFuture(dt: DateTime): bool {
    if (!isValid(dt)) return false;
    return dt.epoch_ms > now().epoch_ms;
}

/// Returns `true` if `dt` is strictly in the past relative to `now()`.
pub fn isPast(dt: DateTime): bool {
    if (!isValid(dt)) return false;
    return dt.epoch_ms < now().epoch_ms;
}

/// Returns `true` if `dt` falls on today's calendar date.
pub fn isToday(dt: DateTime): bool {
    return isSameDay(dt, now());
}

/// Returns `true` if `dt` falls on tomorrow's calendar date.
pub fn isTomorrow(dt: DateTime): bool {
    return isSameDay(dt, startOfTomorrow());
}

/// Returns `true` if `dt` falls on yesterday's calendar date.
pub fn isYesterday(dt: DateTime): bool {
    return isSameDay(dt, startOfYesterday());
}

/// Returns `true` if `dt` is in the current second.
pub fn isThisSecond(dt: DateTime): bool {
    return isSameSecond(dt, now());
}

/// Returns `true` if `dt` is in the current minute.
pub fn isThisMinute(dt: DateTime): bool {
    return isSameMinute(dt, now());
}

/// Returns `true` if `dt` is in the current hour.
pub fn isThisHour(dt: DateTime): bool {
    return isSameHour(dt, now());
}

/// Returns `true` if `dt` is in the current local week.
pub fn isThisWeek(dt: DateTime, options: WeekOptions?): bool {
    return isSameWeek(dt, now(), options);
}

/// Returns `true` if `dt` is in the current ISO week.
pub fn isThisISOWeek(dt: DateTime): bool {
    return isSameISOWeek(dt, now());
}

/// Returns `true` if `dt` is in the current Jalali month.
pub fn isThisMonth(dt: DateTime): bool {
    return isSameMonth(dt, now());
}

/// Returns `true` if `dt` is in the current Jalali quarter.
pub fn isThisQuarter(dt: DateTime): bool {
    return isSameQuarter(dt, now());
}

/// Returns `true` if `dt` is in the current Jalali year.
pub fn isThisYear(dt: DateTime): bool {
    return isSameYear(dt, now());
}

/// Returns `true` if `dt` is in the current Jalali decade.
pub fn isThisDecade(dt: DateTime): bool {
    return isSameDecade(dt, now());
}
