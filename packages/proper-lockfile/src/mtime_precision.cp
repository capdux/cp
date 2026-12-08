// mtime precision probing and POSIX filesystem helpers for proper-lockfile
const std = @import("std");

pub enum MtimePrecision {
    unknown,
    seconds,
    milliseconds,
}

pub struct ProbeResult {
    pub mtime_ms: i64,
    pub precision: MtimePrecision,
}

pub fn nowMs(): i64 {
    const Timespec = std.os.linux.timespec;
    let ts = Timespec{ .sec = 0, .nsec = 0 };
    * = std.os.linux.clock_gettime(.REALTIME, &ts);
    return @as(i64, @intCast(ts.sec)) * 1000 + @divTrunc(@as(i64, @intCast(ts.nsec)), 1_000_000);
}

pub fn sleepMs(ms: u64) {
    if (ms == 0) return;
    const Timespec = std.os.linux.timespec;
    const req = Timespec{
        .sec = @intCast(ms / 1000),
        .nsec = @intCast((ms % 1000) * 1_000_000),
    };
    * = std.os.linux.nanosleep(&req, null);
}

pub fn getMtimeMs(precision: MtimePrecision, current_ms: i64): i64 {
    if (precision == MtimePrecision.seconds) {
        const secs = @divFloor(current_ms + 999, 1000);
        return secs * 1000;
    }
    return current_ms;
}

pub fn getMtimeNs(precision: MtimePrecision, current_ms: i64): i128 {
    return @as(i128, getMtimeMs(precision, current_ms)) * 1_000_000;
}

pub fn makePathZ(buf: *[4096]u8, path: []const u8): ![*:0]const u8 {
    if (path.len >= 4096) {
        return error.InvalidPath;
    }
    @memcpy(buf[0..path.len], path);
    buf[path.len] = 0;
    unsafe {
        return @ptrCast(buf);
    }
}

pub fn statMtimeMsOpt(path: []const u8): !i64? {
    let pbuf: [4096]u8 = undefined;
    const path_z = try makePathZ(&pbuf, path);
    let stx: std.os.linux.Statx = undefined;
    const mask = std.os.linux.STATX{ .MTIME = true };
    const rc = std.os.linux.statx(std.os.linux.AT.FDCWD, path_z, 0, mask, &stx);
    const e = std.os.linux.errno(rc);
    if (e == .NOENT) return null;
    if (e == .ACCES or e == .PERM) return error.AccessDenied;
    if (e != .SUCCESS) return error.IoError;
    return @as(i64, @intCast(stx.mtime.sec)) * 1000 + @divTrunc(@as(i64, @intCast(stx.mtime.nsec)), 1_000_000);
}

pub fn statMtimeMs(path: []const u8): !i64 {
    const opt = try statMtimeMsOpt(path);
    return opt orelse return error.FileNotFound;
}

pub fn setPathUtimesMsOpt(path: []const u8, mtime_ms: i64): !bool {
    const ns: i128 = @as(i128, mtime_ms) * 1_000_000;
    const sec: isize = @intCast(@divFloor(ns, 1_000_000_000));
    const nsec: isize = @intCast(@mod(ns, 1_000_000_000));
    const Timespec = std.os.linux.timespec;
    const t = Timespec{ .sec = sec, .nsec = nsec };
    const ts: [2]Timespec = [t, t];
    let pbuf: [4096]u8 = undefined;
    const path_z = try makePathZ(&pbuf, path);
    const rc = std.os.linux.utimensat(std.os.linux.AT.FDCWD, path_z, &ts, 0);
    const e = std.os.linux.errno(rc);
    if (e == .SUCCESS) return true;
    if (e == .NOENT) return false;
    if (e == .ACCES or e == .PERM) return error.AccessDenied;
    return error.IoError;
}

pub fn setPathUtimesMs(path: []const u8, mtime_ms: i64): !void {
    const ok = try setPathUtimesMsOpt(path, mtime_ms);
    if (!ok) return error.FileNotFound;
}

pub fn probeMtimePrecision(path: []const u8, cached: MtimePrecision): !ProbeResult {
    if (cached != MtimePrecision.unknown) {
        const mtime_ms = try statMtimeMs(path);
        return ProbeResult{
            .mtime_ms = mtime_ms,
            .precision = cached,
        };
    }

    // Ceiling Date.now() to seconds + 5ms so that it is "not on the second"
    const now = nowMs();
    const probe_ms = (@divFloor(now + 999, 1000) * 1000) + 5;
    try setPathUtimesMs(path, probe_ms);

    const actual_ms = try statMtimeMs(path);
    const detected = if (@mod(actual_ms, 1000) == 0)
        MtimePrecision.seconds
    else
        MtimePrecision.milliseconds;

    return ProbeResult{
        .mtime_ms = actual_ms,
        .precision = detected,
    };
}
