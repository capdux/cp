// Complete `Duration` arithmetic, normalization, comparison, ISO-8601 duration parsing,
// and localized human/compact duration formatting.

const std = @import("std");
import { isDigit } from "cap:ascii";
import {
    DateTime,
    Duration,
    Interval,
    LocaleCode,
    DateFnsError,
    daysInWeek,
    daysInYear,
    millisecondsInSecond,
    millisecondsInMinute,
    millisecondsInHour,
    millisecondsInDay,
    secondsInMinute,
    secondsInHour,
    secondsInDay,
    secondsInWeek,
    isValid,
    divTrunc,
    absI64,
    trimAsciiSpace,
} from "./core.cp";
import {
    milliseconds,
} from "./arithmetic.cp";
import {
    intervalToDuration,
} from "./differences.cp";
import {
    toPersianDigits,
} from "./locale.cp";

// ============================================================================
// Duration Constructors from Scalar Units
// ============================================================================

/// Creates a `Duration` from a total number of milliseconds (decomposed into days, hours, minutes, seconds).
pub fn durationFromMilliseconds(ms: i64): Duration {
    return durationFromSeconds(divTrunc(ms, millisecondsInSecond));
}

/// Creates a normalized `Duration` from a total number of seconds (days, hours, minutes, seconds).
pub fn durationFromSeconds(total_seconds: i64): Duration {
    const days = divTrunc(total_seconds, secondsInDay);
    const rem_d = @rem(total_seconds, secondsInDay);
    const hours = divTrunc(rem_d, secondsInHour);
    const rem_h = @rem(rem_d, secondsInHour);
    const minutes = divTrunc(rem_h, secondsInMinute);
    const seconds = @rem(rem_h, secondsInMinute);

    return Duration{
        .days = days,
        .hours = hours,
        .minutes = minutes,
        .seconds = seconds,
        .has_days = (days != 0),
        .has_hours = (hours != 0),
        .has_minutes = (minutes != 0),
        .has_seconds = (seconds != 0),
    };
}

/// Creates a normalized `Duration` from a total number of minutes.
pub fn durationFromMinutes(total_minutes: i64): Duration {
    return durationFromSeconds(total_minutes * secondsInMinute);
}

/// Creates a normalized `Duration` from a total number of hours.
pub fn durationFromHours(total_hours: i64): Duration {
    return durationFromSeconds(total_hours * secondsInHour);
}

/// Creates a `Duration` representing `days` calendar days.
pub fn durationFromDays(days: i64): Duration {
    return Duration{
        .days = days,
        .has_days = (days != 0),
    };
}

/// Creates a `Duration` representing `years` Jalali years, `months` months, and `days` days.
pub fn durationFromYMD(years: i64, months: i64, days: i64): Duration {
    return Duration{
        .years = years,
        .months = months,
        .days = days,
        .has_years = (years != 0),
        .has_months = (months != 0),
        .has_days = (days != 0),
    };
}

/// Computes the Jalali calendar `Duration` between `start` and `end`.
pub fn durationBetween(start: DateTime, end: DateTime): Duration? {
    return intervalToDuration(Interval{ .start = start, .end = end });
}

// ============================================================================
// Duration Arithmetic & Comparison
// ============================================================================

/// Component-wise addition of two `Duration` values.
pub fn addDurations(a: Duration, b: Duration): Duration {
    return Duration{
        .years = a.years + b.years,
        .months = a.months + b.months,
        .weeks = a.weeks + b.weeks,
        .days = a.days + b.days,
        .hours = a.hours + b.hours,
        .minutes = a.minutes + b.minutes,
        .seconds = a.seconds + b.seconds,
        .has_years = (a.years + b.years != 0),
        .has_months = (a.months + b.months != 0),
        .has_weeks = (a.weeks + b.weeks != 0),
        .has_days = (a.days + b.days != 0),
        .has_hours = (a.hours + b.hours != 0),
        .has_minutes = (a.minutes + b.minutes != 0),
        .has_seconds = (a.seconds + b.seconds != 0),
    };
}

/// Component-wise subtraction of two `Duration` values (`a - b`).
pub fn subDurations(a: Duration, b: Duration): Duration {
    return Duration{
        .years = a.years - b.years,
        .months = a.months - b.months,
        .weeks = a.weeks - b.weeks,
        .days = a.days - b.days,
        .hours = a.hours - b.hours,
        .minutes = a.minutes - b.minutes,
        .seconds = a.seconds - b.seconds,
        .has_years = (a.years - b.years != 0),
        .has_months = (a.months - b.months != 0),
        .has_weeks = (a.weeks - b.weeks != 0),
        .has_days = (a.days - b.days != 0),
        .has_hours = (a.hours - b.hours != 0),
        .has_minutes = (a.minutes - b.minutes != 0),
        .has_seconds = (a.seconds - b.seconds != 0),
    };
}

/// Multiplies every component of `d` by integer `factor`.
pub fn scaleDuration(d: Duration, factor: i64): Duration {
    return Duration{
        .years = d.years * factor,
        .months = d.months * factor,
        .weeks = d.weeks * factor,
        .days = d.days * factor,
        .hours = d.hours * factor,
        .minutes = d.minutes * factor,
        .seconds = d.seconds * factor,
        .has_years = (d.years * factor != 0),
        .has_months = (d.months * factor != 0),
        .has_weeks = (d.weeks * factor != 0),
        .has_days = (d.days * factor != 0),
        .has_hours = (d.hours * factor != 0),
        .has_minutes = (d.minutes * factor != 0),
        .has_seconds = (d.seconds * factor != 0),
    };
}

/// Normalizes carrying overflow across `seconds -> minutes -> hours -> days` and `months -> years`,
/// folding `weeks` into `days`.
pub fn normalizeDuration(d: Duration): Duration {
    let total_sec = d.seconds + d.minutes * 60 + d.hours * 3600;
    const carry_days = divTrunc(total_sec, secondsInDay);
    const rem_d = @rem(total_sec, secondsInDay);
    const hours = divTrunc(rem_d, secondsInHour);
    const rem_h = @rem(rem_d, secondsInHour);
    const minutes = divTrunc(rem_h, secondsInMinute);
    const seconds = @rem(rem_h, secondsInMinute);

    const days = d.days + d.weeks * 7 + carry_days;
    const total_months = d.months + d.years * 12;
    const years = divTrunc(total_months, 12);
    const months = @rem(total_months, 12);

    return Duration{
        .years = years,
        .months = months,
        .weeks = 0,
        .days = days,
        .hours = hours,
        .minutes = minutes,
        .seconds = seconds,
        .has_years = (years != 0),
        .has_months = (months != 0),
        .has_weeks = false,
        .has_days = (days != 0),
        .has_hours = (hours != 0),
        .has_minutes = (minutes != 0),
        .has_seconds = (seconds != 0),
    };
}

/// Compares two `Duration` values by their total equivalent milliseconds (`-1`, `0`, or `1`).
pub fn compareDurations(a: Duration, b: Duration): i32 {
    const ma = milliseconds(a);
    const mb = milliseconds(b);
    if (ma < mb) return -1;
    if (ma > mb) return 1;
    return 0;
}

/// Converts a `Duration` to approximate total seconds.
pub fn durationToSeconds(d: Duration): i64 {
    return divTrunc(milliseconds(d), millisecondsInSecond);
}

/// Converts a `Duration` to approximate total minutes.
pub fn durationToMinutes(d: Duration): i64 {
    return divTrunc(milliseconds(d), millisecondsInMinute);
}

/// Converts a `Duration` to approximate total hours.
pub fn durationToHours(d: Duration): i64 {
    return divTrunc(milliseconds(d), millisecondsInHour);
}

/// Converts a `Duration` to approximate total days.
pub fn durationToDays(d: Duration): i64 {
    return divTrunc(milliseconds(d), millisecondsInDay);
}

// ============================================================================
// ISO 8601 Duration Parser (`P[n]Y[n]M[n]W[n]DT[n]H[n]M[n]S`)
// ============================================================================

/// Parses an ISO 8601 duration string (e.g. `"P1Y2M3DT4H5M6S"`, `"-P2W"`, `"PT30M"`).
/// Returns `null` if the syntax is malformed.
pub fn parseISODuration(input: []const u8): Duration? {
    const s = trimAsciiSpace(input);
    if (s.len < 2) return null;

    let pos: usize = 0;
    let sign: i64 = 1;
    if (s[pos] == '-') {
        sign = -1;
        pos += 1;
    } else if (s[pos] == '+') {
        pos += 1;
    }

    if (pos >= s.len || (s[pos] != 'P' && s[pos] != 'p')) return null;
    pos += 1;
    if (pos >= s.len) return null;

    let dur = Duration{};
    let in_time = false;
    let parsed_any = false;

    while (pos < s.len) {
        if (s[pos] == 'T' || s[pos] == 't') {
            if (in_time) return null;
            in_time = true;
            pos += 1;
            continue;
        }

        let val_sign: i64 = 1;
        if (s[pos] == '-') {
            val_sign = -1;
            pos += 1;
        } else if (s[pos] == '+') {
            pos += 1;
        }

        const start_digits = pos;
        let val: i64 = 0;
        while (pos < s.len && isDigit(s[pos])) : (pos += 1) {
            val = val * 10 + @as(i64, s[pos] - '0');
        }
        if (pos == start_digits || pos >= s.len) return null;

        // Skip optional fractional part if present
        if (s[pos] == '.' || s[pos] == ',') {
            pos += 1;
            while (pos < s.len && isDigit(s[pos])) : (pos += 1) {}
            if (pos >= s.len) return null;
        }

        const unit = s[pos];
        pos += 1;
        const signed_val = sign * val_sign * val;
        parsed_any = true;

        if (!in_time) {
            switch (unit) {
                'Y', 'y' => { dur.years = signed_val; dur.has_years = true; },
                'M', 'm' => { dur.months = signed_val; dur.has_months = true; },
                'W', 'w' => { dur.weeks = signed_val; dur.has_weeks = true; },
                'D', 'd' => { dur.days = signed_val; dur.has_days = true; },
                else => return null,
            }
        } else {
            switch (unit) {
                'H', 'h' => { dur.hours = signed_val; dur.has_hours = true; },
                'M', 'm' => { dur.minutes = signed_val; dur.has_minutes = true; },
                'S', 's' => { dur.seconds = signed_val; dur.has_seconds = true; },
                else => return null,
            }
        }
    }

    if (!parsed_any) return null;
    return dur;
}

// ============================================================================
// Compact & Human-Readable Duration Formatting
// ============================================================================

/// Formats a `Duration` as a compact string (e.g. `"1y 2mo 3d 4h 5m 6s"` or `"1س 2م 3ر 4ساعت"`).
pub fn formatCompactDuration(
    allocator: std.mem.Allocator,
    d: Duration,
    locale: LocaleCode,
    persian_digits: bool,
): ([]u8)! {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);

    const vals: [7]i64 = [ d.years, d.months, d.weeks, d.days, d.hours, d.minutes, d.seconds ];
    const en_units: [7]string = [ "y", "mo", "w", "d", "h", "m", "s" ];
    const fa_units: [7]string = [ " سال", " ماه", " هفته", " روز", " ساعت", " دقیقه", " ثانیه" ];

    let first = true;
    let i: usize = 0;
    while (i < 7) : (i += 1) {
        if (vals[i] != 0) {
            if (!first) {
                try out.appendSlice(allocator, if (locale == LocaleCode.FaIR) " و " else " ");
            }
            const u = if (locale == LocaleCode.FaIR) fa_units[i] else en_units[i];
            const piece = try std.fmt.allocPrint(allocator, "{d}{s}", .{ vals[i], u });
            defer allocator.free(piece);
            try out.appendSlice(allocator, piece);
            first = false;
        }
    }

    if (first) {
        try out.appendSlice(allocator, if (locale == LocaleCode.FaIR) "0 ثانیه" else "0s");
    }

    const raw = try out.toOwnedSlice(allocator);
    if (persian_digits) {
        defer allocator.free(raw);
        return try toPersianDigits(allocator, raw);
    }
    return raw;
}
