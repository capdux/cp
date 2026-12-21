// Regional Solar Hijri (Jalali) locales: Dari / Afghan Persian (`fa-AF`) and Tajik (`tg-TJ`).
// Afghanistan officially uses the Solar Hijri calendar with zodiac-derived Dari month names (Hamal..Hut),
// and Tajikistan uses Cyrillic Tajik month/weekday names alongside Solar Hijri dates.

const std = @import("std");
import {
    DateTime,
    isValid,
    decomposeJalali,
    appendZeroPadded,
} from "./core.cp";
import {
    LocaleWidth,
    LocaleMatchResult,
    startsWithIgnoreCase,
    toPersianDigits,
} from "./locale.cp";

// ============================================================================
// Regional Solar Hijri Locale Enum
// ============================================================================

/// Extended regional locales for the Solar Hijri calendar.
pub enum RegionalJalaliLocale {
    FaAF,     // Dari / Afghan Persian (Persian script: حمل..حوت)
    FaAFLatin,// Dari / Afghan transliterated (Hamal..Hut)
    TgTJ,     // Tajik Cyrillic (Фарвардин..Исфанд)
    KuIQ,     // Central Kurdish / Sorani Solar Hijri (خاکەلێوە..ڕەشەمە)
}

// ============================================================================
// Afghan / Dari (fa-AF) Month & Weekday Tables
// ============================================================================

/// Official Dari (Afghanistan) Solar Hijri month names (1..12: Hamal..Hut).
pub const AF_MONTH_WIDE: [12]string = [
    "حمل",
    "ثور",
    "جوزا",
    "سرطان",
    "اسد",
    "سنبله",
    "میزان",
    "عقرب",
    "قوس",
    "جدی",
    "دلو",
    "حوت",
];

pub const AF_MONTH_ABBR: [12]string = [
    "حمل", "ثور", "جوز", "سرط", "اسد", "سنب",
    "میز", "عقر", "قوس", "جدی", "دلو", "حوت",
];

pub const AF_MONTH_NARROW: [12]string = [
    "ح", "ث", "ج", "س", "ا", "س",
    "م", "ع", "ق", "ج", "د", "ح",
];

/// Latin transliterated Dari (Afghanistan) Solar Hijri month names.
pub const AF_LATIN_MONTH_WIDE: [12]string = [
    "Hamal",
    "Sawr",
    "Jawza",
    "Saratan",
    "Asad",
    "Sonbola",
    "Mizan",
    "Aqrab",
    "Qaws",
    "Jadi",
    "Dalw",
    "Hut",
];

pub const AF_LATIN_MONTH_ABBR: [12]string = [
    "Ham", "Saw", "Jaw", "Sar", "Asa", "Son",
    "Miz", "Aqr", "Qaw", "Jad", "Dal", "Hut",
];

/// Dari weekday names (0 = Sunday .. 6 = Saturday).
pub const AF_DAY_WIDE: [7]string = [
    "یک‌شنبه",
    "دوشنبه",
    "سه‌شنبه",
    "چهارشنبه",
    "پنج‌شنبه",
    "جمعه",
    "شنبه",
];

// ============================================================================
// Tajik Cyrillic (tg-TJ) Month & Weekday Tables
// ============================================================================

pub const TG_MONTH_WIDE: [12]string = [
    "Фарвардин",
    "Урдибиҳишт",
    "Хурдод",
    "Тир",
    "Мурдод",
    "Шаҳривар",
    "Меҳр",
    "Обон",
    "Озар",
    "Дай",
    "Баҳман",
    "Исфанд",
];

pub const TG_MONTH_ABBR: [12]string = [
    "Фар", "Урд", "Хур", "Тир", "Мур", "Шаҳ",
    "Меҳ", "Обо", "Оза", "Дай", "Баҳ", "Исф",
];

pub const TG_DAY_WIDE: [7]string = [
    "Якшанбе",
    "Душанбе",
    "Сешанбе",
    "Чоршанбе",
    "Панҷшанбе",
    "Ҷумъа",
    "Шанбе",
];

// ============================================================================
// Central Kurdish / Sorani (ku-IQ) Solar Hijri Month & Weekday Tables
// ============================================================================

pub const KU_MONTH_WIDE: [12]string = [
    "خاکەلێوە",
    "گوڵان",
    "جۆزەردان",
    "پووشپەڕ",
    "گەلاوێژ",
    "خەرمانان",
    "ڕەزبەر",
    "گەڵاڕێزان",
    "سەرماوەز",
    "بەفرانبار",
    "ڕێبەندان",
    "ڕەشەمە",
];

pub const KU_DAY_WIDE: [7]string = [
    "یەکشەممە",
    "دووشەممە",
    "سێشەممە",
    "چوارشەممە",
    "پێنجشەممە",
    "هەینی",
    "شەممە",
];

// ============================================================================
// Regional Localizers, Matchers & Formatter
// ============================================================================

/// Returns the localized Solar Hijri month name (`month_0based: 0..11`) for a `RegionalJalaliLocale`.
pub fn localizeRegionalMonth(
    locale: RegionalJalaliLocale,
    month_0based: i32,
    width: LocaleWidth,
): string {
    let m = month_0based;
    if (m < 0) m = 0;
    if (m > 11) m = 11;
    const idx = @as(usize, @intCast(m));

    return switch (locale) {
        RegionalJalaliLocale.FaAF => switch (width) {
            LocaleWidth.Narrow => AF_MONTH_NARROW[idx],
            LocaleWidth.Abbreviated, LocaleWidth.Short => AF_MONTH_ABBR[idx],
            LocaleWidth.Wide => AF_MONTH_WIDE[idx],
        },
        RegionalJalaliLocale.FaAFLatin => switch (width) {
            LocaleWidth.Abbreviated, LocaleWidth.Short, LocaleWidth.Narrow => AF_LATIN_MONTH_ABBR[idx],
            LocaleWidth.Wide => AF_LATIN_MONTH_WIDE[idx],
        },
        RegionalJalaliLocale.TgTJ => switch (width) {
            LocaleWidth.Abbreviated, LocaleWidth.Short, LocaleWidth.Narrow => TG_MONTH_ABBR[idx],
            LocaleWidth.Wide => TG_MONTH_WIDE[idx],
        },
        RegionalJalaliLocale.KuIQ => KU_MONTH_WIDE[idx],
    };
}

/// Returns the localized weekday name (`day: 0..6`, Sunday..Saturday) for a `RegionalJalaliLocale`.
pub fn localizeRegionalDay(locale: RegionalJalaliLocale, day: i32): string {
    let d = day;
    if (d < 0) d = 0;
    if (d > 6) d = 6;
    const idx = @as(usize, @intCast(d));

    return switch (locale) {
        RegionalJalaliLocale.FaAF => AF_DAY_WIDE[idx],
        RegionalJalaliLocale.FaAFLatin => switch (idx) {
            0 => "Yekshanbeh",
            1 => "Doshanbeh",
            2 => "Seshanbeh",
            3 => "Chaharshanbeh",
            4 => "Panjshanbeh",
            5 => "Jomeh",
            else => "Shanbeh",
        },
        RegionalJalaliLocale.TgTJ => TG_DAY_WIDE[idx],
        RegionalJalaliLocale.KuIQ => KU_DAY_WIDE[idx],
    };
}

/// Matches a regional Solar Hijri month name at the start of `input` (returns 0-based month `0..11`).
pub fn matchRegionalMonth(locale: RegionalJalaliLocale, input: []const u8): LocaleMatchResult? {
    let best_val: i32 = -1;
    let best_len: usize = 0;

    let m: usize = 0;
    while (m < 12) : (m += 1) {
        const w = localizeRegionalMonth(locale, @as(i32, @intCast(m)), LocaleWidth.Wide);
        if (startsWithIgnoreCase(input, w) && w.len > best_len) {
            best_val = @as(i32, @intCast(m));
            best_len = w.len;
        }
        const a = localizeRegionalMonth(locale, @as(i32, @intCast(m)), LocaleWidth.Abbreviated);
        if (startsWithIgnoreCase(input, a) && a.len > best_len) {
            best_val = @as(i32, @intCast(m));
            best_len = a.len;
        }
    }

    if (best_val >= 0 && best_len > 0) {
        return LocaleMatchResult{ .value = best_val, .consumed = best_len };
    }
    return null;
}

/// Formats `dt` as a full human-readable regional Solar Hijri date
/// (e.g., `"چهارشنبه 1 حمل 1403"` in `fa-AF`, `"Чоршанбе 1 Фарвардин 1403"` in `tg-TJ`,
/// or `"چوارشەممە 1 خاکەلێوە 1403"` in `ku-IQ`).
pub fn formatRegionalDate(
    allocator: std.mem.Allocator,
    dt: DateTime,
    locale: RegionalJalaliLocale,
    include_weekday: bool,
    persian_digits: bool,
): ([]u8)! {
    if (!isValid(dt)) return error.InvalidDate;
    const p = decomposeJalali(dt);
    const mname = localizeRegionalMonth(locale, p.month, LocaleWidth.Wide);

    let raw: []u8 = undefined;
    if (include_weekday) {
        const dname = localizeRegionalDay(locale, p.weekday);
        raw = try std.fmt.allocPrint(allocator, "{s} {d} {s} {d}", .{
            dname, p.day, mname, p.year,
        });
    } else {
        raw = try std.fmt.allocPrint(allocator, "{d} {s} {d}", .{
            p.day, mname, p.year,
        });
    }

    if (persian_digits) {
        defer { unsafe { allocator.free(raw); } }
        return try toPersianDigits(allocator, raw);
    }
    return raw;
}
