// Directory wrapper mirroring ts-morph's `Directory` class over InMemoryFileSystemHost.
import { strEq } from "cap:ascii";
import { TsMorphErr } from "./errors.cp";
import {
    InMemoryFileSystemHost, RuntimeDirEntry, standardizePath, resolvePath, joinPaths,
    getDirName, getBaseName as vfsBaseName, isPathAncestor, getRelativePath, getRelativePathAsModuleSpecifier,
} from "./vfs.cp";
const std = @import("std");

/// Wrapper representing a directory in a ts-morph Project's virtual file system.
pub struct Directory {
    fs: *InMemoryFileSystemHost,
    path: string,

    pub fn getPath(): string {
        return _.path;
    }

    pub fn getBaseName(): string {
        return vfsBaseName(_.path);
    }

    pub fn getParentPath(): string? {
        if (strEq(_.path, "/")) return null;
        return getDirName(_.path);
    }

    pub fn getParent(): Directory? {
        if (p := _.getParentPath()) {
            return Directory{ fs: _.fs, path: p };
        }
        return null;
    }

    pub fn exists(): bool {
        return _.fs.directoryExistsSync(_.path);
    }

    pub fn isAncestorOf(other_path: string): bool {
        return isPathAncestor(_.path, other_path);
    }

    pub fn isDescendantOf(other_path: string): bool {
        return isPathAncestor(other_path, _.path);
    }

    /// List immediate child directory paths.
    pub fn getChildDirectoryPaths(alloc: std.mem.Allocator): ![][]u8 {
        const entries = try _.fs.readDirSync(alloc, _.path);
        defer { unsafe { alloc.free(entries); } }
        let out = std.ArrayListUnmanaged([]u8).empty;
        errdefer {
            for (p of out.items) unsafe { alloc.free(p); }
            out.deinit(alloc);
        }
        for (e of entries) {
            if (e.is_directory) {
                const full = try joinPaths(alloc, _.path, e.name);
                try out.append(alloc, full);
            }
        }
        return try out.toOwnedSlice(alloc);
    }

    /// List immediate child file paths.
    pub fn getChildFilePaths(alloc: std.mem.Allocator): ![][]u8 {
        const entries = try _.fs.readDirSync(alloc, _.path);
        defer { unsafe { alloc.free(entries); } }
        let out = std.ArrayListUnmanaged([]u8).empty;
        errdefer {
            for (p of out.items) unsafe { alloc.free(p); }
            out.deinit(alloc);
        }
        for (e of entries) {
            if (e.is_file) {
                const full = try joinPaths(alloc, _.path, e.name);
                try out.append(alloc, full);
            }
        }
        return try out.toOwnedSlice(alloc);
    }

    /// List all descendant file paths recursively under this directory.
    pub fn getDescendantFilePaths(alloc: std.mem.Allocator): ![]string {
        const all_files = try _.fs.getAllFilePaths(alloc);
        defer { unsafe { alloc.free(all_files); } }
        let out = std.ArrayListUnmanaged(string).empty;
        errdefer out.deinit(alloc);
        for (fp of all_files) {
            if (isPathAncestor(_.path, fp)) {
                try out.append(alloc, fp);
            }
        }
        return try out.toOwnedSlice(alloc);
    }

    /// List all descendant directory paths recursively under this directory.
    pub fn getDescendantDirectoryPaths(alloc: std.mem.Allocator): ![]string {
        const all_dirs = try _.fs.getAllDirectoryPaths(alloc);
        defer { unsafe { alloc.free(all_dirs); } }
        let out = std.ArrayListUnmanaged(string).empty;
        errdefer out.deinit(alloc);
        for (dp of all_dirs) {
            if (isPathAncestor(_.path, dp)) {
                try out.append(alloc, dp);
            }
        }
        return try out.toOwnedSlice(alloc);
    }

    /// Create a child directory at `relative_or_abs_path`.
    pub fn createDirectory(alloc: std.mem.Allocator, relative_or_abs_path: string): []u8! {
        const target = try resolvePath(alloc, _.path, relative_or_abs_path);
        errdefer { unsafe { alloc.free(target); } }
        try _.fs.mkdirSync(target);
        return target;
    }

    /// Create or overwrite a file under this directory in the VFS.
    pub fn writeFile(alloc: std.mem.Allocator, relative_or_abs_path: string, content: string): []u8! {
        const target = try resolvePath(alloc, _.path, relative_or_abs_path);
        errdefer { unsafe { alloc.free(target); } }
        try _.fs.writeFileSync(target, content);
        return target;
    }

    /// Copy this directory tree to `dest_path`.
    pub fn copy(alloc: std.mem.Allocator, dest_path: string): []u8! {
        const resolved = try resolvePath(alloc, getDirName(_.path), dest_path);
        errdefer { unsafe { alloc.free(resolved); } }
        try _.fs.copySync(_.path, resolved);
        return resolved;
    }

    /// Move this directory tree to `dest_path`.
    pub fn move(alloc: std.mem.Allocator, dest_path: string): []u8! {
        const resolved = try resolvePath(alloc, getDirName(_.path), dest_path);
        errdefer { unsafe { alloc.free(resolved); } }
        try _.fs.moveSync(_.path, resolved);
        return resolved;
    }

    /// Delete this directory and all its contents from the VFS.
    pub fn delete(): !void {
        try _.fs.deleteSync(_.path);
    }

    /// Compute relative path from this directory to `target_path`.
    pub fn getRelativePathTo(alloc: std.mem.Allocator, target_path: string): string! {
        return try getRelativePath(alloc, _.path, target_path);
    }

    /// Compute TypeScript module specifier from this directory to `target_file_path`.
    pub fn getRelativePathAsModuleSpecifierTo(alloc: std.mem.Allocator, target_file_path: string): string! {
        const dummy_from = try joinPaths(alloc, _.path, "__dummy__.ts");
        defer { unsafe { alloc.free(dummy_from); } }
        return try getRelativePathAsModuleSpecifier(alloc, dummy_from, target_file_path);
    }
}
