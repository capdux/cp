// Multi-epoch astronomical & civil time-scale conversions (JDN, MJD, Rata Die, Excel Serial,
// GPS Week, J2000, Unix us/ns) and Jalali Nowruz / leap-year anchor verification utilities.

const std = @import("std");
import {
    DateTime,
    JalaaliParts,
    GregorianParts,
    Interval,
    UNIX_EPOCH_JDN,
    PERSIAN_EPOCH,
    millisecondsInDay,
    millisecondsInSecond,
    isValid,
    invalidDate,
    fromEpochMs,
    fromEpochMsWithOffset,
    fromJalaliYMD,
    fromGregorianYMD,
    j2d,
    d2j,
    g2d,
    d2g,
    toJalaali,
    toGregorian,
    isLeapJalaaliYear,
    jalaaliMonthLength,
    jalaliYearLength,
    epochMsToJdn,
    epochMsToTimeParts,
    jdnAndTimeToEpochMs,
    jdnToWeekday,
    divFloor,
    modFloor,
} from "./core.cp";

// ============================================================================
// Epoch Offset Constants
// ============================================================================

/// Julian Day Number of Modified Julian Date epoch (1858-11-17 00:00 UTC).
pub const MJD_EPOCH_JDN: i64 = 2_400_001;

/// Julian Day Number of Rata Die epoch (0001-01-01 proleptic Gregorian).
pub const RATA_DIE_EPOCH_JDN: i64 = 1_721_426;

/// Julian Day Number of Excel 1900 date system epoch (1899-12-30, accounting for Lotus 1-2-3 leap bug).
pub const EXCEL_1900_EPOCH_JDN: i64 = 2_415_019;

/// Julian Day Number of Excel 1904 (Mac) date system epoch (1904-01-01).
pub const EXCEL_1904_EPOCH_JDN: i64 = 2_416_481;

/// Unix epoch milliseconds of GPS epoch (1980-01-06 00:00:00 UTC).
pub const GPS_EPOCH_MS: i64 = 315_964_800_000;

/// Unix epoch milliseconds of J2000.0 astronomical epoch (2000-01-01 12:00:00 TT/UTC).
pub const J2000_EPOCH_MS: i64 = 946_728_000_000;

/// Seconds between NTP epoch (1900-01-01) and Unix epoch (1970-01-01).
pub const NTP_UNIX_DELTA_SEC: i64 = 2_208_988_800;

// ============================================================================
// Astronomical & Civil Epoch Conversions
// ============================================================================

/// Converts `DateTime` to Julian Date (floating-point days since 4713 BC Jan 1 12:00 UTC).
pub fn toJulianDate(dt: DateTime): f64? {
    if (!isValid(dt)) return null;
    const days = @as(f64, @floatFromInt(dt.epoch_ms)) / @as(f64, @floatFromInt(millisecondsInDay));
    return days + 2440587.5;
}

/// Converts a floating-point Julian Date to a UTC `DateTime`.
pub fn fromJulianDate(jd: f64): DateTime {
    if (std.math.isNan(jd) || std.math.isInf(jd)) return invalidDate();
    const ms_f = (jd - 2440587.5) * @as(f64, @floatFromInt(millisecondsInDay));
    return fromEpochMs(@as(i64, @intFromFloat(@round(ms_f))));
}

/// Converts `DateTime` to Modified Julian Date (MJD = JD - 2400000.5).
pub fn toModifiedJulianDate(dt: DateTime): f64? {
    const jd = toJulianDate(dt) ?? return null;
    return jd - 2400000.5;
}

/// Converts a Modified Julian Date (MJD) to a UTC `DateTime`.
pub fn fromModifiedJulianDate(mjd: f64): DateTime {
    return fromJulianDate(mjd + 2400000.5);
}

/// Converts `DateTime` to integer Rata Die (days since 0001-01-01 proleptic Gregorian = 1).
pub fn toRataDie(dt: DateTime): i64? {
    if (!isValid(dt)) return null;
    const jdn = epochMsToJdn(dt.epoch_ms, dt.tz_offset_min);
    return jdn - RATA_DIE_EPOCH_JDN + 1;
}

/// Converts an integer Rata Die day number to a UTC midnight `DateTime`.
pub fn fromRataDie(rd: i64): DateTime {
    const jdn = rd + RATA_DIE_EPOCH_JDN - 1;
    return fromEpochMs(jdnAndTimeToEpochMs(jdn, 0, 0, 0, 0, 0));
}

/// Converts `DateTime` to an Excel 1900-system serial date number (with fractional time-of-day).
pub fn toExcelSerial1900(dt: DateTime): f64? {
    if (!isValid(dt)) return null;
    const unix_to_excel_days: f64 = 25569.0; // days between 1899-12-30 and 1970-01-01
    return @as(f64, @floatFromInt(dt.epoch_ms)) / @as(f64, @floatFromInt(millisecondsInDay)) + unix_to_excel_days;
}

/// Converts an Excel 1900-system serial date number to a UTC `DateTime`.
pub fn fromExcelSerial1900(serial: f64): DateTime {
    if (std.math.isNan(serial) || std.math.isInf(serial)) return invalidDate();
    const ms_f = (serial - 25569.0) * @as(f64, @floatFromInt(millisecondsInDay));
    return fromEpochMs(@as(i64, @intFromFloat(@round(ms_f))));
}

/// Converts `DateTime` to an Excel 1904 (Mac) serial date number.
pub fn toExcelSerial1904(dt: DateTime): f64? {
    if (!isValid(dt)) return null;
    const unix_to_1904_days: f64 = 24107.0;
    return @as(f64, @floatFromInt(dt.epoch_ms)) / @as(f64, @floatFromInt(millisecondsInDay)) + unix_to_1904_days;
}

/// Converts an Excel 1904 (Mac) serial date number to a UTC `DateTime`.
pub fn fromExcelSerial1904(serial: f64): DateTime {
    if (std.math.isNan(serial) || std.math.isInf(serial)) return invalidDate();
    const ms_f = (serial - 24107.0) * @as(f64, @floatFromInt(millisecondsInDay));
    return fromEpochMs(@as(i64, @intFromFloat(@round(ms_f))));
}

/// Converts `DateTime` to NTP seconds since 1900-01-01 00:00:00 UTC.
pub fn toNtpSeconds(dt: DateTime): i64? {
    if (!isValid(dt)) return null;
    return divFloor(dt.epoch_ms, millisecondsInSecond) + NTP_UNIX_DELTA_SEC;
}

/// Converts NTP seconds since 1900-01-01 00:00:00 UTC to a UTC `DateTime`.
pub fn fromNtpSeconds(ntp_sec: i64): DateTime {
    const unix_sec = ntp_sec - NTP_UNIX_DELTA_SEC;
    return fromEpochMs(unix_sec * millisecondsInSecond);
}

/// GPS week and seconds-of-week representation.
pub struct GpsTime {
    pub week: i64 = 0,
    pub seconds_of_week: i64 = 0,
    pub milliseconds: i64 = 0,
}

/// Converts `DateTime` to GPS week and seconds-of-week (without leap-second offset).
pub fn toGpsTime(dt: DateTime): GpsTime? {
    if (!isValid(dt)) return null;
    const delta_ms = dt.epoch_ms - GPS_EPOCH_MS;
    const ms_per_week: i64 = 7 * millisecondsInDay;
    const week = divFloor(delta_ms, ms_per_week);
    const rem_ms = modFloor(delta_ms, ms_per_week);
    return GpsTime{
        .week = week,
        .seconds_of_week = divFloor(rem_ms, millisecondsInSecond),
        .milliseconds = modFloor(rem_ms, millisecondsInSecond),
    };
}

/// Converts a `GpsTime` back into a UTC `DateTime`.
pub fn fromGpsTime(gps: GpsTime): DateTime {
    const ms_per_week: i64 = 7 * millisecondsInDay;
    const epoch_ms = GPS_EPOCH_MS + gps.week * ms_per_week +
        gps.seconds_of_week * millisecondsInSecond + gps.milliseconds;
    return fromEpochMs(epoch_ms);
}

/// Returns Julian centuries since J2000.0 (`(JD - 2451545.0) / 36525.0`).
pub fn toJulianCenturiesJ2000(dt: DateTime): f64? {
    if (!isValid(dt)) return null;
    const days = @as(f64, @floatFromInt(dt.epoch_ms - J2000_EPOCH_MS)) / @as(f64, @floatFromInt(millisecondsInDay));
    return days / 36525.0;
}

/// Converts `DateTime` to Unix microseconds (`epoch_ms * 1000`).
pub fn toUnixMicroseconds(dt: DateTime): i64? {
    if (!isValid(dt)) return null;
    return dt.epoch_ms * 1_000;
}

/// Creates a `DateTime` from Unix microseconds (floored to milliseconds).
pub fn fromUnixMicroseconds(us: i64): DateTime {
    return fromEpochMs(divFloor(us, 1_000));
}

/// Converts `DateTime` to Unix nanoseconds (`i128`).
pub fn toUnixNanoseconds(dt: DateTime): i128? {
    if (!isValid(dt)) return null;
    return @as(i128, dt.epoch_ms) * 1_000_000;
}

/// Creates a `DateTime` from Unix nanoseconds (`i128`, floored to milliseconds).
pub fn fromUnixNanoseconds(ns: i128): DateTime {
    const ms_128 = @divFloor(ns, 1_000_000);
    if (ms_128 < -8_640_000_000_000_000 || ms_128 > 8_640_000_000_000_000) {
        return invalidDate();
    }
    return fromEpochMs(@as(i64, @intCast(ms_128)));
}

// ============================================================================
// Jalali Nowruz Reference Anchor Table & Self-Verification Utilities
// ============================================================================

/// Pre-verified Nowruz anchor entry mapping a Jalali year to its Gregorian Nowruz date and leap flag.
pub struct NowruzAnchor {
    pub jy: i32 = 0,
    pub gy: i32 = 0,
    pub gm: i32 = 3,
    pub gd: i32 = 21,
    pub is_leap: bool = false,
    pub jdn: i64 = 0,
    pub weekday: i32 = 0,
}

/// Canonical anchor table for modern Jalali years `1380..1420` SH (2001..2041 CE),
/// cross-checked against `date-fns-jalali@4.4.0-2` arithmetic conversion.
pub const MODERN_NOWRUZ_ANCHORS: [41]NowruzAnchor = [
    NowruzAnchor{ .jy = 1380, .gy = 2001, .gm = 3, .gd = 21, .is_leap = false, .jdn = 2451990, .weekday = 3 },
    NowruzAnchor{ .jy = 1381, .gy = 2002, .gm = 3, .gd = 21, .is_leap = false, .jdn = 2452355, .weekday = 4 },
    NowruzAnchor{ .jy = 1382, .gy = 2003, .gm = 3, .gd = 21, .is_leap = false, .jdn = 2452720, .weekday = 5 },
    NowruzAnchor{ .jy = 1383, .gy = 2004, .gm = 3, .gd = 20, .is_leap = true,  .jdn = 2453085, .weekday = 6 },
    NowruzAnchor{ .jy = 1384, .gy = 2005, .gm = 3, .gd = 21, .is_leap = false, .jdn = 2453451, .weekday = 1 },
    NowruzAnchor{ .jy = 1385, .gy = 2006, .gm = 3, .gd = 21, .is_leap = false, .jdn = 2453816, .weekday = 2 },
    NowruzAnchor{ .jy = 1386, .gy = 2007, .gm = 3, .gd = 21, .is_leap = false, .jdn = 2454181, .weekday = 3 },
    NowruzAnchor{ .jy = 1387, .gy = 2008, .gm = 3, .gd = 20, .is_leap = true,  .jdn = 2454546, .weekday = 4 },
    NowruzAnchor{ .jy = 1388, .gy = 2009, .gm = 3, .gd = 21, .is_leap = false, .jdn = 2454912, .weekday = 6 },
    NowruzAnchor{ .jy = 1389, .gy = 2010, .gm = 3, .gd = 21, .is_leap = false, .jdn = 2455277, .weekday = 0 },
    NowruzAnchor{ .jy = 1390, .gy = 2011, .gm = 3, .gd = 21, .is_leap = false, .jdn = 2455642, .weekday = 1 },
    NowruzAnchor{ .jy = 1391, .gy = 2012, .gm = 3, .gd = 20, .is_leap = true,  .jdn = 2456007, .weekday = 2 },
    NowruzAnchor{ .jy = 1392, .gy = 2013, .gm = 3, .gd = 21, .is_leap = false, .jdn = 2456373, .weekday = 4 },
    NowruzAnchor{ .jy = 1393, .gy = 2014, .gm = 3, .gd = 21, .is_leap = false, .jdn = 2456738, .weekday = 5 },
    NowruzAnchor{ .jy = 1394, .gy = 2015, .gm = 3, .gd = 21, .is_leap = false, .jdn = 2457103, .weekday = 6 },
    NowruzAnchor{ .jy = 1395, .gy = 2016, .gm = 3, .gd = 20, .is_leap = true,  .jdn = 2457468, .weekday = 0 },
    NowruzAnchor{ .jy = 1396, .gy = 2017, .gm = 3, .gd = 21, .is_leap = false, .jdn = 2457834, .weekday = 2 },
    NowruzAnchor{ .jy = 1397, .gy = 2018, .gm = 3, .gd = 21, .is_leap = false, .jdn = 2458199, .weekday = 3 },
    NowruzAnchor{ .jy = 1398, .gy = 2019, .gm = 3, .gd = 21, .is_leap = false, .jdn = 2458564, .weekday = 4 },
    NowruzAnchor{ .jy = 1399, .gy = 2020, .gm = 3, .gd = 20, .is_leap = true,  .jdn = 2458929, .weekday = 5 },
    NowruzAnchor{ .jy = 1400, .gy = 2021, .gm = 3, .gd = 21, .is_leap = false, .jdn = 2459295, .weekday = 0 },
    NowruzAnchor{ .jy = 1401, .gy = 2022, .gm = 3, .gd = 21, .is_leap = false, .jdn = 2459660, .weekday = 1 },
    NowruzAnchor{ .jy = 1402, .gy = 2023, .gm = 3, .gd = 21, .is_leap = false, .jdn = 2460025, .weekday = 2 },
    NowruzAnchor{ .jy = 1403, .gy = 2024, .gm = 3, .gd = 20, .is_leap = true,  .jdn = 2460390, .weekday = 3 },
    NowruzAnchor{ .jy = 1404, .gy = 2025, .gm = 3, .gd = 21, .is_leap = false, .jdn = 2460756, .weekday = 5 },
    NowruzAnchor{ .jy = 1405, .gy = 2026, .gm = 3, .gd = 21, .is_leap = false, .jdn = 2461121, .weekday = 6 },
    NowruzAnchor{ .jy = 1406, .gy = 2027, .gm = 3, .gd = 21, .is_leap = false, .jdn = 2461486, .weekday = 0 },
    NowruzAnchor{ .jy = 1407, .gy = 2028, .gm = 3, .gd = 20, .is_leap = false, .jdn = 2461851, .weekday = 1 },
    NowruzAnchor{ .jy = 1408, .gy = 2029, .gm = 3, .gd = 20, .is_leap = true,  .jdn = 2462216, .weekday = 2 },
    NowruzAnchor{ .jy = 1409, .gy = 2030, .gm = 3, .gd = 21, .is_leap = false, .jdn = 2462582, .weekday = 4 },
    NowruzAnchor{ .jy = 1410, .gy = 2031, .gm = 3, .gd = 21, .is_leap = false, .jdn = 2462947, .weekday = 5 },
    NowruzAnchor{ .jy = 1411, .gy = 2032, .gm = 3, .gd = 20, .is_leap = false, .jdn = 2463312, .weekday = 6 },
    NowruzAnchor{ .jy = 1412, .gy = 2033, .gm = 3, .gd = 20, .is_leap = true,  .jdn = 2463677, .weekday = 0 },
    NowruzAnchor{ .jy = 1413, .gy = 2034, .gm = 3, .gd = 21, .is_leap = false, .jdn = 2464043, .weekday = 2 },
    NowruzAnchor{ .jy = 1414, .gy = 2035, .gm = 3, .gd = 21, .is_leap = false, .jdn = 2464408, .weekday = 3 },
    NowruzAnchor{ .jy = 1415, .gy = 2036, .gm = 3, .gd = 20, .is_leap = false, .jdn = 2464773, .weekday = 4 },
    NowruzAnchor{ .jy = 1416, .gy = 2037, .gm = 3, .gd = 20, .is_leap = true,  .jdn = 2465138, .weekday = 5 },
    NowruzAnchor{ .jy = 1417, .gy = 2038, .gm = 3, .gd = 21, .is_leap = false, .jdn = 2465504, .weekday = 0 },
    NowruzAnchor{ .jy = 1418, .gy = 2039, .gm = 3, .gd = 21, .is_leap = false, .jdn = 2465869, .weekday = 1 },
    NowruzAnchor{ .jy = 1419, .gy = 2040, .gm = 3, .gd = 20, .is_leap = false, .jdn = 2466234, .weekday = 2 },
    NowruzAnchor{ .jy = 1420, .gy = 2041, .gm = 3, .gd = 20, .is_leap = true,  .jdn = 2466599, .weekday = 3 },
];

/// Looks up the `NowruzAnchor` for Jalali year `jy` (fast O(1) table hit for `1380..1420`,
/// exact arithmetic fallback for all other years).
pub fn lookupNowruzAnchor(jy: i32): NowruzAnchor {
    if (jy >= 1380 && jy <= 1420) {
        return MODERN_NOWRUZ_ANCHORS[@as(usize, @intCast(jy - 1380))];
    }
    const jdn = j2d(jy, 1, 1);
    const g = d2g(jdn);
    return NowruzAnchor{
        .jy = jy,
        .gy = g.gy,
        .gm = g.gm,
        .gd = g.gd,
        .is_leap = isLeapJalaaliYear(jy),
        .jdn = jdn,
        .weekday = jdnToWeekday(jdn),
    };
}

/// Verifies every single day of Jalali year `jy` round-trips cleanly through
/// `j2d -> d2g -> g2d -> d2j` with zero discrepancies.
pub fn verifyJalaliYearRoundTrip(jy: i32): bool {
    let m: i32 = 1;
    while (m <= 12) : (m += 1) {
        const len = jalaaliMonthLength(jy, m);
        let d: i32 = 1;
        while (d <= len) : (d += 1) {
            const jdn = j2d(jy, m, d);
            const g = d2g(jdn);
            const jdn2 = g2d(g.gy, g.gm, g.gd);
            if (jdn != jdn2) return false;
            const j_back = d2j(jdn2);
            if (j_back.jy != jy || j_back.jm != m || j_back.jd != d) return false;
        }
    }
    return true;
}

/// Returns the inclusive `[start, end]` UTC `Interval` covering the entire Jalali year `jy`.
pub fn jalaliYearEpochBounds(jy: i32): Interval {
    const start_jdn = j2d(jy, 1, 1);
    const end_jdn = j2d(jy, 12, jalaaliMonthLength(jy, 12));
    return Interval{
        .start = fromEpochMs(jdnAndTimeToEpochMs(start_jdn, 0, 0, 0, 0, 0)),
        .end = fromEpochMs(jdnAndTimeToEpochMs(end_jdn, 23, 59, 59, 999, 0)),
    };
}
