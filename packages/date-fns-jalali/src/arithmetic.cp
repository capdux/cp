// Jalali calendar arithmetic (`add*`, `sub*`) and unit conversion functions.
// Ported from date-fns-jalali@4.4.0-2 (add*.js, sub*.js, *To*.js).

const std = @import("std");
import {
    DateTime,
    Duration,
    FullJalaliParts,
    daysInWeek,
    daysInYear,
    millisecondsInDay,
    millisecondsInHour,
    millisecondsInMinute,
    millisecondsInSecond,
    millisecondsInWeek,
    minutesInDay,
    minutesInHour,
    minutesInMonth,
    minutesInYear,
    monthsInQuarter,
    monthsInYear,
    quartersInYear,
    secondsInDay,
    secondsInHour,
    secondsInMinute,
    secondsInMonth,
    secondsInQuarter,
    secondsInWeek,
    secondsInYear,
    isValid,
    invalidDate,
    toDate,
    fromEpochMsWithOffset,
    fromJalaliWithOffset,
    decomposeJalali,
    epochMsToJdn,
    epochMsToTimeParts,
    jdnAndTimeToEpochMs,
    jdnToWeekday,
    j2d,
    d2j,
    normalizeMonth,
    jalaaliMonthLength,
    divTrunc,
    divFloor,
    minI32,
    absI64,
    signI64,
} from "./core.cp";
import {
    getISOWeekYear,
    getDay,
} from "./getters.cp";
import {
    setISOWeekYear,
} from "./setters.cp";

// ============================================================================
// Addition Functions (add*)
// ============================================================================

/// Adds the specified number of milliseconds to the given `DateTime`.
///
/// Matches `date-fns-jalali/addMilliseconds.js`:
/// - Returns an invalid `DateTime` if the input is invalid or the result overflows `[minTime, maxTime]`.
/// - Preserves the `tz_offset_min` of the input `DateTime`.
pub fn addMilliseconds(dt: DateTime, amount: i64): DateTime {
    if (!isValid(dt)) return invalidDate();
    if (amount == 0) return toDate(dt);
    const sum = @addWithOverflow(dt.epoch_ms, amount);
    if (sum[1] != 0) return invalidDate();
    return fromEpochMsWithOffset(sum[0], dt.tz_offset_min);
}

/// Adds the specified number of seconds to the given `DateTime`.
///
/// Matches `date-fns-jalali/addSeconds.js`.
pub fn addSeconds(dt: DateTime, amount: i64): DateTime {
    if (!isValid(dt)) return invalidDate();
    if (amount == 0) return toDate(dt);
    const delta = @mulWithOverflow(amount, millisecondsInSecond);
    if (delta[1] != 0) return invalidDate();
    return addMilliseconds(dt, delta[0]);
}

/// Adds the specified number of minutes to the given `DateTime`.
///
/// Matches `date-fns-jalali/addMinutes.js`.
pub fn addMinutes(dt: DateTime, amount: i64): DateTime {
    if (!isValid(dt)) return invalidDate();
    if (amount == 0) return toDate(dt);
    const delta = @mulWithOverflow(amount, millisecondsInMinute);
    if (delta[1] != 0) return invalidDate();
    return addMilliseconds(dt, delta[0]);
}

/// Adds the specified number of hours to the given `DateTime`.
///
/// Matches `date-fns-jalali/addHours.js`.
pub fn addHours(dt: DateTime, amount: i64): DateTime {
    if (!isValid(dt)) return invalidDate();
    if (amount == 0) return toDate(dt);
    const delta = @mulWithOverflow(amount, millisecondsInHour);
    if (delta[1] != 0) return invalidDate();
    return addMilliseconds(dt, delta[0]);
}

/// Adds the specified number of calendar days to the given `DateTime`.
///
/// Preserves wall-clock time-of-day (hours, minutes, seconds, milliseconds) and timezone offset.
/// Matches `date-fns-jalali/addDays.js`.
pub fn addDays(dt: DateTime, amount: i64): DateTime {
    if (!isValid(dt)) return invalidDate();
    if (amount == 0) return toDate(dt);
    const jdn = epochMsToJdn(dt.epoch_ms, dt.tz_offset_min);
    const t = epochMsToTimeParts(dt.epoch_ms, dt.tz_offset_min);
    const target_jdn = jdn + amount;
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

/// Adds the specified number of weeks (`amount * 7` days) to the given `DateTime`.
///
/// Matches `date-fns-jalali/addWeeks.js`.
pub fn addWeeks(dt: DateTime, amount: i64): DateTime {
    if (!isValid(dt)) return invalidDate();
    if (amount == 0) return toDate(dt);
    return addDays(dt, amount * 7);
}

/// Adds the specified number of business days (skipping Saturdays and Sundays, matching upstream
/// `date-fns-jalali/addBusinessDays.js`) to the given `DateTime`.
///
/// Behavior:
/// - If `amount == 0`, returns a clone of `dt`.
/// - If `dt` starts on Saturday or Sunday and `amount > 0`, advances to Monday as the 1st business day.
/// - If `dt` starts on Saturday or Sunday and `amount < 0`, steps back to Friday as the -1st business day.
pub fn addBusinessDays(dt: DateTime, amount: i64): DateTime {
    if (!isValid(dt)) return invalidDate();
    if (amount == 0) return toDate(dt);

    const started_on_weekend = isSaturdayOrSunday(dt);
    const sign: i64 = if (amount < 0) -1 else 1;
    const full_weeks: i64 = divTrunc(amount, 5);
    let result = addDays(dt, full_weeks * 7);

    let rest_days: i64 = absI64(@rem(amount, 5));
    while (rest_days > 0) {
        result = addDays(result, sign);
        if (!isSaturdayOrSunday(result)) {
            rest_days -= 1;
        }
    }

    if (started_on_weekend && isSaturdayOrSunday(result)) {
        const wd = getDay(result) ?? return invalidDate();
        if (wd == 6) {
            // Saturday -> skip to Friday (-1) or Monday (+2)
            result = addDays(result, if (sign < 0) -1 else 2);
        } else if (wd == 0) {
            // Sunday -> skip to Friday (-2) or Monday (+1)
            result = addDays(result, if (sign < 0) -2 else 1);
        }
    }

    return result;
}

/// Helper checking Saturday (6) or Sunday (0) matching `date-fns-jalali/isWeekend.js`.
fn isSaturdayOrSunday(dt: DateTime): bool {
    const d = getDay(dt) ?? return false;
    return d == 0 || d == 6;
}

/// Adds the specified number of Iranian business days (skipping Thursdays and Fridays) to `dt`.
/// Useful for Iranian government/banking schedules where the weekend is Thursday-Friday.
pub fn addIranianBusinessDays(dt: DateTime, amount: i64): DateTime {
    if (!isValid(dt)) return invalidDate();
    if (amount == 0) return toDate(dt);

    const sign: i64 = if (amount < 0) -1 else 1;
    let remaining: i64 = absI64(amount);
    let current = toDate(dt);

    while (remaining > 0) {
        current = addDays(current, sign);
        const wd = getDay(current) ?? return invalidDate();
        // Skip Thursday (4) and Friday (5)
        if (wd != 4 && wd != 5) {
            remaining -= 1;
        }
    }
    return current;
}

/// Adds the specified number of Jalali months to the given `DateTime`.
///
/// Handles Jalali month length boundaries cleanly:
/// - Months 1..6 (Farvardin..Shahrivar) have 31 days.
/// - Months 7..11 (Mehr..Bahman) have 30 days.
/// - Month 12 (Esfand) has 30 days in leap years (e.g., 1399, 1403) and 29 days otherwise.
/// - If the source day exceeds the target month's length (e.g. Farvardin 31 + 6 months -> Mehr 30,
///   or Farvardin 31 + 11 months -> Esfand 29/30), the day is clamped to the last day of the target month.
/// Matches `date-fns-jalali/addMonths.js`.
pub fn addMonths(dt: DateTime, amount: i64): DateTime {
    if (!isValid(dt)) return invalidDate();
    if (amount == 0) return toDate(dt);

    const p = decomposeJalali(dt);
    // p.month is 0-based (0..11), normalizeMonth takes 1-based month
    const total_month_1based: i64 = @as(i64, p.month + 1) + amount;
    const year_delta = divFloor(total_month_1based - 1, 12);
    const norm_month_1based = @as(i32, @intCast((total_month_1based - 1) - year_delta * 12 + 1));
    const target_year = @as(i32, @intCast(@as(i64, p.year) + year_delta));

    const max_day = jalaaliMonthLength(target_year, norm_month_1based);
    const clamped_day = minI32(p.day, max_day);

    return fromJalaliWithOffset(
        target_year,
        norm_month_1based - 1,
        clamped_day,
        p.hours,
        p.minutes,
        p.seconds,
        p.milliseconds,
        dt.tz_offset_min,
    );
}

/// Adds the specified number of Jalali quarters (`amount * 3` months) to the given `DateTime`.
///
/// Matches `date-fns-jalali/addQuarters.js`.
pub fn addQuarters(dt: DateTime, amount: i64): DateTime {
    if (!isValid(dt)) return invalidDate();
    if (amount == 0) return toDate(dt);
    return addMonths(dt, amount * 3);
}

/// Adds the specified number of Jalali years (`amount * 12` months) to the given `DateTime`.
///
/// Clamps Esfand 30 of a leap year to Esfand 29 when moving to a non-leap year.
/// Matches `date-fns-jalali/addYears.js`.
pub fn addYears(dt: DateTime, amount: i64): DateTime {
    if (!isValid(dt)) return invalidDate();
    if (amount == 0) return toDate(dt);
    return addMonths(dt, amount * 12);
}

/// Adds the specified number of ISO week-numbering years (in Jalali calendar) to `dt`.
///
/// Matches `date-fns-jalali/addISOWeekYears.js`.
pub fn addISOWeekYears(dt: DateTime, amount: i64): DateTime {
    if (!isValid(dt)) return invalidDate();
    if (amount == 0) return toDate(dt);
    const current = getISOWeekYear(dt) ?? return invalidDate();
    return setISOWeekYear(dt, @as(i32, @intCast(@as(i64, current) + amount)));
}

/// Adds the specified `Duration` (years, months, weeks, days, hours, minutes, seconds) to `dt`.
///
/// Applies units in canonical `date-fns-jalali/add.js` order:
/// 1. years + months (via `addMonths`)
/// 2. weeks + days (via `addDays`)
/// 3. hours + minutes + seconds (via `addMilliseconds`)
pub fn add(dt: DateTime, duration: Duration): DateTime {
    if (!isValid(dt)) return invalidDate();

    let current = toDate(dt);
    const total_months = duration.months + duration.years * 12;
    if (total_months != 0) {
        current = addMonths(current, total_months);
        if (!isValid(current)) return invalidDate();
    }

    const total_days = duration.days + duration.weeks * 7;
    if (total_days != 0) {
        current = addDays(current, total_days);
        if (!isValid(current)) return invalidDate();
    }

    const total_ms = duration.hours * millisecondsInHour +
        duration.minutes * millisecondsInMinute +
        duration.seconds * millisecondsInSecond;
    if (total_ms != 0) {
        current = addMilliseconds(current, total_ms);
    }

    return current;
}

// ============================================================================
// Subtraction Functions (sub*)
// ============================================================================

/// Subtracts the specified number of milliseconds from the given `DateTime`.
/// Matches `date-fns-jalali/subMilliseconds.js`.
pub fn subMilliseconds(dt: DateTime, amount: i64): DateTime {
    return addMilliseconds(dt, -amount);
}

/// Subtracts the specified number of seconds from the given `DateTime`.
/// Matches `date-fns-jalali/subSeconds.js`.
pub fn subSeconds(dt: DateTime, amount: i64): DateTime {
    return addSeconds(dt, -amount);
}

/// Subtracts the specified number of minutes from the given `DateTime`.
/// Matches `date-fns-jalali/subMinutes.js`.
pub fn subMinutes(dt: DateTime, amount: i64): DateTime {
    return addMinutes(dt, -amount);
}

/// Subtracts the specified number of hours from the given `DateTime`.
/// Matches `date-fns-jalali/subHours.js`.
pub fn subHours(dt: DateTime, amount: i64): DateTime {
    return addHours(dt, -amount);
}

/// Subtracts the specified number of calendar days from the given `DateTime`.
/// Matches `date-fns-jalali/subDays.js`.
pub fn subDays(dt: DateTime, amount: i64): DateTime {
    return addDays(dt, -amount);
}

/// Subtracts the specified number of business days from the given `DateTime`.
/// Matches `date-fns-jalali/subBusinessDays.js`.
pub fn subBusinessDays(dt: DateTime, amount: i64): DateTime {
    return addBusinessDays(dt, -amount);
}

/// Subtracts the specified number of Iranian business days (skipping Thu/Fri) from `dt`.
pub fn subIranianBusinessDays(dt: DateTime, amount: i64): DateTime {
    return addIranianBusinessDays(dt, -amount);
}

/// Subtracts the specified number of weeks from the given `DateTime`.
/// Matches `date-fns-jalali/subWeeks.js`.
pub fn subWeeks(dt: DateTime, amount: i64): DateTime {
    return addWeeks(dt, -amount);
}

/// Subtracts the specified number of Jalali months from the given `DateTime`.
/// Clamps day to target Jalali month length. Matches `date-fns-jalali/subMonths.js`.
pub fn subMonths(dt: DateTime, amount: i64): DateTime {
    return addMonths(dt, -amount);
}

/// Subtracts the specified number of Jalali quarters from the given `DateTime`.
/// Matches `date-fns-jalali/subQuarters.js`.
pub fn subQuarters(dt: DateTime, amount: i64): DateTime {
    return addQuarters(dt, -amount);
}

/// Subtracts the specified number of Jalali years from the given `DateTime`.
/// Matches `date-fns-jalali/subYears.js`.
pub fn subYears(dt: DateTime, amount: i64): DateTime {
    return addYears(dt, -amount);
}

/// Subtracts the specified number of ISO week-numbering years from the given `DateTime`.
/// Matches `date-fns-jalali/subISOWeekYears.js`.
pub fn subISOWeekYears(dt: DateTime, amount: i64): DateTime {
    return addISOWeekYears(dt, -amount);
}

/// Subtracts the specified `Duration` from the given `DateTime`.
/// Matches `date-fns-jalali/sub.js`.
pub fn sub(dt: DateTime, duration: Duration): DateTime {
    if (!isValid(dt)) return invalidDate();

    let current = toDate(dt);
    const total_months = duration.months + duration.years * 12;
    if (total_months != 0) {
        current = subMonths(current, total_months);
        if (!isValid(current)) return invalidDate();
    }

    const total_days = duration.days + duration.weeks * 7;
    if (total_days != 0) {
        current = subDays(current, total_days);
        if (!isValid(current)) return invalidDate();
    }

    const total_ms = duration.hours * millisecondsInHour +
        duration.minutes * millisecondsInMinute +
        duration.seconds * millisecondsInSecond;
    if (total_ms != 0) {
        current = subMilliseconds(current, total_ms);
    }

    return current;
}

// ============================================================================
// Unit Conversion Functions (*To*)
// All integer divisions match date-fns-jalali's Math.trunc semantics.
// ============================================================================

/// Converts a number of days to full weeks (`trunc(days / 7)`).
/// Matches `date-fns-jalali/daysToWeeks.js`.
pub fn daysToWeeks(days: i64): i64 {
    return divTrunc(days, daysInWeek);
}

/// Converts a number of weeks to days (`weeks * 7`).
/// Matches `date-fns-jalali/weeksToDays.js`.
pub fn weeksToDays(weeks: i64): i64 {
    return weeks * daysInWeek;
}

/// Converts a number of hours to milliseconds (`hours * 3_600_000`).
/// Matches `date-fns-jalali/hoursToMilliseconds.js`.
pub fn hoursToMilliseconds(hours: i64): i64 {
    return hours * millisecondsInHour;
}

/// Converts a number of hours to minutes (`hours * 60`).
/// Matches `date-fns-jalali/hoursToMinutes.js`.
pub fn hoursToMinutes(hours: i64): i64 {
    return hours * minutesInHour;
}

/// Converts a number of hours to seconds (`hours * 3_600`).
/// Matches `date-fns-jalali/hoursToSeconds.js`.
pub fn hoursToSeconds(hours: i64): i64 {
    return hours * secondsInHour;
}

/// Converts a number of milliseconds to full hours (`trunc(ms / 3_600_000)`).
/// Matches `date-fns-jalali/millisecondsToHours.js`.
pub fn millisecondsToHours(milliseconds: i64): i64 {
    return divTrunc(milliseconds, millisecondsInHour);
}

/// Converts a number of milliseconds to full minutes (`trunc(ms / 60_000)`).
/// Matches `date-fns-jalali/millisecondsToMinutes.js`.
pub fn millisecondsToMinutes(milliseconds: i64): i64 {
    return divTrunc(milliseconds, millisecondsInMinute);
}

/// Converts a number of milliseconds to full seconds (`trunc(ms / 1_000)`).
/// Matches `date-fns-jalali/millisecondsToSeconds.js`.
pub fn millisecondsToSeconds(milliseconds: i64): i64 {
    return divTrunc(milliseconds, millisecondsInSecond);
}

/// Converts a number of minutes to full hours (`trunc(minutes / 60)`).
/// Matches `date-fns-jalali/minutesToHours.js`.
pub fn minutesToHours(minutes: i64): i64 {
    return divTrunc(minutes, minutesInHour);
}

/// Converts a number of minutes to milliseconds (`minutes * 60_000`).
/// Matches `date-fns-jalali/minutesToMilliseconds.js`.
pub fn minutesToMilliseconds(minutes: i64): i64 {
    return minutes * millisecondsInMinute;
}

/// Converts a number of minutes to seconds (`minutes * 60`).
/// Matches `date-fns-jalali/minutesToSeconds.js`.
pub fn minutesToSeconds(minutes: i64): i64 {
    return minutes * secondsInMinute;
}

/// Converts a number of months to full quarters (`trunc(months / 3)`).
/// Matches `date-fns-jalali/monthsToQuarters.js`.
pub fn monthsToQuarters(months: i64): i64 {
    return divTrunc(months, monthsInQuarter);
}

/// Converts a number of months to full years (`trunc(months / 12)`).
/// Matches `date-fns-jalali/monthsToYears.js`.
pub fn monthsToYears(months: i64): i64 {
    return divTrunc(months, monthsInYear);
}

/// Converts a number of quarters to months (`quarters * 3`).
/// Matches `date-fns-jalali/quartersToMonths.js`.
pub fn quartersToMonths(quarters: i64): i64 {
    return quarters * monthsInQuarter;
}

/// Converts a number of quarters to full years (`trunc(quarters / 4)`).
/// Matches `date-fns-jalali/quartersToYears.js`.
pub fn quartersToYears(quarters: i64): i64 {
    return divTrunc(quarters, quartersInYear);
}

/// Converts a number of seconds to full hours (`trunc(seconds / 3_600)`).
/// Matches `date-fns-jalali/secondsToHours.js`.
pub fn secondsToHours(seconds: i64): i64 {
    return divTrunc(seconds, secondsInHour);
}

/// Converts a number of seconds to milliseconds (`seconds * 1_000`).
/// Matches `date-fns-jalali/secondsToMilliseconds.js`.
pub fn secondsToMilliseconds(seconds: i64): i64 {
    return seconds * millisecondsInSecond;
}

/// Converts a number of seconds to full minutes (`trunc(seconds / 60)`).
/// Matches `date-fns-jalali/secondsToMinutes.js`.
pub fn secondsToMinutes(seconds: i64): i64 {
    return divTrunc(seconds, secondsInMinute);
}

/// Converts a number of years to days (`trunc(years * 365.2425)`).
/// Matches `date-fns-jalali/yearsToDays.js`.
pub fn yearsToDays(years: i64): i64 {
    const val = @as(f64, @floatFromInt(years)) * daysInYear;
    return @as(i64, @intFromFloat(@trunc(val)));
}

/// Converts a number of years to months (`years * 12`).
/// Matches `date-fns-jalali/yearsToMonths.js`.
pub fn yearsToMonths(years: i64): i64 {
    return years * monthsInYear;
}

/// Converts a number of years to quarters (`years * 4`).
/// Matches `date-fns-jalali/yearsToQuarters.js`.
pub fn yearsToQuarters(years: i64): i64 {
    return years * quartersInYear;
}

/// Converts a `Duration` object into total milliseconds (using average year/month lengths for
/// `years` and `months`, matching `date-fns-jalali/milliseconds.js`).
pub fn milliseconds(duration: Duration): i64 {
    let total_days: f64 = 0.0;
    if (duration.years != 0) {
        total_days += @as(f64, @floatFromInt(duration.years)) * daysInYear;
    }
    if (duration.months != 0) {
        total_days += @as(f64, @floatFromInt(duration.months)) * (daysInYear / 12.0);
    }
    if (duration.weeks != 0) {
        total_days += @as(f64, @floatFromInt(duration.weeks)) * 7.0;
    }
    if (duration.days != 0) {
        total_days += @as(f64, @floatFromInt(duration.days));
    }

    let total_seconds: f64 = total_days * 86400.0;
    total_seconds += @as(f64, @floatFromInt(duration.hours)) * 3600.0;
    total_seconds += @as(f64, @floatFromInt(duration.minutes)) * 60.0;
    total_seconds += @as(f64, @floatFromInt(duration.seconds));

    return @as(i64, @intFromFloat(@trunc(total_seconds * 1000.0)));
}

/// Converts a number of days to milliseconds (`days * 86_400_000`).
pub fn daysToMilliseconds(days: i64): i64 {
    return days * millisecondsInDay;
}

/// Converts a number of days to seconds (`days * 86_400`).
pub fn daysToSeconds(days: i64): i64 {
    return days * secondsInDay;
}

/// Converts a number of days to minutes (`days * 1_440`).
pub fn daysToMinutes(days: i64): i64 {
    return days * minutesInDay;
}

/// Converts a number of days to hours (`days * 24`).
pub fn daysToHours(days: i64): i64 {
    return days * 24;
}

/// Converts a number of weeks to milliseconds (`weeks * 604_800_000`).
pub fn weeksToMilliseconds(weeks: i64): i64 {
    return weeks * millisecondsInWeek;
}

/// Converts a number of milliseconds to full days (`trunc(ms / 86_400_000)`).
pub fn millisecondsToDays(ms: i64): i64 {
    return divTrunc(ms, millisecondsInDay);
}

/// Converts a number of milliseconds to full weeks (`trunc(ms / 604_800_000)`).
pub fn millisecondsToWeeks(ms: i64): i64 {
    return divTrunc(ms, millisecondsInWeek);
}
