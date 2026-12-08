// Core Jalali (Persian / Solar Hijri) calendar engine, types, constants, and base helpers.
// Ported from date-fns-jalali@4.4.0-2 (_lib/jalali.js, _core/*, constants.js, constructFrom.js,
// constructNow.js, toDate.js, isValid.js, isDate.js, transpose.js, _lib/defaultOptions.js).

const std = @import("std");
import { isDigit, isSpace } from "cap:ascii";

// ============================================================================
// Constants (matching date-fns-jalali/constants.js)
// ============================================================================

/// Days in 1 week.
pub const daysInWeek: i64 = 7;

/// Mean days in 1 solar year (365.2425).
pub const daysInYear: f64 = 365.2425;

/// Maximum allowed timestamp in milliseconds (ECMAScript Date limit: 10^8 * 86400000).
pub const maxTime: i64 = 8_640_000_000_000_000;

/// Minimum allowed timestamp in milliseconds (-maxTime).
pub const minTime: i64 = -8_640_000_000_000_000;

/// Milliseconds in 1 week.
pub const millisecondsInWeek: i64 = 604_800_000;

/// Milliseconds in 1 day.
pub const millisecondsInDay: i64 = 86_400_000;

/// Milliseconds in 1 hour.
pub const millisecondsInHour: i64 = 3_600_000;

/// Milliseconds in 1 minute.
pub const millisecondsInMinute: i64 = 60_000;

/// Milliseconds in 1 second.
pub const millisecondsInSecond: i64 = 1_000;

/// Minutes in 1 non-leap year (365 * 1440).
pub const minutesInYear: i64 = 525_600;

/// Minutes in 1 standard 30-day month (30 * 1440).
pub const minutesInMonth: i64 = 43_200;

/// Minutes in 1 day.
pub const minutesInDay: i64 = 1_440;

/// Minutes in 1 hour.
pub const minutesInHour: i64 = 60;

/// Months in 1 quarter.
pub const monthsInQuarter: i64 = 3;

/// Months in 1 year.
pub const monthsInYear: i64 = 12;

/// Quarters in 1 year.
pub const quartersInYear: i64 = 4;

/// Seconds in 1 hour.
pub const secondsInHour: i64 = 3_600;

/// Seconds in 1 minute.
pub const secondsInMinute: i64 = 60;

/// Seconds in 1 day.
pub const secondsInDay: i64 = 86_400;

/// Seconds in 1 week.
pub const secondsInWeek: i64 = 604_800;

/// Mean seconds in 1 year (86400 * 365.2425).
pub const secondsInYear: f64 = 31_556_952.0;

/// Mean seconds in 1 month (secondsInYear / 12).
pub const secondsInMonth: f64 = 2_629_746.0;

/// Mean seconds in 1 quarter (secondsInMonth * 3).
pub const secondsInQuarter: f64 = 7_889_238.0;

/// Julian Day Number of the Persian (Jalali) calendar epoch (Farvardin 1, year 1).
pub const PERSIAN_EPOCH: i64 = 1_948_320;

/// Julian Day Number of Unix epoch (1970-01-01 Gregorian = 1348-10-11 Jalali).
pub const UNIX_EPOCH_JDN: i64 = 2_440_588;

/// Cumulative days elapsed before each 0-based Jalali month (0..11).
pub const PERSIAN_NUM_DAYS: [12]i64 = [
    0, 31, 62, 93, 124, 155, 186, 216, 246, 276, 306, 336,
];

/// Standard lengths of Jalali months (month 12 is 30 in leap years, 29 otherwise).
pub const JALALI_MONTH_DAYS: [12]i32 = [
    31, 31, 31, 31, 31, 31, 30, 30, 30, 30, 30, 29,
];

/// Standard lengths of Gregorian months (February is 29 in leap years).
pub const GREGORIAN_MONTH_DAYS: [12]i32 = [
    31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31,
];

/// Minimum valid Jalali year supported by the arithmetic JDN conversion.
pub const MIN_JALALI_YEAR: i32 = -100_000;

/// Maximum valid Jalali year supported by the arithmetic JDN conversion.
pub const MAX_JALALI_YEAR: i32 = 100_000;

// ============================================================================
// Core Enums and Option Types
// ============================================================================

/// Rounding method used by difference and rounding functions.
pub enum RoundingMethod {
    Trunc,
    Floor,
    Ceil,
    Round,
}

/// Supported built-in locale identifiers.
pub enum LocaleCode {
    FaIR,
    EnUS,
}

/// Day of week index (0 = Sunday, 1 = Monday, ..., 6 = Saturday).
pub enum DayOfWeek {
    Sunday = 0,
    Monday = 1,
    Tuesday = 2,
    Wednesday = 3,
    Thursday = 4,
    Friday = 5,
    Saturday = 6,
}

/// Jalali month index (0-based, matching JS Date / date-fns-jalali conventions).
pub enum JalaliMonth {
    Farvardin = 0,
    Ordibehesht = 1,
    Khordad = 2,
    Tir = 3,
    Mordad = 4,
    Shahrivar = 5,
    Mehr = 6,
    Aban = 7,
    Azar = 8,
    Dey = 9,
    Bahman = 10,
    Esfand = 11,
}

/// Core error set for date-fns-jalali operations.
pub err DateFnsError {
    InvalidDate,
    InvalidInterval,
    InvalidRange,
    InvalidFormat,
    InvalidToken,
    InvalidStep,
    ParseFailed,
    OutOfMemory,
}

/// Jalali calendar date tuple (1-based month `jm: 1..12`, 1-based day `jd: 1..31`).
pub struct JalaaliParts {
    pub jy: i32 = 0,
    pub jm: i32 = 1,
    pub jd: i32 = 1,
    pub valid: bool = true,
}

/// Alias for JalaaliParts using single-a spelling.
pub type JalaliParts = JalaaliParts;

/// Gregorian calendar date tuple (1-based month `gm: 1..12`, 1-based day `gd: 1..31`).
pub struct GregorianParts {
    pub gy: i32 = 0,
    pub gm: i32 = 1,
    pub gd: i32 = 1,
    pub valid: bool = true,
}

/// Normalized year and 1-based month pair.
pub struct YearMonthPair {
    pub year: i32 = 0,
    pub month: i32 = 1,
}

/// Time-of-day components (24-hour clock).
pub struct TimeParts {
    pub hours: i32 = 0,
    pub minutes: i32 = 0,
    pub seconds: i32 = 0,
    pub milliseconds: i32 = 0,
}

/// Full decomposed Jalali date-time representation.
pub struct FullJalaliParts {
    pub year: i32 = 0,
    pub month: i32 = 0, // 0-based (0 = Farvardin, 11 = Esfand)
    pub day: i32 = 1,   // 1-based (1..31)
    pub hours: i32 = 0,
    pub minutes: i32 = 0,
    pub seconds: i32 = 0,
    pub milliseconds: i32 = 0,
    pub weekday: i32 = 0, // 0 = Sunday .. 6 = Saturday
    pub valid: bool = true,
}

/// Full decomposed Gregorian date-time representation.
pub struct FullGregorianParts {
    pub year: i32 = 0,
    pub month: i32 = 0, // 0-based (0 = January, 11 = December)
    pub day: i32 = 1,   // 1-based (1..31)
    pub hours: i32 = 0,
    pub minutes: i32 = 0,
    pub seconds: i32 = 0,
    pub milliseconds: i32 = 0,
    pub weekday: i32 = 0,
    pub valid: bool = true,
}

/// Represents a date and time instant (stored as UTC/local epoch milliseconds with validity flag).
/// Mirrors JS `Date` semantics with Jalali calendar operations by default.
pub struct DateTime {
    pub epoch_ms: i64 = 0,
    pub valid: bool = true,
    pub tz_offset_min: i32 = 0, // minutes east of UTC (e.g., +210 for Asia/Tehran UTC+03:30)
}

/// Alias for `DateTime` emphasizing Jalali calendar semantics.
pub type JalaliDate = DateTime;

/// Represents a calendar duration with optional signed unit fields.
pub struct Duration {
    pub years: i64 = 0,
    pub months: i64 = 0,
    pub weeks: i64 = 0,
    pub days: i64 = 0,
    pub hours: i64 = 0,
    pub minutes: i64 = 0,
    pub seconds: i64 = 0,
    pub has_years: bool = false,
    pub has_months: bool = false,
    pub has_weeks: bool = false,
    pub has_days: bool = false,
    pub has_hours: bool = false,
    pub has_minutes: bool = false,
    pub has_seconds: bool = false,
}

/// Represents a time interval defined by a `start` and `end` DateTime.
pub struct Interval {
    pub start: DateTime = DateTime{},
    pub end: DateTime = DateTime{},
}

/// Options controlling week calculation (start of week & first week of year).
pub struct WeekOptions {
    pub week_starts_on: i32? = null,
    pub first_week_contains_date: i32? = null,
    pub locale: LocaleCode? = null,
}

/// Options controlling rounding behavior in difference/rounding functions.
pub struct RoundingOptions {
    pub rounding_method: RoundingMethod = RoundingMethod.Trunc,
}

/// Options controlling step increments in interval iterators.
pub struct StepOptions {
    pub step: i64 = 1,
}

/// Options for `areIntervalsOverlapping`.
pub struct OverlapOptions {
    pub inclusive: bool = false,
}

/// Options for `roundToNearestMinutes` and `roundToNearestHours`.
pub struct NearestOptions {
    pub nearest_to: i64 = 1,
    pub rounding_method: RoundingMethod = RoundingMethod.Round,
}

/// Global default options (matching date-fns-jalali/getDefaultOptions & setDefaultOptions).
/// Note: in Jalali `fa-IR`, `week_starts_on` defaults to 6 (Saturday) and `first_week_contains_date` to 1.
pub struct DefaultOptions {
    pub locale: LocaleCode = LocaleCode.FaIR,
    pub week_starts_on: i32 = 6,
    pub first_week_contains_date: i32 = 1,
}

// ============================================================================
// Integer Division / Modulo Helpers (matching JS ~~(a / b) semantics)
// ============================================================================

/// Truncating integer division matching JavaScript `~~(a / b)`.
pub fn divTrunc(a: i64, b: i64): i64 {
    if (b == 0) return 0;
    return @divTrunc(a, b);
}

/// Truncating integer remainder matching JavaScript `a - ~~(a / b) * b`.
pub fn modTrunc(a: i64, b: i64): i64 {
    if (b == 0) return 0;
    return @rem(a, b);
}

/// Always non-negative modulo matching JavaScript `pmod(a, b)`.
pub fn pmod(a: i64, b: i64): i64 {
    if (b == 0) return 0;
    const r = @rem(a, b);
    return @rem(r + b, b);
}

/// Floor division for signed integers.
pub fn divFloor(a: i64, b: i64): i64 {
    if (b == 0) return 0;
    return @divFloor(a, b);
}

/// Floor modulo for signed integers (always in `[0, b-1]` for `b > 0`).
pub fn modFloor(a: i64, b: i64): i64 {
    if (b == 0) return 0;
    return @mod(a, b);
}

// ============================================================================
// Exact Jalali <-> Gregorian Calendar Arithmetic (_lib/jalali.js)
// ============================================================================

/// Normalizes a 1-based month into `[1, 12]`, adjusting the year accordingly.
pub fn normalizeMonth(year: i32, month: i32): YearMonthPair {
    let y: i64 = @as(i64, year);
    let m: i64 = @as(i64, month) - 1;
    if (m < 0) {
        const old_m = m;
        m = pmod(m, 12);
        y -= divTrunc(m - old_m, 12);
    }
    if (m > 11) {
        y += divTrunc(m, 12);
        m = modTrunc(m, 12);
    }
    return YearMonthPair{
        .year = @as(i32, @intCast(y)),
        .month = @as(i32, @intCast(m + 1)),
    };
}

/// Returns `true` if `jy` is a leap year in the Jalali (Solar Hijri) calendar.
/// Matches `date-fns-jalali/_lib/jalali.js#isLeapJalaliYear` (33-year arithmetic cycle).
pub fn isLeapJalaaliYear(jy: i32): bool {
    if (jy == -3) {
        return false;
    }
    const m = modTrunc(25 * @as(i64, jy) + 11, 33);
    return (m < 8 && m >= -1) || m <= -27;
}

/// Alias for `isLeapJalaaliYear`.
pub fn isLeapJalaliYear(jy: i32): bool {
    return isLeapJalaaliYear(jy);
}

/// Returns `true` if `gy` is a leap year in the Gregorian calendar.
pub fn isLeapGregorianYear(gy: i32): bool {
    return @rem(gy, 4) == 0 && !(@rem(gy, 100) == 0 && @rem(gy, 400) != 0);
}

/// Returns the number of days in Jalali month `jm` (1..12) of year `jy`.
/// Months 1..6 have 31 days; months 7..11 have 30 days; month 12 (Esfand) has 30 in leap years and 29 otherwise.
pub fn jalaaliMonthLength(jy: i32, jm: i32): i32 {
    if (jm < 1 || jm > 12) {
        const norm = normalizeMonth(jy, jm);
        return jalaaliMonthLength(norm.year, norm.month);
    }
    if (jm <= 6) return 31;
    if (jm <= 11) return 30;
    if (isLeapJalaaliYear(jy)) return 30;
    return 29;
}

/// Alias for `jalaaliMonthLength`.
pub fn jalaliMonthLength(jy: i32, jm: i32): i32 {
    return jalaaliMonthLength(jy, jm);
}

/// Returns the total number of days in Jalali year `jy` (366 for leap years, 365 otherwise).
pub fn jalaliYearLength(jy: i32): i32 {
    return if (isLeapJalaaliYear(jy)) 366 else 365;
}

/// Returns the number of days in Gregorian month `gm` (1..12) of year `gy`.
pub fn gregorianMonthLength(gy: i32, gm: i32): i32 {
    if (gm < 1 || gm > 12) {
        const norm = normalizeMonth(gy, gm);
        return gregorianMonthLength(norm.year, norm.month);
    }
    if (gm == 2) {
        return if (isLeapGregorianYear(gy)) 29 else 28;
    }
    return GREGORIAN_MONTH_DAYS[@as(usize, @intCast(gm - 1))];
}

/// Returns `true` if `(jy, jm, jd)` (1-based `jm`, 1-based `jd`) is a valid Jalali calendar date.
pub fn isValidJalaaliDate(jy: i32, jm: i32, jd: i32): bool {
    if (jy < MIN_JALALI_YEAR || jy > MAX_JALALI_YEAR) return false;
    if (jm < 1 || jm > 12) return false;
    if (jd < 1 || jd > jalaaliMonthLength(jy, jm)) return false;
    return true;
}

/// Alias for `isValidJalaaliDate`.
pub fn isValidJalaliDate(jy: i32, jm: i32, jd: i32): bool {
    return isValidJalaaliDate(jy, jm, jd);
}

/// Converts a Jalali calendar date `(jy, jm, jd)` (1-based `jm`, 1-based `jd`) to Julian Day Number.
/// Matches `date-fns-jalali/_lib/jalali.js#j2d`.
pub fn j2d(jy_in: i32, jm_in: i32, jd_in: i32): i64 {
    const norm = normalizeMonth(jy_in, jm_in);
    const year: i64 = @as(i64, norm.year);
    const month: i64 = @as(i64, norm.month) - 1;
    const day: i64 = @as(i64, jd_in);

    let julian_day: i64 = PERSIAN_EPOCH - 1 + 365 * (year - 1) + divTrunc(8 * year + 21, 33);
    if (month != 0) {
        julian_day += PERSIAN_NUM_DAYS[@as(usize, @intCast(month))];
    }
    return julian_day + day;
}

/// Converts a Julian Day Number to a Jalali calendar date `(jy, jm, jd)` (1-based `jm`, 1-based `jd`).
/// Matches `date-fns-jalali/_lib/jalali.js#d2j`.
pub fn d2j(julian_day: i64): JalaaliParts {
    const days_since_epoch: i64 = julian_day - PERSIAN_EPOCH;
    let year: i64 = 1 + divTrunc(33 * days_since_epoch + 3, 12_053);

    let day_of_year: i64 = days_since_epoch - (365 * (year - 1) + divTrunc(8 * year + 21, 33));
    if (day_of_year < 0) {
        year -= 1;
        day_of_year = days_since_epoch - (365 * (year - 1) + divTrunc(8 * year + 21, 33));
    }

    let month: i64 = 0;
    if (day_of_year < 216) {
        month = divTrunc(day_of_year, 31);
    } else {
        month = divTrunc(day_of_year - 6, 30);
    }
    const day_of_month: i64 = day_of_year - PERSIAN_NUM_DAYS[@as(usize, @intCast(month))] + 1;

    return JalaaliParts{
        .jy = @as(i32, @intCast(year)),
        .jm = @as(i32, @intCast(month + 1)),
        .jd = @as(i32, @intCast(day_of_month)),
        .valid = true,
    };
}

/// Converts a Gregorian calendar date `(gy, gm, gd)` (1-based `gm`, 1-based `gd`) to Julian Day Number.
/// Matches `date-fns-jalali/_lib/jalali.js#g2d`.
pub fn g2d(gy_in: i32, gm_in: i32, gd_in: i32): i64 {
    const norm = normalizeMonth(gy_in, gm_in);
    const gy: i64 = @as(i64, norm.year);
    const gm: i64 = @as(i64, norm.month);
    const gd: i64 = @as(i64, gd_in);
    const adj: i64 = divTrunc(gm - 14, 12);

    return divTrunc(1461 * (gy + 4800 + adj), 4) +
        divTrunc(367 * (gm - 2 - 12 * adj), 12) -
        divTrunc(3 * divTrunc(gy + 4900 + adj, 100), 4) +
        gd - 32075;
}

/// Converts a Julian Day Number to a Gregorian calendar date `(gy, gm, gd)` (1-based `gm`, 1-based `gd`).
/// Matches `date-fns-jalali/_lib/jalali.js#d2g`.
pub fn d2g(jdn: i64): GregorianParts {
    let l: i64 = jdn + 68_569;
    const n: i64 = divTrunc(4 * l, 146_097);

    l = l - divTrunc(146_097 * n + 3, 4);
    const i: i64 = divTrunc(4000 * (l + 1), 1_461_001);
    l = l - divTrunc(1461 * i, 4) + 31;
    const j: i64 = divTrunc(80 * l, 2447);
    const gd: i64 = l - divTrunc(2447 * j, 80);
    l = divTrunc(j, 11);
    const gm: i64 = j + 2 - 12 * l;
    const gy: i64 = 100 * (n - 49) + i + l;

    return GregorianParts{
        .gy = @as(i32, @intCast(gy)),
        .gm = @as(i32, @intCast(gm)),
        .gd = @as(i32, @intCast(gd)),
        .valid = true,
    };
}

/// Converts a Gregorian date `(gy, gm, gd)` (1-based `gm`, `gd`) to Jalali `(jy, jm, jd)`.
pub fn toJalaali(gy: i32, gm: i32, gd: i32): JalaaliParts {
    return d2j(g2d(gy, gm, gd));
}

/// Alias for `toJalaali`.
pub fn toJalali(gy: i32, gm: i32, gd: i32): JalaaliParts {
    return toJalaali(gy, gm, gd);
}

/// Converts a Jalali date `(jy, jm, jd)` (1-based `jm`, `jd`) to Gregorian `(gy, gm, gd)`.
pub fn toGregorian(jy: i32, jm: i32, jd: i32): GregorianParts {
    return d2g(j2d(jy, jm, jd));
}

/// Returns the 0-based day of week (0 = Sunday .. 6 = Saturday) for a Julian Day Number.
pub fn jdnToWeekday(jdn: i64): i32 {
    const epoch_days = jdn - UNIX_EPOCH_JDN;
    return @as(i32, @intCast(modFloor(epoch_days + 4, 7)));
}

/// Returns the 1-based Jalali day-of-year (1..366) for a 1-based `(jm, jd)`.
pub fn jalaliDayOfYear(jm: i32, jd: i32): i32 {
    if (jm < 1 || jm > 12) return 0;
    return @as(i32, @intCast(PERSIAN_NUM_DAYS[@as(usize, @intCast(jm - 1))])) + jd;
}

// ============================================================================
// Epoch Milliseconds <-> Calendar Conversions
// ============================================================================

/// Returns true if `epoch_ms` is within valid ECMAScript Date bounds `[minTime, maxTime]`.
pub fn isEpochMsInRange(epoch_ms: i64): bool {
    return epoch_ms >= minTime && epoch_ms <= maxTime;
}

/// Converts a local/offset-adjusted epoch millisecond timestamp to JDN and time-of-day.
pub fn epochMsToJdn(epoch_ms: i64, tz_offset_min: i32): i64 {
    const adjusted = epoch_ms + @as(i64, tz_offset_min) * millisecondsInMinute;
    const epoch_days = divFloor(adjusted, millisecondsInDay);
    return epoch_days + UNIX_EPOCH_JDN;
}

/// Extracts time-of-day parts from an epoch millisecond timestamp.
pub fn epochMsToTimeParts(epoch_ms: i64, tz_offset_min: i32): TimeParts {
    const adjusted = epoch_ms + @as(i64, tz_offset_min) * millisecondsInMinute;
    const rem_day = modFloor(adjusted, millisecondsInDay);
    const hours = divTrunc(rem_day, millisecondsInHour);
    const rem_h = rem_day - hours * millisecondsInHour;
    const minutes = divTrunc(rem_h, millisecondsInMinute);
    const rem_m = rem_h - minutes * millisecondsInMinute;
    const seconds = divTrunc(rem_m, millisecondsInSecond);
    const ms = rem_m - seconds * millisecondsInSecond;
    return TimeParts{
        .hours = @as(i32, @intCast(hours)),
        .minutes = @as(i32, @intCast(minutes)),
        .seconds = @as(i32, @intCast(seconds)),
        .milliseconds = @as(i32, @intCast(ms)),
    };
}

/// Computes epoch milliseconds from a JDN and time-of-day components (allowing overflow/underflow).
pub fn jdnAndTimeToEpochMs(
    jdn: i64,
    hours: i64,
    minutes: i64,
    seconds: i64,
    milliseconds: i64,
    tz_offset_min: i32,
): i64 {
    const epoch_days = jdn - UNIX_EPOCH_JDN;
    const local_ms = epoch_days * millisecondsInDay +
        hours * millisecondsInHour +
        minutes * millisecondsInMinute +
        seconds * millisecondsInSecond +
        milliseconds;
    return local_ms - @as(i64, tz_offset_min) * millisecondsInMinute;
}

// ============================================================================
// DateTime Constructors & Decomposition
// ============================================================================

/// Creates an invalid `DateTime` (equivalent to `new Date(NaN)`).
pub fn invalidDate(): DateTime {
    return DateTime{
        .epoch_ms = 0,
        .valid = false,
        .tz_offset_min = 0,
    };
}

/// Creates a `DateTime` from a Unix epoch timestamp in milliseconds.
pub fn fromEpochMs(epoch_ms: i64): DateTime {
    if (!isEpochMsInRange(epoch_ms)) {
        return invalidDate();
    }
    return DateTime{
        .epoch_ms = epoch_ms,
        .valid = true,
        .tz_offset_min = 0,
    };
}

/// Creates a `DateTime` from Unix epoch milliseconds with a specific timezone offset (minutes east of UTC).
pub fn fromEpochMsWithOffset(epoch_ms: i64, tz_offset_min: i32): DateTime {
    if (!isEpochMsInRange(epoch_ms)) {
        return invalidDate();
    }
    return DateTime{
        .epoch_ms = epoch_ms,
        .valid = true,
        .tz_offset_min = tz_offset_min,
    };
}

/// Creates a `DateTime` from Jalali date components.
/// Note: `month` is **0-based** (0 = Farvardin .. 11 = Esfand), matching `date-fns-jalali`'s `newDate(y, m, d, ...)`.
/// Overflowing/underflowing months, days, or time values roll over cleanly just like JS `Date`.
pub fn fromJalali(
    year: i32,
    month: i32,
    day: i32,
    hours: i32,
    minutes: i32,
    seconds: i32,
    milliseconds: i32,
): DateTime {
    const jdn = j2d(year, month + 1, day);
    const ms = jdnAndTimeToEpochMs(
        jdn,
        @as(i64, hours),
        @as(i64, minutes),
        @as(i64, seconds),
        @as(i64, milliseconds),
        0,
    );
    return fromEpochMs(ms);
}

/// Creates a `DateTime` from Jalali date components with a 1-based month (`1..12`) at midnight (00:00:00.000).
pub fn fromJalaliYMD(year: i32, month_1based: i32, day: i32): DateTime {
    return fromJalali(year, month_1based - 1, day, 0, 0, 0, 0);
}

/// Creates a `DateTime` from Jalali date components with a 0-based month (`0..11`) at midnight.
pub fn newJalaliDate(year: i32, month: i32, day: i32): DateTime {
    return fromJalali(year, month, day, 0, 0, 0, 0);
}

/// Creates a `DateTime` from Jalali date components preserving a timezone offset.
pub fn fromJalaliWithOffset(
    year: i32,
    month: i32,
    day: i32,
    hours: i32,
    minutes: i32,
    seconds: i32,
    milliseconds: i32,
    tz_offset_min: i32,
): DateTime {
    const jdn = j2d(year, month + 1, day);
    const ms = jdnAndTimeToEpochMs(
        jdn,
        @as(i64, hours),
        @as(i64, minutes),
        @as(i64, seconds),
        @as(i64, milliseconds),
        tz_offset_min,
    );
    return fromEpochMsWithOffset(ms, tz_offset_min);
}

/// Creates a `DateTime` from Gregorian date components (`month` is 0-based: 0 = Jan .. 11 = Dec).
pub fn fromGregorian(
    year: i32,
    month: i32,
    day: i32,
    hours: i32,
    minutes: i32,
    seconds: i32,
    milliseconds: i32,
): DateTime {
    const jdn = g2d(year, month + 1, day);
    const ms = jdnAndTimeToEpochMs(
        jdn,
        @as(i64, hours),
        @as(i64, minutes),
        @as(i64, seconds),
        @as(i64, milliseconds),
        0,
    );
    return fromEpochMs(ms);
}

/// Creates a `DateTime` from Gregorian date components with a 1-based month (`1..12`) at midnight.
pub fn fromGregorianYMD(year: i32, month_1based: i32, day: i32): DateTime {
    return fromGregorian(year, month_1based - 1, day, 0, 0, 0, 0);
}

/// Returns the current system UTC timestamp as a `DateTime`.
pub fn now(): DateTime {
    const ms = std.time.milliTimestamp();
    return fromEpochMs(ms);
}

/// Decomposes a `DateTime` into full Jalali components (0-based month).
pub fn decomposeJalali(dt: DateTime): FullJalaliParts {
    if (!dt.valid) {
        return FullJalaliParts{ .valid = false };
    }
    const jdn = epochMsToJdn(dt.epoch_ms, dt.tz_offset_min);
    const j = d2j(jdn);
    const t = epochMsToTimeParts(dt.epoch_ms, dt.tz_offset_min);
    return FullJalaliParts{
        .year = j.jy,
        .month = j.jm - 1,
        .day = j.jd,
        .hours = t.hours,
        .minutes = t.minutes,
        .seconds = t.seconds,
        .milliseconds = t.milliseconds,
        .weekday = jdnToWeekday(jdn),
        .valid = true,
    };
}

/// Decomposes a `DateTime` into full Gregorian components (0-based month).
pub fn decomposeGregorian(dt: DateTime): FullGregorianParts {
    if (!dt.valid) {
        return FullGregorianParts{ .valid = false };
    }
    const jdn = epochMsToJdn(dt.epoch_ms, dt.tz_offset_min);
    const g = d2g(jdn);
    const t = epochMsToTimeParts(dt.epoch_ms, dt.tz_offset_min);
    return FullGregorianParts{
        .year = g.gy,
        .month = g.gm - 1,
        .day = g.gd,
        .hours = t.hours,
        .minutes = t.minutes,
        .seconds = t.seconds,
        .milliseconds = t.milliseconds,
        .weekday = jdnToWeekday(jdn),
        .valid = true,
    };
}

// ============================================================================
// Core date-fns-jalali Base Functions
// ============================================================================

/// Constructs a new `DateTime` from a reference `DateTime` (inheriting its timezone offset)
/// and a new epoch millisecond value.
pub fn constructFrom(reference: DateTime, value_ms: i64): DateTime {
    if (!isEpochMsInRange(value_ms)) {
        return invalidDate();
    }
    return DateTime{
        .epoch_ms = value_ms,
        .valid = true,
        .tz_offset_min = reference.tz_offset_min,
    };
}

/// Constructs a `DateTime` representing the current time, inheriting timezone context from `reference`.
pub fn constructNow(reference: DateTime): DateTime {
    return constructFrom(reference, std.time.milliTimestamp());
}

/// Clones / normalizes a `DateTime`. Returns invalid `DateTime` if out of range or invalid.
pub fn toDate(dt: DateTime): DateTime {
    if (!dt.valid || !isEpochMsInRange(dt.epoch_ms)) {
        return invalidDate();
    }
    return DateTime{
        .epoch_ms = dt.epoch_ms,
        .valid = true,
        .tz_offset_min = dt.tz_offset_min,
    };
}

/// Converts a Unix timestamp in milliseconds to a `DateTime`.
pub fn toDateFromMs(ms: i64): DateTime {
    return fromEpochMs(ms);
}

/// Returns `true` if the given `DateTime` is valid and within representable bounds.
pub fn isValid(dt: DateTime): bool {
    return dt.valid && isEpochMsInRange(dt.epoch_ms);
}

/// Returns `true` if the optional `DateTime` is present (mirrors JS `isDate(value)`).
pub fn isDate(value: DateTime?): bool {
    return value != null;
}

/// Transposes a `DateTime` into another timezone offset while keeping the same Jalali wall-clock
/// year, month, day, hours, minutes, seconds, and milliseconds.
pub fn transpose(dt: DateTime, target_tz_offset_min: i32): DateTime {
    if (!isValid(dt)) return invalidDate();
    const p = decomposeJalali(dt);
    return fromJalaliWithOffset(
        p.year,
        p.month,
        p.day,
        p.hours,
        p.minutes,
        p.seconds,
        p.milliseconds,
        target_tz_offset_min,
    );
}

// ============================================================================
// Global Default Options (getDefaultOptions / setDefaultOptions)
// ============================================================================

let g_default_options: DefaultOptions = DefaultOptions{};

/// Returns a copy of the current global default options.
pub fn getDefaultOptions(): DefaultOptions {
    return g_default_options;
}

/// Updates the global default options.
pub fn setDefaultOptions(new_options: DefaultOptions) {
    g_default_options = new_options;
}

/// Resets the global default options back to Jalali `fa-IR` defaults (weekStartsOn = 6, firstWeekContainsDate = 1).
pub fn resetDefaultOptions() {
    g_default_options = DefaultOptions{};
}

/// Resolves the effective `week_starts_on` (0..6) from optional `WeekOptions`, locale, and global defaults.
pub fn resolveWeekStartsOn(opts: WeekOptions?): i32 {
    if (o := opts) {
        if (w := o.week_starts_on) {
            return @as(i32, @intCast(modFloor(@as(i64, w), 7)));
        }
        if (loc := o.locale) {
            return switch (loc) {
                LocaleCode.FaIR => 6,
                LocaleCode.EnUS => 0,
            };
        }
    }
    return @as(i32, @intCast(modFloor(@as(i64, g_default_options.week_starts_on), 7)));
}

/// Resolves the effective `first_week_contains_date` (1 or 4) from optional `WeekOptions`, locale, and global defaults.
pub fn resolveFirstWeekContainsDate(opts: WeekOptions?): i32 {
    if (o := opts) {
        if (f := o.first_week_contains_date) {
            return if (f == 4) 4 else 1;
        }
        if (o.locale != null) {
            return 1;
        }
    }
    return if (g_default_options.first_week_contains_date == 4) 4 else 1;
}

/// Resolves the effective `LocaleCode` from an optional override or global default.
pub fn resolveLocale(loc: LocaleCode?): LocaleCode {
    if (l := loc) return l;
    return g_default_options.locale;
}

// ============================================================================
// Rounding & Numeric Helpers
// ============================================================================

/// Applies a `RoundingMethod` to a floating-point value and returns an `i64`.
/// Mirrors `date-fns-jalali/_lib/getRoundingMethod.js`.
pub fn applyRounding(val: f64, method: RoundingMethod): i64 {
    if (std.math.isNan(val) || std.math.isInf(val)) return 0;
    const res: f64 = switch (method) {
        RoundingMethod.Trunc => @trunc(val),
        RoundingMethod.Floor => @floor(val),
        RoundingMethod.Ceil => @ceil(val),
        RoundingMethod.Round => @round(val),
    };
    if (res == 0.0) return 0;
    return @as(i64, @intFromFloat(res));
}

/// Divides two integers as floating-point and applies the specified `RoundingMethod`.
pub fn divideAndRound(numerator: i64, denominator: i64, method: RoundingMethod): i64 {
    if (denominator == 0) return 0;
    const f_num: f64 = @as(f64, @floatFromInt(numerator));
    const f_den: f64 = @as(f64, @floatFromInt(denominator));
    return applyRounding(f_num / f_den, method);
}

/// Returns the smaller of two `i64` values.
pub fn minI64(a: i64, b: i64): i64 {
    return if (a < b) a else b;
}

/// Returns the larger of two `i64` values.
pub fn maxI64(a: i64, b: i64): i64 {
    return if (a > b) a else b;
}

/// Returns the smaller of two `i32` values.
pub fn minI32(a: i32, b: i32): i32 {
    return if (a < b) a else b;
}

/// Returns the larger of two `i32` values.
pub fn maxI32(a: i32, b: i32): i32 {
    return if (a > b) a else b;
}

/// Returns the absolute value of a signed `i64`.
pub fn absI64(v: i64): i64 {
    return if (v < 0) -v else v;
}

/// Returns the sign of an `i64`: `-1`, `0`, or `1`.
pub fn signI64(v: i64): i32 {
    if (v < 0) return -1;
    if (v > 0) return 1;
    return 0;
}

// ============================================================================
// Duration & Interval Helpers
// ============================================================================

/// Creates a `Duration` with all fields explicitly set to zero.
pub fn emptyDuration(): Duration {
    return Duration{};
}

/// Returns `true` if all components of a `Duration` are zero.
pub fn isZeroDuration(d: Duration): bool {
    return d.years == 0 &&
        d.months == 0 &&
        d.weeks == 0 &&
        d.days == 0 &&
        d.hours == 0 &&
        d.minutes == 0 &&
        d.seconds == 0;
}

/// Negates every component of a `Duration`.
pub fn negateDuration(d: Duration): Duration {
    return Duration{
        .years = -d.years,
        .months = -d.months,
        .weeks = -d.weeks,
        .days = -d.days,
        .hours = -d.hours,
        .minutes = -d.minutes,
        .seconds = -d.seconds,
        .has_years = d.has_years,
        .has_months = d.has_months,
        .has_weeks = d.has_weeks,
        .has_days = d.has_days,
        .has_hours = d.has_hours,
        .has_minutes = d.has_minutes,
        .has_seconds = d.has_seconds,
    };
}

/// Normalizes an `Interval` so both endpoints are valid `DateTime` values.
pub fn normalizeInterval(iv: Interval): Interval {
    return Interval{
        .start = toDate(iv.start),
        .end = toDate(iv.end),
    };
}

/// Returns `true` if an `Interval` has two valid endpoints.
pub fn isValidInterval(iv: Interval): bool {
    return isValid(iv.start) && isValid(iv.end);
}

/// Returns `true` if an `Interval` is valid and `start <= end`.
pub fn isOrderedInterval(iv: Interval): bool {
    return isValidInterval(iv) && iv.start.epoch_ms <= iv.end.epoch_ms;
}

// ============================================================================
// Small ASCII & Zero-Padding Utilities (reusing cap:ascii)
// ============================================================================

/// Parses an unsigned decimal integer from an ASCII slice; returns `null` on empty or non-digit input.
pub fn parseUnsignedAsciiInt(s: []const u8): i64? {
    if (s.len == 0) return null;
    let acc: i64 = 0;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        if (!isDigit(s[i])) return null;
        acc = acc * 10 + @as(i64, s[i] - '0');
    }
    return acc;
}

/// Parses a signed decimal integer from an ASCII slice; returns `null` on invalid input.
pub fn parseSignedAsciiInt(s: []const u8): i64? {
    if (s.len == 0) return null;
    let neg: bool = false;
    let idx: usize = 0;
    if (s[0] == '-') {
        neg = true;
        idx = 1;
    } else if (s[0] == '+') {
        idx = 1;
    }
    if (idx >= s.len) return null;
    const raw = parseUnsignedAsciiInt(s[idx..]);
    if (v := raw) {
        return if (neg) -v else v;
    }
    return null;
}

/// Trims leading and trailing ASCII whitespace using `cap:ascii.isSpace`.
pub fn trimAsciiSpace(s: []const u8): []const u8 {
    let start: usize = 0;
    let end: usize = s.len;
    while (start < end && isSpace(s[start])) : (start += 1) {}
    while (end > start && isSpace(s[end - 1])) : (end -= 1) {}
    return s[start..end];
}

/// Appends a zero-padded integer (with optional leading '-' for negative numbers) to `out`.
pub fn appendZeroPadded(
    out: *std.ArrayList(u8),
    allocator: std.mem.Allocator,
    value: i64,
    width: usize,
): void! {
    let v = value;
    if (v < 0) {
        try out.append(allocator, '-');
        v = -v;
    }
    let buf: [32]u8 = undefined;
    let len: usize = 0;
    if (v == 0) {
        buf[0] = '0';
        len = 1;
    } else {
        let tmp = v;
        while (tmp > 0 && len < 32) : (len += 1) {
            buf[len] = @as(u8, @intCast(@rem(tmp, 10))) + '0';
            tmp = @divTrunc(tmp, 10);
        }
    }
    if (len < width) {
        let pad: usize = width - len;
        while (pad > 0) : (pad -= 1) {
            try out.append(allocator, '0');
        }
    }
    let k: usize = len;
    while (k > 0) {
        k -= 1;
        try out.append(allocator, buf[k]);
    }
}
