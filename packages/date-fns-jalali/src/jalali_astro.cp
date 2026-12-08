// Astronomical Solar Hijri utilities: Birashk 2820-year grand cycle leap verification,
// vernal equinox estimator, solar zodiac (Borj) mapping, and season progress helpers.

const std = @import("std");
import {
    DateTime,
    LocaleCode,
    DateFnsError,
    isValid,
    fromEpochMs,
    decomposeJalali,
    isLeapJalaaliYear,
    jalaliDayOfYear,
    jalaliYearLength,
    modFloor,
    divFloor,
} from "./core.cp";
import {
    toJulianDate,
    fromJulianDate,
} from "./chrono_table.cp";

// ============================================================================
// Birashk 2820-Year Grand Cycle Leap Algorithm (for cross-checking 33-year arithmetic)
// ============================================================================

/// Returns `true` if Jalali year `jy` is a leap year under Ahmad Birashk's 2820-year grand cycle
/// (which contains 683 leap years, mean year = 365.24219858 days).
pub fn isLeapBirashkYear(jy: i32): bool {
    const epbase: i64 = @as(i64, jy) - (if (jy >= 0) @as(i64, 474) else @as(i64, 473));
    const epyear: i64 = 474 + modFloor(epbase, 2820);
    return modFloor((epyear + 38) * 682, 2816) < 682;
}

/// Position of `jy` inside the 2820-year Birashk grand cycle (`0..2819`).
pub fn birashkCyclePosition(jy: i32): i32 {
    const epbase: i64 = @as(i64, jy) - (if (jy >= 0) @as(i64, 474) else @as(i64, 473));
    return @as(i32, @intCast(modFloor(epbase, 2820)));
}

/// Comparison result between the 33-year arithmetic rule (used by `date-fns-jalali`)
/// and the 2820-year Birashk grand cycle over `[start_jy, end_jy]`.
pub struct LeapComparisonSummary {
    pub start_year: i32 = 0,
    pub end_year: i32 = 0,
    pub total_years: i32 = 0,
    pub arithmetic_leaps: i32 = 0,
    pub birashk_leaps: i32 = 0,
    pub disagreements: i32 = 0,
}

/// Compares `isLeapJalaaliYear` (33-year arithmetic) against `isLeapBirashkYear` (2820-year cycle)
/// across the inclusive range `[start_jy, end_jy]`.
pub fn compareLeapAlgorithms(start_jy: i32, end_jy: i32): LeapComparisonSummary {
    if (start_jy > end_jy) {
        return LeapComparisonSummary{ .start_year = start_jy, .end_year = end_jy };
    }
    let res = LeapComparisonSummary{
        .start_year = start_jy,
        .end_year = end_jy,
        .total_years = end_jy - start_jy + 1,
    };
    let y = start_jy;
    while (y <= end_jy) : (y += 1) {
        const a = isLeapJalaaliYear(y);
        const b = isLeapBirashkYear(y);
        if (a) res.arithmetic_leaps += 1;
        if (b) res.birashk_leaps += 1;
        if (a != b) res.disagreements += 1;
    }
    return res;
}

// ============================================================================
// Vernal Equinox Estimator (Meeus Polynomial Approximation, +/- 1 minute for 1000..3000 CE)
// ============================================================================

/// Estimates the UTC `DateTime` of the March Vernal Equinox for Gregorian year `gy`
/// using Jean Meeus's Astronomical Algorithms (Chapter 27) polynomial formula.
pub fn estimateVernalEquinoxUTC(gy: i32): DateTime {
    const y: f64 = (@as(f64, @floatFromInt(gy)) - 2000.0) / 1000.0;
    const y2 = y * y;
    const y3 = y2 * y;
    const y4 = y3 * y;

    // Mean Julian Ephemeris Day of the March Equinox (Meeus Table 27.B)
    const jde0: f64 = 2451623.80984 +
        365242.37404 * y +
        0.05169 * y2 -
        0.00411 * y3 -
        0.00057 * y4;

    return fromJulianDate(jde0);
}

/// Estimates the UTC `DateTime` of the Nowruz astronomical equinox (Tahvil-e Sal) for Jalali year `jy`.
pub fn estimateTahvilSalUTC(jy: i32): DateTime {
    return estimateVernalEquinoxUTC(jy + 621);
}

// ============================================================================
// Solar Zodiac (Borj / برج) & Year Progress Utilities
// ============================================================================

/// The 12 Solar Zodiac signs (Borj) aligned 1-to-1 with the 12 Jalali months.
pub enum SolarBorj {
    Hamal = 0,   // Aries      (Farvardin)
    Sawr = 1,    // Taurus     (Ordibehesht)
    Jawza = 2,   // Gemini     (Khordad)
    Saratan = 3, // Cancer     (Tir)
    Asad = 4,    // Leo        (Mordad)
    Sonbola = 5, // Virgo      (Shahrivar)
    Mizan = 6,   // Libra      (Mehr)
    Aqrab = 7,   // Scorpio    (Aban)
    Qaws = 8,    // Sagittarius(Azar)
    Jadi = 9,    // Capricorn  (Dey)
    Dalw = 10,   // Aquarius   (Bahman)
    Hut = 11,    // Pisces     (Esfand)
}

const BORJ_FA: [12]string = [
    "حمل (بره)", "ثور (گاو)", "جوزا (دوپیکر)", "سرطان (خرچنگ)",
    "اسد (شیر)", "سنبله (خوشه)", "میزان (ترازو)", "عقرب (کژدم)",
    "قوس (کمان)", "جدی (بزغاله)", "دلو (آبریز)", "حوت (ماهی)",
];

const BORJ_EN: [12]string = [
    "Aries", "Taurus", "Gemini", "Cancer",
    "Leo", "Virgo", "Libra", "Scorpio",
    "Sagittarius", "Capricorn", "Aquarius", "Pisces",
];

/// Returns the `SolarBorj` (zodiac sign) corresponding to the Jalali month of `dt`.
pub fn borjOfDate(dt: DateTime): SolarBorj? {
    if (!isValid(dt)) return null;
    const p = decomposeJalali(dt);
    return switch (p.month) {
        0 => SolarBorj.Hamal,
        1 => SolarBorj.Sawr,
        2 => SolarBorj.Jawza,
        3 => SolarBorj.Saratan,
        4 => SolarBorj.Asad,
        5 => SolarBorj.Sonbola,
        6 => SolarBorj.Mizan,
        7 => SolarBorj.Aqrab,
        8 => SolarBorj.Qaws,
        9 => SolarBorj.Jadi,
        10 => SolarBorj.Dalw,
        else => SolarBorj.Hut,
    };
}

/// Returns the localized name of a `SolarBorj` in `fa-IR` or `en-US`.
pub fn borjName(borj: SolarBorj, locale: LocaleCode): string {
    const idx = @as(usize, @intCast(@intFromEnum(borj)));
    return switch (locale) {
        LocaleCode.FaIR => BORJ_FA[idx],
        LocaleCode.EnUS => BORJ_EN[idx],
    };
}

/// Returns the fractional progress through the Jalali year in `[0.0, 1.0]`
/// (Farvardin 1 -> `0.0`, last day of Esfand -> `~1.0`).
pub fn jalaliYearProgress(dt: DateTime): f64? {
    if (!isValid(dt)) return null;
    const p = decomposeJalali(dt);
    const doy = jalaliDayOfYear(p.month + 1, p.day);
    const total = jalaliYearLength(p.year);
    return @as(f64, @floatFromInt(doy - 1)) / @as(f64, @floatFromInt(total));
}
