// Core retry policy types: Duration, SystemTime, Rng, RetryPolicy, RetryDecision, Jitter.
const std = @import("std");

pub const NANOS_PER_SEC: u128 = 1_000_000_000;
pub const NANOS_PER_MILLI: u128 = 1_000_000;
pub const NANOS_PER_MICRO: u128 = 1_000;

/// Nanosecond-precision duration (mirrors `std::time::Duration`).
pub struct Duration {
    pub nanos: u128,

    pub static fn zero(): Duration { return Duration { nanos: 0 }; }
    pub static fn fromSecs(secs: u64): Duration { return Duration { nanos: @as(u128, secs) * NANOS_PER_SEC }; }
    pub static fn fromMillis(millis: u64): Duration { return Duration { nanos: @as(u128, millis) * NANOS_PER_MILLI }; }
    pub static fn fromMicros(micros: u64): Duration { return Duration { nanos: @as(u128, micros) * NANOS_PER_MICRO }; }
    pub static fn fromNanos(ns: u128): Duration { return Duration { nanos: ns }; }
    pub fn asSecs(): u64 { return @as(u64, @intCast(_.nanos / NANOS_PER_SEC)); }
    pub fn asMillis(): u128 { return _.nanos / NANOS_PER_MILLI; }
    pub fn asNanos(): u128 { return _.nanos; }
    pub fn asSecsF64(): f64 { return @as(f64, @floatFromInt(_.nanos)) / 1_000_000_000.0; }
    pub fn isZero(): bool { return _.nanos == 0; }
    pub fn saturatingAdd(other: Duration): Duration { return Duration { nanos: _.nanos +| other.nanos }; }
    pub fn saturatingSub(other: Duration): Duration { return Duration { nanos: _.nanos -| other.nanos }; }
    pub fn saturatingMul(rhs: u32): Duration { return Duration { nanos: _.nanos *| @as(u128, rhs) }; }

    pub fn mulF64(rhs: f64): Duration {
        if (rhs <= 0.0 or std.math.isNan(rhs)) return Duration.zero();
        const scaled = @as(f64, @floatFromInt(_.nanos)) * rhs;
        if (scaled <= 0.0) return Duration.zero();
        return Duration { nanos: @as(u128, @intFromFloat(scaled)) };
    }

    pub static fn min(a: Duration, b: Duration): Duration { return if (a.nanos <= b.nanos) a else b; }
    pub fn eql(other: Duration): bool { return _.nanos == other.nanos; }
    pub fn lte(other: Duration): bool { return _.nanos <= other.nanos; }
    pub fn lt(other: Duration): bool { return _.nanos < other.nanos; }
    pub fn gte(other: Duration): bool { return _.nanos >= other.nanos; }
}

/// System clock timestamp (mirrors `std::time::SystemTime`).
pub struct SystemTime {
    pub nanos_since_epoch: i128,

    pub static fn now(): SystemTime { return SystemTime { nanos_since_epoch: std.time.nanoTimestamp() }; }
    pub static fn fromNanos(ns: i128): SystemTime { return SystemTime { nanos_since_epoch: ns }; }
    pub fn eql(other: SystemTime): bool { return _.nanos_since_epoch == other.nanos_since_epoch; }

    pub fn checkedAdd(dur: Duration): SystemTime? {
        const res = std.math.add(i128, _.nanos_since_epoch, @as(i128, @intCast(dur.nanos))) catch return null;
        return SystemTime { nanos_since_epoch: res };
    }

    pub fn checkedSub(dur: Duration): SystemTime? {
        const res = std.math.sub(i128, _.nanos_since_epoch, @as(i128, @intCast(dur.nanos))) catch return null;
        return SystemTime { nanos_since_epoch: res };
    }

    pub fn durationSince(earlier: SystemTime): Duration? {
        if (_.nanos_since_epoch < earlier.nanos_since_epoch) return null;
        return Duration { nanos: @as(u128, @intCast(_.nanos_since_epoch - earlier.nanos_since_epoch)) };
    }
}

/// Deterministic SplitMix64 PRNG for jitter sampling.
pub struct Rng {
    pub state: u64,

    pub static fn fromSeed(seed: u64): Rng { return Rng { state: seed }; }

    pub static fn fromEntropy(): Rng {
        const raw: u128 = @bitCast(std.time.nanoTimestamp());
        const seed: u64 = @truncate(raw ^ (raw >> 64));
        return Rng { state: seed | 1 };
    }

    pub fn nextU64(*_): u64 {
        _.state +%= 0x9e3779b97f4a7c15;
        let z = _.state;
        z = (z ^ (z >> 30)) *% 0xbf58476d1ce4e5b9;
        z = (z ^ (z >> 27)) *% 0x94d049bb133111eb;
        return z ^ (z >> 31);
    }

    pub fn nextF64(*_): f64 {
        return @as(f64, @floatFromInt(_.nextU64() >> 11)) * (1.0 / 9007199254740992.0);
    }
}

pub trait RetryPolicy {
    fn shouldRetry(request_start_time: SystemTime, n_past_retries: u32): RetryDecision;
}

pub enum RetryDecision {
    Retry: SystemTime,
    DoNotRetry,
}

pub fn isRetryDecision(decision: RetryDecision): bool {
    return switch (decision) { .Retry => true, .DoNotRetry => false };
}

pub fn retryExecuteAfter(decision: RetryDecision): SystemTime? {
    return switch (decision) { .Retry => |t| t, .DoNotRetry => null };
}

pub const BOUNDED_MIN_BOUND_FRACTION: f64 = 0.5;

pub enum Jitter { None, Full, Bounded }

pub fn applyJitter(jitter: Jitter, interval: Duration, min_interval: Duration, rng: *Rng): Duration {
    return switch (jitter) {
        .None => interval,
        .Full => interval.mulF64(rng.nextF64()),
        .Bounded => {
            const min_bound = min_interval.mulF64(BOUNDED_MIN_BOUND_FRACTION);
            return interval.saturatingSub(min_bound).mulF64(rng.nextF64()).saturatingAdd(min_bound);
        },
    };
}
