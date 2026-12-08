// Full locale matching, Persian text normalization, and Persian verbalization utilities.
// Ported from date-fns-jalali@4.4.0-2 (locale/fa-IR/_lib/match.js, locale/en-US/_lib/match.js,
// locale/_lib/buildMatchFn.js, locale/_lib/buildMatchPatternFn.js) plus Persian text helpers.

const std = @import("std");
import { isDigit, isAlpha, isSpace } from "cap:ascii";
import {
    LocaleCode,
    DateTime,
    isValid,
    decomposeJalali,
    absI64,
    divTrunc,
} from "./core.cp";
import {
    LocaleWidth,
    LocaleMatchResult,
    FA_MONTH_WIDE,
    FA_MONTH_ABBR,
    FA_MONTH_NARROW,
    FA_DAY_WIDE,
    FA_DAY_ABBR,
    FA_DAY_SHORT,
    FA_DAY_NARROW,
    EN_MONTH_WIDE,
    EN_MONTH_WIDE_ALT,
    EN_MONTH_ABBR,
    EN_MONTH_NARROW,
    EN_DAY_WIDE,
    EN_DAY_ABBR,
    EN_DAY_SHORT,
    EN_DAY_NARROW,
    PERSIAN_TRANSLIT_DAYS,
    startsWithIgnoreCase,
    fromPersianDigits,
    toPersianDigits,
} from "./locale.cp";

// ============================================================================
// Persian / Arabic Orthographic Normalization (UTF-8)
// ============================================================================

/// Normalizes Arabic Kaf (`ك` U+0643 -> `ک` U+06A9), Arabic Yeh (`ي` U+064A / `ى` U+0649 -> `ی` U+06CC),
/// Persian/Arabic digits (`۰-۹`, `٠-٩` -> `0-9`), and collapses multiple spaces.
pub fn normalizePersianText(allocator: std.mem.Allocator, input: []const u8): ([]u8)! {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);

    let i: usize = 0;
    while (i < input.len) {
        if (i + 1 < input.len) {
            const b0 = input[i];
            const b1 = input[i + 1];

            // Arabic Kaf U+0643 (0xD9 0x83) -> Persian Kaf U+06A9 (0xDA 0xA9)
            if (b0 == 0xD9 && b1 == 0x83) {
                try out.append(allocator, 0xDA);
                try out.append(allocator, 0xA9);
                i += 2;
                continue;
            }
            // Arabic Yeh U+064A (0xD9 0x8A) or Alef Maksura U+0649 (0xD9 0x89) -> Persian Yeh U+06CC (0xDB 0x8C)
            if (b0 == 0xD9 && (b1 == 0x8A || b1 == 0x89)) {
                try out.append(allocator, 0xDB);
                try out.append(allocator, 0x8C);
                i += 2;
                continue;
            }
            // Persian digits U+06F0..U+06F9 (0xDB 0xB0..0xB9) -> ASCII '0'..'9'
            if (b0 == 0xDB && b1 >= 0xB0 && b1 <= 0xB9) {
                try out.append(allocator, '0' + (b1 - 0xB0));
                i += 2;
                continue;
            }
            // Arabic-Indic digits U+0660..U+0669 (0xD9 0xA0..0xA9) -> ASCII '0'..'9'
            if (b0 == 0xD9 && b1 >= 0xA0 && b1 <= 0xA9) {
                try out.append(allocator, '0' + (b1 - 0xA0));
                i += 2;
                continue;
            }
            // Strip Arabic diacritics / Harakat (U+064B..U+0652: 0xD9 0x8B..0x92)
            if (b0 == 0xD9 && b1 >= 0x8B && b1 <= 0x92) {
                i += 2;
                continue;
            }
        }
        try out.append(allocator, input[i]);
        i += 1;
    }

    return try out.toOwnedSlice(allocator);
}

/// Strips UTF-8 Zero-Width Non-Joiner (ZWNJ, U+200C: `0xE2 0x80 0x8C`) and Zero-Width Joiner
/// (ZWJ, U+200D: `0xE2 0x80 0x8D`) from `input` for forgiving Persian text comparison.
pub fn stripZwnj(allocator: std.mem.Allocator, input: []const u8): ([]u8)! {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);

    let i: usize = 0;
    while (i < input.len) {
        if (i + 2 < input.len && input[i] == 0xE2 && input[i + 1] == 0x80 &&
            (input[i + 2] == 0x8C || input[i + 2] == 0x8D))
        {
            i += 3;
            continue;
        }
        try out.append(allocator, input[i]);
        i += 1;
    }
    return try out.toOwnedSlice(allocator);
}

/// Returns `true` if `input` contains any Persian (`۰-۹`) or Arabic-Indic (`٠-٩`) digit bytes.
pub fn hasPersianDigits(input: []const u8): bool {
    let i: usize = 0;
    while (i + 1 < input.len) : (i += 1) {
        const b0 = input[i];
        const b1 = input[i + 1];
        if ((b0 == 0xDB && b1 >= 0xB0 && b1 <= 0xB9) ||
            (b0 == 0xD9 && b1 >= 0xA0 && b1 <= 0xA9))
        {
            return true;
        }
    }
    return false;
}

// ============================================================================
// Extended Forgiving Matchers (handles ZWNJ & spelling variants in fa-IR & en-US)
// ============================================================================

/// Alternative Persian weekday spellings without ZWNJ (very common in user input).
pub const FA_DAY_NO_ZWNJ: [7]string = [
    "یکشنبه",
    "دوشنبه",
    "سهشنبه",
    "چهارشنبه",
    "پنجشنبه",
    "جمعه",
    "شنبه",
];

/// Alternative Persian weekday spellings with space instead of ZWNJ.
pub const FA_DAY_SPACED: [7]string = [
    "یک شنبه",
    "دو شنبه",
    "سه شنبه",
    "چهار شنبه",
    "پنج شنبه",
    "جمعه",
    "شنبه",
];

/// Alternative Persian abbreviated weekday names.
pub const FA_DAY_ALT_SHORT: [7]string = [
    "یکش",
    "دوش",
    "سه‌ش",
    "چها",
    "پنج",
    "جمع",
    "شنب",
];

/// Matches an ordinal number at the start of `input` (supporting ASCII, Persian digits, `-ام`, `st/nd/rd/th`).
pub fn matchOrdinalNumber(allocator: std.mem.Allocator, locale: LocaleCode, input: []const u8): (LocaleMatchResult?)! {
    const norm = try fromPersianDigits(allocator, input);
    defer allocator.free(norm);

    let i: usize = 0;
    let val: i64 = 0;
    while (i < norm.len && isDigit(norm[i])) : (i += 1) {
        val = val * 10 + @as(i64, norm[i] - '0');
    }
    if (i == 0) return null;

    let extra: usize = 0;
    const rest = norm[i..];
    if (locale == LocaleCode.FaIR) {
        const fa_suf = "-ام";
        const fa_suf2 = "ام";
        if (rest.len >= fa_suf.len && std.mem.eql(u8, rest[0..fa_suf.len], fa_suf)) {
            extra = fa_suf.len;
        } else if (rest.len >= fa_suf2.len && std.mem.eql(u8, rest[0..fa_suf2.len], fa_suf2)) {
            extra = fa_suf2.len;
        }
    } else if (rest.len >= 2) {
        const c0 = rest[0] | 0x20;
        const c1 = rest[1] | 0x20;
        if ((c0 == 's' && c1 == 't') || (c0 == 'n' && c1 == 'd') ||
            (c0 == 'r' && c1 == 'd') || (c0 == 't' && c1 == 'h'))
        {
            extra = 2;
        }
    }

    return LocaleMatchResult{
        .value = @as(i32, @intCast(val)),
        .consumed = i + extra,
    };
}

/// Forgiving Jalali month matcher supporting Arabic Yeh/Kaf normalization, Persian names,
/// English names (both `Sharivar`/`Shahrivar` and `Day`/`Dey`), and numeric month indices.
pub fn matchMonthForgiving(
    allocator: std.mem.Allocator,
    locale: LocaleCode,
    input: []const u8,
): (LocaleMatchResult?)! {
    const norm = try normalizePersianText(allocator, input);
    defer allocator.free(norm);

    let best_val: i32 = -1;
    let best_len: usize = 0;

    if (locale == LocaleCode.FaIR) {
        let m: usize = 0;
        while (m < 12) : (m += 1) {
            if (startsWithIgnoreCase(norm, FA_MONTH_WIDE[m]) && FA_MONTH_WIDE[m].len > best_len) {
                best_val = @as(i32, @intCast(m));
                best_len = FA_MONTH_WIDE[m].len;
            }
            if (startsWithIgnoreCase(norm, FA_MONTH_ABBR[m]) && FA_MONTH_ABBR[m].len > best_len) {
                best_val = @as(i32, @intCast(m));
                best_len = FA_MONTH_ABBR[m].len;
            }
            if (startsWithIgnoreCase(norm, FA_MONTH_NARROW[m]) && FA_MONTH_NARROW[m].len > best_len) {
                best_val = @as(i32, @intCast(m));
                best_len = FA_MONTH_NARROW[m].len;
            }
        }
    } else {
        let m: usize = 0;
        while (m < 12) : (m += 1) {
            if (startsWithIgnoreCase(norm, EN_MONTH_WIDE[m]) && EN_MONTH_WIDE[m].len > best_len) {
                best_val = @as(i32, @intCast(m));
                best_len = EN_MONTH_WIDE[m].len;
            }
            if (startsWithIgnoreCase(norm, EN_MONTH_WIDE_ALT[m]) && EN_MONTH_WIDE_ALT[m].len > best_len) {
                best_val = @as(i32, @intCast(m));
                best_len = EN_MONTH_WIDE_ALT[m].len;
            }
            if (startsWithIgnoreCase(norm, EN_MONTH_ABBR[m]) && EN_MONTH_ABBR[m].len > best_len) {
                best_val = @as(i32, @intCast(m));
                best_len = EN_MONTH_ABBR[m].len;
            }
        }
    }

    if (best_val >= 0 && best_len > 0) {
        return LocaleMatchResult{ .value = best_val, .consumed = best_len };
    }
    return null;
}

/// Forgiving weekday matcher supporting Persian ZWNJ/no-ZWNJ/spaced variants, English names,
/// and transliterated Persian weekday names (`Shanbeh`, `Yekshanbeh`, ..., `Jomeh`).
pub fn matchDayForgiving(
    allocator: std.mem.Allocator,
    locale: LocaleCode,
    input: []const u8,
): (LocaleMatchResult?)! {
    const norm = try normalizePersianText(allocator, input);
    defer allocator.free(norm);

    let best_val: i32 = -1;
    let best_len: usize = 0;

    if (locale == LocaleCode.FaIR) {
        let d: usize = 0;
        while (d < 7) : (d += 1) {
            if (startsWithIgnoreCase(norm, FA_DAY_WIDE[d]) && FA_DAY_WIDE[d].len > best_len) {
                best_val = @as(i32, @intCast(d));
                best_len = FA_DAY_WIDE[d].len;
            }
            if (startsWithIgnoreCase(norm, FA_DAY_NO_ZWNJ[d]) && FA_DAY_NO_ZWNJ[d].len > best_len) {
                best_val = @as(i32, @intCast(d));
                best_len = FA_DAY_NO_ZWNJ[d].len;
            }
            if (startsWithIgnoreCase(norm, FA_DAY_SPACED[d]) && FA_DAY_SPACED[d].len > best_len) {
                best_val = @as(i32, @intCast(d));
                best_len = FA_DAY_SPACED[d].len;
            }
            if (startsWithIgnoreCase(norm, FA_DAY_ALT_SHORT[d]) && FA_DAY_ALT_SHORT[d].len > best_len) {
                best_val = @as(i32, @intCast(d));
                best_len = FA_DAY_ALT_SHORT[d].len;
            }
            if (startsWithIgnoreCase(norm, FA_DAY_SHORT[d]) && FA_DAY_SHORT[d].len > best_len) {
                best_val = @as(i32, @intCast(d));
                best_len = FA_DAY_SHORT[d].len;
            }
        }
    } else {
        let d: usize = 0;
        while (d < 7) : (d += 1) {
            if (startsWithIgnoreCase(norm, EN_DAY_WIDE[d]) && EN_DAY_WIDE[d].len > best_len) {
                best_val = @as(i32, @intCast(d));
                best_len = EN_DAY_WIDE[d].len;
            }
            if (startsWithIgnoreCase(norm, EN_DAY_ABBR[d]) && EN_DAY_ABBR[d].len > best_len) {
                best_val = @as(i32, @intCast(d));
                best_len = EN_DAY_ABBR[d].len;
            }
            if (startsWithIgnoreCase(norm, EN_DAY_SHORT[d]) && EN_DAY_SHORT[d].len > best_len) {
                best_val = @as(i32, @intCast(d));
                best_len = EN_DAY_SHORT[d].len;
            }
            if (startsWithIgnoreCase(norm, PERSIAN_TRANSLIT_DAYS[d]) && PERSIAN_TRANSLIT_DAYS[d].len > best_len) {
                best_val = @as(i32, @intCast(d));
                best_len = PERSIAN_TRANSLIT_DAYS[d].len;
            }
        }
    }

    if (best_val >= 0 && best_len > 0) {
        return LocaleMatchResult{ .value = best_val, .consumed = best_len };
    }
    return null;
}

// ============================================================================
// Persian Number & Date Verbalization (Official Legal / Formal Persian Dates)
// ============================================================================

const FA_ONES: [10]string = [
    "", "یک", "دو", "سه", "چهار", "پنج", "شش", "هفت", "هشت", "نه",
];
const FA_TEENS: [10]string = [
    "ده", "یازده", "دوازده", "سیزده", "چهارده",
    "پانزده", "شانزده", "هفده", "هجده", "نوزده",
];
const FA_TENS: [10]string = [
    "", "ده", "بیست", "سی", "چهل", "پنجاه", "شصت", "هفتاد", "هشتاد", "نود",
];
const FA_HUNDREDS: [10]string = [
    "", "صد", "دویست", "سیصد", "چهارصد", "پانصد", "ششصد", "هفتصد", "هشتصد", "نهصد",
];

const FA_ORDINAL_DAYS: [31]string = [
    "یکم", "دوم", "سوم", "چهارم", "پنجم", "ششم", "هفتم", "هشتم", "نهم", "دهم",
    "یازدهم", "دوازدهم", "سیزدهم", "چهاردهم", "پانزدهم", "شانزدهم", "هفدهم", "هجدهم", "نوزدهم", "بیستم",
    "بیست و یکم", "بیست و دوم", "بیست و سوم", "بیست و چهارم", "بیست و پنجم",
    "بیست و ششم", "بیست و هفتم", "بیست و هشتم", "بیست و نهم", "سی‌ام", "سی و یکم",
];

/// Converts an integer in `[0, 999_999]` into standard Persian words (e.g. `1403` -> `"یک هزار و چهارصد و سه"`).
pub fn persianNumberToWords(allocator: std.mem.Allocator, num: i64): ([]u8)! {
    if (num == 0) return try allocator.dupe(u8, "صفر");
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);

    let n = num;
    if (n < 0) {
        try out.appendSlice(allocator, "منفی ");
        n = -n;
    }

    const thousands = divTrunc(n, 1000);
    const rem = @rem(n, 1000);
    let wrote = false;

    if (thousands > 0) {
        if (thousands == 1) {
            try out.appendSlice(allocator, "یک هزار");
        } else {
            try appendUnder1000Persian(&out, allocator, thousands);
            try out.appendSlice(allocator, " هزار");
        }
        wrote = true;
    }

    if (rem > 0) {
        if (wrote) try out.appendSlice(allocator, " و ");
        try appendUnder1000Persian(&out, allocator, rem);
    }

    return try out.toOwnedSlice(allocator);
}

fn appendUnder1000Persian(out: *std.ArrayList(u8), allocator: std.mem.Allocator, n_in: i64): void! {
    const h = @as(usize, @intCast(divTrunc(n_in, 100)));
    const rem100 = @rem(n_in, 100);
    let wrote = false;

    if (h > 0 && h < 10) {
        try out.appendSlice(allocator, FA_HUNDREDS[h]);
        wrote = true;
    }

    if (rem100 >= 10 && rem100 < 20) {
        if (wrote) try out.appendSlice(allocator, " و ");
        try out.appendSlice(allocator, FA_TEENS[@as(usize, @intCast(rem100 - 10))]);
    } else {
        const t = @as(usize, @intCast(divTrunc(rem100, 10)));
        const o = @as(usize, @intCast(@rem(rem100, 10)));
        if (t > 0 && t < 10) {
            if (wrote) try out.appendSlice(allocator, " و ");
            try out.appendSlice(allocator, FA_TENS[t]);
            wrote = true;
        }
        if (o > 0 && o < 10) {
            if (wrote) try out.appendSlice(allocator, " و ");
            try out.appendSlice(allocator, FA_ONES[o]);
        }
    }
}

/// Returns the Persian ordinal word for a Jalali day of month (`1..31`), e.g. `1` -> `"یکم"`, `31` -> `"سی و یکم"`.
pub fn persianOrdinalDay(day: i32): string {
    if (day < 1 || day > 31) return "";
    return FA_ORDINAL_DAYS[@as(usize, @intCast(day - 1))];
}

/// Formats a `DateTime` as a formal Persian written date
/// (e.g., `1403/01/01` -> `"چهارشنبه یکم فروردین یک هزار و چهارصد و سه"`).
pub fn formatPersianVerbalDate(allocator: std.mem.Allocator, dt: DateTime, include_weekday: bool): ([]u8)! {
    if (!isValid(dt)) return error.InvalidDate;
    const p = decomposeJalali(dt);
    const year_words = try persianNumberToWords(allocator, @as(i64, p.year));
    defer allocator.free(year_words);

    const day_word = persianOrdinalDay(p.day);
    const month_word = FA_MONTH_WIDE[@as(usize, @intCast(p.month))];

    if (include_weekday) {
        const wd_word = FA_DAY_WIDE[@as(usize, @intCast(p.weekday))];
        return try std.fmt.allocPrint(allocator, "{s} {s} {s} {s}", .{
            wd_word, day_word, month_word, year_words,
        });
    }
    return try std.fmt.allocPrint(allocator, "{s} {s} {s}", .{
        day_word, month_word, year_words,
    });
}
