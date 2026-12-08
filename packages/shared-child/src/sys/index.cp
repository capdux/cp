// packages/shared-child/src/sys/index.cp
// Platform dispatch for non-reaping child process waits.
const builtin = @import("builtin");
const std = @import("std");
import unix_sys from "./unix.cp";
import win_sys from "./windows.cp";

pub const is_windows: bool = (builtin.os.tag == .windows);

pub const Handle = if (is_windows) win_sys.Handle else unix_sys.Handle;

pub fn getHandle(child: *const std.process.Child): !Handle {
    if (is_windows) {
        return win_sys.getHandle(child);
    }
    return unix_sys.getHandle(child);
}

pub fn waitNoreap(handle: Handle): !void {
    if (is_windows) {
        return win_sys.waitNoreap(handle);
    }
    return unix_sys.waitNoreap(handle);
}

pub fn tryWaitNoreap(handle: Handle): !bool {
    if (is_windows) {
        return win_sys.tryWaitNoreap(handle);
    }
    return unix_sys.tryWaitNoreap(handle);
}

pub fn waitDeadlineNoreap(handle: Handle, deadline_ns: u64): !bool {
    if (is_windows) {
        return win_sys.waitDeadlineNoreap(handle, deadline_ns, unix_sys.monotonicNowNs);
    }
    return unix_sys.waitDeadlineNoreap(handle, deadline_ns);
}

pub fn monotonicNowNs(): u64 {
    return unix_sys.monotonicNowNs();
}

pub fn sendSignalPid(pid: u32, signal: i32): !void {
    return unix_sys.sendSignalPid(pid, signal);
}

export { computeTimeoutChunk, TimeoutChunk, MAX_DWMILLISECONDS, WAIT_OBJECT_0, WAIT_TIMEOUT, INFINITE } from "./windows.cp";
