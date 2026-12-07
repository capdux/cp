// Cross-platform file and symlink timestamp setter built on cap:sys
const std = @import("std");
import {
    FD,
    AT_FDCWD,
    AT_SYMLINK_NOFOLLOW,
    linuxSyscallErrno,
    errnoToError,
} from "cap:sys";
import {
    SystemTime,
    SystemTimeSpec,
    FileTime,
    NANOS_PER_SEC,
    WINDOWS_EPOCH_DIFF_SECS,
} from "./system_time_spec";

/// Linux `UTIME_NOW` special `tv_nsec` sentinel for `utimensat` / `futimens`.
pub const UTIME_NOW: i64 = (1 << 30) - 1;

/// Linux `UTIME_OMIT` special `tv_nsec` sentinel for `utimensat` / `futimens`.
pub const UTIME_OMIT: i64 = (1 << 30) - 2;

/// POSIX timespec pair representing last access and last modification times.
pub struct Timestamps {
    last_access: std.os.linux.timespec,
    last_modification: std.os.linux.timespec,
}

/// Error set for timestamp conversion and syscall operations.
pub const SetTimesError = error {
    InvalidTimestamp,
    TimeBeforeEpoch,
    NotSupported,
    NameTooLong,
};

/// Convert an optional `SystemTimeSpec` into a POSIX `timespec` for `utimensat`/`futimens`.
pub fn toTimespec(ft: SystemTimeSpec?): !std.os.linux.timespec {
    if (ft == null) {
        return .{ .sec = 0, .nsec = @intCast(UTIME_OMIT) };
    }
    const spec = ft.?;
    return switch (spec) {
        .SymbolicNow => .{ .sec = 0, .nsec = @intCast(UTIME_NOW) },
        .Absolute => |t| {
            const nsec: i64 = @intCast(t.subsecNanos());
            if (nsec >= @as(i64, NANOS_PER_SEC) || nsec == UTIME_OMIT || nsec == UTIME_NOW) {
                return error.InvalidTimestamp;
            }
            return .{ .sec = @intCast(t.asSecs()), .nsec = @intCast(nsec) };
        },
    };
}

/// Convert a `SystemTime` into a Windows `FileTime` (100-ns intervals since 1601-01-01).
pub fn toFiletime(ft: SystemTime): !FileTime {
    const adjusted_secs = ft.asSecs() + WINDOWS_EPOCH_DIFF_SECS;
    if (adjusted_secs < 0) {
        return error.TimeBeforeEpoch;
    }
    const secs_u64: u64 = @intCast(adjusted_secs);
    const intervals = secs_u64 * 10_000_000 + @as(u64, ft.subsecNanos() / 100);
    // On Windows, a zero time is silently ignored, so issue an error instead.
    if (intervals == 0) {
        return error.NotSupported;
    }
    return FileTime.fromIntervals(intervals);
}

/// Convert a Windows `FileTime` back into a `SystemTime`.
pub fn fromFiletime(ft: FileTime): SystemTime {
    const intervals = ft.toIntervals();
    const secs_since_1601: i64 = @intCast(intervals / 10_000_000);
    const rem_100ns: u32 = @intCast(intervals % 10_000_000);
    return SystemTime.fromSecsNanos(secs_since_1601 - WINDOWS_EPOCH_DIFF_SECS, rem_100ns * 100);
}

/// Build a `Timestamps` pair from optional `atime` and `mtime`.
pub fn buildTimestamps(atime: SystemTimeSpec?, mtime: SystemTimeSpec?): !Timestamps {
    return Timestamps {
        last_access: try toTimespec(atime),
        last_modification: try toTimespec(mtime),
    };
}

fn copyPathToCString(path: []const u8, buf: []u8): ![*:0]const u8 {
    if (path.len >= buf.len) {
        return error.NameTooLong;
    }
    @memcpy(buf[0..path.len], path);
    buf[path.len] = 0;
    return buf[0..path.len :0].ptr;
}

fn invokeUtimensat(dir_raw: i32, path_ptr: ([*:0]const u8)?, ts: *const [2]std.os.linux.timespec, flags: u32): !void {
    const rc = std.os.linux.utimensat(dir_raw, path_ptr, ts, flags);
    const err_code = linuxSyscallErrno(rc);
    if (err_code != 0) {
        return errnoToError(@intCast(err_code));
    }
}

/// Set the last access timestamp of a file or other filesystem object.
pub fn set_atime(path: []const u8, atime: SystemTimeSpec): !void {
    return set_times(path, atime, null);
}

/// CamelCase alias for `set_atime`.
pub fn setAtime(path: []const u8, atime: SystemTimeSpec): !void {
    return set_atime(path, atime);
}

/// Set the last modification timestamp of a file or other filesystem object.
pub fn set_mtime(path: []const u8, mtime: SystemTimeSpec): !void {
    return set_times(path, null, mtime);
}

/// CamelCase alias for `set_mtime`.
pub fn setMtime(path: []const u8, mtime: SystemTimeSpec): !void {
    return set_mtime(path, mtime);
}

/// Set the last access and last modification timestamps of a file or other
/// filesystem object (following symlinks).
pub fn set_times(path: []const u8, atime: SystemTimeSpec?, mtime: SystemTimeSpec?): !void {
    return set_times_at(FD.cwd(), path, atime, mtime, 0);
}

/// CamelCase alias for `set_times`.
pub fn setTimes(path: []const u8, atime: SystemTimeSpec?, mtime: SystemTimeSpec?): !void {
    return set_times(path, atime, mtime);
}

/// Like `set_times`, but never follows symlinks.
pub fn set_symlink_times(path: []const u8, atime: SystemTimeSpec?, mtime: SystemTimeSpec?): !void {
    return set_times_at(FD.cwd(), path, atime, mtime, AT_SYMLINK_NOFOLLOW);
}

/// CamelCase alias for `set_symlink_times`.
pub fn setSymlinkTimes(path: []const u8, atime: SystemTimeSpec?, mtime: SystemTimeSpec?): !void {
    return set_symlink_times(path, atime, mtime);
}

/// Set timestamps relative to a directory file descriptor with explicit `AT_*` flags.
pub fn set_times_at(
    dir_fd: FD,
    path: []const u8,
    atime: SystemTimeSpec?,
    mtime: SystemTimeSpec?,
    flags: u32,
): !void {
    let path_buf: [4096]u8 = undefined;
    const c_path = try copyPathToCString(path, &path_buf);
    const pair = try buildTimestamps(atime, mtime);
    const ts: [2]std.os.linux.timespec = .{ pair.last_access, pair.last_modification };
    const base_raw: i32 = if (dir_fd.isValid()) dir_fd.raw else AT_FDCWD;
    try invokeUtimensat(base_raw, c_path, &ts, flags);
}

/// Set the last access and last modification timestamps of an open file descriptor (`futimens`).
pub fn set_file_times(fd: FD, atime: SystemTimeSpec?, mtime: SystemTimeSpec?): !void {
    const pair = try buildTimestamps(atime, mtime);
    const ts: [2]std.os.linux.timespec = .{ pair.last_access, pair.last_modification };
    try invokeUtimensat(fd.raw, null, &ts, 0);
}

/// CamelCase alias for `set_file_times`.
pub fn setFileTimes(fd: FD, atime: SystemTimeSpec?, mtime: SystemTimeSpec?): !void {
    return set_file_times(fd, atime, mtime);
}

/// Handle wrapper providing the `SetTimes` extension interface for open `FD`s.
pub struct SetTimesHandle {
    fd: FD,

    pub static fn fromFd(fd: FD): SetTimesHandle {
        return SetTimesHandle { fd: fd };
    }

    /// Set the last access and last modification timestamps of this open file handle.
    pub fn set_times(atime: SystemTimeSpec?, mtime: SystemTimeSpec?): !void {
        return set_file_times(_.fd, atime, mtime);
    }

    /// CamelCase alias for `set_times`.
    pub fn setTimes(atime: SystemTimeSpec?, mtime: SystemTimeSpec?): !void {
        return set_file_times(_.fd, atime, mtime);
    }
}
