// Core retry policy types: Duration, SystemTime, Rng, RetryPolicy, RetryDecision, Jitter.
// Ported 1:1 from crates.io/retry-policies@0.5.2 `src/retry_policy.rs`.

const std = @import("std");

/// Nanoseconds per second constant.
pub const NANOS_PER_SEC: u128 = 1_000_000_000;
/// Nanoseconds per millisecond constant.
pub const NANOS_PER_MILLI: u128 = 1_000_000;
/// Nanoseconds per microsecond constant.
pub const NANOS_PER_MICRO: u128 = 1_000;

/// A span of time with nanosecond precision (mirrors `std::time::Duration`).
pub struct Duration {
    pub nanos: u128,

    /// A duration of zero time.
    pub static fn zero(): Duration {
        return Duration { nanos: 0 };
    }

    /// Creates a new `Duration` from the specified number of whole seconds.
    pub static fn fromSecs(secs: u64): Duration {
        return Duration { nanos: @as(u128, secs) * NANOS_PER_SEC };
    }

    /// Creates a new `Duration` from the specified number of milliseconds.
    pub static fn fromMillis(millis: u64): Duration {
        return Duration { nanos: @as(u128, millis) * NANOS_PER_MILLI };
    }

    /// Creates a new `Duration` from the specified number of microseconds.
    pub static fn fromMicros(micros: u64): Duration {
        return Duration { nanos: @as(u128, micros) * NANOS_PER_MICRO };
    }

    /// Creates a new `Duration` from the specified number of nanoseconds.
    pub static fn fromNanos(ns: u128): Duration {
        return Duration { nanos: ns };
    }

    /// Returns the number of whole seconds contained by this `Duration`.
    pub fn asSecs(): u64 {
        return @as(u64, @intCast(_.nanos / NANOS_PER_SEC));
    }

    /// Returns the total number of whole milliseconds contained by this `Duration`.
    pub fn asMillis(): u128 {
        return _.nanos / NANOS_PER_MILLI;
    }

    /// Returns the total number of nanoseconds contained by this `Duration`.
    pub fn asNanos(): u128 {
        return _.nanos;
    }

    /// Returns the number of seconds contained by this `Duration` as `f64`.
    pub fn asSecsF64(): f64 {
        return @as(f64, @floatFromInt(_.nanos)) / 1_000_000_000.0;
    }

    /// Returns true if this duration spans no time.
    pub fn isZero(): bool {
        return _.nanos == 0;
    }

    /// Saturating addition of two `Duration` values.
    pub fn saturatingAdd(other: Duration): Duration {
        return Duration { nanos: _.nanos +| other.nanos };
    }

    /// Saturating subtraction of two `Duration` values.
    pub fn saturatingSub(other: Duration): Duration {
        return Duration { nanos: _.nanos -| other.nanos };
    }

    /// Multiplies this `Duration` by a `u32`, saturating on overflow.
    pub fn saturatingMul(rhs: u32): Duration {
        return Duration { nanos: _.nanos *| @as(u128, rhs) };
    }

    /// Multiplies this `Duration` by an `f64` factor in `[0.0, +inf)`.
    pub fn mulF64(rhs: f64): Duration {
        if (rhs <= 0.0 or std.math.isNan(rhs)) {
            return Duration.zero();
        }
        const scaled = @as(f64, @floatFromInt(_.nanos)) * rhs;
        if (scaled <= 0.0) {
            return Duration.zero();
        }
        return Duration { nanos: @as(u128, @intFromFloat(scaled)) };
    }

    /// Returns the minimum of two durations.
    pub static fn min(a: Duration, b: Duration): Duration {
        if (a.nanos <= b.nanos) {
            return a;
        }
        return b;
    }

    /// Returns true if two durations are equal.
    pub fn eql(other: Duration): bool {
        return _.nanos == other.nanos;
    }

    /// Returns true if `self <= other`.
    pub fn lte(other: Duration): bool {
        return _.nanos <= other.nanos;
    }

    /// Returns true if `self < other`.
    pub fn lt(other: Duration): bool {
        return _.nanos < other.nanos;
    }

    /// Returns true if `self >= other`.
    pub fn gte(other: Duration): bool {
        return _.nanos >= other.nanos;
    }
}

/// A measurement of the system clock (mirrors `std::time::SystemTime`).
pub struct SystemTime {
    pub nanos_since_epoch: i128,

    /// Returns the system time corresponding to "now".
    pub static fn now(): SystemTime {
        return SystemTime { nanos_since_epoch: std.time.nanoTimestamp() };
    }

    /// Creates a `SystemTime` from nanoseconds since Unix epoch.
    pub static fn fromNanos(ns: i128): SystemTime {
        return SystemTime { nanos_since_epoch: ns };
    }

    /// Adds a `Duration` to this `SystemTime`, returning `null` on overflow.
    pub fn checkedAdd(dur: Duration): SystemTime? {
        const d: i128 = @as(i128, @intCast(dur.nanos));
        const res = std.math.add(i128, _.nanos_since_epoch, d) catch return null;
        return SystemTime { nanos_since_epoch: res };
    }

    /// Subtracts a `Duration` from this `SystemTime`, returning `null` on underflow.
    pub fn checkedSub(dur: Duration): SystemTime? {
        const d: i128 = @as(i128, @intCast(dur.nanos));
        const res = std.math.sub(i128, _.nanos_since_epoch, d) catch return null;
        return SystemTime { nanos_since_epoch: res };
    }

    /// Returns the amount of time elapsed from an earlier point in time (`earlier`) to `self`.
    /// Returns `null` if `earlier` is later than `self`.
    pub fn durationSince(earlier: SystemTime): Duration? {
        if (_.nanos_since_epoch < earlier.nanos_since_epoch) {
            return null;
        }
        const diff = _.nanos_since_epoch - earlier.nanos_since_epoch;
        return Duration { nanos: @as(u128, @intCast(diff)) };
    }

    /// Returns true if two `SystemTime` values are equal.
    pub fn eql(other: SystemTime): bool {
        return _.nanos_since_epoch == other.nanos_since_epoch;
    }
}

/// Deterministic SplitMix64 pseudo-random number generator used for jitter sampling.
pub struct Rng {
    pub state: u64,

    /// Initializes the PRNG from an explicit 64-bit seed.
    pub static fn fromSeed(seed: u64): Rng {
        return Rng { state: seed };
    }

    /// Initializes the PRNG from the current nanosecond system timestamp.
    pub static fn fromEntropy(): Rng {
        const ts: i128 = std.time.nanoTimestamp();
        const raw: u128 = @bitCast(ts);
        const seed: u64 = @truncate(raw ^ (raw >> 64));
        return Rng { state: seed | 1 };
    }

    /// Advances the generator and returns the next pseudo-random `u64`.
    pub fn nextU64(*_): u64 {
        _.state +%= 0x9e3779b97f4a7c15;
        let z = _.state;
        z = (z ^ (z >> 30)) *% 0xbf58476d1ce4e5b9;
        z = (z ^ (z >> 27)) *% 0x94d049bb133111eb;
        return z ^ (z >> 31);
    }

    /// Samples a uniform floating-point number in `[0.0, 1.0)`.
    pub fn nextF64(*_): f64 {
        const bits = _.nextU64() >> 11;
        return @as(f64, @floatFromInt(bits)) * (1.0 / 9007199254740992.0);
    }
}

/// A policy for deciding whether and when to retry.
pub trait RetryPolicy {
    /// Determine if a task should be retried according to a retry policy.
    fn shouldRetry(request_start_time: SystemTime, n_past_retries: u32): RetryDecision;
}

/// Outcome of evaluating a retry policy for a failed task.
pub enum RetryDecision {
    /// Retry after the specified timestamp.
    Retry: SystemTime,
    /// Give up.
    DoNotRetry,
}

/// Helper to check whether a `RetryDecision` is `Retry`.
pub fn isRetryDecision(decision: RetryDecision): bool {
    return switch (decision) {
        .Retry => true,
        .DoNotRetry => false,
    };
}

/// Helper to extract `execute_after` from a `RetryDecision`, or `null` if `DoNotRetry`.
pub fn retryExecuteAfter(decision: RetryDecision): SystemTime? {
    return switch (decision) {
        .Retry => |t| t,
        .DoNotRetry => null,
    };
}

/// The lower bound for the calculated interval in `Jitter.Bounded`,
/// as a fraction of the minimum interval.
pub const BOUNDED_MIN_BOUND_FRACTION: f64 = 0.5;

/// How to apply jitter to the retry intervals.
pub enum Jitter {
    /// Don't apply any jitter.
    None,
    /// Jitter between 0 and the calculated backoff duration.
    Full,
    /// Jitter between 50% of `min_retry_interval` and the calculated backoff duration.
    Bounded,
}

/// Apply the given `Jitter` strategy to `interval` with lower bound derived from `min_interval`.
pub fn applyJitter(jitter: Jitter, interval: Duration, min_interval: Duration, rng: *Rng): Duration {
    return switch (jitter) {
        .None => interval,
        .Full => {
            const jitter_factor = rng.nextF64();
            return interval.mulF64(jitter_factor);
        },
        .Bounded => {
            const jitter_factor = rng.nextF64();
            const min_bound = min_interval.mulF64(BOUNDED_MIN_BOUND_FRACTION);
            const jittered_wait_for = interval.saturatingSub(min_bound).mulF64(jitter_factor);
            return jittered_wait_for.saturatingAdd(min_bound);
        },
    };
}
