// Hierarchical in-memory TreeFS for metro-file-map@0.88.1 (port of src/lib/TreeFS.js).
// Supports O(depth) hierarchical lookup, symlink resolution with cycle detection,
// bulk mutations, incremental diffs, glob/substring file matching, and directory listing.

const std = @import("std");
import { ManagedVec } from "cap:col";

import { FileMetaData, FileEntry, FileSystemDelta, FileMapError } from "./constants.cp";
import { RootPathUtils, dirnamePosix, basenamePosix, sortStrings, cleanPosixPath } from "./pathUtils.cp";

pub const MAX_SYMLINK_DEPTH: usize = 32;

pub enum LookupKind {
    Missing = 0,
    File = 1,
    Directory = 2,
}

pub struct LookupResult {
    pub exists: bool = false;
    pub kind: LookupKind = LookupKind.Missing;
    pub real_path: ([]u8)? = null;
    pub meta: FileMetaData? = null;
}

pub struct MatchFilesOptions {
    pub extensions: []const []const u8 = &.{},
    pub recursive: bool = true,
    pub follow_symlinks: bool = false,
    pub prefix_filter: ([]const u8)? = null,
    pub substring_filter: ([]const u8)? = null,
}

pub struct TreeFSStats {
    pub file_count: usize = 0;
    pub symlink_count: usize = 0;
    pub dir_count: usize = 0;
}

/// Simple glob matcher supporting `*`, `?`, and `**` path wildcards.
pub fn matchGlob(pattern: []const u8, text: []const u8): bool {
    let pi: usize = 0;
    let ti: usize = 0;
    let star_pi: usize? = null;
    let star_ti: usize = 0;

    while (ti < text.len) {
        if (pi < pattern.len && pattern[pi] == '*') {
            // Collapse consecutive `*`
            while (pi < pattern.len && pattern[pi] == '*') : (pi += 1) {}
            star_pi = pi;
            star_ti = ti;
        } else if (pi < pattern.len && (pattern[pi] == '?' || pattern[pi] == text[ti])) {
            pi += 1;
            ti += 1;
        } else if (sp := star_pi) {
            star_ti += 1;
            ti = star_ti;
            pi = sp;
        } else {
            return false;
        }
    }
    while (pi < pattern.len && pattern[pi] == '*') : (pi += 1) {}
    return pi == pattern.len;
}

pub struct TreeFS {
    pub allocator: std.mem.Allocator = undefined;
    pub path_utils: RootPathUtils = RootPathUtils{},
    pub files: std.StringHashMap(FileMetaData) = undefined;
    pub dirs: std.StringHashMap(usize) = undefined;
    pub owned_strings: std.ArrayList([]u8) = std.ArrayList([]u8).empty;

    pub static fn init(allocator: std.mem.Allocator, root_dir: []const u8): TreeFS! {
        let tfs = TreeFS{
            allocator: allocator,
            path_utils: try RootPathUtils.init(allocator, root_dir),
            files: std.StringHashMap(FileMetaData).init(allocator),
            dirs: std.StringHashMap(usize).init(allocator),
            owned_strings: std.ArrayList([]u8).empty,
        };
        try tfs.dirs.put("", 0);
        return tfs;
    }

    pub fn deinit(*_) {
        _.files.deinit();
        _.dirs.deinit();
        for (s of _.owned_strings.items) unsafe { _.allocator.free(s); }
        _.owned_strings.deinit(_.allocator);
        _.path_utils.deinit(_.allocator);
    }

    fn intern(*_, s: []const u8): ([]const u8)! {
        const dup = try unsafe { _.allocator.dupe(u8, s) };
        try _.owned_strings.append(_.allocator, dup);
        return dup;
    }

    fn cloneMeta(*_, meta: FileMetaData): FileMetaData! {
        let id_s: []const u8 = "";
        if (meta.id.len > 0) id_s = try _.intern(meta.id);
        let deps_s: []const u8 = "";
        if (meta.dependencies.len > 0) deps_s = try _.intern(meta.dependencies);
        let sha_s: ([]const u8)? = null;
        if (sha := meta.sha1) sha_s = try _.intern(sha);
        let sym_s: ([]const u8)? = null;
        if (sym := meta.symlink_target) sym_s = try _.intern(sym);
        return FileMetaData{
            id: id_s,
            mtime: meta.mtime,
            size: meta.size,
            visited: meta.visited,
            dependencies: deps_s,
            sha1: sha_s,
            symlink_target: sym_s,
        };
    }

    fn registerParentDirs(*_, normal_path: []const u8)! {
        let cur = dirnamePosix(normal_path);
        while (cur.len > 0 && !std.mem.eql(u8, cur, "/")) {
            if (cnt_ptr := _.dirs.getPtr(cur)) {
                cnt_ptr.* += 1;
            } else {
                const key = try _.intern(cur);
                try _.dirs.put(key, 1);
            }
            const next = dirnamePosix(cur);
            if (std.mem.eql(u8, next, cur)) break;
            cur = next;
        }
    }

    fn unregisterParentDirs(*_, normal_path: []const u8) {
        let cur = dirnamePosix(normal_path);
        while (cur.len > 0 && !std.mem.eql(u8, cur, "/")) {
            if (cnt_ptr := _.dirs.getPtr(cur)) {
                if (cnt_ptr.* > 1) {
                    cnt_ptr.* -= 1;
                } else {
                    * = _.dirs.remove(cur);
                }
            }
            const next = dirnamePosix(cur);
            if (std.mem.eql(u8, next, cur)) break;
            cur = next;
        }
    }

    /// Add or update a file entry by normal (root-relative) or absolute path.
    pub fn addOrModify(*_, file_path: []const u8, meta: FileMetaData)! {
        const norm = try _.path_utils.relativeToNormal(_.allocator, file_path);
        defer { unsafe { _.allocator.free(norm); } }
        const cloned = try _.cloneMeta(meta);
        if (existing := _.files.getPtr(norm)) {
            existing.* = cloned;
        } else {
            const key = try _.intern(norm);
            try _.files.put(key, cloned);
            try _.registerParentDirs(key);
        }
    }

    /// Bulk insert or update a list of file entries.
    pub fn bulkAddOrModify(*_, entries: []const FileEntry)! {
        for (e of entries) {
            try _.addOrModify(e.path, e.meta);
        }
    }

    /// Remove a file from TreeFS; returns the removed metadata if it existed.
    pub fn remove(*_, file_path: []const u8): FileMetaData?! {
        const norm = try _.path_utils.relativeToNormal(_.allocator, file_path);
        defer { unsafe { _.allocator.free(norm); } }
        if (kv := _.files.fetchRemove(norm)) {
            _.unregisterParentDirs(norm);
            return kv.value;
        }
        return null;
    }

    /// Resolve a normal path following symlinks (up to MAX_SYMLINK_DEPTH).
    pub fn resolveRealNormal(allocator: std.mem.Allocator, start_normal: []const u8): ([]u8)! {
        let cur = try unsafe { allocator.dupe(u8, start_normal) };
        let depth: usize = 0;
        while (depth < MAX_SYMLINK_DEPTH) : (depth += 1) {
            if (fmeta := _.files.get(cur)) {
                if (sym := fmeta.symlink_target) {
                    const next = try _.path_utils.resolveSymlinkNormal(allocator, cur, sym);
                    unsafe { allocator.free(cur); }
                    cur = next;
                    continue;
                }
                return cur;
            }
            // Check symlinked ancestor directory prefixes
            let resolved_ancestor = false;
            let scan: usize = 0;
            while (scan < cur.len) : (scan += 1) {
                if (cur[scan] == '/') {
                    const prefix = cur[0..scan];
                    if (pmeta := _.files.get(prefix)) {
                        if (sym := pmeta.symlink_target) {
                            const target_prefix = try _.path_utils.resolveSymlinkNormal(allocator, prefix, sym);
                            defer { unsafe { allocator.free(target_prefix); } }
                            const rest = cur[scan + 1 ..];
                            const combined = if (target_prefix.len == 0)
                                try unsafe { allocator.dupe(u8, rest) }
                            else
                                try std.fmt.allocPrint(allocator, "{s}/{s}", .{ target_prefix, rest });
                            defer { unsafe { allocator.free(combined); } }
                            const cleaned = try cleanPosixPath(allocator, combined);
                            unsafe { allocator.free(cur); }
                            cur = cleaned;
                            resolved_ancestor = true;
                            break;
                        }
                    }
                }
            }
            if (!resolved_ancestor) return cur;
        }
        unsafe { allocator.free(cur); }
        return FileMapError.SymlinkLoop;
    }

    /// Look up a file or directory (following symlinks) and return rich LookupResult.
    pub fn lookup(allocator: std.mem.Allocator, file_path: []const u8): LookupResult! {
        const norm = try _.path_utils.relativeToNormal(allocator, file_path);
        defer { unsafe { allocator.free(norm); } }
        const real_norm = try _.resolveRealNormal(allocator, norm);
        defer { unsafe { allocator.free(real_norm); } }

        if (fmeta := _.files.get(real_norm)) {
            return LookupResult{
                exists: true,
                kind: LookupKind.File,
                real_path: try _.path_utils.normalToAbsolute(allocator, real_norm),
                meta: fmeta,
            };
        }
        if (_.dirs.contains(real_norm)) {
            return LookupResult{
                exists: true,
                kind: LookupKind.Directory,
                real_path: try _.path_utils.normalToAbsolute(allocator, real_norm),
                meta: null,
            };
        }
        return LookupResult{ exists: false, kind: LookupKind.Missing };
    }

    pub fn exists(file_path: []const u8): bool {
        const norm = _.path_utils.relativeToNormal(_.allocator, file_path) catch return false;
        defer { unsafe { _.allocator.free(norm); } }
        if (_.files.contains(norm) || _.dirs.contains(norm)) return true;
        const real = _.resolveRealNormal(_.allocator, norm) catch return false;
        defer { unsafe { _.allocator.free(real); } }
        return _.files.contains(real) || _.dirs.contains(real);
    }

    pub fn directoryExists(dir_path: []const u8): bool {
        const norm = _.path_utils.relativeToNormal(_.allocator, dir_path) catch return false;
        defer { unsafe { _.allocator.free(norm); } }
        return _.dirs.contains(norm);
    }

    pub fn getFileMeta(file_path: []const u8): FileMetaData? {
        const norm = _.path_utils.relativeToNormal(_.allocator, file_path) catch return null;
        defer { unsafe { _.allocator.free(norm); } }
        if (m := _.files.get(norm)) return m;
        const real = _.resolveRealNormal(_.allocator, norm) catch return null;
        defer { unsafe { _.allocator.free(real); } }
        return _.files.get(real);
    }

    pub fn getSha1(file_path: []const u8): ([]const u8)? {
        if (m := _.getFileMeta(file_path)) return m.sha1;
        return null;
    }

    pub fn getSize(file_path: []const u8): u64? {
        if (m := _.getFileMeta(file_path)) return m.size;
        return null;
    }

    pub fn getMtime(file_path: []const u8): i64? {
        if (m := _.getFileMeta(file_path)) return m.mtime;
        return null;
    }

    pub fn getModuleName(file_path: []const u8): ([]const u8)? {
        if (m := _.getFileMeta(file_path)) {
            if (m.id.len > 0) return m.id;
        }
        return null;
    }

    pub fn getRealPath(allocator: std.mem.Allocator, file_path: []const u8): ([]u8)?! {
        const res = try _.lookup(allocator, file_path);
        return res.real_path;
    }

    /// Return sorted list of all absolute file paths in TreeFS.
    pub fn getAllFiles(allocator: std.mem.Allocator): ([][]u8)! {
        let list = ManagedVec<[]const u8>.init(allocator);
        let it = _.files.keyIterator();
        while (k_ptr := it.next()) {
            try list.push(k_ptr.*);
        }
        sortStrings(list.items);
        let out = try unsafe { allocator.alloc([]u8, list.items.len) };
        let i: usize = 0;
        while (i < list.items.len) : (i += 1) {
            out[i] = try _.path_utils.normalToAbsolute(allocator, list.items[i]);
        }
        return out;
    }

    /// Return sorted list of all root-relative normal file paths in TreeFS.
    pub fn getAllNormalFiles(allocator: std.mem.Allocator): ([][]const u8)! {
        let list = std.ArrayList([]const u8).empty;
        errdefer list.deinit(allocator);
        let it = _.files.keyIterator();
        while (k_ptr := it.next()) {
            try list.append(allocator, k_ptr.*);
        }
        sortStrings(list.items);
        return list.toOwnedSlice(allocator);
    }

    /// List direct children (files and subdirectories) of `dir_path`.
    pub fn listDirectory(allocator: std.mem.Allocator, dir_path: []const u8): ([][]const u8)! {
        const norm = try _.path_utils.relativeToNormal(allocator, dir_path);
        defer { unsafe { allocator.free(norm); } }

        let seen = std.StringHashMap(bool).init(allocator);
        defer seen.deinit();
        let out = std.ArrayList([]const u8).empty;
        errdefer out.deinit(allocator);

        let it = _.files.keyIterator();
        while (k_ptr := it.next()) {
            const p = k_ptr.*;
            let rest: []const u8 = "";
            if (norm.len == 0) {
                rest = p;
            } else if (std.mem.startsWith(u8, p, norm) && p.len > norm.len && p[norm.len] == '/') {
                rest = p[norm.len + 1 ..];
            } else {
                continue;
            }
            const slash = std.mem.indexOfScalar(u8, rest, '/');
            const child = if (sl := slash) rest[0..sl] else rest;
            if (!seen.contains(child)) {
                try seen.put(child, true);
                try out.append(allocator, child);
            }
        }
        sortStrings(out.items);
        return out.toOwnedSlice(allocator);
    }

    /// Match files by glob pattern and optional prefix/extension/substring filters.
    pub fn matchFiles(
        allocator: std.mem.Allocator,
        glob_pattern: ([]const u8)?,
        opts: MatchFilesOptions,
    ): ([][]u8)! {
        let matched = ManagedVec<[]const u8>.init(allocator);

        let it = _.files.iterator();
        while (entry := it.next()) {
            const norm = entry.key_ptr.*;
            const meta = entry.value_ptr.*;
            if (!opts.follow_symlinks && meta.isSymlink()) continue;
            if (pref := opts.prefix_filter) {
                if (pref.len > 0 && !std.mem.startsWith(u8, norm, pref)) continue;
                if (!opts.recursive) {
                    const tail = if (pref.len > 0 && norm.len > pref.len && norm[pref.len] == '/') norm[pref.len + 1 ..] else norm;
                    if (std.mem.indexOfScalar(u8, tail, '/') != null) continue;
                }
            }
            if (sub := opts.substring_filter) {
                if (sub.len > 0 && std.mem.indexOf(u8, norm, sub) == null) continue;
            }
            if (opts.extensions.len > 0) {
                const dot = std.mem.lastIndexOfScalar(u8, norm, '.') orelse continue;
                const ext = norm[dot + 1 ..];
                let ok = false;
                for (allowed of opts.extensions) {
                    if (std.ascii.eqlIgnoreCase(ext, allowed)) { ok = true; break; }
                }
                if (!ok) continue;
            }
            if (pat := glob_pattern) {
                if (!matchGlob(pat, norm)) continue;
            }
            try matched.push(norm);
        }
        sortStrings(matched.items);
        let out = try unsafe { allocator.alloc([]u8, matched.items.len) };
        let i: usize = 0;
        while (i < matched.items.len) : (i += 1) {
            out[i] = try _.path_utils.normalToAbsolute(allocator, matched.items[i]);
        }
        return out;
    }

    /// Compute incremental delta between current TreeFS and a new list of FileEntries.
    pub fn getDifference(allocator: std.mem.Allocator, next_entries: []const FileEntry): FileSystemDelta! {
        let added = std.ArrayList(FileEntry).empty;
        let modified = std.ArrayList(FileEntry).empty;
        let removed = std.ArrayList([]const u8).empty;
        let seen = std.StringHashMap(bool).init(allocator);
        defer seen.deinit();

        for (e of next_entries) {
            const norm = try _.path_utils.relativeToNormal(allocator, e.path);
            try seen.put(norm, true);
            if (prev := _.files.get(norm)) {
                if (!prev.equals(e.meta)) {
                    try modified.append(allocator, FileEntry{ path: norm, meta: e.meta });
                }
            } else {
                try added.append(allocator, FileEntry{ path: norm, meta: e.meta });
            }
        }

        let it = _.files.keyIterator();
        while (k_ptr := it.next()) {
            if (!seen.contains(k_ptr.*)) {
                try removed.append(allocator, k_ptr.*);
            }
        }
        sortStrings(removed.items);

        return FileSystemDelta{
            added: try added.toOwnedSlice(allocator),
            modified: try modified.toOwnedSlice(allocator),
            removed: try removed.toOwnedSlice(allocator),
        };
    }

    pub fn getStats(): TreeFSStats {
        let syms: usize = 0;
        let it = _.files.valueIterator();
        while (v := it.next()) {
            if (v.isSymlink()) syms += 1;
        }
        return TreeFSStats{
            file_count: _.files.count(),
            symlink_count: syms,
            dir_count: _.dirs.count(),
        };
    }
}
