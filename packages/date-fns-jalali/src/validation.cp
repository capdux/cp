// Comprehensive Jalali date/time validation, sanitization, and flexible multi-format parser.

const std = @import("std");
import { isDigit, isSpace } from "cap:ascii";
import {
    DateTime,
    Interval,
    LocaleCode,
    JalaaliParts,
    DateFnsError,
    MIN_JALALI_YEAR,
    MAX_JALALI_YEAR,
    isValid,
    invalidDate,
    fromJalaliWithOffset,
    isValidJalaaliDate,
    jalaaliMonthLength,
    decomposeJalali,
    minI32,
    maxI32,
    trimAsciiSpace,
} from "./core.cp";
import {
    fromPersianDigits,
} from "./locale.cp";
import {
    parseISO,
    parseJalaliString,
} from "./parse.cp";
import {
    fromJalaliCompactInt,
    parseRFC2822,
} from "./serializers.cp";

// ============================================================================
// Structured Validation Diagnostics
// ============================================================================

/// Specific reason why a Jalali date/time/interval validation failed.
pub enum ValidationErrorCode {
    None,
    InvalidDate,
    YearOutOfRange,
    MonthOutOfRange,
    DayOutOfRange,
    DayExceedsMonthLength,
    NonLeapEsfand30,
    HourOutOfRange,
    MinuteOutOfRange,
    SecondOutOfRange,
    MillisecondOutOfRange,
    ReversedInterval,
    BeforeMinBound,
    AfterMaxBound,
}

/// Structured validation result with error code and human-readable diagnostic messages (EN & FA).
pub struct ValidationResult {
    pub ok: bool = true,
    pub code: ValidationErrorCode = ValidationErrorCode.None,
    pub message_en: string = "",
    pub message_fa: string = "",
}

fn validOk(): ValidationResult {
    return ValidationResult{ .ok = true, .code = ValidationErrorCode.None };
}

fn validErr(code: ValidationErrorCode, en: string, fa: string): ValidationResult {
    return ValidationResult{
        .ok = false,
        .code = code,
        .message_en = en,
        .message_fa = fa,
    };
}

/// Validates Jalali `(year, month_1based, day)` with detailed diagnostic reason (including Esfand 30 leap check).
pub fn validateJalaliDate(jy: i32, jm_1based: i32, jd: i32): ValidationResult {
    if (jy < MIN_JALALI_YEAR || jy > MAX_JALALI_YEAR) {
        return validErr(
            ValidationErrorCode.YearOutOfRange,
            "Jalali year is outside supported range",
            "سال شمسی خارج از محدوده مجاز است",
        );
    }
    if (jm_1based < 1 || jm_1based > 12) {
        return validErr(
            ValidationErrorCode.MonthOutOfRange,
            "Jalali month must be between 1 and 12",
            "ماه شمسی باید بین ۱ تا ۱۲ باشد",
        );
    }
    if (jd < 1 || jd > 31) {
        return validErr(
            ValidationErrorCode.DayOutOfRange,
            "Day of month must be between 1 and 31",
            "روز ماه باید بین ۱ تا ۳۱ باشد",
        );
    }
    const max_len = jalaaliMonthLength(jy, jm_1based);
    if (jd > max_len) {
        if (jm_1based == 12 && jd == 30) {
            return validErr(
                ValidationErrorCode.NonLeapEsfand30,
                "Esfand has only 29 days in a non-leap Jalali year",
                "اسفند در سال غیرکبیسه ۲۹ روز دارد",
            );
        }
        return validErr(
            ValidationErrorCode.DayExceedsMonthLength,
            "Day exceeds the length of the Jalali month",
            "شماره روز از تعداد روزهای این ماه بیشتر است",
        );
    }
    return validOk();
}

/// Validates full Jalali date and time components (`jm_1based: 1..12`).
pub fn validateJalaliDateTime(
    jy: i32,
    jm_1based: i32,
    jd: i32,
    hours: i32,
    minutes: i32,
    seconds: i32,
    milliseconds: i32,
): ValidationResult {
    const d_res = validateJalaliDate(jy, jm_1based, jd);
    if (!d_res.ok) return d_res;

    if (hours < 0 || hours > 23) {
        return validErr(
            ValidationErrorCode.HourOutOfRange,
            "Hours must be between 0 and 23",
            "ساعت باید بین ۰ تا ۲۳ باشد",
        );
    }
    if (minutes < 0 || minutes > 59) {
        return validErr(
            ValidationErrorCode.MinuteOutOfRange,
            "Minutes must be between 0 and 59",
            "دقیقه باید بین ۰ تا ۵۹ باشد",
        );
    }
    if (seconds < 0 || seconds > 59) {
        return validErr(
            ValidationErrorCode.SecondOutOfRange,
            "Seconds must be between 0 and 59",
            "ثانیه باید بین ۰ تا ۵۹ باشد",
        );
    }
    if (milliseconds < 0 || milliseconds > 999) {
        return validErr(
            ValidationErrorCode.MillisecondOutOfRange,
            "Milliseconds must be between 0 and 999",
            "میلی‌ثانیه باید بین ۰ تا ۹۹۹ باشد",
        );
    }
    return validOk();
}

/// Validates that an `Interval` has valid endpoints and `start <= end`.
pub fn validateDateRange(iv: Interval): ValidationResult {
    if (!isValid(iv.start) || !isValid(iv.end)) {
        return validErr(
            ValidationErrorCode.InvalidDate,
            "Interval contains an invalid date",
            "بازه زمانی شامل تاریخ نامعتبر است",
        );
    }
    if (iv.start.epoch_ms > iv.end.epoch_ms) {
        return validErr(
            ValidationErrorCode.ReversedInterval,
            "Interval start date is after end date",
            "تاریخ شروع از تاریخ پایان بزرگ‌تر است",
        );
    }
    return validOk();
}

/// Validates that `dt` is valid and falls within optional `[min_bound, max_bound]` inclusive bounds.
pub fn validateDateBounds(dt: DateTime, min_bound: DateTime?, max_bound: DateTime?): ValidationResult {
    if (!isValid(dt)) {
        return validErr(
            ValidationErrorCode.InvalidDate,
            "Date is invalid",
            "تاریخ نامعتبر است",
        );
    }
    if (lo := min_bound) {
        if (isValid(lo) && dt.epoch_ms < lo.epoch_ms) {
            return validErr(
                ValidationErrorCode.BeforeMinBound,
                "Date is earlier than minimum allowed date",
                "تاریخ از حداقل مجاز کمتر است",
            );
        }
    }
    if (hi := max_bound) {
        if (isValid(hi) && dt.epoch_ms > hi.epoch_ms) {
            return validErr(
                ValidationErrorCode.AfterMaxBound,
                "Date is later than maximum allowed date",
                "تاریخ از حداکثر مجاز بیشتر است",
            );
        }
    }
    return validOk();
}

// ============================================================================
// Component Clamping & Flexible Multi-Format Parser
// ============================================================================

/// Clamps arbitrary `(jy, jm_1based, jd)` components into a valid `JalaaliParts` date.
pub fn clampJalaliComponents(jy: i32, jm_1based: i32, jd: i32): JalaaliParts {
    const cy = maxI32(MIN_JALALI_YEAR, minI32(MAX_JALALI_YEAR, jy));
    const cm = maxI32(1, minI32(12, jm_1based));
    const max_d = jalaaliMonthLength(cy, cm);
    const cd = maxI32(1, minI32(max_d, jd));
    return JalaaliParts{ .jy = cy, .jm = cm, .jd = cd, .valid = true };
}

/// Flexible parser that accepts multiple common Jalali & wire date formats automatically:
/// - Jalali slash/dash/dot: `"1403/01/01"`, `"1403-01-01"`, `"1403.01.01"`, `"۱۴۰۳/۰۱/۰۱ 14:30:00"`
/// - Compact 8-digit Jalali integer string: `"14030101"`
/// - Gregorian ISO 8601 (years >= 1700): `"2024-03-20T00:00:00Z"`
/// - RFC 2822 / RFC 7231: `"Wed, 20 Mar 2024 00:00:00 GMT"`
pub fn parseFlexibleJalaliDate(allocator: std.mem.Allocator, input: []const u8): DateTime! {
    const norm = try fromPersianDigits(allocator, trimAsciiSpace(input));
    defer { unsafe { allocator.free(norm); } }

    if (norm.len == 0) return invalidDate();

    // 1. Compact 8-digit Jalali integer: YYYYMMDD (year < 1700)
    if (norm.len == 8) {
        let all_digits = true;
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if (!isDigit(norm[i])) {
                all_digits = false;
                break;
            }
        }
        if (all_digits) {
            let val: i64 = 0;
            let k: usize = 0;
            while (k < 8) : (k += 1) {
                val = val * 10 + @as(i64, norm[k] - '0');
            }
            if (@divTrunc(val, 10_000) < 1700) {
                return fromJalaliCompactInt(val);
            }
        }
    }

    // 2. Replace '.' date separators with '/' for Jalali dot-delimited dates (e.g. 1403.01.01)
    let dot_count: usize = 0;
    let d_i: usize = 0;
    while (d_i < norm.len && d_i < 10) : (d_i += 1) {
        if (norm[d_i] == '.') dot_count += 1;
    }
    if (dot_count == 2) {
        let slash_buf = try unsafe { allocator.dupe(u8, norm) };
        defer { unsafe { allocator.free(slash_buf); } }
        let j: usize = 0;
        while (j < slash_buf.len && j < 10) : (j += 1) {
            if (slash_buf[j] == '.') slash_buf[j] = '/';
        }
        const res = try parseJalaliString(allocator, slash_buf);
        if (isValid(res)) return res;
    }

    // 3. Try Jalali slash/dash date when leading year < 1700
    if (norm.len >= 8 && isDigit(norm[0])) {
        let yr: i32 = 0;
        let p: usize = 0;
        while (p < norm.len && p < 4 && isDigit(norm[p])) : (p += 1) {
            yr = yr * 10 + @as(i32, norm[p] - '0');
        }
        if (p == 4 && yr < 1700) {
            const j_res = try parseJalaliString(allocator, norm);
            if (isValid(j_res)) return j_res;
        }
    }

    // 4. Try Gregorian ISO 8601
    const iso = parseISO(norm);
    if (isValid(iso)) return iso;

    // 5. Try RFC 2822 / RFC 7231
    const rfc = parseRFC2822(norm);
    if (isValid(rfc)) return rfc;

    return invalidDate();
}
