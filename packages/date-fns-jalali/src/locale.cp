// Full Persian (fa-IR) and English-Jalali (en-US) locales for date-fns-jalali@4.4.0-2.
// Ported from locale/fa-IR/* and locale/en-US/* (localize, formatDistance, formatRelative, formatLong, match).

const std = @import("std");
import { OwnedBytes } from "cap:col";

import { isDigit, isAlpha } from "cap:ascii";
import {
    LocaleCode,
    appendZeroPadded,
} from "./core.cp";

// ============================================================================
// Locale Enums & Data Structures
// ============================================================================

/// Width specifier for localized calendar names.
pub enum LocaleWidth {
    Narrow,
    Short,
    Abbreviated,
    Wide,
}

/// Width specifier for `formatLong` date/time/dateTime patterns.
pub enum LongFormatWidth {
    Full,
    Long,
    Medium,
    Short,
}

/// Day period categories used by UTS #35 tokens (`a`, `b`, `B`).
pub enum DayPeriod {
    Am,
    Pm,
    Midnight,
    Noon,
    Morning,
    Afternoon,
    Evening,
    Night,
}

/// Distance token identifiers used by `formatDistance` / `formatDistanceStrict`.
pub enum DistanceToken {
    LessThanXSeconds,
    XSeconds,
    HalfAMinute,
    LessThanXMinutes,
    XMinutes,
    AboutXHours,
    XHours,
    XDays,
    AboutXWeeks,
    XWeeks,
    AboutXMonths,
    XMonths,
    AboutXYears,
    XYears,
    OverXYears,
    AlmostXYears,
}

/// Relative date token identifiers used by `formatRelative`.
pub enum RelativeToken {
    LastWeek,
    Yesterday,
    Today,
    Tomorrow,
    NextWeek,
    Other,
}

/// Options for locale distance formatting.
pub struct FormatDistanceLocaleOptions {
    pub add_suffix: bool = false,
    pub comparison: i32 = 0, // > 0 => future ("in X" / "در X"), <= 0 => past ("X ago" / "X قبل")
}

/// Locale metadata descriptor matching `date-fns-jalali/locale/{fa-IR,en-US}.js`.
pub struct Locale {
    pub code: LocaleCode = LocaleCode.FaIR,
    pub code_str: string = "fa-IR",
    pub week_starts_on: i32 = 6,
    pub first_week_contains_date: i32 = 1,
}

/// Built-in Persian / Farsi (Iran) locale (`week_starts_on = 6` Saturday, `first_week_contains_date = 1`).
pub const faIR: Locale = Locale{
    .code = LocaleCode.FaIR,
    .code_str = "fa-IR",
    .week_starts_on = 6,
    .first_week_contains_date = 1,
};

/// Built-in English (United States) Jalali locale (`week_starts_on = 0` Sunday, `first_week_contains_date = 1`).
pub const enUS: Locale = Locale{
    .code = LocaleCode.EnUS,
    .code_str = "en-US",
    .week_starts_on = 0,
    .first_week_contains_date = 1,
};

/// Returns the `Locale` struct for a given `LocaleCode`.
pub fn getLocale(code: LocaleCode): Locale {
    return switch (code) {
        LocaleCode.FaIR => faIR,
        LocaleCode.EnUS => enUS,
    };
}

// ============================================================================
// fa-IR Localization Tables (matching locale/fa-IR/_lib/localize.js)
// ============================================================================

pub const FA_ERA_NARROW: [2]string = [ "ق", "ب" ];
pub const FA_ERA_ABBR: [2]string = [ "ق.ه.", "ب.ه." ];
pub const FA_ERA_WIDE: [2]string = [ "قبل از هجرت", "بعد از هجرت" ];

pub const FA_QUARTER_NARROW: [4]string = [ "1", "2", "3", "4" ];
pub const FA_QUARTER_ABBR: [4]string = [ "س‌م1", "س‌م2", "س‌م3", "س‌م4" ];
pub const FA_QUARTER_WIDE: [4]string = [
    "سه‌ماهه 1",
    "سه‌ماهه 2",
    "سه‌ماهه 3",
    "سه‌ماهه 4",
];

pub const FA_MONTH_NARROW: [12]string = [
    "فر", "ار", "خر", "تی", "مر", "شه",
    "مه", "آب", "آذ", "دی", "به", "اس",
];

pub const FA_MONTH_ABBR: [12]string = [
    "فرو", "ارد", "خرد", "تیر", "مرد", "شهر",
    "مهر", "آبا", "آذر", "دی", "بهم", "اسف",
];

pub const FA_MONTH_WIDE: [12]string = [
    "فروردین",
    "اردیبهشت",
    "خرداد",
    "تیر",
    "مرداد",
    "شهریور",
    "مهر",
    "آبان",
    "آذر",
    "دی",
    "بهمن",
    "اسفند",
];

/// Indexed 0 = Sunday (یک‌شنبه) .. 6 = Saturday (شنبه), matching JS Date.getDay().
pub const FA_DAY_NARROW: [7]string = [ "ی", "د", "س", "چ", "پ", "ج", "ش" ];
pub const FA_DAY_SHORT: [7]string = [ "1ش", "2ش", "3ش", "4ش", "5ش", "ج", "ش" ];
pub const FA_DAY_ABBR: [7]string = [
    "یک‌شنبه",
    "دوشنبه",
    "سه‌شنبه",
    "چهارشنبه",
    "پنج‌شنبه",
    "جمعه",
    "شنبه",
];
pub const FA_DAY_WIDE: [7]string = [
    "یک‌شنبه",
    "دوشنبه",
    "سه‌شنبه",
    "چهارشنبه",
    "پنج‌شنبه",
    "جمعه",
    "شنبه",
];

// ============================================================================
// en-US Jalali Localization Tables (matching locale/en-US/_lib/localize.js)
// ============================================================================

pub const EN_ERA_NARROW: [2]string = [ "B", "A" ];
pub const EN_ERA_ABBR: [2]string = [ "BC", "AD" ];
pub const EN_ERA_WIDE: [2]string = [ "Before Christ", "Anno Domini" ];

pub const EN_QUARTER_NARROW: [4]string = [ "1", "2", "3", "4" ];
pub const EN_QUARTER_ABBR: [4]string = [ "Q1", "Q2", "Q3", "Q4" ];
pub const EN_QUARTER_WIDE: [4]string = [
    "1st quarter",
    "2nd quarter",
    "3rd quarter",
    "4th quarter",
];

pub const EN_MONTH_NARROW: [12]string = [
    "F", "O", "K", "T", "M", "S",
    "M", "A", "A", "D", "B", "E",
];

pub const EN_MONTH_ABBR: [12]string = [
    "Far", "Ord", "Kho", "Tir", "Mor", "Sha",
    "Meh", "Aba", "Aza", "Day", "Bah", "Esf",
];

/// Note: upstream date-fns-jalali en-US spells month 6 as "Sharivar" and month 10 as "Day".
pub const EN_MONTH_WIDE: [12]string = [
    "Farvardin",
    "Ordibehesht",
    "Khordad",
    "Tir",
    "Mordad",
    "Sharivar",
    "Mehr",
    "Aban",
    "Azar",
    "Day",
    "Bahman",
    "Esfand",
];

/// Alternative English Jalali spellings accepted by parser (e.g. "Shahrivar", "Dey", "Esfand").
pub const EN_MONTH_WIDE_ALT: [12]string = [
    "Farvardin",
    "Ordibehesht",
    "Khordad",
    "Tir",
    "Mordad",
    "Shahrivar",
    "Mehr",
    "Aban",
    "Azar",
    "Dey",
    "Bahman",
    "Esfand",
];

/// Transliterated Persian weekday names (0 = Sunday .. 6 = Saturday) for convenience.
pub const PERSIAN_TRANSLIT_DAYS: [7]string = [
    "Yekshanbeh",
    "Doshanbeh",
    "Seshanbeh",
    "Chaharshanbeh",
    "Panjshanbeh",
    "Jomeh",
    "Shanbeh",
];

pub const EN_DAY_NARROW: [7]string = [ "S", "M", "T", "W", "T", "F", "S" ];
pub const EN_DAY_SHORT: [7]string = [ "Su", "Mo", "Tu", "We", "Th", "Fr", "Sa" ];
pub const EN_DAY_ABBR: [7]string = [ "Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat" ];
pub const EN_DAY_WIDE: [7]string = [
    "Sunday",
    "Monday",
    "Tuesday",
    "Wednesday",
    "Thursday",
    "Friday",
    "Saturday",
];

// ============================================================================
// Localize Functions
// ============================================================================

/// Returns the localized era string (`era`: `0` = before epoch, `1` = current era).
pub fn localizeEra(locale: LocaleCode, era: i32, width: LocaleWidth): string {
    const idx: usize = if (era <= 0) 0 else 1;
    return switch (locale) {
        LocaleCode.FaIR => switch (width) {
            LocaleWidth.Narrow => FA_ERA_NARROW[idx],
            LocaleWidth.Abbreviated, LocaleWidth.Short => FA_ERA_ABBR[idx],
            LocaleWidth.Wide => FA_ERA_WIDE[idx],
        },
        LocaleCode.EnUS => switch (width) {
            LocaleWidth.Narrow => EN_ERA_NARROW[idx],
            LocaleWidth.Abbreviated, LocaleWidth.Short => EN_ERA_ABBR[idx],
            LocaleWidth.Wide => EN_ERA_WIDE[idx],
        },
    };
}

/// Returns the localized quarter string (`quarter`: `1..4`).
pub fn localizeQuarter(locale: LocaleCode, quarter: i32, width: LocaleWidth): string {
    let q = quarter;
    if (q < 1) q = 1;
    if (q > 4) q = 4;
    const idx: usize = @as(usize, @intCast(q - 1));
    return switch (locale) {
        LocaleCode.FaIR => switch (width) {
            LocaleWidth.Narrow => FA_QUARTER_NARROW[idx],
            LocaleWidth.Abbreviated, LocaleWidth.Short => FA_QUARTER_ABBR[idx],
            LocaleWidth.Wide => FA_QUARTER_WIDE[idx],
        },
        LocaleCode.EnUS => switch (width) {
            LocaleWidth.Narrow => EN_QUARTER_NARROW[idx],
            LocaleWidth.Abbreviated, LocaleWidth.Short => EN_QUARTER_ABBR[idx],
            LocaleWidth.Wide => EN_QUARTER_WIDE[idx],
        },
    };
}

/// Returns the localized Jalali month name (`month_0based`: `0` = Farvardin .. `11` = Esfand).
pub fn localizeMonth(locale: LocaleCode, month_0based: i32, width: LocaleWidth): string {
    let m = month_0based;
    if (m < 0) m = 0;
    if (m > 11) m = 11;
    const idx: usize = @as(usize, @intCast(m));
    return switch (locale) {
        LocaleCode.FaIR => switch (width) {
            LocaleWidth.Narrow => FA_MONTH_NARROW[idx],
            LocaleWidth.Abbreviated, LocaleWidth.Short => FA_MONTH_ABBR[idx],
            LocaleWidth.Wide => FA_MONTH_WIDE[idx],
        },
        LocaleCode.EnUS => switch (width) {
            LocaleWidth.Narrow => EN_MONTH_NARROW[idx],
            LocaleWidth.Abbreviated, LocaleWidth.Short => EN_MONTH_ABBR[idx],
            LocaleWidth.Wide => EN_MONTH_WIDE[idx],
        },
    };
}

/// Returns the localized weekday name (`day`: `0` = Sunday .. `6` = Saturday).
pub fn localizeDay(locale: LocaleCode, day: i32, width: LocaleWidth): string {
    let d = day;
    if (d < 0) d = 0;
    if (d > 6) d = 6;
    const idx: usize = @as(usize, @intCast(d));
    return switch (locale) {
        LocaleCode.FaIR => switch (width) {
            LocaleWidth.Narrow => FA_DAY_NARROW[idx],
            LocaleWidth.Short => FA_DAY_SHORT[idx],
            LocaleWidth.Abbreviated => FA_DAY_ABBR[idx],
            LocaleWidth.Wide => FA_DAY_WIDE[idx],
        },
        LocaleCode.EnUS => switch (width) {
            LocaleWidth.Narrow => EN_DAY_NARROW[idx],
            LocaleWidth.Short => EN_DAY_SHORT[idx],
            LocaleWidth.Abbreviated => EN_DAY_ABBR[idx],
            LocaleWidth.Wide => EN_DAY_WIDE[idx],
        },
    };
}

/// Returns the localized day period string (`am`, `pm`, `midnight`, `noon`, `morning`, `afternoon`, `evening`, `night`).
pub fn localizeDayPeriod(
    locale: LocaleCode,
    period: DayPeriod,
    width: LocaleWidth,
    formatting: bool,
): string {
    if (locale == LocaleCode.FaIR) {
        return switch (width) {
            LocaleWidth.Narrow => switch (period) {
                DayPeriod.Am => "ق",
                DayPeriod.Pm => "ب",
                DayPeriod.Midnight => "ن",
                DayPeriod.Noon => "ظ",
                DayPeriod.Morning => "ص",
                DayPeriod.Afternoon => "ب.ظ.",
                DayPeriod.Evening => "ع",
                DayPeriod.Night => "ش",
            },
            LocaleWidth.Abbreviated, LocaleWidth.Short => switch (period) {
                DayPeriod.Am => "ق.ظ.",
                DayPeriod.Pm => "ب.ظ.",
                DayPeriod.Midnight => "نیمه‌شب",
                DayPeriod.Noon => "ظهر",
                DayPeriod.Morning => "صبح",
                DayPeriod.Afternoon => "بعدازظهر",
                DayPeriod.Evening => "عصر",
                DayPeriod.Night => "شب",
            },
            LocaleWidth.Wide => switch (period) {
                DayPeriod.Am => "قبل‌ازظهر",
                DayPeriod.Pm => "بعدازظهر",
                DayPeriod.Midnight => "نیمه‌شب",
                DayPeriod.Noon => "ظهر",
                DayPeriod.Morning => "صبح",
                DayPeriod.Afternoon => "بعدازظهر",
                DayPeriod.Evening => "عصر",
                DayPeriod.Night => "شب",
            },
        };
    }

    // en-US
    if (formatting) {
        return switch (period) {
            DayPeriod.Am => switch (width) {
                LocaleWidth.Narrow => "a",
                LocaleWidth.Abbreviated, LocaleWidth.Short => "AM",
                LocaleWidth.Wide => "a.m.",
            },
            DayPeriod.Pm => switch (width) {
                LocaleWidth.Narrow => "p",
                LocaleWidth.Abbreviated, LocaleWidth.Short => "PM",
                LocaleWidth.Wide => "p.m.",
            },
            DayPeriod.Midnight => if (width == LocaleWidth.Narrow) "mi" else "midnight",
            DayPeriod.Noon => if (width == LocaleWidth.Narrow) "n" else "noon",
            DayPeriod.Morning => "in the morning",
            DayPeriod.Afternoon => "in the afternoon",
            DayPeriod.Evening => "in the evening",
            DayPeriod.Night => "at night",
        };
    }

    return switch (period) {
        DayPeriod.Am => switch (width) {
            LocaleWidth.Narrow => "a",
            LocaleWidth.Abbreviated, LocaleWidth.Short => "AM",
            LocaleWidth.Wide => "a.m.",
        },
        DayPeriod.Pm => switch (width) {
            LocaleWidth.Narrow => "p",
            LocaleWidth.Abbreviated, LocaleWidth.Short => "PM",
            LocaleWidth.Wide => "p.m.",
        },
        DayPeriod.Midnight => if (width == LocaleWidth.Narrow) "mi" else "midnight",
        DayPeriod.Noon => if (width == LocaleWidth.Narrow) "n" else "noon",
        DayPeriod.Morning => "morning",
        DayPeriod.Afternoon => "afternoon",
        DayPeriod.Evening => "evening",
        DayPeriod.Night => "night",
    };
}

/// Formats an ordinal number according to `locale`:
/// - `fa-IR`: `"1-ام"`, `"2-ام"`, `"15-ام"`
/// - `en-US`: `"1st"`, `"2nd"`, `"3rd"`, `"4th"`, `"11th"`, `"21st"`
pub fn localizeOrdinalNumber(
    allocator: std.mem.Allocator,
    locale: LocaleCode,
    number: i64,
): ([]u8)! {
    if (locale == LocaleCode.FaIR) {
        return try std.fmt.allocPrint(allocator, "{d}-ام", .{ number });
    }

    const abs_n: i64 = if (number < 0) -number else number;
    const rem100 = @rem(abs_n, 100);
    let suffix: string = "th";
    if (rem100 > 20 || rem100 < 10) {
        const rem10 = @rem(rem100, 10);
        if (rem10 == 1) {
            suffix = "st";
        } else if (rem10 == 2) {
            suffix = "nd";
        } else if (rem10 == 3) {
            suffix = "rd";
        }
    }
    return try std.fmt.allocPrint(allocator, "{d}{s}", .{ number, suffix });
}

// ============================================================================
// formatLong Patterns (date, time, dateTime)
// ============================================================================

/// Returns the long date format pattern for `locale` and `width`.
pub fn formatLongDate(locale: LocaleCode, width: LongFormatWidth): string {
    return switch (locale) {
        LocaleCode.FaIR => switch (width) {
            LongFormatWidth.Full => "EEEE do MMMM y",
            LongFormatWidth.Long => "do MMMM y",
            LongFormatWidth.Medium => "d MMM y",
            LongFormatWidth.Short => "yyyy/MM/dd",
        },
        LocaleCode.EnUS => switch (width) {
            LongFormatWidth.Full => "EEEE, MMMM do, y",
            LongFormatWidth.Long => "MMMM do, y",
            LongFormatWidth.Medium => "MMM d, y",
            LongFormatWidth.Short => "MM/dd/yyyy",
        },
    };
}

/// Returns the long time format pattern for `locale` and `width`.
pub fn formatLongTime(locale: LocaleCode, width: LongFormatWidth): string {
    * = locale;
    return switch (width) {
        LongFormatWidth.Full => "h:mm:ss a zzzz",
        LongFormatWidth.Long => "h:mm:ss a z",
        LongFormatWidth.Medium => "h:mm:ss a",
        LongFormatWidth.Short => "h:mm a",
    };
}

/// Returns the combined dateTime format template (`{{date}}` and `{{time}}` placeholders).
pub fn formatLongDateTime(locale: LocaleCode, width: LongFormatWidth): string {
    return switch (locale) {
        LocaleCode.FaIR => switch (width) {
            LongFormatWidth.Full, LongFormatWidth.Long => "{{date}} 'در' {{time}}",
            LongFormatWidth.Medium, LongFormatWidth.Short => "{{date}}, {{time}}",
        },
        LocaleCode.EnUS => switch (width) {
            LongFormatWidth.Full, LongFormatWidth.Long => "{{date}} 'at' {{time}}",
            LongFormatWidth.Medium, LongFormatWidth.Short => "{{date}}, {{time}}",
        },
    };
}

// ============================================================================
// formatRelative Patterns
// ============================================================================

/// Returns the relative format pattern string for `token` under `locale`.
pub fn formatRelativePattern(locale: LocaleCode, token: RelativeToken): string {
    return switch (locale) {
        LocaleCode.FaIR => switch (token) {
            RelativeToken.LastWeek => "eeee 'گذشته در' p",
            RelativeToken.Yesterday => "'دیروز در' p",
            RelativeToken.Today => "'امروز در' p",
            RelativeToken.Tomorrow => "'فردا در' p",
            RelativeToken.NextWeek => "eeee 'در' p",
            RelativeToken.Other => "P",
        },
        LocaleCode.EnUS => switch (token) {
            RelativeToken.LastWeek => "'last' eeee 'at' p",
            RelativeToken.Yesterday => "'yesterday at' p",
            RelativeToken.Today => "'today at' p",
            RelativeToken.Tomorrow => "'tomorrow at' p",
            RelativeToken.NextWeek => "eeee 'at' p",
            RelativeToken.Other => "P",
        },
    };
}

// ============================================================================
// formatDistance Locale Renderer
// ============================================================================

/// Formats a distance token and count into a localized string (with optional past/future suffix).
/// Matches `locale/fa-IR/_lib/formatDistance.js` and `locale/en-US/_lib/formatDistance.js`.
pub fn formatDistanceLocale(
    allocator: std.mem.Allocator,
    locale: LocaleCode,
    token: DistanceToken,
    count: i64,
    options: FormatDistanceLocaleOptions?,
): ([]u8)! {
    let base: []u8 = undefined;

    if (locale == LocaleCode.FaIR) {
        base = switch (token) {
            DistanceToken.LessThanXSeconds => if (count == 1)
                try unsafe { allocator.dupe(u8, "کمتر از یک ثانیه") }
            else
                try std.fmt.allocPrint(allocator, "کمتر از {d} ثانیه", .{ count }),
            DistanceToken.XSeconds => if (count == 1)
                try unsafe { allocator.dupe(u8, "1 ثانیه") }
            else
                try std.fmt.allocPrint(allocator, "{d} ثانیه", .{ count }),
            DistanceToken.HalfAMinute => try unsafe { allocator.dupe(u8, "نیم دقیقه") },
            DistanceToken.LessThanXMinutes => if (count == 1)
                try unsafe { allocator.dupe(u8, "کمتر از یک دقیقه") }
            else
                try std.fmt.allocPrint(allocator, "کمتر از {d} دقیقه", .{ count }),
            DistanceToken.XMinutes => if (count == 1)
                try unsafe { allocator.dupe(u8, "1 دقیقه") }
            else
                try std.fmt.allocPrint(allocator, "{d} دقیقه", .{ count }),
            DistanceToken.AboutXHours => if (count == 1)
                try unsafe { allocator.dupe(u8, "حدود 1 ساعت") }
            else
                try std.fmt.allocPrint(allocator, "حدود {d} ساعت", .{ count }),
            DistanceToken.XHours => if (count == 1)
                try unsafe { allocator.dupe(u8, "1 ساعت") }
            else
                try std.fmt.allocPrint(allocator, "{d} ساعت", .{ count }),
            DistanceToken.XDays => if (count == 1)
                try unsafe { allocator.dupe(u8, "1 روز") }
            else
                try std.fmt.allocPrint(allocator, "{d} روز", .{ count }),
            DistanceToken.AboutXWeeks => if (count == 1)
                try unsafe { allocator.dupe(u8, "حدود 1 هفته") }
            else
                try std.fmt.allocPrint(allocator, "حدود {d} هفته", .{ count }),
            DistanceToken.XWeeks => if (count == 1)
                try unsafe { allocator.dupe(u8, "1 هفته") }
            else
                try std.fmt.allocPrint(allocator, "{d} هفته", .{ count }),
            DistanceToken.AboutXMonths => if (count == 1)
                try unsafe { allocator.dupe(u8, "حدود 1 ماه") }
            else
                try std.fmt.allocPrint(allocator, "حدود {d} ماه", .{ count }),
            DistanceToken.XMonths => if (count == 1)
                try unsafe { allocator.dupe(u8, "1 ماه") }
            else
                try std.fmt.allocPrint(allocator, "{d} ماه", .{ count }),
            DistanceToken.AboutXYears => if (count == 1)
                try unsafe { allocator.dupe(u8, "حدود 1 سال") }
            else
                try std.fmt.allocPrint(allocator, "حدود {d} سال", .{ count }),
            DistanceToken.XYears => if (count == 1)
                try unsafe { allocator.dupe(u8, "1 سال") }
            else
                try std.fmt.allocPrint(allocator, "{d} سال", .{ count }),
            DistanceToken.OverXYears => if (count == 1)
                try unsafe { allocator.dupe(u8, "بیشتر از 1 سال") }
            else
                try std.fmt.allocPrint(allocator, "بیشتر از {d} سال", .{ count }),
            DistanceToken.AlmostXYears => if (count == 1)
                try unsafe { allocator.dupe(u8, "نزدیک 1 سال") }
            else
                try std.fmt.allocPrint(allocator, "نزدیک {d} سال", .{ count }),
        };
    } else {
        base = switch (token) {
            DistanceToken.LessThanXSeconds => if (count == 1)
                try unsafe { allocator.dupe(u8, "less than a second") }
            else
                try std.fmt.allocPrint(allocator, "less than {d} seconds", .{ count }),
            DistanceToken.XSeconds => if (count == 1)
                try unsafe { allocator.dupe(u8, "1 second") }
            else
                try std.fmt.allocPrint(allocator, "{d} seconds", .{ count }),
            DistanceToken.HalfAMinute => try unsafe { allocator.dupe(u8, "half a minute") },
            DistanceToken.LessThanXMinutes => if (count == 1)
                try unsafe { allocator.dupe(u8, "less than a minute") }
            else
                try std.fmt.allocPrint(allocator, "less than {d} minutes", .{ count }),
            DistanceToken.XMinutes => if (count == 1)
                try unsafe { allocator.dupe(u8, "1 minute") }
            else
                try std.fmt.allocPrint(allocator, "{d} minutes", .{ count }),
            DistanceToken.AboutXHours => if (count == 1)
                try unsafe { allocator.dupe(u8, "about 1 hour") }
            else
                try std.fmt.allocPrint(allocator, "about {d} hours", .{ count }),
            DistanceToken.XHours => if (count == 1)
                try unsafe { allocator.dupe(u8, "1 hour") }
            else
                try std.fmt.allocPrint(allocator, "{d} hours", .{ count }),
            DistanceToken.XDays => if (count == 1)
                try unsafe { allocator.dupe(u8, "1 day") }
            else
                try std.fmt.allocPrint(allocator, "{d} days", .{ count }),
            DistanceToken.AboutXWeeks => if (count == 1)
                try unsafe { allocator.dupe(u8, "about 1 week") }
            else
                try std.fmt.allocPrint(allocator, "about {d} weeks", .{ count }),
            DistanceToken.XWeeks => if (count == 1)
                try unsafe { allocator.dupe(u8, "1 week") }
            else
                try std.fmt.allocPrint(allocator, "{d} weeks", .{ count }),
            DistanceToken.AboutXMonths => if (count == 1)
                try unsafe { allocator.dupe(u8, "about 1 month") }
            else
                try std.fmt.allocPrint(allocator, "about {d} months", .{ count }),
            DistanceToken.XMonths => if (count == 1)
                try unsafe { allocator.dupe(u8, "1 month") }
            else
                try std.fmt.allocPrint(allocator, "{d} months", .{ count }),
            DistanceToken.AboutXYears => if (count == 1)
                try unsafe { allocator.dupe(u8, "about 1 year") }
            else
                try std.fmt.allocPrint(allocator, "about {d} years", .{ count }),
            DistanceToken.XYears => if (count == 1)
                try unsafe { allocator.dupe(u8, "1 year") }
            else
                try std.fmt.allocPrint(allocator, "{d} years", .{ count }),
            DistanceToken.OverXYears => if (count == 1)
                try unsafe { allocator.dupe(u8, "over 1 year") }
            else
                try std.fmt.allocPrint(allocator, "over {d} years", .{ count }),
            DistanceToken.AlmostXYears => if (count == 1)
                try unsafe { allocator.dupe(u8, "almost 1 year") }
            else
                try std.fmt.allocPrint(allocator, "almost {d} years", .{ count }),
        };
    }

    if (opts := options) {
        if (opts.add_suffix) {
            defer { unsafe { allocator.free(base); } }
            if (locale == LocaleCode.FaIR) {
                if (opts.comparison > 0) {
                    return try std.fmt.allocPrint(allocator, "در {s}", .{ base });
                } else {
                    return try std.fmt.allocPrint(allocator, "{s} قبل", .{ base });
                }
            } else {
                if (opts.comparison > 0) {
                    return try std.fmt.allocPrint(allocator, "in {s}", .{ base });
                } else {
                    return try std.fmt.allocPrint(allocator, "{s} ago", .{ base });
                }
            }
        }
    }

    return base;
}

// ============================================================================
// Persian / Arabic-Indic Digit Conversion Utilities
// ============================================================================

/// Converts ASCII digits `'0'..'9'` in `input` to Persian digits `'۰'..'۹'` (UTF-8 `0xDB 0xB0..0xB9`).
pub fn toPersianDigits(allocator: std.mem.Allocator, input: []const u8): ([]u8)! {
    let out = OwnedBytes.init(allocator);

    let i: usize = 0;
    while (i < input.len) : (i += 1) {
        const b = input[i];
        if (isDigit(b)) {
            try out.appendByte(0xDB);
            try out.appendByte(0xB0 + (b - '0'));
        } else {
            try out.appendByte(b);
        }
    }
    return try out.toOwnedSlice();
}

/// Converts Persian digits (`۰..۹`, UTF-8 `0xDB 0xB0..0xB9`) and Arabic-Indic digits
/// (`٠..٩`, UTF-8 `0xD9 0xA0..0xA9`) in `input` to ASCII `'0'..'9'`.
pub fn fromPersianDigits(allocator: std.mem.Allocator, input: []const u8): ([]u8)! {
    let out = OwnedBytes.init(allocator);

    let i: usize = 0;
    while (i < input.len) {
        if (i + 1 < input.len) {
            const b0 = input[i];
            const b1 = input[i + 1];
            if (b0 == 0xDB && b1 >= 0xB0 && b1 <= 0xB9) {
                try out.appendByte('0' + (b1 - 0xB0));
                i += 2;
                continue;
            }
            if (b0 == 0xD9 && b1 >= 0xA0 && b1 <= 0xA9) {
                try out.appendByte('0' + (b1 - 0xA0));
                i += 2;
                continue;
            }
        }
        try out.appendByte(input[i]);
        i += 1;
    }
    return try out.toOwnedSlice();
}

// ============================================================================
// Locale Prefix Matching Helpers (for `parse` and `isMatch`)
// ============================================================================

/// Result of matching a localized token at the start of an input slice.
pub struct LocaleMatchResult {
    pub value: i32 = 0,
    pub consumed: usize = 0,
}

/// Case-insensitive ASCII prefix match (exact byte match for non-ASCII UTF-8 bytes).
pub fn startsWithIgnoreCase(haystack: []const u8, needle: []const u8): bool {
    if (needle.len == 0 || haystack.len < needle.len) return false;
    let i: usize = 0;
    while (i < needle.len) : (i += 1) {
        let a = haystack[i];
        let b = needle[i];
        if (a >= 'A' && a <= 'Z') a = a + 32;
        if (b >= 'A' && b <= 'Z') b = b + 32;
        if (a != b) return false;
    }
    return true;
}

/// Matches a localized Jalali month name at the start of `input`, returning 0-based month (`0..11`).
/// Checks wide, alternative wide, abbreviated, and narrow forms (longest match first).
pub fn matchMonth(locale: LocaleCode, input: []const u8, width: LocaleWidth): LocaleMatchResult? {
    let best_val: i32 = -1;
    let best_len: usize = 0;

    if (locale == LocaleCode.FaIR) {
        let m: usize = 0;
        while (m < 12) : (m += 1) {
            const w = FA_MONTH_WIDE[m];
            if (startsWithIgnoreCase(input, w) && w.len > best_len) {
                best_val = @as(i32, @intCast(m));
                best_len = w.len;
            }
            if (width == LocaleWidth.Abbreviated || width == LocaleWidth.Short) {
                const a = FA_MONTH_ABBR[m];
                if (startsWithIgnoreCase(input, a) && a.len > best_len) {
                    best_val = @as(i32, @intCast(m));
                    best_len = a.len;
                }
            }
            if (width == LocaleWidth.Narrow) {
                const n = FA_MONTH_NARROW[m];
                if (startsWithIgnoreCase(input, n) && n.len > best_len) {
                    best_val = @as(i32, @intCast(m));
                    best_len = n.len;
                }
            }
        }
    } else {
        let m: usize = 0;
        while (m < 12) : (m += 1) {
            const w = EN_MONTH_WIDE[m];
            if (startsWithIgnoreCase(input, w) && w.len > best_len) {
                best_val = @as(i32, @intCast(m));
                best_len = w.len;
            }
            const wa = EN_MONTH_WIDE_ALT[m];
            if (startsWithIgnoreCase(input, wa) && wa.len > best_len) {
                best_val = @as(i32, @intCast(m));
                best_len = wa.len;
            }
            if (width == LocaleWidth.Abbreviated || width == LocaleWidth.Short) {
                const a = EN_MONTH_ABBR[m];
                if (startsWithIgnoreCase(input, a) && a.len > best_len) {
                    best_val = @as(i32, @intCast(m));
                    best_len = a.len;
                }
            }
            if (width == LocaleWidth.Narrow) {
                const n = EN_MONTH_NARROW[m];
                if (startsWithIgnoreCase(input, n) && n.len > best_len) {
                    best_val = @as(i32, @intCast(m));
                    best_len = n.len;
                }
            }
        }
    }

    if (best_val >= 0 && best_len > 0) {
        return LocaleMatchResult{ .value = best_val, .consumed = best_len };
    }
    return null;
}

/// Matches a localized weekday name at the start of `input`, returning `0` (Sunday) .. `6` (Saturday).
pub fn matchDay(locale: LocaleCode, input: []const u8, width: LocaleWidth): LocaleMatchResult? {
    let best_val: i32 = -1;
    let best_len: usize = 0;

    if (locale == LocaleCode.FaIR) {
        let d: usize = 0;
        while (d < 7) : (d += 1) {
            const w = FA_DAY_WIDE[d];
            if (startsWithIgnoreCase(input, w) && w.len > best_len) {
                best_val = @as(i32, @intCast(d));
                best_len = w.len;
            }
            if (width == LocaleWidth.Short) {
                const s = FA_DAY_SHORT[d];
                if (startsWithIgnoreCase(input, s) && s.len > best_len) {
                    best_val = @as(i32, @intCast(d));
                    best_len = s.len;
                }
            }
            if (width == LocaleWidth.Narrow) {
                const n = FA_DAY_NARROW[d];
                if (startsWithIgnoreCase(input, n) && n.len > best_len) {
                    best_val = @as(i32, @intCast(d));
                    best_len = n.len;
                }
            }
        }
    } else {
        let d: usize = 0;
        while (d < 7) : (d += 1) {
            const w = EN_DAY_WIDE[d];
            if (startsWithIgnoreCase(input, w) && w.len > best_len) {
                best_val = @as(i32, @intCast(d));
                best_len = w.len;
            }
            const a = EN_DAY_ABBR[d];
            if (startsWithIgnoreCase(input, a) && a.len > best_len) {
                best_val = @as(i32, @intCast(d));
                best_len = a.len;
            }
            if (width == LocaleWidth.Short) {
                const s = EN_DAY_SHORT[d];
                if (startsWithIgnoreCase(input, s) && s.len > best_len) {
                    best_val = @as(i32, @intCast(d));
                    best_len = s.len;
                }
            }
            if (width == LocaleWidth.Narrow) {
                const n = EN_DAY_NARROW[d];
                if (startsWithIgnoreCase(input, n) && n.len > best_len) {
                    best_val = @as(i32, @intCast(d));
                    best_len = n.len;
                }
            }
        }
    }

    if (best_val >= 0 && best_len > 0) {
        return LocaleMatchResult{ .value = best_val, .consumed = best_len };
    }
    return null;
}

/// Matches a localized era at the start of `input`, returning `0` (before epoch) or `1` (current era).
pub fn matchEra(locale: LocaleCode, input: []const u8): LocaleMatchResult? {
    let best_val: i32 = -1;
    let best_len: usize = 0;

    if (locale == LocaleCode.FaIR) {
        const candidates: [6]string = [
            FA_ERA_WIDE[0], FA_ERA_WIDE[1],
            FA_ERA_ABBR[0], FA_ERA_ABBR[1],
            FA_ERA_NARROW[0], FA_ERA_NARROW[1],
        ];
        let i: usize = 0;
        while (i < 6) : (i += 1) {
            const c = candidates[i];
            if (startsWithIgnoreCase(input, c) && c.len > best_len) {
                best_val = @as(i32, @intCast(i % 2));
                best_len = c.len;
            }
        }
    } else {
        const candidates: [6]string = [
            EN_ERA_WIDE[0], EN_ERA_WIDE[1],
            EN_ERA_ABBR[0], EN_ERA_ABBR[1],
            EN_ERA_NARROW[0], EN_ERA_NARROW[1],
        ];
        let i: usize = 0;
        while (i < 6) : (i += 1) {
            const c = candidates[i];
            if (startsWithIgnoreCase(input, c) && c.len > best_len) {
                best_val = @as(i32, @intCast(i % 2));
                best_len = c.len;
            }
        }
    }

    if (best_val >= 0 && best_len > 0) {
        return LocaleMatchResult{ .value = best_val, .consumed = best_len };
    }
    return null;
}

/// Matches a localized AM/PM day period at the start of `input`, returning `0` for AM or `1` for PM.
pub fn matchDayPeriodAmPm(locale: LocaleCode, input: []const u8): LocaleMatchResult? {
    if (locale == LocaleCode.FaIR) {
        const fa_am: [3]string = [ "قبل‌ازظهر", "ق.ظ.", "ق" ];
        const fa_pm: [3]string = [ "بعدازظهر", "ب.ظ.", "ب" ];
        let i: usize = 0;
        while (i < 3) : (i += 1) {
            if (startsWithIgnoreCase(input, fa_am[i])) {
                return LocaleMatchResult{ .value = 0, .consumed = fa_am[i].len };
            }
            if (startsWithIgnoreCase(input, fa_pm[i])) {
                return LocaleMatchResult{ .value = 1, .consumed = fa_pm[i].len };
            }
        }
        return null;
    }

    const en_am: [4]string = [ "a.m.", "am", "AM", "a" ];
    const en_pm: [4]string = [ "p.m.", "pm", "PM", "p" ];
    let i: usize = 0;
    while (i < 4) : (i += 1) {
        if (startsWithIgnoreCase(input, en_am[i])) {
            return LocaleMatchResult{ .value = 0, .consumed = en_am[i].len };
        }
        if (startsWithIgnoreCase(input, en_pm[i])) {
            return LocaleMatchResult{ .value = 1, .consumed = en_pm[i].len };
        }
    }
    return null;
}

/// Matches a localized quarter (`1..4`) at the start of `input`.
pub fn matchQuarter(locale: LocaleCode, input: []const u8): LocaleMatchResult? {
    let best_val: i32 = -1;
    let best_len: usize = 0;

    if (locale == LocaleCode.FaIR) {
        let q: usize = 0;
        while (q < 4) : (q += 1) {
            if (startsWithIgnoreCase(input, FA_QUARTER_WIDE[q]) && FA_QUARTER_WIDE[q].len > best_len) {
                best_val = @as(i32, @intCast(q + 1));
                best_len = FA_QUARTER_WIDE[q].len;
            }
            if (startsWithIgnoreCase(input, FA_QUARTER_ABBR[q]) && FA_QUARTER_ABBR[q].len > best_len) {
                best_val = @as(i32, @intCast(q + 1));
                best_len = FA_QUARTER_ABBR[q].len;
            }
            if (startsWithIgnoreCase(input, FA_QUARTER_NARROW[q]) && FA_QUARTER_NARROW[q].len > best_len) {
                best_val = @as(i32, @intCast(q + 1));
                best_len = FA_QUARTER_NARROW[q].len;
            }
        }
    } else {
        let q: usize = 0;
        while (q < 4) : (q += 1) {
            if (startsWithIgnoreCase(input, EN_QUARTER_WIDE[q]) && EN_QUARTER_WIDE[q].len > best_len) {
                best_val = @as(i32, @intCast(q + 1));
                best_len = EN_QUARTER_WIDE[q].len;
            }
            if (startsWithIgnoreCase(input, EN_QUARTER_ABBR[q]) && EN_QUARTER_ABBR[q].len > best_len) {
                best_val = @as(i32, @intCast(q + 1));
                best_len = EN_QUARTER_ABBR[q].len;
            }
            if (startsWithIgnoreCase(input, EN_QUARTER_NARROW[q]) && EN_QUARTER_NARROW[q].len > best_len) {
                best_val = @as(i32, @intCast(q + 1));
                best_len = EN_QUARTER_NARROW[q].len;
            }
        }
    }

    if (best_val > 0 && best_len > 0) {
        return LocaleMatchResult{ .value = best_val, .consumed = best_len };
    }
    return null;
}
