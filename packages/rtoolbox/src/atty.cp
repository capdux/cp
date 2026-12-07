// packages/rtoolbox/src/atty.cp — TTY stream detection (ported from rtoolbox::atty)
const std = @import("std");
const builtin = @import("builtin");

/// Possible standard stream sources.
pub enum Stream {
    Stdout,
    Stderr,
    Stdin,
}

/// Returns the POSIX file descriptor for the given stream.
pub fn streamFd(stream: Stream): c_int {
    return switch (stream) {
        .Stdin => 0,
        .Stdout => 1,
        .Stderr => 2,
    };
}

/// Returns true if the given Windows/MSYS pipe name indicates an MSYS or Cygwin pseudo-terminal.
/// Checks that the name contains either "msys-" or "cygwin-" AND "-pty".
pub fn isMsysPtyName(name: []const u8): bool {
    const is_msys = std.mem.indexOf(u8, name, "msys-") != null || std.mem.indexOf(u8, name, "cygwin-") != null;
    const is_pty = std.mem.indexOf(u8, name, "-pty") != null;
    return is_msys && is_pty;
}

/// Returns true if the given stream is attached to a TTY.
pub fn is(stream: Stream): bool {
    if (builtin.os.tag == .wasi || builtin.cpu.arch == .wasm32 || builtin.cpu.arch == .wasm64) {
        return false;
    }
    const fd = streamFd(stream);
    return std.c.isatty(fd) != 0;
}

/// Returns true if the given stream is NOT attached to a TTY.
pub fn isnt(stream: Stream): bool {
    return !is(stream);
}

/// Returns true if any of the given streams is attached to a TTY.
pub fn isAny(streams: []const Stream): bool {
    for (s of streams) {
        if (is(s)) return true;
    }
    return false;
}
