// UTF-8 strictly-validated capability filesystem handles (mirrors cap-std/src/fs_utf8/).
const std = @import("std");
import {
    AmbientAuthority,
    CapIoError,
    CapabilityRights,
    DirBuilder,
    FileType,
    Metadata,
    OpenOptions,
    Permissions,
    validateUtf8Path,
} from "cap-primitives";
import { File } from "./fs_file.cp";
import { Dir } from "./fs_dir.cp";
import { CapDirEntry, CapReadDir } from "./fs_dir_entry.cp";

/// UTF-8 variant of `File` (mirrors `cap_std::fs_utf8::File`).
pub struct Utf8File {
    inner: File;

    pub static fn fromFile(file: File): Utf8File {
        return .{ .inner = file };
    }

    pub static fn openAmbient(allocator: std.mem.Allocator, path: []const u8, auth: AmbientAuthority): Utf8File! {
        try validateUtf8Path(path);
        const f = try File.openAmbient(allocator, path, auth);
        return .{ .inner = f };
    }

    pub static fn createAmbient(allocator: std.mem.Allocator, path: []const u8, auth: AmbientAuthority): Utf8File! {
        try validateUtf8Path(path);
        const f = try File.createAmbient(allocator, path, auth);
        return .{ .inner = f };
    }

    pub static fn openAmbientWith(
        allocator: std.mem.Allocator,
        path: []const u8,
        options: OpenOptions,
        auth: AmbientAuthority,
    ): Utf8File! {
        try validateUtf8Path(path);
        const f = try File.openAmbientWith(allocator, path, options, auth);
        return .{ .inner = f };
    }

    pub fn close(*_) {
        _.inner.close();
    }

    pub fn intoStdCapFile(): File {
        return _.inner;
    }

    pub fn read(*_, buf: []u8): usize! {
        return _.inner.read(buf);
    }

    pub fn readExact(*_, buf: []u8): void! {
        return _.inner.readExact(buf);
    }

    pub fn readToEnd(*_, allocator: std.mem.Allocator, max_bytes: usize): ([]u8)! {
        return _.inner.readToEnd(allocator, max_bytes);
    }

    pub fn readToString(*_, allocator: std.mem.Allocator, max_bytes: usize): ([]u8)! {
        return _.inner.readToString(allocator, max_bytes);
    }

    pub fn write(*_, data: []const u8): usize! {
        return _.inner.write(data);
    }

    pub fn writeAll(*_, data: []const u8): void! {
        return _.inner.writeAll(data);
    }

    pub fn syncAll(*_): void! {
        return _.inner.syncAll();
    }

    pub fn syncData(*_): void! {
        return _.inner.syncData();
    }

    pub fn setLen(*_, size: u64): void! {
        return _.inner.setLen(size);
    }

    pub fn metadata(): Metadata! {
        return _.inner.metadata();
    }

    pub fn setPermissions(*_, perms: Permissions): void! {
        return _.inner.setPermissions(perms);
    }

    pub fn tryClone(): Utf8File! {
        const cloned = try _.inner.tryClone();
        return .{ .inner = cloned };
    }
}

/// UTF-8 variant of `CapDirEntry` (mirrors `cap_std::fs_utf8::DirEntry`).
pub struct Utf8DirEntry {
    inner: CapDirEntry;

    pub fn fileName(): ([]const u8)! {
        const name = _.inner.fileName();
        if (!std.unicode.utf8ValidateSlice(name)) {
            return CapIoError.InvalidData;
        }
        return name;
    }

    pub fn fileType(): FileType {
        return _.inner.fileType();
    }

    pub fn open(): Utf8File! {
        const f = try _.inner.open();
        return Utf8File.fromFile(f);
    }

    pub fn openWith(options: OpenOptions): Utf8File! {
        const f = try _.inner.openWith(options);
        return Utf8File.fromFile(f);
    }

    pub fn metadata(): Metadata! {
        return _.inner.metadata();
    }
}

/// UTF-8 variant of `CapReadDir` (mirrors `cap_std::fs_utf8::ReadDir`).
pub struct Utf8ReadDir {
    inner: CapReadDir;

    pub fn deinit(*_) {
        _.inner.deinit();
    }

    pub fn next(*_): Utf8DirEntry? {
        const ent = _.inner.next() orelse return null;
        return .{ .inner = ent };
    }

    pub fn len(): usize {
        return _.inner.len();
    }

    pub fn remaining(): usize {
        return _.inner.remaining();
    }
}

/// UTF-8 strictly-validated capability directory (mirrors `cap_std::fs_utf8::Dir`).
pub struct Utf8Dir {
    inner: Dir;

    pub static fn openAmbientDir(allocator: std.mem.Allocator, path: []const u8, auth: AmbientAuthority): Utf8Dir! {
        try validateUtf8Path(path);
        const d = try Dir.openAmbientDir(allocator, path, auth);
        return .{ .inner = d };
    }

    pub static fn fromDir(dir: Dir): Utf8Dir {
        return .{ .inner = dir };
    }

    pub fn close(*_) {
        _.inner.close();
    }

    pub fn tryClone(): Utf8Dir! {
        const d = try _.inner.tryClone();
        return .{ .inner = d };
    }

    pub fn tryCloneWithRights(allowed: CapabilityRights): Utf8Dir! {
        const d = try _.inner.tryCloneWithRights(allowed);
        return .{ .inner = d };
    }

    pub fn open(path: []const u8): Utf8File! {
        try validateUtf8Path(path);
        return Utf8File.fromFile(try _.inner.open(path));
    }

    pub fn openWith(path: []const u8, options: OpenOptions): Utf8File! {
        try validateUtf8Path(path);
        return Utf8File.fromFile(try _.inner.openWith(path, options));
    }

    pub fn create(path: []const u8): Utf8File! {
        try validateUtf8Path(path);
        return Utf8File.fromFile(try _.inner.create(path));
    }

    pub fn openDir(path: []const u8): Utf8Dir! {
        try validateUtf8Path(path);
        return .{ .inner = try _.inner.openDir(path) };
    }

    pub fn createDir(path: []const u8): void! {
        try validateUtf8Path(path);
        return _.inner.createDir(path);
    }

    pub fn createDirAll(path: []const u8): void! {
        try validateUtf8Path(path);
        return _.inner.createDirAll(path);
    }

    pub fn createDirWith(path: []const u8, builder: DirBuilder): void! {
        try validateUtf8Path(path);
        return _.inner.createDirWith(path, builder);
    }

    pub fn removeDir(path: []const u8): void! {
        try validateUtf8Path(path);
        return _.inner.removeDir(path);
    }

    pub fn removeDirAll(path: []const u8): void! {
        try validateUtf8Path(path);
        return _.inner.removeDirAll(path);
    }

    pub fn removeFile(path: []const u8): void! {
        try validateUtf8Path(path);
        return _.inner.removeFile(path);
    }

    pub fn rename(old_path: []const u8, to_dir: Utf8Dir, new_path: []const u8): void! {
        try validateUtf8Path(old_path);
        try validateUtf8Path(new_path);
        return _.inner.rename(old_path, to_dir.inner, new_path);
    }

    pub fn hardLink(old_path: []const u8, to_dir: Utf8Dir, new_path: []const u8): void! {
        try validateUtf8Path(old_path);
        try validateUtf8Path(new_path);
        return _.inner.hardLink(old_path, to_dir.inner, new_path);
    }

    pub fn symlink(original: []const u8, link_path: []const u8): void! {
        try validateUtf8Path(original);
        try validateUtf8Path(link_path);
        return _.inner.symlink(original, link_path);
    }

    pub fn readLink(path: []const u8): ([]u8)! {
        try validateUtf8Path(path);
        const target = try _.inner.readLink(path);
        errdefer { unsafe { _.inner.allocator.free(target); } }
        if (!std.unicode.utf8ValidateSlice(target)) {
            return CapIoError.InvalidData;
        }
        return target;
    }

    pub fn canonicalize(path: []const u8): ([]u8)! {
        try validateUtf8Path(path);
        const canon = try _.inner.canonicalize(path);
        errdefer { unsafe { _.inner.allocator.free(canon); } }
        if (!std.unicode.utf8ValidateSlice(canon)) {
            return CapIoError.InvalidData;
        }
        return canon;
    }

    pub fn copy(src_path: []const u8, to_dir: Utf8Dir, to_path: []const u8): u64! {
        try validateUtf8Path(src_path);
        try validateUtf8Path(to_path);
        return _.inner.copy(src_path, to_dir.inner, to_path);
    }

    pub fn metadata(path: []const u8): Metadata! {
        try validateUtf8Path(path);
        return _.inner.metadata(path);
    }

    pub fn symlinkMetadata(path: []const u8): Metadata! {
        try validateUtf8Path(path);
        return _.inner.symlinkMetadata(path);
    }

    pub fn dirMetadata(): Metadata! {
        return _.inner.dirMetadata();
    }

    pub fn setPermissions(path: []const u8, perms: Permissions): void! {
        try validateUtf8Path(path);
        return _.inner.setPermissions(path, perms);
    }

    pub fn readDir(path: []const u8): Utf8ReadDir! {
        try validateUtf8Path(path);
        return .{ .inner = try _.inner.readDir(path) };
    }

    pub fn entries(): Utf8ReadDir! {
        return .{ .inner = try _.inner.entries() };
    }

    pub fn exists(path: []const u8): bool {
        validateUtf8Path(path) catch return false;
        return _.inner.exists(path);
    }

    pub fn tryExists(path: []const u8): bool! {
        try validateUtf8Path(path);
        return _.inner.tryExists(path);
    }

    pub fn isFile(path: []const u8): bool {
        validateUtf8Path(path) catch return false;
        return _.inner.isFile(path);
    }

    pub fn isDir(path: []const u8): bool {
        validateUtf8Path(path) catch return false;
        return _.inner.isDir(path);
    }

    pub fn read(path: []const u8): ([]u8)! {
        try validateUtf8Path(path);
        return _.inner.read(path);
    }

    pub fn readToString(path: []const u8): ([]u8)! {
        try validateUtf8Path(path);
        return _.inner.readToString(path);
    }

    pub fn write(path: []const u8, contents: []const u8): void! {
        try validateUtf8Path(path);
        return _.inner.write(path, contents);
    }
}
