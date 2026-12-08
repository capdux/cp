// packages/shared-child/src/sys/windows.cp
// Windows non-reaping process wait helpers mirroring Win32 WaitForSingleObject semantics.
const std = @import("std");
const builtin = @import("builtin");

pub const WAIT_OBJECT_0: u32 = 0x00000000;
pub const WAIT_TIMEOUT: u32 = 0x00000102;
pub const INFINITE: u32 = 0xFFFFFFFF;

/// Maximum non-infinite timeout in milliseconds (`u32::MAX - 1`, ~49.7 days).
pub const MAX_DWMILLISECONDS: u32 = 0xFFFFFFFE;

pub const WinSysError = error{
    WaitFailed,
    UnsupportedPlatform,
    InvalidHandle,
};

/// On Windows a handle wraps the raw OS process handle.
pub struct Handle {
    pub raw: usize,

    pub static fn init(raw: usize): Handle {
        return Handle{ .raw = raw };
    }
}

/// Compute the rounded-up millisecond timeout and capped Win32 dwMilliseconds value
/// for a remaining nanosecond duration.
pub struct TimeoutChunk {
    pub total_ms: u128,
    pub capped_ms: u32,
    pub needs_more_loops: bool,
}

pub fn computeTimeoutChunk(remaining_ns: u64): TimeoutChunk {
    const total_ms: u128 = (@as(u128, remaining_ns) + 999_999) / 1_000_000;
    const max_ms: u128 = @as(u128, MAX_DWMILLISECONDS);
    const capped_ms: u32 = if (total_ms > max_ms) MAX_DWMILLISECONDS else @intCast(total_ms);
    return TimeoutChunk{
        .total_ms = total_ms,
        .capped_ms = capped_ms,
        .needs_more_loops = (@as(u128, capped_ms) < total_ms),
    };
}

/// Extract a Windows Handle from a std.process.Child.
pub fn getHandle(child: *const std.process.Child): WinSysError!Handle {
    if (builtin.os.tag != .windows) {
        return error.UnsupportedPlatform;
    }
    if (id := child.id) {
        return Handle{ .raw = unsafe { @intFromPtr(id) } };
    }
    return error.InvalidHandle;
}

/// Wait indefinitely on a Windows process handle without closing it.
pub fn waitNoreap(handle: Handle): WinSysError!void {
    if (builtin.os.tag != .windows) {
        * = handle;
        return error.UnsupportedPlatform;
    }
    const raw_ptr: std.os.windows.HANDLE = unsafe { @ptrFromInt(handle.raw) };
    std.os.windows.WaitForSingleObject(raw_ptr, INFINITE) catch return error.WaitFailed;
}

/// Poll a Windows process handle with 0ms timeout.
pub fn tryWaitNoreap(handle: Handle): WinSysError!bool {
    if (builtin.os.tag != .windows) {
        * = handle;
        return error.UnsupportedPlatform;
    }
    const raw_ptr: std.os.windows.HANDLE = unsafe { @ptrFromInt(handle.raw) };
    std.os.windows.WaitForSingleObject(raw_ptr, 0) catch |e| {
        if (e == error.WaitTimeOut) return false;
        return error.WaitFailed;
    };
    return true;
}

/// Wait on a Windows process handle until `deadline_ns` passes, looping if duration
/// exceeds `MAX_DWMILLISECONDS` (~49.7 days).
pub fn waitDeadlineNoreap(handle: Handle, deadline_ns: u64, now_ns_fn: fn (): u64): WinSysError!bool {
    if (builtin.os.tag != .windows) {
        * = handle;
        * = deadline_ns;
        * = now_ns_fn;
        return error.UnsupportedPlatform;
    }
    const raw_ptr: std.os.windows.HANDLE = unsafe { @ptrFromInt(handle.raw) };
    while (true) {
        const now = now_ns_fn();
        const remaining: u64 = if (deadline_ns > now) deadline_ns - now else 0;
        const chunk = computeTimeoutChunk(remaining);
        std.os.windows.WaitForSingleObject(raw_ptr, chunk.capped_ms) catch |e| {
            if (e == error.WaitTimeOut) {
                if (chunk.needs_more_loops) {
                    continue;
                }
                return false;
            }
            return error.WaitFailed;
        };
        return true;
    }
}
