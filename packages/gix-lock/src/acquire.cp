// packages/gix-lock/src/acquire.cp — Lockfile acquisition, symlink resolution, and backoff retry

const std = @import("std");
import {
    FsErrorKind,
    SharedPermissions,
    Retries,
    dirCreateAll,
    emptyUpwardUntilBoundary,
    setSharedRepositoryPermissions,
    readLink,
    joinPath,
    parentPath,
} from "gix-fs";
import { DurationMs, Quadratic } from "gix-utils";

pub const DOT_LOCK_SUFFIX: string = ".lock";
pub const DEFAULT_LOCK_MODE: u32 = 0o666;
pub const MAX_SYMLINK_DEPTH: usize = 5;

pub err LockError {
    AlreadyLocked,
    PermissionDenied,
    NotFound,
    IoError,
    OutOfMemory,
    NotCreatedFromFile,
    AlreadyFinalized,
}

pub enum FailKind {
    Immediately,
    AfterDurationWithBackoff,
}

pub struct Fail {
    pub kind: FailKind = FailKind.Immediately;
    pub duration: DurationMs = DurationMs.fromMillis(0);

    pub static fn immediately(): Fail {
        return Fail { kind: FailKind.Immediately, duration: DurationMs.fromMillis(0) };
    }

    pub static fn afterDurationWithBackoff(duration: DurationMs): Fail {
        if (duration.asMillis() == 0) return Fail.immediately();
        return Fail { kind: FailKind.AfterDurationWithBackoff, duration: duration };
    }

    pub static fn fromDuration(duration: DurationMs): Fail {
        return Fail.afterDurationWithBackoff(duration);
    }

    pub fn isImmediate(): bool { return _.kind == FailKind.Immediately; }

    pub fn describe(alloc: std.mem.Allocator): ([]u8) ! LockError {
        if (_.kind == FailKind.Immediately) {
            return unsafe { alloc.dupe(u8, "immediately") } catch LockError.OutOfMemory;
        }
        const secs: f64 = @as(f64, @floatFromInt(_.duration.asMillis())) / 1000.0;
        return std.fmt.allocPrint(alloc, "after {d:.2}s", .{secs}) catch LockError.OutOfMemory;
    }
}

pub enum ContainingDirectory { Exists, CreateAllRaceProof }
pub enum AutoRemove { Tempfile, TempfileAndEmptyParentDirectoriesUntil }

pub type ResolveResourceFn = fn (std.mem.Allocator, string) []u8;

pub fn keepResource(alloc: std.mem.Allocator, path: string): []u8 {
    return unsafe { alloc.dupe(u8, path) } catch unsafe { alloc.alloc(u8, 0) } catch unreachable;
}

/// Resolve up to 5 consecutive symbolic links at `path`, returning the final target.
pub fn resolveSymlink(alloc: std.mem.Allocator, path: string): []u8 {
    let cur = unsafe { alloc.dupe(u8, path) } catch return unsafe { alloc.alloc(u8, 0) } catch unreachable;
    for (_i of 0..MAX_SYMLINK_DEPTH) {
        if (dest := readLink(alloc, cur)) {
            defer { unsafe { alloc.free(dest); } }
            let next_opt: ([]u8)? = null;
            if (dest.len > 0 and dest[0] == '/') {
                next_opt = unsafe { alloc.dupe(u8, dest) } catch null;
            } else {
                const parent_dir: string = parentPath(cur) orelse "";
                if (parent_dir.len == 0) {
                    next_opt = unsafe { alloc.dupe(u8, dest) } catch null;
                } else {
                    const joined = joinPath(alloc, parent_dir, dest);
                    next_opt = unsafe { alloc.dupe(u8, joined) } catch null;
                    unsafe { alloc.free(joined); }
                }
            }
            if (np := next_opt) {
                unsafe { alloc.free(cur); }
                cur = np;
            } else {
                break;
            }
        } else {
            break;
        }
    }
    return cur;
}

pub fn addLockSuffix(alloc: std.mem.Allocator, resource_path: string): ([]u8) ! LockError {
    const out = unsafe { alloc.alloc(u8, resource_path.len + DOT_LOCK_SUFFIX.len) } catch return LockError.OutOfMemory;
    @memcpy(out[0..resource_path.len], resource_path);
    @memcpy(out[resource_path.len..], DOT_LOCK_SUFFIX);
    return out;
}

pub struct AcquiredRaw {
    pub fd: std.posix.fd_t;
    pub lock_path: []u8;
    pub resource_path: []u8;
    pub boundary_dir: ([]u8)?;
    pub attempts: usize;
}

fn tryCreateExclusive(
    alloc: std.mem.Allocator,
    lock_path: string,
    open_rw: bool,
    boundary_dir: ([]const u8)?,
    shared_perms: SharedPermissions,
): std.posix.fd_t ! LockError {
    if (bdir := boundary_dir) {
        * = bdir;
        if (p := parentPath(lock_path)) {
            if (p.len > 0) {
                const dir_err = dirCreateAll(alloc, p, Retries.default(), shared_perms);
                if (dir_err != FsErrorKind.None and dir_err != FsErrorKind.AlreadyExists) {
                    if (dir_err == FsErrorKind.PermissionDenied) return LockError.PermissionDenied;
                    return LockError.IoError;
                }
            }
        }
    }

    const zlock = alloc.dupeSentinel(u8, lock_path, 0) catch return LockError.OutOfMemory;
    defer { unsafe { alloc.free(zlock); } }
    const flags: std.c.O = if (open_rw)
        .{ .ACCMODE = .RDWR, .CREAT = true, .EXCL = true }
    else
        .{ .ACCMODE = .WRONLY, .CREAT = true, .EXCL = true };

    const fd = std.c.open(zlock.ptr, flags, @as(std.c.mode_t, DEFAULT_LOCK_MODE));
    if (fd < 0) {
        const e = std.posix.errno(fd);
        if (e == .EXIST) return LockError.AlreadyLocked;
        if (e == .ACCES or e == .PERM) return LockError.PermissionDenied;
        if (e == .NOENT or e == .NOTDIR) return LockError.NotFound;
        return LockError.IoError;
    }

    const perm_err = setSharedRepositoryPermissions(alloc, lock_path, shared_perms);
    if (perm_err != FsErrorKind.None) {
        * = std.c.close(fd);
        * = std.c.unlink(zlock.ptr);
        return LockError.PermissionDenied;
    }

    if (!open_rw) {
        * = std.c.close(fd);
        return -1;
    }
    return fd;
}

pub fn acquireRaw(
    alloc: std.mem.Allocator,
    at_path: string,
    mode: Fail,
    boundary_directory: ([]const u8)?,
    shared_perms: SharedPermissions,
    resolve_fn: ResolveResourceFn?,
    open_rw: bool,
): AcquiredRaw ! LockError {
    let attempts: usize = 1;
    let backoff_iter = Quadratic.defaultWithRandom();
    let bounded = backoff_iter.untilNoRemaining(mode.duration);

    while (true) {
        let res_owned: []u8 = undefined;
        if (rf := resolve_fn) {
            res_owned = rf(alloc, at_path);
        } else {
            res_owned = unsafe { alloc.dupe(u8, at_path) } catch return LockError.OutOfMemory;
        }

        if (res_owned.len == 0 and at_path.len > 0) return LockError.OutOfMemory;

        const lock_owned = addLockSuffix(alloc, res_owned) catch (e) {
            unsafe { alloc.free(res_owned); }
            return e;
        };

        const fd = tryCreateExclusive(alloc, lock_owned, open_rw, boundary_directory, shared_perms) catch (e) {
            unsafe { alloc.free(lock_owned); }
            unsafe { alloc.free(res_owned); }
            if (e == LockError.AlreadyLocked and mode.kind == FailKind.AfterDurationWithBackoff) {
                if (wait := bounded.next()) {
                    attempts += 1;
                    const ns = wait.asNanos();
                    const req: std.c.timespec = .{
                        .sec = @intCast(ns / 1_000_000_000),
                        .nsec = @intCast(ns % 1_000_000_000),
                    };
                    * = std.c.nanosleep(&req, null);
                    continue;
                }
            }
            return e;
        };

        let b_copy: ([]u8)? = null;
        if (b := boundary_directory) {
            b_copy = unsafe { alloc.dupe(u8, b) } catch {
                if (fd >= 0) * = std.c.close(fd);
                if (zl := alloc.dupeSentinel(u8, lock_owned, 0) catch null) {
                    * = std.c.unlink(zl.ptr);
                    unsafe { alloc.free(zl); }
                }
                unsafe { alloc.free(lock_owned); }
                unsafe { alloc.free(res_owned); }
                return LockError.OutOfMemory;
            };
        }
        return AcquiredRaw {
            fd: fd,
            lock_path: lock_owned,
            resource_path: res_owned,
            boundary_dir: b_copy,
            attempts: attempts,
        };
    }
}

pub fn cleanupLockPath(alloc: std.mem.Allocator, lock_path: string, boundary_dir: ([]const u8)?) {
    if (zl := alloc.dupeSentinel(u8, lock_path, 0) catch null) {
        * = std.c.unlink(zl.ptr);
        unsafe { alloc.free(zl); }
    }
    if (bdir := boundary_dir) {
        if (p := parentPath(lock_path)) {
            if (p.len > 0) * = emptyUpwardUntilBoundary(alloc, p, bdir);
        }
    }
}
