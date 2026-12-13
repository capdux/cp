// standback::duration_ops — Rust 1.38 - 1.53 Duration arithmetic & float conversion backports
const std = @import("std");

pub const NANOS_PER_SEC: u32 = 1_000_000_000;
pub const NANOS_PER_MILLI: u32 = 1_000_000;
pub const NANOS_PER_MICRO: u32 = 1_000;
pub const MILLIS_PER_SEC: u64 = 1_000;
pub const MICROS_PER_SEC: u64 = 1_000_000;

/// Error returned by fallible `Duration::try_from_secs_f64`.
pub const TryFromFloatSecsError = error{
    Negative,
    OverflowOrNan,
};

/// High-precision duration (`u64` seconds + `u32` subsec nanoseconds, `core::time::Duration`).
pub struct Duration {
    pub secs: u64,
    pub nanos: u32,

    pub static fn zero(): Duration {
        return .{ .secs = 0, .nanos = 0 };
    }

    pub static fn max(): Duration {
        return .{ .secs = std.math.maxInt(u64), .nanos = NANOS_PER_SEC - 1 };
    }

    pub static fn new(secs: u64, nanos: u32): Duration {
        const extra_secs = @as(u64, nanos / NANOS_PER_SEC);
        const rem_nanos = nanos % NANOS_PER_SEC;
        return .{
            .secs = secs +| extra_secs,
            .nanos = rem_nanos,
        };
    }

    pub static fn fromSecs(secs: u64): Duration {
        return .{ .secs = secs, .nanos = 0 };
    }

    pub static fn fromMillis(millis: u64): Duration {
        return .{
            .secs = millis / MILLIS_PER_SEC,
            .nanos = @intCast((millis % MILLIS_PER_SEC) * NANOS_PER_MILLI),
        };
    }

    pub static fn fromMicros(micros: u64): Duration {
        return .{
            .secs = micros / MICROS_PER_SEC,
            .nanos = @intCast((micros % MICROS_PER_SEC) * NANOS_PER_MICRO),
        };
    }

    pub static fn fromNanos(nanos: u64): Duration {
        return .{
            .secs = nanos / @as(u64, NANOS_PER_SEC),
            .nanos = @intCast(nanos % @as(u64, NANOS_PER_SEC)),
        };
    }

    /// Construct a `Duration` from floating-point seconds (`Duration::try_from_secs_f64`, Rust 1.66).
    pub static fn tryFromSecsF64(secs: f64): !Duration {
        if (std.math.isNan(secs) or std.math.isInf(secs)) return TryFromFloatSecsError.OverflowOrNan;
        if (secs < 0.0) return TryFromFloatSecsError.Negative;
        if (secs >= 18446744073709551616.0) return TryFromFloatSecsError.OverflowOrNan;
        const whole: u64 = @intFromFloat(@floor(secs));
        const frac = secs - @floor(secs);
        let ns: u32 = @intFromFloat(@round(frac * @as(f64, @floatFromInt(NANOS_PER_SEC))));
        let s = whole;
        if (ns >= NANOS_PER_SEC) {
            s += 1;
            ns -= NANOS_PER_SEC;
        }
        return .{ .secs = s, .nanos = ns };
    }

    /// Check if this duration is zero (`Duration::is_zero`, Rust 1.53).
    pub fn isZero(): bool {
        return _.secs == 0 and _.nanos == 0;
    }

    pub fn asSecs(): u64 {
        return _.secs;
    }

    pub fn subsecMillis(): u32 {
        return _.nanos / NANOS_PER_MILLI;
    }

    pub fn subsecMicros(): u32 {
        return _.nanos / NANOS_PER_MICRO;
    }

    pub fn subsecNanos(): u32 {
        return _.nanos;
    }

    pub fn asMillis(): u128 {
        return @as(u128, _.secs) * 1_000 + @as(u128, _.nanos / NANOS_PER_MILLI);
    }

    pub fn asMicros(): u128 {
        return @as(u128, _.secs) * 1_000_000 + @as(u128, _.nanos / NANOS_PER_MICRO);
    }

    pub fn asNanos(): u128 {
        return @as(u128, _.secs) * 1_000_000_000 + @as(u128, _.nanos);
    }

    /// Convert to `f64` seconds (`Duration::as_secs_f64`, Rust 1.38).
    pub fn asSecsF64(): f64 {
        return @as(f64, @floatFromInt(_.secs)) + (@as(f64, @floatFromInt(_.nanos)) / 1_000_000_000.0);
    }

    /// Checked addition (`Duration::checked_add`).
    pub fn checkedAdd(rhs: Duration): Duration? {
        let secs = std.math.add(u64, _.secs, rhs.secs) catch return null;
        let nanos = _.nanos + rhs.nanos;
        if (nanos >= NANOS_PER_SEC) {
            nanos -= NANOS_PER_SEC;
            secs = std.math.add(u64, secs, 1) catch return null;
        }
        return .{ .secs = secs, .nanos = nanos };
    }

    /// Saturating addition (`Duration::saturating_add`, Rust 1.53).
    pub fn saturatingAdd(rhs: Duration): Duration {
        return _.checkedAdd(rhs) orelse Duration.max();
    }

    /// Checked subtraction (`Duration::checked_sub`).
    pub fn checkedSub(rhs: Duration): Duration? {
        if (_.secs < rhs.secs) return null;
        if (_.nanos >= rhs.nanos) {
            return .{ .secs = _.secs - rhs.secs, .nanos = _.nanos - rhs.nanos };
        }
        if (_.secs == rhs.secs) return null;
        return .{
            .secs = _.secs - rhs.secs - 1,
            .nanos = _.nanos + NANOS_PER_SEC - rhs.nanos,
        };
    }

    /// Saturating subtraction (`Duration::saturating_sub`, Rust 1.53).
    pub fn saturatingSub(rhs: Duration): Duration {
        return _.checkedSub(rhs) orelse Duration.zero();
    }

    /// Saturating multiplication by `u32` (`Duration::saturating_mul`, Rust 1.53).
    pub fn saturatingMul(rhs: u32): Duration {
        const total_ns = @as(u128, _.asNanos()) * @as(u128, rhs);
        const s = total_ns / 1_000_000_000;
        if (s > @as(u128, std.math.maxInt(u64))) return Duration.max();
        return .{
            .secs = @intCast(s),
            .nanos = @intCast(total_ns % 1_000_000_000),
        };
    }

    /// Divide this `Duration` by another `Duration` as `f64` (`Duration::div_duration_f64`, Rust 1.79).
    pub fn divDurationF64(rhs: Duration): f64 {
        return _.asSecsF64() / rhs.asSecsF64();
    }

    /// Absolute difference between two durations (`Duration::abs_diff`).
    pub fn absDiff(other: Duration): Duration {
        if (d := _.checkedSub(other)) return d;
        return other.saturatingSub(_);
    }

    pub fn eql(other: Duration): bool {
        return _.secs == other.secs and _.nanos == other.nanos;
    }
}
