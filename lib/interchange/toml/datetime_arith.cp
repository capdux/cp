// Source: crates.io/toml (https://github.com/toml-rs/toml)
// Calendar arithmetic, civil/Unix epoch conversions, UTC offset normalization, and weekday/ISO-week helpers for `toml_datetime`.

const std = @import("std");
import { Date, Time, Offset, Datetime, DatetimeKind, isLeapYear, daysInMonth } from "./datetime.cp";

/// Compile-time feature gate for `toml_datetime` calendar arithmetic and Unix timestamp conversions.
const FEATURE_TOML_DATETIME_ARITH: bool = true;

/// Seconds per standard minute, hour, and day.
pub const SECS_PER_MINUTE: i64 = 60;
pub const SECS_PER_HOUR: i64 = 3600;
pub const SECS_PER_DAY: i64 = 86400;
pub const NANOS_PER_SEC: i64 = 1000000000;

/// Day of the week (ISO 8601 Monday = 1 .. Sunday = 7, stored 0..6 for CP enum safety).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum Weekday: u8 {
    Monday = 0,
    Tuesday = 1,
    Wednesday = 2,
    Thursday = 3,
    Friday = 4,
    Saturday = 5,
    Sunday = 6,

    /// Returns the 1-based ISO 8601 weekday number (`1` = Monday .. `7` = Sunday).
    pub fn isoNumber(): u8 {
        return @intFromEnum(_) + 1;
    }

    /// Returns the 3-letter English abbreviation (`"Mon"`, `"Tue"`, ...).
    pub fn shortName(): []const u8 {
        switch (_) {
            .Monday => return "Mon",
            .Tuesday => return "Tue",
            .Wednesday => return "Wed",
            .Thursday => return "Thu",
            .Friday => return "Fri",
            .Saturday => return "Sat",
            .Sunday => return "Sun",
        }
    }

    /// Returns the full English weekday name.
    pub fn fullName(): []const u8 {
        switch (_) {
            .Monday => return "Monday",
            .Tuesday => return "Tuesday",
            .Wednesday => return "Wednesday",
            .Thursday => return "Thursday",
            .Friday => return "Friday",
            .Saturday => return "Saturday",
            .Sunday => return "Sunday",
        }
    }
}

/// Signed duration expressed in whole seconds and sub-second nanoseconds (`-999_999_999..=+999_999_999`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct DatetimeDuration {
    /// Whole seconds (signed).
    pub secs: i64 = 0,
    /// Sub-second nanoseconds (same sign as `secs` when non-zero).
    pub nanos: i32 = 0,

    /// Creates a normalized `DatetimeDuration` from `secs` and `nanos`.
    pub static fn new(secs: i64, nanos: i32): DatetimeDuration {
        let total_s = secs + @divTrunc(nanos as i64, NANOS_PER_SEC);
        let rem_n = @rem(nanos as i64, NANOS_PER_SEC) as i32;
        return DatetimeDuration{ secs: total_s, nanos: rem_n };
    }

    /// Creates a duration from whole days.
    pub static fn fromDays(days: i64): DatetimeDuration {
        return DatetimeDuration{ secs: days * SECS_PER_DAY, nanos: 0 };
    }

    /// Creates a duration from whole hours.
    pub static fn fromHours(hours: i64): DatetimeDuration {
        return DatetimeDuration{ secs: hours * SECS_PER_HOUR, nanos: 0 };
    }

    /// Creates a duration from whole minutes.
    pub static fn fromMinutes(mins: i64): DatetimeDuration {
        return DatetimeDuration{ secs: mins * SECS_PER_MINUTE, nanos: 0 };
    }

    /// Creates a duration from whole seconds.
    pub static fn fromSeconds(secs: i64): DatetimeDuration {
        return DatetimeDuration{ secs: secs, nanos: 0 };
    }

    /// Creates a duration from milliseconds.
    pub static fn fromMillis(ms: i64): DatetimeDuration {
        let s = @divTrunc(ms, 1000);
        let rem = @rem(ms, 1000) * 1000000;
        return DatetimeDuration{ secs: s, nanos: rem as i32 };
    }

    /// Returns total whole milliseconds (truncating sub-millisecond nanoseconds).
    pub fn totalMillis(): i64 {
        return (_.secs * 1000) + @divTrunc(_.nanos as i64, 1000000);
    }

    /// Returns `true` if the duration is strictly negative.
    pub fn isNegative(): bool {
        return _.secs < 0 or (_.secs == 0 and _.nanos < 0);
    }

    /// Returns the negated duration.
    pub fn negate(): DatetimeDuration {
        return DatetimeDuration{ secs: -_.secs, nanos: -_.nanos };
    }

    /// Adds two `DatetimeDuration`s.
    pub fn add(other: DatetimeDuration): DatetimeDuration {
        return DatetimeDuration.new(_.secs + other.secs, _.nanos + other.nanos);
    }

    /// Subtracts `other` from `self`.
    pub fn sub(other: DatetimeDuration): DatetimeDuration {
        return _.add(other.negate());
    }
}

/// Converts a Gregorian `Date` into signed days since the Unix epoch (`1970-01-01` = 0)
/// using Howard Hinnant's proleptic Gregorian algorithm.
@cfg(FEATURE_TOML_DATETIME_ARITH)
pub fn daysFromCivil(d: Date): i64 {
    let y: i64 = d.year as i64;
    let m: i64 = d.month as i64;
    let day: i64 = d.day as i64;
    if (m <= 2) {
        y -= 1;
    }
    let era: i64 = @divFloor(y, 400);
    let yoe: i64 = y - era * 400;
    let mp: i64 = if (m > 2) { m - 3 } else { m + 9 };
    let doy: i64 = @divTrunc(153 * mp + 2, 5) + day - 1;
    let doe: i64 = yoe * 365 + @divTrunc(yoe, 4) - @divTrunc(yoe, 100) + doy;
    return era * 146097 + doe - 719468;
}

/// Converts signed days since the Unix epoch (`1970-01-01` = 0) back into a Gregorian `Date`
/// (returns `null` if the resulting year is outside TOML's `0000..=9999` range).
@cfg(FEATURE_TOML_DATETIME_ARITH)
pub fn civilFromDays(z_in: i64): Date? {
    let z = z_in + 719468;
    let era: i64 = @divFloor(z, 146097);
    let doe: i64 = z - era * 146097;
    let yoe: i64 = @divTrunc(doe - @divTrunc(doe, 1460) + @divTrunc(doe, 36524) - @divTrunc(doe, 146096), 365);
    let y: i64 = yoe + era * 400;
    let doy: i64 = doe - (365 * yoe + @divTrunc(yoe, 4) - @divTrunc(yoe, 100));
    let mp: i64 = @divTrunc(5 * doy + 2, 153);
    let d: i64 = doy - @divTrunc(153 * mp + 2, 5) + 1;
    let m: i64 = if (mp < 10) { mp + 3 } else { mp - 9 };
    if (m <= 2) {
        y += 1;
    }
    if (y < 0 or y > 9999) {
        return null;
    }
    return Date.new(y as u16, m as u8, d as u8);
}

/// Computes the `Weekday` of `d` (1970-01-01 was a Thursday).
@cfg(FEATURE_TOML_DATETIME_ARITH)
pub fn dateWeekday(d: Date): Weekday {
    let days = daysFromCivil(d);
    // Thursday is index 3 (Monday = 0)
    let rem = @mod(days + 3, 7);
    if (rem == 0) { return .Monday; }
    if (rem == 1) { return .Tuesday; }
    if (rem == 2) { return .Wednesday; }
    if (rem == 3) { return .Thursday; }
    if (rem == 4) { return .Friday; }
    if (rem == 5) { return .Saturday; }
    return .Sunday;
}

/// Adds `delta_days` (positive or negative) to `d`.
@cfg(FEATURE_TOML_DATETIME_ARITH)
pub fn dateAddDays(d: Date, delta_days: i64): Date? {
    return civilFromDays(daysFromCivil(d) + delta_days);
}

/// Returns the signed number of calendar days between `a` and `b` (`a - b`).
@cfg(FEATURE_TOML_DATETIME_ARITH)
pub fn dateDiffDays(a: Date, b: Date): i64 {
    return daysFromCivil(a) - daysFromCivil(b);
}

/// Converts a `Time` into whole seconds since midnight (`0..=86400`).
@cfg(FEATURE_TOML_DATETIME_ARITH)
pub fn timeSecondsSinceMidnight(t: Time): i64 {
    return ((t.hour as i64) * SECS_PER_HOUR)
        + ((t.minute as i64) * SECS_PER_MINUTE)
        + (t.secondOrZero() as i64);
}

/// Converts seconds since midnight (`0..=86399`) and optional nanoseconds into a `Time`.
@cfg(FEATURE_TOML_DATETIME_ARITH)
pub fn timeFromSecondsSinceMidnight(secs_in: i64, nanos: u32?): Time {
    let clamped = @mod(secs_in, SECS_PER_DAY);
    let h = @divTrunc(clamped, SECS_PER_HOUR) as u8;
    let rem = @rem(clamped, SECS_PER_HOUR);
    let m = @divTrunc(rem, SECS_PER_MINUTE) as u8;
    let s = @rem(rem, SECS_PER_MINUTE) as u8;
    return Time.new(h, m, s, nanos);
}

/// Converts an Offset Date-Time (or Local Date-Time treated as UTC) into Unix timestamp seconds since `1970-01-01T00:00:00Z`.
@cfg(FEATURE_TOML_DATETIME_ARITH)
pub fn datetimeToUnixSeconds(dt: Datetime): i64? {
    if (d := dt.date) {
        let day_secs = daysFromCivil(d) * SECS_PER_DAY;
        let time_secs: i64 = 0;
        if (t := dt.time) {
            time_secs = timeSecondsSinceMidnight(t);
        }
        let offset_secs: i64 = 0;
        if (o := dt.offset) {
            offset_secs = (o.totalMinutes() as i64) * SECS_PER_MINUTE;
        }
        return day_secs + time_secs - offset_secs;
    }
    return null;
}

/// Converts Unix timestamp seconds (and optional nanoseconds) into a UTC Offset Date-Time (`Z`).
@cfg(FEATURE_TOML_DATETIME_ARITH)
pub fn datetimeFromUnixSeconds(unix_secs: i64, nanos: u32?): Datetime? {
    let days = @divFloor(unix_secs, SECS_PER_DAY);
    let rem_secs = @mod(unix_secs, SECS_PER_DAY);
    if (d := civilFromDays(days)) {
        let t = timeFromSecondsSinceMidnight(rem_secs, nanos);
        return Datetime.fromOffsetDateTime(d, t, Offset.utc());
    }
    return null;
}

/// Normalizes an Offset Date-Time to UTC (`Z`), preserving fractional nanoseconds.
@cfg(FEATURE_TOML_DATETIME_ARITH)
pub fn datetimeToUtc(dt: Datetime): Datetime? {
    if (dt.kind() != .OffsetDateTime) {
        return null;
    }
    if (ts := datetimeToUnixSeconds(dt)) {
        let ns: u32? = null;
        if (t := dt.time) {
            ns = t.nanosecond;
        }
        return datetimeFromUnixSeconds(ts, ns);
    }
    return null;
}

/// Converts an Offset Date-Time into a target `Offset`, preserving the exact instant in time.
@cfg(FEATURE_TOML_DATETIME_ARITH)
pub fn datetimeWithOffset(dt: Datetime, target: Offset): Datetime? {
    if (dt.kind() != .OffsetDateTime) {
        return null;
    }
    if (ts := datetimeToUnixSeconds(dt)) {
        let shifted = ts + ((target.totalMinutes() as i64) * SECS_PER_MINUTE);
        let days = @divFloor(shifted, SECS_PER_DAY);
        let rem_secs = @mod(shifted, SECS_PER_DAY);
        if (d := civilFromDays(days)) {
            let ns: u32? = null;
            if (t := dt.time) {
                ns = t.nanosecond;
            }
            let local_t = timeFromSecondsSinceMidnight(rem_secs, ns);
            return Datetime.fromOffsetDateTime(d, local_t, target);
        }
    }
    return null;
}

/// Adds a `DatetimeDuration` to an Offset Date-Time, returning a new UTC Offset Date-Time.
@cfg(FEATURE_TOML_DATETIME_ARITH)
pub fn datetimeAddDuration(dt: Datetime, dur: DatetimeDuration): Datetime? {
    if (ts := datetimeToUnixSeconds(dt)) {
        let cur_ns: i64 = 0;
        if (t := dt.time) {
            cur_ns = t.nanosecondOrZero() as i64;
        }
        let total_ns = cur_ns + (dur.nanos as i64);
        let carry_s = @divFloor(total_ns, NANOS_PER_SEC);
        let final_ns = @mod(total_ns, NANOS_PER_SEC) as u32;
        let final_secs = ts + dur.secs + carry_s;
        let ns_opt: u32? = if (final_ns > 0) { final_ns } else { null };
        return datetimeFromUnixSeconds(final_secs, ns_opt);
    }
    return null;
}

/// Computes the exact `DatetimeDuration` elapsed between two Offset Date-Times (`a - b`).
@cfg(FEATURE_TOML_DATETIME_ARITH)
pub fn datetimeDiff(a: Datetime, b: Datetime): DatetimeDuration? {
    if (ts_a := datetimeToUnixSeconds(a)) {
        if (ts_b := datetimeToUnixSeconds(b)) {
            let ns_a: i64 = if (ta := a.time) { ta.nanosecondOrZero() as i64 } else { 0 };
            let ns_b: i64 = if (tb := b.time) { tb.nanosecondOrZero() as i64 } else { 0 };
            return DatetimeDuration.new(ts_a - ts_b, (ns_a - ns_b) as i32);
        }
    }
    return null;
}

/// Inclusive calendar date range iterator (`start..=end`).
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct DateRangeIter {
    /// Next day number (days since epoch).
    pub current_day: i64 = 0,
    /// Inclusive end day number.
    pub end_day: i64 = 0,

    /// Creates a `DateRangeIter` iterating from `start` through `end` inclusive.
    pub static fn new(start: Date, end: Date): DateRangeIter {
        return DateRangeIter{
            current_day: daysFromCivil(start),
            end_day: daysFromCivil(end),
        };
    }

    /// Returns the number of remaining dates in the range.
    pub fn remaining(): usize {
        if (_.current_day > _.end_day) {
            return 0;
        }
        return ((_.end_day - _.current_day) + 1) as usize;
    }

    /// Advances and returns the next `Date`, or `null` when exhausted.
    pub fn next(*_): Date? {
        if (_.current_day > _.end_day) {
            return null;
        }
        let d = civilFromDays(_.current_day);
        _.current_day += 1;
        return d;
    }
}
