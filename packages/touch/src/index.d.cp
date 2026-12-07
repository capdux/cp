// Type definitions for CP

import { FD, Stat, O_RDWR, O_CREAT, openMaybe, close, stat, fstat } from "cap:sys";
import { isDirectory } from "cap:fs";
export class TouchOptions {
    force: bool,
    nocreate: bool,
    time: i64?,
    atime: bool,
    mtime: bool,
    atime_ms: i64?,
    mtime_ms: i64?,
    ref: (&[]u8)?,
    close_after: bool,
}

export class ResolvedTouchOptions {
    path: (&[]u8)?,
    fd: FD?,
    atime_ms: i64?,
    mtime_ms: i64?,
    ref: (&[]u8)?,
    nocreate: bool,
    force: bool,
    close_after: bool,
    oflags: i32,
}

export class CliParseResult {
    options: TouchOptions,
    files: std.ArrayList([]const u8),
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn currentTimeMs(): i64;
export fn msToTimespec(ms: i64): std.os.linux.timespec;
export fn statAtimeMs(st: Stat): i64;
export fn statMtimeMs(st: Stat): i64;
export fn validOpts(options: TouchOptions, path: (&[]u8)?, fd: FD?): ResolvedTouchOptions;
export fn applyUtimesFd(fd: FD, atime_ms: i64, mtime_ms: i64): void ! TouchError;
export fn applyUtimesPath(path: &[]u8, atime_ms: i64, mtime_ms: i64): void ! TouchError;
export fn runTouch(resolved: ResolvedTouchOptions): void ! TouchError;
export fn touch(path: &[]u8, options: TouchOptions): void ! TouchError;
export fn touchSync(path: &[]u8, options: TouchOptions): void ! TouchError;
export fn ftouch(fd: FD, options: TouchOptions): void ! TouchError;
export fn ftouchSync(fd: FD, options: TouchOptions): void ! TouchError;
export fn parseTwoDigits(s: &[]u8, idx: usize): i64 ! TouchError;
export fn isLeapYear(y: i64): bool;
export fn daysFromCivil(year: i64, month: i64, day: i64): i64;
export fn parseTimeSpec(spec: &[]u8): i64 ! TouchError;
export fn parseCliArgs(allocator: std.mem.Allocator, args: &[]&[]u8): CliParseResult ! TouchError;
