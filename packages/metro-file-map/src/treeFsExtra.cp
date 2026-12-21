// Extended TreeFS operations for metro-file-map@0.88.1 (completing src/lib/TreeFS.js):
// LinkStats, hierarchicalLookup, matchFilesWithContext, snapshot export/import,
// delta application, SHA-1 index lookup, case-insensitive lookup, and directory summaries.

const std = @import("std");
import { ManagedVec } from "cap:col";

import { FileMetaData, FileEntry, FileSystemDelta } from "./constants.cp";
import { dirnamePosix, basenamePosix, sortStrings, normalizePathSeparatorsToPosix } from "./pathUtils.cp";
import { TreeFS, LookupKind, MatchFilesOptions, matchGlob } from "./treeFs.cp";

pub enum LinkFileType {
    File = 0,
    Symlink = 1,
    Directory = 2,
    Missing = 3,
}

pub struct LinkStats {
    pub file_type: LinkFileType = LinkFileType.Missing;
    pub modified_time: i64 = 0;
    pub size: u64 = 0;
    pub is_symlink: bool = false;
    pub symlink_target: ([]const u8)? = null;
}

/// Return lstat-like metadata for a path without following the final symlink (port of `TreeFS.getLinkStats`).
pub fn getLinkStats(tfs: *const TreeFS, file_path: []const u8): LinkStats {
    const norm = tfs.path_utils.relativeToNormal(tfs.allocator, file_path) catch return LinkStats{};
    defer { unsafe { tfs.allocator.free(norm); } }

    if (fmeta := tfs.files.get(norm)) {
        return LinkStats{
            file_type: if (fmeta.isSymlink()) LinkFileType.Symlink else LinkFileType.File,
            modified_time: fmeta.mtime,
            size: fmeta.size,
            is_symlink: fmeta.isSymlink(),
            symlink_target: fmeta.symlink_target,
        };
    }
    if (tfs.dirs.contains(norm)) {
        return LinkStats{
            file_type: LinkFileType.Directory,
            modified_time: 0,
            size: 0,
            is_symlink: false,
        };
    }
    return LinkStats{};
}

pub struct HierarchicalLookupResult {
    pub found: bool = false;
    pub absolute_path: ([]u8)? = null;
    pub normal_path: ([]u8)? = null;
    pub matched_candidate: ([]const u8)? = null;
    pub levels_climbed: usize = 0;
}

/// Walk upward from `start_dir` toward `root_dir`, checking each candidate relative path
/// (e.g. `node_modules/react/package.json` or `package.json`) at every directory level
/// (port of `TreeFS.hierarchicalLookup`).
pub fn hierarchicalLookup(
    allocator: std.mem.Allocator,
    tfs: *const TreeFS,
    start_dir: []const u8,
    subpath: []const u8,
    candidates: []const []const u8,
): HierarchicalLookupResult! {
    let cur_norm = try tfs.path_utils.relativeToNormal(allocator, start_dir);
    defer { unsafe { allocator.free(cur_norm); } }

    let levels: usize = 0;
    while (true) {
        for (cand of candidates) {
            const full_sub = if (subpath.len > 0 && cand.len > 0)
                try std.fmt.allocPrint(allocator, "{s}/{s}", .{ subpath, cand })
            else if (subpath.len > 0)
                try unsafe { allocator.dupe(u8, subpath) }
            else
                try unsafe { allocator.dupe(u8, cand) };
            defer { unsafe { allocator.free(full_sub); } }

            const probe = if (cur_norm.len == 0)
                try unsafe { allocator.dupe(u8, full_sub) }
            else
                try std.fmt.allocPrint(allocator, "{s}/{s}", .{ cur_norm, full_sub });
            defer { unsafe { allocator.free(probe); } }

            const lk = try tfs.lookup(allocator, probe);
            if (lk.exists && lk.kind == LookupKind.File) {
                return HierarchicalLookupResult{
                    found: true,
                    absolute_path: lk.real_path,
                    normal_path: try unsafe { allocator.dupe(u8, probe) },
                    matched_candidate: cand,
                    levels_climbed: levels,
                };
            }
            if (rp := lk.real_path) unsafe { allocator.free(rp); }
        }

        if (cur_norm.len == 0 || std.mem.eql(u8, cur_norm, "/")) break;
        const parent = dirnamePosix(cur_norm);
        if (std.mem.eql(u8, parent, cur_norm)) break;
        const next_norm = try unsafe { allocator.dupe(u8, parent) };
        unsafe { allocator.free(cur_norm); }
        cur_norm = next_norm;
        levels += 1;
    }

    return HierarchicalLookupResult{ found: false, levels_climbed: levels };
}

pub struct ContextMatchOptions {
    pub context_root: []const u8 = "",
    pub glob_pattern: ([]const u8)? = null,
    pub recursive: bool = true,
    pub follow_symlinks: bool = false,
    pub extensions: []const []const u8 = &.{},
}

/// Match files relative to a `context_root` directory (port of `TreeFS.matchFilesWithContext`).
pub fn matchFilesWithContext(
    allocator: std.mem.Allocator,
    tfs: *const TreeFS,
    opts: ContextMatchOptions,
): ([][]u8)! {
    const ctx_norm = try tfs.path_utils.relativeToNormal(allocator, opts.context_root);
    defer { unsafe { allocator.free(ctx_norm); } }

    let matched = ManagedVec<[]const u8>.init(allocator);

    let it = tfs.files.iterator();
    while (entry := it.next()) {
        const norm = entry.key_ptr.*;
        const meta = entry.value_ptr.*;
        if (!opts.follow_symlinks && meta.isSymlink()) continue;

        let rel_to_ctx: []const u8 = "";
        if (ctx_norm.len == 0) {
            rel_to_ctx = norm;
        } else if (std.mem.startsWith(u8, norm, ctx_norm) && norm.len > ctx_norm.len && norm[ctx_norm.len] == '/') {
            rel_to_ctx = norm[ctx_norm.len + 1 ..];
        } else {
            continue;
        }

        if (!opts.recursive && std.mem.indexOfScalar(u8, rel_to_ctx, '/') != null) {
            continue;
        }

        if (opts.extensions.len > 0) {
            const dot = std.mem.lastIndexOfScalar(u8, rel_to_ctx, '.') orelse continue;
            const ext = rel_to_ctx[dot + 1 ..];
            let ok = false;
            for (allowed of opts.extensions) {
                if (std.ascii.eqlIgnoreCase(ext, allowed)) { ok = true; break; }
            }
            if (!ok) continue;
        }

        if (pat := opts.glob_pattern) {
            if (!matchGlob(pat, rel_to_ctx)) continue;
        }
        try matched.push(norm);
    }

    sortStrings(matched.items);
    let out = try unsafe { allocator.alloc([]u8, matched.items.len) };
    let i: usize = 0;
    while (i < matched.items.len) : (i += 1) {
        out[i] = try tfs.path_utils.normalToAbsolute(allocator, matched.items[i]);
    }
    return out;
}

/// Apply a precomputed FileSystemDelta (added, modified, removed) to a TreeFS instance.
pub fn applyDeltaToTreeFS(tfs: *TreeFS, delta: FileSystemDelta)! {
    for (rem of delta.removed) {
        * = try tfs.remove(rem);
    }
    for (a of delta.added) {
        try tfs.addOrModify(a.path, a.meta);
    }
    for (m of delta.modified) {
        try tfs.addOrModify(m.path, m.meta);
    }
}

/// Export all entries from a TreeFS into a sorted slice of FileEntry records.
pub fn exportTreeEntries(allocator: std.mem.Allocator, tfs: *const TreeFS): ([]FileEntry)! {
    const normals = try tfs.getAllNormalFiles(allocator);
    defer { unsafe { allocator.free(normals); } }

    let entries = try unsafe { allocator.alloc(FileEntry, normals.len) };
    let i: usize = 0;
    while (i < normals.len) : (i += 1) {
        entries[i] = FileEntry{
            path: normals[i],
            meta: tfs.files.get(normals[i]).?,
        };
    }
    return entries;
}

/// Find all files in TreeFS matching a specific SHA-1 hex digest.
pub fn findFilesBySha1(allocator: std.mem.Allocator, tfs: *const TreeFS, sha1_hex: []const u8): ([][]const u8)! {
    let out = std.ArrayList([]const u8).empty;
    errdefer out.deinit(allocator);

    let it = tfs.files.iterator();
    while (kv := it.next()) {
        if (sh := kv.value_ptr.sha1) {
            if (std.ascii.eqlIgnoreCase(sh, sha1_hex)) {
                try out.append(allocator, kv.key_ptr.*);
            }
        }
    }
    sortStrings(out.items);
    return out.toOwnedSlice(allocator);
}

/// Find all symlink paths whose resolved target starts with `target_prefix`.
pub fn findSymlinksTargeting(
    allocator: std.mem.Allocator,
    tfs: *const TreeFS,
    target_prefix: []const u8,
): ([][]const u8)! {
    let out = std.ArrayList([]const u8).empty;
    errdefer out.deinit(allocator);

    let it = tfs.files.iterator();
    while (kv := it.next()) {
        if (sym := kv.value_ptr.symlink_target) {
            const resolved = tfs.path_utils.resolveSymlinkNormal(allocator, kv.key_ptr.*, sym) catch continue;
            defer { unsafe { allocator.free(resolved); } }
            if (std.mem.startsWith(u8, resolved, target_prefix)) {
                try out.append(allocator, kv.key_ptr.*);
            }
        }
    }
    sortStrings(out.items);
    return out.toOwnedSlice(allocator);
}

/// Case-insensitive path lookup for cross-platform (macOS/Windows) compatibility checks.
pub fn resolveCaseInsensitivePath(tfs: *const TreeFS, normal_path: []const u8): ([]const u8)? {
    if (tfs.files.contains(normal_path)) return normal_path;
    let it = tfs.files.keyIterator();
    while (k := it.next()) {
        if (std.ascii.eqlIgnoreCase(k.*, normal_path)) return k.*;
    }
    return null;
}

pub struct DirectorySummary {
    pub dir_path: []const u8 = "";
    pub direct_files: usize = 0;
    pub total_files: usize = 0;
    pub total_bytes: u64 = 0;
    pub symlink_count: usize = 0;
}

/// Compute aggregate file count, byte size, and symlink count under `dir_path`.
pub fn computeDirectorySummary(tfs: *const TreeFS, dir_path: []const u8): DirectorySummary {
    const norm = tfs.path_utils.relativeToNormal(tfs.allocator, dir_path) catch return DirectorySummary{ dir_path: dir_path };
    defer { unsafe { tfs.allocator.free(norm); } }

    let summary = DirectorySummary{ dir_path: dir_path };
    let it = tfs.files.iterator();
    while (kv := it.next()) {
        const p = kv.key_ptr.*;
        const m = kv.value_ptr.*;
        let tail: []const u8 = "";
        if (norm.len == 0) {
            tail = p;
        } else if (std.mem.startsWith(u8, p, norm) && p.len > norm.len && p[norm.len] == '/') {
            tail = p[norm.len + 1 ..];
        } else {
            continue;
        }
        summary.total_files += 1;
        summary.total_bytes += m.size;
        if (m.isSymlink()) summary.symlink_count += 1;
        if (std.mem.indexOfScalar(u8, tail, '/') == null) {
            summary.direct_files += 1;
        }
    }
    return summary;
}

/// Filter all files in TreeFS by a list of extensions and return sorted normal paths.
pub fn findFilesByExtensions(
    allocator: std.mem.Allocator,
    tfs: *const TreeFS,
    extensions: []const []const u8,
): ([][]const u8)! {
    let out = std.ArrayList([]const u8).empty;
    errdefer out.deinit(allocator);

    let it = tfs.files.keyIterator();
    while (k := it.next()) {
        const norm = k.*;
        const dot = std.mem.lastIndexOfScalar(u8, norm, '.') orelse continue;
        const ext = norm[dot + 1 ..];
        for (allowed of extensions) {
            if (std.ascii.eqlIgnoreCase(ext, allowed)) {
                try out.append(allocator, norm);
                break;
            }
        }
    }
    sortStrings(out.items);
    return out.toOwnedSlice(allocator);
}

/// Rename a file inside TreeFS while preserving its metadata and updating parent directory refcounts.
pub fn renameFileInTreeFS(tfs: *TreeFS, old_path: []const u8, new_path: []const u8): bool! {
    const removed = try tfs.remove(old_path);
    if (fmeta := removed) {
        try tfs.addOrModify(new_path, fmeta);
        return true;
    }
    return false;
}
