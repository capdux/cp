// SystemTime and SystemTimeSpec definitions for fs-set-times
const std = @import("std");

/// Nanoseconds per second.
pub const NANOS_PER_SEC: u32 = 1_000_000_000;

/// Difference in seconds between Windows epoch (1601-01-01) and Unix epoch (1970-01-01).
pub const WINDOWS_EPOCH_DIFF_SECS: i64 = 11_644_473_600;

/// A measurement of the system clock relative to the Unix epoch (1970-01-01 00:00:00 UTC).
pub struct SystemTime {
    secs: i64 = 0,
    nanos: u32 = 0,

    /// The Unix epoch (1970-01-01T00:00:00Z).
    pub static fn unixEpoch(): SystemTime {
        return SystemTime { secs: 0, nanos: 0 };
    }

    /// Create a `SystemTime` from seconds and sub-second nanoseconds since Unix epoch.
    pub static fn fromSecsNanos(secs: i64, nanos: u32): SystemTime {
        let s = secs;
        let n = nanos;
        if (n >= NANOS_PER_SEC) {
            s += @as(i64, @intCast(n / NANOS_PER_SEC));
            n = n % NANOS_PER_SEC;
        }
        return SystemTime { secs: s, nanos: n };
    }

    /// Create a `SystemTime` from whole seconds since Unix epoch.
    pub static fn fromSecs(secs: i64): SystemTime {
        return SystemTime { secs: secs, nanos: 0 };
    }

    /// Return the current system wall-clock time via Linux `clock_gettime(CLOCK_REALTIME)`.
    pub static fn now(): SystemTime {
        let ts: std.os.linux.timespec = .{ .sec = 0, .nsec = 0 };
        * = std.os.linux.clock_gettime(.REALTIME, &ts);
        const nsec: u32 = if (ts.nsec < 0) 0 else @intCast(ts.nsec);
        return SystemTime { secs: @intCast(ts.sec), nanos: nsec };
    }

    /// Seconds since Unix epoch.
    pub fn asSecs(): i64 {
        return _.secs;
    }

    /// Sub-second nanoseconds component (`0..999_999_999`).
    pub fn subsecNanos(): u32 {
        return _.nanos;
    }

    /// Equality check.
    pub fn eql(other: SystemTime): bool {
        return _.secs == other.secs && _.nanos == other.nanos;
    }
}

/// A value for specifying a filesystem timestamp.
pub union(enum) SystemTimeSpec {
    /// A value which always represents the current time, in symbolic form, so
    /// that even as time elapses, it continues to represent the current time.
    SymbolicNow: void,
    /// An absolute time value.
    Absolute: SystemTime,

    /// Construct a `SymbolicNow` timestamp specification.
    pub static fn symbolicNow(): SystemTimeSpec {
        return SystemTimeSpec { .SymbolicNow = {} };
    }

    /// Construct an `Absolute` timestamp specification from a `SystemTime`.
    pub static fn absolute(time: SystemTime): SystemTimeSpec {
        return SystemTimeSpec { .Absolute = time };
    }

    /// Conversion helper matching Rust `From<SystemTime> for SystemTimeSpec`.
    pub static fn fromSystemTime(time: SystemTime): SystemTimeSpec {
        return SystemTimeSpec { .Absolute = time };
    }

    /// Construct an `Absolute` timestamp directly from Unix seconds and nanoseconds.
    pub static fn fromUnix(secs: i64, nanos: u32): SystemTimeSpec {
        return SystemTimeSpec { .Absolute = SystemTime.fromSecsNanos(secs, nanos) };
    }

    /// Returns true if this specification is `SymbolicNow`.
    pub fn isSymbolicNow(): bool {
        return switch (_) {
            .SymbolicNow => true,
            .Absolute => false,
        };
    }

    /// Returns the absolute `SystemTime` if set, or `null` for `SymbolicNow`.
    pub fn asAbsolute(): SystemTime? {
        return switch (_) {
            .SymbolicNow => null,
            .Absolute => |t| t,
        };
    }
}

/// Portable representation of a Windows `FILETIME` (100-nanosecond intervals since 1601-01-01).
pub struct FileTime {
    dw_low_date_time: u32 = 0,
    dw_high_date_time: u32 = 0,

    pub fn toIntervals(): u64 {
        return (@as(u64, _.dw_high_date_time) << 32) | @as(u64, _.dw_low_date_time);
    }

    pub static fn fromIntervals(intervals: u64): FileTime {
        return FileTime {
            dw_low_date_time: @truncate(intervals),
            dw_high_date_time: @truncate(intervals >> 32),
        };
    }
}
