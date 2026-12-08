// Solar Hijri (Jalali) fixed cultural & national calendar observances and holiday-aware working day math.

const std = @import("std");
import {
    DateTime,
    Interval,
    LocaleCode,
    DateFnsError,
    isValid,
    invalidDate,
    toDate,
    fromJalaliYMD,
    decomposeJalali,
    jalaaliMonthLength,
    absI64,
} from "./core.cp";
import {
    getYear,
    getMonth,
    getDate,
    getDay,
} from "./getters.cp";
import {
    addDays,
} from "./arithmetic.cp";
import {
    startOfDay,
    previousTuesday,
} from "./boundaries.cp";
import {
    differenceInCalendarDays,
} from "./differences.cp";
import {
    isSameDay,
    isIranianWeekend,
    isIranianExtendedWeekend,
} from "./predicates.cp";

// ============================================================================
// Solar Hijri Observance / Holiday Types & Table
// ============================================================================

/// Category of a Solar Hijri calendar observance.
pub enum ObservanceCategory {
    NationalHoliday,
    CulturalFestival,
    SeasonalMilestone,
    Custom,
}

/// A fixed Solar Hijri (Jalali) calendar observance or holiday.
pub struct SolarHijriObservance {
    pub month: i32 = 1, // 1..12 (1 = Farvardin .. 12 = Esfand)
    pub day: i32 = 1,   // 1..31
    pub title_fa: string = "",
    pub title_en: string = "",
    pub is_public_holiday: bool = false,
    pub category: ObservanceCategory = ObservanceCategory.CulturalFestival,
}

/// Canonical table of fixed Solar Hijri (Jalali) cultural and official observances.
pub const SOLAR_HIJRI_OBSERVANCES: [18]SolarHijriObservance = [
    SolarHijriObservance{
        .month = 1, .day = 1,
        .title_fa = "جشن نوروز (آغاز سال نو)",
        .title_en = "Nowruz (Persian New Year)",
        .is_public_holiday = true,
        .category = ObservanceCategory.NationalHoliday,
    },
    SolarHijriObservance{
        .month = 1, .day = 2,
        .title_fa = "عید نوروز (روز دوم)",
        .title_en = "Nowruz Holiday (Day 2)",
        .is_public_holiday = true,
        .category = ObservanceCategory.NationalHoliday,
    },
    SolarHijriObservance{
        .month = 1, .day = 3,
        .title_fa = "عید نوروز (روز سوم)",
        .title_en = "Nowruz Holiday (Day 3)",
        .is_public_holiday = true,
        .category = ObservanceCategory.NationalHoliday,
    },
    SolarHijriObservance{
        .month = 1, .day = 4,
        .title_fa = "عید نوروز (روز چهارم)",
        .title_en = "Nowruz Holiday (Day 4)",
        .is_public_holiday = true,
        .category = ObservanceCategory.NationalHoliday,
    },
    SolarHijriObservance{
        .month = 1, .day = 12,
        .title_fa = "روز جمهوری اسلامی ایران",
        .title_en = "Islamic Republic Day",
        .is_public_holiday = true,
        .category = ObservanceCategory.NationalHoliday,
    },
    SolarHijriObservance{
        .month = 1, .day = 13,
        .title_fa = "جشن سیزده‌بدر (روز طبیعت)",
        .title_en = "Sizdah Bedar (Nature Day)",
        .is_public_holiday = true,
        .category = ObservanceCategory.NationalHoliday,
    },
    SolarHijriObservance{
        .month = 1, .day = 19,
        .title_fa = "جشن فروردینگان",
        .title_en = "Farvardinegan",
        .is_public_holiday = false,
        .category = ObservanceCategory.CulturalFestival,
    },
    SolarHijriObservance{
        .month = 2, .day = 3,
        .title_fa = "جشن اردیبهشتگان",
        .title_en = "Ordibeheshtegan",
        .is_public_holiday = false,
        .category = ObservanceCategory.CulturalFestival,
    },
    SolarHijriObservance{
        .month = 3, .day = 6,
        .title_fa = "جشن خردادگان",
        .title_en = "Khordadegan",
        .is_public_holiday = false,
        .category = ObservanceCategory.CulturalFestival,
    },
    SolarHijriObservance{
        .month = 3, .day = 14,
        .title_fa = "رحلت امام خمینی",
        .title_en = "Anniversary of Imam Khomeini",
        .is_public_holiday = true,
        .category = ObservanceCategory.NationalHoliday,
    },
    SolarHijriObservance{
        .month = 3, .day = 15,
        .title_fa = "قیام ۱۵ خرداد",
        .title_en = "15 Khordad Uprising",
        .is_public_holiday = true,
        .category = ObservanceCategory.NationalHoliday,
    },
    SolarHijriObservance{
        .month = 4, .day = 13,
        .title_fa = "جشن تیرگان",
        .title_en = "Tirgan",
        .is_public_holiday = false,
        .category = ObservanceCategory.CulturalFestival,
    },
    SolarHijriObservance{
        .month = 7, .day = 16,
        .title_fa = "جشن مهرگان",
        .title_en = "Mehregan",
        .is_public_holiday = false,
        .category = ObservanceCategory.CulturalFestival,
    },
    SolarHijriObservance{
        .month = 9, .day = 30,
        .title_fa = "شب یلدا (شب چله)",
        .title_en = "Yalda Night (Winter Solstice)",
        .is_public_holiday = false,
        .category = ObservanceCategory.SeasonalMilestone,
    },
    SolarHijriObservance{
        .month = 11, .day = 10,
        .title_fa = "جشن سده",
        .title_en = "Sadeh Festival",
        .is_public_holiday = false,
        .category = ObservanceCategory.CulturalFestival,
    },
    SolarHijriObservance{
        .month = 11, .day = 22,
        .title_fa = "پیروزی انقلاب اسلامی",
        .title_en = "Victory of the Revolution",
        .is_public_holiday = true,
        .category = ObservanceCategory.NationalHoliday,
    },
    SolarHijriObservance{
        .month = 12, .day = 5,
        .title_fa = "جشن سپندارمذگان",
        .title_en = "Sepandarmazgan",
        .is_public_holiday = false,
        .category = ObservanceCategory.CulturalFestival,
    },
    SolarHijriObservance{
        .month = 12, .day = 29,
        .title_fa = "روز ملی شدن صنعت نفت",
        .title_en = "Oil Nationalization Day",
        .is_public_holiday = true,
        .category = ObservanceCategory.NationalHoliday,
    },
];

// ============================================================================
// Observance Queries & Special Movable Solar Events
// ============================================================================

/// Returns the first matching `SolarHijriObservance` for `dt`, or `null` if none matches.
pub fn findObservance(dt: DateTime): SolarHijriObservance? {
    if (!isValid(dt)) return null;
    const p = decomposeJalali(dt);
    const m1 = p.month + 1;
    let i: usize = 0;
    while (i < SOLAR_HIJRI_OBSERVANCES.len) : (i += 1) {
        const obs = SOLAR_HIJRI_OBSERVANCES[i];
        if (obs.month == m1 && obs.day == p.day) {
            return obs;
        }
    }
    return null;
}

/// Returns `true` if `dt` is a fixed Solar Hijri public holiday (excluding weekly Friday).
pub fn isSolarHijriPublicHoliday(dt: DateTime): bool {
    if (obs := findObservance(dt)) {
        return obs.is_public_holiday;
    }
    return false;
}

/// Returns `true` if `dt` is either a Friday or a fixed Solar Hijri public holiday.
pub fn isIranianNonWorkingDay(dt: DateTime): bool {
    if (!isValid(dt)) return false;
    return isIranianWeekend(dt) || isSolarHijriPublicHoliday(dt);
}

/// Returns the date of Chaharshanbe Suri (eve of the last Wednesday of Esfand, i.e. the last Tuesday of Esfand)
/// for Jalali year `jy`.
pub fn chaharshanbeSuriDate(jy: i32): DateTime {
    const last_esfand = fromJalaliYMD(jy, 12, jalaaliMonthLength(jy, 12));
    // If last day of Esfand is Wednesday (3), eve is Tuesday (last_esfand - 1).
    // In general, last Tuesday strictly before or on the last Wednesday of the year:
    const wd = getDay(last_esfand) ?? 0;
    // Find last Wednesday of Esfand
    let offset_to_wed: i64 = @as(i64, wd - 3);
    if (offset_to_wed < 0) offset_to_wed += 7;
    const last_wed = addDays(last_esfand, -offset_to_wed);
    // Chaharshanbe Suri is celebrated on Tuesday evening before the last Wednesday
    return addDays(last_wed, -1);
}

/// Returns the date of Yalda Night (Azar 30, longest night of the year) for Jalali year `jy`.
pub fn yaldaNightDate(jy: i32): DateTime {
    return fromJalaliYMD(jy, 9, 30);
}

/// Returns all fixed observances occurring in Jalali month `jm_1based` (`1..12`).
pub fn getObservancesInMonth(
    allocator: std.mem.Allocator,
    jm_1based: i32,
): ([]SolarHijriObservance)! {
    let out = std.ArrayList(SolarHijriObservance).empty;
    errdefer out.deinit(allocator);

    let i: usize = 0;
    while (i < SOLAR_HIJRI_OBSERVANCES.len) : (i += 1) {
        if (SOLAR_HIJRI_OBSERVANCES[i].month == jm_1based) {
            try out.append(allocator, SOLAR_HIJRI_OBSERVANCES[i]);
        }
    }
    return try out.toOwnedSlice(allocator);
}

/// Returns the title of `obs` in the requested `locale`.
pub fn observanceTitle(obs: SolarHijriObservance, locale: LocaleCode): string {
    return switch (locale) {
        LocaleCode.FaIR => obs.title_fa,
        LocaleCode.EnUS => obs.title_en,
    };
}

// ============================================================================
// Holiday-Aware Iranian Working Day Arithmetic
// ============================================================================

/// Checks if `dt` is present in an optional slice of extra custom holiday dates.
fn isInExtraHolidays(dt: DateTime, extra_holidays: []const DateTime): bool {
    let i: usize = 0;
    while (i < extra_holidays.len) : (i += 1) {
        if (isSameDay(dt, extra_holidays[i])) return true;
    }
    return false;
}

/// Adds `amount` Iranian working days (skipping Fridays, fixed Solar Hijri public holidays,
/// and any caller-supplied `extra_holidays`) to `dt`.
pub fn addWorkingDaysExcludingHolidays(
    dt: DateTime,
    amount: i64,
    include_thursday_off: bool,
    extra_holidays: []const DateTime,
): DateTime {
    if (!isValid(dt)) return invalidDate();
    if (amount == 0) return toDate(dt);

    const sign: i64 = if (amount < 0) -1 else 1;
    let remaining = absI64(amount);
    let cursor = toDate(dt);

    while (remaining > 0) {
        cursor = addDays(cursor, sign);
        if (!isValid(cursor)) return invalidDate();
        const is_wknd = if (include_thursday_off) isIranianExtendedWeekend(cursor) else isIranianWeekend(cursor);
        if (!is_wknd && !isSolarHijriPublicHoliday(cursor) && !isInExtraHolidays(cursor, extra_holidays)) {
            remaining -= 1;
        }
    }
    return cursor;
}

/// Counts Iranian working days in `[iv.start, iv.end]` (inclusive), excluding weekends,
/// fixed Solar Hijri public holidays, and any `extra_holidays`.
pub fn countWorkingDaysInInterval(
    iv: Interval,
    include_thursday_off: bool,
    extra_holidays: []const DateTime,
): i64? {
    if (!isValid(iv.start) || !isValid(iv.end)) return null;
    const lo = if (iv.start.epoch_ms <= iv.end.epoch_ms) startOfDay(iv.start) else startOfDay(iv.end);
    const hi = if (iv.start.epoch_ms <= iv.end.epoch_ms) startOfDay(iv.end) else startOfDay(iv.start);

    let count: i64 = 0;
    let cursor = lo;
    while (cursor.epoch_ms <= hi.epoch_ms) {
        const is_wknd = if (include_thursday_off) isIranianExtendedWeekend(cursor) else isIranianWeekend(cursor);
        if (!is_wknd && !isSolarHijriPublicHoliday(cursor) && !isInExtraHolidays(cursor, extra_holidays)) {
            count += 1;
        }
        cursor = addDays(cursor, 1);
        if (!isValid(cursor)) break;
    }
    return count;
}
