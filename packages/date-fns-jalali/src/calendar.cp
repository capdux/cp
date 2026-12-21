// Jalali calendar grid, Nowruz/season utilities, 33-year leap cycle analyzer, age calculator,
// Iranian fiscal year helpers, and terminal calendar renderer.

const std = @import("std");
import {
    DateTime,
    Interval,
    LocaleCode,
    JalaaliParts,
    GregorianParts,
    FullJalaliParts,
    DateFnsError,
    isValid,
    invalidDate,
    fromJalali,
    fromJalaliYMD,
    fromGregorianYMD,
    decomposeJalali,
    decomposeGregorian,
    j2d,
    d2j,
    g2d,
    d2g,
    toJalaali,
    toGregorian,
    isLeapJalaaliYear,
    jalaaliMonthLength,
    jalaliYearLength,
    jalaliDayOfYear,
    jdnToWeekday,
    epochMsToJdn,
    modFloor,
    divFloor,
    appendZeroPadded,
} from "./core.cp";
import {
    getYear,
    getMonth,
    getDate,
    getDay,
    getQuarter,
    getWeek,
} from "./getters.cp";
import {
    addDays,
    addYears,
} from "./arithmetic.cp";
import {
    startOfDay,
    startOfMonth,
    endOfMonth,
    startOfYear,
    endOfYear,
    startOfQuarter,
    endOfQuarter,
} from "./boundaries.cp";
import {
    differenceInCalendarDays,
    differenceInYears,
    differenceInMonths,
} from "./differences.cp";
import {
    isSameDay,
    isWeekend,
    isIranianWeekend,
} from "./predicates.cp";
import {
    LocaleWidth,
    localizeMonth,
    localizeDay,
    toPersianDigits,
} from "./locale.cp";

// ============================================================================
// Persian Seasons & Nowruz Utilities
// ============================================================================

/// The four Persian seasons (exact 1-to-1 alignment with Jalali calendar quarters).
pub enum JalaliSeason {
    Bahar = 0,    // Spring: Farvardin, Ordibehesht, Khordad (months 1..3, 93 days)
    Tabestan = 1, // Summer: Tir, Mordad, Shahrivar (months 4..6, 93 days)
    Paeez = 2,    // Autumn: Mehr, Aban, Azar (months 7..9, 90 days)
    Zemestan = 3, // Winter: Dey, Bahman, Esfand (months 10..12, 89 or 90 days)
}

/// Returns the `DateTime` of Nowruz (Farvardin 1, 00:00:00 UTC) for Jalali year `jy`.
pub fn nowruzDate(jy: i32): DateTime {
    return fromJalaliYMD(jy, 1, 1);
}

/// Returns the Gregorian `(gy, gm, gd)` date of Nowruz for Jalali year `jy`.
pub fn nowruzGregorian(jy: i32): GregorianParts {
    return toGregorian(jy, 1, 1);
}

/// Returns `true` if `dt` falls on Nowruz (Farvardin 1).
pub fn isNowruz(dt: DateTime): bool {
    if (!isValid(dt)) return false;
    const p = decomposeJalali(dt);
    return p.month == 0 && p.day == 1;
}

/// Returns `true` if `dt` falls during the official Nowruz holiday period (Farvardin 1..13, ending Sizdah Bedar).
pub fn isNowruzPeriod(dt: DateTime): bool {
    if (!isValid(dt)) return false;
    const p = decomposeJalali(dt);
    return p.month == 0 && p.day >= 1 && p.day <= 13;
}

/// Returns the number of calendar days from `dt` until the next Nowruz (`0` if `dt` is already Nowruz).
pub fn daysUntilNowruz(dt: DateTime): i64? {
    if (!isValid(dt)) return null;
    const p = decomposeJalali(dt);
    if (p.month == 0 && p.day == 1) return 0;
    const next_nowruz = nowruzDate(p.year + 1);
    return differenceInCalendarDays(next_nowruz, dt);
}

/// Returns the `JalaliSeason` for the given `DateTime`, or `null` if invalid.
pub fn seasonOfDate(dt: DateTime): JalaliSeason? {
    const q = getQuarter(dt) ?? return null;
    return switch (q) {
        1 => JalaliSeason.Bahar,
        2 => JalaliSeason.Tabestan,
        3 => JalaliSeason.Paeez,
        else => JalaliSeason.Zemestan,
    };
}

/// Returns the localized name of a `JalaliSeason` in `fa-IR` or `en-US`.
pub fn seasonName(season: JalaliSeason, locale: LocaleCode): string {
    return switch (locale) {
        LocaleCode.FaIR => switch (season) {
            JalaliSeason.Bahar => "بهار",
            JalaliSeason.Tabestan => "تابستان",
            JalaliSeason.Paeez => "پاییز",
            JalaliSeason.Zemestan => "زمستان",
        },
        LocaleCode.EnUS => switch (season) {
            JalaliSeason.Bahar => "Spring (Bahar)",
            JalaliSeason.Tabestan => "Summer (Tabestan)",
            JalaliSeason.Paeez => "Autumn (Paeez)",
            JalaliSeason.Zemestan => "Winter (Zemestan)",
        },
    };
}

/// Returns the inclusive `[start, end]` `Interval` for `season` in Jalali year `jy`.
pub fn seasonBounds(jy: i32, season: JalaliSeason): Interval {
    const start_month_1based: i32 = switch (season) {
        JalaliSeason.Bahar => 1,
        JalaliSeason.Tabestan => 4,
        JalaliSeason.Paeez => 7,
        JalaliSeason.Zemestan => 10,
    };
    const end_month_1based = start_month_1based + 2;
    const last_day = jalaaliMonthLength(jy, end_month_1based);
    return Interval{
        .start = fromJalali(jy, start_month_1based - 1, 1, 0, 0, 0, 0),
        .end = fromJalali(jy, end_month_1based - 1, last_day, 23, 59, 59, 999),
    };
}

/// Returns the number of days in `season` of Jalali year `jy` (93, 93, 90, or 89/90).
pub fn seasonLength(jy: i32, season: JalaliSeason): i32 {
    return switch (season) {
        JalaliSeason.Bahar, JalaliSeason.Tabestan => 93,
        JalaliSeason.Paeez => 90,
        JalaliSeason.Zemestan => if (isLeapJalaaliYear(jy)) 90 else 89,
    };
}

// ============================================================================
// Iranian Fiscal Year & Half-Year (Nimsal) Utilities
// ============================================================================

/// Returns the Iranian fiscal year number (identical to the Jalali year, starting Farvardin 1).
pub fn getFiscalYear(dt: DateTime): i32? {
    return getYear(dt);
}

/// Returns the Jalali half-year (`Nimsal`: `1` = Farvardin..Shahrivar [186 days], `2` = Mehr..Esfand [179/180 days]).
pub fn getNimsal(dt: DateTime): i32? {
    const m = getMonth(dt) ?? return null;
    return if (m < 6) 1 else 2;
}

/// Returns the inclusive `Interval` for a Jalali half-year (`nimsal`: `1` or `2`) of year `jy`.
pub fn nimsalBounds(jy: i32, nimsal: i32): Interval {
    if (nimsal <= 1) {
        return Interval{
            .start = fromJalali(jy, 0, 1, 0, 0, 0, 0),
            .end = fromJalali(jy, 5, 31, 23, 59, 59, 999),
        };
    }
    const last_day = jalaaliMonthLength(jy, 12);
    return Interval{
        .start = fromJalali(jy, 6, 1, 0, 0, 0, 0),
        .end = fromJalali(jy, 11, last_day, 23, 59, 59, 999),
    };
}

// ============================================================================
// 33-Year Arithmetic Leap Cycle Analyzer
// ============================================================================

/// Detailed leap-year status within the 33-year Solar Hijri cycle.
pub struct JalaliLeapInfo {
    pub year: i32 = 0,
    pub is_leap: bool = false,
    pub days_in_year: i32 = 365,
    pub esfand_days: i32 = 29,
    pub cycle_position: i32 = 0, // 0..32
    pub prev_leap_year: i32 = 0,
    pub next_leap_year: i32 = 0,
}

/// Returns detailed leap-year cycle metadata for Jalali year `jy`.
pub fn analyzeJalaliLeapYear(jy: i32): JalaliLeapInfo {
    const leap = isLeapJalaaliYear(jy);
    let prev = jy - 1;
    while (!isLeapJalaaliYear(prev) && jy - prev < 10) : (prev -= 1) {}
    let next = jy + 1;
    while (!isLeapJalaaliYear(next) && next - jy < 10) : (next += 1) {}

    return JalaliLeapInfo{
        .year = jy,
        .is_leap = leap,
        .days_in_year = if (leap) 366 else 365,
        .esfand_days = if (leap) 30 else 29,
        .cycle_position = @as(i32, @intCast(modFloor(@as(i64, jy), 33))),
        .prev_leap_year = prev,
        .next_leap_year = next,
    };
}

/// Counts how many Jalali leap years fall inclusively in `[start_jy, end_jy]`.
pub fn countLeapYearsInRange(start_jy: i32, end_jy: i32): i32 {
    if (start_jy > end_jy) return 0;
    let count: i32 = 0;
    let y = start_jy;
    while (y <= end_jy) : (y += 1) {
        if (isLeapJalaaliYear(y)) count += 1;
    }
    return count;
}

// ============================================================================
// Jalali Age Calculator
// ============================================================================

/// Exact Jalali calendar age breakdown.
pub struct JalaliAge {
    pub years: i32 = 0,
    pub months: i32 = 0,
    pub days: i32 = 0,
    pub total_days: i64 = 0,
    pub next_birthday: DateTime = DateTime{},
    pub days_until_next_birthday: i64 = 0,
    pub is_birthday_today: bool = false,
}

/// Calculates exact Jalali calendar age between `birth_date` and `reference_date`.
/// Correctly handles birthdays on Esfand 30 in non-leap years (clamped to Esfand 29).
pub fn calculateJalaliAge(birth_date: DateTime, reference_date: DateTime): JalaliAge? {
    if (!isValid(birth_date) || !isValid(reference_date)) return null;
    if (birth_date.epoch_ms > reference_date.epoch_ms) return null;

    const bp = decomposeJalali(birth_date);
    const rp = decomposeJalali(reference_date);

    let years = rp.year - bp.year;
    let months = rp.month - bp.month;
    let days = rp.day - bp.day;

    if (days < 0) {
        months -= 1;
        const prev_month_1based = if (rp.month == 0) 12 else rp.month;
        const prev_year = if (rp.month == 0) rp.year - 1 else rp.year;
        days += jalaaliMonthLength(prev_year, prev_month_1based);
    }
    if (months < 0) {
        years -= 1;
        months += 12;
    }

    const total_days = differenceInCalendarDays(reference_date, birth_date) ?? 0;

    // Compute next Jalali birthday
    let bday_year = rp.year;
    let bday_day = bp.day;
    let max_d = jalaaliMonthLength(bday_year, bp.month + 1);
    if (bday_day > max_d) bday_day = max_d;
    let next_bday = fromJalaliYMD(bday_year, bp.month + 1, bday_day);

    const is_bday_today = isSameDay(next_bday, reference_date);
    if (!is_bday_today && next_bday.epoch_ms < startOfDay(reference_date).epoch_ms) {
        bday_year += 1;
        max_d = jalaaliMonthLength(bday_year, bp.month + 1);
        bday_day = if (bp.day > max_d) max_d else bp.day;
        next_bday = fromJalaliYMD(bday_year, bp.month + 1, bday_day);
    }

    const days_until = differenceInCalendarDays(next_bday, reference_date) ?? 0;

    return JalaliAge{
        .years = years,
        .months = months,
        .days = days,
        .total_days = total_days,
        .next_birthday = next_bday,
        .days_until_next_birthday = days_until,
        .is_birthday_today = is_bday_today,
    };
}

// ============================================================================
// Monthly Calendar Grid Generator (6x7 = 42 cells) & Year Summary
// ============================================================================

/// Single cell inside a 6x7 Jalali monthly calendar grid.
pub struct JalaliCalendarCell {
    pub date: DateTime = DateTime{},
    pub jy: i32 = 0,
    pub jm: i32 = 1, // 1..12
    pub jd: i32 = 1, // 1..31
    pub gy: i32 = 0,
    pub gm: i32 = 1,
    pub gd: i32 = 1,
    pub weekday: i32 = 0,
    pub in_current_month: bool = false,
    pub is_friday: bool = false,
    pub is_weekend: bool = false,
    pub is_today: bool = false,
}

/// Complete 6x7 Jalali monthly calendar grid (42 cells starting on `week_starts_on`, default Saturday = 6).
pub struct JalaliMonthGrid {
    pub year: i32 = 0,
    pub month: i32 = 1, // 1..12
    pub days_in_month: i32 = 30,
    pub week_starts_on: i32 = 6,
    pub cells: [42]JalaliCalendarCell = undefined,
}

/// Builds a 6x7 `JalaliMonthGrid` for Jalali `(jy, jm_1based)`.
pub fn buildJalaliMonthGrid(
    jy: i32,
    jm_1based: i32,
    week_starts_on: i32,
    today: DateTime?,
): JalaliMonthGrid {
    const first_jdn = j2d(jy, jm_1based, 1);
    const first_wd = jdnToWeekday(first_jdn);
    const leading = modFloor(@as(i64, first_wd - week_starts_on), 7);
    const grid_start_jdn = first_jdn - leading;
    const dim = jalaaliMonthLength(jy, jm_1based);

    let grid = JalaliMonthGrid{
        .year = jy,
        .month = jm_1based,
        .days_in_month = dim,
        .week_starts_on = week_starts_on,
        .cells = undefined,
    };

    let idx: usize = 0;
    while (idx < 42) : (idx += 1) {
        const jdn = grid_start_jdn + @as(i64, @intCast(idx));
        const jp = d2j(jdn);
        const gp = d2g(jdn);
        const dt = fromJalaliYMD(jp.jy, jp.jm, jp.jd);
        const wd = jdnToWeekday(jdn);
        const is_tod = if (t := today) isSameDay(dt, t) else false;

        grid.cells[idx] = JalaliCalendarCell{
            .date = dt,
            .jy = jp.jy,
            .jm = jp.jm,
            .jd = jp.jd,
            .gy = gp.gy,
            .gm = gp.gm,
            .gd = gp.gd,
            .weekday = wd,
            .in_current_month = (jp.jy == jy && jp.jm == jm_1based),
            .is_friday = (wd == 5),
            .is_weekend = (wd == 0 || wd == 6),
            .is_today = is_tod,
        };
    }

    return grid;
}

/// Summary metadata for a single Jalali month within a year.
pub struct JalaliMonthSummary {
    pub year: i32 = 0,
    pub month: i32 = 1, // 1..12
    pub days: i32 = 30,
    pub first_weekday: i32 = 0,
    pub start_gregorian: GregorianParts = GregorianParts{},
    pub end_gregorian: GregorianParts = GregorianParts{},
}

/// Full 12-month summary of a Jalali year.
pub struct JalaliYearSummary {
    pub year: i32 = 0,
    pub is_leap: bool = false,
    pub total_days: i32 = 365,
    pub months: [12]JalaliMonthSummary = undefined,
}

/// Builds a complete 12-month summary for Jalali year `jy`.
pub fn buildJalaliYearSummary(jy: i32): JalaliYearSummary {
    let summary = JalaliYearSummary{
        .year = jy,
        .is_leap = isLeapJalaaliYear(jy),
        .total_days = jalaliYearLength(jy),
        .months = undefined,
    };

    let m: i32 = 1;
    while (m <= 12) : (m += 1) {
        const d = jalaaliMonthLength(jy, m);
        const start_jdn = j2d(jy, m, 1);
        const end_jdn = j2d(jy, m, d);
        summary.months[@as(usize, @intCast(m - 1))] = JalaliMonthSummary{
            .year = jy,
            .month = m,
            .days = d,
            .first_weekday = jdnToWeekday(start_jdn),
            .start_gregorian = d2g(start_jdn),
            .end_gregorian = d2g(end_jdn),
        };
    }

    return summary;
}

/// Renders a clean text table for a Jalali month (e.g. for CLI/TUI display) in `fa-IR` or `en-US`.
pub fn renderJalaliMonthCalendar(
    allocator: std.mem.Allocator,
    jy: i32,
    jm_1based: i32,
    locale: LocaleCode,
): ([]u8)! {
    const week_start: i32 = if (locale == LocaleCode.FaIR) 6 else 0;
    const grid = buildJalaliMonthGrid(jy, jm_1based, week_start, null);

    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);

    const month_name = localizeMonth(locale, jm_1based - 1, LocaleWidth.Wide);
    try out.appendSlice(allocator, month_name);
    try out.append(allocator, ' ');
    try appendZeroPadded(&out, allocator, jy, 4);
    try out.append(allocator, '\n');

    if (locale == LocaleCode.FaIR) {
        try out.appendSlice(allocator, "ش  ی  د  س  چ  پ  ج\n");
    } else {
        try out.appendSlice(allocator, "Su Mo Tu We Th Fr Sa\n");
    }

    let row: usize = 0;
    while (row < 6) : (row += 1) {
        // Check if this entire row belongs to the next month
        let any_in_month = false;
        let col_chk: usize = 0;
        while (col_chk < 7) : (col_chk += 1) {
            if (grid.cells[row * 7 + col_chk].in_current_month) {
                any_in_month = true;
                break;
            }
        }
        if (row >= 4 && !any_in_month) break;

        let col: usize = 0;
        while (col < 7) : (col += 1) {
            const cell = grid.cells[row * 7 + col];
            if (col > 0) try out.append(allocator, ' ');
            if (cell.in_current_month) {
                if (cell.jd < 10) try out.append(allocator, ' ');
                try appendZeroPadded(&out, allocator, cell.jd, 1);
            } else {
                try out.appendSlice(allocator, "  ");
            }
        }
        try out.append(allocator, '\n');
    }

    return try out.toOwnedSlice(allocator);
}

// ============================================================================
// Batch Conversion Utilities
// ============================================================================

/// Batch-converts a slice of Gregorian dates into Jalali `(jy, jm, jd)` parts.
pub fn gregorianToJalaliBatch(
    allocator: std.mem.Allocator,
    gregorian_dates: []const GregorianParts,
): ([]JalaaliParts)! {
    let out = try unsafe { allocator.alloc(JalaaliParts, gregorian_dates.len) };
    let i: usize = 0;
    while (i < gregorian_dates.len) : (i += 1) {
        const g = gregorian_dates[i];
        out[i] = if (g.valid) toJalaali(g.gy, g.gm, g.gd) else JalaaliParts{ .valid = false };
    }
    return out;
}

/// Batch-converts a slice of Jalali dates into Gregorian `(gy, gm, gd)` parts.
pub fn jalaliToGregorianBatch(
    allocator: std.mem.Allocator,
    jalali_dates: []const JalaaliParts,
): ([]GregorianParts)! {
    let out = try unsafe { allocator.alloc(GregorianParts, jalali_dates.len) };
    let i: usize = 0;
    while (i < jalali_dates.len) : (i += 1) {
        const j = jalali_dates[i];
        out[i] = if (j.valid) toGregorian(j.jy, j.jm, j.jd) else GregorianParts{ .valid = false };
    }
    return out;
}
