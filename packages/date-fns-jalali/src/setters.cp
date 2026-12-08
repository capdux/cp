// Jalali calendar setter functions (all `set*` APIs from date-fns-jalali@4.4.0-2).
// All setters are pure and immutable: they return a new `DateTime` without mutating the input.

const std = @import("std");
import {
    DateTime,
    WeekOptions,
    FullJalaliParts,
    millisecondsInDay,
    millisecondsInHour,
    millisecondsInMinute,
    millisecondsInSecond,
    isValid,
    invalidDate,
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
    modFloor,
    minI32,
} from "./core.cp";
import {
    getYear,
    getMonth,
    getDate,
    getDay,
    getISODay,
    getQuarter,
    getWeek,
    getWeekYear,
    getISOWeek,
    getISOWeekYear,
} from "./getters.cp";

// ============================================================================
// SetValues Struct (for `set(date, values)`)
// ============================================================================

/// Optional field overrides accepted by `set(dt, values)`.
/// `month` is 0-based (`0` = Farvardin .. `11` = Esfand), `date` is 1-based (`1..31`).
pub struct SetValues {
    pub year: i32? = null,
    pub month: i32? = null,
    pub date: i32? = null,
    pub hours: i32? = null,
    pub minutes: i32? = null,
    pub seconds: i32? = null,
    pub milliseconds: i32? = null,
}

// ============================================================================
// Primary Setters
// ============================================================================

/// Sets multiple Jalali date and time components at once.
/// When changing `year` or `month` without specifying `date`, clamps the day to the last valid day
/// of the target Jalali month (matching `date-fns-jalali/set.js` behavior).
pub fn set(dt: DateTime, values: SetValues): DateTime {
    if (!isValid(dt)) return invalidDate();

    let p = decomposeJalali(dt);
    let target_year = p.year;
    let target_month = p.month;
    let target_day = p.day;

    if (y := values.year) {
        target_year = y;
    }
    if (m := values.month) {
        target_month = m;
    }

    if (d := values.date) {
        target_day = d;
    } else if (values.year != null || values.month != null) {
        // Clamp existing day to the target Jalali month length
        const max_day = jalaaliMonthLength(target_year, target_month + 1);
        target_day = minI32(target_day, max_day);
    }

    const target_hours = values.hours ?? p.hours;
    const target_minutes = values.minutes ?? p.minutes;
    const target_seconds = values.seconds ?? p.seconds;
    const target_ms = values.milliseconds ?? p.milliseconds;

    return fromJalaliWithOffset(
        target_year,
        target_month,
        target_day,
        target_hours,
        target_minutes,
        target_seconds,
        target_ms,
        dt.tz_offset_min,
    );
}

/// Sets the Jalali year of `dt`.
/// Note: matching `date-fns-jalali/setYear.js`, if the date is Esfand 30 in a leap year and the
/// target year is non-leap, JS `setFullYear` rolls over to Farvardin 1 of the following year via `j2d`.
pub fn setYear(dt: DateTime, year: i32): DateTime {
    if (!isValid(dt)) return invalidDate();
    const p = decomposeJalali(dt);
    return fromJalaliWithOffset(
        year,
        p.month,
        p.day,
        p.hours,
        p.minutes,
        p.seconds,
        p.milliseconds,
        dt.tz_offset_min,
    );
}

/// Sets the 0-based Jalali month (`0` = Farvardin .. `11` = Esfand) of `dt`.
/// Clamps the day to the last day of the target Jalali month (matching `date-fns-jalali/setMonth.js`,
/// e.g. Farvardin 31 -> Mehr 30, or Farvardin 31 -> Esfand 29/30).
pub fn setMonth(dt: DateTime, month: i32): DateTime {
    if (!isValid(dt)) return invalidDate();
    const p = decomposeJalali(dt);
    const max_day = jalaaliMonthLength(p.year, month + 1);
    const clamped_day = minI32(p.day, max_day);
    return fromJalaliWithOffset(
        p.year,
        month,
        clamped_day,
        p.hours,
        p.minutes,
        p.seconds,
        p.milliseconds,
        dt.tz_offset_min,
    );
}

/// Sets the 1-based Jalali month (`1` = Farvardin .. `12` = Esfand) of `dt`, clamping day to month length.
pub fn setMonth1Based(dt: DateTime, month_1based: i32): DateTime {
    return setMonth(dt, month_1based - 1);
}

/// Sets the day of the Jalali month (`1..31`, or overflowing values) of `dt`.
pub fn setDate(dt: DateTime, day_of_month: i32): DateTime {
    if (!isValid(dt)) return invalidDate();
    const p = decomposeJalali(dt);
    return fromJalaliWithOffset(
        p.year,
        p.month,
        day_of_month,
        p.hours,
        p.minutes,
        p.seconds,
        p.milliseconds,
        dt.tz_offset_min,
    );
}

/// Sets the day of the week (`0` = Sunday .. `6` = Saturday) within the current week of `dt`.
/// Respects `week_starts_on` from `options` (defaults to Saturday = 6 in `fa-IR`).
pub fn setDay(dt: DateTime, day: i32, options: WeekOptions?): DateTime {
    if (!isValid(dt)) return invalidDate();
    const week_starts_on = resolveWeekStartsOn(options);
    const current_day = getDay(dt) ?? return invalidDate();

    const remainder = @rem(day, 7);
    const day_index = @as(i32, @intCast(modFloor(@as(i64, remainder), 7)));
    const delta = 7 - week_starts_on;
    const diff: i64 = @as(i64, if (day < 0 || day > 6)
        day - @as(i32, @intCast(modFloor(@as(i64, current_day + delta), 7)))
    else
        @as(i32, @intCast(modFloor(@as(i64, day_index + delta), 7))) -
            @as(i32, @intCast(modFloor(@as(i64, current_day + delta), 7))));

    return fromEpochMsWithOffset(dt.epoch_ms + diff * millisecondsInDay, dt.tz_offset_min);
}

/// Sets the ISO day of the week (`1` = Monday .. `7` = Sunday) within the current ISO week of `dt`.
pub fn setISODay(dt: DateTime, iso_day: i32): DateTime {
    if (!isValid(dt)) return invalidDate();
    const current_iso = getISODay(dt) ?? return invalidDate();
    const diff: i64 = @as(i64, iso_day - current_iso);
    return fromEpochMsWithOffset(dt.epoch_ms + diff * millisecondsInDay, dt.tz_offset_min);
}

/// Sets the 1-based day of the Jalali year (`1..366`) of `dt`.
pub fn setDayOfYear(dt: DateTime, day_of_year: i32): DateTime {
    if (!isValid(dt)) return invalidDate();
    const p = decomposeJalali(dt);
    // Start at Farvardin 1 of `p.year`, then advance by `day_of_year - 1` days
    const start_jdn = j2d(p.year, 1, 1);
    const target_jdn = start_jdn + @as(i64, day_of_year - 1);
    const ms = jdnAndTimeToEpochMs(
        target_jdn,
        @as(i64, p.hours),
        @as(i64, p.minutes),
        @as(i64, p.seconds),
        @as(i64, p.milliseconds),
        dt.tz_offset_min,
    );
    return fromEpochMsWithOffset(ms, dt.tz_offset_min);
}

/// Sets the hours (`0..23`, or overflowing values) of `dt`.
pub fn setHours(dt: DateTime, hours: i32): DateTime {
    if (!isValid(dt)) return invalidDate();
    const jdn = epochMsToJdn(dt.epoch_ms, dt.tz_offset_min);
    const t = epochMsToTimeParts(dt.epoch_ms, dt.tz_offset_min);
    const ms = jdnAndTimeToEpochMs(
        jdn,
        @as(i64, hours),
        @as(i64, t.minutes),
        @as(i64, t.seconds),
        @as(i64, t.milliseconds),
        dt.tz_offset_min,
    );
    return fromEpochMsWithOffset(ms, dt.tz_offset_min);
}

/// Sets the minutes (`0..59`, or overflowing values) of `dt`.
pub fn setMinutes(dt: DateTime, minutes: i32): DateTime {
    if (!isValid(dt)) return invalidDate();
    const jdn = epochMsToJdn(dt.epoch_ms, dt.tz_offset_min);
    const t = epochMsToTimeParts(dt.epoch_ms, dt.tz_offset_min);
    const ms = jdnAndTimeToEpochMs(
        jdn,
        @as(i64, t.hours),
        @as(i64, minutes),
        @as(i64, t.seconds),
        @as(i64, t.milliseconds),
        dt.tz_offset_min,
    );
    return fromEpochMsWithOffset(ms, dt.tz_offset_min);
}

/// Sets the seconds (`0..59`, or overflowing values) of `dt`.
pub fn setSeconds(dt: DateTime, seconds: i32): DateTime {
    if (!isValid(dt)) return invalidDate();
    const jdn = epochMsToJdn(dt.epoch_ms, dt.tz_offset_min);
    const t = epochMsToTimeParts(dt.epoch_ms, dt.tz_offset_min);
    const ms = jdnAndTimeToEpochMs(
        jdn,
        @as(i64, t.hours),
        @as(i64, t.minutes),
        @as(i64, seconds),
        @as(i64, t.milliseconds),
        dt.tz_offset_min,
    );
    return fromEpochMsWithOffset(ms, dt.tz_offset_min);
}

/// Sets the milliseconds (`0..999`, or overflowing values) of `dt`.
pub fn setMilliseconds(dt: DateTime, milliseconds: i32): DateTime {
    if (!isValid(dt)) return invalidDate();
    const jdn = epochMsToJdn(dt.epoch_ms, dt.tz_offset_min);
    const t = epochMsToTimeParts(dt.epoch_ms, dt.tz_offset_min);
    const ms = jdnAndTimeToEpochMs(
        jdn,
        @as(i64, t.hours),
        @as(i64, t.minutes),
        @as(i64, t.seconds),
        @as(i64, milliseconds),
        dt.tz_offset_min,
    );
    return fromEpochMsWithOffset(ms, dt.tz_offset_min);
}

/// Sets the Jalali quarter (`1..4`) of `dt`, keeping the month offset within the quarter and clamping day.
pub fn setQuarter(dt: DateTime, quarter: i32): DateTime {
    if (!isValid(dt)) return invalidDate();
    const p = decomposeJalali(dt);
    const old_quarter = @divTrunc(p.month, 3) + 1;
    const diff = quarter - old_quarter;
    return setMonth(dt, p.month + diff * 3);
}

/// Sets the local week number (`1..53`) of `dt` in the Jalali calendar.
pub fn setWeek(dt: DateTime, week: i32, options: WeekOptions?): DateTime {
    if (!isValid(dt)) return invalidDate();
    const current_week = getWeek(dt, options) ?? return invalidDate();
    const diff_weeks: i64 = @as(i64, week - current_week);
    return fromEpochMsWithOffset(dt.epoch_ms + diff_weeks * 7 * millisecondsInDay, dt.tz_offset_min);
}

/// Sets the local week-numbering year of `dt` in the Jalali calendar.
pub fn setWeekYear(dt: DateTime, week_year: i32, options: WeekOptions?): DateTime {
    if (!isValid(dt)) return invalidDate();
    const week_starts_on = resolveWeekStartsOn(options);
    const first_week_contains_date = resolveFirstWeekContainsDate(options);
    const current_wy = getWeekYear(dt, options) ?? return invalidDate();

    const old_jdn = epochMsToJdn(dt.epoch_ms, dt.tz_offset_min);
    const t = epochMsToTimeParts(dt.epoch_ms, dt.tz_offset_min);

    const old_first = j2d(current_wy, 1, first_week_contains_date);
    const old_start_week = old_first - modFloor(@as(i64, jdnToWeekday(old_first) - week_starts_on), 7);
    const diff_days = old_jdn - old_start_week;

    const new_first = j2d(week_year, 1, first_week_contains_date);
    const new_start_week = new_first - modFloor(@as(i64, jdnToWeekday(new_first) - week_starts_on), 7);
    const target_jdn = new_start_week + diff_days;

    const ms = jdnAndTimeToEpochMs(
        target_jdn,
        @as(i64, t.hours),
        @as(i64, t.minutes),
        @as(i64, t.seconds),
        @as(i64, t.milliseconds),
        dt.tz_offset_min,
    );
    return fromEpochMsWithOffset(ms, dt.tz_offset_min);
}

/// Sets the ISO week number (`1..53`) of `dt` in the Jalali calendar.
pub fn setISOWeek(dt: DateTime, iso_week: i32): DateTime {
    if (!isValid(dt)) return invalidDate();
    const current_iso_week = getISOWeek(dt) ?? return invalidDate();
    const diff_weeks: i64 = @as(i64, iso_week - current_iso_week);
    return fromEpochMsWithOffset(dt.epoch_ms + diff_weeks * 7 * millisecondsInDay, dt.tz_offset_min);
}

/// Sets the ISO week-numbering year of `dt` in the Jalali calendar.
pub fn setISOWeekYear(dt: DateTime, iso_week_year: i32): DateTime {
    if (!isValid(dt)) return invalidDate();
    const current_iy = getISOWeekYear(dt) ?? return invalidDate();
    const old_jdn = epochMsToJdn(dt.epoch_ms, dt.tz_offset_min);
    const t = epochMsToTimeParts(dt.epoch_ms, dt.tz_offset_min);

    const old_fourth = j2d(current_iy, 1, 4);
    const old_start = old_fourth - modFloor(@as(i64, jdnToWeekday(old_fourth) - 1), 7);
    const diff_days = old_jdn - old_start;

    const new_fourth = j2d(iso_week_year, 1, 4);
    const new_start = new_fourth - modFloor(@as(i64, jdnToWeekday(new_fourth) - 1), 7);
    const target_jdn = new_start + diff_days;

    const ms = jdnAndTimeToEpochMs(
        target_jdn,
        @as(i64, t.hours),
        @as(i64, t.minutes),
        @as(i64, t.seconds),
        @as(i64, t.milliseconds),
        dt.tz_offset_min,
    );
    return fromEpochMsWithOffset(ms, dt.tz_offset_min);
}

// ============================================================================
// Convenience Compound Setters
// ============================================================================

/// Sets the Jalali calendar date `(year, month_0based, day)` while preserving the time of day.
pub fn setJalaliDate(dt: DateTime, year: i32, month: i32, day: i32): DateTime {
    if (!isValid(dt)) return invalidDate();
    const t = epochMsToTimeParts(dt.epoch_ms, dt.tz_offset_min);
    return fromJalaliWithOffset(
        year,
        month,
        day,
        t.hours,
        t.minutes,
        t.seconds,
        t.milliseconds,
        dt.tz_offset_min,
    );
}

/// Sets the time-of-day `(hours, minutes, seconds, milliseconds)` while preserving the Jalali date.
pub fn setTimeOfDay(
    dt: DateTime,
    hours: i32,
    minutes: i32,
    seconds: i32,
    milliseconds: i32,
): DateTime {
    if (!isValid(dt)) return invalidDate();
    const jdn = epochMsToJdn(dt.epoch_ms, dt.tz_offset_min);
    const ms = jdnAndTimeToEpochMs(
        jdn,
        @as(i64, hours),
        @as(i64, minutes),
        @as(i64, seconds),
        @as(i64, milliseconds),
        dt.tz_offset_min,
    );
    return fromEpochMsWithOffset(ms, dt.tz_offset_min);
}

/// Returns a copy of `dt` with its timezone offset updated (keeping the same underlying UTC instant).
pub fn setTimezoneOffset(dt: DateTime, tz_offset_min: i32): DateTime {
    if (!isValid(dt)) return invalidDate();
    return fromEpochMsWithOffset(dt.epoch_ms, tz_offset_min);
}
