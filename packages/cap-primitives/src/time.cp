// Capability-based clocks, timestamps, and durations (mirrors src/time/).
const std = @import("std");
import { AmbientAuthority } from "./ambient_authority.cp";

pub const NANOS_PER_SEC: u64 = 1_000_000_000;
pub const NANOS_PER_MILLI: u64 = 1_000_000;
pub const NANOS_PER_MICRO: u64 = 1_000;
pub const MILLIS_PER_SEC: u64 = 1_000;
pub const MICROS_PER_SEC: u64 = 1_000_000;

/// A span of time represented as seconds and sub-second nanoseconds.
pub struct Duration {
    secs: u64 = 0;
    nanos: u32 = 0;

    pub static fn zero(): Duration {
        return .{ .secs = 0, .nanos = 0 };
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
            .secs = nanos / NANOS_PER_SEC,
            .nanos = @intCast(nanos % NANOS_PER_SEC),
        };
    }

    pub static fn init(secs: u64, nanos: u32): Duration {
        const extra_secs: u64 = @as(u64, nanos) / NANOS_PER_SEC;
        const rem_nanos: u32 = @intCast(@as(u64, nanos) % NANOS_PER_SEC);
        return .{
            .secs = secs +| extra_secs,
            .nanos = rem_nanos,
        };
    }

    pub fn asSecs(): u64 {
        return _.secs;
    }

    pub fn subsecNanos(): u32 {
        return _.nanos;
    }

    pub fn subsecMillis(): u32 {
        return _.nanos / @as(u32, @intCast(NANOS_PER_MILLI));
    }

    pub fn subsecMicros(): u32 {
        return _.nanos / @as(u32, @intCast(NANOS_PER_MICRO));
    }

    pub fn asNanos(): u128 {
        return @as(u128, _.secs) * @as(u128, NANOS_PER_SEC) + @as(u128, _.nanos);
    }

    pub fn asMillis(): u128 {
        return @as(u128, _.secs) * @as(u128, MILLIS_PER_SEC) + @as(u128, _.subsecMillis());
    }

    pub fn asSecsF64(): f64 {
        return @as(f64, @floatFromInt(_.secs)) + (@as(f64, @floatFromInt(_.nanos)) / 1_000_000_000.0);
    }

    pub fn isZero(): bool {
        return _.secs == 0 && _.nanos == 0;
    }

    pub fn checkedAdd(other: Duration): Duration? {
        let total_nanos: u64 = @as(u64, _.nanos) + @as(u64, other.nanos);
        let carry: u64 = 0;
        if (total_nanos >= NANOS_PER_SEC) {
            total_nanos -= NANOS_PER_SEC;
            carry = 1;
        }
        const s1 = std.math.add(u64, _.secs, other.secs) catch { return null; };
        const s2 = std.math.add(u64, s1, carry) catch { return null; };
        return .{ .secs = s2, .nanos = @intCast(total_nanos) };
    }

    pub fn checkedSub(other: Duration): Duration? {
        if (_.secs < other.secs) {
            return null;
        }
        if (_.secs == other.secs && _.nanos < other.nanos) {
            return null;
        }
        if (_.nanos >= other.nanos) {
            return .{
                .secs = _.secs - other.secs,
                .nanos = _.nanos - other.nanos,
            };
        }
        return .{
            .secs = _.secs - other.secs - 1,
            .nanos = @intCast(@as(u64, _.nanos) + NANOS_PER_SEC - @as(u64, other.nanos)),
        };
    }

    pub fn saturatingAdd(other: Duration): Duration {
        if (res := _.checkedAdd(other)) {
            return res;
        }
        return .{ .secs = std.math.maxInt(u64), .nanos = @intCast(NANOS_PER_SEC - 1) };
    }

    pub fn saturatingSub(other: Duration): Duration {
        if (res := _.checkedSub(other)) {
            return res;
        }
        return Duration.zero();
    }

    pub fn cmp(other: Duration): std.math.Order {
        if (_.secs < other.secs) return .lt;
        if (_.secs > other.secs) return .gt;
        if (_.nanos < other.nanos) return .lt;
        if (_.nanos > other.nanos) return .gt;
        return .eq;
    }

    pub fn eql(other: Duration): bool {
        return _.secs == other.secs && _.nanos == other.nanos;
    }
}

/// POSIX timespec representation (signed seconds + nanoseconds).
pub struct Timespec {
    tv_sec: i64 = 0;
    tv_nsec: i64 = 0;

    pub static fn init(sec: i64, nsec: i64): Timespec {
        return .{ .tv_sec = sec, .tv_nsec = nsec };
    }

    pub static fn fromNanos(ns: i128): Timespec {
        const sec: i64 = @intCast(@divFloor(ns, @as(i128, NANOS_PER_SEC)));
        const rem: i64 = @intCast(@mod(ns, @as(i128, NANOS_PER_SEC)));
        return .{ .tv_sec = sec, .tv_nsec = rem };
    }

    pub fn toNanos(): i128 {
        return @as(i128, _.tv_sec) * @as(i128, NANOS_PER_SEC) + @as(i128, _.tv_nsec);
    }

    pub fn eql(other: Timespec): bool {
        return _.tv_sec == other.tv_sec && _.tv_nsec == other.tv_nsec;
    }
}

/// A measurement of the system clock (wall-clock time relative to UNIX_EPOCH).
pub struct SystemTime {
    secs_since_epoch: i64 = 0;
    nanos: u32 = 0;

    pub static fn unixEpoch(): SystemTime {
        return .{ .secs_since_epoch = 0, .nanos = 0 };
    }

    pub static fn fromTimespec(ts: Timespec): SystemTime {
        let secs = ts.tv_sec;
        let ns = ts.tv_nsec;
        if (ns < 0) {
            secs -= 1;
            ns += @as(i64, @intCast(NANOS_PER_SEC));
        }
        return .{
            .secs_since_epoch = secs,
            .nanos = @intCast(ns),
        };
    }

    pub static fn fromUnixNanos(ns: i128): SystemTime {
        return SystemTime.fromTimespec(Timespec.fromNanos(ns));
    }

    pub fn toTimespec(): Timespec {
        return .{
            .tv_sec = _.secs_since_epoch,
            .tv_nsec = @as(i64, _.nanos),
        };
    }

    pub fn toUnixNanos(): i128 {
        return @as(i128, _.secs_since_epoch) * @as(i128, NANOS_PER_SEC) + @as(i128, _.nanos);
    }

    pub fn durationSince(earlier: SystemTime): Duration? {
        const diff = _.toUnixNanos() - earlier.toUnixNanos();
        if (diff < 0) {
            return null;
        }
        const udiff: u128 = @intCast(diff);
        return .{
            .secs = @intCast(udiff / @as(u128, NANOS_PER_SEC)),
            .nanos = @intCast(udiff % @as(u128, NANOS_PER_SEC)),
        };
    }

    pub fn durationSinceEpoch(): Duration? {
        return _.durationSince(SystemTime.unixEpoch());
    }

    pub fn checkedAdd(dur: Duration): SystemTime? {
        const total = _.toUnixNanos() + @as(i128, @intCast(dur.asNanos()));
        return SystemTime.fromUnixNanos(total);
    }

    pub fn checkedSub(dur: Duration): SystemTime? {
        const total = _.toUnixNanos() - @as(i128, @intCast(dur.asNanos()));
        return SystemTime.fromUnixNanos(total);
    }

    pub fn cmp(other: SystemTime): std.math.Order {
        if (_.secs_since_epoch < other.secs_since_epoch) return .lt;
        if (_.secs_since_epoch > other.secs_since_epoch) return .gt;
        if (_.nanos < other.nanos) return .lt;
        if (_.nanos > other.nanos) return .gt;
        return .eq;
    }

    pub fn eql(other: SystemTime): bool {
        return _.secs_since_epoch == other.secs_since_epoch && _.nanos == other.nanos;
    }
}

/// A measurement of a monotonically non-decreasing clock.
pub struct Instant {
    nanos: i128 = 0;

    pub static fn fromNanos(ns: i128): Instant {
        return .{ .nanos = ns };
    }

    pub fn asNanos(): i128 {
        return _.nanos;
    }

    pub fn durationSince(earlier: Instant): Duration {
        const diff = _.nanos - earlier.nanos;
        if (diff <= 0) {
            return Duration.zero();
        }
        const udiff: u128 = @intCast(diff);
        return .{
            .secs = @intCast(udiff / @as(u128, NANOS_PER_SEC)),
            .nanos = @intCast(udiff % @as(u128, NANOS_PER_SEC)),
        };
    }

    pub fn checkedDurationSince(earlier: Instant): Duration? {
        const diff = _.nanos - earlier.nanos;
        if (diff < 0) {
            return null;
        }
        const udiff: u128 = @intCast(diff);
        return .{
            .secs = @intCast(udiff / @as(u128, NANOS_PER_SEC)),
            .nanos = @intCast(udiff % @as(u128, NANOS_PER_SEC)),
        };
    }

    pub fn checkedAdd(dur: Duration): Instant? {
        return .{ .nanos = _.nanos + @as(i128, @intCast(dur.asNanos())) };
    }

    pub fn checkedSub(dur: Duration): Instant? {
        return .{ .nanos = _.nanos - @as(i128, @intCast(dur.asNanos())) };
    }

    pub fn cmp(other: Instant): std.math.Order {
        if (_.nanos < other.nanos) return .lt;
        if (_.nanos > other.nanos) return .gt;
        return .eq;
    }

    pub fn eql(other: Instant): bool {
        return _.nanos == other.nanos;
    }
}

/// Specification for setting file timestamps (mirrors `cap_primitives::fs::SystemTimeSpec`).
pub const SystemTimeSpec = union(enum) {
    /// Set timestamp to an absolute `SystemTime`.
    absolute: SystemTime,
    /// Set timestamp to the current system clock time (`UTIME_NOW`).
    symbolic_now: void,

    pub static fn fromAbsolute(t: SystemTime): SystemTimeSpec {
        return .{ .absolute = t };
    }

    pub static fn now(): SystemTimeSpec {
        return .{ .symbolic_now = {} };
    }

    pub fn isSymbolicNow(): bool {
        return switch (_) {
            .symbolic_now => true,
            .absolute => false,
        };
    }
};

/// Capability handle granting access to the host wall-clock (`SystemClock`).
pub struct SystemClock {
    _authority_checked: bool = true;

    pub static fn init(_auth: AmbientAuthority): SystemClock {
        * = _auth;
        return .{ ._authority_checked = true };
    }

    pub fn now(): SystemTime {
        const ns = std.Io.Clock.real.now(std.Io.Threaded.global_single_threaded.io()).nanoseconds;
        return SystemTime.fromUnixNanos(ns);
    }

    pub fn resolution(): Duration {
        return Duration.fromNanos(1);
    }

    pub fn elapsed(since: SystemTime): Duration? {
        return _.now().durationSince(since);
    }
}

fn nowNanos(): i128 {
    return std.Io.Clock.real.now(std.Io.Threaded.global_single_threaded.io()).nanoseconds;
}

/// Capability handle granting access to the host monotonic clock (`MonotonicClock`).
pub struct MonotonicClock {
    _authority_checked: bool = true;

    pub static fn init(_auth: AmbientAuthority): MonotonicClock {
        * = _auth;
        return .{ ._authority_checked = true };
    }

    pub fn now(): Instant {
        const ns = std.Io.Clock.real.now(std.Io.Threaded.global_single_threaded.io()).nanoseconds;
        return Instant.fromNanos(ns);
    }

    pub fn resolution(): Duration {
        return Duration.fromNanos(1);
    }

    pub fn elapsed(since: Instant): Duration {
        return _.now().durationSince(since);
    }
}
