// Core atomic mkdir lockfile implementation with staleness detection, retries, and compromise tracking
import { resolvePosix } from "cap:path";
import {
    MtimePrecision,
    ProbeResult,
    nowMs,
    sleepMs,
    getMtimeMs,
    makePathZ,
    statMtimeMsOpt,
    setPathUtimesMsOpt,
    probeMtimePrecision,
} from "./mtime_precision.cp";
const std = @import("std");

pub const DEFAULT_STALE_MS: i64 = 10000;
pub const MIN_STALE_MS: i64 = 2000;
pub const MIN_UPDATE_MS: i64 = 1000;

pub err LockError {
    ELOCKED,
    ECOMPROMISED,
    ERELEASED,
    ENOTACQUIRED,
    ESYNC,
    FileNotFound,
    AccessDenied,
    InvalidPath,
    IoError,
    OutOfMemory,
}

pub struct RetryOptions {
    pub retries: u32 = 0,
    pub factor: f64 = 2.0,
    pub min_timeout_ms: u64 = 1000,
    pub max_timeout_ms: u64 = 60000,
    pub randomize: bool = false,
    pub forever: bool = false,
    pub max_retry_time_ms: u64 = 0,
}

pub struct LockOptions {
    pub stale: i64 = DEFAULT_STALE_MS,
    pub update: i64 = 0,
    pub realpath: bool = true,
    pub retries: RetryOptions = RetryOptions{},
    pub lockfile_path: ([]const u8)? = null,
    pub on_compromised: (*const fn (LockError))? = null,
}

pub struct UnlockOptions {
    pub realpath: bool = true,
    pub lockfile_path: ([]const u8)? = null,
}

pub struct CheckOptions {
    pub stale: i64 = DEFAULT_STALE_MS,
    pub realpath: bool = true,
    pub lockfile_path: ([]const u8)? = null,
}

pub struct NormalizedOptions {
    pub stale: i64,
    pub update: i64,
    pub realpath: bool,
    pub retries: RetryOptions,
    pub lockfile_path: ([]const u8)?,
    pub on_compromised: (*const fn (LockError))?,
}

pub fn normalizeLockOptions(opts: LockOptions): NormalizedOptions {
    const stale = if (opts.stale < MIN_STALE_MS) MIN_STALE_MS else opts.stale;
    const half_stale = @divTrunc(stale, 2);
    let upd: i64 = if (opts.update <= 0) half_stale else opts.update;
    if (upd > half_stale) {
        upd = half_stale;
    }
    if (upd < MIN_UPDATE_MS) {
        upd = MIN_UPDATE_MS;
    }
    return NormalizedOptions{
        .stale = stale,
        .update = upd,
        .realpath = opts.realpath,
        .retries = opts.retries,
        .lockfile_path = opts.lockfile_path,
        .on_compromised = opts.on_compromised,
    };
}

pub fn validateSyncOptions(opts: LockOptions): LockError!void {
    if (opts.retries.retries > 0 or opts.retries.forever) {
        return LockError.ESYNC;
    }
}

pub fn computeRetryDelayMs(opts: RetryOptions, attempt: u32, jitter_seed: u64): u64 {
    let base: f64 = @floatFromInt(opts.min_timeout_ms);
    let factor: f64 = if (opts.factor > 0.0) opts.factor else 2.0;
    let i: u32 = 0;
    while (i < attempt) : (i += 1) {
        base *= factor;
        if (opts.max_timeout_ms > 0 and base >= @as(f64, @floatFromInt(opts.max_timeout_ms))) {
            base = @floatFromInt(opts.max_timeout_ms);
            break;
        }
    }
    if (opts.randomize) {
        const frac: f64 = @as(f64, @floatFromInt(jitter_seed % 1000)) / 1000.0;
        base = base * (1.0 + frac);
    }
    let delay: u64 = @intFromFloat(@round(base));
    if (opts.max_timeout_ms > 0 and delay > opts.max_timeout_ms) {
        delay = opts.max_timeout_ms;
    }
    return delay;
}

pub fn getLockFilePath(alloc: std.mem.Allocator, file: []const u8, custom_path: ([]const u8)?): ![]u8 {
    if (cp := custom_path) {
        return try unsafe { alloc.dupe(u8, cp) };
    }
    return try std.fmt.allocPrint(alloc, "{s}.lock", .{file});
}

fn getCwdAlloc(alloc: std.mem.Allocator): LockError![]u8 {
    let buf: [4096]u8 = undefined;
    const rc = std.os.linux.getcwd(&buf, buf.len);
    const e = std.os.linux.errno(rc);
    if (e != .SUCCESS) return LockError.InvalidPath;
    let len: usize = 0;
    while (len < buf.len and buf[len] != 0) : (len += 1) {}
    return unsafe { alloc.dupe(u8, buf[0..len]) } catch return LockError.OutOfMemory;
}

pub fn resolveCanonicalPath(alloc: std.mem.Allocator, file: []const u8, use_realpath: bool): LockError![]u8 {
    if (use_realpath) {
        let pbuf: [4096]u8 = undefined;
        const path_z = makePathZ(&pbuf, file) catch return LockError.InvalidPath;
        let stx: std.os.linux.Statx = undefined;
        const rc = std.os.linux.statx(std.os.linux.AT.FDCWD, path_z, 0, std.os.linux.STATX{ .TYPE = true }, &stx);
        const e = std.os.linux.errno(rc);
        if (e == .NOENT) return LockError.FileNotFound;
        if (e == .ACCES or e == .PERM) return LockError.AccessDenied;
        if (e != .SUCCESS) return LockError.InvalidPath;
    }
    let out_buf: [4096]u8 = undefined;
    if (file.len > 0 and file[0] == '/') {
        const parts: [1][]const u8 = [file];
        return unsafe { alloc.dupe(u8, resolvePosix(&parts, &out_buf)) } catch return LockError.OutOfMemory;
    }
    const cwd_path = try getCwdAlloc(alloc);
    defer { unsafe { alloc.free(cwd_path); } }
    const parts: [2][]const u8 = [cwd_path, file];
    return unsafe { alloc.dupe(u8, resolvePosix(&parts, &out_buf)) } catch return LockError.OutOfMemory;
}

pub fn isLockStale(mtime_ms: i64, current_ms: i64, stale_ms: i64): bool {
    return mtime_ms < (current_ms - stale_ms);
}

pub struct LockRecord {
    pub canonical_file: []u8,
    pub lockfile_path: []u8,
    pub mtime_ms: i64,
    pub mtime_precision: MtimePrecision,
    pub last_update_ms: i64,
    pub stale_ms: i64,
    pub update_ms: i64,
    pub update_delay_ms: i64,
    pub released: bool,
    pub compromised: bool,
    pub on_compromised: (*const fn (LockError))?,
}

pub struct LockHandle {
    pub manager: *LockManager,
    pub canonical_file: []u8,
    pub lockfile_path: []u8,
    pub released: bool,

    pub fn release(*_): LockError!void {
        if (_.released) {
            return LockError.ERELEASED;
        }
        const res = _.manager.unlock(_.canonical_file, UnlockOptions{
            .realpath = false,
            .lockfile_path = _.lockfile_path,
        });
        _.released = true;
        return res;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.canonical_file); }
        unsafe { alloc.free(_.lockfile_path); }
    }
}

pub struct LockManager {
    pub alloc: std.mem.Allocator,
    pub locks: std.StringHashMap(LockRecord),
    pub cached_precision: MtimePrecision,

    pub static fn init(alloc: std.mem.Allocator): LockManager {
        return LockManager{
            .alloc = alloc,
            .locks = std.StringHashMap(LockRecord).init(alloc),
            .cached_precision = MtimePrecision.unknown,
        };
    }

    pub fn deinit(*_) {
        _.releaseAll();
        _.locks.deinit();
    }

    pub fn activeLockCount(): usize {
        return _.locks.count();
    }

    pub fn isOwned(canonical_file: []const u8): bool {
        return _.locks.contains(canonical_file);
    }

    pub fn getRecord(canonical_file: []const u8): LockRecord? {
        return _.locks.get(canonical_file);
    }

    static fn removeLockDir(lockfile_path: []const u8): LockError!void {
        let pbuf: [4096]u8 = undefined;
        const path_z = makePathZ(&pbuf, lockfile_path) catch return LockError.InvalidPath;
        const rc = std.os.linux.unlinkat(std.os.linux.AT.FDCWD, path_z, std.os.linux.AT.REMOVEDIR);
        const e = std.os.linux.errno(rc);
        if (e == .SUCCESS or e == .NOENT) return;
        if (e == .ACCES or e == .PERM) return LockError.AccessDenied;
        return LockError.IoError;
    }

    fn acquireOnce(*_, lockfile_path: []const u8, stale_ms: i64): LockError!ProbeResult {
        let already_exists = false;
        let pbuf: [4096]u8 = undefined;
        const path_z = makePathZ(&pbuf, lockfile_path) catch return LockError.InvalidPath;
        const mk_rc = std.os.linux.mkdirat(std.os.linux.AT.FDCWD, path_z, 0o755);
        const mk_e = std.os.linux.errno(mk_rc);
        if (mk_e == .EXIST) {
            already_exists = true;
        } else if (mk_e == .NOENT) {
            return LockError.FileNotFound;
        } else if (mk_e == .ACCES or mk_e == .PERM) {
            return LockError.AccessDenied;
        } else if (mk_e != .SUCCESS) {
            return LockError.IoError;
        }

        if (!already_exists) {
            const probe = probeMtimePrecision(lockfile_path, _.cached_precision) catch e => {
                LockManager.removeLockDir(lockfile_path) catch {};
                if (e == error.FileNotFound) return LockError.FileNotFound;
                if (e == error.AccessDenied) return LockError.AccessDenied;
                return LockError.IoError;
            };
            if (_.cached_precision == MtimePrecision.unknown) {
                _.cached_precision = probe.precision;
            }
            return probe;
        }

        if (stale_ms <= 0) {
            return LockError.ELOCKED;
        }
        const mtime_opt = statMtimeMsOpt(lockfile_path) catch return LockError.IoError;
        const mtime_ms = mtime_opt orelse {
            return _.acquireOnce(lockfile_path, 0);
        };
        if (!isLockStale(mtime_ms, nowMs(), stale_ms)) {
            return LockError.ELOCKED;
        }
        try LockManager.removeLockDir(lockfile_path);
        return _.acquireOnce(lockfile_path, 0);
    }

    pub fn lock(*_, file: []const u8, opts: LockOptions): LockError!LockHandle {
        const norm = normalizeLockOptions(opts);
        const canonical = try resolveCanonicalPath(_.alloc, file, norm.realpath);
        errdefer { unsafe { _.alloc.free(canonical); } }

        const lockfile_path = getLockFilePath(_.alloc, canonical, norm.lockfile_path) catch {
            return LockError.OutOfMemory;
        };
        errdefer { unsafe { _.alloc.free(lockfile_path); } }

        const start_ms = nowMs();
        let attempt: u32 = 0;
        let probe = ProbeResult{ .mtime_ms = 0, .precision = MtimePrecision.unknown };

        while (true) {
            let acquired = true;
            let last_err: LockError = LockError.ELOCKED;
            const res = _.acquireOnce(lockfile_path, norm.stale) catch e => {
                acquired = false;
                last_err = e;
                ProbeResult{ .mtime_ms = 0, .precision = MtimePrecision.unknown }
            };
            if (acquired) {
                probe = res;
                break;
            }
            const can_retry = norm.retries.forever or attempt < norm.retries.retries;
            if (!can_retry) {
                return last_err;
            }
            if (norm.retries.max_retry_time_ms > 0) {
                const elapsed: u64 = @intCast(@max(0, nowMs() - start_ms));
                if (elapsed >= norm.retries.max_retry_time_ms) {
                    return last_err;
                }
            }
            const delay_ms = computeRetryDelayMs(norm.retries, attempt, @intCast(@max(0, nowMs())));
            if (delay_ms > 0) {
                sleepMs(delay_ms);
            }
            attempt += 1;
        }

        const record = LockRecord{
            .canonical_file = canonical,
            .lockfile_path = lockfile_path,
            .mtime_ms = probe.mtime_ms,
            .mtime_precision = probe.precision,
            .last_update_ms = nowMs(),
            .stale_ms = norm.stale,
            .update_ms = norm.update,
            .update_delay_ms = norm.update,
            .released = false,
            .compromised = false,
            .on_compromised = norm.on_compromised,
        };

        _.locks.put(canonical, record) catch {
            LockManager.removeLockDir(lockfile_path) catch {};
            return LockError.OutOfMemory;
        };

        const handle_canon = unsafe { _.alloc.dupe(u8, canonical) } catch return LockError.OutOfMemory;
        errdefer { unsafe { _.alloc.free(handle_canon); } }
        const handle_lock = unsafe { _.alloc.dupe(u8, lockfile_path) } catch return LockError.OutOfMemory;

        return LockHandle{
            .manager = _,
            .canonical_file = handle_canon,
            .lockfile_path = handle_lock,
            .released = false,
        };
    }

    pub fn lockSync(*_, file: []const u8, opts: LockOptions): LockError!LockHandle {
        try validateSyncOptions(opts);
        return _.lock(file, opts);
    }

    pub fn unlock(*_, file: []const u8, opts: UnlockOptions): LockError!void {
        const canonical = try resolveCanonicalPath(_.alloc, file, opts.realpath);
        defer { unsafe { _.alloc.free(canonical); } }
        const removed = _.locks.fetchRemove(canonical) orelse return LockError.ENOTACQUIRED;
        const rec = removed.value;
        defer { unsafe { _.alloc.free(rec.canonical_file); } }
        defer { unsafe { _.alloc.free(rec.lockfile_path); } }
        return LockManager.removeLockDir(opts.lockfile_path orelse rec.lockfile_path);
    }

    pub fn unlockSync(*_, file: []const u8, opts: UnlockOptions): LockError!void {
        return _.unlock(file, opts);
    }

    pub fn check(*_, file: []const u8, opts: CheckOptions): LockError!bool {
        const stale = if (opts.stale < MIN_STALE_MS) MIN_STALE_MS else opts.stale;
        const canonical = try resolveCanonicalPath(_.alloc, file, opts.realpath);
        defer { unsafe { _.alloc.free(canonical); } }
        const lockfile_path = getLockFilePath(_.alloc, canonical, opts.lockfile_path) catch return LockError.OutOfMemory;
        defer { unsafe { _.alloc.free(lockfile_path); } }
        const mtime_opt = statMtimeMsOpt(lockfile_path) catch return LockError.IoError;
        const mtime_ms = mtime_opt orelse return false;
        return !isLockStale(mtime_ms, nowMs(), stale);
    }

    pub fn checkSync(*_, file: []const u8, opts: CheckOptions): LockError!bool {
        return _.check(file, opts);
    }

    fn markCompromised(*_, canonical_file: []const u8) {
        if (kv := _.locks.fetchRemove(canonical_file)) {
            const rec = kv.value;
            const cb = rec.on_compromised;
            unsafe { _.alloc.free(rec.canonical_file); }
            unsafe { _.alloc.free(rec.lockfile_path); }
            if (f := cb) {
                f(LockError.ECOMPROMISED);
            }
        }
    }

    pub fn updateLock(*_, file: []const u8, use_realpath: bool): LockError!void {
        const canonical = try resolveCanonicalPath(_.alloc, file, use_realpath);
        defer { unsafe { _.alloc.free(canonical); } }

        let entry = _.locks.getPtr(canonical) orelse {
            return LockError.ENOTACQUIRED;
        };
        const current_ms = nowMs();
        const is_over_threshold = (entry.last_update_ms + entry.stale_ms) < current_ms;

        const stat_opt = statMtimeMsOpt(entry.lockfile_path) catch {
            if (is_over_threshold) {
                _.markCompromised(canonical);
                return LockError.ECOMPROMISED;
            }
            entry.update_delay_ms = MIN_UPDATE_MS;
            return LockError.IoError;
        };
        const stat_ms = stat_opt orelse {
            _.markCompromised(canonical);
            return LockError.ECOMPROMISED;
        };

        if (stat_ms != entry.mtime_ms) {
            _.markCompromised(canonical);
            return LockError.ECOMPROMISED;
        }

        const new_mtime = getMtimeMs(entry.mtime_precision, current_ms);
        const utimes_ok = setPathUtimesMsOpt(entry.lockfile_path, new_mtime) catch {
            const over_after = (entry.last_update_ms + entry.stale_ms) < nowMs();
            if (over_after) {
                _.markCompromised(canonical);
                return LockError.ECOMPROMISED;
            }
            entry.update_delay_ms = MIN_UPDATE_MS;
            return LockError.IoError;
        };
        if (!utimes_ok) {
            _.markCompromised(canonical);
            return LockError.ECOMPROMISED;
        }

        entry.mtime_ms = new_mtime;
        entry.last_update_ms = nowMs();
        entry.update_delay_ms = entry.update_ms;
    }

    pub fn releaseAll(*_) {
        let it = _.locks.iterator();
        while (kv := it.next()) {
            const rec = kv.value_ptr.*;
            LockManager.removeLockDir(rec.lockfile_path) catch {};
            unsafe { _.alloc.free(rec.canonical_file); }
            unsafe { _.alloc.free(rec.lockfile_path); }
        }
        _.locks.clearRetainingCapacity();
    }
}
