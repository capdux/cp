// Source: npm/touch@3.1.1 (https://github.com/isaacs/node-touch, ISC) | Upstream LOC: 336 -> CP LOC: 398 (118.5%)
const std = @import("std");
import {
    FD,
    Stat,
    O_RDWR,
    O_CREAT,
    openMaybe,
    close,
    stat,
    fstat,
} from "cap:sys";
import { exists, isDirectory } from "cap:fs";

pub const TouchError = error{
    OpenFailed,
    StatFailed,
    UtimesFailed,
    PathTooLong,
    InvalidTimeSpec,
    IllegalOption,
    MissingArgument,
    NoFilesSpecified,
    OutOfMemory,
};

pub struct TouchOptions {
    force: bool = false,
    nocreate: bool = false,
    time: i64? = null,
    atime: bool = false,
    mtime: bool = false,
    atime_ms: i64? = null,
    mtime_ms: i64? = null,
    ref: ([]const u8)? = null,
    close_after: bool = false,
}

pub struct ResolvedTouchOptions {
    path: ([]const u8)?,
    fd: FD?,
    atime_ms: i64?,
    mtime_ms: i64?,
    ref: ([]const u8)?,
    nocreate: bool,
    force: bool,
    close_after: bool,
    oflags: i32,
}

pub struct CliParseResult {
    options: TouchOptions,
    files: std.ArrayList([]const u8),

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.files.deinit(allocator);
    }
}

fn currentTimeMs(): i64 {
    let ts: std.os.linux.timespec = .{ .sec = 0, .nsec = 0 };
    * = std.os.linux.clock_gettime(std.os.linux.CLOCK.REALTIME, &ts);
    return (ts.sec as i64) * 1000 + @divTrunc(ts.nsec as i64, 1_000_000);
}

fn msToTimespec(ms: i64): std.os.linux.timespec {
    const sec = @divFloor(ms, 1000);
    const rem_ms = ms - sec * 1000;
    return .{
        .sec = sec as isize,
        .nsec = (rem_ms * 1_000_000) as isize,
    };
}

fn statAtimeMs(st: Stat): i64 {
    return st.atime * 1000 + @divTrunc(st.atime_ns, 1_000_000);
}

fn statMtimeMs(st: Stat): i64 {
    return st.mtime * 1000 + @divTrunc(st.mtime_ns, 1_000_000);
}

pub fn validOpts(options: TouchOptions, path: ([]const u8)?, fd: FD?): ResolvedTouchOptions {
    const now_ms = options.time ?? currentTimeMs();
    let res_atime: i64? = options.atime_ms;
    let res_mtime: i64? = options.mtime_ms;

    const no_explicit = !options.atime && !options.mtime && res_atime == null && res_mtime == null;
    if (no_explicit) {
        res_atime = now_ms;
        res_mtime = now_ms;
    } else {
        if (options.atime && res_atime == null) {
            res_atime = now_ms;
        }
        if (options.mtime && res_mtime == null) {
            res_mtime = now_ms;
        }
    }

    let oflags: i32 = 0;
    if (!options.force) {
        oflags = oflags | O_RDWR;
    }
    if (!options.nocreate) {
        oflags = oflags | O_CREAT;
    }

    return ResolvedTouchOptions{
        path: path,
        fd: fd,
        atime_ms: res_atime,
        mtime_ms: res_mtime,
        ref: options.ref,
        nocreate: options.nocreate,
        force: options.force,
        close_after: if (fd == null) true else options.close_after,
        oflags: oflags,
    };
}

fn applyUtimesFd(fd: FD, atime_ms: i64, mtime_ms: i64): TouchError!void {
    const times: [2]std.os.linux.timespec = [
        msToTimespec(atime_ms),
        msToTimespec(mtime_ms),
    ];
    const rc = std.os.linux.utimensat(fd.raw, null, &times, 0);
    if ((rc as isize) < 0) return err.UtimesFailed;
}

fn applyUtimesPath(path: []const u8, atime_ms: i64, mtime_ms: i64): TouchError!void {
    if (path.len >= 4096) return err.PathTooLong;
    let buf: [4097]u8 = undefined;
    @memcpy(buf[0..path.len], path);
    buf[path.len] = 0;
    const z_ptr: [*:0]const u8 = unsafe { @ptrCast(&buf) };
    const times: [2]std.os.linux.timespec = [
        msToTimespec(atime_ms),
        msToTimespec(mtime_ms),
    ];
    const rc = std.os.linux.utimensat(std.os.linux.AT.FDCWD, z_ptr, &times, 0);
    if ((rc as isize) < 0) return err.UtimesFailed;
}

fn runTouch(resolved: ResolvedTouchOptions): TouchError!void {
    let active_fd: FD? = resolved.fd;
    let should_close = resolved.close_after;
    defer {
        if (should_close) {
            if (fd := active_fd) {
                close(fd);
            }
        }
    }

    if (active_fd == null) {
        const p = resolved.path ?? return err.OpenFailed;
        if (exists(p) && isDirectory(p)) {
            active_fd = null;
            should_close = false;
        } else {
            const opened = openMaybe(p, resolved.oflags, 0o666);
            if (opened.isOk()) {
                active_fd = opened.unwrap() catch return TouchError.OpenFailed;
                should_close = true;
            } else {
                const sys_err = opened.err.?;
                // ENOENT == 2 on Linux
                if (sys_err.errno == 2 && resolved.nocreate) {
                    return;
                }
                // EISDIR == 21 on Linux
                if (sys_err.errno == 21) {
                    active_fd = null;
                    should_close = false;
                } else {
                    return err.OpenFailed;
                }
            }
        }
    }

    let atime_ms: i64? = resolved.atime_ms;
    let mtime_ms: i64? = resolved.mtime_ms;

    if (ref_path := resolved.ref) {
        const ref_st = stat(ref_path) catch return err.StatFailed;
        if (atime_ms != null) {
            atime_ms = statAtimeMs(ref_st);
        }
        if (mtime_ms != null) {
            mtime_ms = statMtimeMs(ref_st);
        }
    }

    if (atime_ms == null || mtime_ms == null) {
        const target_st = if (fd := active_fd)
            (fstat(fd) catch return err.StatFailed)
        else
            (stat(resolved.path ?? return err.StatFailed) catch return err.StatFailed);

        if (atime_ms == null) {
            atime_ms = statAtimeMs(target_st);
        }
        if (mtime_ms == null) {
            mtime_ms = statMtimeMs(target_st);
        }
    }

    const final_atime = atime_ms ?? currentTimeMs();
    const final_mtime = mtime_ms ?? currentTimeMs();

    if (fd := active_fd) {
        applyUtimesFd(fd, final_atime, final_mtime)?;
    } else {
        const p = resolved.path ?? return err.UtimesFailed;
        applyUtimesPath(p, final_atime, final_mtime)?;
    }
}

pub fn touch(path: []const u8, options: TouchOptions): TouchError!void {
    return runTouch(validOpts(options, path, null));
}

pub fn touchSync(path: []const u8, options: TouchOptions): TouchError!void {
    return touch(path, options);
}

pub fn ftouch(fd: FD, options: TouchOptions): TouchError!void {
    return runTouch(validOpts(options, null, fd));
}

pub fn ftouchSync(fd: FD, options: TouchOptions): TouchError!void {
    return ftouch(fd, options);
}

fn parseTwoDigits(s: []const u8, idx: usize): TouchError!i64 {
    if (idx + 2 > s.len) return err.InvalidTimeSpec;
    const d0 = s[idx];
    const d1 = s[idx + 1];
    if (d0 < '0' || d0 > '9' || d1 < '0' || d1 > '9') return err.InvalidTimeSpec;
    return ((d0 - '0') as i64) * 10 + ((d1 - '0') as i64);
}

fn isLeapYear(y: i64): bool {
    return (@mod(y, 4) == 0 && @mod(y, 100) != 0) || (@mod(y, 400) == 0);
}

fn daysFromCivil(year: i64, month: i64, day: i64): i64 {
    const y = if (month <= 2) year - 1 else year;
    const era = @divFloor(y, 400);
    const yoe = y - era * 400;
    const mp = month + (if (month > 2) -3 as i64 else 9 as i64);
    const doy = @divFloor(153 * mp + 2, 5) + day - 1;
    const doe = yoe * 365 + @divFloor(yoe, 4) - @divFloor(yoe, 100) + doy;
    return era * 146097 + doe - 719468;
}

/// Parses POSIX touch -t [[CC]YY]MMDDhhmm[.SS] into UTC epoch milliseconds.
pub fn parseTimeSpec(spec: []const u8): TouchError!i64 {
    let main_part = spec;
    let sec: i64 = 0;

    if (dot_idx := std.mem.indexOfScalar(u8, spec, '.')) {
        if (dot_idx + 3 != spec.len) return err.InvalidTimeSpec;
        sec = parseTwoDigits(spec, dot_idx + 1)?;
        main_part = spec[0..dot_idx];
    }

    let year: i64 = 1970;
    let pos: usize = 0;

    if (main_part.len == 12) {
        const cc = parseTwoDigits(main_part, 0)?;
        const yy = parseTwoDigits(main_part, 2)?;
        year = cc * 100 + yy;
        pos = 4;
    } else if (main_part.len == 10) {
        const yy = parseTwoDigits(main_part, 0)?;
        year = if (yy <= 68) 2000 + yy else 1900 + yy;
        pos = 2;
    } else if (main_part.len == 8) {
        const now_days = @divFloor(currentTimeMs(), 86_400_000);
        year = 1970 + @divFloor(now_days, 365);
        pos = 0;
    } else {
        return err.InvalidTimeSpec;
    }

    const month = parseTwoDigits(main_part, pos)?;
    const day = parseTwoDigits(main_part, pos + 2)?;
    const hour = parseTwoDigits(main_part, pos + 4)?;
    const minute = parseTwoDigits(main_part, pos + 6)?;

    if (month < 1 || month > 12 || day < 1 || day > 31) return err.InvalidTimeSpec;
    if (hour > 23 || minute > 59 || sec > 60) return err.InvalidTimeSpec;
    if (month == 2 && day > (if (isLeapYear(year)) 29 as i64 else 28 as i64)) {
        return err.InvalidTimeSpec;
    }

    const days = daysFromCivil(year, month, day);
    const total_sec = days * 86400 + hour * 3600 + minute * 60 + sec;
    return total_sec * 1000;
}

/// Parses POSIX touch(1) CLI arguments matching upstream bin/nodetouch.js.
pub fn parseCliArgs(allocator: std.mem.Allocator, args: []const []const u8): TouchError!CliParseResult {
    let options = TouchOptions{};
    let files: std.ArrayList([]const u8) = .empty;
    errdefer files.deinit(allocator);

    let i: usize = 0;
    while (i < args.len) {
        const arg = args[i];
        if (arg.len == 0 || arg[0] != '-' || arg.len == 1) {
            files.append(allocator, arg) catch return err.OutOfMemory;
            i += 1;
            continue;
        }
        if (arg.len >= 2 && arg[1] == '-') {
            const body = arg[2..arg.len];
            let key = body;
            let val: ([]const u8)? = null;
            if (eq := std.mem.indexOfScalar(u8, body, '=')) {
                key = body[0..eq];
                val = body[eq + 1..body.len];
            }
            if (std.mem.eql(u8, key, "atime")) {
                options.atime = true;
            } else if (std.mem.eql(u8, key, "mtime")) {
                options.mtime = true;
            } else if (std.mem.eql(u8, key, "nocreate")) {
                options.nocreate = true;
            } else if (std.mem.eql(u8, key, "force")) {
                options.force = true;
            } else if (std.mem.eql(u8, key, "ref")) {
                if (v := val) {
                    options.ref = v;
                } else {
                    i += 1;
                    if (i >= args.len) return err.MissingArgument;
                    options.ref = args[i];
                }
            } else if (std.mem.eql(u8, key, "time")) {
                let ts_str: []const u8 = "";
                if (v := val) {
                    ts_str = v;
                } else {
                    i += 1;
                    if (i >= args.len) return err.MissingArgument;
                    ts_str = args[i];
                }
                options.time = parseTimeSpec(ts_str)?;
            } else {
                return err.IllegalOption;
            }
            i += 1;
            continue;
        }

        let f: usize = 1;
        while (f < arg.len) {
            const fc = arg[f];
            if (fc == 'a') {
                options.atime = true;
            } else if (fc == 'm') {
                options.mtime = true;
            } else if (fc == 'c') {
                options.nocreate = true;
            } else if (fc == 'f') {
                options.force = true;
            } else if (fc == 'r' || fc == 't') {
                let v: []const u8 = "";
                if (f + 1 < arg.len) {
                    const rest = arg[f + 1..arg.len];
                    v = if (rest[0] == '=') rest[1..rest.len] else rest;
                } else {
                    i += 1;
                    if (i >= args.len) return err.MissingArgument;
                    v = args[i];
                }
                if (fc == 'r') {
                    options.ref = v;
                } else {
                    options.time = parseTimeSpec(v)?;
                }
                break;
            } else {
                return err.IllegalOption;
            }
            f += 1;
        }
        i += 1;
    }

    if (files.items.len == 0) return err.NoFilesSpecified;
    return CliParseResult{ options: options, files: files };
}
