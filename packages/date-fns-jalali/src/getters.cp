// Jalali calendar getter functions (all `get*` APIs from date-fns-jalali@4.4.0-2).
// Every calendar getter operates natively in the Jalali (Solar Hijri) calendar unless explicitly named Gregorian/ISO.

const std = @import("std");
import {
    DateTime,
    Interval,
    WeekOptions,
    JalaaliParts,
    GregorianParts,
    FullJalaliParts,
    FullGregorianParts,
    TimeParts,
    PERSIAN_NUM_DAYS,
    UNIX_EPOCH_JDN,
    millisecondsInDay,
    millisecondsInHour,
    millisecondsInMinute,
    millisecondsInSecond,
    millisecondsInWeek,
    daysInWeek,
    isValid,
    toDate,
    invalidDate,
    fromJalali,
    fromJalaliWithOffset,
    fromEpochMsWithOffset,
    decomposeJalali,
    decomposeGregorian,
    epochMsToJdn,
    epochMsToTimeParts,
    jdnAndTimeToEpochMs,
    jdnToWeekday,
    j2d,
    d2j,
    g2d,
    d2g,
    isLeapJalaaliYear,
    jalaaliMonthLength,
    jalaliYearLength,
    jalaliDayOfYear,
    resolveWeekStartsOn,
    resolveFirstWeekContainsDate,
    divFloor,
    divTrunc,
    modFloor,
    minI64,
    maxI64,
} from "./core.cp";

// ============================================================================
// Internal JDN-based Week & Boundary Helpers (acyclic foundation for getters)
// ============================================================================

/// Returns the JDN of the start of the week containing `jdn` for a given `week_starts_on` (0..6).
fn startOfWeekJdn(jdn: i64, week_starts_on: i32): i64 {
    const day = jdnToWeekday(jdn);
    const diff = modFloor(@as(i64, day - week_starts_on), 7);
    return jdn - diff;
}

/// Returns the JDN of the start of the ISO week (Monday = 1) containing `jdn`.
fn startOfISOWeekJdn(jdn: i64): i64 {
    return startOfWeekJdn(jdn, 1);
}

/// Returns the JDN of the start of the Jalali week-numbering year for a given Jalali year.
fn startOfJalaliWeekYearJdn(jy: i32, week_starts_on: i32, first_week_contains_date: i32): i64 {
    const first_day_jdn = j2d(jy, 1, first_week_contains_date);
    return startOfWeekJdn(first_day_jdn, week_starts_on);
}

/// Returns the JDN of the start of the ISO week-numbering year for a given Jalali year.
/// In `date-fns-jalali`, ISO week year is anchored on Farvardin 4 (month 1, day 4) of the Jalali year.
fn startOfJalaliISOWeekYearJdn(jy: i32): i64 {
    const fourth_farvardin_jdn = j2d(jy, 1, 4);
    return startOfISOWeekJdn(fourth_farvardin_jdn);
}

/// Computes the Jalali week-numbering year for a given JDN.
fn weekYearFromJdn(jdn: i64, week_starts_on: i32, first_week_contains_date: i32): i32 {
    const j = d2j(jdn);
    const start_next = startOfJalaliWeekYearJdn(j.jy + 1, week_starts_on, first_week_contains_date);
    if (jdn >= start_next) {
        return j.jy + 1;
    }
    const start_this = startOfJalaliWeekYearJdn(j.jy, week_starts_on, first_week_contains_date);
    if (jdn >= start_this) {
        return j.jy;
    }
    return j.jy - 1;
}

/// Computes the ISO week-numbering year (in Jalali calendar) for a given JDN.
fn isoWeekYearFromJdn(jdn: i64): i32 {
    const j = d2j(jdn);
    const start_next = startOfJalaliISOWeekYearJdn(j.jy + 1);
    if (jdn >= start_next) {
        return j.jy + 1;
    }
    const start_this = startOfJalaliISOWeekYearJdn(j.jy);
    if (jdn >= start_this) {
        return j.jy;
    }
    return j.jy - 1;
}

// ============================================================================
// Basic Jalali Calendar Component Getters
// ============================================================================

/// Returns the Jalali year of the given `DateTime` (e.g., `1403`), or `null` if invalid.
pub fn getYear(dt: DateTime): i32? {
    if (!isValid(dt)) return null;
    const jdn = epochMsToJdn(dt.epoch_ms, dt.tz_offset_min);
    return d2j(jdn).jy;
}

/// Returns the 0-based Jalali month of the given `DateTime` (`0` = Farvardin .. `11` = Esfand), or `null` if invalid.
/// Matches `date-fns-jalali/getMonth.js` (0-indexed).
pub fn getMonth(dt: DateTime): i32? {
    if (!isValid(dt)) return null;
    const jdn = epochMsToJdn(dt.epoch_ms, dt.tz_offset_min);
    return d2j(jdn).jm - 1;
}

/// Returns the 1-based Jalali month (`1` = Farvardin .. `12` = Esfand), or `null` if invalid.
pub fn getMonth1Based(dt: DateTime): i32? {
    if (!isValid(dt)) return null;
    const jdn = epochMsToJdn(dt.epoch_ms, dt.tz_offset_min);
    return d2j(jdn).jm;
}

/// Returns the day of the Jalali month (`1..31`), or `null` if invalid.
pub fn getDate(dt: DateTime): i32? {
    if (!isValid(dt)) return null;
    const jdn = epochMsToJdn(dt.epoch_ms, dt.tz_offset_min);
    return d2j(jdn).jd;
}

/// Returns the day of the week (`0` = Sunday, `1` = Monday, ..., `6` = Saturday), or `null` if invalid.
pub fn getDay(dt: DateTime): i32? {
    if (!isValid(dt)) return null;
    const jdn = epochMsToJdn(dt.epoch_ms, dt.tz_offset_min);
    return jdnToWeekday(jdn);
}

/// Returns the ISO day of the week (`1` = Monday .. `7` = Sunday), or `null` if invalid.
pub fn getISODay(dt: DateTime): i32? {
    if (!isValid(dt)) return null;
    const jdn = epochMsToJdn(dt.epoch_ms, dt.tz_offset_min);
    const d = jdnToWeekday(jdn);
    return if (d == 0) 7 else d;
}

/// Returns the 1-based Jalali day of the year (`1..366`), or `null` if invalid.
pub fn getDayOfYear(dt: DateTime): i32? {
    if (!isValid(dt)) return null;
    const jdn = epochMsToJdn(dt.epoch_ms, dt.tz_offset_min);
    const j = d2j(jdn);
    return jalaliDayOfYear(j.jm, j.jd);
}

/// Returns the number of days in the Jalali month of the given `DateTime` (`29`, `30`, or `31`), or `null` if invalid.
pub fn getDaysInMonth(dt: DateTime): i32? {
    if (!isValid(dt)) return null;
    const jdn = epochMsToJdn(dt.epoch_ms, dt.tz_offset_min);
    const j = d2j(jdn);
    return jalaaliMonthLength(j.jy, j.jm);
}

/// Returns the number of days in the Jalali year of the given `DateTime` (`365` or `366`), or `null` if invalid.
pub fn getDaysInYear(dt: DateTime): i32? {
    if (!isValid(dt)) return null;
    const jdn = epochMsToJdn(dt.epoch_ms, dt.tz_offset_min);
    const j = d2j(jdn);
    return jalaliYearLength(j.jy);
}

/// Returns the Jalali decade of the given `DateTime` (e.g., `1403` -> `1400`), or `null` if invalid.
pub fn getDecade(dt: DateTime): i32? {
    if (!isValid(dt)) return null;
    const y = getYear(dt) ?? return null;
    return @as(i32, @intCast(divFloor(@as(i64, y), 10) * 10));
}

/// Returns the Jalali quarter (`1..4`) of the given `DateTime`, or `null` if invalid.
/// Quarter 1: Farvardin-Khordad (months 0..2)
/// Quarter 2: Tir-Shahrivar (months 3..5)
/// Quarter 3: Mehr-Azar (months 6..8)
/// Quarter 4: Dey-Esfand (months 9..11)
pub fn getQuarter(dt: DateTime): i32? {
    if (!isValid(dt)) return null;
    const m = getMonth(dt) ?? return null;
    return @divTrunc(m, 3) + 1;
}

// ============================================================================
// Time-of-Day & Timestamp Getters
// ============================================================================

/// Returns the hour of the day (`0..23`), or `null` if invalid.
pub fn getHours(dt: DateTime): i32? {
    if (!isValid(dt)) return null;
    return epochMsToTimeParts(dt.epoch_ms, dt.tz_offset_min).hours;
}

/// Returns the minutes of the hour (`0..59`), or `null` if invalid.
pub fn getMinutes(dt: DateTime): i32? {
    if (!isValid(dt)) return null;
    return epochMsToTimeParts(dt.epoch_ms, dt.tz_offset_min).minutes;
}

/// Returns the seconds of the minute (`0..59`), or `null` if invalid.
pub fn getSeconds(dt: DateTime): i32? {
    if (!isValid(dt)) return null;
    return epochMsToTimeParts(dt.epoch_ms, dt.tz_offset_min).seconds;
}

/// Returns the milliseconds of the second (`0..999`), or `null` if invalid.
pub fn getMilliseconds(dt: DateTime): i32? {
    if (!isValid(dt)) return null;
    return epochMsToTimeParts(dt.epoch_ms, dt.tz_offset_min).milliseconds;
}

/// Returns the Unix timestamp in milliseconds, or `null` if invalid.
pub fn getTime(dt: DateTime): i64? {
    if (!isValid(dt)) return null;
    return dt.epoch_ms;
}

/// Returns the Unix timestamp in whole seconds (floored, matching `Math.floor(ms / 1000)`), or `null` if invalid.
pub fn getUnixTime(dt: DateTime): i64? {
    if (!isValid(dt)) return null;
    return divFloor(dt.epoch_ms, millisecondsInSecond);
}

/// Returns the timezone offset in minutes east of UTC stored on `dt`.
pub fn getTimezoneOffset(dt: DateTime): i32? {
    if (!isValid(dt)) return null;
    return dt.tz_offset_min;
}

// ============================================================================
// Week & ISO Week Getters (Jalali Calendar)
// ============================================================================

/// Returns the local week-numbering year of the given `DateTime` in the Jalali calendar.
pub fn getWeekYear(dt: DateTime, options: WeekOptions?): i32? {
    if (!isValid(dt)) return null;
    const jdn = epochMsToJdn(dt.epoch_ms, dt.tz_offset_min);
    const week_starts_on = resolveWeekStartsOn(options);
    const first_week_contains_date = resolveFirstWeekContainsDate(options);
    return weekYearFromJdn(jdn, week_starts_on, first_week_contains_date);
}

/// Returns the local week index (`1..53`) of the given `DateTime` in the Jalali calendar.
pub fn getWeek(dt: DateTime, options: WeekOptions?): i32? {
    if (!isValid(dt)) return null;
    const jdn = epochMsToJdn(dt.epoch_ms, dt.tz_offset_min);
    const week_starts_on = resolveWeekStartsOn(options);
    const first_week_contains_date = resolveFirstWeekContainsDate(options);
    const wy = weekYearFromJdn(jdn, week_starts_on, first_week_contains_date);
    const start_week = startOfWeekJdn(jdn, week_starts_on);
    const start_year = startOfJalaliWeekYearJdn(wy, week_starts_on, first_week_contains_date);
    const diff_days = start_week - start_year;
    return @as(i32, @intCast(divFloor(diff_days, 7) + 1));
}

/// Returns the 1-based week of the Jalali month (`1..6`) for the given `DateTime`.
pub fn getWeekOfMonth(dt: DateTime, options: WeekOptions?): i32? {
    if (!isValid(dt)) return null;
    const jdn = epochMsToJdn(dt.epoch_ms, dt.tz_offset_min);
    const j = d2j(jdn);
    const week_starts_on = resolveWeekStartsOn(options);
    const first_of_month_jdn = j2d(j.jy, j.jm, 1);
    const first_weekday = jdnToWeekday(first_of_month_jdn);
    const offset = modFloor(@as(i64, first_weekday - week_starts_on), 7);
    const day_index = @as(i64, j.jd - 1);
    return @as(i32, @intCast(divFloor(day_index + offset, 7) + 1));
}

/// Returns the number of calendar weeks in the Jalali month of the given `DateTime` (`4`, `5`, or `6`).
pub fn getWeeksInMonth(dt: DateTime, options: WeekOptions?): i32? {
    if (!isValid(dt)) return null;
    const jdn = epochMsToJdn(dt.epoch_ms, dt.tz_offset_min);
    const j = d2j(jdn);
    const week_starts_on = resolveWeekStartsOn(options);
    const first_jdn = j2d(j.jy, j.jm, 1);
    const last_jdn = j2d(j.jy, j.jm, jalaaliMonthLength(j.jy, j.jm));
    const first_week_start = startOfWeekJdn(first_jdn, week_starts_on);
    const last_week_start = startOfWeekJdn(last_jdn, week_starts_on);
    return @as(i32, @intCast(divFloor(last_week_start - first_week_start, 7) + 1));
}

/// Returns the ISO week-numbering year of the given `DateTime` (in Jalali calendar).
pub fn getISOWeekYear(dt: DateTime): i32? {
    if (!isValid(dt)) return null;
    const jdn = epochMsToJdn(dt.epoch_ms, dt.tz_offset_min);
    return isoWeekYearFromJdn(jdn);
}

/// Returns the ISO week number (`1..53`) of the given `DateTime` (in Jalali calendar).
pub fn getISOWeek(dt: DateTime): i32? {
    if (!isValid(dt)) return null;
    const jdn = epochMsToJdn(dt.epoch_ms, dt.tz_offset_min);
    const iso_year = isoWeekYearFromJdn(jdn);
    const start_week = startOfISOWeekJdn(jdn);
    const start_year = startOfJalaliISOWeekYearJdn(iso_year);
    const diff_days = start_week - start_year;
    return @as(i32, @intCast(divFloor(diff_days, 7) + 1));
}

/// Returns the number of ISO weeks (`52` or `53`) in the ISO week-numbering year of the given `DateTime`.
pub fn getISOWeeksInYear(dt: DateTime): i32? {
    if (!isValid(dt)) return null;
    const jdn = epochMsToJdn(dt.epoch_ms, dt.tz_offset_min);
    const iso_year = isoWeekYearFromJdn(jdn);
    const this_year = startOfJalaliISOWeekYearJdn(iso_year);
    const next_year = startOfJalaliISOWeekYearJdn(iso_year + 1);
    return @as(i32, @intCast(divFloor(next_year - this_year, 7)));
}

// ============================================================================
// Interval Overlap & Extended Jalali Getters
// ============================================================================

/// Returns the number of days that overlap between two time intervals.
/// Matches `date-fns-jalali/getOverlappingDaysInIntervals.js` (returns `0` if non-overlapping or invalid).
pub fn getOverlappingDaysInIntervals(left: Interval, right: Interval): i64 {
    if (!isValid(left.start) || !isValid(left.end) || !isValid(right.start) || !isValid(right.end)) {
        return 0;
    }
    const left_start = minI64(left.start.epoch_ms, left.end.epoch_ms);
    const left_end = maxI64(left.start.epoch_ms, left.end.epoch_ms);
    const right_start = minI64(right.start.epoch_ms, right.end.epoch_ms);
    const right_end = maxI64(right.start.epoch_ms, right.end.epoch_ms);

    const is_overlapping = left_start < right_end && right_start < left_end;
    if (!is_overlapping) return 0;

    const overlap_start = maxI64(left_start, right_start);
    const overlap_end = minI64(left_end, right_end);
    const diff_ms = overlap_end - overlap_start;
    if (diff_ms <= 0) return 0;

    // Ceil(diff_ms / millisecondsInDay)
    return divFloor(diff_ms + millisecondsInDay - 1, millisecondsInDay);
}

/// Returns the Jalali `(jy, jm, jd)` (1-based `jm`, `jd`) tuple for a `DateTime`.
pub fn getJalaliParts(dt: DateTime): JalaaliParts {
    if (!isValid(dt)) return JalaaliParts{ .valid = false };
    const jdn = epochMsToJdn(dt.epoch_ms, dt.tz_offset_min);
    return d2j(jdn);
}

/// Returns the Gregorian `(gy, gm, gd)` (1-based `gm`, `gd`) tuple for a `DateTime`.
pub fn getGregorianParts(dt: DateTime): GregorianParts {
    if (!isValid(dt)) return GregorianParts{ .valid = false };
    const jdn = epochMsToJdn(dt.epoch_ms, dt.tz_offset_min);
    return d2g(jdn);
}

/// Returns the 0-based weekday index relative to `week_starts_on` (`0..6`).
/// For example, in `fa-IR` (`week_starts_on = 6`), Saturday -> `0`, Sunday -> `1`, ..., Friday -> `6`.
pub fn getLocalDayIndex(dt: DateTime, options: WeekOptions?): i32? {
    if (!isValid(dt)) return null;
    const jdn = epochMsToJdn(dt.epoch_ms, dt.tz_offset_min);
    const day = jdnToWeekday(jdn);
    const week_starts_on = resolveWeekStartsOn(options);
    return @as(i32, @intCast(modFloor(@as(i64, day - week_starts_on), 7)));
}

/// Returns the 1-based local day of week (`1..7`) relative to `week_starts_on`.
pub fn getLocalDayOfWeek(dt: DateTime, options: WeekOptions?): i32? {
    const idx = getLocalDayIndex(dt, options) ?? return null;
    return idx + 1;
}

/// Returns the number of remaining days in the current Jalali month after `dt` (`0..30`).
pub fn getRemainingDaysInMonth(dt: DateTime): i32? {
    if (!isValid(dt)) return null;
    const jdn = epochMsToJdn(dt.epoch_ms, dt.tz_offset_min);
    const j = d2j(jdn);
    return jalaaliMonthLength(j.jy, j.jm) - j.jd;
}

/// Returns the number of remaining days in the current Jalali year after `dt` (`0..365`).
pub fn getRemainingDaysInYear(dt: DateTime): i32? {
    if (!isValid(dt)) return null;
    const jdn = epochMsToJdn(dt.epoch_ms, dt.tz_offset_min);
    const j = d2j(jdn);
    return jalaliYearLength(j.jy) - jalaliDayOfYear(j.jm, j.jd);
}

/// Returns the Julian Day Number of the calendar date represented by `dt`, or `null` if invalid.
pub fn getJulianDay(dt: DateTime): i64? {
    if (!isValid(dt)) return null;
    return epochMsToJdn(dt.epoch_ms, dt.tz_offset_min);
}

/// Returns the Gregorian year of `dt`, or `null` if invalid.
pub fn getGregorianYear(dt: DateTime): i32? {
    if (!isValid(dt)) return null;
    return getGregorianParts(dt).gy;
}

/// Returns the 0-based Gregorian month (`0..11`) of `dt`, or `null` if invalid.
pub fn getGregorianMonth(dt: DateTime): i32? {
    if (!isValid(dt)) return null;
    return getGregorianParts(dt).gm - 1;
}

/// Returns the Gregorian day of month (`1..31`) of `dt`, or `null` if invalid.
pub fn getGregorianDate(dt: DateTime): i32? {
    if (!isValid(dt)) return null;
    return getGregorianParts(dt).gd;
}

/// Returns the 0-based era of the Jalali date (`1` = Anno Persico / بعد از هجرت for `year >= 1`, `0` = before Hijra for `year <= 0`).
pub fn getEra(dt: DateTime): i32? {
    if (!isValid(dt)) return null;
    const y = getYear(dt) ?? return null;
    return if (y >= 1) 1 else 0;
}

/// Returns the 12-hour clock hour (`1..12`) for `dt`, or `null` if invalid.
pub fn getHours12(dt: DateTime): i32? {
    const h = getHours(dt) ?? return null;
    const rem = @rem(h, 12);
    return if (rem == 0) 12 else rem;
}

/// Returns `true` if `dt` is in the PM half of the day (`hours >= 12`), or `null` if invalid.
pub fn isPM(dt: DateTime): bool? {
    const h = getHours(dt) ?? return null;
    return h >= 12;
}

/// Returns the total elapsed milliseconds since midnight (`0..86_399_999`) for `dt`, or `null` if invalid.
pub fn getMillisecondsOfDay(dt: DateTime): i64? {
    if (!isValid(dt)) return null;
    const adjusted = dt.epoch_ms + @as(i64, dt.tz_offset_min) * millisecondsInMinute;
    return modFloor(adjusted, millisecondsInDay);
}

/// Returns the total elapsed seconds since midnight (`0..86_399`) for `dt`, or `null` if invalid.
pub fn getSecondsOfDay(dt: DateTime): i32? {
    const ms = getMillisecondsOfDay(dt) ?? return null;
    return @as(i32, @intCast(divTrunc(ms, millisecondsInSecond)));
}

/// Returns the total elapsed minutes since midnight (`0..1_439`) for `dt`, or `null` if invalid.
pub fn getMinutesOfDay(dt: DateTime): i32? {
    const ms = getMillisecondsOfDay(dt) ?? return null;
    return @as(i32, @intCast(divTrunc(ms, millisecondsInMinute)));
}

/// Returns the Persian season index (`0` = Bahar/Spring, `1` = Tabestan/Summer, `2` = Paeez/Autumn, `3` = Zemestan/Winter).
/// In the Jalali calendar, seasons align cleanly with the 4 calendar quarters!
pub fn getSeason(dt: DateTime): i32? {
    const q = getQuarter(dt) ?? return null;
    return q - 1;
}

/// Returns the number of weeks in the Jalali week-numbering year of `dt` (`52` or `53`).
pub fn getWeeksInYear(dt: DateTime, options: WeekOptions?): i32? {
    if (!isValid(dt)) return null;
    const jdn = epochMsToJdn(dt.epoch_ms, dt.tz_offset_min);
    const week_starts_on = resolveWeekStartsOn(options);
    const first_week_contains_date = resolveFirstWeekContainsDate(options);
    const wy = weekYearFromJdn(jdn, week_starts_on, first_week_contains_date);
    const this_year = startOfJalaliWeekYearJdn(wy, week_starts_on, first_week_contains_date);
    const next_year = startOfJalaliWeekYearJdn(wy + 1, week_starts_on, first_week_contains_date);
    return @as(i32, @intCast(divFloor(next_year - this_year, 7)));
}
