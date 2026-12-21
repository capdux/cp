// Embedded file, directory, and directory-entry tree types for include-dir.
const std = @import("std");
import { ManagedVec } from "cap:col";

import { Metadata } from "./metadata.cp";
import { Glob } from "cap:glob";

pub const IncludeDirError = error{
    InvalidPattern,
    IoError,
    OutOfMemory,
};

pub struct File {
    pub file_path: []const u8,
    pub data: []const u8,
    pub meta: Metadata?,

    pub static fn new(file_path: []const u8, data: []const u8): File {
        return File{
            .file_path = file_path,
            .data = data,
            .meta = null,
        };
    }

    pub fn withMetadata(meta: Metadata): File {
        return File{
            .file_path = _.file_path,
            .data = _.data,
            .meta = meta,
        };
    }

    pub fn path(): []const u8 {
        return _.file_path;
    }

    pub fn contents(): []const u8 {
        return _.data;
    }

    pub fn contentsUtf8(): ([]const u8)? {
        if (std.unicode.utf8ValidateSlice(_.data)) {
            return _.data;
        }
        return null;
    }

    pub fn metadata(): Metadata? {
        return _.meta;
    }

    pub fn formatDebug(allocator: std.mem.Allocator): ![]u8 {
        return std.fmt.allocPrint(allocator, "File {{ path: \"{s}\", contents: <{d} bytes> }}", .{ _.file_path, _.data.len });
    }

    pub fn eql(other: File): bool {
        if (!std.mem.eql(u8, _.file_path, other.file_path)) return false;
        if (!std.mem.eql(u8, _.data, other.data)) return false;
        if (_.meta == null and other.meta == null) return true;
        if (m1 := _.meta) {
            if (m2 := other.meta) {
                return m1.eql(m2);
            }
        }
        return false;
    }
}

pub const DirEntryTag = enum {
    dir,
    file,
};

pub struct DirEntry {
    pub tag: DirEntryTag,
    pub dir_val: Dir?,
    pub file_val: File?,

    pub static fn fromDir(d: Dir): DirEntry {
        return DirEntry{ .tag = .dir, .dir_val = d, .file_val = null };
    }

    pub static fn fromFile(f: File): DirEntry {
        return DirEntry{ .tag = .file, .dir_val = null, .file_val = f };
    }

    pub fn path(): []const u8 {
        if (_.tag == .dir) {
            return _.dir_val.?.path();
        }
        return _.file_val.?.path();
    }

    pub fn asDir(): (*const Dir)? {
        if (_.tag == .dir and _.dir_val != null) {
            return &_.dir_val.?;
        }
        return null;
    }

    pub fn asFile(): (*const File)? {
        if (_.tag == .file and _.file_val != null) {
            return &_.file_val.?;
        }
        return null;
    }

    pub fn children(): []const DirEntry {
        if (_.tag == .dir and _.dir_val != null) {
            return _.dir_val.?.entries();
        }
        return &.{};
    }
}

pub struct FileIterator {
    pub items: []const DirEntry,
    pub index: usize,

    pub fn next(*_): (*const File)? {
        while (_.index < _.items.len) {
            const idx = _.index;
            _.index += 1;
            if (f := _.items[idx].asFile()) {
                return f;
            }
        }
        return null;
    }
}

pub struct SubDirIterator {
    pub items: []const DirEntry,
    pub index: usize,

    pub fn next(*_): (*const Dir)? {
        while (_.index < _.items.len) {
            const idx = _.index;
            _.index += 1;
            if (d := _.items[idx].asDir()) {
                return d;
            }
        }
        return null;
    }
}

pub struct Globs {
    pub allocator: std.mem.Allocator,
    pub stack: std.ArrayListUnmanaged(*const DirEntry),
    pub pattern: []const u8,

    pub static fn init(allocator: std.mem.Allocator, pattern: []const u8, root: *const Dir): !Globs {
        let stack = ManagedVec<*const DirEntry>.init(allocator);
        const root_entries = root.entries();
        let i: usize = 0;
        while (i < root_entries.len) {
            try stack.push(&root_entries[i]);
            i += 1;
        }
        return Globs{
            .allocator = allocator,
            .stack = stack,
            .pattern = pattern,
        };
    }

    pub fn deinit(*_) {
        _.stack.deinit(_.allocator);
    }

    pub fn next(*_): !((*const DirEntry)?) {
        while (_.stack.items.len > 0) {
            const item = _.stack.pop().?;
            const kids = item.children();
            let i: usize = 0;
            while (i < kids.len) {
                try _.stack.append(_.allocator, &kids[i]);
                i += 1;
            }
            if (Glob.match(_.pattern, item.path())) {
                return item;
            }
        }
        return null;
    }
}

pub struct Dir {
    pub dir_path: []const u8,
    pub dir_entries: []const DirEntry,

    pub static fn new(dir_path: []const u8, dir_entries: []const DirEntry): Dir {
        return Dir{
            .dir_path = dir_path,
            .dir_entries = dir_entries,
        };
    }

    pub fn path(): []const u8 {
        return _.dir_path;
    }

    pub fn entries(): []const DirEntry {
        return _.dir_entries;
    }

    pub fn files(): FileIterator {
        return FileIterator{
            .items = _.dir_entries,
            .index = 0,
        };
    }

    pub fn dirs(): SubDirIterator {
        return SubDirIterator{
            .items = _.dir_entries,
            .index = 0,
        };
    }

    pub fn getEntry(target_path: []const u8): (*const DirEntry)? {
        let i: usize = 0;
        while (i < _.dir_entries.len) {
            const entry = &_.dir_entries[i];
            if (std.mem.eql(u8, entry.path(), target_path)) {
                return entry;
            }
            if (d := entry.asDir()) {
                if (nested := d.getEntry(target_path)) {
                    return nested;
                }
            }
            i += 1;
        }
        return null;
    }

    pub fn getFile(target_path: []const u8): (*const File)? {
        if (entry := _.getEntry(target_path)) {
            return entry.asFile();
        }
        return null;
    }

    pub fn getDir(target_path: []const u8): (*const Dir)? {
        if (entry := _.getEntry(target_path)) {
            return entry.asDir();
        }
        return null;
    }

    pub fn contains(target_path: []const u8): bool {
        return _.getEntry(target_path) != null;
    }

    pub fn find(allocator: std.mem.Allocator, glob_pattern: []const u8): !Globs {
        if (glob_pattern.len == 0) {
            return IncludeDirError.InvalidPattern;
        }
        return Globs.init(allocator, glob_pattern, _);
    }

    pub fn collectFiles(allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(*const File)): !void {
        let i: usize = 0;
        while (i < _.dir_entries.len) {
            const entry = &_.dir_entries[i];
            if (f := entry.asFile()) {
                try out.append(allocator, f);
            } else if (d := entry.asDir()) {
                try d.collectFiles(allocator, out);
            }
            i += 1;
        }
    }

    pub fn extract(allocator: std.mem.Allocator, base_path: []const u8): !void {
        const io = std.Io.Threaded.global_single_threaded.io();
        let i: usize = 0;
        while (i < _.dir_entries.len) {
            const entry = &_.dir_entries[i];
            const parts: [2][]const u8 = .{ base_path, entry.path() };
            const full_path = try std.fs.path.join(allocator, &parts);
            defer { unsafe { allocator.free(full_path); } }
            if (d := entry.asDir()) {
                try std.Io.Dir.createDirPath(.cwd(), io, full_path);
                try d.extract(allocator, base_path);
            } else if (f := entry.asFile()) {
                if (parent := std.fs.path.dirname(full_path)) {
                    try std.Io.Dir.createDirPath(.cwd(), io, parent);
                }
                const file = try std.Io.Dir.createFile(.cwd(), io, full_path, .{});
                defer file.close(io);
                try file.writeStreamingAll(io, f.contents());
            }
            i += 1;
        }
    }
}
