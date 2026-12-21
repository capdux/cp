// Interval iterators (`each*`), `interval` constructor, `intlFormat`, and `intlFormatDistance`.
// Ported from date-fns-jalali@4.4.0-2 (each*.js, interval.js, intlFormat.js, intlFormatDistance.js).

const std = @import("std");
import {
    DateTime,
    Interval,
    WeekOptions,
    StepOptions,
    LocaleCode,
    DateFnsError,
    isValid,
    toDate,
    invalidDate,
    decomposeJalali,
    resolveLocale,
    appendZeroPadded,
    absI64,
    divTrunc,
} from "./core.cp";
import {
    getYear,
    getMonth,
    getDate,
    getDay,
    getQuarter,
} from "./getters.cp";
import {
    addMinutes,
    addHours,
    addDays,
    addWeeks,
    addMonths,
    addQuarters,
    addYears,
} from "./arithmetic.cp";
import {
    startOfMinute,
    startOfHour,
    startOfDay,
    startOfWeek,
    startOfMonth,
    startOfQuarter,
    startOfYear,
    endOfMonth,
    endOfYear,
} from "./boundaries.cp";
import {
    differenceInSeconds,
    differenceInMinutes,
    differenceInHours,
    differenceInCalendarDays,
    differenceInCalendarWeeks,
    differenceInCalendarMonths,
    differenceInCalendarQuarters,
    differenceInCalendarYears,
} from "./differences.cp";
import {
    isWeekend,
    isSaturday,
    isSunday,
} from "./predicates.cp";
import {
    LocaleWidth,
    localizeMonth,
    localizeDay,
    toPersianDigits,
} from "./locale.cp";

// ============================================================================
// Interval Constructor & Options
// ============================================================================

/// Options for `interval(start, end, options)`.
pub struct IntervalOptions {
    pub assert_positive: bool = false,
}

/// Creates a validated `Interval` from `start` and `end`.
/// Returns `DateFnsError.InvalidDate` if either endpoint is invalid, or
/// `DateFnsError.InvalidInterval` if `assert_positive == true` and `start > end`.
pub fn interval(start: DateTime, end: DateTime, options: IntervalOptions?): Interval! {
    if (!isValid(start) || !isValid(end)) {
        return error.InvalidDate;
    }
    const assert_pos = if (o := options) o.assert_positive else false;
    if (assert_pos && start.epoch_ms > end.epoch_ms) {
        return error.InvalidInterval;
    }
    return Interval{
        .start = toDate(start),
        .end = toDate(end),
    };
}

/// Combined options for `eachWeekOfInterval`.
pub struct EachWeekOptions {
    pub week_starts_on: i32? = null,
    pub locale: LocaleCode? = null,
    pub step: i64 = 1,
}

// ============================================================================
// each* Interval Iterators (Jalali Calendar)
// ============================================================================

/// Returns an allocated slice of `DateTime` values for every day in `iv` (inclusive).
/// Supports forward (`start <= end`), reversed (`start > end`), and custom positive `step`.
/// Matches `date-fns-jalali/eachDayOfInterval.js`.
pub fn eachDayOfInterval(
    allocator: std.mem.Allocator,
    iv: Interval,
    options: StepOptions?,
): ([]DateTime)! {
    if (!isValid(iv.start) || !isValid(iv.end)) return error.InvalidDate;
    const step_raw = if (o := options) o.step else 1;
    if (step_raw == 0) return error.InvalidStep;

    let out = std.ArrayList(DateTime).empty;
    errdefer out.deinit(allocator);

    const reversed = iv.start.epoch_ms > iv.end.epoch_ms;
    const step: i64 = if (reversed) -absI64(step_raw) else absI64(step_raw);

    let cursor = startOfDay(iv.start);
    const end_time = startOfDay(iv.end).epoch_ms;

    while (if (reversed) cursor.epoch_ms >= end_time else cursor.epoch_ms <= end_time) {
        try out.append(allocator, cursor);
        cursor = addDays(cursor, step);
        if (!isValid(cursor)) break;
    }
    return try out.toOwnedSlice(allocator);
}

/// Returns an allocated slice of `DateTime` values for the start of each week in `iv`.
/// Matches `date-fns-jalali/eachWeekOfInterval.js`.
pub fn eachWeekOfInterval(
    allocator: std.mem.Allocator,
    iv: Interval,
    options: EachWeekOptions?,
): ([]DateTime)! {
    if (!isValid(iv.start) || !isValid(iv.end)) return error.InvalidDate;
    let step_raw: i64 = 1;
    let week_opts: WeekOptions? = null;
    if (o := options) {
        step_raw = o.step;
        week_opts = WeekOptions{
            .week_starts_on = o.week_starts_on,
            .locale = o.locale,
        };
    }
    if (step_raw == 0) return error.InvalidStep;

    let out = std.ArrayList(DateTime).empty;
    errdefer out.deinit(allocator);

    const reversed = iv.start.epoch_ms > iv.end.epoch_ms;
    const step: i64 = if (reversed) -absI64(step_raw) else absI64(step_raw);

    let cursor = startOfWeek(iv.start, week_opts);
    const end_time = startOfWeek(iv.end, week_opts).epoch_ms;

    while (if (reversed) cursor.epoch_ms >= end_time else cursor.epoch_ms <= end_time) {
        try out.append(allocator, cursor);
        cursor = addWeeks(cursor, step);
        if (!isValid(cursor)) break;
    }
    return try out.toOwnedSlice(allocator);
}

/// Returns an allocated slice of `DateTime` values for the start of each Jalali month in `iv`.
/// Matches `date-fns-jalali/eachMonthOfInterval.js`.
pub fn eachMonthOfInterval(
    allocator: std.mem.Allocator,
    iv: Interval,
    options: StepOptions?,
): ([]DateTime)! {
    if (!isValid(iv.start) || !isValid(iv.end)) return error.InvalidDate;
    const step_raw = if (o := options) o.step else 1;
    if (step_raw == 0) return error.InvalidStep;

    let out = std.ArrayList(DateTime).empty;
    errdefer out.deinit(allocator);

    const reversed = iv.start.epoch_ms > iv.end.epoch_ms;
    const step: i64 = if (reversed) -absI64(step_raw) else absI64(step_raw);

    let cursor = startOfMonth(iv.start);
    const end_time = startOfMonth(iv.end).epoch_ms;

    while (if (reversed) cursor.epoch_ms >= end_time else cursor.epoch_ms <= end_time) {
        try out.append(allocator, cursor);
        cursor = addMonths(cursor, step);
        if (!isValid(cursor)) break;
    }
    return try out.toOwnedSlice(allocator);
}

/// Returns an allocated slice of `DateTime` values for the start of each Jalali quarter in `iv`.
/// Matches `date-fns-jalali/eachQuarterOfInterval.js`.
pub fn eachQuarterOfInterval(
    allocator: std.mem.Allocator,
    iv: Interval,
    options: StepOptions?,
): ([]DateTime)! {
    if (!isValid(iv.start) || !isValid(iv.end)) return error.InvalidDate;
    const step_raw = if (o := options) o.step else 1;
    if (step_raw == 0) return error.InvalidStep;

    let out = std.ArrayList(DateTime).empty;
    errdefer out.deinit(allocator);

    const reversed = iv.start.epoch_ms > iv.end.epoch_ms;
    const step: i64 = if (reversed) -absI64(step_raw) else absI64(step_raw);

    let cursor = startOfQuarter(iv.start);
    const end_time = startOfQuarter(iv.end).epoch_ms;

    while (if (reversed) cursor.epoch_ms >= end_time else cursor.epoch_ms <= end_time) {
        try out.append(allocator, cursor);
        cursor = addQuarters(cursor, step);
        if (!isValid(cursor)) break;
    }
    return try out.toOwnedSlice(allocator);
}

/// Returns an allocated slice of `DateTime` values for the start of each Jalali year in `iv`.
/// Matches `date-fns-jalali/eachYearOfInterval.js`.
pub fn eachYearOfInterval(
    allocator: std.mem.Allocator,
    iv: Interval,
    options: StepOptions?,
): ([]DateTime)! {
    if (!isValid(iv.start) || !isValid(iv.end)) return error.InvalidDate;
    const step_raw = if (o := options) o.step else 1;
    if (step_raw == 0) return error.InvalidStep;

    let out = std.ArrayList(DateTime).empty;
    errdefer out.deinit(allocator);

    const reversed = iv.start.epoch_ms > iv.end.epoch_ms;
    const step: i64 = if (reversed) -absI64(step_raw) else absI64(step_raw);

    let cursor = startOfYear(iv.start);
    const end_time = startOfYear(iv.end).epoch_ms;

    while (if (reversed) cursor.epoch_ms >= end_time else cursor.epoch_ms <= end_time) {
        try out.append(allocator, cursor);
        cursor = addYears(cursor, step);
        if (!isValid(cursor)) break;
    }
    return try out.toOwnedSlice(allocator);
}

/// Returns an allocated slice of `DateTime` values for the start of each hour in `iv`.
/// Matches `date-fns-jalali/eachHourOfInterval.js`.
pub fn eachHourOfInterval(
    allocator: std.mem.Allocator,
    iv: Interval,
    options: StepOptions?,
): ([]DateTime)! {
    if (!isValid(iv.start) || !isValid(iv.end)) return error.InvalidDate;
    const step_raw = if (o := options) o.step else 1;
    if (step_raw == 0) return error.InvalidStep;

    let out = std.ArrayList(DateTime).empty;
    errdefer out.deinit(allocator);

    const reversed = iv.start.epoch_ms > iv.end.epoch_ms;
    const step: i64 = if (reversed) -absI64(step_raw) else absI64(step_raw);

    let cursor = startOfHour(iv.start);
    const end_time = startOfHour(iv.end).epoch_ms;

    while (if (reversed) cursor.epoch_ms >= end_time else cursor.epoch_ms <= end_time) {
        try out.append(allocator, cursor);
        cursor = addHours(cursor, step);
        if (!isValid(cursor)) break;
    }
    return try out.toOwnedSlice(allocator);
}

/// Returns an allocated slice of `DateTime` values for the start of each minute in `iv`.
/// Matches `date-fns-jalali/eachMinuteOfInterval.js`.
pub fn eachMinuteOfInterval(
    allocator: std.mem.Allocator,
    iv: Interval,
    options: StepOptions?,
): ([]DateTime)! {
    if (!isValid(iv.start) || !isValid(iv.end)) return error.InvalidDate;
    const step_raw = if (o := options) o.step else 1;
    if (step_raw == 0) return error.InvalidStep;

    let out = std.ArrayList(DateTime).empty;
    errdefer out.deinit(allocator);

    const reversed = iv.start.epoch_ms > iv.end.epoch_ms;
    const step: i64 = if (reversed) -absI64(step_raw) else absI64(step_raw);

    let cursor = startOfMinute(iv.start);
    const end_time = startOfMinute(iv.end).epoch_ms;

    while (if (reversed) cursor.epoch_ms >= end_time else cursor.epoch_ms <= end_time) {
        try out.append(allocator, cursor);
        cursor = addMinutes(cursor, step);
        if (!isValid(cursor)) break;
    }
    return try out.toOwnedSlice(allocator);
}

/// Returns all weekend days (Saturday & Sunday, matching `date-fns-jalali/eachWeekendOfInterval.js`)
/// within the specified `Interval`.
pub fn eachWeekendOfInterval(allocator: std.mem.Allocator, iv: Interval): ([]DateTime)! {
    if (!isValid(iv.start) || !isValid(iv.end)) return error.InvalidDate;
    const all_days = try eachDayOfInterval(allocator, iv, null);
    defer { unsafe { allocator.free(all_days); } }

    let out = std.ArrayList(DateTime).empty;
    errdefer out.deinit(allocator);

    let i: usize = 0;
    while (i < all_days.len) : (i += 1) {
        if (isWeekend(all_days[i])) {
            try out.append(allocator, all_days[i]);
        }
    }
    return try out.toOwnedSlice(allocator);
}

/// Returns all weekend days in the Jalali month of `dt`.
/// Matches `date-fns-jalali/eachWeekendOfMonth.js`.
pub fn eachWeekendOfMonth(allocator: std.mem.Allocator, dt: DateTime): ([]DateTime)! {
    if (!isValid(dt)) return error.InvalidDate;
    return try eachWeekendOfInterval(allocator, Interval{
        .start = startOfMonth(dt),
        .end = endOfMonth(dt),
    });
}

/// Returns all weekend days in the Jalali year of `dt`.
/// Matches `date-fns-jalali/eachWeekendOfYear.js`.
pub fn eachWeekendOfYear(allocator: std.mem.Allocator, dt: DateTime): ([]DateTime)! {
    if (!isValid(dt)) return error.InvalidDate;
    return try eachWeekendOfInterval(allocator, Interval{
        .start = startOfYear(dt),
        .end = endOfYear(dt),
    });
}

// ============================================================================
// intlFormat & intlFormatDistance (Intl.DateTimeFormat / Intl.RelativeTimeFormat style)
// ============================================================================

/// Style preset for `intlFormat`.
pub enum IntlStyle {
    None,
    Full,
    Long,
    Medium,
    Short,
}

/// Options for `intlFormat`.
pub struct IntlFormatOptions {
    pub locale: LocaleCode? = null,
    pub date_style: IntlStyle = IntlStyle.None,
    pub time_style: IntlStyle = IntlStyle.None,
    pub include_weekday: bool = false,
    pub include_year: bool = true,
    pub include_month: bool = true,
    pub include_day: bool = true,
    pub include_time: bool = false,
    pub month_width: LocaleWidth = LocaleWidth.Wide,
    pub persian_digits: bool = false,
}

/// Formats a Jalali `DateTime` in `Intl.DateTimeFormat` style for `fa-IR` or `en-US`.
/// Matches `date-fns-jalali/intlFormat.js`.
pub fn intlFormat(
    allocator: std.mem.Allocator,
    dt: DateTime,
    options: IntlFormatOptions?,
): ([]u8)! {
    if (!isValid(dt)) return error.InvalidDate;
    const opts = options ?? IntlFormatOptions{};
    const loc = resolveLocale(opts.locale);
    const p = decomposeJalali(dt);

    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);

    if (opts.date_style != IntlStyle.None) {
        switch (opts.date_style) {
            IntlStyle.Short => {
                try appendZeroPadded(&out, allocator, p.year, 4);
                try out.append(allocator, '/');
                try appendZeroPadded(&out, allocator, p.month + 1, 2);
                try out.append(allocator, '/');
                try appendZeroPadded(&out, allocator, p.day, 2);
            },
            IntlStyle.Medium => {
                const mname = localizeMonth(loc, p.month, LocaleWidth.Abbreviated);
                if (loc == LocaleCode.FaIR) {
                    try appendZeroPadded(&out, allocator, p.day, 1);
                    try out.append(allocator, ' ');
                    try out.appendSlice(allocator, mname);
                    try out.append(allocator, ' ');
                    try appendZeroPadded(&out, allocator, p.year, 4);
                } else {
                    try out.appendSlice(allocator, mname);
                    try out.append(allocator, ' ');
                    try appendZeroPadded(&out, allocator, p.day, 1);
                    try out.appendSlice(allocator, ", ");
                    try appendZeroPadded(&out, allocator, p.year, 4);
                }
            },
            IntlStyle.Long => {
                const mname = localizeMonth(loc, p.month, LocaleWidth.Wide);
                if (loc == LocaleCode.FaIR) {
                    try appendZeroPadded(&out, allocator, p.day, 1);
                    try out.append(allocator, ' ');
                    try out.appendSlice(allocator, mname);
                    try out.append(allocator, ' ');
                    try appendZeroPadded(&out, allocator, p.year, 4);
                } else {
                    try out.appendSlice(allocator, mname);
                    try out.append(allocator, ' ');
                    try appendZeroPadded(&out, allocator, p.day, 1);
                    try out.appendSlice(allocator, ", ");
                    try appendZeroPadded(&out, allocator, p.year, 4);
                }
            },
            IntlStyle.Full => {
                const dname = localizeDay(loc, p.weekday, LocaleWidth.Wide);
                const mname = localizeMonth(loc, p.month, LocaleWidth.Wide);
                if (loc == LocaleCode.FaIR) {
                    try out.appendSlice(allocator, dname);
                    try out.append(allocator, ' ');
                    try appendZeroPadded(&out, allocator, p.day, 1);
                    try out.append(allocator, ' ');
                    try out.appendSlice(allocator, mname);
                    try out.append(allocator, ' ');
                    try appendZeroPadded(&out, allocator, p.year, 4);
                } else {
                    try out.appendSlice(allocator, dname);
                    try out.appendSlice(allocator, ", ");
                    try out.appendSlice(allocator, mname);
                    try out.append(allocator, ' ');
                    try appendZeroPadded(&out, allocator, p.day, 1);
                    try out.appendSlice(allocator, ", ");
                    try appendZeroPadded(&out, allocator, p.year, 4);
                }
            },
            IntlStyle.None => {},
        }
    } else {
        let wrote = false;
        if (opts.include_weekday) {
            try out.appendSlice(allocator, localizeDay(loc, p.weekday, LocaleWidth.Wide));
            wrote = true;
        }
        if (opts.include_year || opts.include_month || opts.include_day) {
            if (wrote) try out.appendSlice(allocator, ", ");
            if (loc == LocaleCode.FaIR) {
                if (opts.include_year) try appendZeroPadded(&out, allocator, p.year, 4);
                if (opts.include_month) {
                    if (opts.include_year) try out.append(allocator, '/');
                    try appendZeroPadded(&out, allocator, p.month + 1, 2);
                }
                if (opts.include_day) {
                    if (opts.include_year || opts.include_month) try out.append(allocator, '/');
                    try appendZeroPadded(&out, allocator, p.day, 2);
                }
            } else {
                if (opts.include_month) try appendZeroPadded(&out, allocator, p.month + 1, 2);
                if (opts.include_day) {
                    if (opts.include_month) try out.append(allocator, '/');
                    try appendZeroPadded(&out, allocator, p.day, 2);
                }
                if (opts.include_year) {
                    if (opts.include_month || opts.include_day) try out.append(allocator, '/');
                    try appendZeroPadded(&out, allocator, p.year, 4);
                }
            }
            wrote = true;
        }
    }

    if (opts.time_style != IntlStyle.None || opts.include_time) {
        if (out.items.len > 0) try out.append(allocator, ' ');
        try appendZeroPadded(&out, allocator, p.hours, 2);
        try out.append(allocator, ':');
        try appendZeroPadded(&out, allocator, p.minutes, 2);
        if (opts.time_style == IntlStyle.Medium || opts.time_style == IntlStyle.Long || opts.time_style == IntlStyle.Full) {
            try out.append(allocator, ':');
            try appendZeroPadded(&out, allocator, p.seconds, 2);
        }
    }

    const raw = try out.toOwnedSlice(allocator);
    if (opts.persian_digits) {
        defer { unsafe { allocator.free(raw); } }
        return try toPersianDigits(allocator, raw);
    }
    return raw;
}

/// Unit selector for `intlFormatDistance`.
pub enum IntlDistanceUnit {
    Auto,
    Second,
    Minute,
    Hour,
    Day,
    Week,
    Month,
    Quarter,
    Year,
}

/// Options for `intlFormatDistance`.
pub struct IntlFormatDistanceOptions {
    pub locale: LocaleCode? = null,
    pub unit: IntlDistanceUnit = IntlDistanceUnit.Auto,
}

/// Formats the relative distance between `date` and `base_date` in `Intl.RelativeTimeFormat` style.
/// Matches `date-fns-jalali/intlFormatDistance.js`.
pub fn intlFormatDistance(
    allocator: std.mem.Allocator,
    date: DateTime,
    base_date: DateTime,
    options: IntlFormatDistanceOptions?,
): ([]u8)! {
    if (!isValid(date) || !isValid(base_date)) return error.InvalidDate;
    const opts = options ?? IntlFormatDistanceOptions{};
    const loc = resolveLocale(opts.locale);

    const diff_sec = differenceInSeconds(date, base_date, null) ?? return error.InvalidDate;
    const abs_sec = absI64(diff_sec);

    let chosen_unit = opts.unit;
    if (chosen_unit == IntlDistanceUnit.Auto) {
        if (abs_sec < 60) {
            chosen_unit = IntlDistanceUnit.Second;
        } else if (abs_sec < 3600) {
            chosen_unit = IntlDistanceUnit.Minute;
        } else if (abs_sec < 86400) {
            chosen_unit = IntlDistanceUnit.Hour;
        } else if (abs_sec < 86400 * 7) {
            chosen_unit = IntlDistanceUnit.Day;
        } else if (abs_sec < 86400 * 30) {
            chosen_unit = IntlDistanceUnit.Week;
        } else if (abs_sec < 86400 * 365) {
            chosen_unit = IntlDistanceUnit.Month;
        } else {
            chosen_unit = IntlDistanceUnit.Year;
        }
    }

    const value: i64 = switch (chosen_unit) {
        IntlDistanceUnit.Auto, IntlDistanceUnit.Second => diff_sec,
        IntlDistanceUnit.Minute => differenceInMinutes(date, base_date, null) ?? 0,
        IntlDistanceUnit.Hour => differenceInHours(date, base_date, null) ?? 0,
        IntlDistanceUnit.Day => differenceInCalendarDays(date, base_date) ?? 0,
        IntlDistanceUnit.Week => differenceInCalendarWeeks(date, base_date, null) ?? 0,
        IntlDistanceUnit.Month => differenceInCalendarMonths(date, base_date) ?? 0,
        IntlDistanceUnit.Quarter => differenceInCalendarQuarters(date, base_date) ?? 0,
        IntlDistanceUnit.Year => differenceInCalendarYears(date, base_date) ?? 0,
    };

    const abs_val = absI64(value);
    const is_future = value >= 0;

    if (loc == LocaleCode.FaIR) {
        const unit_fa: string = switch (chosen_unit) {
            IntlDistanceUnit.Auto, IntlDistanceUnit.Second => "ثانیه",
            IntlDistanceUnit.Minute => "دقیقه",
            IntlDistanceUnit.Hour => "ساعت",
            IntlDistanceUnit.Day => "روز",
            IntlDistanceUnit.Week => "هفته",
            IntlDistanceUnit.Month => "ماه",
            IntlDistanceUnit.Quarter => "فصل",
            IntlDistanceUnit.Year => "سال",
        };
        if (value == 0) {
            if (chosen_unit == IntlDistanceUnit.Day) return try unsafe { allocator.dupe(u8, "امروز") };
            if (chosen_unit == IntlDistanceUnit.Second) return try unsafe { allocator.dupe(u8, "اکنون") };
        }
        if (chosen_unit == IntlDistanceUnit.Day && value == 1) return try unsafe { allocator.dupe(u8, "فردا") };
        if (chosen_unit == IntlDistanceUnit.Day && value == -1) return try unsafe { allocator.dupe(u8, "دیروز") };
        if (is_future) {
            return try std.fmt.allocPrint(allocator, "{d} {s} بعد", .{ abs_val, unit_fa });
        }
        return try std.fmt.allocPrint(allocator, "{d} {s} پیش", .{ abs_val, unit_fa });
    }

    // en-US
    if (value == 0) {
        if (chosen_unit == IntlDistanceUnit.Day) return try unsafe { allocator.dupe(u8, "today") };
        if (chosen_unit == IntlDistanceUnit.Second) return try unsafe { allocator.dupe(u8, "now") };
    }
    if (chosen_unit == IntlDistanceUnit.Day && value == 1) return try unsafe { allocator.dupe(u8, "tomorrow") };
    if (chosen_unit == IntlDistanceUnit.Day && value == -1) return try unsafe { allocator.dupe(u8, "yesterday") };

    const unit_en_s: string = switch (chosen_unit) {
        IntlDistanceUnit.Auto, IntlDistanceUnit.Second => if (abs_val == 1) "second" else "seconds",
        IntlDistanceUnit.Minute => if (abs_val == 1) "minute" else "minutes",
        IntlDistanceUnit.Hour => if (abs_val == 1) "hour" else "hours",
        IntlDistanceUnit.Day => if (abs_val == 1) "day" else "days",
        IntlDistanceUnit.Week => if (abs_val == 1) "week" else "weeks",
        IntlDistanceUnit.Month => if (abs_val == 1) "month" else "months",
        IntlDistanceUnit.Quarter => if (abs_val == 1) "quarter" else "quarters",
        IntlDistanceUnit.Year => if (abs_val == 1) "year" else "years",
    };

    if (is_future) {
        return try std.fmt.allocPrint(allocator, "in {d} {s}", .{ abs_val, unit_en_s });
    }
    return try std.fmt.allocPrint(allocator, "{d} {s} ago", .{ abs_val, unit_en_s });
}
