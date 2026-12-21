// async-fs/src/temp.cp — Atomic file writes and RAII TempDir / TempFile helpers
const std = @import("std");
import { AsyncFsError } from "./metadata.cp";
import { OpenOptions } from "./open_options.cp";
import { File } from "./file.cp";
import { createDirAll, removeDirAll, removeFile, rename } from "./ops.cp";

let temp_counter: u64 = 1;

fn nextTempSeq(): u64 {
    const seq = temp_counter;
    temp_counter += 1;
    return seq;
}

/// Atomically write `contents` to `dst_path` by writing to a sibling temp file,
/// syncing data to disk, and renaming into place.
pub fn writeAtomic(alloc: std.mem.Allocator, dst_path: []const u8, contents: []const u8): !void {
    const pid = std.os.linux.getpid();
    const seq = nextTempSeq();
    const tmp_path = try std.fmt.allocPrint(alloc, "{s}.tmp.{d}.{d}", .{ dst_path, pid, seq });
    defer { unsafe { alloc.free(tmp_path); } }

    let opts = OpenOptions.new();
    * = opts.write(true).createNew(true).mode(0o644);
    let f = try File.openWithOptions(tmp_path, opts);
    errdefer {
        f.close();
        removeFile(tmp_path) catch {};
    }
    try f.writeAll(contents);
    try f.syncData();
    f.close();
    try rename(tmp_path, dst_path);
}

/// RAII temporary directory created under `/tmp` (or a custom base directory).
pub struct TempDir {
    dir_path: []u8,
    cleaned: bool,

    pub static fn create(alloc: std.mem.Allocator, prefix: []const u8): !TempDir {
        return TempDir.createIn(alloc, "/tmp", prefix);
    }

    pub static fn createIn(alloc: std.mem.Allocator, base_dir: []const u8, prefix: []const u8): !TempDir {
        const pid = std.os.linux.getpid();
        const seq = nextTempSeq();
        const full = try std.fmt.allocPrint(alloc, "{s}/{s}_{d}_{d}", .{ base_dir, prefix, pid, seq });
        errdefer { unsafe { alloc.free(full); } }
        try createDirAll(full);
        return TempDir {
            dir_path: full,
            cleaned: false,
        };
    }

    pub fn path(): []const u8 {
        return _.dir_path;
    }

    /// Build a child path inside this temporary directory.
    pub fn childPath(alloc: std.mem.Allocator, rel: []const u8): ![]u8 {
        return std.fmt.allocPrint(alloc, "{s}/{s}", .{ _.dir_path, rel });
    }

    /// Remove the temporary directory and all its contents recursively, and free the path string.
    pub fn cleanup(*_, alloc: std.mem.Allocator) {
        if (!_.cleaned && _.dir_path.len > 0) {
            removeDirAll(_.dir_path) catch {};
            unsafe { alloc.free(_.dir_path); }
            _.dir_path = "";
            _.cleaned = true;
        }
    }
}

/// RAII temporary file with optional `persist(dst)` promotion.
pub struct TempFile {
    file_path: []u8,
    file: File,
    persisted: bool,

    pub static fn create(alloc: std.mem.Allocator, prefix: []const u8): !TempFile {
        return TempFile.createIn(alloc, "/tmp", prefix);
    }

    pub static fn createIn(alloc: std.mem.Allocator, base_dir: []const u8, prefix: []const u8): !TempFile {
        const pid = std.os.linux.getpid();
        const seq = nextTempSeq();
        const full = try std.fmt.allocPrint(alloc, "{s}/{s}_{d}_{d}.tmp", .{ base_dir, prefix, pid, seq });
        errdefer { unsafe { alloc.free(full); } }

        let opts = OpenOptions.new();
        * = opts.read(true).write(true).createNew(true).mode(0o600);
        const f = try File.openWithOptions(full, opts);
        return TempFile {
            file_path: full,
            file: f,
            persisted: false,
        };
    }

    pub fn path(): []const u8 {
        return _.file_path;
    }

    /// Persist this temporary file by closing and renaming it to `dst_path`.
    pub fn persist(*_, dst_path: []const u8): !void {
        if (_.persisted) return AsyncFsError.ClosedFile;
        _.file.close();
        try rename(_.file_path, dst_path);
        _.persisted = true;
    }

    pub fn cleanup(*_, alloc: std.mem.Allocator) {
        _.file.close();
        if (!_.persisted && _.file_path.len > 0) {
            removeFile(_.file_path) catch {};
        }
        if (_.file_path.len > 0) {
            unsafe { alloc.free(_.file_path); }
            _.file_path = "";
        }
        _.persisted = true;
    }
}
