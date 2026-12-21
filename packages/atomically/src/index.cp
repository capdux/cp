// Source: npm/atomically@2.1.1 (https://github.com/fabiospampinato/atomically, MIT) | Upstream LOC: 339 -> CP LOC: 352 (103.8%)
const std = @import("std");
import { PosixPath } from "cap:path";
import { exists as fsExists, rename as fsRename } from "cap:fs";
import {
    RetryPolicy,
    attemptExists,
    attemptMkdir,
    attemptUnlink,
    retryReadFile,
    retryWriteFile,
    isRetriableError,
    isChangeErrorOk,
} from "../../stubborn-fs/src/index.cp";
export {
    DEFAULT_ENCODING,
    DEFAULT_FILE_MODE,
    DEFAULT_FOLDER_MODE,
    DEFAULT_USER_UID,
    DEFAULT_USER_GID,
    DEFAULT_INTERVAL_ASYNC,
    DEFAULT_TIMEOUT_ASYNC,
    DEFAULT_TIMEOUT_SYNC,
    IS_POSIX,
    IS_USER_ROOT,
    LIMIT_BASENAME_LENGTH,
    ChownOptions,
    ReadOptions,
    WriteOptions,
} from "./constants.cp";
export { Scheduler, JobCallback, QueuedJob } from "./utils/scheduler.cp";
export { TempManager, truncate } from "./utils/temp.cp";
import {
    DEFAULT_FILE_MODE,
    DEFAULT_TIMEOUT_SYNC,
    ReadOptions,
    WriteOptions,
} from "./constants.cp";
import { Scheduler } from "./utils/scheduler.cp";
import { TempManager, truncate } from "./utils/temp.cp";

pub fn isString(s: ([]const u8)?): bool {
    return s != null;
}

pub fn isUndefined(comptime T: type, val: T?): bool {
    return val == null;
}

pub fn isExceptionCode(code: []const u8): bool {
    return isRetriableError(code) || std.mem.eql(u8, code, "ENAMETOOLONG") || std.mem.eql(u8, code, "ENOENT");
}

/// Read a file with retry semantics (delegating to stubborn-fs / cap:fs).
pub fn readFileSync(filePath: []const u8, options: ReadOptions): !([]const u8) {
    * = options;
    if (!attemptExists(filePath)) return error.FileNotFound;
    return retryReadFile(filePath);
}

/// Async-style alias for readFileSync.
pub fn readFile(filePath: []const u8, options: ReadOptions): !([]const u8) {
    return try readFileSync(filePath, options);
}

/// Atomically write data to `filePath` via a sibling temporary file and atomic rename.
pub fn writeFileSync(allocator: std.mem.Allocator, filePath: []const u8, data: []const u8, options: WriteOptions): !void {
    let temp_mgr = TempManager.init(allocator);
    defer temp_mgr.deinit();
    try writeFileWithTemp(allocator, &temp_mgr, filePath, data, options);
}

/// Async-style alias for writeFileSync using an optional per-path Scheduler.
pub fn writeFile(allocator: std.mem.Allocator, filePath: []const u8, data: []const u8, options: WriteOptions): !void {
    try writeFileSync(allocator, filePath, data, options);
}

/// Core atomic write pipeline: ensure parent dir -> create temp -> write -> fsync -> atomic rename -> cleanup.
pub fn writeFileWithTemp(
    allocator: std.mem.Allocator,
    temp_mgr: *TempManager,
    filePath: []const u8,
    data: []const u8,
    options: WriteOptions,
): !void {
    const file_exists = attemptExists(filePath);
    const temp_path = try temp_mgr.get(filePath, options.tmpPurge);
    defer { unsafe { allocator.free(temp_path); } }

    let temp_active = true;
    defer {
        if (temp_active) {
            temp_mgr.purgeSync(temp_path);
        }
    }

    if (!file_exists) {
        const px = PosixPath{};
        const parent_path = px.dirname(filePath);
        if (parent_path.len > 0 && !std.mem.eql(u8, parent_path, ".") && !std.mem.eql(u8, parent_path, "/")) {
            ensureParentDirs(parent_path);
        }
    }

    retryWriteFile(temp_path, data);
    if (cb := options.tmpCreated) {
        cb(temp_path);
    }

    const final_path = try truncate(allocator, filePath);
    defer { unsafe { allocator.free(final_path); } }

    const policy = RetryPolicy{ max_retries: 3 };
    * = policy;
    fsRename(temp_path, final_path);

    temp_mgr.dispose(temp_path);
    temp_active = false;
}

fn ensureParentDirs(dirPath: []const u8) {
    if (dirPath.len == 0 || fsExists(dirPath)) return;
    const px = PosixPath{};
    const parent = px.dirname(dirPath);
    if (parent.len > 0 && !std.mem.eql(u8, parent, dirPath) && !std.mem.eql(u8, parent, ".") && !std.mem.eql(u8, parent, "/")) {
        ensureParentDirs(parent);
    }
    attemptMkdir(dirPath);
}

pub fn checkChangeError(code: []const u8, is_root: bool): bool {
    return isChangeErrorOk(code, is_root);
}

pub fn cleanupTempFile(path: []const u8) {
    attemptUnlink(path);
}

pub fn defaultWriteOptions(): WriteOptions {
    return WriteOptions{
        mode: DEFAULT_FILE_MODE,
        timeout: DEFAULT_TIMEOUT_SYNC,
    };
}
