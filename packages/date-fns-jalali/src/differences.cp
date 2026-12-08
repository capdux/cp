// Jalali calendar difference functions (`differenceIn*`) and `intervalToDuration`.
// Ported from date-fns-jalali@4.4.0-2 (differenceIn*.js, intervalToDuration.js).

const std = @import("std");
import {
    DateTime,
    Duration,
    Interval,
    WeekOptions,
    RoundingMethod,
    RoundingOptions,
    millisecondsInDay,
    millisecondsInHour,
    millisecondsInMinute,
    millisecondsInSecond,
    millisecondsInWeek,
    isValid,
    toDate,
    decomposeJalali,
    epochMsToJdn,
    jdnToWeekday,
    j2d,
    d2j,
    jalaaliMonthLength,
    applyRounding,
    divideAndRound,
    divFloor,
    divTrunc,
    absI64,
    signI64,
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
    setDate,
} from "./setters.cp";
import {
    addDays,
    addMonths,
    addYears,
    addHours,
    addMinutes,
    addSeconds,
    subISOWeekYears,
} from "./arithmetic.cp";
import {
    startOfDay,
    startOfWeek,
    startOfISOWeek,
    startOfISOWeekYear,
    endOfMonth,
    compareAsc,
} from "./boundaries.cp";

// ============================================================================
// Sub-day & Exact Elapsed Differences
// ============================================================================

/// Returns the number of milliseconds between `left` and `right` (`left - right`), or `null` if invalid.
pub fn differenceInMilliseconds(left: DateTime, right: DateTime): i64? {
    if (!isValid(left) || !isValid(right)) return null;
    return left.epoch_ms - right.epoch_ms;
}

/// Returns the number of seconds between `left` and `right` (`left - right`), using the
/// specified rounding method (default: `RoundingMethod.Trunc`).
pub fn differenceInSeconds(left: DateTime, right: DateTime, options: RoundingOptions?): i64? {
    const diff_ms = differenceInMilliseconds(left, right) ?? return null;
    const method = if (o := options) o.rounding_method else RoundingMethod.Trunc;
    return divideAndRound(diff_ms, millisecondsInSecond, method);
}

/// Returns the number of minutes between `left` and `right` (`left - right`), using the
/// specified rounding method (default: `RoundingMethod.Trunc`).
pub fn differenceInMinutes(left: DateTime, right: DateTime, options: RoundingOptions?): i64? {
    const diff_ms = differenceInMilliseconds(left, right) ?? return null;
    const method = if (o := options) o.rounding_method else RoundingMethod.Trunc;
    return divideAndRound(diff_ms, millisecondsInMinute, method);
}

/// Returns the number of hours between `left` and `right` (`left - right`), using the
/// specified rounding method (default: `RoundingMethod.Trunc`).
pub fn differenceInHours(left: DateTime, right: DateTime, options: RoundingOptions?): i64? {
    const diff_ms = differenceInMilliseconds(left, right) ?? return null;
    const method = if (o := options) o.rounding_method else RoundingMethod.Trunc;
    return divideAndRound(diff_ms, millisecondsInHour, method);
}

// ============================================================================
// Calendar Differences (Jalali Calendar)
// ============================================================================

/// Returns the number of calendar days between `left` and `right`, ignoring time of day.
pub fn differenceInCalendarDays(left: DateTime, right: DateTime): i64? {
    if (!isValid(left) || !isValid(right)) return null;
    const left_jdn = epochMsToJdn(left.epoch_ms, left.tz_offset_min);
    const right_jdn = epochMsToJdn(right.epoch_ms, right.tz_offset_min);
    return left_jdn - right_jdn;
}

/// Returns the number of full 24-hour / calendar-aligned days between `left` and `right`.
/// Matches `date-fns-jalali/differenceInDays.js`: compares local time-of-day to adjust partial day.
pub fn differenceInDays(left: DateTime, right: DateTime): i64? {
    if (!isValid(left) || !isValid(right)) return null;
    const cmp = compareAsc(left, right) ?? return null;
    if (cmp == 0) return 0;

    const cal_diff = absI64(differenceInCalendarDays(left, right) ?? return null);
    const earlier = if (cmp < 0) left else right;
    const later = if (cmp < 0) right else left;

    // Shift earlier forward by cal_diff days and see if it overshoots later
    const shifted = addDays(earlier, cal_diff);
    let result = cal_diff;
    if (shifted.epoch_ms > later.epoch_ms) {
        result -= 1;
    }
    return if (cmp < 0) -result else result;
}

/// Returns the number of business days (Mon-Fri, matching upstream `date-fns-jalali/differenceInBusinessDays.js`)
/// between `left` and `right`.
pub fn differenceInBusinessDays(left: DateTime, right: DateTime): i64? {
    if (!isValid(left) || !isValid(right)) return null;

    const diff_days = differenceInCalendarDays(left, right) ?? return null;
    if (diff_days == 0) return 0;

    const sign: i64 = if (diff_days < 0) -1 else 1;
    const weeks = divTrunc(diff_days, 7);
    let result: i64 = weeks * 5;

    let cursor = addDays(startOfDay(right), weeks * 7);
    const target = startOfDay(left);

    while (cursor.epoch_ms != target.epoch_ms) {
        const wd = getDay(cursor) ?? return null;
        if (wd != 0 && wd != 6) {
            result += sign;
        }
        cursor = addDays(cursor, sign);
    }

    return result;
}

/// Returns the number of Iranian business days (Sat-Wed, skipping Thu/Fri) between `left` and `right`.
pub fn differenceInIranianBusinessDays(left: DateTime, right: DateTime): i64? {
    if (!isValid(left) || !isValid(right)) return null;

    const diff_days = differenceInCalendarDays(left, right) ?? return null;
    if (diff_days == 0) return 0;

    const sign: i64 = if (diff_days < 0) -1 else 1;
    const weeks = divTrunc(diff_days, 7);
    let result: i64 = weeks * 5;

    let cursor = addDays(startOfDay(right), weeks * 7);
    const target = startOfDay(left);

    while (cursor.epoch_ms != target.epoch_ms) {
        const wd = getDay(cursor) ?? return null;
        if (wd != 4 && wd != 5) {
            result += sign;
        }
        cursor = addDays(cursor, sign);
    }

    return result;
}

/// Returns the number of full weeks between `left` and `right` (`differenceInDays / 7` with rounding).
pub fn differenceInWeeks(left: DateTime, right: DateTime, options: RoundingOptions?): i64? {
    const diff_days = differenceInDays(left, right) ?? return null;
    const method = if (o := options) o.rounding_method else RoundingMethod.Trunc;
    return divideAndRound(diff_days, 7, method);
}

/// Returns the number of calendar weeks between `left` and `right`, respecting `week_starts_on`.
pub fn differenceInCalendarWeeks(left: DateTime, right: DateTime, options: WeekOptions?): i64? {
    if (!isValid(left) || !isValid(right)) return null;
    const left_start = startOfWeek(left, options);
    const right_start = startOfWeek(right, options);
    const left_jdn = epochMsToJdn(left_start.epoch_ms, left_start.tz_offset_min);
    const right_jdn = epochMsToJdn(right_start.epoch_ms, right_start.tz_offset_min);
    return divFloor(left_jdn - right_jdn, 7);
}

/// Returns the number of calendar ISO weeks (starting Monday) between `left` and `right`.
pub fn differenceInCalendarISOWeeks(left: DateTime, right: DateTime): i64? {
    return differenceInCalendarWeeks(left, right, WeekOptions{ .week_starts_on = 1 });
}

/// Returns the number of calendar Jalali months between `left` and `right`.
pub fn differenceInCalendarMonths(left: DateTime, right: DateTime): i64? {
    if (!isValid(left) || !isValid(right)) return null;
    const lp = decomposeJalali(left);
    const rp = decomposeJalali(right);
    const year_diff: i64 = @as(i64, lp.year) - @as(i64, rp.year);
    const month_diff: i64 = @as(i64, lp.month) - @as(i64, rp.month);
    return year_diff * 12 + month_diff;
}

/// Helper checking if `dt` is the last day of its Jalali month.
fn isEndOfJalaliMonth(dt: DateTime): bool {
    const p = decomposeJalali(dt);
    return p.day == jalaaliMonthLength(p.year, p.month + 1);
}

/// Returns the number of full Jalali months between `left` and `right`.
/// Matches `date-fns-jalali/differenceInMonths.js` including end-of-month clamping rules.
pub fn differenceInMonths(left: DateTime, right: DateTime): i64? {
    if (!isValid(left) || !isValid(right)) return null;
    const cmp = compareAsc(left, right) ?? return null;
    if (cmp == 0) return 0;

    const cal_diff = absI64(differenceInCalendarMonths(left, right) ?? return null);
    if (cal_diff == 0) return 0;

    let result: i64 = cal_diff;
    const left_adj = if (cmp < 0) addMonths(left, cal_diff) else addMonths(left, -cal_diff);
    const adj_cmp = compareAsc(left_adj, right) ?? return null;

    // Handle month-end edge case: e.g. Esfand 29/30 vs Farvardin 31
    const lday = getDate(left) ?? return null;
    const rday = getDate(right) ?? return null;
    if (cmp > 0 && adj_cmp < 0) {
        if (!(isEndOfJalaliMonth(left) && lday < rday)) {
            result -= 1;
        }
    } else if (cmp < 0 && adj_cmp > 0) {
        if (!(isEndOfJalaliMonth(right) && rday < lday)) {
            result -= 1;
        }
    }

    return if (cmp < 0) -result else result;
}

/// Returns the number of calendar Jalali quarters between `left` and `right`.
pub fn differenceInCalendarQuarters(left: DateTime, right: DateTime): i64? {
    if (!isValid(left) || !isValid(right)) return null;
    const ly = getYear(left) ?? return null;
    const ry = getYear(right) ?? return null;
    const lq = getQuarter(left) ?? return null;
    const rq = getQuarter(right) ?? return null;
    return (@as(i64, ly) - @as(i64, ry)) * 4 + (@as(i64, lq) - @as(i64, rq));
}

/// Returns the number of full Jalali quarters between `left` and `right`, using `RoundingMethod` (default `Trunc`).
pub fn differenceInQuarters(left: DateTime, right: DateTime, options: RoundingOptions?): i64? {
    const diff_months = differenceInMonths(left, right) ?? return null;
    const method = if (o := options) o.rounding_method else RoundingMethod.Trunc;
    return divideAndRound(diff_months, 3, method);
}

/// Returns the number of calendar Jalali years between `left` and `right`.
pub fn differenceInCalendarYears(left: DateTime, right: DateTime): i64? {
    if (!isValid(left) || !isValid(right)) return null;
    const ly = getYear(left) ?? return null;
    const ry = getYear(right) ?? return null;
    return @as(i64, ly) - @as(i64, ry);
}

/// Returns the number of full Jalali years between `left` and `right`.
/// Matches `date-fns-jalali/differenceInYears.js`.
pub fn differenceInYears(left: DateTime, right: DateTime): i64? {
    if (!isValid(left) || !isValid(right)) return null;
    const cmp = compareAsc(left, right) ?? return null;
    if (cmp == 0) return 0;

    const cal_diff = absI64(differenceInCalendarYears(left, right) ?? return null);
    if (cal_diff == 0) return 0;

    const shifted = if (cmp > 0) addYears(right, cal_diff) else addYears(left, cal_diff);
    const target = if (cmp > 0) left else right;
    let result = cal_diff;
    if (shifted.epoch_ms > target.epoch_ms) {
        result -= 1;
    }
    return if (cmp < 0) -result else result;
}

/// Returns the number of calendar ISO week-numbering years (in Jalali calendar) between `left` and `right`.
pub fn differenceInCalendarISOWeekYears(left: DateTime, right: DateTime): i64? {
    if (!isValid(left) || !isValid(right)) return null;
    const ly = getISOWeekYear(left) ?? return null;
    const ry = getISOWeekYear(right) ?? return null;
    return @as(i64, ly) - @as(i64, ry);
}

/// Returns the number of full ISO week-numbering years (in Jalali calendar) between `left` and `right`.
pub fn differenceInISOWeekYears(left: DateTime, right: DateTime): i64? {
    if (!isValid(left) || !isValid(right)) return null;
    const cmp = compareAsc(left, right) ?? return null;
    if (cmp == 0) return 0;

    const cal_diff = absI64(differenceInCalendarISOWeekYears(left, right) ?? return null);
    if (cal_diff == 0) return 0;

    const shifted = if (cmp > 0) subISOWeekYears(left, cal_diff) else subISOWeekYears(right, cal_diff);
    const target = if (cmp > 0) right else left;
    let result = cal_diff;
    if (shifted.epoch_ms < target.epoch_ms) {
        result -= 1;
    }
    return if (cmp < 0) -result else result;
}

// ============================================================================
// intervalToDuration
// ============================================================================

/// Converts a time `Interval` into a human-friendly Jalali `Duration`
/// `{ years, months, days, hours, minutes, seconds }`.
///
/// Matches `date-fns-jalali/intervalToDuration.js`:
/// - Iteratively extracts full Jalali years, then months, then days, then hours, minutes, seconds.
/// - Works for both forward (`start <= end`, positive fields) and reverse (`start > end`, negative fields) intervals.
pub fn intervalToDuration(interval: Interval): Duration? {
    if (!isValid(interval.start) || !isValid(interval.end)) return null;

    let dur = Duration{};
    let cursor = toDate(interval.start);
    const end = toDate(interval.end);

    const years = differenceInYears(end, cursor) ?? return null;
    if (years != 0) {
        dur.years = years;
        dur.has_years = true;
        cursor = addYears(cursor, years);
    }

    const months = differenceInMonths(end, cursor) ?? return null;
    if (months != 0) {
        dur.months = months;
        dur.has_months = true;
        cursor = addMonths(cursor, months);
    }

    const days = differenceInDays(end, cursor) ?? return null;
    if (days != 0) {
        dur.days = days;
        dur.has_days = true;
        cursor = addDays(cursor, days);
    }

    const hours = differenceInHours(end, cursor, null) ?? return null;
    if (hours != 0) {
        dur.hours = hours;
        dur.has_hours = true;
        cursor = addHours(cursor, hours);
    }

    const minutes = differenceInMinutes(end, cursor, null) ?? return null;
    if (minutes != 0) {
        dur.minutes = minutes;
        dur.has_minutes = true;
        cursor = addMinutes(cursor, minutes);
    }

    const seconds = differenceInSeconds(end, cursor, null) ?? return null;
    if (seconds != 0) {
        dur.seconds = seconds;
        dur.has_seconds = true;
    }

    return dur;
}
