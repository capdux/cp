// Built-in Iranian (Asia/Tehran), regional Middle East, and global timezone utilities for Jalali dates.
// Includes exact historical Iran Daylight Saving Time (DST) rules (1370..1401 SH; abolished 1401/06/30).

const std = @import("std");
import {
    DateTime,
    LocaleCode,
    DateFnsError,
    millisecondsInMinute,
    isValid,
    invalidDate,
    fromJalaliWithOffset,
    fromEpochMsWithOffset,
    decomposeJalali,
    j2d,
    jdnAndTimeToEpochMs,
    transpose,
} from "./core.cp";
import {
    FormatOptions,
    format,
} from "./format.cp";

// ============================================================================
// Built-in Timezone Definitions
// ============================================================================

/// Named timezone identifiers commonly paired with Jalali calendar applications.
pub enum NamedTimeZone {
    UTC,
    AsiaTehran,     // Iran Standard Time UTC+03:30 (historical DST UTC+04:30)
    AsiaKabul,      // Afghanistan Time UTC+04:30 (also uses Solar Hijri calendar)
    AsiaDushanbe,   // Tajikistan Time UTC+05:00
    AsiaDubai,      // Gulf Standard Time UTC+04:00
    AsiaBaghdad,    // Arabia Standard Time UTC+03:00
    AsiaIstanbul,   // Turkey Time UTC+03:00
    EuropeLondon,   // GMT UTC+00:00
    EuropeBerlin,   // CET UTC+01:00
    AmericaNewYork, // EST UTC-05:00
    AmericaLosAngeles, // PST UTC-08:00
    AsiaTokyo,      // JST UTC+09:00
}

/// Metadata descriptor for a timezone.
pub struct TimeZoneInfo {
    pub id: NamedTimeZone = NamedTimeZone.UTC,
    pub iana_name: string = "UTC",
    pub standard_offset_min: i32 = 0,
    pub standard_abbr: string = "UTC",
    pub dst_offset_min: i32 = 0,
    pub dst_abbr: string = "UTC",
    pub has_historical_dst: bool = false,
}

/// Standard offset of Iran Standard Time (IRST): UTC+03:30 (+210 minutes).
pub const IRAN_STD_OFFSET_MIN: i32 = 210;

/// Daylight Saving offset of Iran Daylight Time (IRDT): UTC+04:30 (+270 minutes).
pub const IRAN_DST_OFFSET_MIN: i32 = 270;

/// Standard offset of Afghanistan Time (AFT): UTC+04:30 (+270 minutes).
pub const AFGHANISTAN_OFFSET_MIN: i32 = 270;

/// Returns static metadata for a `NamedTimeZone`.
pub fn getTimeZoneInfo(tz: NamedTimeZone): TimeZoneInfo {
    return switch (tz) {
        NamedTimeZone.UTC => TimeZoneInfo{
            .id = NamedTimeZone.UTC,
            .iana_name = "UTC",
            .standard_offset_min = 0,
            .standard_abbr = "UTC",
            .dst_offset_min = 0,
            .dst_abbr = "UTC",
            .has_historical_dst = false,
        },
        NamedTimeZone.AsiaTehran => TimeZoneInfo{
            .id = NamedTimeZone.AsiaTehran,
            .iana_name = "Asia/Tehran",
            .standard_offset_min = 210,
            .standard_abbr = "IRST",
            .dst_offset_min = 270,
            .dst_abbr = "IRDT",
            .has_historical_dst = true,
        },
        NamedTimeZone.AsiaKabul => TimeZoneInfo{
            .id = NamedTimeZone.AsiaKabul,
            .iana_name = "Asia/Kabul",
            .standard_offset_min = 270,
            .standard_abbr = "AFT",
            .dst_offset_min = 270,
            .dst_abbr = "AFT",
            .has_historical_dst = false,
        },
        NamedTimeZone.AsiaDushanbe => TimeZoneInfo{
            .id = NamedTimeZone.AsiaDushanbe,
            .iana_name = "Asia/Dushanbe",
            .standard_offset_min = 300,
            .standard_abbr = "TJT",
            .dst_offset_min = 300,
            .dst_abbr = "TJT",
            .has_historical_dst = false,
        },
        NamedTimeZone.AsiaDubai => TimeZoneInfo{
            .id = NamedTimeZone.AsiaDubai,
            .iana_name = "Asia/Dubai",
            .standard_offset_min = 240,
            .standard_abbr = "GST",
            .dst_offset_min = 240,
            .dst_abbr = "GST",
            .has_historical_dst = false,
        },
        NamedTimeZone.AsiaBaghdad => TimeZoneInfo{
            .id = NamedTimeZone.AsiaBaghdad,
            .iana_name = "Asia/Baghdad",
            .standard_offset_min = 180,
            .standard_abbr = "AST",
            .dst_offset_min = 180,
            .dst_abbr = "AST",
            .has_historical_dst = false,
        },
        NamedTimeZone.AsiaIstanbul => TimeZoneInfo{
            .id = NamedTimeZone.AsiaIstanbul,
            .iana_name = "Europe/Istanbul",
            .standard_offset_min = 180,
            .standard_abbr = "TRT",
            .dst_offset_min = 180,
            .dst_abbr = "TRT",
            .has_historical_dst = false,
        },
        NamedTimeZone.EuropeLondon => TimeZoneInfo{
            .id = NamedTimeZone.EuropeLondon,
            .iana_name = "Europe/London",
            .standard_offset_min = 0,
            .standard_abbr = "GMT",
            .dst_offset_min = 60,
            .dst_abbr = "BST",
            .has_historical_dst = true,
        },
        NamedTimeZone.EuropeBerlin => TimeZoneInfo{
            .id = NamedTimeZone.EuropeBerlin,
            .iana_name = "Europe/Berlin",
            .standard_offset_min = 60,
            .standard_abbr = "CET",
            .dst_offset_min = 120,
            .dst_abbr = "CEST",
            .has_historical_dst = true,
        },
        NamedTimeZone.AmericaNewYork => TimeZoneInfo{
            .id = NamedTimeZone.AmericaNewYork,
            .iana_name = "America/New_York",
            .standard_offset_min = -300,
            .standard_abbr = "EST",
            .dst_offset_min = -240,
            .dst_abbr = "EDT",
            .has_historical_dst = true,
        },
        NamedTimeZone.AmericaLosAngeles => TimeZoneInfo{
            .id = NamedTimeZone.AmericaLosAngeles,
            .iana_name = "America/Los_Angeles",
            .standard_offset_min = -480,
            .standard_abbr = "PST",
            .dst_offset_min = -420,
            .dst_abbr = "PDT",
            .has_historical_dst = true,
        },
        NamedTimeZone.AsiaTokyo => TimeZoneInfo{
            .id = NamedTimeZone.AsiaTokyo,
            .iana_name = "Asia/Tokyo",
            .standard_offset_min = 540,
            .standard_abbr = "JST",
            .dst_offset_min = 540,
            .dst_abbr = "JST",
            .has_historical_dst = false,
        },
    };
}

/// Resolves an IANA timezone name string (e.g. `"Asia/Tehran"`, `"UTC"`) to a `NamedTimeZone`.
pub fn parseTimeZoneName(name: []const u8): NamedTimeZone? {
    if (std.mem.eql(u8, name, "UTC") || std.mem.eql(u8, name, "Etc/UTC") || std.mem.eql(u8, name, "GMT")) {
        return NamedTimeZone.UTC;
    }
    if (std.mem.eql(u8, name, "Asia/Tehran") || std.mem.eql(u8, name, "Iran")) {
        return NamedTimeZone.AsiaTehran;
    }
    if (std.mem.eql(u8, name, "Asia/Kabul")) return NamedTimeZone.AsiaKabul;
    if (std.mem.eql(u8, name, "Asia/Dushanbe")) return NamedTimeZone.AsiaDushanbe;
    if (std.mem.eql(u8, name, "Asia/Dubai")) return NamedTimeZone.AsiaDubai;
    if (std.mem.eql(u8, name, "Asia/Baghdad")) return NamedTimeZone.AsiaBaghdad;
    if (std.mem.eql(u8, name, "Europe/Istanbul") || std.mem.eql(u8, name, "Asia/Istanbul")) {
        return NamedTimeZone.AsiaIstanbul;
    }
    if (std.mem.eql(u8, name, "Europe/London")) return NamedTimeZone.EuropeLondon;
    if (std.mem.eql(u8, name, "Europe/Berlin")) return NamedTimeZone.EuropeBerlin;
    if (std.mem.eql(u8, name, "America/New_York")) return NamedTimeZone.AmericaNewYork;
    if (std.mem.eql(u8, name, "America/Los_Angeles")) return NamedTimeZone.AmericaLosAngeles;
    if (std.mem.eql(u8, name, "Asia/Tokyo")) return NamedTimeZone.AsiaTokyo;
    return null;
}

// ============================================================================
// Historical Iran Daylight Saving Time (DST) Engine (Asia/Tehran)
// ============================================================================
// Historical Iran DST law:
// - 1370..1384 SH (1991..2005): DST active from Farvardin 1 (or 2) 00:00 to Shahrivar 30 24:00
// - 1385..1386 SH (2006..2007): DST suspended by cabinet decree
// - 1387..1401 SH (2008..2022): DST active from Farvardin 2 00:00 IRST to Shahrivar 30 24:00 IRDT
// - 1402 SH onwards (2023+): DST permanently abolished by Iranian Parliament (fixed UTC+03:30)

/// Returns `true` if `Asia/Tehran` observed Daylight Saving Time (IRDT, UTC+04:30) at instant `dt`.
pub fn isIranDstActive(dt: DateTime): bool {
    if (!isValid(dt)) return false;
    // Project instant onto IRST (UTC+03:30) to check Jalali calendar date
    const irst_dt = fromEpochMsWithOffset(dt.epoch_ms, IRAN_STD_OFFSET_MIN);
    const p = decomposeJalali(irst_dt);

    // DST permanently abolished starting 1402 SH (March 2023)
    if (p.year >= 1402) return false;
    // No DST before 1370 SH
    if (p.year < 1370) return false;
    // DST suspended in 1385 and 1386 SH
    if (p.year == 1385 || p.year == 1386) return false;

    // 1370..1384 & 1387..1401: active from Farvardin 2 00:00 IRST through Shahrivar 30 23:00 IRST
    // (0-based month: 0 = Farvardin .. 5 = Shahrivar)
    if (p.month == 0) {
        return p.day >= 2;
    }
    if (p.month >= 1 && p.month <= 4) {
        return true;
    }
    if (p.month == 5) {
        if (p.day < 30) return true;
        if (p.day == 30) return p.hours < 23;
        return false;
    }
    return false;
}

/// Returns the effective UTC offset in minutes for `Asia/Tehran` at instant `dt` (`+210` IRST or `+270` IRDT).
pub fn getIranOffsetMinutes(dt: DateTime): i32 {
    if (!isValid(dt)) return IRAN_STD_OFFSET_MIN;
    return if (isIranDstActive(dt)) IRAN_DST_OFFSET_MIN else IRAN_STD_OFFSET_MIN;
}

/// Returns the effective UTC offset in minutes for `tz` at instant `dt`.
pub fn getTimeZoneOffsetMinutes(dt: DateTime, tz: NamedTimeZone): i32 {
    if (tz == NamedTimeZone.AsiaTehran) {
        return getIranOffsetMinutes(dt);
    }
    return getTimeZoneInfo(tz).standard_offset_min;
}

/// Projects a UTC instant `dt` into the wall-clock timezone `tz` (preserving the exact underlying UTC epoch_ms).
pub fn toZonedTime(dt: DateTime, tz: NamedTimeZone): DateTime {
    if (!isValid(dt)) return invalidDate();
    const off = getTimeZoneOffsetMinutes(dt, tz);
    return fromEpochMsWithOffset(dt.epoch_ms, off);
}

/// Converts a Jalali wall-clock date/time in timezone `tz` into a UTC `DateTime` instant.
pub fn fromJalaliInTimeZone(
    year: i32,
    month_0based: i32,
    day: i32,
    hours: i32,
    minutes: i32,
    seconds: i32,
    milliseconds: i32,
    tz: NamedTimeZone,
): DateTime {
    const info = getTimeZoneInfo(tz);
    // First pass using standard offset
    const approx = fromJalaliWithOffset(
        year,
        month_0based,
        day,
        hours,
        minutes,
        seconds,
        milliseconds,
        info.standard_offset_min,
    );
    if (tz != NamedTimeZone.AsiaTehran) return approx;
    const actual_off = getIranOffsetMinutes(approx);
    if (actual_off == info.standard_offset_min) return approx;
    return fromJalaliWithOffset(
        year,
        month_0based,
        day,
        hours,
        minutes,
        seconds,
        milliseconds,
        actual_off,
    );
}

/// Formats `dt` in the specified `NamedTimeZone` using UTS #35 `format_str` and `options`.
pub fn formatInTimeZone(
    allocator: std.mem.Allocator,
    dt: DateTime,
    tz: NamedTimeZone,
    format_str: []const u8,
    options: FormatOptions?,
): ([]u8)! {
    if (!isValid(dt)) return error.InvalidDate;
    const zoned = toZonedTime(dt, tz);
    return try format(allocator, zoned, format_str, options);
}
