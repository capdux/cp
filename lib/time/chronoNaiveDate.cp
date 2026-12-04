// Source: crates.io/chrono (https://github.com/chronotope/chrono)
// Proleptic Gregorian calendar date (`NaiveDate`), internal packed calendar tables
// (`YearFlags`, `Mdf`, `Of`), `NaiveWeek`, and date iterators mirroring `chrono::naive::date`.

import {
    CHRONO_SECS_PER_DAY,
    Datelike,
    Days,
    IsoWeek,
    Month,
    Months,
    TimeDelta,
    Weekday,
    YearCe,
    monthFromU32,
    monthNumDays,
    weekdayFromNumDaysFromMonday,
    weekdayNumDaysFromMonday,
} from "./chronoTraits.cp";

// ============================================================================
// Local Feature Gates
// ============================================================================

/// Mirrors Cargo's `std` feature (`#[cfg(feature = "std")]`).
const FEATURE_CHRONO_STD: bool = true;

/// Mirrors Cargo's `alloc` feature (`#[cfg(feature = "alloc")]`).
const FEATURE_CHRONO_ALLOC: bool = true;

/// Mirrors Cargo's `serde` feature (`#[cfg(feature = "serde")]`).
const FEATURE_CHRONO_SERDE: bool = true;

// ============================================================================
// Calendar Bounds Constants (matching chrono/src/naive/date/mod.rs)
// ============================================================================

/// Minimum representable proleptic Gregorian year in `NaiveDate` (`-262_143`).
pub const NAIVE_DATE_MIN_YEAR: i32 = -262_143;

/// Maximum representable proleptic Gregorian year in `NaiveDate` (`262_142`).
pub const NAIVE_DATE_MAX_YEAR: i32 = 262_142;

/// Number of days between `0001-01-01` (CE) and `1970-01-01` (Unix epoch).
pub const UNIX_EPOCH_DAYS_FROM_CE: i32 = 719_163;

/// Number of days in a 400-year Gregorian cycle (`146_097`).
pub const DAYS_PER_400_YEARS: i32 = 146_097;

/// Number of days in a 100-year Gregorian century (`36_524`).
pub const DAYS_PER_100_YEARS: i32 = 36_524;

/// Number of days in a 4-year Gregorian quadrennium (`1_461`).
pub const DAYS_PER_4_YEARS: i32 = 1_461;

// ============================================================================
// Internal Calendar Helpers (mirrors chrono/src/naive/internals.rs)
// ============================================================================

fn chronoIsLeapYear(y: i32): bool {
    return (@rem(y, 4) == 0) && ((@rem(y, 100) != 0) || (@rem(y, 400) == 0));
}

fn chronoDaysInMonth(y: i32, m: u32): u32 {
    return match (m) {
        1 => 31,
        2 => if (chronoIsLeapYear(y)) 29 else 28,
        3 => 31,
        4 => 30,
        5 => 31,
        6 => 30,
        7 => 31,
        8 => 31,
        9 => 30,
        10 => 31,
        11 => 30,
        12 => 31,
        else => 0,
    };
}

fn chronoCumulativeDaysBeforeMonth(m: u32, leap: bool): u32 {
    const base: u32 = match (m) {
        1 => 0,
        2 => 31,
        3 => 59,
        4 => 90,
        5 => 120,
        6 => 151,
        7 => 181,
        8 => 212,
        9 => 243,
        10 => 273,
        11 => 304,
        12 => 334,
        else => 0,
    };
    if (leap && m > 2) return base + 1;
    return base;
}

/// Howard Hinnant's civil-to-days algorithm: days since `1970-01-01` (can be negative).
fn civilToEpochDays(y_in: i32, m_in: u32, d_in: u32): i32 {
    const y: i64 = @as(i64, y_in) - (if (m_in <= 2) @as(i64, 1) else @as(i64, 0));
    const era: i64 = @divFloor(y, 400);
    const yoe: i64 = y - era * 400;
    const m_adj: i64 = @as(i64, m_in) + (if (m_in > 2) @as(i64, -3) else @as(i64, 9));
    const doy: i64 = @divTrunc(153 * m_adj + 2, 5) + @as(i64, d_in) - 1;
    const doe: i64 = yoe * 365 + @divTrunc(yoe, 4) - @divTrunc(yoe, 100) + doy;
    const days_from_epoch: i64 = era * 146_097 + doe - 719_468;
    return @intCast(days_from_epoch);
}

/// Internal struct for civil `(year, month, day)` decomposition.
@[Copy, Clone, PartialEq, Eq, Debug]
struct CivilYmd {
    y: i32 = 1970,
    m: u32 = 1,
    d: u32 = 1,
}

/// Howard Hinnant's days-to-civil algorithm: convert days since `1970-01-01` to `(year, month, day)`.
fn epochDaysToCivil(z_in: i32): CivilYmd {
    const z: i64 = @as(i64, z_in) + 719_468;
    const era: i64 = @divFloor(z, 146_097);
    const doe: i64 = z - era * 146_097;
    const yoe: i64 = @divTrunc(
        doe - @divTrunc(doe, 1_460) + @divTrunc(doe, 36_524) - @divTrunc(doe, 146_096),
        365
    );
    const y0: i64 = yoe + era * 400;
    const doy: i64 = doe - (365 * yoe + @divTrunc(yoe, 4) - @divTrunc(yoe, 100));
    const mp: i64 = @divTrunc(5 * doy + 2, 153);
    const d: u32 = @intCast(doy - @divTrunc(153 * mp + 2, 5) + 1);
    const m: u32 = @intCast(mp + (if (mp < 10) @as(i64, 3) else @as(i64, -9)));
    const y: i32 = @intCast(y0 + (if (m <= 2) @as(i64, 1) else @as(i64, 0)));
    return CivilYmd{ y: y, m: m, d: d };
}

/// Calendar year flags encoding leapness and Jan 1 weekday, mirroring `chrono::naive::internals::YearFlags`.
///
/// The low 3 bits encode the weekday of December 31 of the *preceding* year (`0..=6`),
/// and bit 3 (`0x08`) is set for common (non-leap) years.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct YearFlags {
    /// Packed 4-bit year flags byte.
    flags: u8 = 0,

    /// Compute `YearFlags` for a proleptic Gregorian year `y`.
    static fn fromYear(y: i32): YearFlags {
        const y_mod = @mod(y, 400);
        return YearFlags.fromYearMod400(y_mod);
    }

    /// Compute `YearFlags` for a year modulo 400 (`0..=399`).
    static fn fromYearMod400(y_mod: i32): YearFlags {
        const jan1_days = civilToEpochDays(y_mod, 1, 1);
        // 1970-01-01 was Thursday (index 3 from Monday).
        const jan1_wd: u8 = @intCast(@mod(jan1_days + 3, 7));
        const is_leap = chronoIsLeapYear(y_mod);
        const non_leap_bit: u8 = if (is_leap) 0 else 8;
        return YearFlags{ flags: jan1_wd | non_leap_bit };
    }

    /// Return `true` if this year is a leap year (366 days).
    fn isLeapYear(): bool {
        return (_.flags & 8) == 0;
    }

    /// Return the total number of days in this year (`365` or `366`).
    fn ndays(): u32 {
        return if (_.isLeapYear()) 366 else 365;
    }

    /// Return the weekday of January 1st (`0 = Mon .. 6 = Sun`).
    fn jan1Weekday0(): u32 {
        return @as(u32, _.flags & 7);
    }

    /// Return the ISO week delta used to compute `(ordinal + delta) / 7`.
    fn isoweekDelta(): i32 {
        const wd = _.jan1Weekday0();
        // If Jan 1 is Mon(0)..Thu(3), week 1 starts on/before Jan 1.
        // If Jan 1 is Fri(4)..Sun(6), Jan 1 belongs to last week of previous year.
        return match (wd) {
            0 => 6,
            1 => 7,
            2 => 8,
            3 => 9,
            4 => 3,
            5 => 4,
            6 => 5,
            else => 6,
        };
    }

    /// Return the number of ISO weeks in this year (`52` or `53`).
    fn nisoweeks(): u32 {
        const wd = _.jan1Weekday0();
        // A year has 53 ISO weeks iff Jan 1 is Thursday, or it is a leap year starting on Wednesday.
        if (wd == 3) return 53;
        if (wd == 2 && _.isLeapYear()) return 53;
        return 52;
    }
}

/// Packed `(month, day, flags)` representation mirroring `chrono::naive::internals::Mdf`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Mdf {
    /// 1-based month (`1..=12`).
    m: u32 = 1,
    /// 1-based day (`1..=31`).
    d: u32 = 1,
    /// Associated `YearFlags`.
    flags: YearFlags = YearFlags{},

    /// Construct an `Mdf` without validation.
    static fn new(m_val: u32, d_val: u32, fl: YearFlags): Mdf {
        return Mdf{ m: m_val, d: d_val, flags: fl };
    }

    /// Returns `true` if `(month, day)` is valid for `flags`.
    fn valid(): bool {
        if (_.m < 1 || _.m > 12 || _.d < 1) return false;
        const max_d: u32 = match (_.m) {
            1 => 31,
            2 => if (_.flags.isLeapYear()) 29 else 28,
            3 => 31,
            4 => 30,
            5 => 31,
            6 => 30,
            7 => 31,
            8 => 31,
            9 => 30,
            10 => 31,
            11 => 30,
            12 => 31,
            else => 0,
        };
        return _.d <= max_d;
    }

    /// Return the 1-based month (`1..=12`).
    fn month(): u32 {
        return _.m;
    }

    /// Return the 1-based day (`1..=31`).
    fn day(): u32 {
        return _.d;
    }

    /// Return the 1-based day-of-year ordinal (`1..=366`).
    fn ordinal(): u32 {
        return chronoCumulativeDaysBeforeMonth(_.m, _.flags.isLeapYear()) + _.d;
    }

    /// Convert to an `Of` (ordinal + flags) representation.
    fn toOf(): Of {
        return Of{ ord: _.ordinal(), flags: _.flags };
    }
}

/// Packed `(ordinal, flags)` representation mirroring `chrono::naive::internals::Of`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Of {
    /// 1-based day of year (`1..=366`).
    ord: u32 = 1,
    /// Associated `YearFlags`.
    flags: YearFlags = YearFlags{},

    /// Construct an `Of` from `(ordinal, flags)` if valid.
    static fn new(ord_val: u32, fl: YearFlags): Of? {
        if (ord_val < 1 || ord_val > fl.ndays()) return null;
        return Of{ ord: ord_val, flags: fl };
    }

    /// Returns `true` if `ordinal` is within `1..=flags.ndays()`.
    fn valid(): bool {
        return _.ord >= 1 && _.ord <= _.flags.ndays();
    }

    /// Return the 1-based day of year (`1..=366`).
    fn ordinal(): u32 {
        return _.ord;
    }

    /// Return the `Weekday` for this ordinal.
    fn weekday(): Weekday {
        const idx = (_.flags.jan1Weekday0() + _.ord - 1) % 7;
        if (w := weekdayFromNumDaysFromMonday(idx)) return w;
        return .Mon;
    }

    /// Convert to `Mdf` (month, day, flags).
    fn toMdf(): Mdf {
        const leap = _.flags.isLeapYear();
        let m: u32 = 1;
        while (m <= 12) {
            const dim: u32 = match (m) {
                1 => 31,
                2 => if (leap) 29 else 28,
                3 => 31,
                4 => 30,
                5 => 31,
                6 => 30,
                7 => 31,
                8 => 31,
                9 => 30,
                10 => 31,
                11 => 30,
                12 => 31,
                else => 0,
            };
            const prev_cum = chronoCumulativeDaysBeforeMonth(m, leap);
            if (_.ord <= prev_cum + dim) {
                return Mdf{ m: m, d: _.ord - prev_cum, flags: _.flags };
            }
            m += 1;
        }
        return Mdf{ m: 12, d: 31, flags: _.flags };
    }
}

// ============================================================================
// NaiveDate (mirrors chrono/src/naive/date/mod.rs)
// ============================================================================

/// ISO 8601 calendar date without timezone, mirroring `chrono::NaiveDate`.
///
/// Uses the proleptic Gregorian calendar covering years `-262_143` through `+262_142`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct NaiveDate {
    /// Proleptic Gregorian year (`-262_143..=262_142`).
    y: i32 = 1970,
    /// 1-based month (`1..=12`).
    m: u32 = 1,
    /// 1-based day of month (`1..=31`).
    d: u32 = 1,

    /// Earliest representable `NaiveDate` (`-262143-01-01`).
    static fn minValue(): NaiveDate {
        return NaiveDate{ y: NAIVE_DATE_MIN_YEAR, m: 1, d: 1 };
    }

    /// Latest representable `NaiveDate` (`+262142-12-31`).
    static fn maxValue(): NaiveDate {
        return NaiveDate{ y: NAIVE_DATE_MAX_YEAR, m: 12, d: 31 };
    }

    /// Unix epoch date (`1970-01-01`).
    static fn epoch(): NaiveDate {
        return NaiveDate{ y: 1970, m: 1, d: 1 };
    }

    /// Construct a `NaiveDate` from `(year, month, day)`, returning `null` if invalid.
    static fn fromYmdOpt(y_val: i32, m_val: u32, d_val: u32): NaiveDate? {
        if (y_val < NAIVE_DATE_MIN_YEAR || y_val > NAIVE_DATE_MAX_YEAR) return null;
        if (m_val < 1 || m_val > 12) return null;
        const max_d = chronoDaysInMonth(y_val, m_val);
        if (d_val < 1 || d_val > max_d) return null;
        return NaiveDate{ y: y_val, m: m_val, d: d_val };
    }

    /// Construct a `NaiveDate` from `(year, ordinal)` where `ordinal` is `1..=366`.
    static fn fromYoOpt(y_val: i32, ord_val: u32): NaiveDate? {
        if (y_val < NAIVE_DATE_MIN_YEAR || y_val > NAIVE_DATE_MAX_YEAR) return null;
        const fl = YearFlags.fromYear(y_val);
        if (of_val := Of.new(ord_val, fl)) {
            const mdf = of_val.toMdf();
            return NaiveDate{ y: y_val, m: mdf.m, d: mdf.d };
        }
        return null;
    }

    /// Construct a `NaiveDate` from ISO week date `(iso_year, week, weekday)`.
    static fn fromIsoweekdateOpt(iso_y: i32, w_num: u32, wd: Weekday): NaiveDate? {
        if (iso_y < NAIVE_DATE_MIN_YEAR || iso_y > NAIVE_DATE_MAX_YEAR) return null;
        const fl = YearFlags.fromYear(iso_y);
        if (w_num < 1 || w_num > fl.nisoweeks()) return null;
        // Week 1 always contains January 4.
        const jan4_epoch = civilToEpochDays(iso_y, 1, 4);
        const jan4_wd: i32 = @mod(jan4_epoch + 3, 7); // 0=Mon..6=Sun
        const week1_mon = jan4_epoch - jan4_wd;
        const target_epoch = week1_mon + @as(i32, @intCast((w_num - 1) * 7 + weekdayNumDaysFromMonday(wd)));
        return NaiveDate.fromEpochDays(target_epoch);
    }

    /// Construct a `NaiveDate` from the `n`-th occurrence (`1..=5`) of `wd` in `(year, month)`.
    static fn fromWeekdayOfMonthOpt(y_val: i32, m_val: u32, wd: Weekday, n: u8): NaiveDate? {
        if (n < 1 || n > 5) return null;
        if (first := NaiveDate.fromYmdOpt(y_val, m_val, 1)) {
            const first_wd = weekdayNumDaysFromMonday(first.weekday());
            const target_wd = weekdayNumDaysFromMonday(wd);
            const delta = (target_wd + 7 - first_wd) % 7;
            const d_val = 1 + delta + @as(u32, n - 1) * 7;
            return NaiveDate.fromYmdOpt(y_val, m_val, d_val);
        }
        return null;
    }

    /// Construct a `NaiveDate` from days since `0001-01-01` (CE), where `0001-01-01` is day `1`.
    static fn fromNumDaysFromCeOpt(days_ce: i32): NaiveDate? {
        const epoch_d = days_ce - UNIX_EPOCH_DAYS_FROM_CE;
        return NaiveDate.fromEpochDays(epoch_d);
    }

    /// Construct a `NaiveDate` from signed days since `1970-01-01` (Unix epoch).
    static fn fromEpochDays(epoch_d: i32): NaiveDate? {
        const c = epochDaysToCivil(epoch_d);
        if (c.y < NAIVE_DATE_MIN_YEAR || c.y > NAIVE_DATE_MAX_YEAR) return null;
        return NaiveDate{ y: c.y, m: c.m, d: c.d };
    }

    /// Return signed days since `1970-01-01` (Unix epoch).
    fn toEpochDays(): i32 {
        return civilToEpochDays(_.y, _.m, _.d);
    }

    /// Return the proleptic Gregorian year (`-262_143..=262_142`).
    fn year(): i32 {
        return _.y;
    }

    /// Return `(is_ce, year)` where `1 CE -> (true, 1)` and `0 (1 BCE) -> (false, 1)`.
    fn yearCe(): YearCe {
        if (_.y >= 1) {
            return YearCe{ is_ce: true, year: @intCast(_.y) };
        }
        return YearCe{ is_ce: false, year: @intCast(1 - _.y) };
    }

    /// Return the 1-based month (`1..=12`).
    fn month(): u32 {
        return _.m;
    }

    /// Return the 0-based month (`0..=11`).
    fn month0(): u32 {
        return _.m - 1;
    }

    /// Return the 1-based day of month (`1..=31`).
    fn day(): u32 {
        return _.d;
    }

    /// Return the 0-based day of month (`0..=30`).
    fn day0(): u32 {
        return _.d - 1;
    }

    /// Return the 1-based day of year (`1..=366`).
    fn ordinal(): u32 {
        return chronoCumulativeDaysBeforeMonth(_.m, chronoIsLeapYear(_.y)) + _.d;
    }

    /// Return the 0-based day of year (`0..=365`).
    fn ordinal0(): u32 {
        return _.ordinal() - 1;
    }

    /// Return the `Weekday` of this date.
    fn weekday(): Weekday {
        const wd_idx: u32 = @intCast(@mod(_.toEpochDays() + 3, 7));
        if (w := weekdayFromNumDaysFromMonday(wd_idx)) return w;
        return .Mon;
    }

    /// Return the `IsoWeek` (`iso_year`, `week`) of this date.
    fn isoWeek(): IsoWeek {
        const fl = YearFlags.fromYear(_.y);
        const ord_i: i32 = @intCast(_.ordinal());
        const raw_w = @divFloor(ord_i + fl.isoweekDelta(), 7);
        if (raw_w < 1) {
            const prev_fl = YearFlags.fromYear(_.y - 1);
            return IsoWeek{ iso_year: _.y - 1, iso_week: prev_fl.nisoweeks() };
        }
        const max_w: i32 = @intCast(fl.nisoweeks());
        if (raw_w > max_w) {
            return IsoWeek{ iso_year: _.y + 1, iso_week: 1 };
        }
        return IsoWeek{ iso_year: _.y, iso_week: @intCast(raw_w) };
    }

    /// Return the number of days since `0001-01-01` (CE), where `0001-01-01` is `1`.
    fn numDaysFromCe(): i32 {
        return _.toEpochDays() + UNIX_EPOCH_DAYS_FROM_CE;
    }

    /// Return `true` if this date's year is a leap year.
    fn leapYear(): bool {
        return chronoIsLeapYear(_.y);
    }

    /// Return the number of days in this date's month (`28..=31`).
    fn numDaysInMonth(): u8 {
        return @intCast(chronoDaysInMonth(_.y, _.m));
    }

    /// Return the next calendar date (`self + 1 day`), or `null` if at `MAX`.
    fn succOpt(): NaiveDate? {
        const max_d = chronoDaysInMonth(_.y, _.m);
        if (_.d < max_d) {
            return NaiveDate{ y: _.y, m: _.m, d: _.d + 1 };
        }
        if (_.m < 12) {
            return NaiveDate{ y: _.y, m: _.m + 1, d: 1 };
        }
        if (_.y >= NAIVE_DATE_MAX_YEAR) return null;
        return NaiveDate{ y: _.y + 1, m: 1, d: 1 };
    }

    /// Return the previous calendar date (`self - 1 day`), or `null` if at `MIN`.
    fn predOpt(): NaiveDate? {
        if (_.d > 1) {
            return NaiveDate{ y: _.y, m: _.m, d: _.d - 1 };
        }
        if (_.m > 1) {
            const prev_m = _.m - 1;
            return NaiveDate{ y: _.y, m: prev_m, d: chronoDaysInMonth(_.y, prev_m) };
        }
        if (_.y <= NAIVE_DATE_MIN_YEAR) return null;
        return NaiveDate{ y: _.y - 1, m: 12, d: 31 };
    }

    /// Return a new `NaiveDate` with the year replaced, or `null` if invalid (e.g. Feb 29 -> non-leap).
    fn withYear(y_val: i32): NaiveDate? {
        return NaiveDate.fromYmdOpt(y_val, _.m, _.d);
    }

    /// Return a new `NaiveDate` with the 1-based month replaced, or `null` if invalid.
    fn withMonth(m_val: u32): NaiveDate? {
        return NaiveDate.fromYmdOpt(_.y, m_val, _.d);
    }

    /// Return a new `NaiveDate` with the 0-based month replaced, or `null` if invalid.
    fn withMonth0(m0: u32): NaiveDate? {
        return NaiveDate.fromYmdOpt(_.y, m0 + 1, _.d);
    }

    /// Return a new `NaiveDate` with the 1-based day replaced, or `null` if invalid.
    fn withDay(d_val: u32): NaiveDate? {
        return NaiveDate.fromYmdOpt(_.y, _.m, d_val);
    }

    /// Return a new `NaiveDate` with the 0-based day replaced, or `null` if invalid.
    fn withDay0(d0: u32): NaiveDate? {
        return NaiveDate.fromYmdOpt(_.y, _.m, d0 + 1);
    }

    /// Return a new `NaiveDate` with the 1-based ordinal replaced, or `null` if invalid.
    fn withOrdinal(ord_val: u32): NaiveDate? {
        return NaiveDate.fromYoOpt(_.y, ord_val);
    }

    /// Return a new `NaiveDate` with the 0-based ordinal replaced, or `null` if invalid.
    fn withOrdinal0(ord0: u32): NaiveDate? {
        return NaiveDate.fromYoOpt(_.y, ord0 + 1);
    }

    /// Add `days` to `self`, returning `null` if the result exceeds `NaiveDate` bounds.
    fn checkedAddDays(days_delta: Days): NaiveDate? {
        if (days_delta.num > 200_000_000) return null;
        const next_epoch = @as(i64, _.toEpochDays()) + @as(i64, @intCast(days_delta.num));
        if (next_epoch < -200_000_000 || next_epoch > 200_000_000) return null;
        return NaiveDate.fromEpochDays(@intCast(next_epoch));
    }

    /// Subtract `days` from `self`, returning `null` if the result exceeds `NaiveDate` bounds.
    fn checkedSubDays(days_delta: Days): NaiveDate? {
        if (days_delta.num > 200_000_000) return null;
        const next_epoch = @as(i64, _.toEpochDays()) - @as(i64, @intCast(days_delta.num));
        if (next_epoch < -200_000_000 || next_epoch > 200_000_000) return null;
        return NaiveDate.fromEpochDays(@intCast(next_epoch));
    }

    /// Add `months` to `self`, clamping day-of-month to the last valid day of the target month.
    fn checkedAddMonths(months_delta: Months): NaiveDate? {
        const total_months: i64 = @as(i64, _.y) * 12 + @as(i64, _.m - 1) + @as(i64, months_delta.num);
        const new_y64 = @divFloor(total_months, 12);
        const new_m0: u32 = @intCast(@mod(total_months, 12));
        if (new_y64 < @as(i64, NAIVE_DATE_MIN_YEAR) || new_y64 > @as(i64, NAIVE_DATE_MAX_YEAR)) {
            return null;
        }
        const new_y: i32 = @intCast(new_y64);
        const new_m = new_m0 + 1;
        const max_d = chronoDaysInMonth(new_y, new_m);
        const clamped_d = if (_.d > max_d) max_d else _.d;
        return NaiveDate{ y: new_y, m: new_m, d: clamped_d };
    }

    /// Subtract `months` from `self`, clamping day-of-month to the last valid day of the target month.
    fn checkedSubMonths(months_delta: Months): NaiveDate? {
        const total_months: i64 = @as(i64, _.y) * 12 + @as(i64, _.m - 1) - @as(i64, months_delta.num);
        const new_y64 = @divFloor(total_months, 12);
        const new_m0: u32 = @intCast(@mod(total_months, 12));
        if (new_y64 < @as(i64, NAIVE_DATE_MIN_YEAR) || new_y64 > @as(i64, NAIVE_DATE_MAX_YEAR)) {
            return null;
        }
        const new_y: i32 = @intCast(new_y64);
        const new_m = new_m0 + 1;
        const max_d = chronoDaysInMonth(new_y, new_m);
        const clamped_d = if (_.d > max_d) max_d else _.d;
        return NaiveDate{ y: new_y, m: new_m, d: clamped_d };
    }

    /// Add whole days from a `TimeDelta` to `self`.
    fn checkedAddSigned(rhs: TimeDelta): NaiveDate? {
        const delta_days = rhs.numDays();
        const next_epoch = @as(i64, _.toEpochDays()) + delta_days;
        if (next_epoch < -200_000_000 || next_epoch > 200_000_000) return null;
        return NaiveDate.fromEpochDays(@intCast(next_epoch));
    }

    /// Subtract whole days from a `TimeDelta` from `self`.
    fn checkedSubSigned(rhs: TimeDelta): NaiveDate? {
        return _.checkedAddSigned(rhs.neg());
    }

    /// Return the signed `TimeDelta` elapsed from `rhs` to `self` (`self - rhs`).
    fn signedDurationSince(rhs: NaiveDate): TimeDelta {
        const diff_days: i64 = @as(i64, _.toEpochDays()) - @as(i64, rhs.toEpochDays());
        return TimeDelta{ secs: diff_days * CHRONO_SECS_PER_DAY, nanos: 0 };
    }

    /// Return the number of full calendar years elapsed since `base`, or `null` if `base > self`.
    fn yearsSince(base: NaiveDate): u32? {
        if (_.cmp(base) < 0) return null;
        let years: i32 = _.y - base.y;
        if (_.m < base.m || (_.m == base.m && _.d < base.d)) {
            years -= 1;
        }
        if (years < 0) return 0;
        return @intCast(years);
    }

    /// Return the `NaiveWeek` containing `self`, starting on `start` weekday.
    fn week(start: Weekday): NaiveWeek {
        return NaiveWeek{ date: _, start: start };
    }

    /// Return an iterator yielding consecutive days starting from `self`.
    fn iterDays(): NaiveDateDaysIterator {
        return NaiveDateDaysIterator{ current: _ };
    }

    /// Return an iterator yielding dates spaced 7 days apart starting from `self`.
    fn iterWeeks(): NaiveDateWeeksIterator {
        return NaiveDateWeeksIterator{ current: _ };
    }

    /// Compare two `NaiveDate` values (`-1`, `0`, `1`).
    fn cmp(other: NaiveDate): i32 {
        if (_.y < other.y) return -1;
        if (_.y > other.y) return 1;
        if (_.m < other.m) return -1;
        if (_.m > other.m) return 1;
        if (_.d < other.d) return -1;
        if (_.d > other.d) return 1;
        return 0;
    }

    /// Check exact equality with another `NaiveDate`.
    fn eql(other: NaiveDate): bool {
        return _.y == other.y && _.m == other.m && _.d == other.d;
    }

    /// Format as ISO 8601 `YYYY-MM-DD` into `out` (requires at least 10 bytes, or 11 for negative).
    fn formatIso(out: []u8): ([]const u8)? {
        let pos: usize = 0;
        let abs_y: u32 = 0;
        if (_.y < 0) {
            if (out.len < 11) return null;
            out[pos] = '-';
            pos += 1;
            abs_y = @intCast(-_.y);
        } else {
            if (out.len < 10) return null;
            abs_y = @intCast(_.y);
        }
        if (abs_y > 9999) {
            // Extended signed year format
            if (out.len < pos + 12) return null;
            if (_.y > 0) {
                out[pos] = '+';
                pos += 1;
            }
            out[pos] = @intCast('0' + (abs_y / 100000) % 10);
            out[pos + 1] = @intCast('0' + (abs_y / 10000) % 10);
            out[pos + 2] = @intCast('0' + (abs_y / 1000) % 10);
            out[pos + 3] = @intCast('0' + (abs_y / 100) % 10);
            out[pos + 4] = @intCast('0' + (abs_y / 10) % 10);
            out[pos + 5] = @intCast('0' + abs_y % 10);
            pos += 6;
        } else {
            out[pos] = @intCast('0' + (abs_y / 1000) % 10);
            out[pos + 1] = @intCast('0' + (abs_y / 100) % 10);
            out[pos + 2] = @intCast('0' + (abs_y / 10) % 10);
            out[pos + 3] = @intCast('0' + abs_y % 10);
            pos += 4;
        }
        out[pos] = '-';
        out[pos + 1] = @intCast('0' + (_.m / 10) % 10);
        out[pos + 2] = @intCast('0' + _.m % 10);
        out[pos + 3] = '-';
        out[pos + 4] = @intCast('0' + (_.d / 10) % 10);
        out[pos + 5] = @intCast('0' + _.d % 10);
        pos += 6;
        return out[0..pos];
    }

    /// Parse a strict ISO 8601 `YYYY-MM-DD` (or `±YYYYYY-MM-DD`) string into a `NaiveDate`.
    static fn parseFromYmdStr(s: []const u8): NaiveDate? {
        if (s.len < 10) return null;
        let idx: usize = 0;
        let neg = false;
        if (s[0] == '-') {
            neg = true;
            idx = 1;
        } else if (s[0] == '+') {
            idx = 1;
        }
        let y_acc: i32 = 0;
        let y_digits: usize = 0;
        while (idx < s.len && s[idx] >= '0' && s[idx] <= '9') {
            if (y_digits >= 6) return null;
            y_acc = y_acc * 10 + @as(i32, s[idx] - '0');
            y_digits += 1;
            idx += 1;
        }
        if (y_digits < 4 || idx + 6 != s.len) return null;
        if (s[idx] != '-' || s[idx + 3] != '-') return null;
        if (s[idx + 1] < '0' || s[idx + 1] > '9' || s[idx + 2] < '0' || s[idx + 2] > '9') return null;
        if (s[idx + 4] < '0' || s[idx + 4] > '9' || s[idx + 5] < '0' || s[idx + 5] > '9') return null;
        const m_val: u32 = @as(u32, s[idx + 1] - '0') * 10 + @as(u32, s[idx + 2] - '0');
        const d_val: u32 = @as(u32, s[idx + 4] - '0') * 10 + @as(u32, s[idx + 5] - '0');
        const final_y = if (neg) -y_acc else y_acc;
        return NaiveDate.fromYmdOpt(final_y, m_val, d_val);
    }
}

impl Datelike for NaiveDate {
    fn year(): i32 {
        return _.year();
    }
    fn yearCe(): YearCe {
        return _.yearCe();
    }
    fn month(): u32 {
        return _.month();
    }
    fn month0(): u32 {
        return _.month0();
    }
    fn day(): u32 {
        return _.day();
    }
    fn day0(): u32 {
        return _.day0();
    }
    fn ordinal(): u32 {
        return _.ordinal();
    }
    fn ordinal0(): u32 {
        return _.ordinal0();
    }
    fn weekday(): Weekday {
        return _.weekday();
    }
    fn isoWeek(): IsoWeek {
        return _.isoWeek();
    }
    fn numDaysFromCe(): i32 {
        return _.numDaysFromCe();
    }
}

// ============================================================================
// NaiveWeek & Date Iterators
// ============================================================================

/// A 7-day calendar week anchored by a `NaiveDate` and a starting `Weekday`, mirroring `chrono::NaiveWeek`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct NaiveWeek {
    /// Reference date inside the week.
    date: NaiveDate = NaiveDate.epoch(),
    /// First day of the week (e.g., `Weekday.Mon` or `Weekday.Sun`).
    start: Weekday = .Mon,

    /// Return the first day of this week (clamped to `NaiveDate.minValue()`).
    fn firstDay(): NaiveDate {
        if (d := _.checkedFirstDay()) return d;
        return NaiveDate.minValue();
    }

    /// Return the first day of this week, or `null` on underflow.
    fn checkedFirstDay(): NaiveDate? {
        const cur_wd = weekdayNumDaysFromMonday(_.date.weekday());
        const start_wd = weekdayNumDaysFromMonday(_.start);
        const offset = (cur_wd + 7 - start_wd) % 7;
        return _.date.checkedSubDays(Days.new(@as(u64, offset)));
    }

    /// Return the last day of this week (clamped to `NaiveDate.maxValue()`).
    fn lastDay(): NaiveDate {
        if (d := _.checkedLastDay()) return d;
        return NaiveDate.maxValue();
    }

    /// Return the last day of this week, or `null` on overflow.
    fn checkedLastDay(): NaiveDate? {
        if (first := _.checkedFirstDay()) {
            return first.checkedAddDays(Days.new(6));
        }
        return null;
    }
}

/// Forward iterator yielding consecutive `NaiveDate` values, mirroring `chrono::NaiveDateDaysIterator`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct NaiveDateDaysIterator {
    /// Next date to yield, or `null` when exhausted.
    current: NaiveDate? = null,

    /// Yield the next date and advance by 1 day.
    fn next(*_): NaiveDate? {
        if (cur := _.current) {
            _.current = cur.succOpt();
            return cur;
        }
        return null;
    }

    /// Yield the previous date and step backward by 1 day.
    fn prev(*_): NaiveDate? {
        if (cur := _.current) {
            _.current = cur.predOpt();
            return cur;
        }
        return null;
    }
}

/// Forward iterator yielding `NaiveDate` values spaced 7 days apart, mirroring `chrono::NaiveDateWeeksIterator`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct NaiveDateWeeksIterator {
    /// Next date to yield, or `null` when exhausted.
    current: NaiveDate? = null,

    /// Yield the next date and advance by 7 days.
    fn next(*_): NaiveDate? {
        if (cur := _.current) {
            _.current = cur.checkedAddDays(Days.new(7));
            return cur;
        }
        return null;
    }

    /// Yield the previous date and step backward by 7 days.
    fn prev(*_): NaiveDate? {
        if (cur := _.current) {
            _.current = cur.checkedSubDays(Days.new(7));
            return cur;
        }
        return null;
    }
}

/// Compile-time helper indicating `NaiveDate` serde support is active.
@cfg(FEATURE_CHRONO_SERDE)
pub fn chronoNaiveDateSerdeEnabled(): bool {
    return true;
}
