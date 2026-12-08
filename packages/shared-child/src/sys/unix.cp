// packages/shared-child/src/sys/unix.cp
// Unix/Linux non-reaping process wait helpers backed by POSIX waitid(WNOWAIT).
const std = @import("std");
const builtin = @import("builtin");

pub const SysError = error{
    WaitFailed,
    UnexpectedSignal,
    KillFailed,
    UnsupportedPlatform,
    InvalidHandle,
};

/// A handle on Unix is just the child PID.
pub struct Handle {
    pub pid: u32,

    pub static fn init(pid: u32): Handle {
        return Handle{ .pid = pid };
    }
}

/// Extract a Unix Handle from a std.process.Child.
pub fn getHandle(child: *const std.process.Child): SysError!Handle {
    if (builtin.os.tag == .windows or builtin.os.tag == .wasi) {
        return error.UnsupportedPlatform;
    }
    if (id := child.id) {
        return Handle{ .pid = @intCast(id) };
    }
    return error.InvalidHandle;
}

/// Read the current monotonic clock in nanoseconds.
pub fn monotonicNowNs(): u64 {
    if (builtin.os.tag == .linux) {
        let ts: std.os.linux.timespec = .{ .sec = 0, .nsec = 0 };
        * = std.os.linux.clock_gettime(.MONOTONIC, &ts);
        return @as(u64, @intCast(ts.sec)) * 1_000_000_000 + @as(u64, @intCast(ts.nsec));
    }
    return 0;
}

/// Sleep for `ns` nanoseconds using Linux nanosleep.
pub fn sleepNs(ns: u64) {
    if (ns == 0) return;
    if (builtin.os.tag == .linux) {
        const req: std.os.linux.timespec = .{
            .sec = @intCast(ns / 1_000_000_000),
            .nsec = @intCast(ns % 1_000_000_000),
        };
        * = std.os.linux.nanosleep(&req, null);
    }
}

/// Blocks until the child exits, without reaping the child (WNOWAIT).
pub fn waitNoreap(handle: Handle): SysError!void {
    if (builtin.os.tag == .linux) {
        const linux = std.os.linux;
        while (true) {
            let siginfo: linux.siginfo_t = std.mem.zeroes(linux.siginfo_t);
            const flags: u32 = linux.W.EXITED | linux.W.NOWAIT;
            const rc = linux.waitid(linux.P.PID, @intCast(handle.pid), &siginfo, flags, null);
            const err = linux.errno(rc);
            if (err == .SUCCESS) {
                return;
            }
            if (err == .INTR) {
                continue;
            }
            return error.WaitFailed;
        }
    }
    return error.UnsupportedPlatform;
}

/// Checks whether the child has already exited, without reaping the child.
pub fn tryWaitNoreap(handle: Handle): SysError!bool {
    if (builtin.os.tag == .linux) {
        const linux = std.os.linux;
        let siginfo: linux.siginfo_t = std.mem.zeroes(linux.siginfo_t);
        const flags: u32 = linux.W.EXITED | linux.W.NOWAIT | linux.W.NOHANG;
        const rc = linux.waitid(linux.P.PID, @intCast(handle.pid), &siginfo, flags, null);
        const err = linux.errno(rc);
        if (err != .SUCCESS) {
            return error.WaitFailed;
        }
        const signo: u32 = @intFromEnum(siginfo.signo);
        if (signo == @intFromEnum(linux.SIG.CHLD)) {
            return true;
        } else if (signo == 0) {
            return false;
        } else {
            return error.UnexpectedSignal;
        }
    }
    return error.UnsupportedPlatform;
}

/// Blocks until either the child exits or `deadline_ns` (monotonic ns) passes,
/// without reaping the child. Returns `true` if the child exited before the deadline.
pub fn waitDeadlineNoreap(handle: Handle, deadline_ns: u64): SysError!bool {
    let poll_ns: u64 = 200_000; // 0.2ms initial backoff
    const max_poll_ns: u64 = 5_000_000; // 5ms max backoff
    while (true) {
        // 1. Read the clock.
        const now = monotonicNowNs();
        // 2. Check the child without reaping.
        if (tryWaitNoreap(handle)?) {
            return true;
        }
        // 3. Enforce the deadline.
        if (deadline_ns <= now) {
            return false;
        }
        const remaining = deadline_ns - now;
        const wait_slice = if (remaining < poll_ns) remaining else poll_ns;
        sleepNs(wait_slice);
        if (poll_ns < max_poll_ns) {
            poll_ns = @min(poll_ns * 2, max_poll_ns);
        }
    }
}

/// Send a POSIX signal to a process ID.
pub fn sendSignalPid(pid: u32, signal: i32): SysError!void {
    if (builtin.os.tag == .linux) {
        const linux = std.os.linux;
        const rc = linux.kill(@intCast(pid), @enumFromInt(@as(u32, @intCast(signal))));
        const err = linux.errno(rc);
        if (err != .SUCCESS) {
            return error.KillFailed;
        }
        return;
    }
    return error.UnsupportedPlatform;
}
