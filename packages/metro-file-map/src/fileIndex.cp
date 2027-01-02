// Secondary indices over TreeFS for fast Metro bundler lookups:
// ExtensionIndex, BasenameIndex, DirectoryIndex, and Sha1Index.

const std = @import("std");
import { ManagedVec } from "cap:col";
import { FileMetaData } from "./constants.cp";
import { dirnamePosix, basenamePosix, sortStrings } from "./pathUtils.cp";
import { TreeFS } from "./treeFs.cp";

pub struct StringBucket {
    pub items: ManagedVec<[]const u8> = undefined;

    pub static fn init(allocator: std.mem.Allocator): StringBucket {
        return StringBucket{
            items: ManagedVec<[]const u8>.init(allocator),
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.items.deinit();
    }

    pub fn addUnique(*_, allocator: std.mem.Allocator, value: []const u8)! {
        * = allocator;
        for (v of _.items.items) {
            if (std.mem.eql(u8, v, value)) return;
        }
        try _.items.push(value);
    }

    pub fn removeValue(*_, value: []const u8): bool {
        let i: usize = 0;
        while (i < _.items.items.len) {
            if (std.mem.eql(u8, _.items.items[i], value)) {
                * = _.items.orderedRemove(i);
                return true;
            }
            i += 1;
        }
        return false;
    }
}

pub struct ExtensionStat {
    pub extension: []const u8 = "";
    pub count: usize = 0;
}

/// Maps lowercase file extension (without dot) -> normal paths in TreeFS.
pub struct ExtensionIndex {
    pub allocator: std.mem.Allocator = undefined;
    pub buckets: std.StringHashMap(StringBucket) = undefined;
    pub owned_keys: ManagedVec<[]u8> = undefined;

    pub static fn init(allocator: std.mem.Allocator): ExtensionIndex {
        return ExtensionIndex{
            allocator: allocator,
            buckets: std.StringHashMap(StringBucket).init(allocator),
            owned_keys: ManagedVec<[]u8>.init(allocator),
        };
    }

    pub fn deinit(*_) {
        let it = _.buckets.valueIterator();
        while (b := it.next()) b.deinit(_.allocator);
        _.buckets.deinit();
        for (k of _.owned_keys.items) unsafe { _.allocator.free(k); }
        _.owned_keys.deinit();
    }

    pub fn rebuildFromTreeFS(*_, tfs: *const TreeFS)! {
        let it = _.buckets.valueIterator();
        while (b := it.next()) b.deinit(_.allocator);
        _.buckets.clearRetainingCapacity();
        for (k of _.owned_keys.items) unsafe { _.allocator.free(k); }
        _.owned_keys.clearRetainingCapacity();

        let fit = tfs.files.keyIterator();
        while (k := fit.next()) {
            try _.addFile(k.*);
        }
    }

    pub fn addFile(*_, normal_path: []const u8)! {
        const base = basenamePosix(normal_path);
        const dot = std.mem.lastIndexOfScalar(u8, base, '.') orelse return;
        const raw_ext = base[dot + 1 ..];
        if (raw_ext.len == 0) return;

        let lower = try unsafe { _.allocator.alloc(u8, raw_ext.len) };
        let i: usize = 0;
        while (i < raw_ext.len) : (i += 1) lower[i] = std.ascii.toLower(raw_ext[i]);

        if (bucket := _.buckets.getPtr(lower)) {
            unsafe { _.allocator.free(lower); }
            try bucket.addUnique(_.allocator, normal_path);
        } else {
            try _.owned_keys.push(lower);
            let b = StringBucket.init(_.allocator);
            try b.addUnique(_.allocator, normal_path);
            try _.buckets.put(lower, b);
        }
    }

    pub fn removeFile(*_, normal_path: []const u8) {
        const base = basenamePosix(normal_path);
        const dot = std.mem.lastIndexOfScalar(u8, base, '.') orelse return;
        const raw_ext = base[dot + 1 ..];
        if (raw_ext.len == 0) return;

        let buf: [64]u8 = undefined;
        if (raw_ext.len > buf.len) return;
        let i: usize = 0;
        while (i < raw_ext.len) : (i += 1) buf[i] = std.ascii.toLower(raw_ext[i]);
        if (bucket := _.buckets.getPtr(buf[0..raw_ext.len])) {
            * = bucket.removeValue(normal_path);
        }
    }

    pub fn getFiles(allocator: std.mem.Allocator, ext: []const u8): ([][]const u8)! {
        let lower = try unsafe { allocator.alloc(u8, ext.len) };
        defer { unsafe { allocator.free(lower); } }
        let i: usize = 0;
        while (i < ext.len) : (i += 1) lower[i] = std.ascii.toLower(ext[i]);

        const bucket = _.buckets.get(lower) orelse return unsafe { allocator.alloc([]const u8, 0) };
        let out = try unsafe { allocator.dupe([]const u8, bucket.items.items) };
        sortStrings(out);
        return out;
    }

    pub fn getHistogram(allocator: std.mem.Allocator): ([]ExtensionStat)! {
        let out = ManagedVec<ExtensionStat>.init(allocator);
        let it = _.buckets.iterator();
        while (kv := it.next()) {
            if (kv.value_ptr.items.items.len > 0) {
                try out.push(ExtensionStat{
                    extension: kv.key_ptr.*,
                    count: kv.value_ptr.items.items.len,
                });
            }
        }
        return out.toOwnedSlice();
    }
}

/// Maps file basename (e.g. `package.json`, `index.js`) -> all normal paths with that basename.
pub struct BasenameIndex {
    pub allocator: std.mem.Allocator = undefined;
    pub buckets: std.StringHashMap(StringBucket) = undefined;

    pub static fn init(allocator: std.mem.Allocator): BasenameIndex {
        return BasenameIndex{
            allocator: allocator,
            buckets: std.StringHashMap(StringBucket).init(allocator),
        };
    }

    pub fn deinit(*_) {
        let it = _.buckets.valueIterator();
        while (b := it.next()) b.deinit(_.allocator);
        _.buckets.deinit();
    }

    pub fn rebuildFromTreeFS(*_, tfs: *const TreeFS)! {
        let it = _.buckets.valueIterator();
        while (b := it.next()) b.deinit(_.allocator);
        _.buckets.clearRetainingCapacity();

        let fit = tfs.files.keyIterator();
        while (k := fit.next()) {
            try _.addFile(k.*);
        }
    }

    pub fn addFile(*_, normal_path: []const u8)! {
        const base = basenamePosix(normal_path);
        if (base.len == 0) return;
        if (bucket := _.buckets.getPtr(base)) {
            try bucket.addUnique(_.allocator, normal_path);
        } else {
            let b = StringBucket.init(_.allocator);
            try b.addUnique(_.allocator, normal_path);
            try _.buckets.put(base, b);
        }
    }

    pub fn removeFile(*_, normal_path: []const u8) {
        const base = basenamePosix(normal_path);
        if (bucket := _.buckets.getPtr(base)) {
            * = bucket.removeValue(normal_path);
        }
    }

    pub fn findByBasename(allocator: std.mem.Allocator, base: []const u8): ([][]const u8)! {
        const bucket = _.buckets.get(base) orelse return unsafe { allocator.alloc([]const u8, 0) };
        let out = try unsafe { allocator.dupe([]const u8, bucket.items.items) };
        sortStrings(out);
        return out;
    }

    pub fn countWithBasename(base: []const u8): usize {
        const bucket = _.buckets.get(base) orelse return 0;
        return bucket.items.items.len;
    }
}

pub struct DuplicateContentGroup {
    pub sha1: []const u8 = "";
    pub paths: [][]const u8 = &.{};
}

/// Content-addressable SHA-1 index over TreeFS for detecting identical files and fast hash lookups.
pub struct Sha1Index {
    pub allocator: std.mem.Allocator = undefined;
    pub buckets: std.StringHashMap(StringBucket) = undefined;

    pub static fn init(allocator: std.mem.Allocator): Sha1Index {
        return Sha1Index{
            allocator: allocator,
            buckets: std.StringHashMap(StringBucket).init(allocator),
        };
    }

    pub fn deinit(*_) {
        let it = _.buckets.valueIterator();
        while (b := it.next()) b.deinit(_.allocator);
        _.buckets.deinit();
    }

    pub fn rebuildFromTreeFS(*_, tfs: *const TreeFS)! {
        let it = _.buckets.valueIterator();
        while (b := it.next()) b.deinit(_.allocator);
        _.buckets.clearRetainingCapacity();

        let fit = tfs.files.iterator();
        while (kv := fit.next()) {
            if (sh := kv.value_ptr.sha1) {
                try _.addEntry(sh, kv.key_ptr.*);
            }
        }
    }

    pub fn addEntry(*_, sha1_hex: []const u8, normal_path: []const u8)! {
        if (bucket := _.buckets.getPtr(sha1_hex)) {
            try bucket.addUnique(_.allocator, normal_path);
        } else {
            let b = StringBucket.init(_.allocator);
            try b.addUnique(_.allocator, normal_path);
            try _.buckets.put(sha1_hex, b);
        }
    }

    pub fn getFilesByHash(allocator: std.mem.Allocator, sha1_hex: []const u8): ([][]const u8)! {
        const bucket = _.buckets.get(sha1_hex) orelse return unsafe { allocator.alloc([]const u8, 0) };
        let out = try unsafe { allocator.dupe([]const u8, bucket.items.items) };
        sortStrings(out);
        return out;
    }

    /// Return all SHA-1 groups shared by 2 or more files.
    pub fn findDuplicateContents(allocator: std.mem.Allocator): ([]DuplicateContentGroup)! {
        let out = ManagedVec<DuplicateContentGroup>.init(allocator);
        let it = _.buckets.iterator();
        while (kv := it.next()) {
            if (kv.value_ptr.items.items.len >= 2) {
                let paths = try unsafe { allocator.dupe([]const u8, kv.value_ptr.items.items) };
                sortStrings(paths);
                try out.push(DuplicateContentGroup{
                    sha1: kv.key_ptr.*,
                    paths: paths,
                });
            }
        }
        return out.toOwnedSlice();
    }

    pub fn uniqueHashCount(): usize {
        return _.buckets.count();
    }
}

/// Maps directory normal path -> direct child files for O(1) directory listing.
pub struct DirectoryIndex {
    pub allocator: std.mem.Allocator = undefined;
    pub dir_files: std.StringHashMap(StringBucket) = undefined;

    pub static fn init(allocator: std.mem.Allocator): DirectoryIndex {
        return DirectoryIndex{
            allocator: allocator,
            dir_files: std.StringHashMap(StringBucket).init(allocator),
        };
    }

    pub fn deinit(*_) {
        let it = _.dir_files.valueIterator();
        while (b := it.next()) b.deinit(_.allocator);
        _.dir_files.deinit();
    }

    pub fn rebuildFromTreeFS(*_, tfs: *const TreeFS)! {
        let it = _.dir_files.valueIterator();
        while (b := it.next()) b.deinit(_.allocator);
        _.dir_files.clearRetainingCapacity();

        let fit = tfs.files.keyIterator();
        while (k := fit.next()) {
            const p = k.*;
            const dir = dirnamePosix(p);
            if (bucket := _.dir_files.getPtr(dir)) {
                try bucket.addUnique(_.allocator, p);
            } else {
                let b = StringBucket.init(_.allocator);
                try b.addUnique(_.allocator, p);
                try _.dir_files.put(dir, b);
            }
        }
    }

    pub fn getDirectFiles(allocator: std.mem.Allocator, dir_normal: []const u8): ([][]const u8)! {
        const bucket = _.dir_files.get(dir_normal) orelse return unsafe { allocator.alloc([]const u8, 0) };
        let out = try unsafe { allocator.dupe([]const u8, bucket.items.items) };
        sortStrings(out);
        return out;
    }

    pub fn directoryCount(): usize {
        return _.dir_files.count();
    }
}
