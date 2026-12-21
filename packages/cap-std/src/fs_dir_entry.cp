// Capability-based DirEntry and ReadDir wrappers (mirrors cap-std/src/fs/dir_entry.rs & read_dir.rs).
const std = @import("std");
import {
    CapDirHandle,
    DirEntry,
    FileType,
    Metadata,
    OpenOptions,
    ReadDir,
    metadata as primMetadata,
    open as primOpen,
    openDir as primOpenDir,
    readDir as primReadDir,
    symlinkMetadata as primSymlinkMetadata,
} from "cap-primitives";
import { File } from "./fs_file.cp";

/// Entry returned by `CapReadDir` (mirrors `cap_std::fs::DirEntry`).
pub struct CapDirEntry {
    allocator: std.mem.Allocator;
    parent_dir: CapDirHandle;
    parent_rel: []const u8;
    inner: DirEntry;

    pub fn fileName(): []const u8 {
        return _.inner.fileName();
    }

    pub fn fileType(): FileType {
        return _.inner.fileType();
    }

    fn fullRelAlloc(allocator: std.mem.Allocator): ([]u8)! {
        if (std.mem.eql(u8, _.parent_rel, ".")) {
            return unsafe { allocator.dupe(u8, _.inner.fileName()) };
        }
        return std.fmt.allocPrint(allocator, "{s}/{s}", .{ _.parent_rel, _.inner.fileName() });
    }

    /// Open this entry as a read-only `File`.
    pub fn open(): File! {
        const rel = try _.fullRelAlloc(_.allocator);
        defer { unsafe { _.allocator.free(rel); } }
        const h = try primOpen(_.allocator, _.parent_dir, rel, OpenOptions.readOnly());
        return File.fromHandle(h);
    }

    /// Open this entry as a `File` with custom `OpenOptions`.
    pub fn openWith(options: OpenOptions): File! {
        const rel = try _.fullRelAlloc(_.allocator);
        defer { unsafe { _.allocator.free(rel); } }
        const h = try primOpen(_.allocator, _.parent_dir, rel, options);
        return File.fromHandle(h);
    }

    /// Open this entry as a subdirectory `CapDirHandle`.
    pub fn openDirHandle(): CapDirHandle! {
        const rel = try _.fullRelAlloc(_.allocator);
        defer { unsafe { _.allocator.free(rel); } }
        return primOpenDir(_.allocator, _.parent_dir, rel);
    }

    /// Query metadata for this entry without following symlinks (`symlink_metadata`).
    pub fn metadata(): Metadata! {
        const rel = try _.fullRelAlloc(_.allocator);
        defer { unsafe { _.allocator.free(rel); } }
        return primSymlinkMetadata(_.allocator, _.parent_dir, rel);
    }

    /// Query metadata for this entry following symlinks.
    pub fn followMetadata(): Metadata! {
        const rel = try _.fullRelAlloc(_.allocator);
        defer { unsafe { _.allocator.free(rel); } }
        return primMetadata(_.allocator, _.parent_dir, rel);
    }
}

/// Iterator over entries in a capability `Dir` (mirrors `cap_std::fs::ReadDir`).
pub struct CapReadDir {
    allocator: std.mem.Allocator;
    parent_dir: CapDirHandle;
    parent_rel: []u8;
    inner: ReadDir;

    pub static fn init(allocator: std.mem.Allocator, parent_dir: CapDirHandle, rel_path: []const u8): CapReadDir! {
        const rel_dup = try unsafe { allocator.dupe(u8, rel_path) };
        errdefer { unsafe { allocator.free(rel_dup); } }
        const rd = try primReadDir(allocator, parent_dir, rel_path);
        return .{
            .allocator = allocator,
            .parent_dir = parent_dir,
            .parent_rel = rel_dup,
            .inner = rd,
        };
    }

    pub fn deinit(*_) {
        _.inner.deinit();
        unsafe { _.allocator.free(_.parent_rel); }
    }

    pub fn next(*_): CapDirEntry? {
        const ent = _.inner.next() orelse return null;
        return .{
            .allocator = _.allocator,
            .parent_dir = _.parent_dir,
            .parent_rel = _.parent_rel,
            .inner = ent,
        };
    }

    pub fn len(): usize {
        return _.inner.len();
    }

    pub fn remaining(): usize {
        return _.inner.remaining();
    }

    pub fn reset(*_) {
        _.inner.reset();
    }
}
