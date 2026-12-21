// Tri-calendar bridge: Solar Hijri (Jalali) <-> Gregorian <-> Lunar Hijri (Qamari, Tabular Islamic).
// Enables Iranian/Persian calendar applications to display and convert all three calendars
// natively via exact Julian Day Number (JDN) arithmetic.

const std = @import("std");
import {
    DateTime,
    LocaleCode,
    JalaaliParts,
    GregorianParts,
    DateFnsError,
    isValid,
    invalidDate,
    fromEpochMsWithOffset,
    epochMsToJdn,
    jdnAndTimeToEpochMs,
    j2d,
    d2j,
    g2d,
    d2g,
    divFloor,
    divTrunc,
    modFloor,
    appendZeroPadded,
} from "./core.cp";
import {
    toPersianDigits,
} from "./locale.cp";

// ============================================================================
// Lunar Hijri (Qamari) Constants & Types
// ============================================================================

/// Julian Day Number of the Lunar Hijri epoch (1 Muharram 1 AH = July 16, 622 CE Julian).
pub const HIJRI_EPOCH_JDN: i64 = 1_948_440;

/// Lunar Hijri (Qamari) date components (1-based month `hm: 1..12`, 1-based day `hd: 1..30`).
pub struct HijriParts {
    pub hy: i32 = 1,
    pub hm: i32 = 1,
    pub hd: i32 = 1,
    pub valid: bool = true,
}

/// Complete tri-calendar view of a single calendar day (Jalali + Gregorian + Lunar Hijri).
pub struct TriCalendarDate {
    pub jalali: JalaaliParts = JalaaliParts{},
    pub gregorian: GregorianParts = GregorianParts{},
    pub hijri: HijriParts = HijriParts{},
    pub jdn: i64 = 0,
}

/// Persian names of the 12 Lunar Hijri (Qamari) months.
pub const HIJRI_MONTHS_FA: [12]string = [
    "محرم",
    "صفر",
    "ربیع‌الاول",
    "ربیع‌الثانی",
    "جمادی‌الاول",
    "جمادی‌الثانی",
    "رجب",
    "شعبان",
    "رمضان",
    "شوال",
    "ذیقعده",
    "ذیحجه",
];

/// English transliterated names of the 12 Lunar Hijri (Qamari) months.
pub const HIJRI_MONTHS_EN: [12]string = [
    "Muharram",
    "Safar",
    "Rabi' al-Awwal",
    "Rabi' al-Thani",
    "Jumada al-Ula",
    "Jumada al-Akhirah",
    "Rajab",
    "Sha'ban",
    "Ramadan",
    "Shawwal",
    "Dhu al-Qi'dah",
    "Dhu al-Hijjah",
];

// ============================================================================
// Tabular Lunar Hijri (Civil / Kuwaiti Algorithm) JDN Arithmetic
// ============================================================================

/// Returns `true` if Lunar Hijri year `hy` is a leap year in the standard 30-year tabular cycle
/// (years 2, 5, 7, 10, 13, 16, 18, 21, 24, 26, 29 of each 30-year cycle have 355 days).
pub fn isLeapHijriYear(hy: i32): bool {
    const r = modFloor(11 * @as(i64, hy) + 14, 30);
    return r < 11;
}

/// Returns the number of days in Lunar Hijri month `hm` (`1..12`) of year `hy`.
/// Odd months have 30 days; even months have 29 days, except month 12 (Dhu al-Hijjah) which has 30 in leap years.
pub fn hijriMonthLength(hy: i32, hm: i32): i32 {
    if (hm < 1 || hm > 12) return 0;
    if (hm == 12) {
        return if (isLeapHijriYear(hy)) 30 else 29;
    }
    return if (@rem(hm, 2) == 1) 30 else 29;
}

/// Returns the total days in Lunar Hijri year `hy` (`355` in leap years, `354` in common years).
pub fn hijriYearLength(hy: i32): i32 {
    return if (isLeapHijriYear(hy)) 355 else 354;
}

/// Returns `true` if `(hy, hm, hd)` is a valid Lunar Hijri date.
pub fn isValidHijriDate(hy: i32, hm: i32, hd: i32): bool {
    if (hy < 1 || hm < 1 || hm > 12) return false;
    return hd >= 1 && hd <= hijriMonthLength(hy, hm);
}

/// Converts a Lunar Hijri date `(hy, hm, hd)` (1-based `hm`, `hd`) to Julian Day Number.
pub fn h2d(hy: i32, hm: i32, hd: i32): i64 {
    const y = @as(i64, hy);
    const m = @as(i64, hm);
    const d = @as(i64, hd);
    return d +
        divFloor(295 * (m - 1) + 5, 10) +
        (y - 1) * 354 +
        divFloor(3 + 11 * y, 30) +
        HIJRI_EPOCH_JDN - 1;
}

/// Converts a Julian Day Number to a Lunar Hijri `(hy, hm, hd)` date.
pub fn d2h(jdn: i64): HijriParts {
    const days = jdn - HIJRI_EPOCH_JDN;
    let hy = divFloor(30 * days + 10_646, 10_631);
    const start_of_year = h2d(@as(i32, @intCast(hy)), 1, 1);
    if (jdn < start_of_year) {
        hy -= 1;
    }
    const y32 = @as(i32, @intCast(hy));
    let hm: i32 = 1;
    while (hm < 12) : (hm += 1) {
        const next_m_start = h2d(y32, hm + 1, 1);
        if (jdn < next_m_start) break;
    }
    const hd = @as(i32, @intCast(jdn - h2d(y32, hm, 1) + 1));
    return HijriParts{
        .hy = y32,
        .hm = hm,
        .hd = hd,
        .valid = true,
    };
}

// ============================================================================
// Tri-Calendar Conversions (Jalali <-> Gregorian <-> Hijri)
// ============================================================================

/// Converts a Jalali date `(jy, jm, jd)` (1-based) to Lunar Hijri `(hy, hm, hd)`.
pub fn jalaliToHijri(jy: i32, jm: i32, jd: i32): HijriParts {
    return d2h(j2d(jy, jm, jd));
}

/// Converts a Lunar Hijri date `(hy, hm, hd)` (1-based) to Jalali `(jy, jm, jd)`.
pub fn hijriToJalali(hy: i32, hm: i32, hd: i32): JalaaliParts {
    return d2j(h2d(hy, hm, hd));
}

/// Converts a Gregorian date `(gy, gm, gd)` (1-based) to Lunar Hijri `(hy, hm, hd)`.
pub fn gregorianToHijri(gy: i32, gm: i32, gd: i32): HijriParts {
    return d2h(g2d(gy, gm, gd));
}

/// Converts a Lunar Hijri date `(hy, hm, hd)` (1-based) to Gregorian `(gy, gm, gd)`.
pub fn hijriToGregorian(hy: i32, hm: i32, hd: i32): GregorianParts {
    return d2g(h2d(hy, hm, hd));
}

/// Converts a `DateTime` to its Lunar Hijri `(hy, hm, hd)` representation.
pub fn toHijri(dt: DateTime): HijriParts {
    if (!isValid(dt)) return HijriParts{ .valid = false };
    const jdn = epochMsToJdn(dt.epoch_ms, dt.tz_offset_min);
    return d2h(jdn);
}

/// Creates a UTC midnight `DateTime` from a Lunar Hijri `(hy, hm, hd)` date.
pub fn fromHijri(hy: i32, hm: i32, hd: i32): DateTime {
    const jdn = h2d(hy, hm, hd);
    return fromEpochMsWithOffset(jdnAndTimeToEpochMs(jdn, 0, 0, 0, 0, 0), 0);
}

/// Returns the complete `TriCalendarDate` (Jalali + Gregorian + Lunar Hijri + JDN) for `dt`.
pub fn toTriCalendarDate(dt: DateTime): TriCalendarDate? {
    if (!isValid(dt)) return null;
    const jdn = epochMsToJdn(dt.epoch_ms, dt.tz_offset_min);
    return TriCalendarDate{
        .jalali = d2j(jdn),
        .gregorian = d2g(jdn),
        .hijri = d2h(jdn),
        .jdn = jdn,
    };
}

/// Returns the localized name of Lunar Hijri month `hm_1based` (`1..12`).
pub fn hijriMonthName(hm_1based: i32, locale: LocaleCode): string {
    if (hm_1based < 1 || hm_1based > 12) return "";
    const idx = @as(usize, @intCast(hm_1based - 1));
    return switch (locale) {
        LocaleCode.FaIR => HIJRI_MONTHS_FA[idx],
        LocaleCode.EnUS => HIJRI_MONTHS_EN[idx],
    };
}

/// Formats a Lunar Hijri date in human-readable form (e.g. `"10 رمضان 1445"` or `"10 Ramadan 1445"`).
pub fn formatHijriDate(
    allocator: std.mem.Allocator,
    dt: DateTime,
    locale: LocaleCode,
    persian_digits: bool,
): ([]u8)! {
    if (!isValid(dt)) return error.InvalidDate;
    const h = toHijri(dt);
    const mname = hijriMonthName(h.hm, locale);
    const raw = try std.fmt.allocPrint(allocator, "{d} {s} {d}", .{ h.hd, mname, h.hy });
    if (persian_digits) {
        defer { unsafe { allocator.free(raw); } }
        return try toPersianDigits(allocator, raw);
    }
    return raw;
}
