// metro-cache/src/fileStore.cp — FileStore & AutoCleanFileStore with 256-bucket layout
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { fillRandom } from "cap:crypto";
import { exists, mkdir, readFileSync, remove, rename, writeFileSync } from "cap:fs";
import { CacheValue, CacheValueKind } from "./types.cp";
import { bytesToHex } from "./stableHash.cp";

pub const BINARY_MARKER: u8 = 0x01;
pub const DEFAULT_CLEANUP_INTERVAL_MS: u64 = 10 * 60 * 1000;
pub const DEFAULT_CLEANUP_THRESHOLD_MS: u64 = 3 * 24 * 60 * 60 * 1000;

pub struct FileStoreOptions {
    pub root: []const u8,
}

fn ensureDirRecursive(allocator: std.mem.Allocator, path: []const u8): !void {
    if (path.len == 0 || exists(path)) return;
    let i: usize = 1;
    while (i <= path.len) {
        if (i == path.len || path[i] == '/') {
            const sub = path[0..i];
            if (sub.len > 0 && !exists(sub)) {
                const sub_z = try unsafe { allocator.dupe(u8, sub) };
                defer { unsafe { allocator.free(sub_z); } }
                mkdir(sub_z);
            }
        }
        i += 1;
    }
}

pub struct FileStore {
    pub root: []const u8,
    pub name: []const u8 = "FileStore",

    pub static fn init(options: FileStoreOptions): FileStore {
        return FileStore{ root: options.root };
    }

    pub fn getFilePath(allocator: std.mem.Allocator, key: []const u8): ![]u8 {
        if (key.len < 2) return error.InvalidKey;
        const bucket = try bytesToHex(allocator, key[0..1]);
        defer { unsafe { allocator.free(bucket); } }
        const rest = try bytesToHex(allocator, key[1..]);
        defer { unsafe { allocator.free(rest); } }
        const parts: [3][]const u8 = [_.root, bucket, rest];
        return try std.fs.path.join(allocator, &parts);
    }

    pub fn get(allocator: std.mem.Allocator, key: []const u8): !CacheValue? {
        const file_path = try _.getFilePath(allocator, key);
        defer { unsafe { allocator.free(file_path); } }
        if (!exists(file_path)) return null;

        const data = readFileSync(file_path);
        if (data.len > 0 && data[0] == BINARY_MARKER) {
            return try CacheValue.binary(allocator, data[1..]);
        }
        let parsed = std.json.parseFromSlice(std.json.Value, allocator, data, .{}) catch {
            return null;
        };
        parsed.deinit();
        return try CacheValue.json(allocator, data);
    }

    pub fn set(allocator: std.mem.Allocator, key: []const u8, value: *const CacheValue): !void {
        const file_path = try _.getFilePath(allocator, key);
        defer { unsafe { allocator.free(file_path); } }
        if (dir_name := std.fs.path.dirname(file_path)) {
            try ensureDirRecursive(allocator, dir_name);
        }

        let rnd: [8]u8 = undefined;
        fillRandom(&rnd);
        const suffix = try bytesToHex(allocator, &rnd);
        defer { unsafe { allocator.free(suffix); } }
        const temp_path = try std.fmt.allocPrint(allocator, "{s}.{s}.tmp", .{ file_path, suffix });
        defer { unsafe { allocator.free(temp_path); } }

        let payload = OwnedBytes.init(allocator);
        if (value.kind == CacheValueKind.Binary) {
            try payload.appendByte(BINARY_MARKER);
            try payload.appendSlice(value.data);
        } else {
            try payload.appendSlice(if (value.data.len == 0) "null" else value.data);
        }
        writeFileSync(temp_path, payload.items);
        rename(temp_path, file_path);
    }

    pub fn clear(allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < 256) {
            let bucket_buf: [2]u8 = undefined;
            const bucket = std.fmt.bufPrint(&bucket_buf, "{x:0>2}", .{i}) catch {
                i += 1;
                continue;
            };
            const parts: [2][]const u8 = [_.root, bucket];
            const dir_path = std.fs.path.join(allocator, &parts) catch {
                i += 1;
                continue;
            };
            defer { unsafe { allocator.free(dir_path); } }
            if (exists(dir_path)) {
                cleanBucketDir(allocator, dir_path, 0, true);
            }
            i += 1;
        }
    }
}

fn dupCStr(allocator: std.mem.Allocator, s: []const u8): ![:0]u8 {
    let out = try unsafe { allocator.allocSentinel(u8, s.len, 0) };
    @memcpy(out[0..s.len], s);
    return out;
}

fn cleanBucketDir(allocator: std.mem.Allocator, dir_path: []const u8, min_mtime_sec: i64, remove_all: bool): CleanupStats {
    let stats = CleanupStats{};
    const dir_z = dupCStr(allocator, dir_path) catch return stats;
    defer { unsafe { allocator.free(dir_z); } }
    const dir = std.c.opendir(dir_z) orelse return stats;
    defer { * = std.c.closedir(dir); }

    while (ent := std.c.readdir(dir)) {
        const name_ptr: [*:0]const u8 = unsafe { @ptrCast(&ent.name) };
        const name = std.mem.sliceTo(name_ptr, 0);
        if (std.mem.eql(u8, name, ".") || std.mem.eql(u8, name, "..")) continue;

        const full_parts: [2][]const u8 = [dir_path, name];
        const full_path = std.fs.path.join(allocator, &full_parts) catch continue;
        defer { unsafe { allocator.free(full_path); } }
        stats.scanned += 1;

        let should_delete = remove_all;
        if (!should_delete) {
            const full_z = dupCStr(allocator, full_path) catch continue;
            defer { unsafe { allocator.free(full_z); } }
            let st: std.os.linux.Statx = undefined;
            if (std.os.linux.statx(std.os.linux.AT.FDCWD, full_z.ptr, 0, .{ .MTIME = true }, &st) == 0) {
                if (st.mtime.sec < min_mtime_sec) {
                    should_delete = true;
                }
            } else {
                stats.errors += 1;
            }
        }
        if (should_delete) {
            remove(full_path);
            stats.removed += 1;
        }
    }
    return stats;
}

pub struct AutoCleanFileStoreOptions {
    pub root: []const u8,
    pub interval_ms: u64 = DEFAULT_CLEANUP_INTERVAL_MS,
    pub cleanup_threshold_ms: u64 = DEFAULT_CLEANUP_THRESHOLD_MS,
}

pub struct CleanupStats {
    pub scanned: usize = 0,
    pub removed: usize = 0,
    pub errors: usize = 0,
}

pub struct AutoCleanFileStore {
    pub store: FileStore,
    pub interval_ms: u64,
    pub cleanup_threshold_ms: u64,
    pub warned: bool = false,
    pub name: []const u8 = "AutoCleanFileStore",

    pub static fn init(options: AutoCleanFileStoreOptions): AutoCleanFileStore {
        return AutoCleanFileStore{
            store: FileStore.init(FileStoreOptions{ root: options.root }),
            interval_ms: options.interval_ms,
            cleanup_threshold_ms: options.cleanup_threshold_ms,
        };
    }

    pub fn get(allocator: std.mem.Allocator, key: []const u8): !CacheValue? {
        return try _.store.get(allocator, key);
    }

    pub fn set(allocator: std.mem.Allocator, key: []const u8, value: *const CacheValue): !void {
        try _.store.set(allocator, key, value);
    }

    pub fn clear(allocator: std.mem.Allocator) {
        _.store.clear(allocator);
    }

    pub fn doCleanup(*_, allocator: std.mem.Allocator, now_ms: i64): !CleanupStats {
        let total = CleanupStats{};
        const min_mtime_sec: i64 = @divFloor(now_ms - @as(i64, @intCast(_.cleanup_threshold_ms)), 1000);
        let i: usize = 0;
        while (i < 256) {
            let bucket_buf: [2]u8 = undefined;
            const bucket = std.fmt.bufPrint(&bucket_buf, "{x:0>2}", .{i}) catch {
                i += 1;
                continue;
            };
            const parts: [2][]const u8 = [_.store.root, bucket];
            const dir_path = try std.fs.path.join(allocator, &parts);
            defer { unsafe { allocator.free(dir_path); } }
            if (exists(dir_path)) {
                const s = cleanBucketDir(allocator, dir_path, min_mtime_sec, false);
                total.scanned += s.scanned;
                total.removed += s.removed;
                total.errors += s.errors;
                if (s.errors > 0) _.warned = true;
            }
            i += 1;
        }
        return total;
    }
}
