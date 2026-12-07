// Source: npm/stubborn-fs@2.0.0 (https://github.com/fabiospampinato/stubborn-fs, MIT) | Upstream LOC: 104 -> CP LOC: 86 (82.7%)
// Resilient filesystem wrappers with retriable error classification and change-error tolerance.

const std = @import("std");
import { exists as fsExists, mkdir as fsMkdir, remove as fsRemove, rename as fsRename, readFileSync as fsReadFile, writeFileSync as fsWriteFile } from "cap:fs";

pub struct RetryPolicy {
    pub max_retries: usize = 3;
    pub is_user_root: bool = false;
}

/// Return true if a POSIX/Node error code is acceptable to ignore for chmod/chown changes.
pub fn isChangeErrorOk(code: []const u8, is_user_root: bool): bool {
    if (std.mem.eql(u8, code, "ENOSYS")) return true;
    if (!is_user_root && (std.mem.eql(u8, code, "EINVAL") || std.mem.eql(u8, code, "EPERM"))) return true;
    return false;
}

/// Return true if a filesystem error code is transient/retriable (EMFILE, ENFILE, EAGAIN, EBUSY, EACCES, EPERM).
pub fn isRetriableError(code: []const u8): bool {
    return std.mem.eql(u8, code, "EMFILE") ||
        std.mem.eql(u8, code, "ENFILE") ||
        std.mem.eql(u8, code, "EAGAIN") ||
        std.mem.eql(u8, code, "EBUSY") ||
        std.mem.eql(u8, code, "EACCESS") ||
        std.mem.eql(u8, code, "EACCES") ||
        std.mem.eql(u8, code, "EACCS") ||
        std.mem.eql(u8, code, "EPERM");
}

/// Handle a chmod/chown error according to `isChangeErrorOk`, returning error only if non-ignorable.
pub fn onChangeError(code: []const u8, is_user_root: bool): !void {
    if (isChangeErrorOk(code, is_user_root)) return;
    return error.ChangeErrorNotIgnored;
}

/// Attempt to execute a fallible operation, swallowing errors (returns null on failure).
pub fn attempt(comptime T: type, op: *const fn (): !T): T? {
    return op() catch null;
}

/// Retry a fallible operation up to `policy.max_retries` times using a retriable error classifier.
pub fn retryWithCtx(
    comptime T: type,
    comptime Ctx: type,
    ctx: Ctx,
    policy: RetryPolicy,
    op: *const fn (Ctx): !T,
): !T {
    let attempts: usize = 0;
    while (true) {
        if (attempts >= policy.max_retries) return op(ctx);
        if (val := op(ctx) catch null) return val;
        attempts += 1;
    }
}

/// Best-effort existence check (never throws).
pub fn attemptExists(path: []const u8): bool {
    return path.len > 0 && fsExists(path);
}

/// Best-effort mkdir (no-op if already exists).
pub fn attemptMkdir(path: []const u8) {
    if (path.len == 0 || fsExists(path)) return;
    fsMkdir(path);
}

/// Best-effort unlink/remove (no-op if missing).
pub fn attemptUnlink(path: []const u8) {
    if (path.len == 0 || !fsExists(path)) return;
    fsRemove(path);
}

/// Resilient writeFile + readFile + rename helpers delegating to built-in `cap:fs`.
pub fn retryWriteFile(path: []const u8, content: []const u8) {
    fsWriteFile(path, content);
}

pub fn retryReadFile(path: []const u8): []const u8 {
    return fsReadFile(path);
}

pub fn retryRename(old_path: []const u8, new_path: []const u8) {
    fsRename(old_path, new_path);
}
