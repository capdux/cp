// Modular UTS #35 token parser library for Jalali calendar dates.
// Ported from date-fns-jalali@4.4.0-2 (parse/_lib/Parser.js, parse/_lib/Setter.js,
// parse/_lib/constants.js, parse/_lib/utils.js, and all 28 parsers in parse/_lib/parsers/*).

const std = @import("std");
import { isDigit, isAlpha } from "cap:ascii";
import {
    DateTime,
    WeekOptions,
    LocaleCode,
    millisecondsInSecond,
    millisecondsInMinute,
    isValid,
    invalidDate,
    fromJalaliWithOffset,
    fromEpochMsWithOffset,
    decomposeJalali,
    isLeapJalaaliYear,
    isValidJalaaliDate,
    jalaaliMonthLength,
    jalaliYearLength,
    resolveLocale,
    modFloor,
    divFloor,
} from "./core.cp";
import {
    setYear,
    setMonth,
    setDate,
    setDay,
    setISODay,
    setDayOfYear,
    setQuarter,
    setWeek,
    setWeekYear,
    setISOWeek,
    setISOWeekYear,
    setHours,
    setMinutes,
    setSeconds,
    setMilliseconds,
} from "./setters.cp";
import {
    LocaleWidth,
    matchEra,
    matchQuarter,
    matchMonth,
    matchDay,
    matchDayPeriodAmPm,
} from "./locale.cp";

// ============================================================================
// Parser Priority Constants (matching parse/_lib/parsers/* priority values)
// ============================================================================

pub const PRIORITY_ERA: i32 = 140;
pub const PRIORITY_YEAR: i32 = 130;
pub const PRIORITY_LOCAL_WEEK_YEAR: i32 = 130;
pub const PRIORITY_ISO_WEEK_YEAR: i32 = 130;
pub const PRIORITY_EXTENDED_YEAR: i32 = 130;
pub const PRIORITY_QUARTER: i32 = 120;
pub const PRIORITY_MONTH: i32 = 110;
pub const PRIORITY_LOCAL_WEEK: i32 = 100;
pub const PRIORITY_ISO_WEEK: i32 = 100;
pub const PRIORITY_DAY_OF_YEAR: i32 = 90;
pub const PRIORITY_DATE: i32 = 90;
pub const PRIORITY_DAY: i32 = 90;
pub const PRIORITY_LOCAL_DAY: i32 = 90;
pub const PRIORITY_ISO_DAY: i32 = 90;
pub const PRIORITY_AM_PM: i32 = 80;
pub const PRIORITY_DAY_PERIOD: i32 = 80;
pub const PRIORITY_HOUR: i32 = 70;
pub const PRIORITY_MINUTE: i32 = 60;
pub const PRIORITY_SECOND: i32 = 50;
pub const PRIORITY_FRACTION_OF_SECOND: i32 = 40;
pub const PRIORITY_TIMESTAMP: i32 = 20;
pub const PRIORITY_TIMEZONE: i32 = 10;

// ============================================================================
// Parser Flags, Token Kinds & Parse Result Types
// ============================================================================

/// Kind of UTS #35 parser token.
pub enum ParserTokenKind {
    Era,
    Year,
    LocalWeekYear,
    ISOWeekYear,
    ExtendedYear,
    Quarter,
    StandAloneQuarter,
    Month,
    StandAloneMonth,
    LocalWeek,
    ISOWeek,
    DayOfMonth,
    DayOfYear,
    DayOfWeek,
    LocalDay,
    StandAloneLocalDay,
    ISODay,
    AmPm,
    AmPmMidnight,
    DayPeriod,
    Hour1To12,
    Hour0To23,
    Hour0To11,
    Hour1To24,
    Minute,
    Second,
    FractionOfSecond,
    ISOTimezoneWithZ,
    ISOTimezone,
    TimestampSeconds,
    TimestampMilliseconds,
}

/// Flags shared across setters during multi-token date construction (matching `ParseFlags`).
pub struct ParseFlags {
    pub timestamp_is_set: bool = false,
    pub era: i32? = null,
    pub year_is_two_digit: bool = false,
    pub is_pm: bool? = null,
    pub tz_offset_min: i32? = null,
}

/// Output of an individual token parser: parsed integer value + remaining slice + validation status.
pub struct TokenParseResult {
    pub value: i64 = 0,
    pub consumed: usize = 0,
    pub is_two_digit_year: bool = false,
    pub is_pm: bool = false,
    pub valid: bool = true,
}

/// Context passed into individual parsers and setters.
pub struct ParserContext {
    pub locale: LocaleCode = LocaleCode.FaIR,
    pub week_starts_on: i32 = 6,
    pub first_week_contains_date: i32 = 1,
    pub ref_year: i32 = 1403,
    pub use_additional_week_year_tokens: bool = false,
    pub use_additional_day_of_year_tokens: bool = false,
}

/// A queued setter entry (sorted by descending priority before applying to the target `DateTime`).
pub struct SetterEntry {
    pub kind: ParserTokenKind = ParserTokenKind.Date,
    pub priority: i32 = 0,
    pub sub_priority: i32 = 0,
    pub value: i64 = 0,
    pub is_two_digit_year: bool = false,
}

// ============================================================================
// Core Numeric Parsing Utilities (parse/_lib/utils.js)
// ============================================================================

/// Normalizes a 2-digit Jalali year against a reference Jalali year so it falls within
/// `[ref_year - 50, ref_year + 49]` (matching `date-fns-jalali/parse/_lib/utils.js#normalizeTwoDigitYear`).
pub fn normalizeTwoDigitYear(two_digit_year: i32, current_year: i32): i32 {
    const century = @divFloor(current_year, 100) * 100;
    const candidate = century + two_digit_year;
    if (candidate - current_year > 50) {
        return candidate - 100;
    }
    if (current_year - candidate > 50) {
        return candidate + 100;
    }
    return candidate;
}

/// Returns `true` if `year` is a leap year in the Jalali calendar (matching `isLeapYearIndex`).
pub fn isLeapYearIndex(year: i32): bool {
    return isLeapJalaaliYear(year);
}

/// Parses exactly `n` ASCII digits from the start of `input`.
pub fn parseNDigits(n: usize, input: []const u8): TokenParseResult? {
    if (n == 0 || input.len < n) return null;
    let val: i64 = 0;
    let i: usize = 0;
    while (i < n) : (i += 1) {
        if (!isDigit(input[i])) return null;
        val = val * 10 + @as(i64, input[i] - '0');
    }
    return TokenParseResult{ .value = val, .consumed = n };
}

/// Parses an optional `+`/`-` sign followed by exactly `n` ASCII digits.
pub fn parseNDigitsSigned(n: usize, input: []const u8): TokenParseResult? {
    if (input.len == 0) return null;
    let neg = false;
    let start: usize = 0;
    if (input[0] == '-') {
        neg = true;
        start = 1;
    } else if (input[0] == '+') {
        start = 1;
    }
    const res = parseNDigits(n, input[start..]) ?? return null;
    return TokenParseResult{
        .value = if (neg) -res.value else res.value,
        .consumed = start + res.consumed,
    };
}

/// Parses between `min_d` and `max_d` ASCII digits from the start of `input`.
pub fn parseBoundedDigits(min_d: usize, max_d: usize, input: []const u8): TokenParseResult? {
    let i: usize = 0;
    let val: i64 = 0;
    while (i < input.len && i < max_d && isDigit(input[i])) : (i += 1) {
        val = val * 10 + @as(i64, input[i] - '0');
    }
    if (i < min_d) return null;
    return TokenParseResult{ .value = val, .consumed = i };
}

/// Parses an optional sign followed by 1 or more ASCII digits.
pub fn parseAnyDigitsSigned(input: []const u8): TokenParseResult? {
    if (input.len == 0) return null;
    let neg = false;
    let start: usize = 0;
    if (input[0] == '-') {
        neg = true;
        start = 1;
    } else if (input[0] == '+') {
        start = 1;
    }
    const res = parseBoundedDigits(1, 18, input[start..]) ?? return null;
    return TokenParseResult{
        .value = if (neg) -res.value else res.value,
        .consumed = start + res.consumed,
    };
}

/// Parses an ordinal number (digits + optional locale ordinal suffix like `-ام`, `st`, `nd`, `rd`, `th`).
pub fn parseOrdinalNumber(input: []const u8, locale: LocaleCode): TokenParseResult? {
    const num = parseBoundedDigits(1, 4, input) ?? return null;
    let extra: usize = 0;
    const rest = input[num.consumed..];
    if (locale == LocaleCode.FaIR) {
        const fa_suf = "-ام";
        if (rest.len >= fa_suf.len && std.mem.eql(u8, rest[0..fa_suf.len], fa_suf)) {
            extra = fa_suf.len;
        }
    } else if (rest.len >= 2) {
        const c0 = rest[0] | 0x20;
        const c1 = rest[1] | 0x20;
        if ((c0 == 's' && c1 == 't') || (c0 == 'n' && c1 == 'd') || (c0 == 'r' && c1 == 'd') || (c0 == 't' && c1 == 'h')) {
            extra = 2;
        }
    }
    return TokenParseResult{
        .value = num.value,
        .consumed = num.consumed + extra,
    };
}

/// Parses an ISO timezone offset (`Z`, `+HH`, `+HHmm`, `+HH:mm`, `-HH:mm`, etc.) into minutes east of UTC.
pub fn parseTimezonePattern(input: []const u8, allow_z: bool, require_colon: bool): TokenParseResult? {
    if (input.len == 0) return null;
    if (allow_z && (input[0] == 'Z' || input[0] == 'z')) {
        return TokenParseResult{ .value = 0, .consumed = 1 };
    }
    if (input[0] != '+' && input[0] != '-') return null;
    const sign: i64 = if (input[0] == '-') -1 else 1;
    const hh = parseNDigits(2, input[1..]) ?? return null;
    if (hh.value > 23) return null;

    let pos: usize = 3;
    let mm_val: i64 = 0;
    if (pos < input.len && input[pos] == ':') {
        const mm = parseNDigits(2, input[pos + 1 ..]) ?? return null;
        if (mm.value > 59) return null;
        mm_val = mm.value;
        pos += 3;
    } else if (!require_colon && pos + 2 <= input.len && isDigit(input[pos]) && isDigit(input[pos + 1])) {
        const mm = parseNDigits(2, input[pos..]) ?? return null;
        if (mm.value > 59) return null;
        mm_val = mm.value;
        pos += 2;
    } else if (require_colon) {
        return null;
    }

    return TokenParseResult{
        .value = sign * (hh.value * 60 + mm_val),
        .consumed = pos,
    };
}

// ============================================================================
// Individual UTS #35 Token Parsers (all 28 upstream parsers)
// ============================================================================

/// 1. EraParser (`G`, `GG`, `GGG`, `GGGG`, `GGGGG`)
pub fn parseEraToken(input: []const u8, token: []const u8, ctx: ParserContext): TokenParseResult? {
    * = token;
    const m = matchEra(ctx.locale, input) ?? return null;
    return TokenParseResult{ .value = @as(i64, m.value), .consumed = m.consumed };
}

/// 2. YearParser (`y`, `yo`, `yy`, `yyy`, `yyyy`)
pub fn parseYearToken(input: []const u8, token: []const u8, ctx: ParserContext): TokenParseResult? {
    if (token.len == 2 && token[1] == 'o') {
        return parseOrdinalNumber(input, ctx.locale);
    }
    if (token.len == 1) {
        return parseBoundedDigits(1, 6, input);
    }
    if (token.len == 2) {
        const res = parseNDigits(2, input) ?? return null;
        return TokenParseResult{
            .value = res.value,
            .consumed = res.consumed,
            .is_two_digit_year = true,
        };
    }
    return parseNDigits(token.len, input);
}

/// 3. LocalWeekYearParser (`Y`, `Yo`, `YY`, `YYY`, `YYYY`)
pub fn parseLocalWeekYearToken(input: []const u8, token: []const u8, ctx: ParserContext): TokenParseResult? {
    if (token.len == 2 && token[1] == 'o') {
        return parseOrdinalNumber(input, ctx.locale);
    }
    if (token.len == 1) {
        return parseBoundedDigits(1, 6, input);
    }
    if (token.len == 2) {
        const res = parseNDigits(2, input) ?? return null;
        return TokenParseResult{
            .value = res.value,
            .consumed = res.consumed,
            .is_two_digit_year = true,
        };
    }
    return parseNDigits(token.len, input);
}

/// 4. ISOWeekYearParser (`R`, `RR`, `RRR`, `RRRR`)
pub fn parseISOWeekYearToken(input: []const u8, token: []const u8): TokenParseResult? {
    if (token.len == 1) {
        return parseAnyDigitsSigned(input);
    }
    return parseNDigitsSigned(token.len, input);
}

/// 5. ExtendedYearParser (`u`, `uu`, `uuu`, `uuuu`)
pub fn parseExtendedYearToken(input: []const u8, token: []const u8): TokenParseResult? {
    if (token.len == 1) {
        return parseAnyDigitsSigned(input);
    }
    return parseNDigitsSigned(token.len, input);
}

/// 6. QuarterParser (`Q`, `Qo`, `QQ`, `QQQ`, `QQQQ`, `QQQQQ`)
pub fn parseQuarterToken(input: []const u8, token: []const u8, ctx: ParserContext): TokenParseResult? {
    if (token.len == 2 && token[1] == 'o') {
        const r = parseOrdinalNumber(input, ctx.locale) ?? return null;
        if (r.value < 1 || r.value > 4) return null;
        return r;
    }
    if (token.len == 1) {
        const r = parseNDigits(1, input) ?? return null;
        if (r.value < 1 || r.value > 4) return null;
        return r;
    }
    if (token.len == 2) {
        const r = parseNDigits(2, input) ?? return null;
        if (r.value < 1 || r.value > 4) return null;
        return r;
    }
    const m = matchQuarter(ctx.locale, input) ?? return null;
    return TokenParseResult{ .value = @as(i64, m.value), .consumed = m.consumed };
}

/// 7. StandAloneQuarterParser (`q`, `qo`, `qq`, `qqq`, `qqqq`, `qqqqq`)
pub fn parseStandAloneQuarterToken(input: []const u8, token: []const u8, ctx: ParserContext): TokenParseResult? {
    return parseQuarterToken(input, token, ctx);
}

/// 8. MonthParser (`M`, `Mo`, `MM`, `MMM`, `MMMM`, `MMMMM`) — returns 0-based Jalali month (`0..11`).
pub fn parseMonthToken(input: []const u8, token: []const u8, ctx: ParserContext): TokenParseResult? {
    if (token.len == 2 && token[1] == 'o') {
        const r = parseOrdinalNumber(input, ctx.locale) ?? return null;
        if (r.value < 1 || r.value > 12) return null;
        return TokenParseResult{ .value = r.value - 1, .consumed = r.consumed };
    }
    if (token.len == 1) {
        const r = parseBoundedDigits(1, 2, input) ?? return null;
        if (r.value < 1 || r.value > 12) return null;
        return TokenParseResult{ .value = r.value - 1, .consumed = r.consumed };
    }
    if (token.len == 2) {
        const r = parseNDigits(2, input) ?? return null;
        if (r.value < 1 || r.value > 12) return null;
        return TokenParseResult{ .value = r.value - 1, .consumed = r.consumed };
    }
    const width = if (token.len == 3) LocaleWidth.Abbreviated
        else if (token.len == 4) LocaleWidth.Wide
        else LocaleWidth.Narrow;
    const m = matchMonth(ctx.locale, input, width) ?? return null;
    return TokenParseResult{ .value = @as(i64, m.value), .consumed = m.consumed };
}

/// 9. StandAloneMonthParser (`L`, `Lo`, `LL`, `LLL`, `LLLL`, `LLLLL`) — returns 0-based Jalali month (`0..11`).
pub fn parseStandAloneMonthToken(input: []const u8, token: []const u8, ctx: ParserContext): TokenParseResult? {
    return parseMonthToken(input, token, ctx);
}

/// 10. LocalWeekParser (`w`, `wo`, `ww`)
pub fn parseLocalWeekToken(input: []const u8, token: []const u8, ctx: ParserContext): TokenParseResult? {
    if (token.len == 2 && token[1] == 'o') {
        const r = parseOrdinalNumber(input, ctx.locale) ?? return null;
        if (r.value < 1 || r.value > 53) return null;
        return r;
    }
    const r = if (token.len == 1)
        parseBoundedDigits(1, 2, input) ?? return null
    else
        parseNDigits(token.len, input) ?? return null;
    if (r.value < 1 || r.value > 53) return null;
    return r;
}

/// 11. ISOWeekParser (`I`, `Io`, `II`)
pub fn parseISOWeekToken(input: []const u8, token: []const u8, ctx: ParserContext): TokenParseResult? {
    return parseLocalWeekToken(input, token, ctx);
}

/// 12. DateParser (`d`, `do`, `dd`) — day of Jalali month (`1..31`).
pub fn parseDateToken(input: []const u8, token: []const u8, ctx: ParserContext): TokenParseResult? {
    if (token.len == 2 && token[1] == 'o') {
        const r = parseOrdinalNumber(input, ctx.locale) ?? return null;
        if (r.value < 1 || r.value > 31) return null;
        return r;
    }
    const r = if (token.len == 1)
        parseBoundedDigits(1, 2, input) ?? return null
    else
        parseNDigits(token.len, input) ?? return null;
    if (r.value < 1 || r.value > 31) return null;
    return r;
}

/// 13. DayOfYearParser (`D`, `Do`, `DD`, `DDD`) — 1-based day of Jalali year (`1..366`).
pub fn parseDayOfYearToken(input: []const u8, token: []const u8, ctx: ParserContext): TokenParseResult? {
    if (token.len == 2 && token[1] == 'o') {
        const r = parseOrdinalNumber(input, ctx.locale) ?? return null;
        if (r.value < 1 || r.value > 366) return null;
        return r;
    }
    const r = if (token.len == 1)
        parseBoundedDigits(1, 3, input) ?? return null
    else
        parseNDigits(token.len, input) ?? return null;
    if (r.value < 1 || r.value > 366) return null;
    return r;
}

/// 14. DayParser (`E`, `EE`, `EEE`, `EEEE`, `EEEEE`, `EEEEEE`) — returns `0` (Sun) .. `6` (Sat).
pub fn parseDayToken(input: []const u8, token: []const u8, ctx: ParserContext): TokenParseResult? {
    const width = if (token.len <= 3) LocaleWidth.Abbreviated
        else if (token.len == 4) LocaleWidth.Wide
        else if (token.len == 5) LocaleWidth.Narrow
        else LocaleWidth.Short;
    const m = matchDay(ctx.locale, input, width) ?? return null;
    return TokenParseResult{ .value = @as(i64, m.value), .consumed = m.consumed };
}

/// 15. LocalDayParser (`e`, `eo`, `ee`, `eee`, `eeee`, `eeeee`, `eeeeee`)
pub fn parseLocalDayToken(input: []const u8, token: []const u8, ctx: ParserContext): TokenParseResult? {
    if (token.len == 2 && token[1] == 'o') {
        const r = parseOrdinalNumber(input, ctx.locale) ?? return null;
        if (r.value < 1 || r.value > 7) return null;
        const shifted = modFloor(r.value - 1 + @as(i64, ctx.week_starts_on), 7);
        return TokenParseResult{ .value = shifted, .consumed = r.consumed };
    }
    if (token.len <= 2) {
        const r = parseNDigits(token.len, input) ?? return null;
        if (r.value < 1 || r.value > 7) return null;
        const shifted = modFloor(r.value - 1 + @as(i64, ctx.week_starts_on), 7);
        return TokenParseResult{ .value = shifted, .consumed = r.consumed };
    }
    return parseDayToken(input, token, ctx);
}

/// 16. StandAloneLocalDayParser (`c`, `co`, `cc`, `ccc`, `cccc`, `ccccc`, `cccccc`)
pub fn parseStandAloneLocalDayToken(input: []const u8, token: []const u8, ctx: ParserContext): TokenParseResult? {
    return parseLocalDayToken(input, token, ctx);
}

/// 17. ISODayParser (`i`, `io`, `ii`, `iii`, `iiii`, `iiiii`, `iiiiii`) — returns `1` (Mon) .. `7` (Sun).
pub fn parseISODayToken(input: []const u8, token: []const u8, ctx: ParserContext): TokenParseResult? {
    if (token.len == 2 && token[1] == 'o') {
        const r = parseOrdinalNumber(input, ctx.locale) ?? return null;
        if (r.value < 1 || r.value > 7) return null;
        return r;
    }
    if (token.len <= 2) {
        const r = parseNDigits(token.len, input) ?? return null;
        if (r.value < 1 || r.value > 7) return null;
        return r;
    }
    const r = parseDayToken(input, token, ctx) ?? return null;
    const iso = if (r.value == 0) 7 else r.value;
    return TokenParseResult{ .value = iso, .consumed = r.consumed };
}

/// 18. AMPMParser (`a`, `aa`, `aaa`, `aaaa`, `aaaaa`) — returns `0` for AM, `1` for PM.
pub fn parseAMPMToken(input: []const u8, token: []const u8, ctx: ParserContext): TokenParseResult? {
    * = token;
    const m = matchDayPeriodAmPm(ctx.locale, input) ?? return null;
    return TokenParseResult{
        .value = @as(i64, m.value),
        .consumed = m.consumed,
        .is_pm = (m.value == 1),
    };
}

/// 19. AMPMMidnightParser (`b`, `bb`, `bbb`, `bbbb`, `bbbbb`)
pub fn parseAMPMMidnightToken(input: []const u8, token: []const u8, ctx: ParserContext): TokenParseResult? {
    return parseAMPMToken(input, token, ctx);
}

/// 20. DayPeriodParser (`B`, `BB`, `BBB`, `BBBB`, `BBBBB`)
pub fn parseDayPeriodToken(input: []const u8, token: []const u8, ctx: ParserContext): TokenParseResult? {
    return parseAMPMToken(input, token, ctx);
}

/// 21. Hour1to12Parser (`h`, `ho`, `hh`) — returns `1..12`.
pub fn parseHour1To12Token(input: []const u8, token: []const u8, ctx: ParserContext): TokenParseResult? {
    if (token.len == 2 && token[1] == 'o') {
        const r = parseOrdinalNumber(input, ctx.locale) ?? return null;
        if (r.value < 1 || r.value > 12) return null;
        return r;
    }
    const r = if (token.len == 1)
        parseBoundedDigits(1, 2, input) ?? return null
    else
        parseNDigits(token.len, input) ?? return null;
    if (r.value < 1 || r.value > 12) return null;
    return r;
}

/// 22. Hour0to23Parser (`H`, `Ho`, `HH`) — returns `0..23`.
pub fn parseHour0To23Token(input: []const u8, token: []const u8, ctx: ParserContext): TokenParseResult? {
    if (token.len == 2 && token[1] == 'o') {
        const r = parseOrdinalNumber(input, ctx.locale) ?? return null;
        if (r.value < 0 || r.value > 23) return null;
        return r;
    }
    const r = if (token.len == 1)
        parseBoundedDigits(1, 2, input) ?? return null
    else
        parseNDigits(token.len, input) ?? return null;
    if (r.value < 0 || r.value > 23) return null;
    return r;
}

/// 23. Hour0To11Parser (`K`, `Ko`, `KK`) — returns `0..11`.
pub fn parseHour0To11Token(input: []const u8, token: []const u8, ctx: ParserContext): TokenParseResult? {
    if (token.len == 2 && token[1] == 'o') {
        const r = parseOrdinalNumber(input, ctx.locale) ?? return null;
        if (r.value < 0 || r.value > 11) return null;
        return r;
    }
    const r = if (token.len == 1)
        parseBoundedDigits(1, 2, input) ?? return null
    else
        parseNDigits(token.len, input) ?? return null;
    if (r.value < 0 || r.value > 11) return null;
    return r;
}

/// 24. Hour1To24Parser (`k`, `ko`, `kk`) — returns `1..24`.
pub fn parseHour1To24Token(input: []const u8, token: []const u8, ctx: ParserContext): TokenParseResult? {
    if (token.len == 2 && token[1] == 'o') {
        const r = parseOrdinalNumber(input, ctx.locale) ?? return null;
        if (r.value < 1 || r.value > 24) return null;
        return r;
    }
    const r = if (token.len == 1)
        parseBoundedDigits(1, 2, input) ?? return null
    else
        parseNDigits(token.len, input) ?? return null;
    if (r.value < 1 || r.value > 24) return null;
    return r;
}

/// 25. MinuteParser (`m`, `mo`, `mm`) — returns `0..59`.
pub fn parseMinuteToken(input: []const u8, token: []const u8, ctx: ParserContext): TokenParseResult? {
    if (token.len == 2 && token[1] == 'o') {
        const r = parseOrdinalNumber(input, ctx.locale) ?? return null;
        if (r.value < 0 || r.value > 59) return null;
        return r;
    }
    const r = if (token.len == 1)
        parseBoundedDigits(1, 2, input) ?? return null
    else
        parseNDigits(token.len, input) ?? return null;
    if (r.value < 0 || r.value > 59) return null;
    return r;
}

/// 26. SecondParser (`s`, `so`, `ss`) — returns `0..59`.
pub fn parseSecondToken(input: []const u8, token: []const u8, ctx: ParserContext): TokenParseResult? {
    if (token.len == 2 && token[1] == 'o') {
        const r = parseOrdinalNumber(input, ctx.locale) ?? return null;
        if (r.value < 0 || r.value > 59) return null;
        return r;
    }
    const r = if (token.len == 1)
        parseBoundedDigits(1, 2, input) ?? return null
    else
        parseNDigits(token.len, input) ?? return null;
    if (r.value < 0 || r.value > 59) return null;
    return r;
}

/// 27. FractionOfSecondParser (`S`, `SS`, `SSS`, ...) — scales digits to milliseconds (`0..999`).
pub fn parseFractionOfSecondToken(input: []const u8, token: []const u8): TokenParseResult? {
    const r = parseNDigits(token.len, input) ?? return null;
    let ms = r.value;
    if (token.len == 1) {
        ms = r.value * 100;
    } else if (token.len == 2) {
        ms = r.value * 10;
    } else if (token.len > 3) {
        let extra = token.len - 3;
        while (extra > 0) : (extra -= 1) {
            ms = @divTrunc(ms, 10);
        }
    }
    return TokenParseResult{ .value = ms, .consumed = r.consumed };
}

/// 28. ISOTimezoneWithZParser (`X`, `XX`, `XXX`, `XXXX`, `XXXXX`)
pub fn parseISOTimezoneWithZToken(input: []const u8, token: []const u8): TokenParseResult? {
    const require_colon = token.len == 3 || token.len == 5;
    return parseTimezonePattern(input, true, require_colon);
}

/// 29. ISOTimezoneParser (`x`, `xx`, `xxx`, `xxxx`, `xxxxx`)
pub fn parseISOTimezoneToken(input: []const u8, token: []const u8): TokenParseResult? {
    const require_colon = token.len == 3 || token.len == 5;
    return parseTimezonePattern(input, false, require_colon);
}

/// 30. TimestampSecondsParser (`t`)
pub fn parseTimestampSecondsToken(input: []const u8): TokenParseResult? {
    return parseAnyDigitsSigned(input);
}

/// 31. TimestampMillisecondsParser (`T`)
pub fn parseTimestampMillisecondsToken(input: []const u8): TokenParseResult? {
    return parseAnyDigitsSigned(input);
}

// ============================================================================
// Validation & Priority-Ordered Setter Application
// ============================================================================

/// Validates a parsed day-of-month against the target Jalali `(year, month_0based)`.
pub fn validateJalaliDayOfMonth(year: i32, month_0based: i32, day: i32): bool {
    return isValidJalaaliDate(year, month_0based + 1, day);
}

/// Validates a parsed day-of-year (`1..365` or `1..366` in Jalali leap years).
pub fn validateJalaliDayOfYear(year: i32, day_of_year: i32): bool {
    const max_doy = jalaliYearLength(year);
    return day_of_year >= 1 && day_of_year <= max_doy;
}

/// Applies a single `SetterEntry` to `dt` using `flags` and `ctx`.
pub fn applySetterEntry(
    dt: DateTime,
    entry: SetterEntry,
    flags: *ParseFlags,
    ctx: ParserContext,
): DateTime {
    if (!isValid(dt)) return invalidDate();
    const week_opts = WeekOptions{
        .week_starts_on = ctx.week_starts_on,
        .first_week_contains_date = ctx.first_week_contains_date,
        .locale = ctx.locale,
    };

    return switch (entry.kind) {
        ParserTokenKind.Era => {
            flags.era = @as(i32, @intCast(entry.value));
            return dt;
        },
        ParserTokenKind.Year => {
            let y = @as(i32, @intCast(entry.value));
            if (entry.is_two_digit_year) {
                y = normalizeTwoDigitYear(y, ctx.ref_year);
            }
            if (e := flags.era) {
                if (e == 0 && y > 0) y = 1 - y;
            }
            return setYear(dt, y);
        },
        ParserTokenKind.LocalWeekYear => {
            let y = @as(i32, @intCast(entry.value));
            if (entry.is_two_digit_year) {
                y = normalizeTwoDigitYear(y, ctx.ref_year);
            }
            return setWeekYear(dt, y, week_opts);
        },
        ParserTokenKind.ISOWeekYear => setISOWeekYear(dt, @as(i32, @intCast(entry.value))),
        ParserTokenKind.ExtendedYear => setYear(dt, @as(i32, @intCast(entry.value))),
        ParserTokenKind.Quarter, ParserTokenKind.StandAloneQuarter =>
            setQuarter(dt, @as(i32, @intCast(entry.value))),
        ParserTokenKind.Month, ParserTokenKind.StandAloneMonth =>
            setMonth(dt, @as(i32, @intCast(entry.value))),
        ParserTokenKind.LocalWeek => setWeek(dt, @as(i32, @intCast(entry.value)), week_opts),
        ParserTokenKind.ISOWeek => setISOWeek(dt, @as(i32, @intCast(entry.value))),
        ParserTokenKind.DayOfMonth => {
            const p = decomposeJalali(dt);
            const d = @as(i32, @intCast(entry.value));
            if (!validateJalaliDayOfMonth(p.year, p.month, d)) return invalidDate();
            return setDate(dt, d);
        },
        ParserTokenKind.DayOfYear => {
            const p = decomposeJalali(dt);
            const doy = @as(i32, @intCast(entry.value));
            if (!validateJalaliDayOfYear(p.year, doy)) return invalidDate();
            return setDayOfYear(dt, doy);
        },
        ParserTokenKind.DayOfWeek, ParserTokenKind.LocalDay, ParserTokenKind.StandAloneLocalDay =>
            setDay(dt, @as(i32, @intCast(entry.value)), week_opts),
        ParserTokenKind.ISODay => setISODay(dt, @as(i32, @intCast(entry.value))),
        ParserTokenKind.AmPm, ParserTokenKind.AmPmMidnight, ParserTokenKind.DayPeriod => {
            flags.is_pm = (entry.value == 1);
            return dt;
        },
        ParserTokenKind.Hour1To12 => {
            const h12 = @as(i32, @intCast(entry.value));
            const pm = flags.is_pm ?? false;
            const h24 = if (pm) (if (h12 == 12) 12 else h12 + 12) else (if (h12 == 12) 0 else h12);
            return setHours(dt, h24);
        },
        ParserTokenKind.Hour0To23 => setHours(dt, @as(i32, @intCast(entry.value))),
        ParserTokenKind.Hour0To11 => {
            const h = @as(i32, @intCast(entry.value));
            const pm = flags.is_pm ?? false;
            return setHours(dt, if (pm) h + 12 else h);
        },
        ParserTokenKind.Hour1To24 => {
            const h = @as(i32, @intCast(entry.value));
            return setHours(dt, if (h == 24) 0 else h);
        },
        ParserTokenKind.Minute => setMinutes(dt, @as(i32, @intCast(entry.value))),
        ParserTokenKind.Second => setSeconds(dt, @as(i32, @intCast(entry.value))),
        ParserTokenKind.FractionOfSecond => setMilliseconds(dt, @as(i32, @intCast(entry.value))),
        ParserTokenKind.ISOTimezoneWithZ, ParserTokenKind.ISOTimezone => {
            const tz = @as(i32, @intCast(entry.value));
            flags.tz_offset_min = tz;
            return DateTime{ .epoch_ms = dt.epoch_ms, .valid = dt.valid, .tz_offset_min = tz };
        },
        ParserTokenKind.TimestampSeconds => {
            flags.timestamp_is_set = true;
            return fromEpochMsWithOffset(entry.value * millisecondsInSecond, dt.tz_offset_min);
        },
        ParserTokenKind.TimestampMilliseconds => {
            flags.timestamp_is_set = true;
            return fromEpochMsWithOffset(entry.value, dt.tz_offset_min);
        },
    };
}
