// Source: crates.io/chrono (https://github.com/chronotope/chrono)
// ISO 8601 combined date and time without timezone (`NaiveDateTime`), mirroring
// `chrono::naive::datetime` with `Datelike`, `Timelike`, `SubsecRound`, and `DurationRound`.

import {
    CHRONO_MICROS_PER_SEC,
    CHRONO_MILLIS_PER_SEC,
    CHRONO_NANOS_PER_MICRO,
    CHRONO_NANOS_PER_MILLI,
    CHRONO_NANOS_PER_SEC,
    CHRONO_SECS_PER_DAY,
    Datelike,
    Days,
    DurationRound,
    Hour12,
    IsoWeek,
    Months,
    RoundingError,
    SubsecRound,
    TimeDelta,
    Timelike,
    Weekday,
    YearCe,
} from "./chronoTraits.cp";

import {
    NaiveDate,
} from "./chronoNaiveDate.cp";

import {
    NaiveTime,
    subsecSpanNanos,
} from "./chronoNaiveTime.cp";

// ============================================================================
// Local Feature Gates
// ============================================================================

/// Mirrors Cargo's `std` feature (`#[cfg(feature = "std")]`).
const FEATURE_CHRONO_STD: bool = true;

/// Mirrors Cargo's `serde` feature (`#[cfg(feature = "serde")]`).
const FEATURE_CHRONO_SERDE: bool = true;

// ============================================================================
// NaiveDateTime (mirrors chrono/src/naive/datetime/mod.rs)
// ============================================================================

/// ISO 8601 combined date and time without timezone, mirroring `chrono::NaiveDateTime`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct NaiveDateTime {
    /// Calendar date component.
    d: NaiveDate = NaiveDate.epoch(),
    /// Time-of-day component.
    t: NaiveTime = NaiveTime.minValue(),

    /// Earliest representable `NaiveDateTime` (`-262143-01-01T00:00:00`).
    static fn minValue(): NaiveDateTime {
        return NaiveDateTime{ d: NaiveDate.minValue(), t: NaiveTime.minValue() };
    }

    /// Latest representable `NaiveDateTime` (`+262142-12-31T23:59:59.999999999`).
    static fn maxValue(): NaiveDateTime {
        return NaiveDateTime{ d: NaiveDate.maxValue(), t: NaiveTime.maxValue() };
    }

    /// Unix epoch datetime (`1970-01-01T00:00:00`).
    static fn epoch(): NaiveDateTime {
        return NaiveDateTime{ d: NaiveDate.epoch(), t: NaiveTime.minValue() };
    }

    /// Construct a `NaiveDateTime` from a `NaiveDate` and a `NaiveTime`.
    static fn new(date_val: NaiveDate, time_val: NaiveTime): NaiveDateTime {
        return NaiveDateTime{ d: date_val, t: time_val };
    }

    /// Construct a `NaiveDateTime` from calendar `(year, month, day, hour, minute, second)`.
    static fn fromYmdHmsOpt(y: i32, mo: u32, dy: u32, h: u32, mi: u32, s: u32): NaiveDateTime? {
        if (date_val := NaiveDate.fromYmdOpt(y, mo, dy)) {
            if (time_val := NaiveTime.fromHmsOpt(h, mi, s)) {
                return NaiveDateTime{ d: date_val, t: time_val };
            }
        }
        return null;
    }

    /// Construct a `NaiveDateTime` from `(year, month, day, hour, minute, second, nanosecond)`.
    static fn fromYmdHmsNanoOpt(y: i32, mo: u32, dy: u32, h: u32, mi: u32, s: u32, nano: u32): NaiveDateTime? {
        if (date_val := NaiveDate.fromYmdOpt(y, mo, dy)) {
            if (time_val := NaiveTime.fromHmsNanoOpt(h, mi, s, nano)) {
                return NaiveDateTime{ d: date_val, t: time_val };
            }
        }
        return null;
    }

    /// Construct a `NaiveDateTime` from Unix timestamp seconds and subsecond nanoseconds.
    static fn fromTimestampSecs(secs: i64, nsecs: u32): NaiveDateTime? {
        if (nsecs >= 2_000_000_000) return null;
        const days = @divFloor(secs, CHRONO_SECS_PER_DAY);
        const rem_secs: u32 = @intCast(secs - days * CHRONO_SECS_PER_DAY);
        if (days < -200_000_000 || days > 200_000_000) return null;
        if (date_val := NaiveDate.fromEpochDays(@intCast(days))) {
            if (time_val := NaiveTime.fromNumSecondsFromMidnightOpt(rem_secs, nsecs)) {
                return NaiveDateTime{ d: date_val, t: time_val };
            }
        }
        return null;
    }

    /// Construct a `NaiveDateTime` from Unix timestamp milliseconds.
    static fn fromTimestampMillis(millis: i64): NaiveDateTime? {
        const secs = @divFloor(millis, CHRONO_MILLIS_PER_SEC);
        const rem_ms: u32 = @intCast(millis - secs * CHRONO_MILLIS_PER_SEC);
        return NaiveDateTime.fromTimestampSecs(secs, rem_ms * 1_000_000);
    }

    /// Construct a `NaiveDateTime` from Unix timestamp microseconds.
    static fn fromTimestampMicros(micros: i64): NaiveDateTime? {
        const secs = @divFloor(micros, CHRONO_MICROS_PER_SEC);
        const rem_us: u32 = @intCast(micros - secs * CHRONO_MICROS_PER_SEC);
        return NaiveDateTime.fromTimestampSecs(secs, rem_us * 1_000);
    }

    /// Construct a `NaiveDateTime` from Unix timestamp nanoseconds.
    static fn fromTimestampNanos(nanos: i64): NaiveDateTime? {
        const secs = @divFloor(nanos, CHRONO_NANOS_PER_SEC);
        const rem_ns: u32 = @intCast(nanos - secs * CHRONO_NANOS_PER_SEC);
        return NaiveDateTime.fromTimestampSecs(secs, rem_ns);
    }

    /// Return the `NaiveDate` component.
    fn date(): NaiveDate {
        return _.d;
    }

    /// Return the `NaiveTime` component.
    fn time(): NaiveTime {
        return _.t;
    }

    /// Return Unix timestamp in whole seconds (since `1970-01-01T00:00:00`).
    fn timestamp(): i64 {
        return @as(i64, _.d.toEpochDays()) * CHRONO_SECS_PER_DAY + @as(i64, _.t.numSecondsFromMidnight());
    }

    /// Return Unix timestamp in milliseconds.
    fn timestampMillis(): i64 {
        return _.timestamp() * CHRONO_MILLIS_PER_SEC + @as(i64, _.timestampSubsecMillis());
    }

    /// Return Unix timestamp in microseconds.
    fn timestampMicros(): i64 {
        return _.timestamp() * CHRONO_MICROS_PER_SEC + @as(i64, _.timestampSubsecMicros());
    }

    /// Return Unix timestamp in nanoseconds, or `null` if outside `i64` range (~1677..2262).
    fn timestampNanosOpt(): i64? {
        const s = _.timestamp();
        const max_s: i64 = 9_223_372_036;
        if (s > max_s || s < -max_s) return null;
        return s * CHRONO_NANOS_PER_SEC + @as(i64, _.timestampSubsecNanos());
    }

    /// Return the millisecond part of the subsecond fraction (`0..=999`, or `1000..=1999` on leap second).
    fn timestampSubsecMillis(): u32 {
        return _.t.nanosecond() / 1_000_000;
    }

    /// Return the microsecond part of the subsecond fraction (`0..=999_999`).
    fn timestampSubsecMicros(): u32 {
        return _.t.nanosecond() / 1_000;
    }

    /// Return the nanosecond part of the subsecond fraction (`0..=999_999_999`, or up to `1_999_999_999`).
    fn timestampSubsecNanos(): u32 {
        return _.t.nanosecond();
    }

    // --- Datelike methods ---

    /// Return the proleptic Gregorian year.
    fn year(): i32 {
        return _.d.year();
    }

    /// Return `(is_ce, year)`.
    fn yearCe(): YearCe {
        return _.d.yearCe();
    }

    /// Return the 1-based month (`1..=12`).
    fn month(): u32 {
        return _.d.month();
    }

    /// Return the 0-based month (`0..=11`).
    fn month0(): u32 {
        return _.d.month0();
    }

    /// Return the 1-based day of month (`1..=31`).
    fn day(): u32 {
        return _.d.day();
    }

    /// Return the 0-based day of month (`0..=30`).
    fn day0(): u32 {
        return _.d.day0();
    }

    /// Return the 1-based day of year (`1..=366`).
    fn ordinal(): u32 {
        return _.d.ordinal();
    }

    /// Return the 0-based day of year (`0..=365`).
    fn ordinal0(): u32 {
        return _.d.ordinal0();
    }

    /// Return the `Weekday`.
    fn weekday(): Weekday {
        return _.d.weekday();
    }

    /// Return the `IsoWeek`.
    fn isoWeek(): IsoWeek {
        return _.d.isoWeek();
    }

    /// Return days since `0001-01-01` (CE).
    fn numDaysFromCe(): i32 {
        return _.d.numDaysFromCe();
    }

    // --- Timelike methods ---

    /// Return the hour (`0..=23`).
    fn hour(): u32 {
        return _.t.hour();
    }

    /// Return `(is_pm, hour)` in 12-hour format.
    fn hour12(): Hour12 {
        return _.t.hour12();
    }

    /// Return the minute (`0..=59`).
    fn minute(): u32 {
        return _.t.minute();
    }

    /// Return the second (`0..=59`).
    fn second(): u32 {
        return _.t.second();
    }

    /// Return the nanosecond (`0..=1_999_999_999`).
    fn nanosecond(): u32 {
        return _.t.nanosecond();
    }

    /// Return seconds since midnight (`0..=86_399`).
    fn numSecondsFromMidnight(): u32 {
        return _.t.numSecondsFromMidnight();
    }

    // --- Component Mutators ---

    /// Return a new `NaiveDateTime` with the year replaced, or `null` if invalid.
    fn withYear(y: i32): NaiveDateTime? {
        if (nd := _.d.withYear(y)) return NaiveDateTime{ d: nd, t: _.t };
        return null;
    }

    /// Return a new `NaiveDateTime` with the 1-based month replaced, or `null` if invalid.
    fn withMonth(m: u32): NaiveDateTime? {
        if (nd := _.d.withMonth(m)) return NaiveDateTime{ d: nd, t: _.t };
        return null;
    }

    /// Return a new `NaiveDateTime` with the 1-based day replaced, or `null` if invalid.
    fn withDay(dy: u32): NaiveDateTime? {
        if (nd := _.d.withDay(dy)) return NaiveDateTime{ d: nd, t: _.t };
        return null;
    }

    /// Return a new `NaiveDateTime` with the 1-based ordinal replaced, or `null` if invalid.
    fn withOrdinal(ord: u32): NaiveDateTime? {
        if (nd := _.d.withOrdinal(ord)) return NaiveDateTime{ d: nd, t: _.t };
        return null;
    }

    /// Return a new `NaiveDateTime` with the hour replaced, or `null` if invalid.
    fn withHour(h: u32): NaiveDateTime? {
        if (nt := _.t.withHour(h)) return NaiveDateTime{ d: _.d, t: nt };
        return null;
    }

    /// Return a new `NaiveDateTime` with the minute replaced, or `null` if invalid.
    fn withMinute(m: u32): NaiveDateTime? {
        if (nt := _.t.withMinute(m)) return NaiveDateTime{ d: _.d, t: nt };
        return null;
    }

    /// Return a new `NaiveDateTime` with the second replaced, or `null` if invalid.
    fn withSecond(s: u32): NaiveDateTime? {
        if (nt := _.t.withSecond(s)) return NaiveDateTime{ d: _.d, t: nt };
        return null;
    }

    /// Return a new `NaiveDateTime` with the nanosecond replaced, or `null` if invalid.
    fn withNanosecond(nano: u32): NaiveDateTime? {
        if (nt := _.t.withNanosecond(nano)) return NaiveDateTime{ d: _.d, t: nt };
        return null;
    }

    // --- Arithmetic ---

    /// Add a signed `TimeDelta` to `self`, returning `null` on overflow.
    fn checkedAddSigned(rhs: TimeDelta): NaiveDateTime? {
        const res = _.t.overflowingAddSigned(rhs);
        const day_delta = @divTrunc(res.overflow_secs, CHRONO_SECS_PER_DAY);
        const new_epoch = @as(i64, _.d.toEpochDays()) + day_delta;
        if (new_epoch < -200_000_000 || new_epoch > 200_000_000) return null;
        if (nd := NaiveDate.fromEpochDays(@intCast(new_epoch))) {
            return NaiveDateTime{ d: nd, t: res.time };
        }
        return null;
    }

    /// Subtract a signed `TimeDelta` from `self`, returning `null` on overflow.
    fn checkedSubSigned(rhs: TimeDelta): NaiveDateTime? {
        return _.checkedAddSigned(rhs.neg());
    }

    /// Add whole calendar `Days` to `self`.
    fn checkedAddDays(days_delta: Days): NaiveDateTime? {
        if (nd := _.d.checkedAddDays(days_delta)) {
            return NaiveDateTime{ d: nd, t: _.t };
        }
        return null;
    }

    /// Subtract whole calendar `Days` from `self`.
    fn checkedSubDays(days_delta: Days): NaiveDateTime? {
        if (nd := _.d.checkedSubDays(days_delta)) {
            return NaiveDateTime{ d: nd, t: _.t };
        }
        return null;
    }

    /// Add calendar `Months` to `self`, clamping day-of-month if needed.
    fn checkedAddMonths(months_delta: Months): NaiveDateTime? {
        if (nd := _.d.checkedAddMonths(months_delta)) {
            return NaiveDateTime{ d: nd, t: _.t };
        }
        return null;
    }

    /// Subtract calendar `Months` from `self`, clamping day-of-month if needed.
    fn checkedSubMonths(months_delta: Months): NaiveDateTime? {
        if (nd := _.d.checkedSubMonths(months_delta)) {
            return NaiveDateTime{ d: nd, t: _.t };
        }
        return null;
    }

    /// Return the signed `TimeDelta` from `rhs` to `self` (`self - rhs`).
    fn signedDurationSince(rhs: NaiveDateTime): TimeDelta {
        const date_diff = _.d.signedDurationSince(rhs.d);
        const time_diff = _.t.signedDurationSince(rhs.t);
        if (sum := date_diff.checkedAdd(time_diff)) return sum;
        return if (_.cmp(rhs) >= 0) TimeDelta.maxValue() else TimeDelta.minValue();
    }

    /// Return the signed number of whole calendar months between `self` and `rhs`.
    fn diffMonths(rhs: NaiveDateTime): i64 {
        const lhs_m: i64 = @as(i64, _.d.year()) * 12 + @as(i64, _.d.month0());
        const rhs_m: i64 = @as(i64, rhs.d.year()) * 12 + @as(i64, rhs.d.month0());
        return lhs_m - rhs_m;
    }

    /// Return the signed number of whole calendar days between `self` and `rhs`.
    fn diffDays(rhs: NaiveDateTime): i64 {
        return @as(i64, _.d.toEpochDays()) - @as(i64, rhs.d.toEpochDays());
    }

    // --- SubsecRound & DurationRound ---

    /// Round subseconds to `digits` decimal places (half-up), carrying into the next second/day if needed.
    fn roundSubsecs(digits: u16): NaiveDateTime {
        const span = subsecSpanNanos(digits);
        if (span <= 1) return _;
        const half = span / 2;
        const frac = _.t.nanosecond();
        const is_leap = frac >= 1_000_000_000;
        const normal_frac = if (is_leap) frac - 1_000_000_000 else frac;
        const rem = normal_frac % span;
        let rounded = normal_frac - rem;
        if (rem >= half) {
            rounded += span;
        }
        if (rounded >= 1_000_000_000) {
            const carry_ns: i64 = @as(i64, rounded) - @as(i64, normal_frac);
            if (next_dt := _.checkedAddSigned(TimeDelta.nanoseconds(carry_ns))) {
                return next_dt;
            }
            return _;
        }
        const final_frac = if (is_leap) rounded + 1_000_000_000 else rounded;
        if (nt := _.t.withNanosecond(final_frac)) {
            return NaiveDateTime{ d: _.d, t: nt };
        }
        return _;
    }

    /// Truncate subseconds to `digits` decimal places.
    fn truncSubsecs(digits: u16): NaiveDateTime {
        return NaiveDateTime{ d: _.d, t: _.t.truncSubsecs(digits) };
    }

    /// Round `self` to the nearest multiple of `duration`.
    fn durationRound(duration: TimeDelta): NaiveDateTime ! RoundingError {
        if (span_ns := duration.numNanoseconds()) {
            if (span_ns <= 0) return err.DurationExceedsLimit;
            if (ts_ns := _.timestampNanosOpt()) {
                const rem = @mod(ts_ns, span_ns);
                const half = @divTrunc(span_ns, 2);
                const target_ns = if (rem >= half) ts_ns - rem + span_ns else ts_ns - rem;
                if (res := NaiveDateTime.fromTimestampNanos(target_ns)) return res;
                return err.TimestampExceedsLimit;
            }
            return err.TimestampExceedsLimit;
        }
        return err.DurationExceedsLimit;
    }

    /// Truncate `self` downward to a multiple of `duration`.
    fn durationTrunc(duration: TimeDelta): NaiveDateTime ! RoundingError {
        if (span_ns := duration.numNanoseconds()) {
            if (span_ns <= 0) return err.DurationExceedsLimit;
            if (ts_ns := _.timestampNanosOpt()) {
                const target_ns = ts_ns - @mod(ts_ns, span_ns);
                if (res := NaiveDateTime.fromTimestampNanos(target_ns)) return res;
                return err.TimestampExceedsLimit;
            }
            return err.TimestampExceedsLimit;
        }
        return err.DurationExceedsLimit;
    }

    /// Round `self` upward to the next multiple of `duration`.
    fn durationRoundUp(duration: TimeDelta): NaiveDateTime ! RoundingError {
        if (span_ns := duration.numNanoseconds()) {
            if (span_ns <= 0) return err.DurationExceedsLimit;
            if (ts_ns := _.timestampNanosOpt()) {
                const rem = @mod(ts_ns, span_ns);
                const target_ns = if (rem == 0) ts_ns else ts_ns - rem + span_ns;
                if (res := NaiveDateTime.fromTimestampNanos(target_ns)) return res;
                return err.TimestampExceedsLimit;
            }
            return err.TimestampExceedsLimit;
        }
        return err.DurationExceedsLimit;
    }

    // --- Comparison & Formatting ---

    /// Compare two `NaiveDateTime` values (`-1`, `0`, `1`).
    fn cmp(other: NaiveDateTime): i32 {
        const dc = _.d.cmp(other.d);
        if (dc != 0) return dc;
        return _.t.cmp(other.t);
    }

    /// Check exact equality with another `NaiveDateTime`.
    fn eql(other: NaiveDateTime): bool {
        return _.d.eql(other.d) && _.t.eql(other.t);
    }

    /// Format as ISO 8601 `YYYY-MM-DDTHH:MM:SS[.fff]` into `out`.
    fn formatIso(out: []u8): ([]const u8)? {
        if (d_slice := _.d.formatIso(out)) {
            const d_len = d_slice.len;
            if (out.len <= d_len + 1) return null;
            out[d_len] = 'T';
            if (t_slice := _.t.formatIso(out[(d_len + 1)..])) {
                return out[0..(d_len + 1 + t_slice.len)];
            }
        }
        return null;
    }

    /// Parse an ISO 8601 `YYYY-MM-DDTHH:MM:SS[.fff]` (or space-separated) string into a `NaiveDateTime`.
    static fn parseIso(s: []const u8): NaiveDateTime? {
        let sep_idx: usize = 0;
        let found = false;
        let i: usize = 0;
        while (i < s.len) {
            if (s[i] == 'T' || s[i] == 't' || s[i] == ' ') {
                sep_idx = i;
                found = true;
                break;
            }
            i += 1;
        }
        if (!found || sep_idx == 0 || sep_idx + 1 >= s.len) return null;
        if (date_val := NaiveDate.parseFromYmdStr(s[0..sep_idx])) {
            if (time_val := NaiveTime.parseFromHmsStr(s[(sep_idx + 1)..])) {
                return NaiveDateTime{ d: date_val, t: time_val };
            }
        }
        return null;
    }
}

impl Datelike for NaiveDateTime {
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

impl Timelike for NaiveDateTime {
    fn hour(): u32 {
        return _.hour();
    }
    fn hour12(): Hour12 {
        return _.hour12();
    }
    fn minute(): u32 {
        return _.minute();
    }
    fn second(): u32 {
        return _.second();
    }
    fn nanosecond(): u32 {
        return _.nanosecond();
    }
    fn numSecondsFromMidnight(): u32 {
        return _.numSecondsFromMidnight();
    }
}

impl SubsecRound for NaiveDateTime {
    fn roundSubsecs(digits: u16): NaiveDateTime {
        return _.roundSubsecs(digits);
    }
    fn truncSubsecs(digits: u16): NaiveDateTime {
        return _.truncSubsecs(digits);
    }
}

impl DurationRound for NaiveDateTime {
    fn durationRound(duration: TimeDelta): NaiveDateTime ! RoundingError {
        return _.durationRound(duration);
    }
    fn durationTrunc(duration: TimeDelta): NaiveDateTime ! RoundingError {
        return _.durationTrunc(duration);
    }
    fn durationRoundUp(duration: TimeDelta): NaiveDateTime ! RoundingError {
        return _.durationRoundUp(duration);
    }
}

/// Helper combining a `NaiveDate` with `(hour, minute, second)` into a `NaiveDateTime`.
pub fn naiveDateAndHmsOpt(date_val: NaiveDate, h: u32, m: u32, s: u32): NaiveDateTime? {
    if (time_val := NaiveTime.fromHmsOpt(h, m, s)) {
        return NaiveDateTime.new(date_val, time_val);
    }
    return null;
}

/// Helper combining a `NaiveDate` with `(hour, minute, second, nano)` into a `NaiveDateTime`.
pub fn naiveDateAndHmsNanoOpt(date_val: NaiveDate, h: u32, m: u32, s: u32, nano: u32): NaiveDateTime? {
    if (time_val := NaiveTime.fromHmsNanoOpt(h, m, s, nano)) {
        return NaiveDateTime.new(date_val, time_val);
    }
    return null;
}

/// Compile-time helper indicating `NaiveDateTime` serde support is active.
@cfg(FEATURE_CHRONO_SERDE)
pub fn chronoNaiveDateTimeSerdeEnabled(): bool {
    return true;
}
