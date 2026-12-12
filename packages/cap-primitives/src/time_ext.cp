// Extended capability clock utilities: UTIME_NOW/UTIME_OMIT encoding, UTC calendar breakdown,
// ISO-8601 formatting, Deadline tracker, and deterministic MockClock.
const std = @import("std");
import { CapIoError } from "./errors.cp";
import { Duration, Instant, NANOS_PER_SEC, SystemTime, SystemTimeSpec, Timespec } from "./time.cp";

/// POSIX special `tv_nsec` sentinels for `utimensat(2)`.
pub const UTIME_NOW: i64 = (1 << 30) - 1;
pub const UTIME_OMIT: i64 = (1 << 30) - 2;

/// Pair of POSIX `timespec` values `[atime, mtime]` ready for `utimensat(2)`.
pub struct UtimensPair {
    atime: Timespec;
    mtime: Timespec;

    pub static fn fromSpecs(atime_spec: SystemTimeSpec?, mtime_spec: SystemTimeSpec?): UtimensPair {
        const at = encodeTimeSpec(atime_spec);
        const mt = encodeTimeSpec(mtime_spec);
        return .{ .atime = at, .mtime = mt };
    }

    pub fn isBothOmit(): bool {
        return _.atime.tv_nsec == UTIME_OMIT && _.mtime.tv_nsec == UTIME_OMIT;
    }

    pub fn isAtimeNow(): bool {
        return _.atime.tv_nsec == UTIME_NOW;
    }

    pub fn isMtimeNow(): bool {
        return _.mtime.tv_nsec == UTIME_NOW;
    }
}

/// Encode an optional `SystemTimeSpec` into a POSIX `Timespec` (`UTIME_OMIT`, `UTIME_NOW`, or absolute).
pub fn encodeTimeSpec(spec: SystemTimeSpec?): Timespec {
    if (s := spec) {
        return switch (s) {
            .symbolic_now => Timespec.init(0, UTIME_NOW),
            .absolute => |t| t.toTimespec(),
        };
    }
    return Timespec.init(0, UTIME_OMIT);
}

/// Civil UTC date/time breakdown (Howard Hinnant's civil-from-days algorithm).
pub struct UtcDateTime {
    year: i32;
    month: u8;
    day: u8;
    hour: u8;
    minute: u8;
    second: u8;
    nanos: u32;

    pub static fn fromSystemTime(t: SystemTime): UtcDateTime {
        const secs = t.secs_since_epoch;
        const days = @divFloor(secs, 86400);
        const rem_secs: u64 = @intCast(@mod(secs, 86400));

        const z: i64 = days + 719468;
        const era: i64 = @divFloor(if (z >= 0) z else z - 146096, 146097);
        const doe: u64 = @intCast(z - era * 146097);
        const yoe: u64 = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
        let y: i64 = @as(i64, @intCast(yoe)) + era * 400;
        const doy: u64 = doe - (365 * yoe + yoe / 4 - yoe / 100);
        const mp: u64 = (5 * doy + 2) / 153;
        const d: u8 = @intCast(doy - (153 * mp + 2) / 5 + 1);
        const m: u8 = @intCast(if (mp < 10) mp + 3 else mp - 9);
        if (m <= 2) {
            y += 1;
        }

        const hour: u8 = @intCast(rem_secs / 3600);
        const minute: u8 = @intCast((rem_secs % 3600) / 60);
        const second: u8 = @intCast(rem_secs % 60);

        return .{
            .year = @intCast(y),
            .month = m,
            .day = d,
            .hour = hour,
            .minute = minute,
            .second = second,
            .nanos = t.nanos,
        };
    }

    pub fn formatIso8601Alloc(allocator: std.mem.Allocator): ([]u8)! {
        return std.fmt.allocPrint(
            allocator,
            "{d:0>4}-{d:0>2}-{d:0>2}T{d:0>2}:{d:0>2}:{d:0>2}Z",
            .{ _.year, _.month, _.day, _.hour, _.minute, _.second },
        );
    }
}

/// Deterministic mock clock for reproducible capability-time tests.
pub struct MockClock {
    wall_ns: i128 = 0;
    mono_ns: i128 = 0;
    resolution_ns: u64 = 1;

    pub static fn init(wall_secs: i64, mono_ns: i128): MockClock {
        return .{
            .wall_ns = @as(i128, wall_secs) * @as(i128, NANOS_PER_SEC),
            .mono_ns = mono_ns,
            .resolution_ns = 1,
        };
    }

    pub fn advance(*_, dur: Duration) {
        const delta: i128 = @intCast(dur.asNanos());
        _.wall_ns += delta;
        _.mono_ns += delta;
    }

    pub fn setWallTime(*_, t: SystemTime) {
        _.wall_ns = t.toUnixNanos();
    }

    pub fn systemNow(): SystemTime {
        return SystemTime.fromUnixNanos(_.wall_ns);
    }

    pub fn monotonicNow(): Instant {
        return Instant.fromNanos(_.mono_ns);
    }

    pub fn resolution(): Duration {
        return Duration.fromNanos(_.resolution_ns);
    }
}

/// Monotonic deadline helper for timeout-bounded capability operations.
pub struct Deadline {
    target: Instant;

    pub static fn after(now: Instant, timeout: Duration): Deadline {
        const end = now.checkedAdd(timeout) orelse now;
        return .{ .target = end };
    }

    pub fn isExpired(now: Instant): bool {
        return now.cmp(_.target) != .lt;
    }

    pub fn remaining(now: Instant): Duration {
        return _.target.durationSince(now);
    }
}
