// Source: crates.io/chrono (https://github.com/chronotope/chrono)
// Formatting and parsing engine mirroring `chrono::format` (`strftime`, `parsed`, `parse`,
// `scan`, `formatting`, `DelayedFormat`, and `locales`).

import {
    Datelike,
    IsoWeek,
    Month,
    TimeDelta,
    Timelike,
    Weekday,
    monthFromU32,
    monthName,
    monthShortName,
    weekdayFromNumDaysFromMonday,
    weekdayLongName,
    weekdayNumDaysFromMonday,
    weekdayNumDaysFromSunday,
    weekdayNumberFromMonday,
    weekdayShortName,
} from "./chronoTraits.cp";

import {
    NaiveDate,
} from "./chronoNaiveDate.cp";

import {
    NaiveTime,
} from "./chronoNaiveTime.cp";

import {
    NaiveDateTime,
} from "./chronoNaiveDateTime.cp";

import {
    DateTime,
    FixedOffset,
} from "./chronoOffset.cp";

// ============================================================================
// Local Feature Gates
// ============================================================================

/// Mirrors Cargo's `std` feature (`#[cfg(feature = "std")]`).
const FEATURE_CHRONO_STD: bool = true;

/// Mirrors Cargo's `alloc` feature (`#[cfg(feature = "alloc")]`).
const FEATURE_CHRONO_ALLOC: bool = true;

/// Mirrors Cargo's `unstable-locales` feature (`#[cfg(feature = "unstable-locales")]`).
const FEATURE_CHRONO_UNSTABLE_LOCALES: bool = true;

// ============================================================================
// ParseError & Formatting Item Enums (mirrors chrono/src/format/mod.rs)
// ============================================================================

/// Classification of formatting/parsing failures, mirroring `chrono::format::ParseErrorKind`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum ChronoParseErrorKind {
    /// Given field is out of permitted range (e.g., month 13, minute 61).
    OutOfRange = 0,
    /// Combination of parsed fields is impossible (e.g., Feb 30 or weekday mismatch).
    Impossible = 1,
    /// Not enough fields were parsed to construct the requested type.
    NotEnough = 2,
    /// Input contains unexpected characters.
    Invalid = 3,
    /// Input ended prematurely before the format string completed.
    TooShort = 4,
    /// Input contains unparsed trailing characters.
    TooLong = 5,
    /// Format string contains an invalid or unsupported `%` specifier.
    BadFormat = 6,
}

/// Error set returned by `chronoFormat` parsing functions.
pub err ChronoParseError {
    /// Parsed numeric field is outside valid bounds.
    OutOfRange,
    /// Parsed field combination is contradictory or impossible.
    Impossible,
    /// Insufficient fields to construct the target date/time.
    NotEnough,
    /// Unexpected character encountered while scanning.
    Invalid,
    /// Input ended before format specifiers were satisfied.
    TooShort,
    /// Trailing unconsumed bytes remained after format specifiers finished.
    TooLong,
    /// Malformed format string.
    BadFormat,
}

/// Padding strategy for numeric format items, mirroring `chrono::format::Pad`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum Pad {
    /// No padding (`%-m`, `%-d`).
    None = 0,
    /// Pad with leading `'0'` (`%0m`, `%m`, `%d`).
    Zero = 1,
    /// Pad with leading `' '` (`%_m`, `%e`, `%k`, `%l`).
    Space = 2,
}

/// Numeric formatting/parsing item, mirroring `chrono::format::Numeric`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum Numeric {
    /// Full proleptic Gregorian year (`%Y`).
    Year = 0,
    /// Year divided by 100 (`%C`).
    YearDiv100 = 1,
    /// Year modulo 100 (`%y`).
    YearMod100 = 2,
    /// ISO week-based year (`%G`).
    IsoYear = 3,
    /// ISO week-based year modulo 100 (`%g`).
    IsoYearMod100 = 4,
    /// Quarter of the year `1..=4` (`%q`).
    Quarter = 5,
    /// Month number `1..=12` (`%m`).
    Month = 6,
    /// Day of the month `1..=31` (`%d`, `%e`).
    Day = 7,
    /// Sunday-based week number `00..=53` (`%U`).
    WeekFromSun = 8,
    /// Monday-based week number `00..=53` (`%W`).
    WeekFromMon = 9,
    /// ISO week number `01..=53` (`%V`).
    IsoWeek = 10,
    /// Weekday number from Sunday `0..=6` (`%w`).
    NumDaysFromSun = 11,
    /// ISO weekday number from Monday `1..=7` (`%u`).
    WeekdayFromMon = 12,
    /// Day of the year `001..=366` (`%j`).
    Ordinal = 13,
    /// 24-hour clock hour `00..=23` (`%H`, `%k`).
    Hour = 14,
    /// 12-hour clock hour `01..=12` (`%I`, `%l`).
    Hour12 = 15,
    /// Minute `00..=59` (`%M`).
    Minute = 16,
    /// Second `00..=60` (`%S`).
    Second = 17,
    /// Nanosecond `000000000..=999999999` (`%f`).
    Nanosecond = 18,
    /// Unix timestamp in seconds (`%s`).
    Timestamp = 19,
}

/// Fixed-format formatting/parsing item, mirroring `chrono::format::Fixed`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum Fixed {
    /// Abbreviated month name (`%b`, `%h`).
    ShortMonthName = 0,
    /// Full month name (`%B`).
    LongMonthName = 1,
    /// Abbreviated weekday name (`%a`).
    ShortWeekdayName = 2,
    /// Full weekday name (`%A`).
    LongWeekdayName = 3,
    /// Lowercase `"am"` / `"pm"` (`%P`).
    LowerAmPm = 4,
    /// Uppercase `"AM"` / `"PM"` (`%p`).
    UpperAmPm = 5,
    /// Automatic fractional seconds with leading dot (`%.f`).
    Nanosecond = 6,
    /// 3-digit fractional seconds with leading dot (`%.3f`).
    Nanosecond3 = 7,
    /// 6-digit fractional seconds with leading dot (`%.6f`).
    Nanosecond6 = 8,
    /// 9-digit fractional seconds with leading dot (`%.9f`).
    Nanosecond9 = 9,
    /// Timezone name (`%Z`).
    TimezoneName = 10,
    /// Timezone offset with colon (`%:z`, e.g. `+09:30`).
    TimezoneOffsetColon = 11,
    /// Timezone offset with seconds (`%::z`, e.g. `+09:30:00`).
    TimezoneOffsetDoubleColon = 12,
    /// Timezone offset without colon (`%z`, e.g. `+0930`).
    TimezoneOffset = 13,
    /// Timezone offset with colon or `Z` for UTC (`%:z` / RFC 3339).
    TimezoneOffsetColonZ = 14,
    /// RFC 2822 format.
    Rfc2822 = 15,
    /// RFC 3339 format (`%+`).
    Rfc3339 = 16,
}

/// Kind of a `FormatItem` token emitted by `StrftimeItems`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum FormatItemKind {
    /// Verbatim literal byte slice.
    Literal = 0,
    /// Whitespace sequence matching zero-or-more spaces on parse.
    Space = 1,
    /// Numeric field with padding.
    Numeric = 2,
    /// Fixed-format field.
    Fixed = 3,
    /// Invalid specifier error.
    Error = 4,
}

/// A single formatting/parsing token emitted by `StrftimeItems`, mirroring `chrono::format::Item`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct FormatItem {
    /// Token discriminant.
    kind: FormatItemKind = .Error,
    /// Literal or space slice (valid for `.Literal` and `.Space`).
    text: []const u8 = "",
    /// Numeric specifier (valid for `.Numeric`).
    numeric: Numeric = .Year,
    /// Padding mode (valid for `.Numeric`).
    pad: Pad = .Zero,
    /// Fixed specifier (valid for `.Fixed`).
    fixed: Fixed = .Rfc3339,

    /// Construct a literal token.
    static fn literal(s: []const u8): FormatItem {
        return FormatItem{ kind: .Literal, text: s };
    }

    /// Construct a whitespace token.
    static fn space(s: []const u8): FormatItem {
        return FormatItem{ kind: .Space, text: s };
    }

    /// Construct a numeric token.
    static fn numericItem(n: Numeric, p: Pad): FormatItem {
        return FormatItem{ kind: .Numeric, numeric: n, pad: p };
    }

    /// Construct a fixed token.
    static fn fixedItem(f: Fixed): FormatItem {
        return FormatItem{ kind: .Fixed, fixed: f };
    }

    /// Construct an error token.
    static fn errorItem(): FormatItem {
        return FormatItem{ kind: .Error };
    }
}

// ============================================================================
// ChronoLocale (mirrors chrono/src/format/locales.rs)
// ============================================================================

/// Locale selector for localized month/weekday/AM-PM formatting, mirroring `chrono::Locale`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum ChronoLocale {
    /// Standard POSIX / C locale (English).
    Posix = 0,
    /// English (United States).
    EnUs = 1,
    /// English (United Kingdom).
    EnGb = 2,
    /// German (Germany).
    DeDe = 3,
    /// French (France).
    FrFr = 4,
    /// Spanish (Spain).
    EsEs = 5,
    /// Japanese (Japan).
    JaJp = 6,
    /// Simplified Chinese (China).
    ZhCn = 7,
}

/// Return the localized short month name (`1..=12`) for `loc`.
@cfg(FEATURE_CHRONO_UNSTABLE_LOCALES)
pub fn localeShortMonth(loc: ChronoLocale, m: u32): []const u8 {
    return match (loc) {
        .DeDe => match (m) {
            1 => "Jan", 2 => "Feb", 3 => "Mär", 4 => "Apr", 5 => "Mai", 6 => "Jun",
            7 => "Jul", 8 => "Aug", 9 => "Sep", 10 => "Okt", 11 => "Nov", 12 => "Dez",
            else => "Jan",
        },
        .FrFr => match (m) {
            1 => "janv.", 2 => "févr.", 3 => "mars", 4 => "avr.", 5 => "mai", 6 => "juin",
            7 => "juil.", 8 => "août", 9 => "sept.", 10 => "oct.", 11 => "nov.", 12 => "déc.",
            else => "janv.",
        },
        .EsEs => match (m) {
            1 => "ene", 2 => "feb", 3 => "mar", 4 => "abr", 5 => "may", 6 => "jun",
            7 => "jul", 8 => "ago", 9 => "sep", 10 => "oct", 11 => "nov", 12 => "dic",
            else => "ene",
        },
        .JaJp => match (m) {
            1 => "1月", 2 => "2月", 3 => "3月", 4 => "4月", 5 => "5月", 6 => "6月",
            7 => "7月", 8 => "8月", 9 => "9月", 10 => "10月", 11 => "11月", 12 => "12月",
            else => "1月",
        },
        .ZhCn => match (m) {
            1 => "1月", 2 => "2月", 3 => "3月", 4 => "4月", 5 => "5月", 6 => "6月",
            7 => "7月", 8 => "8月", 9 => "9月", 10 => "10月", 11 => "11月", 12 => "12月",
            else => "1月",
        },
        else => match (m) {
            1 => "Jan", 2 => "Feb", 3 => "Mar", 4 => "Apr", 5 => "May", 6 => "Jun",
            7 => "Jul", 8 => "Aug", 9 => "Sep", 10 => "Oct", 11 => "Nov", 12 => "Dec",
            else => "Jan",
        },
    };
}

/// Return the localized short weekday name for `loc`.
@cfg(FEATURE_CHRONO_UNSTABLE_LOCALES)
pub fn localeShortWeekday(loc: ChronoLocale, w: Weekday): []const u8 {
    return match (loc) {
        .DeDe => match (w) {
            .Mon => "Mo", .Tue => "Di", .Wed => "Mi", .Thu => "Do", .Fri => "Fr", .Sat => "Sa", .Sun => "So",
        },
        .FrFr => match (w) {
            .Mon => "lun.", .Tue => "mar.", .Wed => "mer.", .Thu => "jeu.", .Fri => "ven.", .Sat => "sam.", .Sun => "dim.",
        },
        .EsEs => match (w) {
            .Mon => "lun", .Tue => "mar", .Wed => "mié", .Thu => "jue", .Fri => "vie", .Sat => "sáb", .Sun => "dom",
        },
        .JaJp => match (w) {
            .Mon => "月", .Tue => "火", .Wed => "水", .Thu => "木", .Fri => "金", .Sat => "土", .Sun => "日",
        },
        .ZhCn => match (w) {
            .Mon => "周一", .Tue => "周二", .Wed => "周三", .Thu => "周四", .Fri => "周五", .Sat => "周六", .Sun => "周日",
        },
        else => weekdayShortName(w),
    };
}

// ============================================================================
// StrftimeItems (mirrors chrono/src/format/strftime.rs)
// ============================================================================

/// Streaming `strftime` format string parser yielding `FormatItem` tokens,
/// mirroring `chrono::format::StrftimeItems`.
@[Clone, Debug]
pub struct StrftimeItems {
    /// Remaining format string slice.
    rem: []const u8 = "",
    /// Internal expansion queue for composite specifiers (`%F`, `%T`, `%R`, `%D`).
    queue: [8]FormatItem = undefined,
    /// Number of queued items currently pending.
    queue_len: usize = 0,
    /// Read cursor inside `queue`.
    queue_idx: usize = 0,

    /// Construct a `StrftimeItems` iterator for format string `fmt`.
    static fn new(fmt: []const u8): StrftimeItems {
        return StrftimeItems{
            rem: fmt,
            queue_len: 0,
            queue_idx: 0,
        };
    }

    fn pushQueued(*_, item: FormatItem) {
        if (_.queue_len < 8) {
            _.queue[_.queue_len] = item;
            _.queue_len += 1;
        }
    }

    /// Yield the next `FormatItem`, or `null` when the format string is exhausted.
    fn next(*_): FormatItem? {
        if (_.queue_idx < _.queue_len) {
            const item = _.queue[_.queue_idx];
            _.queue_idx += 1;
            if (_.queue_idx == _.queue_len) {
                _.queue_idx = 0;
                _.queue_len = 0;
            }
            return item;
        }
        if (_.rem.len == 0) return null;

        // Whitespace run
        if (_.rem[0] == ' ' || _.rem[0] == '\t' || _.rem[0] == '\n' || _.rem[0] == '\r') {
            let end: usize = 1;
            while (end < _.rem.len && (_.rem[end] == ' ' || _.rem[end] == '\t' || _.rem[end] == '\n' || _.rem[end] == '\r')) {
                end += 1;
            }
            const sp = _.rem[0..end];
            _.rem = _.rem[end..];
            return FormatItem.space(sp);
        }

        // Literal run up to next '%' or whitespace
        if (_.rem[0] != '%') {
            let end: usize = 1;
            while (end < _.rem.len && _.rem[end] != '%' && _.rem[end] != ' ' && _.rem[end] != '\t' && _.rem[end] != '\n' && _.rem[end] != '\r') {
                end += 1;
            }
            const lit = _.rem[0..end];
            _.rem = _.rem[end..];
            return FormatItem.literal(lit);
        }

        // '%' specifier
        _.rem = _.rem[1..];
        if (_.rem.len == 0) return FormatItem.errorItem();

        let pad_override: Pad? = null;
        if (_.rem[0] == '-') {
            pad_override = .None;
            _.rem = _.rem[1..];
        } else if (_.rem[0] == '_') {
            pad_override = .Space;
            _.rem = _.rem[1..];
        } else if (_.rem[0] == '0') {
            pad_override = .Zero;
            _.rem = _.rem[1..];
        }
        if (_.rem.len == 0) return FormatItem.errorItem();

        const c = _.rem[0];
        _.rem = _.rem[1..];

        // Handle %.f / %.3f / %.6f / %.9f
        if (c == '.') {
            if (_.rem.len == 0) return FormatItem.errorItem();
            if (_.rem[0] == 'f') {
                _.rem = _.rem[1..];
                return FormatItem.fixedItem(.Nanosecond);
            }
            if (_.rem.len >= 2 && _.rem[1] == 'f') {
                const d = _.rem[0];
                _.rem = _.rem[2..];
                if (d == '3') return FormatItem.fixedItem(.Nanosecond3);
                if (d == '6') return FormatItem.fixedItem(.Nanosecond6);
                if (d == '9') return FormatItem.fixedItem(.Nanosecond9);
            }
            return FormatItem.errorItem();
        }

        // Handle %:z / %::z
        if (c == ':') {
            if (_.rem.len == 0) return FormatItem.errorItem();
            if (_.rem[0] == 'z') {
                _.rem = _.rem[1..];
                return FormatItem.fixedItem(.TimezoneOffsetColon);
            }
            if (_.rem.len >= 2 && _.rem[0] == ':' && _.rem[1] == 'z') {
                _.rem = _.rem[2..];
                return FormatItem.fixedItem(.TimezoneOffsetDoubleColon);
            }
            return FormatItem.errorItem();
        }

        let p_zero: Pad = .Zero;
        let p_space: Pad = .Space;
        let p_none: Pad = .None;
        if (po := pad_override) {
            p_zero = po;
            p_space = po;
            p_none = po;
        }

        return match (c) {
            'Y' => FormatItem.numericItem(.Year, p_zero),
            'C' => FormatItem.numericItem(.YearDiv100, p_zero),
            'y' => FormatItem.numericItem(.YearMod100, p_zero),
            'G' => FormatItem.numericItem(.IsoYear, p_zero),
            'g' => FormatItem.numericItem(.IsoYearMod100, p_zero),
            'q' => FormatItem.numericItem(.Quarter, p_none),
            'm' => FormatItem.numericItem(.Month, p_zero),
            'b', 'h' => FormatItem.fixedItem(.ShortMonthName),
            'B' => FormatItem.fixedItem(.LongMonthName),
            'd' => FormatItem.numericItem(.Day, p_zero),
            'e' => FormatItem.numericItem(.Day, p_space),
            'a' => FormatItem.fixedItem(.ShortWeekdayName),
            'A' => FormatItem.fixedItem(.LongWeekdayName),
            'w' => FormatItem.numericItem(.NumDaysFromSun, p_none),
            'u' => FormatItem.numericItem(.WeekdayFromMon, p_none),
            'U' => FormatItem.numericItem(.WeekFromSun, p_zero),
            'W' => FormatItem.numericItem(.WeekFromMon, p_zero),
            'V' => FormatItem.numericItem(.IsoWeek, p_zero),
            'j' => FormatItem.numericItem(.Ordinal, p_zero),
            'H' => FormatItem.numericItem(.Hour, p_zero),
            'k' => FormatItem.numericItem(.Hour, p_space),
            'I' => FormatItem.numericItem(.Hour12, p_zero),
            'l' => FormatItem.numericItem(.Hour12, p_space),
            'P' => FormatItem.fixedItem(.LowerAmPm),
            'p' => FormatItem.fixedItem(.UpperAmPm),
            'M' => FormatItem.numericItem(.Minute, p_zero),
            'S' => FormatItem.numericItem(.Second, p_zero),
            'f' => FormatItem.numericItem(.Nanosecond, p_zero),
            's' => FormatItem.numericItem(.Timestamp, p_none),
            'z' => FormatItem.fixedItem(.TimezoneOffset),
            'Z' => FormatItem.fixedItem(.TimezoneName),
            '+' => FormatItem.fixedItem(.Rfc3339),
            '%' => FormatItem.literal("%"),
            't' => FormatItem.space("\t"),
            'n' => FormatItem.space("\n"),
            'F' => {
                // %Y-%m-%d
                _.pushQueued(FormatItem.literal("-"));
                _.pushQueued(FormatItem.numericItem(.Month, .Zero));
                _.pushQueued(FormatItem.literal("-"));
                _.pushQueued(FormatItem.numericItem(.Day, .Zero));
                return FormatItem.numericItem(.Year, .Zero);
            },
            'T', 'X' => {
                // %H:%M:%S
                _.pushQueued(FormatItem.literal(":"));
                _.pushQueued(FormatItem.numericItem(.Minute, .Zero));
                _.pushQueued(FormatItem.literal(":"));
                _.pushQueued(FormatItem.numericItem(.Second, .Zero));
                return FormatItem.numericItem(.Hour, .Zero);
            },
            'R' => {
                // %H:%M
                _.pushQueued(FormatItem.literal(":"));
                _.pushQueued(FormatItem.numericItem(.Minute, .Zero));
                return FormatItem.numericItem(.Hour, .Zero);
            },
            'D', 'x' => {
                // %m/%d/%y
                _.pushQueued(FormatItem.literal("/"));
                _.pushQueued(FormatItem.numericItem(.Day, .Zero));
                _.pushQueued(FormatItem.literal("/"));
                _.pushQueued(FormatItem.numericItem(.YearMod100, .Zero));
                return FormatItem.numericItem(.Month, .Zero);
            },
            else => FormatItem.errorItem(),
        };
    }
}

// ============================================================================
// Parsed Accumulator (mirrors chrono/src/format/parsed.rs)
// ============================================================================

/// Incremental container holding parsed date, time, and offset fields,
/// mirroring `chrono::format::Parsed`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct Parsed {
    /// Full proleptic Gregorian year.
    year: i32? = null,
    /// Year divided by 100 (`%C`).
    year_div_100: i32? = null,
    /// Year modulo 100 (`%y`).
    year_mod_100: i32? = null,
    /// ISO week-based year (`%G`).
    isoyear: i32? = null,
    /// ISO week-based year modulo 100 (`%g`).
    isoyear_mod_100: i32? = null,
    /// Quarter of the year (`1..=4`).
    quarter: u32? = null,
    /// Month (`1..=12`).
    month: u32? = null,
    /// Sunday-based week (`0..=53`).
    week_from_sun: u32? = null,
    /// Monday-based week (`0..=53`).
    week_from_mon: u32? = null,
    /// ISO week (`1..=53`).
    isoweek: u32? = null,
    /// Parsed `Weekday`.
    weekday: Weekday? = null,
    /// Day of year (`1..=366`).
    ordinal: u32? = null,
    /// Day of month (`1..=31`).
    day: u32? = null,
    /// Hour `0..=23` (or `0..=11` paired with `hour_div_12`).
    hour_div_12: u32? = null,
    /// Hour modulo 12 (`0..=11`).
    hour_mod_12: u32? = null,
    /// Minute (`0..=59`).
    minute: u32? = null,
    /// Second (`0..=60`).
    second: u32? = null,
    /// Nanosecond (`0..=999_999_999`).
    nanosecond: u32? = null,
    /// Unix timestamp in seconds (`%s`).
    timestamp: i64? = null,
    /// Timezone offset in seconds (`local - utc`).
    offset: i32? = null,

    /// Construct an empty `Parsed` accumulator.
    static fn new(): Parsed {
        return Parsed{};
    }

    /// Set full year with consistency check against any previously parsed year.
    fn setYear(*_, val: i64): void ! ChronoParseError {
        if (val < -262_143 || val > 262_142) return err.OutOfRange;
        const y: i32 = @intCast(val);
        if (prev := _.year) {
            if (prev != y) return err.Impossible;
        }
        _.year = y;
    }

    /// Set century (`year / 100`).
    fn setYearDiv100(*_, val: i64): void ! ChronoParseError {
        if (val < -2_621 || val > 2_621) return err.OutOfRange;
        _.year_div_100 = @intCast(val);
    }

    /// Set 2-digit year (`year % 100`, `0..=99`).
    fn setYearMod100(*_, val: i64): void ! ChronoParseError {
        if (val < 0 || val > 99) return err.OutOfRange;
        _.year_mod_100 = @intCast(val);
    }

    /// Set ISO week-based year.
    fn setIsoYear(*_, val: i64): void ! ChronoParseError {
        if (val < -262_143 || val > 262_142) return err.OutOfRange;
        _.isoyear = @intCast(val);
    }

    /// Set 1-based month (`1..=12`).
    fn setMonth(*_, val: i64): void ! ChronoParseError {
        if (val < 1 || val > 12) return err.OutOfRange;
        const m: u32 = @intCast(val);
        if (prev := _.month) {
            if (prev != m) return err.Impossible;
        }
        _.month = m;
    }

    /// Set 1-based day of month (`1..=31`).
    fn setDay(*_, val: i64): void ! ChronoParseError {
        if (val < 1 || val > 31) return err.OutOfRange;
        const d: u32 = @intCast(val);
        if (prev := _.day) {
            if (prev != d) return err.Impossible;
        }
        _.day = d;
    }

    /// Set 1-based day of year (`1..=366`).
    fn setOrdinal(*_, val: i64): void ! ChronoParseError {
        if (val < 1 || val > 366) return err.OutOfRange;
        _.ordinal = @intCast(val);
    }

    /// Set ISO week (`1..=53`).
    fn setIsoWeek(*_, val: i64): void ! ChronoParseError {
        if (val < 1 || val > 53) return err.OutOfRange;
        _.isoweek = @intCast(val);
    }

    /// Set `Weekday` with consistency check.
    fn setWeekday(*_, w: Weekday): void ! ChronoParseError {
        if (prev := _.weekday) {
            if (prev != w) return err.Impossible;
        }
        _.weekday = w;
    }

    /// Set 24-hour clock hour (`0..=23`).
    fn setHour(*_, val: i64): void ! ChronoParseError {
        if (val < 0 || val > 23) return err.OutOfRange;
        const h: u32 = @intCast(val);
        _.hour_div_12 = h / 12;
        _.hour_mod_12 = h % 12;
    }

    /// Set 12-hour clock hour (`1..=12`).
    fn setHour12(*_, val: i64): void ! ChronoParseError {
        if (val < 1 || val > 12) return err.OutOfRange;
        const h12: u32 = @intCast(val);
        _.hour_mod_12 = h12 % 12;
    }

    /// Set AM (`0`) or PM (`1`).
    fn setHourDiv12(*_, val: u32): void ! ChronoParseError {
        if (val > 1) return err.OutOfRange;
        _.hour_div_12 = val;
    }

    /// Set minute (`0..=59`).
    fn setMinute(*_, val: i64): void ! ChronoParseError {
        if (val < 0 || val > 59) return err.OutOfRange;
        _.minute = @intCast(val);
    }

    /// Set second (`0..=60`).
    fn setSecond(*_, val: i64): void ! ChronoParseError {
        if (val < 0 || val > 60) return err.OutOfRange;
        _.second = @intCast(val);
    }

    /// Set nanosecond (`0..=999_999_999`).
    fn setNanosecond(*_, val: i64): void ! ChronoParseError {
        if (val < 0 || val > 999_999_999) return err.OutOfRange;
        _.nanosecond = @intCast(val);
    }

    /// Set Unix timestamp in seconds.
    fn setTimestamp(*_, val: i64): void ! ChronoParseError {
        _.timestamp = val;
    }

    /// Set timezone offset in seconds (`-86_399..=86_399`).
    fn setOffset(*_, val: i64): void ! ChronoParseError {
        if (val < -86_399 || val > 86_399) return err.OutOfRange;
        _.offset = @intCast(val);
    }

    /// Resolve a `NaiveDate` from the accumulated fields.
    fn toNaiveDate(): NaiveDate ! ChronoParseError {
        // Resolve year from year, or (year_div_100, year_mod_100), or 2-digit POSIX heuristic (69..99 -> 19xx, 00..68 -> 20xx)
        let resolved_year: i32? = _.year;
        if (resolved_year == null) {
            if (ym := _.year_mod_100) {
                if (yd := _.year_div_100) {
                    resolved_year = yd * 100 + ym;
                } else {
                    resolved_year = if (ym >= 69) 1900 + ym else 2000 + ym;
                }
            }
        }

        if (y := resolved_year) {
            if (ord := _.ordinal) {
                if (nd := NaiveDate.fromYoOpt(y, ord)) {
                    if (wd := _.weekday) {
                        if (nd.weekday() != wd) return err.Impossible;
                    }
                    return nd;
                }
                return err.Impossible;
            }
            if (m := _.month) {
                if (d := _.day) {
                    if (nd := NaiveDate.fromYmdOpt(y, m, d)) {
                        if (wd := _.weekday) {
                            if (nd.weekday() != wd) return err.Impossible;
                        }
                        return nd;
                    }
                    return err.Impossible;
                }
            }
        }

        if (iy := _.isoyear) {
            if (iw := _.isoweek) {
                if (wd := _.weekday) {
                    if (nd := NaiveDate.fromIsoweekdateOpt(iy, iw, wd)) return nd;
                    return err.Impossible;
                }
            }
        }

        return err.NotEnough;
    }

    /// Resolve a `NaiveTime` from the accumulated fields.
    fn toNaiveTime(): NaiveTime ! ChronoParseError {
        let h_div: u32 = 0;
        if (hd := _.hour_div_12) {
            h_div = hd;
        } else {
            return err.NotEnough;
        }
        let h_mod: u32 = 0;
        if (hm := _.hour_mod_12) {
            h_mod = hm;
        } else {
            return err.NotEnough;
        }
        const h = h_div * 12 + h_mod;
        let mi: u32 = 0;
        if (m := _.minute) {
            mi = m;
        } else {
            return err.NotEnough;
        }
        let s: u32 = 0;
        if (sv := _.second) {
            s = sv;
        }
        let nano: u32 = 0;
        if (nv := _.nanosecond) {
            nano = nv;
        }
        if (s == 60) {
            s = 59;
            nano += 1_000_000_000;
        }
        if (nt := NaiveTime.fromHmsNanoOpt(h, mi, s, nano)) return nt;
        return err.Impossible;
    }

    /// Resolve a `FixedOffset` from the accumulated offset field.
    fn toFixedOffset(): FixedOffset ! ChronoParseError {
        if (off_s := _.offset) {
            if (fo := FixedOffset.eastOpt(off_s)) return fo;
            return err.OutOfRange;
        }
        return err.NotEnough;
    }

    /// Resolve a `NaiveDateTime` from the accumulated date, time, or Unix timestamp fields.
    fn toNaiveDateTime(): NaiveDateTime ! ChronoParseError {
        if (ts := _.timestamp) {
            let nano: u32 = 0;
            if (nv := _.nanosecond) {
                nano = nv;
            }
            if (ndt := NaiveDateTime.fromTimestampSecs(ts, nano)) return ndt;
            return err.OutOfRange;
        }
        const d = _.toNaiveDate()?;
        const t = _.toNaiveTime()?;
        return NaiveDateTime.new(d, t);
    }

    /// Resolve a timezone-aware `DateTime` from the accumulated fields.
    fn toDatetime(): DateTime ! ChronoParseError {
        const off = _.toFixedOffset()?;
        if (ts := _.timestamp) {
            let nano: u32 = 0;
            if (nv := _.nanosecond) {
                nano = nv;
            }
            if (dt := DateTime.fromTimestamp(ts, nano)) {
                return dt.withFixedOffset(off);
            }
            return err.OutOfRange;
        }
        const local_dt = _.toNaiveDateTime()?;
        const delta = TimeDelta{ secs: @as(i64, off.localMinusUtc()), nanos: 0 };
        if (utc_dt := local_dt.checkedSubSigned(delta)) {
            return DateTime.fromNaiveUtcAndOffset(utc_dt, off);
        }
        return err.OutOfRange;
    }
}

// ============================================================================
// Low-Level Scan Primitives (mirrors chrono/src/format/scan.rs)
// ============================================================================

/// Result of scanning an integer from a byte slice.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct ScanIntResult {
    /// Remaining unconsumed byte slice.
    rest: []const u8 = "",
    /// Parsed integer value.
    value: i64 = 0,
}

/// Scan an unsigned decimal integer with `min_digits..=max_digits` digits.
pub fn scanNumber(s: []const u8, min_digits: usize, max_digits: usize): ScanIntResult ! ChronoParseError {
    if (s.len < min_digits) return err.TooShort;
    let idx: usize = 0;
    let acc: i64 = 0;
    while (idx < s.len && idx < max_digits && s[idx] >= '0' && s[idx] <= '9') {
        acc = acc * 10 + @as(i64, s[idx] - '0');
        idx += 1;
    }
    if (idx < min_digits) return err.Invalid;
    return ScanIntResult{ rest: s[idx..], value: acc };
}

/// Scan a signed decimal integer (`+`/`-` optional) with `min_digits..=max_digits` digits.
pub fn scanSignedNumber(s: []const u8, min_digits: usize, max_digits: usize): ScanIntResult ! ChronoParseError {
    if (s.len == 0) return err.TooShort;
    let idx: usize = 0;
    let neg = false;
    if (s[0] == '-') {
        neg = true;
        idx = 1;
    } else if (s[0] == '+') {
        idx = 1;
    }
    const r = scanNumber(s[idx..], min_digits, max_digits)?;
    return ScanIntResult{
        rest: r.rest,
        value: if (neg) -r.value else r.value,
    };
}

/// Skip leading ASCII whitespace bytes.
pub fn scanSpace(s: []const u8): []const u8 {
    let idx: usize = 0;
    while (idx < s.len && (s[idx] == ' ' || s[idx] == '\t' || s[idx] == '\n' || s[idx] == '\r')) {
        idx += 1;
    }
    return s[idx..];
}

/// Scan a fractional-second nanosecond value (1..=9 digits, scaled to nanoseconds).
pub fn scanNanosecond(s: []const u8): ScanIntResult ! ChronoParseError {
    if (s.len == 0) return err.TooShort;
    let idx: usize = 0;
    let acc: i64 = 0;
    let scale: i64 = 100_000_000;
    while (idx < s.len && idx < 9 && s[idx] >= '0' && s[idx] <= '9') {
        acc += @as(i64, s[idx] - '0') * scale;
        scale = @divTrunc(scale, 10);
        idx += 1;
    }
    if (idx == 0) return err.Invalid;
    return ScanIntResult{ rest: s[idx..], value: acc };
}

/// Scan a timezone offset (`Z`, `+HHMM`, `+HH:MM`, `-HH:MM:SS`) returning seconds east of UTC.
pub fn scanTimezoneOffset(s: []const u8): ScanIntResult ! ChronoParseError {
    if (s.len == 0) return err.TooShort;
    if (s[0] == 'Z' || s[0] == 'z') {
        return ScanIntResult{ rest: s[1..], value: 0 };
    }
    let neg = false;
    if (s[0] == '-') {
        neg = true;
    } else if (s[0] != '+') {
        return err.Invalid;
    }
    const hr = scanNumber(s[1..], 2, 2)?;
    if (hr.value > 23) return err.OutOfRange;
    let rest = hr.rest;
    if (rest.len > 0 && rest[0] == ':') {
        rest = rest[1..];
    }
    const mn = scanNumber(rest, 2, 2)?;
    if (mn.value > 59) return err.OutOfRange;
    rest = mn.rest;
    let sec_val: i64 = 0;
    if (rest.len >= 3 && rest[0] == ':' && rest[1] >= '0' && rest[1] <= '9' && rest[2] >= '0' && rest[2] <= '9') {
        const sc = scanNumber(rest[1..], 2, 2)?;
        if (sc.value > 59) return err.OutOfRange;
        sec_val = sc.value;
        rest = sc.rest;
    }
    const total = hr.value * 3_600 + mn.value * 60 + sec_val;
    return ScanIntResult{
        rest: rest,
        value: if (neg) -total else total,
    };
}

// ============================================================================
// Strftime Parse Engine (mirrors chrono/src/format/parse.rs)
// ============================================================================

/// Parse `input` according to `fmt` (`strftime` specifiers) into `parsed`,
/// mirroring `chrono::format::parse`.
pub fn parseChrono(parsed: *Parsed, input: []const u8, fmt: []const u8): void ! ChronoParseError {
    let s = input;
    let items = StrftimeItems.new(fmt);
    while (item := items.next()) {
        match (item.kind) {
            .Error => return err.BadFormat,
            .Space => {
                s = scanSpace(s);
            },
            .Literal => {
                const lit = item.text;
                if (s.len < lit.len) return err.TooShort;
                let i: usize = 0;
                while (i < lit.len) {
                    if (s[i] != lit[i]) return err.Invalid;
                    i += 1;
                }
                s = s[lit.len..];
            },
            .Numeric => {
                if (item.pad == .Space) {
                    s = scanSpace(s);
                }
                match (item.numeric) {
                    .Year => {
                        const r = scanSignedNumber(s, 1, 6)?;
                        parsed.setYear(r.value)?;
                        s = r.rest;
                    },
                    .YearDiv100 => {
                        const r = scanSignedNumber(s, 1, 4)?;
                        parsed.setYearDiv100(r.value)?;
                        s = r.rest;
                    },
                    .YearMod100 => {
                        const r = scanNumber(s, 1, 2)?;
                        parsed.setYearMod100(r.value)?;
                        s = r.rest;
                    },
                    .IsoYear => {
                        const r = scanSignedNumber(s, 1, 6)?;
                        parsed.setIsoYear(r.value)?;
                        s = r.rest;
                    },
                    .Month => {
                        const r = scanNumber(s, 1, 2)?;
                        parsed.setMonth(r.value)?;
                        s = r.rest;
                    },
                    .Day => {
                        const r = scanNumber(s, 1, 2)?;
                        parsed.setDay(r.value)?;
                        s = r.rest;
                    },
                    .Ordinal => {
                        const r = scanNumber(s, 1, 3)?;
                        parsed.setOrdinal(r.value)?;
                        s = r.rest;
                    },
                    .IsoWeek => {
                        const r = scanNumber(s, 1, 2)?;
                        parsed.setIsoWeek(r.value)?;
                        s = r.rest;
                    },
                    .WeekdayFromMon => {
                        const r = scanNumber(s, 1, 1)?;
                        if (r.value < 1 || r.value > 7) return err.OutOfRange;
                        if (w := weekdayFromNumDaysFromMonday(@intCast(r.value - 1))) {
                            parsed.setWeekday(w)?;
                        }
                        s = r.rest;
                    },
                    .NumDaysFromSun => {
                        const r = scanNumber(s, 1, 1)?;
                        if (r.value < 0 || r.value > 6) return err.OutOfRange;
                        const mon_idx: u32 = if (r.value == 0) 6 else @intCast(r.value - 1);
                        if (w := weekdayFromNumDaysFromMonday(mon_idx)) {
                            parsed.setWeekday(w)?;
                        }
                        s = r.rest;
                    },
                    .Hour => {
                        const r = scanNumber(s, 1, 2)?;
                        parsed.setHour(r.value)?;
                        s = r.rest;
                    },
                    .Hour12 => {
                        const r = scanNumber(s, 1, 2)?;
                        parsed.setHour12(r.value)?;
                        s = r.rest;
                    },
                    .Minute => {
                        const r = scanNumber(s, 1, 2)?;
                        parsed.setMinute(r.value)?;
                        s = r.rest;
                    },
                    .Second => {
                        const r = scanNumber(s, 1, 2)?;
                        parsed.setSecond(r.value)?;
                        s = r.rest;
                    },
                    .Nanosecond => {
                        const r = scanNanosecond(s)?;
                        parsed.setNanosecond(r.value)?;
                        s = r.rest;
                    },
                    .Timestamp => {
                        const r = scanSignedNumber(s, 1, 19)?;
                        parsed.setTimestamp(r.value)?;
                        s = r.rest;
                    },
                    else => {
                        const r = scanNumber(s, 1, 2)?;
                        s = r.rest;
                    },
                }
            },
            .Fixed => {
                match (item.fixed) {
                    .Nanosecond, .Nanosecond3, .Nanosecond6, .Nanosecond9 => {
                        if (s.len > 0 && (s[0] == '.' || s[0] == ',')) {
                            const r = scanNanosecond(s[1..])?;
                            parsed.setNanosecond(r.value)?;
                            s = r.rest;
                        }
                    },
                    .TimezoneOffset, .TimezoneOffsetColon, .TimezoneOffsetDoubleColon, .TimezoneOffsetColonZ => {
                        const r = scanTimezoneOffset(s)?;
                        parsed.setOffset(r.value)?;
                        s = r.rest;
                    },
                    .LowerAmPm, .UpperAmPm => {
                        if (s.len < 2) return err.TooShort;
                        const c0 = s[0];
                        const c1 = s[1];
                        if ((c0 == 'a' || c0 == 'A') && (c1 == 'm' || c1 == 'M')) {
                            parsed.setHourDiv12(0)?;
                        } else if ((c0 == 'p' || c0 == 'P') && (c1 == 'm' || c1 == 'M')) {
                            parsed.setHourDiv12(1)?;
                        } else {
                            return err.Invalid;
                        }
                        s = s[2..];
                    },
                    else => return err.BadFormat,
                }
            },
        }
    }
    if (s.len > 0) return err.TooLong;
}

/// Convenience helper: parse a `NaiveDate` using a `strftime` format string.
pub fn parseNaiveDateFromStr(s: []const u8, fmt: []const u8): NaiveDate ! ChronoParseError {
    let parsed = Parsed.new();
    parseChrono(&parsed, s, fmt)?;
    return parsed.toNaiveDate();
}

/// Convenience helper: parse a `NaiveTime` using a `strftime` format string.
pub fn parseNaiveTimeFromStr(s: []const u8, fmt: []const u8): NaiveTime ! ChronoParseError {
    let parsed = Parsed.new();
    parseChrono(&parsed, s, fmt)?;
    return parsed.toNaiveTime();
}

/// Convenience helper: parse a `NaiveDateTime` using a `strftime` format string.
pub fn parseNaiveDateTimeFromStr(s: []const u8, fmt: []const u8): NaiveDateTime ! ChronoParseError {
    let parsed = Parsed.new();
    parseChrono(&parsed, s, fmt)?;
    return parsed.toNaiveDateTime();
}

/// Convenience helper: parse a `DateTime` using a `strftime` format string.
pub fn parseDateTimeFromStr(s: []const u8, fmt: []const u8): DateTime ! ChronoParseError {
    let parsed = Parsed.new();
    parseChrono(&parsed, s, fmt)?;
    return parsed.toDatetime();
}

// ============================================================================
// DelayedFormat & Strftime Formatting Engine (mirrors chrono/src/format/formatting.rs)
// ============================================================================

fn appendSlice(out: []u8, pos: *usize, src: []const u8): bool {
    if (pos.* + src.len > out.len) return false;
    let i: usize = 0;
    while (i < src.len) {
        out[pos.* + i] = src[i];
        i += 1;
    }
    pos.* += src.len;
    return true;
}

fn appendPaddedInt(out: []u8, pos: *usize, val: i64, width: usize, pad: Pad): bool {
    let neg = false;
    let abs_v: u64 = 0;
    if (val < 0) {
        neg = true;
        abs_v = @intCast(-val);
    } else {
        abs_v = @intCast(val);
    }
    let tmp: [24]u8 = undefined;
    let len: usize = 0;
    if (abs_v == 0) {
        tmp[0] = '0';
        len = 1;
    } else {
        let v = abs_v;
        while (v > 0 && len < 24) {
            tmp[len] = @intCast('0' + (v % 10));
            v /= 10;
            len += 1;
        }
    }
    const pad_char: u8 = match (pad) {
        .Zero => '0',
        .Space => ' ',
        .None => 0,
    };
    const need_pad: usize = if (pad != .None && width > len) width - len else 0;
    if (neg && pad == .Zero) {
        if (pos.* >= out.len) return false;
        out[pos.*] = '-';
        pos.* += 1;
    }
    let p: usize = 0;
    while (p < need_pad) {
        if (pos.* >= out.len) return false;
        out[pos.*] = pad_char;
        pos.* += 1;
        p += 1;
    }
    if (neg && pad != .Zero) {
        if (pos.* >= out.len) return false;
        out[pos.*] = '-';
        pos.* += 1;
    }
    let k: usize = len;
    while (k > 0) {
        k -= 1;
        if (pos.* >= out.len) return false;
        out[pos.*] = tmp[k];
        pos.* += 1;
    }
    return true;
}

/// Deferred formatter holding optional date, time, offset, locale, and `strftime` format string,
/// mirroring `chrono::format::DelayedFormat`.
@[Copy, Clone, Debug]
pub struct DelayedFormat {
    /// Optional calendar date component.
    date: NaiveDate? = null,
    /// Optional time-of-day component.
    time: NaiveTime? = null,
    /// Optional fixed timezone offset.
    off: FixedOffset? = null,
    /// `strftime` format string.
    fmt: []const u8 = "",
    /// Formatting locale.
    locale: ChronoLocale = .Posix,

    /// Construct a `DelayedFormat` for a `NaiveDate`.
    static fn forDate(d: NaiveDate, fmt: []const u8): DelayedFormat {
        return DelayedFormat{ date: d, fmt: fmt };
    }

    /// Construct a `DelayedFormat` for a `NaiveTime`.
    static fn forTime(t: NaiveTime, fmt: []const u8): DelayedFormat {
        return DelayedFormat{ time: t, fmt: fmt };
    }

    /// Construct a `DelayedFormat` for a `NaiveDateTime`.
    static fn forDateTimeNaive(ndt: NaiveDateTime, fmt: []const u8): DelayedFormat {
        return DelayedFormat{ date: ndt.date(), time: ndt.time(), fmt: fmt };
    }

    /// Construct a `DelayedFormat` for a timezone-aware `DateTime`.
    static fn forDateTime(dt: DateTime, fmt: []const u8): DelayedFormat {
        const loc = dt.naiveLocal();
        return DelayedFormat{ date: loc.date(), time: loc.time(), off: dt.offset(), fmt: fmt };
    }

    /// Return a copy of this `DelayedFormat` configured with `loc`.
    fn withLocale(loc: ChronoLocale): DelayedFormat {
        return DelayedFormat{
            date: _.date,
            time: _.time,
            off: _.off,
            fmt: _.fmt,
            locale: loc,
        };
    }

    /// Render the formatted output into `out`, returning the written subslice or `null` if buffer too small / missing field.
    fn formatTo(out: []u8): ([]const u8)? {
        let pos: usize = 0;
        let items = StrftimeItems.new(_.fmt);
        while (item := items.next()) {
            match (item.kind) {
                .Error => return null,
                .Literal, .Space => {
                    if (!appendSlice(out, &pos, item.text)) return null;
                },
                .Numeric => {
                    match (item.numeric) {
                        .Year => {
                            if (d := _.date) {
                                if (!appendPaddedInt(out, &pos, @as(i64, d.year()), 4, item.pad)) return null;
                            } else return null;
                        },
                        .YearDiv100 => {
                            if (d := _.date) {
                                if (!appendPaddedInt(out, &pos, @divFloor(@as(i64, d.year()), 100), 2, item.pad)) return null;
                            } else return null;
                        },
                        .YearMod100 => {
                            if (d := _.date) {
                                if (!appendPaddedInt(out, &pos, @mod(@as(i64, d.year()), 100), 2, item.pad)) return null;
                            } else return null;
                        },
                        .IsoYear => {
                            if (d := _.date) {
                                if (!appendPaddedInt(out, &pos, @as(i64, d.isoWeek().year()), 4, item.pad)) return null;
                            } else return null;
                        },
                        .IsoYearMod100 => {
                            if (d := _.date) {
                                if (!appendPaddedInt(out, &pos, @mod(@as(i64, d.isoWeek().year()), 100), 2, item.pad)) return null;
                            } else return null;
                        },
                        .Quarter => {
                            if (d := _.date) {
                                const q: i64 = @as(i64, (d.month() - 1) / 3 + 1);
                                if (!appendPaddedInt(out, &pos, q, 1, item.pad)) return null;
                            } else return null;
                        },
                        .Month => {
                            if (d := _.date) {
                                if (!appendPaddedInt(out, &pos, @as(i64, d.month()), 2, item.pad)) return null;
                            } else return null;
                        },
                        .Day => {
                            if (d := _.date) {
                                if (!appendPaddedInt(out, &pos, @as(i64, d.day()), 2, item.pad)) return null;
                            } else return null;
                        },
                        .IsoWeek => {
                            if (d := _.date) {
                                if (!appendPaddedInt(out, &pos, @as(i64, d.isoWeek().week()), 2, item.pad)) return null;
                            } else return null;
                        },
                        .Ordinal => {
                            if (d := _.date) {
                                if (!appendPaddedInt(out, &pos, @as(i64, d.ordinal()), 3, item.pad)) return null;
                            } else return null;
                        },
                        .NumDaysFromSun => {
                            if (d := _.date) {
                                if (!appendPaddedInt(out, &pos, @as(i64, weekdayNumDaysFromSunday(d.weekday())), 1, item.pad)) return null;
                            } else return null;
                        },
                        .WeekdayFromMon => {
                            if (d := _.date) {
                                if (!appendPaddedInt(out, &pos, @as(i64, weekdayNumberFromMonday(d.weekday())), 1, item.pad)) return null;
                            } else return null;
                        },
                        .Hour => {
                            if (t := _.time) {
                                if (!appendPaddedInt(out, &pos, @as(i64, t.hour()), 2, item.pad)) return null;
                            } else return null;
                        },
                        .Hour12 => {
                            if (t := _.time) {
                                if (!appendPaddedInt(out, &pos, @as(i64, t.hour12().hour), 2, item.pad)) return null;
                            } else return null;
                        },
                        .Minute => {
                            if (t := _.time) {
                                if (!appendPaddedInt(out, &pos, @as(i64, t.minute()), 2, item.pad)) return null;
                            } else return null;
                        },
                        .Second => {
                            if (t := _.time) {
                                if (!appendPaddedInt(out, &pos, @as(i64, t.second()), 2, item.pad)) return null;
                            } else return null;
                        },
                        .Nanosecond => {
                            if (t := _.time) {
                                const ns = t.nanosecond() % 1_000_000_000;
                                if (!appendPaddedInt(out, &pos, @as(i64, ns), 9, .Zero)) return null;
                            } else return null;
                        },
                        .Timestamp => {
                            if (d := _.date) {
                                if (t := _.time) {
                                    const ndt = NaiveDateTime.new(d, t);
                                    let ts = ndt.timestamp();
                                    if (o := _.off) {
                                        ts -= @as(i64, o.localMinusUtc());
                                    }
                                    if (!appendPaddedInt(out, &pos, ts, 1, item.pad)) return null;
                                } else return null;
                            } else return null;
                        },
                        else => {
                            if (!appendPaddedInt(out, &pos, 0, 2, item.pad)) return null;
                        },
                    }
                },
                .Fixed => {
                    match (item.fixed) {
                        .ShortMonthName => {
                            if (d := _.date) {
                                if (!appendSlice(out, &pos, localeShortMonth(_.locale, d.month()))) return null;
                            } else return null;
                        },
                        .LongMonthName => {
                            if (d := _.date) {
                                if (me := monthFromU32(d.month())) {
                                    if (!appendSlice(out, &pos, monthName(me))) return null;
                                }
                            } else return null;
                        },
                        .ShortWeekdayName => {
                            if (d := _.date) {
                                if (!appendSlice(out, &pos, localeShortWeekday(_.locale, d.weekday()))) return null;
                            } else return null;
                        },
                        .LongWeekdayName => {
                            if (d := _.date) {
                                if (!appendSlice(out, &pos, weekdayLongName(d.weekday()))) return null;
                            } else return null;
                        },
                        .LowerAmPm => {
                            if (t := _.time) {
                                const tag: []const u8 = if (t.hour12().is_pm) "pm" else "am";
                                if (!appendSlice(out, &pos, tag)) return null;
                            } else return null;
                        },
                        .UpperAmPm => {
                            if (t := _.time) {
                                const tag: []const u8 = if (t.hour12().is_pm) "PM" else "AM";
                                if (!appendSlice(out, &pos, tag)) return null;
                            } else return null;
                        },
                        .Nanosecond, .Nanosecond3, .Nanosecond6, .Nanosecond9 => {
                            if (t := _.time) {
                                const ns = t.nanosecond() % 1_000_000_000;
                                if (item.fixed == .Nanosecond3) {
                                    if (!appendSlice(out, &pos, ".")) return null;
                                    if (!appendPaddedInt(out, &pos, @as(i64, ns / 1_000_000), 3, .Zero)) return null;
                                } else if (item.fixed == .Nanosecond6) {
                                    if (!appendSlice(out, &pos, ".")) return null;
                                    if (!appendPaddedInt(out, &pos, @as(i64, ns / 1_000), 6, .Zero)) return null;
                                } else if (item.fixed == .Nanosecond9) {
                                    if (!appendSlice(out, &pos, ".")) return null;
                                    if (!appendPaddedInt(out, &pos, @as(i64, ns), 9, .Zero)) return null;
                                } else if (ns > 0) {
                                    if (!appendSlice(out, &pos, ".")) return null;
                                    if (ns % 1_000_000 == 0) {
                                        if (!appendPaddedInt(out, &pos, @as(i64, ns / 1_000_000), 3, .Zero)) return null;
                                    } else if (ns % 1_000 == 0) {
                                        if (!appendPaddedInt(out, &pos, @as(i64, ns / 1_000), 6, .Zero)) return null;
                                    } else {
                                        if (!appendPaddedInt(out, &pos, @as(i64, ns), 9, .Zero)) return null;
                                    }
                                }
                            } else return null;
                        },
                        .TimezoneOffset, .TimezoneOffsetColon, .TimezoneOffsetDoubleColon, .TimezoneOffsetColonZ => {
                            let o = FixedOffset.utc();
                            if (fo := _.off) {
                                o = fo;
                            }
                            if (item.fixed == .TimezoneOffset) {
                                const s = o.localMinusUtc();
                                const neg = s < 0;
                                const abs_s: u32 = @intCast(if (neg) -s else s);
                                if (!appendSlice(out, &pos, if (neg) "-" else "+")) return null;
                                if (!appendPaddedInt(out, &pos, @as(i64, abs_s / 3_600), 2, .Zero)) return null;
                                if (!appendPaddedInt(out, &pos, @as(i64, (abs_s / 60) % 60), 2, .Zero)) return null;
                            } else {
                                const use_z = item.fixed == .TimezoneOffsetColonZ;
                                if (off_s := o.formatIso(out[pos..], use_z)) {
                                    pos += off_s.len;
                                } else return null;
                            }
                        },
                        .TimezoneName => {
                            let o = FixedOffset.utc();
                            if (fo := _.off) {
                                o = fo;
                            }
                            const name: []const u8 = if (o.localMinusUtc() == 0) "UTC" else "LOCAL";
                            if (!appendSlice(out, &pos, name)) return null;
                        },
                        .Rfc3339 => {
                            if (d := _.date) {
                                if (t := _.time) {
                                    let o = FixedOffset.utc();
                                    if (fo := _.off) {
                                        o = fo;
                                    }
                                    const dt = DateTime.fromNaiveUtcAndOffset(NaiveDateTime.new(d, t), o);
                                    if (r := dt.toRfc3339(out[pos..])) {
                                        pos += r.len;
                                    } else return null;
                                } else return null;
                            } else return null;
                        },
                        .Rfc2822 => {
                            if (d := _.date) {
                                if (t := _.time) {
                                    let o = FixedOffset.utc();
                                    if (fo := _.off) {
                                        o = fo;
                                    }
                                    const dt = DateTime.fromNaiveUtcAndOffset(NaiveDateTime.new(d, t), o);
                                    if (r := dt.toRfc2822(out[pos..])) {
                                        pos += r.len;
                                    } else return null;
                                } else return null;
                            } else return null;
                        },
                    }
                },
            }
        }
        return out[0..pos];
    }
}
