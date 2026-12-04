// Source: crates.io/chrono (https://github.com/chronotope/chrono)
// ISO 8601 time of day without timezone (`NaiveTime`), leap-second aware nanosecond
// arithmetic, and `Timelike` / `SubsecRound` / `DurationRound` trait implementations.

import {
    CHRONO_NANOS_PER_MICRO,
    CHRONO_NANOS_PER_MILLI,
    CHRONO_NANOS_PER_SEC,
    CHRONO_SECS_PER_DAY,
    CHRONO_SECS_PER_HOUR,
    CHRONO_SECS_PER_MINUTE,
    DurationRound,
    Hour12,
    RoundingError,
    SubsecRound,
    TimeDelta,
    Timelike,
} from "./chronoTraits.cp";

// ============================================================================
// Local Feature Gates
// ============================================================================

/// Mirrors Cargo's `std` feature (`#[cfg(feature = "std")]`).
const FEATURE_CHRONO_STD: bool = true;

/// Mirrors Cargo's `serde` feature (`#[cfg(feature = "serde")]`).
const FEATURE_CHRONO_SERDE: bool = true;

// ============================================================================
// Constants
// ============================================================================

/// Maximum valid `secs` value in `NaiveTime` (`86_399`, i.e., `23:59:59`).
pub const NAIVE_TIME_MAX_SECS: u32 = 86_399;

/// Maximum valid `frac` value in `NaiveTime` including leap second (`1_999_999_999`).
pub const NAIVE_TIME_MAX_FRAC: u32 = 1_999_999_999;

/// Result of `NaiveTime::overflowingAddSigned` / `overflowingSubSigned`,
/// pairing the wrapped `NaiveTime` with the overflowed seconds (multiples of 86,400).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct OverflowingTimeResult {
    /// Resulting wrapped time of day.
    time: NaiveTime = NaiveTime{},
    /// Overflowed whole-day seconds (`days * 86_400`, positive or negative).
    overflow_secs: i64 = 0,
}

// ============================================================================
// Subsecond Rounding Helpers (mirrors chrono/src/round.rs)
// ============================================================================

fn pow10U32(exp: u16): u32 {
    return match (exp) {
        0 => 1,
        1 => 10,
        2 => 100,
        3 => 1_000,
        4 => 10_000,
        5 => 100_000,
        6 => 1_000_000,
        7 => 10_000_000,
        8 => 100_000_000,
        else => 1_000_000_000,
    };
}

/// Compute the subsecond rounding span in nanoseconds for `digits` decimal places (`0..=9`).
pub fn subsecSpanNanos(digits: u16): u32 {
    if (digits >= 9) return 1;
    return pow10U32(9 - digits);
}

// ============================================================================
// NaiveTime (mirrors chrono/src/naive/time/mod.rs)
// ============================================================================

/// ISO 8601 time without timezone (`00:00:00.000000000` .. `23:59:59.999999999` + leap second),
/// mirroring `chrono::NaiveTime`.
///
/// Leap seconds are represented by `frac` in `1_000_000_000..=1_999_999_999` at `23:59:59`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct NaiveTime {
    /// Seconds since midnight (`0..=86_399`).
    secs: u32 = 0,
    /// Subsecond nanoseconds (`0..=1_999_999_999`, where `>= 1_000_000_000` represents a leap second).
    frac: u32 = 0,

    /// Earliest time of day: `00:00:00.000000000`.
    static fn minValue(): NaiveTime {
        return NaiveTime{ secs: 0, frac: 0 };
    }

    /// Latest non-leap time of day: `23:59:59.999999999`.
    static fn maxValue(): NaiveTime {
        return NaiveTime{ secs: NAIVE_TIME_MAX_SECS, frac: 999_999_999 };
    }

    /// Construct a `NaiveTime` from `(hour, minute, second)`, returning `null` if invalid.
    static fn fromHmsOpt(h: u32, m: u32, s: u32): NaiveTime? {
        return NaiveTime.fromHmsNanoOpt(h, m, s, 0);
    }

    /// Construct a `NaiveTime` from `(hour, minute, second, millisecond)`.
    /// Supports leap seconds via `milli` in `1_000..=1_999`.
    static fn fromHmsMilliOpt(h: u32, m: u32, s: u32, milli: u32): NaiveTime? {
        if (milli >= 2_000) return null;
        return NaiveTime.fromHmsNanoOpt(h, m, s, milli * 1_000_000);
    }

    /// Construct a `NaiveTime` from `(hour, minute, second, microsecond)`.
    /// Supports leap seconds via `micro` in `1_000_000..=1_999_999`.
    static fn fromHmsMicroOpt(h: u32, m: u32, s: u32, micro: u32): NaiveTime? {
        if (micro >= 2_000_000) return null;
        return NaiveTime.fromHmsNanoOpt(h, m, s, micro * 1_000);
    }

    /// Construct a `NaiveTime` from `(hour, minute, second, nanosecond)`.
    /// Supports leap seconds via `nano` in `1_000_000_000..=1_999_999_999`.
    static fn fromHmsNanoOpt(h: u32, m: u32, s: u32, nano: u32): NaiveTime? {
        if (h >= 24 || m >= 60 || s >= 60 || nano >= 2_000_000_000) return null;
        const total_secs = h * 3_600 + m * 60 + s;
        return NaiveTime{ secs: total_secs, frac: nano };
    }

    /// Construct a `NaiveTime` from seconds since midnight (`0..=86_399`) and nanoseconds (`0..=1_999_999_999`).
    static fn fromNumSecondsFromMidnightOpt(s: u32, nano: u32): NaiveTime? {
        if (s >= 86_400 || nano >= 2_000_000_000) return null;
        return NaiveTime{ secs: s, frac: nano };
    }

    /// Return the hour number (`0..=23`).
    fn hour(): u32 {
        return _.secs / 3_600;
    }

    /// Return `(is_pm, hour)` in 12-hour format (`1..=12`).
    fn hour12(): Hour12 {
        const h = _.hour();
        const is_pm = h >= 12;
        let h12 = h % 12;
        if (h12 == 0) h12 = 12;
        return Hour12{ is_pm: is_pm, hour: h12 };
    }

    /// Return the minute number (`0..=59`).
    fn minute(): u32 {
        return (_.secs / 60) % 60;
    }

    /// Return the second number (`0..=59`).
    fn second(): u32 {
        return _.secs % 60;
    }

    /// Return the nanosecond number (`0..=1_999_999_999`).
    fn nanosecond(): u32 {
        return _.frac;
    }

    /// Return the number of seconds since midnight (`0..=86_399`).
    fn numSecondsFromMidnight(): u32 {
        return _.secs;
    }

    /// Return a new `NaiveTime` with the hour replaced (`0..=23`), or `null` if invalid.
    fn withHour(h: u32): NaiveTime? {
        if (h >= 24) return null;
        const rem = _.secs % 3_600;
        return NaiveTime{ secs: h * 3_600 + rem, frac: _.frac };
    }

    /// Return a new `NaiveTime` with the minute replaced (`0..=59`), or `null` if invalid.
    fn withMinute(m: u32): NaiveTime? {
        if (m >= 60) return null;
        const h = _.secs / 3_600;
        const s = _.secs % 60;
        return NaiveTime{ secs: h * 3_600 + m * 60 + s, frac: _.frac };
    }

    /// Return a new `NaiveTime` with the second replaced (`0..=59`), or `null` if invalid.
    fn withSecond(s: u32): NaiveTime? {
        if (s >= 60) return null;
        const hm = (_.secs / 60) * 60;
        return NaiveTime{ secs: hm + s, frac: _.frac };
    }

    /// Return a new `NaiveTime` with the nanosecond replaced (`0..=1_999_999_999`), or `null` if invalid.
    fn withNanosecond(nano: u32): NaiveTime? {
        if (nano >= 2_000_000_000) return null;
        return NaiveTime{ secs: _.secs, frac: nano };
    }

    /// Return total nanoseconds since midnight (ignoring leap-second extra second if `frac >= 1e9`).
    fn totalNanosFromMidnight(): i64 {
        const normal_frac: i64 = if (_.frac >= 1_000_000_000) @as(i64, _.frac - 1_000_000_000) else @as(i64, _.frac);
        return @as(i64, _.secs) * CHRONO_NANOS_PER_SEC + normal_frac;
    }

    /// Add a `TimeDelta`, wrapping across midnight and returning overflowed day-seconds.
    fn overflowingAddSigned(rhs: TimeDelta): OverflowingTimeResult {
        const is_leap = _.frac >= 1_000_000_000;
        const base_frac: i64 = if (is_leap) @as(i64, _.frac - 1_000_000_000) else @as(i64, _.frac);
        let total_secs: i64 = @as(i64, _.secs) + rhs.secs;
        let total_nanos: i64 = base_frac + @as(i64, rhs.nanos);
        if (total_nanos >= CHRONO_NANOS_PER_SEC) {
            total_nanos -= CHRONO_NANOS_PER_SEC;
            total_secs += 1;
        } else if (total_nanos < 0) {
            total_nanos += CHRONO_NANOS_PER_SEC;
            total_secs -= 1;
        }
        const day_secs = @divFloor(total_secs, CHRONO_SECS_PER_DAY) * CHRONO_SECS_PER_DAY;
        const wrapped_secs: u32 = @intCast(total_secs - day_secs);
        return OverflowingTimeResult{
            time: NaiveTime{ secs: wrapped_secs, frac: @intCast(total_nanos) },
            overflow_secs: day_secs,
        };
    }

    /// Subtract a `TimeDelta`, wrapping across midnight and returning overflowed day-seconds.
    fn overflowingSubSigned(rhs: TimeDelta): OverflowingTimeResult {
        return _.overflowingAddSigned(rhs.neg());
    }

    /// Return the signed `TimeDelta` from `rhs` to `self` (`self - rhs`).
    fn signedDurationSince(rhs: NaiveTime): TimeDelta {
        const lhs_s: i64 = @as(i64, _.secs);
        const rhs_s: i64 = @as(i64, rhs.secs);
        const lhs_f: i64 = if (_.frac >= 1_000_000_000) @as(i64, _.frac - 1_000_000_000) else @as(i64, _.frac);
        const rhs_f: i64 = if (rhs.frac >= 1_000_000_000) @as(i64, rhs.frac - 1_000_000_000) else @as(i64, rhs.frac);
        let diff_s = lhs_s - rhs_s;
        let diff_n = lhs_f - rhs_f;
        if (diff_n < 0) {
            diff_n += CHRONO_NANOS_PER_SEC;
            diff_s -= 1;
        }
        return TimeDelta{ secs: diff_s, nanos: @intCast(diff_n) };
    }

    /// Round subseconds to `digits` decimal places (half-up).
    fn roundSubsecs(digits: u16): NaiveTime {
        const span = subsecSpanNanos(digits);
        if (span <= 1) return _;
        const half = span / 2;
        const is_leap = _.frac >= 1_000_000_000;
        const normal_frac = if (is_leap) _.frac - 1_000_000_000 else _.frac;
        const rem = normal_frac % span;
        let rounded = normal_frac - rem;
        if (rem >= half) {
            rounded += span;
        }
        if (rounded >= 1_000_000_000) {
            const next_s = (_.secs + 1) % 86_400;
            return NaiveTime{ secs: next_s, frac: rounded - 1_000_000_000 };
        }
        return NaiveTime{ secs: _.secs, frac: if (is_leap) rounded + 1_000_000_000 else rounded };
    }

    /// Truncate subseconds to `digits` decimal places.
    fn truncSubsecs(digits: u16): NaiveTime {
        const span = subsecSpanNanos(digits);
        if (span <= 1) return _;
        const is_leap = _.frac >= 1_000_000_000;
        const normal_frac = if (is_leap) _.frac - 1_000_000_000 else _.frac;
        const truncated = normal_frac - (normal_frac % span);
        return NaiveTime{ secs: _.secs, frac: if (is_leap) truncated + 1_000_000_000 else truncated };
    }

    /// Round `self` to the nearest multiple of `duration`.
    fn durationRound(duration: TimeDelta): NaiveTime ! RoundingError {
        if (span_ns := duration.numNanoseconds()) {
            if (span_ns <= 0 || span_ns > CHRONO_SECS_PER_DAY * CHRONO_NANOS_PER_SEC) {
                return err.DurationExceedsLimit;
            }
            const cur_ns = _.totalNanosFromMidnight();
            const rem = @mod(cur_ns, span_ns);
            const half = @divTrunc(span_ns, 2);
            const rounded_ns = if (rem >= half) cur_ns - rem + span_ns else cur_ns - rem;
            const wrapped_ns = @mod(rounded_ns, CHRONO_SECS_PER_DAY * CHRONO_NANOS_PER_SEC);
            const new_s: u32 = @intCast(@divTrunc(wrapped_ns, CHRONO_NANOS_PER_SEC));
            const new_f: u32 = @intCast(@rem(wrapped_ns, CHRONO_NANOS_PER_SEC));
            return NaiveTime{ secs: new_s, frac: new_f };
        }
        return err.DurationExceedsLimit;
    }

    /// Truncate `self` downward to a multiple of `duration`.
    fn durationTrunc(duration: TimeDelta): NaiveTime ! RoundingError {
        if (span_ns := duration.numNanoseconds()) {
            if (span_ns <= 0 || span_ns > CHRONO_SECS_PER_DAY * CHRONO_NANOS_PER_SEC) {
                return err.DurationExceedsLimit;
            }
            const cur_ns = _.totalNanosFromMidnight();
            const trunc_ns = cur_ns - @mod(cur_ns, span_ns);
            const new_s: u32 = @intCast(@divTrunc(trunc_ns, CHRONO_NANOS_PER_SEC));
            const new_f: u32 = @intCast(@rem(trunc_ns, CHRONO_NANOS_PER_SEC));
            return NaiveTime{ secs: new_s, frac: new_f };
        }
        return err.DurationExceedsLimit;
    }

    /// Round `self` upward to the next multiple of `duration`.
    fn durationRoundUp(duration: TimeDelta): NaiveTime ! RoundingError {
        if (span_ns := duration.numNanoseconds()) {
            if (span_ns <= 0 || span_ns > CHRONO_SECS_PER_DAY * CHRONO_NANOS_PER_SEC) {
                return err.DurationExceedsLimit;
            }
            const cur_ns = _.totalNanosFromMidnight();
            const rem = @mod(cur_ns, span_ns);
            const up_ns = if (rem == 0) cur_ns else cur_ns - rem + span_ns;
            const wrapped_ns = @mod(up_ns, CHRONO_SECS_PER_DAY * CHRONO_NANOS_PER_SEC);
            const new_s: u32 = @intCast(@divTrunc(wrapped_ns, CHRONO_NANOS_PER_SEC));
            const new_f: u32 = @intCast(@rem(wrapped_ns, CHRONO_NANOS_PER_SEC));
            return NaiveTime{ secs: new_s, frac: new_f };
        }
        return err.DurationExceedsLimit;
    }

    /// Compare two `NaiveTime` values (`-1`, `0`, `1`).
    fn cmp(other: NaiveTime): i32 {
        if (_.secs < other.secs) return -1;
        if (_.secs > other.secs) return 1;
        if (_.frac < other.frac) return -1;
        if (_.frac > other.frac) return 1;
        return 0;
    }

    /// Check exact equality with another `NaiveTime`.
    fn eql(other: NaiveTime): bool {
        return _.secs == other.secs && _.frac == other.frac;
    }

    /// Format as ISO 8601 `HH:MM:SS` (with optional `.fffffffff` if `frac > 0`) into `out`.
    fn formatIso(out: []u8): ([]const u8)? {
        if (out.len < 8) return null;
        const h = _.hour();
        const m = _.minute();
        let s = _.second();
        let f = _.frac;
        if (f >= 1_000_000_000) {
            s += 1;
            f -= 1_000_000_000;
        }
        out[0] = @intCast('0' + (h / 10) % 10);
        out[1] = @intCast('0' + h % 10);
        out[2] = ':';
        out[3] = @intCast('0' + (m / 10) % 10);
        out[4] = @intCast('0' + m % 10);
        out[5] = ':';
        out[6] = @intCast('0' + (s / 10) % 10);
        out[7] = @intCast('0' + s % 10);
        if (f == 0) {
            return out[0..8];
        }
        if (out.len < 18) return null;
        out[8] = '.';
        let digits: usize = 9;
        let val = f;
        // Trim trailing zeros in groups of 3 like chrono's Display
        if (val % 1_000_000 == 0) {
            digits = 3;
            val /= 1_000_000;
        } else if (val % 1_000 == 0) {
            digits = 6;
            val /= 1_000;
        }
        let i: usize = digits;
        while (i > 0) {
            i -= 1;
            out[9 + i] = @intCast('0' + val % 10);
            val /= 10;
        }
        return out[0..(9 + digits)];
    }

    /// Parse an ISO 8601 `HH:MM:SS[.fff[fff[fff]]]` string into a `NaiveTime`.
    static fn parseFromHmsStr(s: []const u8): NaiveTime? {
        if (s.len < 8) return null;
        if (s[2] != ':' || s[5] != ':') return null;
        if (s[0] < '0' || s[0] > '9' || s[1] < '0' || s[1] > '9') return null;
        if (s[3] < '0' || s[3] > '9' || s[4] < '0' || s[4] > '9') return null;
        if (s[6] < '0' || s[6] > '9' || s[7] < '0' || s[7] > '9') return null;
        const h: u32 = @as(u32, s[0] - '0') * 10 + @as(u32, s[1] - '0');
        const m: u32 = @as(u32, s[3] - '0') * 10 + @as(u32, s[4] - '0');
        let sec: u32 = @as(u32, s[6] - '0') * 10 + @as(u32, s[7] - '0');
        let nano: u32 = 0;
        if (s.len > 8) {
            if (s[8] != '.' && s[8] != ',') return null;
            if (s.len == 9) return null;
            let idx: usize = 9;
            let scale: u32 = 100_000_000;
            while (idx < s.len) {
                if (s[idx] < '0' || s[idx] > '9') return null;
                if (scale > 0) {
                    nano += @as(u32, s[idx] - '0') * scale;
                    scale /= 10;
                }
                idx += 1;
            }
        }
        if (sec == 60) {
            sec = 59;
            nano += 1_000_000_000;
        }
        return NaiveTime.fromHmsNanoOpt(h, m, sec, nano);
    }
}

impl Timelike for NaiveTime {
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

impl SubsecRound for NaiveTime {
    fn roundSubsecs(digits: u16): NaiveTime {
        return _.roundSubsecs(digits);
    }
    fn truncSubsecs(digits: u16): NaiveTime {
        return _.truncSubsecs(digits);
    }
}

impl DurationRound for NaiveTime {
    fn durationRound(duration: TimeDelta): NaiveTime ! RoundingError {
        return _.durationRound(duration);
    }
    fn durationTrunc(duration: TimeDelta): NaiveTime ! RoundingError {
        return _.durationTrunc(duration);
    }
    fn durationRoundUp(duration: TimeDelta): NaiveTime ! RoundingError {
        return _.durationRoundUp(duration);
    }
}

/// Compile-time helper indicating `NaiveTime` serde support is active.
@cfg(FEATURE_CHRONO_SERDE)
pub fn chronoNaiveTimeSerdeEnabled(): bool {
    return true;
}
