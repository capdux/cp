// gix-trace/src/cpu.cp — Wall-clock and per-thread CPU timing + human-readable duration formatting.
// Mirrors upstream `gix-trace/src/forest/cpu.rs` and `forest/tree/mod.rs::CpuTime`.

const std = @import("std");
const builtin = @import("builtin");

pub const NS_PER_US: u64 = 1_000;
pub const NS_PER_MS: u64 = 1_000_000;
pub const NS_PER_SEC: u64 = 1_000_000_000;
pub const NS_PER_MIN: u64 = 60_000_000_000;

/// Read a monotonic wall-clock timestamp in nanoseconds.
pub fn monotonicNowNs(): u64 {
    if (builtin.os.tag == .linux) {
        let ts: std.os.linux.timespec = undefined;
        const rc = std.os.linux.clock_gettime(std.os.linux.CLOCK.MONOTONIC, &ts);
        if (rc == 0 && ts.sec >= 0 && ts.nsec >= 0) {
            return @as(u64, @intCast(ts.sec)) * NS_PER_SEC + @as(u64, @intCast(ts.nsec));
        }
    }
    if (builtin.os.tag != .windows && builtin.os.tag != .wasi) {
        let ts: std.posix.timespec = undefined;
        if (std.posix.system.clock_gettime(std.posix.CLOCK.MONOTONIC, &ts) == 0) {
            if (ts.sec >= 0 && ts.nsec >= 0) {
                return @as(u64, @intCast(ts.sec)) * NS_PER_SEC + @as(u64, @intCast(ts.nsec));
            }
        }
    }
    return 0;
}

/// Read current thread CPU time in nanoseconds via `CLOCK_THREAD_CPUTIME_ID`.
pub fn threadCpuNowNs(): u64 {
    if (builtin.os.tag == .linux) {
        let ts: std.os.linux.timespec = undefined;
        const rc = std.os.linux.clock_gettime(std.os.linux.CLOCK.THREAD_CPUTIME_ID, &ts);
        if (rc == 0 && ts.sec >= 0 && ts.nsec >= 0) {
            return @as(u64, @intCast(ts.sec)) * NS_PER_SEC + @as(u64, @intCast(ts.nsec));
        }
    }
    return 0;
}

/// Read current process CPU time in nanoseconds via `CLOCK_PROCESS_CPUTIME_ID`.
pub fn processCpuNowNs(): u64 {
    if (builtin.os.tag == .linux) {
        let ts: std.os.linux.timespec = undefined;
        const rc = std.os.linux.clock_gettime(std.os.linux.CLOCK.PROCESS_CPUTIME_ID, &ts);
        if (rc == 0 && ts.sec >= 0 && ts.nsec >= 0) {
            return @as(u64, @intCast(ts.sec)) * NS_PER_SEC + @as(u64, @intCast(ts.nsec));
        }
    }
    return 0;
}

/// CPU time consumed during a span (`gix_trace::forest::tree::CpuTime`).
pub struct CpuTime {
    /// Total thread/user+system CPU nanoseconds.
    total_ns: u64 = 0,
    /// User-space CPU nanoseconds (when split breakdown is available).
    user_ns: u64 = 0,
    /// Kernel-space CPU nanoseconds (when split breakdown is available).
    system_ns: u64 = 0,

    pub static fn zero(): CpuTime {
        return CpuTime { total_ns: 0, user_ns: 0, system_ns: 0 };
    }

    pub static fn fromTotalNs(ns: u64): CpuTime {
        return CpuTime { total_ns: ns, user_ns: ns, system_ns: 0 };
    }

    pub static fn fromUserSystem(u_ns: u64, s_ns: u64): CpuTime {
        return CpuTime {
            total_ns: u_ns +| s_ns,
            user_ns: u_ns,
            system_ns: s_ns,
        };
    }

    /// Sample current thread CPU time.
    pub static fn now(): CpuTime {
        const ns = threadCpuNowNs();
        return CpuTime.fromTotalNs(ns);
    }

    /// Saturating difference `self - earlier`.
    pub fn saturatingSub(earlier: CpuTime): CpuTime {
        return CpuTime {
            total_ns: _.total_ns -| earlier.total_ns,
            user_ns: _.user_ns -| earlier.user_ns,
            system_ns: _.system_ns -| earlier.system_ns,
        };
    }

    /// Saturating addition `self + other`.
    pub fn add(other: CpuTime): CpuTime {
        return CpuTime {
            total_ns: _.total_ns +| other.total_ns,
            user_ns: _.user_ns +| other.user_ns,
            system_ns: _.system_ns +| other.system_ns,
        };
    }

    pub fn isZero(): bool {
        return _.total_ns == 0;
    }

    /// Compute CPU utilization percentage relative to `wall_ns` (clamped to 0..10000% for multi-core).
    pub fn utilizationPercent(wall_ns: u64): f64 {
        if (wall_ns == 0) return 0.0;
        const pct = (@as(f64, @floatFromInt(_.total_ns)) * 100.0) / @as(f64, @floatFromInt(wall_ns));
        return if (pct > 10000.0) 10000.0 else pct;
    }
}

/// Tracks wall-clock and CPU time across a span's lifetime.
pub struct SpanTimer {
    started: bool = false,
    stopped: bool = false,
    start_wall_ns: u64 = 0,
    end_wall_ns: u64 = 0,
    start_cpu: CpuTime = CpuTime.zero(),
    end_cpu: CpuTime = CpuTime.zero(),

    pub static fn zeroed(): SpanTimer {
        return SpanTimer {};
    }

    pub static fn start(): SpanTimer {
        return SpanTimer {
            started: true,
            stopped: false,
            start_wall_ns: monotonicNowNs(),
            end_wall_ns: 0,
            start_cpu: CpuTime.now(),
            end_cpu: CpuTime.zero(),
        };
    }

    pub fn stop(*_) {
        if (!_.started || _.stopped) return;
        _.end_wall_ns = monotonicNowNs();
        _.end_cpu = CpuTime.now();
        _.stopped = true;
    }

    pub fn elapsedWallNs(): u64 {
        if (!_.started) return 0;
        const end = if (_.stopped) _.end_wall_ns else monotonicNowNs();
        return end -| _.start_wall_ns;
    }

    pub fn elapsedCpu(): CpuTime {
        if (!_.started) return CpuTime.zero();
        const end = if (_.stopped) _.end_cpu else CpuTime.now();
        return end.saturatingSub(_.start_cpu);
    }
}

/// Format a nanosecond duration into compact human-readable form (`ns`, `µs`, `ms`, `s`, `m`).
pub fn formatDurationNs(ns: u64, buf: []u8): []const u8 {
    if (ns < NS_PER_US) {
        return std.fmt.bufPrint(buf, "{d}ns", .{ns}) catch buf[0..0];
    }
    if (ns < NS_PER_MS) {
        const us = @as(f64, @floatFromInt(ns)) / @as(f64, @floatFromInt(NS_PER_US));
        return std.fmt.bufPrint(buf, "{d:.2}us", .{us}) catch buf[0..0];
    }
    if (ns < NS_PER_SEC) {
        const ms = @as(f64, @floatFromInt(ns)) / @as(f64, @floatFromInt(NS_PER_MS));
        return std.fmt.bufPrint(buf, "{d:.2}ms", .{ms}) catch buf[0..0];
    }
    if (ns < NS_PER_MIN) {
        const sec = @as(f64, @floatFromInt(ns)) / @as(f64, @floatFromInt(NS_PER_SEC));
        return std.fmt.bufPrint(buf, "{d:.2}s", .{sec}) catch buf[0..0];
    }
    const mins = ns / NS_PER_MIN;
    const rem_sec = @as(f64, @floatFromInt(ns % NS_PER_MIN)) / @as(f64, @floatFromInt(NS_PER_SEC));
    return std.fmt.bufPrint(buf, "{d}m{d:.1}s", .{ mins, rem_sec }) catch buf[0..0];
}

/// Compute self-time percentage `(self_ns / total_ns) * 100.0`.
pub fn selfPercent(self_ns: u64, total_ns: u64): f64 {
    if (total_ns == 0) return 100.0;
    const pct = (@as(f64, @floatFromInt(self_ns)) * 100.0) / @as(f64, @floatFromInt(total_ns));
    return if (pct > 100.0) 100.0 else pct;
}
