// Capability-confined filesystem key-value store backed by a `cap-std::fs::Dir`.
// Every key is strictly validated to prevent path traversal, and writes are atomic via temp+rename.
const std = @import("std");
import { CapIoError, fnv1a64 } from "cap-primitives";
import { Dir } from "./fs_dir.cp";
import { atomicWriteFile, freeStringList } from "./fs_dir_ext.cp";

/// Validate a key name so it can never escape the capability directory or contain path separators.
pub fn validateKvKey(key: []const u8): void! {
    if (key.len == 0 || key.len > 128) {
        return CapIoError.InvalidInput;
    }
    if (std.mem.eql(u8, key, ".") || std.mem.eql(u8, key, "..")) {
        return CapIoError.EscapeAttempt;
    }
    let i: usize = 0;
    while (i < key.len) {
        const c = key[i];
        const ok = (c >= 'a' && c <= 'z') ||
            (c >= 'A' && c <= 'Z') ||
            (c >= '0' && c <= '9') ||
            c == '_' || c == '-' || c == '.';
        if (!ok) {
            return CapIoError.InvalidInput;
        }
        i += 1;
    }
}

/// Statistics for `DirKvStore`.
pub struct KvStoreStats {
    puts: u64 = 0;
    gets: u64 = 0;
    deletes: u64 = 0;
    misses: u64 = 0;
}

/// Persistent atomic key-value store strictly confined to a capability `Dir`.
pub struct DirKvStore {
    allocator: std.mem.Allocator;
    dir: Dir;
    suffix: []const u8;
    stats: KvStoreStats;

    pub static fn init(allocator: std.mem.Allocator, dir: Dir): DirKvStore {
        return .{
            .allocator = allocator,
            .dir = dir,
            .suffix = ".kv",
            .stats = .{},
        };
    }

    fn keyToFileNameAlloc(key: []const u8): ([]u8)! {
        try validateKvKey(key);
        return std.fmt.allocPrint(_.allocator, "{s}{s}", .{ key, _.suffix });
    }

    /// Store `value` under `key` atomically.
    pub fn put(*_, key: []const u8, value: []const u8): void! {
        const fname = try _.keyToFileNameAlloc(key);
        defer { unsafe { _.allocator.free(fname); } }
        try atomicWriteFile(_.allocator, _.dir, fname, value);
        _.stats.puts += 1;
    }

    /// Fetch the value for `key`, returning null if absent.
    pub fn getAlloc(*_, allocator: std.mem.Allocator, key: []const u8): ([]u8)?! {
        const fname = try _.keyToFileNameAlloc(key);
        defer { unsafe { _.allocator.free(fname); } }
        const bytes = _.dir.read(fname) catch |e| {
            if (e == CapIoError.NotFound) {
                _.stats.misses += 1;
                return null;
            }
            return e;
        };
        _.stats.gets += 1;
        if (allocator.ptr == _.allocator.ptr) {
            return bytes;
        }
        defer { unsafe { _.allocator.free(bytes); } }
        return try unsafe { allocator.dupe(u8, bytes) };
    }

    /// Return true if `key` exists in this store.
    pub fn contains(key: []const u8): bool {
        const fname = _.keyToFileNameAlloc(key) catch return false;
        defer { unsafe { _.allocator.free(fname); } }
        return _.dir.isFile(fname);
    }

    /// Delete `key`; returns true if it existed and was removed.
    pub fn delete(*_, key: []const u8): bool! {
        const fname = try _.keyToFileNameAlloc(key);
        defer { unsafe { _.allocator.free(fname); } }
        _.dir.removeFile(fname) catch |e| {
            if (e == CapIoError.NotFound) {
                return false;
            }
            return e;
        };
        _.stats.deletes += 1;
        return true;
    }

    /// List all keys currently stored in this `DirKvStore`.
    pub fn listKeysAlloc(allocator: std.mem.Allocator): std.ArrayListUnmanaged([]u8)! {
        let keys: std.ArrayListUnmanaged([]u8) = .empty;
        errdefer freeStringList(allocator, &keys);

        let rd = try _.dir.entries();
        defer rd.deinit();

        while (ent := rd.next()) {
            const name = ent.fileName();
            if (ent.fileType().isFile() && std.mem.endsWith(u8, name, _.suffix) && name.len > _.suffix.len) {
                const key_slice = name[0..name.len - _.suffix.len];
                try keys.append(allocator, try unsafe { allocator.dupe(u8, key_slice) });
            }
        }
        return keys;
    }

    /// Compute a 64-bit content hash for `key`'s value, or null if missing.
    pub fn keyDigest64(*_, key: []const u8): u64?! {
        const val_opt = try _.getAlloc(_.allocator, key);
        if (val := val_opt) {
            defer { unsafe { _.allocator.free(val); } }
            return fnv1a64(val);
        }
        return null;
    }

    pub fn getStats(): KvStoreStats {
        return _.stats;
    }
}
