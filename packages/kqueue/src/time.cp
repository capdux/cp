// Time conversion utilities between Duration and POSIX timespec.
const std = @import("std");

pub const TimeError = error{
    Overflow,
};

/// Portable duration with second and nanosecond components.
pub const Duration = struct {
    secs: u64,
    nanos: u32,

    pub static fn new(secs: u64, nanos: u32): Duration {
        const extra_secs: u64 = @intCast(nanos / 1_000_000_000);
        const rem_nanos: u32 = nanos % 1_000_000_000;
        return Duration {
            secs: secs + extra_secs,
            nanos: rem_nanos,
        };
    }

    pub static fn fromMillis(ms: u64): Duration {
        return Duration {
            secs: ms / 1000,
            nanos: @intCast((ms % 1000) * 1_000_000),
        };
    }

    pub static fn fromSecs(secs: u64): Duration {
        return Duration { secs: secs, nanos: 0 };
    }

    pub static fn zero(): Duration {
        return Duration { secs: 0, nanos: 0 };
    }

    pub fn asSecs(): u64 {
        return _.secs;
    }

    pub fn subsecNanos(): u32 {
        return _.nanos;
    }

    pub fn asMillis(): u64 {
        return _.secs * 1000 + @as(u64, _.nanos / 1_000_000);
    }

    pub fn isZero(): bool {
        return _.secs == 0 and _.nanos == 0;
    }
};

/// POSIX-compatible timespec struct.
pub const Timespec = struct {
    tv_sec: i64,
    tv_nsec: i64,
};

/// Converts a `Duration` to a `Timespec`, returning `TimeError.Overflow` if
/// seconds or nanoseconds overflow signed 64-bit representation.
pub fn durationToTimespec(d: Duration): !Timespec {
    if (d.secs > @as(u64, @intCast(std.math.maxInt(i64)))) {
        return error.Overflow;
    }
    if (d.nanos >= 1_000_000_000) {
        return error.Overflow;
    }
    const tv_sec: i64 = @intCast(d.secs);
    const tv_nsec: i64 = @intCast(d.nanos);
    return Timespec {
        tv_sec: tv_sec,
        tv_nsec: tv_nsec,
    };
}

/// Converts a non-negative `Timespec` back to a `Duration`.
pub fn timespecToDuration(ts: Timespec): !Duration {
    if (ts.tv_sec < 0 or ts.tv_nsec < 0 or ts.tv_nsec >= 1_000_000_000) {
        return error.Overflow;
    }
    return Duration {
        secs: @intCast(ts.tv_sec),
        nanos: @intCast(ts.tv_nsec),
    };
}
