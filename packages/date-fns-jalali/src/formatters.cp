// Modular UTS #35 token formatters, light formatters, long formatters, and protected token guards.
// Ported from date-fns-jalali@4.4.0-2 (_lib/format/formatters.js, _lib/format/lightFormatters.js,
// _lib/format/longFormatters.js, _lib/protectedTokens.js, _lib/addLeadingZeros.js).

const std = @import("std");
import { OwnedBytes } from "cap:col";

import {
    DateTime,
    WeekOptions,
    LocaleCode,
    FullJalaliParts,
    DateFnsError,
    isValid,
    decomposeJalali,
    appendZeroPadded,
    absI64,
    divTrunc,
} from "./core.cp";
import {
    getEra,
    getQuarter,
    getDayOfYear,
    getWeek,
    getWeekYear,
    getISOWeek,
    getISOWeekYear,
    getISODay,
    getLocalDayOfWeek,
    getUnixTime,
} from "./getters.cp";
import {
    LocaleWidth,
    LongFormatWidth,
    DayPeriod,
    localizeEra,
    localizeQuarter,
    localizeMonth,
    localizeDay,
    localizeDayPeriod,
    localizeOrdinalNumber,
    formatLongDate,
    formatLongTime,
    formatLongDateTime,
} from "./locale.cp";

// ============================================================================
// Protected Tokens Validation (_lib/protectedTokens.js)
// ============================================================================

/// Returns `true` if `token` is a protected day-of-year token (`D` or `DD`) that users
/// commonly confuse with day-of-month (`d` or `dd`).
pub fn isProtectedDayOfYearToken(token: []const u8): bool {
    return std.mem.eql(u8, token, "D") || std.mem.eql(u8, token, "DD");
}

/// Returns `true` if `token` is a protected week-numbering year token (`YY` or `YYYY`) that users
/// commonly confuse with calendar year (`yy` or `yyyy`).
pub fn isProtectedWeekYearToken(token: []const u8): bool {
    return std.mem.eql(u8, token, "YY") || std.mem.eql(u8, token, "YYYY");
}

/// Validates whether a token is allowed under strict date-fns-jalali token protection rules.
/// Returns `error.InvalidToken` if a protected token is used without opting in.
pub fn validateProtectedToken(
    token: []const u8,
    allow_additional_day_of_year: bool,
    allow_additional_week_year: bool,
): void! {
    if (!allow_additional_day_of_year && isProtectedDayOfYearToken(token)) {
        return error.InvalidToken;
    }
    if (!allow_additional_week_year && isProtectedWeekYearToken(token)) {
        return error.InvalidToken;
    }
}

/// Zero-pads an integer to `target_length` digits, preserving any leading `-` sign.
/// Matches `date-fns-jalali/_lib/addLeadingZeros.js`.
pub fn addLeadingZeros(
    allocator: std.mem.Allocator,
    number: i64,
    target_length: usize,
): ([]u8)! {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    try appendZeroPadded(&out, allocator, number, target_length);
    return try out.toOwnedSlice(allocator);
}

// ============================================================================
// Individual UTS #35 Token Formatter Functions (_lib/format/formatters.js)
// ============================================================================

/// Formats the Era token (`G`, `GG`, `GGG`, `GGGG`, `GGGGG`).
pub fn formatEraToken(
    allocator: std.mem.Allocator,
    dt: DateTime,
    token: []const u8,
    locale: LocaleCode,
): ([]u8)! {
    if (!isValid(dt)) return error.InvalidDate;
    const era = getEra(dt) ?? 1;
    const width = if (token.len <= 3) LocaleWidth.Abbreviated
        else if (token.len == 4) LocaleWidth.Wide
        else LocaleWidth.Narrow;
    return try unsafe { allocator.dupe(u8, localizeEra(locale, era, width)) };
}

/// Formats the Jalali calendar year token (`y`, `yo`, `yy`, `yyy`, `yyyy`).
pub fn formatYearToken(
    allocator: std.mem.Allocator,
    dt: DateTime,
    token: []const u8,
    locale: LocaleCode,
): ([]u8)! {
    if (!isValid(dt)) return error.InvalidDate;
    const p = decomposeJalali(dt);
    const signed_y: i64 = if (p.year > 0) @as(i64, p.year) else @as(i64, 1 - p.year);
    if (token.len == 2 && token[1] == 'o') {
        return try localizeOrdinalNumber(allocator, locale, signed_y);
    }
    if (token.len == 2) {
        return try addLeadingZeros(allocator, @rem(absI64(signed_y), 100), 2);
    }
    return try addLeadingZeros(allocator, signed_y, token.len);
}

/// Formats the local week-numbering year token (`Y`, `Yo`, `YY`, `YYY`, `YYYY`).
pub fn formatLocalWeekYearToken(
    allocator: std.mem.Allocator,
    dt: DateTime,
    token: []const u8,
    locale: LocaleCode,
    week_opts: WeekOptions?,
): ([]u8)! {
    if (!isValid(dt)) return error.InvalidDate;
    const wy = @as(i64, getWeekYear(dt, week_opts) ?? return error.InvalidDate);
    const abs_wy = if (wy > 0) wy else 1 - wy;
    if (token.len == 2 && token[1] == 'o') {
        return try localizeOrdinalNumber(allocator, locale, abs_wy);
    }
    if (token.len == 2) {
        return try addLeadingZeros(allocator, @rem(absI64(abs_wy), 100), 2);
    }
    return try addLeadingZeros(allocator, abs_wy, token.len);
}

/// Formats the ISO week-numbering year token (`R`, `RR`, `RRR`, `RRRR`).
pub fn formatISOWeekYearToken(
    allocator: std.mem.Allocator,
    dt: DateTime,
    token: []const u8,
): ([]u8)! {
    if (!isValid(dt)) return error.InvalidDate;
    const iy = @as(i64, getISOWeekYear(dt) ?? return error.InvalidDate);
    return try addLeadingZeros(allocator, iy, token.len);
}

/// Formats the extended year token (`u`, `uu`, `uuu`, `uuuu`).
pub fn formatExtendedYearToken(
    allocator: std.mem.Allocator,
    dt: DateTime,
    token: []const u8,
): ([]u8)! {
    if (!isValid(dt)) return error.InvalidDate;
    const p = decomposeJalali(dt);
    return try addLeadingZeros(allocator, @as(i64, p.year), token.len);
}

/// Formats the Jalali quarter token (`Q`, `Qo`, `QQ`, `QQQ`, `QQQQ`, `QQQQQ` or `q..`).
pub fn formatQuarterToken(
    allocator: std.mem.Allocator,
    dt: DateTime,
    token: []const u8,
    locale: LocaleCode,
): ([]u8)! {
    if (!isValid(dt)) return error.InvalidDate;
    const q = getQuarter(dt) ?? 1;
    if (token.len == 2 && token[1] == 'o') {
        return try localizeOrdinalNumber(allocator, locale, @as(i64, q));
    }
    if (token.len <= 2) {
        return try addLeadingZeros(allocator, @as(i64, q), token.len);
    }
    const width = if (token.len == 3) LocaleWidth.Abbreviated
        else if (token.len == 4) LocaleWidth.Wide
        else LocaleWidth.Narrow;
    return try unsafe { allocator.dupe(u8, localizeQuarter(locale, q, width)) };
}

/// Formats the Jalali month token (`M`, `Mo`, `MM`, `MMM`, `MMMM`, `MMMMM` or `L..`).
pub fn formatMonthToken(
    allocator: std.mem.Allocator,
    dt: DateTime,
    token: []const u8,
    locale: LocaleCode,
): ([]u8)! {
    if (!isValid(dt)) return error.InvalidDate;
    const p = decomposeJalali(dt);
    if (token.len == 2 && token[1] == 'o') {
        return try localizeOrdinalNumber(allocator, locale, @as(i64, p.month + 1));
    }
    if (token.len <= 2) {
        return try addLeadingZeros(allocator, @as(i64, p.month + 1), token.len);
    }
    const width = if (token.len == 3) LocaleWidth.Abbreviated
        else if (token.len == 4) LocaleWidth.Wide
        else LocaleWidth.Narrow;
    return try unsafe { allocator.dupe(u8, localizeMonth(locale, p.month, width)) };
}

/// Formats the local week of Jalali year token (`w`, `wo`, `ww`).
pub fn formatLocalWeekToken(
    allocator: std.mem.Allocator,
    dt: DateTime,
    token: []const u8,
    locale: LocaleCode,
    week_opts: WeekOptions?,
): ([]u8)! {
    if (!isValid(dt)) return error.InvalidDate;
    const w = getWeek(dt, week_opts) ?? 1;
    if (token.len == 2 && token[1] == 'o') {
        return try localizeOrdinalNumber(allocator, locale, @as(i64, w));
    }
    return try addLeadingZeros(allocator, @as(i64, w), token.len);
}

/// Formats the ISO week of Jalali year token (`I`, `Io`, `II`).
pub fn formatISOWeekToken(
    allocator: std.mem.Allocator,
    dt: DateTime,
    token: []const u8,
    locale: LocaleCode,
): ([]u8)! {
    if (!isValid(dt)) return error.InvalidDate;
    const iw = getISOWeek(dt) ?? 1;
    if (token.len == 2 && token[1] == 'o') {
        return try localizeOrdinalNumber(allocator, locale, @as(i64, iw));
    }
    return try addLeadingZeros(allocator, @as(i64, iw), token.len);
}

/// Formats the day of Jalali month token (`d`, `do`, `dd`).
pub fn formatDayOfMonthToken(
    allocator: std.mem.Allocator,
    dt: DateTime,
    token: []const u8,
    locale: LocaleCode,
): ([]u8)! {
    if (!isValid(dt)) return error.InvalidDate;
    const p = decomposeJalali(dt);
    if (token.len == 2 && token[1] == 'o') {
        return try localizeOrdinalNumber(allocator, locale, @as(i64, p.day));
    }
    return try addLeadingZeros(allocator, @as(i64, p.day), token.len);
}

/// Formats the day of Jalali year token (`D`, `Do`, `DD`, `DDD`).
pub fn formatDayOfYearToken(
    allocator: std.mem.Allocator,
    dt: DateTime,
    token: []const u8,
    locale: LocaleCode,
): ([]u8)! {
    if (!isValid(dt)) return error.InvalidDate;
    const doy = getDayOfYear(dt) ?? 1;
    if (token.len == 2 && token[1] == 'o') {
        return try localizeOrdinalNumber(allocator, locale, @as(i64, doy));
    }
    return try addLeadingZeros(allocator, @as(i64, doy), token.len);
}

/// Formats the day of week token (`E..EEEEEE`).
pub fn formatDayOfWeekToken(
    allocator: std.mem.Allocator,
    dt: DateTime,
    token: []const u8,
    locale: LocaleCode,
): ([]u8)! {
    if (!isValid(dt)) return error.InvalidDate;
    const p = decomposeJalali(dt);
    const width = if (token.len <= 3) LocaleWidth.Abbreviated
        else if (token.len == 4) LocaleWidth.Wide
        else if (token.len == 5) LocaleWidth.Narrow
        else LocaleWidth.Short;
    return try unsafe { allocator.dupe(u8, localizeDay(locale, p.weekday, width)) };
}

/// Formats the local day of week token (`e..eeeeee` or `c..cccccc`).
pub fn formatLocalDayOfWeekToken(
    allocator: std.mem.Allocator,
    dt: DateTime,
    token: []const u8,
    locale: LocaleCode,
    week_opts: WeekOptions?,
): ([]u8)! {
    if (!isValid(dt)) return error.InvalidDate;
    if (token.len == 2 && token[1] == 'o') {
        const lday = getLocalDayOfWeek(dt, week_opts) ?? 1;
        return try localizeOrdinalNumber(allocator, locale, @as(i64, lday));
    }
    if (token.len <= 2) {
        const lday = getLocalDayOfWeek(dt, week_opts) ?? 1;
        return try addLeadingZeros(allocator, @as(i64, lday), token.len);
    }
    return try formatDayOfWeekToken(allocator, dt, token, locale);
}

/// Formats the ISO day of week token (`i..iiiiii`).
pub fn formatISODayOfWeekToken(
    allocator: std.mem.Allocator,
    dt: DateTime,
    token: []const u8,
    locale: LocaleCode,
): ([]u8)! {
    if (!isValid(dt)) return error.InvalidDate;
    if (token.len == 2 && token[1] == 'o') {
        const isod = getISODay(dt) ?? 1;
        return try localizeOrdinalNumber(allocator, locale, @as(i64, isod));
    }
    if (token.len <= 2) {
        const isod = getISODay(dt) ?? 1;
        return try addLeadingZeros(allocator, @as(i64, isod), token.len);
    }
    return try formatDayOfWeekToken(allocator, dt, token, locale);
}

/// Formats the AM/PM day period token (`a..aaaaa`).
pub fn formatAMPMToken(
    allocator: std.mem.Allocator,
    dt: DateTime,
    token: []const u8,
    locale: LocaleCode,
): ([]u8)! {
    if (!isValid(dt)) return error.InvalidDate;
    const p = decomposeJalali(dt);
    const period = if (p.hours >= 12) DayPeriod.Pm else DayPeriod.Am;
    const width = if (token.len <= 3) LocaleWidth.Abbreviated
        else if (token.len == 4) LocaleWidth.Wide
        else LocaleWidth.Narrow;
    return try unsafe { allocator.dupe(u8, localizeDayPeriod(locale, period, width, true)) };
}

/// Formats the 12-hour clock token (`h`, `ho`, `hh`).
pub fn formatHour12Token(
    allocator: std.mem.Allocator,
    dt: DateTime,
    token: []const u8,
    locale: LocaleCode,
): ([]u8)! {
    if (!isValid(dt)) return error.InvalidDate;
    const p = decomposeJalali(dt);
    const h12 = if (@rem(p.hours, 12) == 0) 12 else @rem(p.hours, 12);
    if (token.len == 2 && token[1] == 'o') {
        return try localizeOrdinalNumber(allocator, locale, @as(i64, h12));
    }
    return try addLeadingZeros(allocator, @as(i64, h12), token.len);
}

/// Formats the 24-hour clock token (`H`, `Ho`, `HH`).
pub fn formatHour24Token(
    allocator: std.mem.Allocator,
    dt: DateTime,
    token: []const u8,
    locale: LocaleCode,
): ([]u8)! {
    if (!isValid(dt)) return error.InvalidDate;
    const p = decomposeJalali(dt);
    if (token.len == 2 && token[1] == 'o') {
        return try localizeOrdinalNumber(allocator, locale, @as(i64, p.hours));
    }
    return try addLeadingZeros(allocator, @as(i64, p.hours), token.len);
}

/// Formats the minute token (`m`, `mo`, `mm`).
pub fn formatMinuteToken(
    allocator: std.mem.Allocator,
    dt: DateTime,
    token: []const u8,
    locale: LocaleCode,
): ([]u8)! {
    if (!isValid(dt)) return error.InvalidDate;
    const p = decomposeJalali(dt);
    if (token.len == 2 && token[1] == 'o') {
        return try localizeOrdinalNumber(allocator, locale, @as(i64, p.minutes));
    }
    return try addLeadingZeros(allocator, @as(i64, p.minutes), token.len);
}

/// Formats the second token (`s`, `so`, `ss`).
pub fn formatSecondToken(
    allocator: std.mem.Allocator,
    dt: DateTime,
    token: []const u8,
    locale: LocaleCode,
): ([]u8)! {
    if (!isValid(dt)) return error.InvalidDate;
    const p = decomposeJalali(dt);
    if (token.len == 2 && token[1] == 'o') {
        return try localizeOrdinalNumber(allocator, locale, @as(i64, p.seconds));
    }
    return try addLeadingZeros(allocator, @as(i64, p.seconds), token.len);
}

/// Formats a localized long date/time token (`P..PPPP`, `p..pppp`, `Pp..PPPPpppp`) into its pattern string.
/// Matches `date-fns-jalali/_lib/format/longFormatters.js`.
pub fn formatLongPatternToken(
    allocator: std.mem.Allocator,
    token: []const u8,
    locale: LocaleCode,
): ([]u8)! {
    if (token.len == 0) return try unsafe { allocator.dupe(u8, "") };
    if (token[0] == 'P') {
        let p_upper: usize = 0;
        while (p_upper < token.len && token[p_upper] == 'P') : (p_upper += 1) {}
        const d_width = if (p_upper == 1) LongFormatWidth.Short
            else if (p_upper == 2) LongFormatWidth.Medium
            else if (p_upper == 3) LongFormatWidth.Long
            else LongFormatWidth.Full;
        if (p_upper == token.len) {
            return try unsafe { allocator.dupe(u8, formatLongDate(locale, d_width)) };
        }
        const p_lower = token.len - p_upper;
        const t_width = if (p_lower == 1) LongFormatWidth.Short
            else if (p_lower == 2) LongFormatWidth.Medium
            else if (p_lower == 3) LongFormatWidth.Long
            else LongFormatWidth.Full;
        const d_pat = formatLongDate(locale, d_width);
        const t_pat = formatLongTime(locale, t_width);
        const tpl = formatLongDateTime(locale, d_width);
        let out = OwnedBytes.init(allocator);
        let k: usize = 0;
        while (k < tpl.len) {
            if (k + 8 <= tpl.len && std.mem.eql(u8, tpl[k .. k + 8], "{{date}}")) {
                try out.appendSlice(d_pat);
                k += 8;
            } else if (k + 8 <= tpl.len && std.mem.eql(u8, tpl[k .. k + 8], "{{time}}")) {
                try out.appendSlice(t_pat);
                k += 8;
            } else {
                try out.appendByte(tpl[k]);
                k += 1;
            }
        }
        return try out.toOwnedSlice();
    }
    if (token[0] == 'p') {
        const t_width = if (token.len == 1) LongFormatWidth.Short
            else if (token.len == 2) LongFormatWidth.Medium
            else if (token.len == 3) LongFormatWidth.Long
            else LongFormatWidth.Full;
        return try unsafe { allocator.dupe(u8, formatLongTime(locale, t_width)) };
    }
    return try unsafe { allocator.dupe(u8, token) };
}
