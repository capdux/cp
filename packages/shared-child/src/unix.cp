// packages/shared-child/src/unix.cp
// Unix-only extensions for sending POSIX signals to a SharedChild.
const std = @import("std");
import sys from "./sys/index.cp";

/// Standard POSIX signal numbers.
pub const SIGHUP: i32 = 1;
pub const SIGINT: i32 = 2;
pub const SIGQUIT: i32 = 3;
pub const SIGABRT: i32 = 6;
pub const SIGKILL: i32 = 9;
pub const SIGUSR1: i32 = 10;
pub const SIGUSR2: i32 = 12;
pub const SIGPIPE: i32 = 13;
pub const SIGALRM: i32 = 14;
pub const SIGTERM: i32 = 15;
pub const SIGCONT: i32 = 18;
pub const SIGSTOP: i32 = 19;

/// Send a POSIX signal directly to a process ID.
/// Equivalent to `SharedChildExt::send_signal` when called under the child lock.
pub fn sendSignalRaw(pid: u32, signal: i32): !void {
    return sys.sendSignalPid(pid, signal);
}
