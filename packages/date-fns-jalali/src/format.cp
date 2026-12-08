// Full UTS #35 Jalali date/time formatter, ISO/RFC formatters, distance, relative, and duration formatters.
// Ported from date-fns-jalali@4.4.0-2 (format.js, lightFormat.js, formatISO.js, formatISO9075.js,
// formatRFC3339.js, formatRFC7231.js, formatISODuration.js, formatDistance.js, formatDistanceStrict.js,
// formatDistanceToNow.js, formatDistanceToNowStrict.js, formatRelative.js, formatDuration.js,
// _lib/format/formatters.js, _lib/format/lightFormatters.js, _lib/format/longFormatters.js).

const std = @import("std");
import { isAlpha } from "cap:ascii";
import {
    DateTime,
    Duration,
    WeekOptions,
    LocaleCode,
    RoundingMethod,
    FullJalaliParts,
    FullGregorianParts,
    DateFnsError,
    minutesInDay,
    minutesInMonth,
    minutesInYear,
    millisecondsInSecond,
    millisecondsInMinute,
    millisecondsInHour,
    millisecondsInDay,
    isValid,
    now,
    decomposeJalali,
    decomposeGregorian,
    resolveLocale,
    resolveWeekStartsOn,
    resolveFirstWeekContainsDate,
    appendZeroPadded,
    applyRounding,
    absI64,
    divTrunc,
    divFloor,
} from "./core.cp";
import {
    getYear,
    getMonth,
    getDate,
    getDay,
    getISODay,
    getDayOfYear,
    getQuarter,
    getWeek,
    getWeekYear,
    getISOWeek,
    getISOWeekYear,
    getLocalDayOfWeek,
    getEra,
    getUnixTime,
} from "./getters.cp";
import {
    compareAsc,
} from "./boundaries.cp";
import {
    differenceInSeconds,
    differenceInMinutes,
    differenceInHours,
    differenceInDays,
    differenceInCalendarDays,
    differenceInMonths,
    differenceInYears,
} from "./differences.cp";
import {
    LocaleWidth,
    LongFormatWidth,
    DayPeriod,
    DistanceToken,
    RelativeToken,
    FormatDistanceLocaleOptions,
    localizeEra,
    localizeQuarter,
    localizeMonth,
    localizeDay,
    localizeDayPeriod,
    localizeOrdinalNumber,
    formatLongDate,
    formatLongTime,
    formatLongDateTime,
    formatRelativePattern,
    formatDistanceLocale,
    toPersianDigits,
} from "./locale.cp";

// ============================================================================
// Formatter Option Structs
// ============================================================================

/// Options for `format(dt, pattern, options)`.
pub struct FormatOptions {
    pub locale: LocaleCode? = null,
    pub week_starts_on: i32? = null,
    pub first_week_contains_date: i32? = null,
    pub persian_digits: bool = false,
}

/// Format representation for `formatISO` / `formatISO9075`.
pub enum IsoFormat {
    Extended,
    Basic,
}

/// Representation selector for `formatISO` / `formatISO9075`.
pub enum IsoRepresentation {
    Complete,
    Date,
    Time,
}

/// Options for `formatISO` and `formatISO9075`.
pub struct FormatISOOptions {
    pub format: IsoFormat = IsoFormat.Extended,
    pub representation: IsoRepresentation = IsoRepresentation.Complete,
}

/// Options for `formatRFC3339`.
pub struct FormatRFC3339Options {
    pub fraction_digits: u8 = 0, // 0..3
}

/// Options for `formatDistance` and `formatDistanceToNow`.
pub struct FormatDistanceOptions {
    pub include_seconds: bool = false,
    pub add_suffix: bool = false,
    pub locale: LocaleCode? = null,
}

/// Forced unit selector for `formatDistanceStrict`.
pub enum DistanceStrictUnit {
    Auto,
    Second,
    Minute,
    Hour,
    Day,
    Month,
    Year,
}

/// Options for `formatDistanceStrict` and `formatDistanceToNowStrict`.
pub struct FormatDistanceStrictOptions {
    pub add_suffix: bool = false,
    pub unit: DistanceStrictUnit = DistanceStrictUnit.Auto,
    pub rounding_method: RoundingMethod = RoundingMethod.Round,
    pub locale: LocaleCode? = null,
}

/// Options for `formatRelative`.
pub struct FormatRelativeOptions {
    pub locale: LocaleCode? = null,
    pub week_starts_on: i32? = null,
}

/// Options for `formatDuration`.
pub struct FormatDurationOptions {
    pub locale: LocaleCode? = null,
    pub delimiter: string = " ",
    pub zero: bool = false,
}

// ============================================================================
// Timezone Offset Formatter Helper
// ============================================================================

fn appendTimezoneOffset(
    out: *std.ArrayList(u8),
    allocator: std.mem.Allocator,
    tz_offset_min: i32,
    use_z_for_utc: bool,
    with_colon: bool,
    short_if_zero_min: bool,
): void! {
    if (use_z_for_utc && tz_offset_min == 0) {
        try out.append(allocator, 'Z');
        return;
    }
    const sign: u8 = if (tz_offset_min < 0) '-' else '+';
    const abs_min: i64 = absI64(@as(i64, tz_offset_min));
    const hh = divTrunc(abs_min, 60);
    const mm = @rem(abs_min, 60);

    try out.append(allocator, sign);
    try appendZeroPadded(out, allocator, hh, 2);
    if (short_if_zero_min && mm == 0) return;
    if (with_colon) try out.append(allocator, ':');
    try appendZeroPadded(out, allocator, mm, 2);
}

/// Appends the fractional second digits (e.g. `S` -> 1 digit, `SS` -> 2 digits, `SSS` -> 3 digits).
fn appendFractionalSeconds(
    out: *std.ArrayList(u8),
    allocator: std.mem.Allocator,
    ms: i32,
    count: usize,
): void! {
    let clamped_ms = ms;
    if (clamped_ms < 0) clamped_ms = 0;
    if (clamped_ms > 999) clamped_ms = 999;

    if (count == 1) {
        try appendZeroPadded(out, allocator, @divTrunc(clamped_ms, 100), 1);
    } else if (count == 2) {
        try appendZeroPadded(out, allocator, @divTrunc(clamped_ms, 10), 2);
    } else {
        try appendZeroPadded(out, allocator, clamped_ms, 3);
        let extra: usize = 3;
        while (extra < count) : (extra += 1) {
            try out.append(allocator, '0');
        }
    }
}

/// Determines the UTS #35 flexible day period (`B` token) from 24-hour clock hour.
fn flexibleDayPeriod(hour: i32): DayPeriod {
    if (hour >= 17) return DayPeriod.Evening;
    if (hour >= 12) return DayPeriod.Afternoon;
    if (hour >= 4) return DayPeriod.Morning;
    return DayPeriod.Night;
}

/// Determines the noon/midnight day period (`b` token) from hours and minutes.
fn extendedDayPeriod(hour: i32, minute: i32): DayPeriod {
    if (hour == 12 && minute == 0) return DayPeriod.Noon;
    if (hour == 0 && minute == 0) return DayPeriod.Midnight;
    return if (hour >= 12) DayPeriod.Pm else DayPeriod.Am;
}

// ============================================================================
// Single UTS #35 Token Formatter (Jalali Calendar)
// ============================================================================

fn formatSingleToken(
    out: *std.ArrayList(u8),
    allocator: std.mem.Allocator,
    dt: DateTime,
    p: FullJalaliParts,
    token: []const u8,
    locale: LocaleCode,
    week_opts: WeekOptions,
): void! {
    if (token.len == 0) return;
    const ch = token[0];
    const len = token.len;

    // Ordinal tokens ending in 'o' (e.g. yo, Mo, Lo, do, Do, Qo, qo, wo, Io, eo, co, io, Ho, ho, Ko, ko, mo, so)
    if (len == 2 && token[1] == 'o') {
        const val: i64 = switch (ch) {
            'y' => @as(i64, if (p.year > 0) p.year else 1 - p.year),
            'Y' => @as(i64, getWeekYear(dt, week_opts) ?? p.year),
            'M', 'L' => @as(i64, p.month + 1),
            'd' => @as(i64, p.day),
            'D' => @as(i64, getDayOfYear(dt) ?? 1),
            'Q', 'q' => @as(i64, getQuarter(dt) ?? 1),
            'w' => @as(i64, getWeek(dt, week_opts) ?? 1),
            'I' => @as(i64, getISOWeek(dt) ?? 1),
            'e', 'c' => @as(i64, getLocalDayOfWeek(dt, week_opts) ?? 1),
            'i' => @as(i64, getISODay(dt) ?? 1),
            'H' => @as(i64, p.hours),
            'h' => @as(i64, if (@rem(p.hours, 12) == 0) 12 else @rem(p.hours, 12)),
            'K' => @as(i64, @rem(p.hours, 12)),
            'k' => @as(i64, if (p.hours == 0) 24 else p.hours),
            'm' => @as(i64, p.minutes),
            's' => @as(i64, p.seconds),
            else => {
                try out.appendSlice(allocator, token);
                return;
            },
        };
        const ord = try localizeOrdinalNumber(allocator, locale, val);
        defer allocator.free(ord);
        try out.appendSlice(allocator, ord);
        return;
    }

    switch (ch) {
        // Era: G..GGGGG
        'G' => {
            const era = getEra(dt) ?? 1;
            const width = if (len <= 3) LocaleWidth.Abbreviated
                else if (len == 4) LocaleWidth.Wide
                else LocaleWidth.Narrow;
            try out.appendSlice(allocator, localizeEra(locale, era, width));
        },

        // Calendar year (Jalali): y, yy, yyy, yyyy
        'y' => {
            const signed_y: i64 = if (p.year > 0) @as(i64, p.year) else @as(i64, 1 - p.year);
            if (len == 2) {
                try appendZeroPadded(out, allocator, @rem(absI64(signed_y), 100), 2);
            } else {
                try appendZeroPadded(out, allocator, signed_y, len);
            }
        },

        // Local week-numbering year (Jalali): Y, YY, YYYY
        'Y' => {
            const wy: i64 = @as(i64, getWeekYear(dt, week_opts) ?? p.year);
            const abs_wy: i64 = if (wy > 0) wy else 1 - wy;
            if (len == 2) {
                try appendZeroPadded(out, allocator, @rem(absI64(abs_wy), 100), 2);
            } else {
                try appendZeroPadded(out, allocator, abs_wy, len);
            }
        },

        // ISO week-numbering year (Jalali): R, RR, RRRR
        'R' => {
            const iy: i64 = @as(i64, getISOWeekYear(dt) ?? p.year);
            try appendZeroPadded(out, allocator, iy, len);
        },

        // Extended year: u, uu, uuuu
        'u' => {
            try appendZeroPadded(out, allocator, @as(i64, p.year), len);
        },

        // Quarter: Q, QQ, QQQ, QQQQ, QQQQQ (and standalone q)
        'Q', 'q' => {
            const q = getQuarter(dt) ?? 1;
            if (len == 1) {
                try appendZeroPadded(out, allocator, q, 1);
            } else if (len == 2) {
                try appendZeroPadded(out, allocator, q, 2);
            } else if (len == 3) {
                try out.appendSlice(allocator, localizeQuarter(locale, q, LocaleWidth.Abbreviated));
            } else if (len == 4) {
                try out.appendSlice(allocator, localizeQuarter(locale, q, LocaleWidth.Wide));
            } else {
                try out.appendSlice(allocator, localizeQuarter(locale, q, LocaleWidth.Narrow));
            }
        },

        // Jalali Month: M/L (1..12, 01..12, abbr, wide, narrow)
        'M', 'L' => {
            if (len == 1) {
                try appendZeroPadded(out, allocator, p.month + 1, 1);
            } else if (len == 2) {
                try appendZeroPadded(out, allocator, p.month + 1, 2);
            } else if (len == 3) {
                try out.appendSlice(allocator, localizeMonth(locale, p.month, LocaleWidth.Abbreviated));
            } else if (len == 4) {
                try out.appendSlice(allocator, localizeMonth(locale, p.month, LocaleWidth.Wide));
            } else {
                try out.appendSlice(allocator, localizeMonth(locale, p.month, LocaleWidth.Narrow));
            }
        },

        // Local week of year: w, ww
        'w' => {
            const w = getWeek(dt, week_opts) ?? 1;
            try appendZeroPadded(out, allocator, w, len);
        },

        // ISO week of year: I, II
        'I' => {
            const iw = getISOWeek(dt) ?? 1;
            try appendZeroPadded(out, allocator, iw, len);
        },

        // Day of month: d, dd
        'd' => {
            try appendZeroPadded(out, allocator, p.day, len);
        },

        // Day of year: D, DD, DDD
        'D' => {
            const doy = getDayOfYear(dt) ?? 1;
            try appendZeroPadded(out, allocator, doy, len);
        },

        // Day of week: E..EEEEEE
        'E' => {
            const width = if (len <= 3) LocaleWidth.Abbreviated
                else if (len == 4) LocaleWidth.Wide
                else if (len == 5) LocaleWidth.Narrow
                else LocaleWidth.Short;
            try out.appendSlice(allocator, localizeDay(locale, p.weekday, width));
        },

        // Local day of week: e..eeeeee, c..cccccc
        'e', 'c' => {
            if (len == 1 || len == 2) {
                const lday = getLocalDayOfWeek(dt, week_opts) ?? 1;
                try appendZeroPadded(out, allocator, lday, len);
            } else {
                const width = if (len == 3) LocaleWidth.Abbreviated
                    else if (len == 4) LocaleWidth.Wide
                    else if (len == 5) LocaleWidth.Narrow
                    else LocaleWidth.Short;
                try out.appendSlice(allocator, localizeDay(locale, p.weekday, width));
            }
        },

        // ISO day of week: i..iiiiii
        'i' => {
            if (len == 1 || len == 2) {
                const isod = getISODay(dt) ?? 1;
                try appendZeroPadded(out, allocator, isod, len);
            } else {
                const width = if (len == 3) LocaleWidth.Abbreviated
                    else if (len == 4) LocaleWidth.Wide
                    else if (len == 5) LocaleWidth.Narrow
                    else LocaleWidth.Short;
                try out.appendSlice(allocator, localizeDay(locale, p.weekday, width));
            }
        },

        // AM/PM: a..aaaaa
        'a' => {
            const period = if (p.hours >= 12) DayPeriod.Pm else DayPeriod.Am;
            const width = if (len <= 3) LocaleWidth.Abbreviated
                else if (len == 4) LocaleWidth.Wide
                else LocaleWidth.Narrow;
            try out.appendSlice(allocator, localizeDayPeriod(locale, period, width, true));
        },

        // AM/PM/noon/midnight: b..bbbbb
        'b' => {
            const period = extendedDayPeriod(p.hours, p.minutes);
            const width = if (len <= 3) LocaleWidth.Abbreviated
                else if (len == 4) LocaleWidth.Wide
                else LocaleWidth.Narrow;
            try out.appendSlice(allocator, localizeDayPeriod(locale, period, width, true));
        },

        // Flexible day period: B..BBBBB
        'B' => {
            const period = flexibleDayPeriod(p.hours);
            const width = if (len <= 3) LocaleWidth.Abbreviated
                else if (len == 4) LocaleWidth.Wide
                else LocaleWidth.Narrow;
            try out.appendSlice(allocator, localizeDayPeriod(locale, period, width, true));
        },

        // Hour [1..12]: h, hh
        'h' => {
            const h12 = if (@rem(p.hours, 12) == 0) 12 else @rem(p.hours, 12);
            try appendZeroPadded(out, allocator, h12, len);
        },

        // Hour [0..23]: H, HH
        'H' => {
            try appendZeroPadded(out, allocator, p.hours, len);
        },

        // Hour [0..11]: K, KK
        'K' => {
            try appendZeroPadded(out, allocator, @rem(p.hours, 12), len);
        },

        // Hour [1..24]: k, kk
        'k' => {
            const h24 = if (p.hours == 0) 24 else p.hours;
            try appendZeroPadded(out, allocator, h24, len);
        },

        // Minute: m, mm
        'm' => {
            try appendZeroPadded(out, allocator, p.minutes, len);
        },

        // Second: s, ss
        's' => {
            try appendZeroPadded(out, allocator, p.seconds, len);
        },

        // Fractional seconds: S, SS, SSS
        'S' => {
            try appendFractionalSeconds(out, allocator, p.milliseconds, len);
        },

        // Timezone ISO-8601 with Z: X..XXXXX
        'X' => {
            if (len == 1) {
                try appendTimezoneOffset(out, allocator, dt.tz_offset_min, true, false, true);
            } else if (len == 2 || len == 4) {
                try appendTimezoneOffset(out, allocator, dt.tz_offset_min, true, false, false);
            } else {
                try appendTimezoneOffset(out, allocator, dt.tz_offset_min, true, true, false);
            }
        },

        // Timezone ISO-8601 without Z: x..xxxxx
        'x' => {
            if (len == 1) {
                try appendTimezoneOffset(out, allocator, dt.tz_offset_min, false, false, true);
            } else if (len == 2 || len == 4) {
                try appendTimezoneOffset(out, allocator, dt.tz_offset_min, false, false, false);
            } else {
                try appendTimezoneOffset(out, allocator, dt.tz_offset_min, false, true, false);
            }
        },

        // Timezone GMT: O..OOOO, z..zzzz
        'O', 'z' => {
            try out.appendSlice(allocator, "GMT");
            if (dt.tz_offset_min != 0 || len >= 4) {
                try appendTimezoneOffset(out, allocator, dt.tz_offset_min, false, true, false);
            }
        },

        // Seconds timestamp: t
        't' => {
            const sec = getUnixTime(dt) ?? 0;
            try appendZeroPadded(out, allocator, sec, 1);
        },

        // Milliseconds timestamp: T
        'T' => {
            try appendZeroPadded(out, allocator, dt.epoch_ms, 1);
        },

        else => {
            try out.appendSlice(allocator, token);
        },
    }
}

/// Expands localized long format tokens (`P`, `PP`, `PPP`, `PPPP`, `p`, `pp`, `ppp`, `pppp`)
/// into their underlying UTS #35 pattern strings before formatting.
fn expandLongPattern(
    allocator: std.mem.Allocator,
    pattern: []const u8,
    locale: LocaleCode,
): ([]u8)! {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);

    let i: usize = 0;
    while (i < pattern.len) {
        if (pattern[i] == '\'') {
            try out.append(allocator, '\'');
            i += 1;
            while (i < pattern.len) {
                try out.append(allocator, pattern[i]);
                if (pattern[i] == '\'') {
                    i += 1;
                    if (i < pattern.len && pattern[i] == '\'') {
                        try out.append(allocator, '\'');
                        i += 1;
                        continue;
                    }
                    break;
                }
                i += 1;
            }
            continue;
        }

        if (pattern[i] == 'P' || pattern[i] == 'p') {
            const ch = pattern[i];
            let count: usize = 0;
            while (i < pattern.len && pattern[i] == ch) : (i += 1) {
                count += 1;
            }
            const width = if (count == 1) LongFormatWidth.Short
                else if (count == 2) LongFormatWidth.Medium
                else if (count == 3) LongFormatWidth.Long
                else LongFormatWidth.Full;

            if (ch == 'P') {
                // Check if immediately followed by matching 'p' tokens (e.g. Pp, PPpp, PPPppp, PPPPpppp)
                if (i < pattern.len && pattern[i] == 'p') {
                    let pcount: usize = 0;
                    while (i < pattern.len && pattern[i] == 'p') : (i += 1) {
                        pcount += 1;
                    }
                    const twidth = if (pcount == 1) LongFormatWidth.Short
                        else if (pcount == 2) LongFormatWidth.Medium
                        else if (pcount == 3) LongFormatWidth.Long
                        else LongFormatWidth.Full;
                    const d_pat = formatLongDate(locale, width);
                    const t_pat = formatLongTime(locale, twidth);
                    const dt_tpl = formatLongDateTime(locale, width);
                    // Replace {{date}} and {{time}}
                    let k: usize = 0;
                    while (k < dt_tpl.len) {
                        if (k + 8 <= dt_tpl.len && std.mem.eql(u8, dt_tpl[k .. k + 8], "{{date}}")) {
                            try out.appendSlice(allocator, d_pat);
                            k += 8;
                        } else if (k + 8 <= dt_tpl.len && std.mem.eql(u8, dt_tpl[k .. k + 8], "{{time}}")) {
                            try out.appendSlice(allocator, t_pat);
                            k += 8;
                        } else {
                            try out.append(allocator, dt_tpl[k]);
                            k += 1;
                        }
                    }
                } else {
                    try out.appendSlice(allocator, formatLongDate(locale, width));
                }
            } else {
                try out.appendSlice(allocator, formatLongTime(locale, width));
            }
            continue;
        }

        try out.append(allocator, pattern[i]);
        i += 1;
    }

    return try out.toOwnedSlice(allocator);
}

// ============================================================================
// Primary `format` and `lightFormat` Functions
// ============================================================================

/// Formats a `DateTime` in the Jalali calendar using Unicode UTS #35 format tokens.
///
/// Supports:
/// - Year: `y`, `yy`, `yyy`, `yyyy`, `Y`, `YY`, `YYYY`, `R`, `RR`, `RRRR`, `u`, `uu`, `uuuu`
/// - Month: `M`, `MM`, `MMM`, `MMMM`, `MMMMM`, `Mo` (and standalone `L..LLLLL`, `Lo`)
/// - Day: `d`, `dd`, `do`, `D`, `DD`, `DDD`, `Do`
/// - Weekday: `E..EEEEEE`, `e..eeeeee`, `eo`, `c..cccccc`, `i..iiiiii`
/// - Quarter: `Q..QQQQQ`, `Qo`, `q..qqqqq`, `qo`
/// - Week: `w`, `ww`, `wo`, `I`, `II`, `Io`
/// - Era: `G..GGGGG`
/// - Time: `H`, `HH`, `h`, `hh`, `K`, `KK`, `k`, `kk`, `m`, `mm`, `s`, `ss`, `S`, `SS`, `SSS`
/// - Day period: `a..aaaaa`, `b..bbbbb`, `B..BBBBB`
/// - Timezone: `X..XXXXX`, `x..xxxxx`, `O..OOOO`, `z..zzzz`
/// - Long localized formats: `P..PPPP`, `p..pppp`, `Pp..PPPPpppp`
/// - Escaped literals: `'literal text'` and `''` (single quote)
/// Matches `date-fns-jalali/format.js`.
pub fn format(
    allocator: std.mem.Allocator,
    dt: DateTime,
    format_str: []const u8,
    options: FormatOptions?,
): ([]u8)! {
    if (!isValid(dt)) return error.InvalidDate;
    const opts = options ?? FormatOptions{};
    const locale = resolveLocale(opts.locale);
    const week_opts = WeekOptions{
        .week_starts_on = opts.week_starts_on,
        .first_week_contains_date = opts.first_week_contains_date,
        .locale = locale,
    };

    const expanded = try expandLongPattern(allocator, format_str, locale);
    defer allocator.free(expanded);

    const p = decomposeJalali(dt);
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);

    let i: usize = 0;
    while (i < expanded.len) {
        const ch = expanded[i];
        // Escaped literal '...' or ''
        if (ch == '\'') {
            i += 1;
            if (i < expanded.len && expanded[i] == '\'') {
                try out.append(allocator, '\'');
                i += 1;
                continue;
            }
            while (i < expanded.len) {
                if (expanded[i] == '\'') {
                    i += 1;
                    if (i < expanded.len && expanded[i] == '\'') {
                        try out.append(allocator, '\'');
                        i += 1;
                        continue;
                    }
                    break;
                }
                try out.append(allocator, expanded[i]);
                i += 1;
            }
            continue;
        }

        if (isAlpha(ch)) {
            const start = i;
            while (i < expanded.len && expanded[i] == ch) : (i += 1) {}
            // Handle ordinal suffix 'o' after single token char (e.g., do, Mo, yo, Qo, wo, Io, Do, Ho, ho, mo, so)
            if (i - start == 1 && i < expanded.len && expanded[i] == 'o') {
                i += 1;
            }
            const token = expanded[start..i];
            try formatSingleToken(&out, allocator, dt, p, token, locale, week_opts);
            continue;
        }

        try out.append(allocator, ch);
        i += 1;
    }

    const result = try out.toOwnedSlice(allocator);
    if (opts.persian_digits) {
        defer allocator.free(result);
        return try toPersianDigits(allocator, result);
    }
    return result;
}

/// Lightweight fast formatter supporting numeric Jalali tokens (`y`, `M`, `d`, `H`, `h`, `m`, `s`, `S`, `a`)
/// and escaped literals `'...'`. Matches `date-fns-jalali/lightFormat.js`.
pub fn lightFormat(
    allocator: std.mem.Allocator,
    dt: DateTime,
    format_str: []const u8,
): ([]u8)! {
    if (!isValid(dt)) return error.InvalidDate;
    const p = decomposeJalali(dt);
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);

    let i: usize = 0;
    while (i < format_str.len) {
        const ch = format_str[i];
        if (ch == '\'') {
            i += 1;
            if (i < format_str.len && format_str[i] == '\'') {
                try out.append(allocator, '\'');
                i += 1;
                continue;
            }
            while (i < format_str.len) {
                if (format_str[i] == '\'') {
                    i += 1;
                    if (i < format_str.len && format_str[i] == '\'') {
                        try out.append(allocator, '\'');
                        i += 1;
                        continue;
                    }
                    break;
                }
                try out.append(allocator, format_str[i]);
                i += 1;
            }
            continue;
        }

        if (isAlpha(ch)) {
            const start = i;
            while (i < format_str.len && format_str[i] == ch) : (i += 1) {}
            const len = i - start;
            switch (ch) {
                'y' => {
                    const y = if (p.year > 0) @as(i64, p.year) else @as(i64, 1 - p.year);
                    if (len == 2) {
                        try appendZeroPadded(&out, allocator, @rem(absI64(y), 100), 2);
                    } else {
                        try appendZeroPadded(&out, allocator, y, len);
                    }
                },
                'M' => try appendZeroPadded(&out, allocator, p.month + 1, len),
                'd' => try appendZeroPadded(&out, allocator, p.day, len),
                'H' => try appendZeroPadded(&out, allocator, p.hours, len),
                'h' => {
                    const h12 = if (@rem(p.hours, 12) == 0) 12 else @rem(p.hours, 12);
                    try appendZeroPadded(&out, allocator, h12, len);
                },
                'm' => try appendZeroPadded(&out, allocator, p.minutes, len),
                's' => try appendZeroPadded(&out, allocator, p.seconds, len),
                'S' => try appendFractionalSeconds(&out, allocator, p.milliseconds, len),
                'a' => {
                    if (p.hours >= 12) {
                        try out.appendSlice(allocator, if (len == 5) "p" else "PM");
                    } else {
                        try out.appendSlice(allocator, if (len == 5) "a" else "AM");
                    }
                },
                else => return error.InvalidToken,
            }
            continue;
        }

        try out.append(allocator, ch);
        i += 1;
    }

    return try out.toOwnedSlice(allocator);
}

// ============================================================================
// Standard ISO 8601 / RFC 3339 / RFC 7231 / ISO 9075 / ISO Duration Formatters
// ============================================================================

/// Formats `dt` according to ISO 8601 (Gregorian calendar for wire interchange, matching `date-fns-jalali/formatISO.js`).
pub fn formatISO(
    allocator: std.mem.Allocator,
    dt: DateTime,
    options: FormatISOOptions?,
): ([]u8)! {
    if (!isValid(dt)) return error.InvalidDate;
    const opts = options ?? FormatISOOptions{};
    const g = decomposeGregorian(dt);

    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);

    const date_sep: string = if (opts.format == IsoFormat.Extended) "-" else "";
    const time_sep: string = if (opts.format == IsoFormat.Extended) ":" else "";

    if (opts.representation != IsoRepresentation.Time) {
        try appendZeroPadded(&out, allocator, g.year, 4);
        try out.appendSlice(allocator, date_sep);
        try appendZeroPadded(&out, allocator, g.month + 1, 2);
        try out.appendSlice(allocator, date_sep);
        try appendZeroPadded(&out, allocator, g.day, 2);
    }

    if (opts.representation != IsoRepresentation.Date) {
        if (opts.representation == IsoRepresentation.Complete) {
            try out.append(allocator, 'T');
        }
        try appendZeroPadded(&out, allocator, g.hours, 2);
        try out.appendSlice(allocator, time_sep);
        try appendZeroPadded(&out, allocator, g.minutes, 2);
        try out.appendSlice(allocator, time_sep);
        try appendZeroPadded(&out, allocator, g.seconds, 2);
        try appendTimezoneOffset(&out, allocator, dt.tz_offset_min, true, opts.format == IsoFormat.Extended, false);
    }

    return try out.toOwnedSlice(allocator);
}

/// Formats `dt` according to ISO 9075 (SQL datetime format, e.g. `1403-01-01 12:30:00` in Jalali or Gregorian).
/// Note: upstream `date-fns-jalali/formatISO9075.js` uses `_core/getFullYear`, `_core/getMonth`, `_core/getDate`,
/// so `formatISO9075` outputs **Jalali** year-month-day!
pub fn formatISO9075(
    allocator: std.mem.Allocator,
    dt: DateTime,
    options: FormatISOOptions?,
): ([]u8)! {
    if (!isValid(dt)) return error.InvalidDate;
    const opts = options ?? FormatISOOptions{};
    const p = decomposeJalali(dt);

    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);

    const date_sep: string = if (opts.format == IsoFormat.Extended) "-" else "";
    const time_sep: string = if (opts.format == IsoFormat.Extended) ":" else "";

    if (opts.representation != IsoRepresentation.Time) {
        try appendZeroPadded(&out, allocator, p.year, 4);
        try out.appendSlice(allocator, date_sep);
        try appendZeroPadded(&out, allocator, p.month + 1, 2);
        try out.appendSlice(allocator, date_sep);
        try appendZeroPadded(&out, allocator, p.day, 2);
    }

    if (opts.representation != IsoRepresentation.Date) {
        if (opts.representation == IsoRepresentation.Complete) {
            try out.append(allocator, ' ');
        }
        try appendZeroPadded(&out, allocator, p.hours, 2);
        try out.appendSlice(allocator, time_sep);
        try appendZeroPadded(&out, allocator, p.minutes, 2);
        try out.appendSlice(allocator, time_sep);
        try appendZeroPadded(&out, allocator, p.seconds, 2);
    }

    return try out.toOwnedSlice(allocator);
}

/// Formats `dt` according to RFC 3339 (e.g. `2024-03-20T00:00:00Z` or with fractional seconds).
/// Matches `date-fns-jalali/formatRFC3339.js`.
pub fn formatRFC3339(
    allocator: std.mem.Allocator,
    dt: DateTime,
    options: FormatRFC3339Options?,
): ([]u8)! {
    if (!isValid(dt)) return error.InvalidDate;
    const frac = if (o := options) o.fraction_digits else 0;
    const g = decomposeGregorian(dt);

    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);

    try appendZeroPadded(&out, allocator, g.year, 4);
    try out.append(allocator, '-');
    try appendZeroPadded(&out, allocator, g.month + 1, 2);
    try out.append(allocator, '-');
    try appendZeroPadded(&out, allocator, g.day, 2);
    try out.append(allocator, 'T');
    try appendZeroPadded(&out, allocator, g.hours, 2);
    try out.append(allocator, ':');
    try appendZeroPadded(&out, allocator, g.minutes, 2);
    try out.append(allocator, ':');
    try appendZeroPadded(&out, allocator, g.seconds, 2);

    if (frac > 0) {
        const digits: usize = if (frac > 3) 3 else @as(usize, frac);
        try out.append(allocator, '.');
        try appendFractionalSeconds(&out, allocator, g.milliseconds, digits);
    }

    try appendTimezoneOffset(&out, allocator, dt.tz_offset_min, true, true, false);
    return try out.toOwnedSlice(allocator);
}

const RFC7231_DAYS: [7]string = [ "Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat" ];
const RFC7231_MONTHS: [12]string = [
    "Jan", "Feb", "Mar", "Apr", "May", "Jun",
    "Jul", "Aug", "Sep", "Oct", "Nov", "Dec",
];

/// Formats `dt` according to RFC 7231 HTTP-date format (UTC GMT, e.g. `Wed, 20 Mar 2024 00:00:00 GMT`).
/// Matches `date-fns-jalali/formatRFC7231.js`.
pub fn formatRFC7231(allocator: std.mem.Allocator, dt: DateTime): ([]u8)! {
    if (!isValid(dt)) return error.InvalidDate;
    // RFC 7231 is always UTC (offset 0)
    const utc_dt = DateTime{ .epoch_ms = dt.epoch_ms, .valid = true, .tz_offset_min = 0 };
    const g = decomposeGregorian(utc_dt);

    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);

    try out.appendSlice(allocator, RFC7231_DAYS[@as(usize, @intCast(g.weekday))]);
    try out.appendSlice(allocator, ", ");
    try appendZeroPadded(&out, allocator, g.day, 2);
    try out.append(allocator, ' ');
    try out.appendSlice(allocator, RFC7231_MONTHS[@as(usize, @intCast(g.month))]);
    try out.append(allocator, ' ');
    try appendZeroPadded(&out, allocator, g.year, 4);
    try out.append(allocator, ' ');
    try appendZeroPadded(&out, allocator, g.hours, 2);
    try out.append(allocator, ':');
    try appendZeroPadded(&out, allocator, g.minutes, 2);
    try out.append(allocator, ':');
    try appendZeroPadded(&out, allocator, g.seconds, 2);
    try out.appendSlice(allocator, " GMT");

    return try out.toOwnedSlice(allocator);
}

/// Formats a `Duration` as an ISO 8601 duration string (e.g. `P1Y2M3DT4H5M6S`).
/// Matches `date-fns-jalali/formatISODuration.js`.
pub fn formatISODuration(allocator: std.mem.Allocator, duration: Duration): ([]u8)! {
    return try std.fmt.allocPrint(
        allocator,
        "P{d}Y{d}M{d}DT{d}H{d}M{d}S",
        .{
            duration.years,
            duration.months,
            duration.days,
            duration.hours,
            duration.minutes,
            duration.seconds,
        },
    );
}

// ============================================================================
// Distance, Relative & Duration Formatters
// ============================================================================

/// Returns the human-readable distance between `date` and `base_date` in words.
/// Matches `date-fns-jalali/formatDistance.js`.
pub fn formatDistance(
    allocator: std.mem.Allocator,
    date: DateTime,
    base_date: DateTime,
    options: FormatDistanceOptions?,
): ([]u8)! {
    if (!isValid(date) || !isValid(base_date)) return error.InvalidDate;
    const opts = options ?? FormatDistanceOptions{};
    const loc = resolveLocale(opts.locale);

    const cmp = compareAsc(date, base_date) ?? return error.InvalidDate;
    const earlier = if (cmp > 0) base_date else date;
    const later = if (cmp > 0) date else base_date;

    const seconds = differenceInSeconds(later, earlier, null) ?? 0;
    const minutes = @as(i64, @intFromFloat(@round(@as(f64, @floatFromInt(seconds)) / 60.0)));

    const loc_opts = FormatDistanceLocaleOptions{
        .add_suffix = opts.add_suffix,
        .comparison = cmp,
    };

    if (minutes < 2) {
        if (opts.include_seconds) {
            if (seconds < 5) {
                return try formatDistanceLocale(allocator, loc, DistanceToken.LessThanXSeconds, 5, loc_opts);
            } else if (seconds < 10) {
                return try formatDistanceLocale(allocator, loc, DistanceToken.LessThanXSeconds, 10, loc_opts);
            } else if (seconds < 20) {
                return try formatDistanceLocale(allocator, loc, DistanceToken.LessThanXSeconds, 20, loc_opts);
            } else if (seconds < 40) {
                return try formatDistanceLocale(allocator, loc, DistanceToken.HalfAMinute, 0, loc_opts);
            } else if (seconds < 60) {
                return try formatDistanceLocale(allocator, loc, DistanceToken.LessThanXMinutes, 1, loc_opts);
            } else {
                return try formatDistanceLocale(allocator, loc, DistanceToken.XMinutes, 1, loc_opts);
            }
        } else {
            if (minutes == 0) {
                return try formatDistanceLocale(allocator, loc, DistanceToken.LessThanXMinutes, 1, loc_opts);
            } else {
                return try formatDistanceLocale(allocator, loc, DistanceToken.XMinutes, minutes, loc_opts);
            }
        }
    } else if (minutes < 45) {
        return try formatDistanceLocale(allocator, loc, DistanceToken.XMinutes, minutes, loc_opts);
    } else if (minutes < 90) {
        return try formatDistanceLocale(allocator, loc, DistanceToken.AboutXHours, 1, loc_opts);
    } else if (minutes < minutesInDay) {
        const hours = @as(i64, @intFromFloat(@round(@as(f64, @floatFromInt(minutes)) / 60.0)));
        return try formatDistanceLocale(allocator, loc, DistanceToken.AboutXHours, hours, loc_opts);
    } else if (minutes < 2520) {
        return try formatDistanceLocale(allocator, loc, DistanceToken.XDays, 1, loc_opts);
    } else if (minutes < minutesInMonth) {
        const days = @as(i64, @intFromFloat(@round(@as(f64, @floatFromInt(minutes)) / @as(f64, @floatFromInt(minutesInDay)))));
        return try formatDistanceLocale(allocator, loc, DistanceToken.XDays, days, loc_opts);
    } else if (minutes < minutesInMonth * 2) {
        const months = @as(i64, @intFromFloat(@round(@as(f64, @floatFromInt(minutes)) / @as(f64, @floatFromInt(minutesInMonth)))));
        return try formatDistanceLocale(allocator, loc, DistanceToken.AboutXMonths, months, loc_opts);
    }

    const months = differenceInMonths(later, earlier) ?? 0;
    if (months < 12) {
        const nearest_month = @as(i64, @intFromFloat(@round(@as(f64, @floatFromInt(minutes)) / @as(f64, @floatFromInt(minutesInMonth)))));
        return try formatDistanceLocale(allocator, loc, DistanceToken.XMonths, nearest_month, loc_opts);
    }

    const months_since_start_of_year = @rem(months, 12);
    const years = divFloor(months, 12);
    if (months_since_start_of_year < 3) {
        return try formatDistanceLocale(allocator, loc, DistanceToken.AboutXYears, years, loc_opts);
    } else if (months_since_start_of_year < 9) {
        return try formatDistanceLocale(allocator, loc, DistanceToken.OverXYears, years, loc_opts);
    } else {
        return try formatDistanceLocale(allocator, loc, DistanceToken.AlmostXYears, years + 1, loc_opts);
    }
}

/// Returns the strict distance between `date` and `base_date` without approximations ("about", "almost").
/// Matches `date-fns-jalali/formatDistanceStrict.js`.
pub fn formatDistanceStrict(
    allocator: std.mem.Allocator,
    date: DateTime,
    base_date: DateTime,
    options: FormatDistanceStrictOptions?,
): ([]u8)! {
    if (!isValid(date) || !isValid(base_date)) return error.InvalidDate;
    const opts = options ?? FormatDistanceStrictOptions{};
    const loc = resolveLocale(opts.locale);

    const cmp = compareAsc(date, base_date) ?? return error.InvalidDate;
    const earlier = if (cmp > 0) base_date else date;
    const later = if (cmp > 0) date else base_date;

    const diff_ms = later.epoch_ms - earlier.epoch_ms;
    const seconds_f = @as(f64, @floatFromInt(diff_ms)) / 1000.0;
    const minutes_f = seconds_f / 60.0;

    let unit = opts.unit;
    if (unit == DistanceStrictUnit.Auto) {
        if (minutes_f < 1.0) {
            unit = DistanceStrictUnit.Second;
        } else if (minutes_f < 60.0) {
            unit = DistanceStrictUnit.Minute;
        } else if (minutes_f < @as(f64, @floatFromInt(minutesInDay))) {
            unit = DistanceStrictUnit.Hour;
        } else if (minutes_f < @as(f64, @floatFromInt(minutesInMonth))) {
            unit = DistanceStrictUnit.Day;
        } else if (minutes_f < @as(f64, @floatFromInt(minutesInYear))) {
            unit = DistanceStrictUnit.Month;
        } else {
            unit = DistanceStrictUnit.Year;
        }
    }

    const loc_opts = FormatDistanceLocaleOptions{
        .add_suffix = opts.add_suffix,
        .comparison = cmp,
    };

    return switch (unit) {
        DistanceStrictUnit.Auto, DistanceStrictUnit.Second =>
            try formatDistanceLocale(allocator, loc, DistanceToken.XSeconds, applyRounding(seconds_f, opts.rounding_method), loc_opts),
        DistanceStrictUnit.Minute =>
            try formatDistanceLocale(allocator, loc, DistanceToken.XMinutes, applyRounding(minutes_f, opts.rounding_method), loc_opts),
        DistanceStrictUnit.Hour =>
            try formatDistanceLocale(allocator, loc, DistanceToken.XHours, applyRounding(minutes_f / 60.0, opts.rounding_method), loc_opts),
        DistanceStrictUnit.Day =>
            try formatDistanceLocale(allocator, loc, DistanceToken.XDays, applyRounding(minutes_f / @as(f64, @floatFromInt(minutesInDay)), opts.rounding_method), loc_opts),
        DistanceStrictUnit.Month =>
            try formatDistanceLocale(allocator, loc, DistanceToken.XMonths, applyRounding(minutes_f / @as(f64, @floatFromInt(minutesInMonth)), opts.rounding_method), loc_opts),
        DistanceStrictUnit.Year =>
            try formatDistanceLocale(allocator, loc, DistanceToken.XYears, applyRounding(minutes_f / @as(f64, @floatFromInt(minutesInYear)), opts.rounding_method), loc_opts),
    };
}

/// Returns the distance between `date` and `now()` in words.
pub fn formatDistanceToNow(
    allocator: std.mem.Allocator,
    date: DateTime,
    options: FormatDistanceOptions?,
): ([]u8)! {
    return try formatDistance(allocator, date, now(), options);
}

/// Returns the strict distance between `date` and `now()` in words.
pub fn formatDistanceToNowStrict(
    allocator: std.mem.Allocator,
    date: DateTime,
    options: FormatDistanceStrictOptions?,
): ([]u8)! {
    return try formatDistanceStrict(allocator, date, now(), options);
}

/// Formats `date` relative to `base_date` (e.g. "دیروز در 12:00 ق.ظ." or "yesterday at 12:00 AM").
/// Matches `date-fns-jalali/formatRelative.js`.
pub fn formatRelative(
    allocator: std.mem.Allocator,
    date: DateTime,
    base_date: DateTime,
    options: FormatRelativeOptions?,
): ([]u8)! {
    if (!isValid(date) || !isValid(base_date)) return error.InvalidDate;
    const opts = options ?? FormatRelativeOptions{};
    const loc = resolveLocale(opts.locale);

    const diff = differenceInCalendarDays(date, base_date) ?? return error.InvalidDate;
    const token: RelativeToken = if (diff < -6) RelativeToken.Other
        else if (diff < -1) RelativeToken.LastWeek
        else if (diff < 0) RelativeToken.Yesterday
        else if (diff < 1) RelativeToken.Today
        else if (diff < 2) RelativeToken.Tomorrow
        else if (diff < 7) RelativeToken.NextWeek
        else RelativeToken.Other;

    const pattern = formatRelativePattern(loc, token);
    return try format(allocator, date, pattern, FormatOptions{
        .locale = loc,
        .week_starts_on = opts.week_starts_on,
    });
}

/// Formats a `Duration` struct into a localized human-readable string (e.g. `"2 سال 3 ماه 5 روز"` or `"2 years 3 months 5 days"`).
/// Matches `date-fns-jalali/formatDuration.js`.
pub fn formatDuration(
    allocator: std.mem.Allocator,
    duration: Duration,
    options: FormatDurationOptions?,
): ([]u8)! {
    const opts = options ?? FormatDurationOptions{};
    const loc = resolveLocale(opts.locale);

    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);

    const tokens: [7]DistanceToken = [
        DistanceToken.XYears,
        DistanceToken.XMonths,
        DistanceToken.XWeeks,
        DistanceToken.XDays,
        DistanceToken.XHours,
        DistanceToken.XMinutes,
        DistanceToken.XSeconds,
    ];
    const values: [7]i64 = [
        duration.years,
        duration.months,
        duration.weeks,
        duration.days,
        duration.hours,
        duration.minutes,
        duration.seconds,
    ];

    let first = true;
    let i: usize = 0;
    while (i < 7) : (i += 1) {
        const val = values[i];
        if (val != 0 || opts.zero) {
            if (!first) {
                try out.appendSlice(allocator, opts.delimiter);
            }
            const part = try formatDistanceLocale(allocator, loc, tokens[i], val, null);
            defer allocator.free(part);
            try out.appendSlice(allocator, part);
            first = false;
        }
    }

    return try out.toOwnedSlice(allocator);
}
