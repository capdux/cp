// Filesystem crawlers for metro-file-map@0.88.1:
// - Node recursive filesystem crawler (port of src/crawlers/node/index.js)
// - Watchman query planner, capability checker, and response processor
//   (ports of src/crawlers/watchman/index.js, planQuery.js, lib/checkWatchmanCapabilities.js).

const std = @import("std");
import { OwnedBytes } from "cap:col";

import {
    FileMetaData,
    FileEntry,
    FileMapError,
    hasAllowedExtension,
} from "./constants.cp";
import {
    RootPathUtils,
    normalizePathSeparatorsToPosix,
    sortStrings,
} from "./pathUtils.cp";
import { TreeFS } from "./treeFs.cp";
import { CacheClockEntry } from "./cacheManager.cp";

pub struct CrawlOptions {
    pub root_dir: []const u8 = "/",
    pub roots: []const []const u8 = &.{},
    pub extensions: []const []const u8 = &.{},
    pub ignore_substrings: []const []const u8 = &.{},
    pub enable_symlinks: bool = false,
    pub include_symlinks_in_files: bool = true,
    pub compute_sha1: bool = false,
    pub force_node_filesystem_api: bool = false,
}

pub struct CrawlStats {
    pub dirs_visited: usize = 0;
    pub files_scanned: usize = 0;
    pub files_matched: usize = 0;
    pub files_reused_from_cache: usize = 0;
    pub symlinks_found: usize = 0;
    pub ignored_entries: usize = 0;
    pub removed_files: usize = 0;
}

pub struct CrawlResult {
    pub changed_files: []FileEntry = &.{};
    pub removed_files: [][]u8 = &.{};
    pub clocks: []CacheClockEntry = &.{};
    pub stats: CrawlStats = CrawlStats{},
}

/// Check if a path matches any configured ignore substring (e.g. `node_modules/.cache`, `.git`).
pub fn isPathIgnored(path: []const u8, ignore_substrings: []const []const u8): bool {
    for (pat of ignore_substrings) {
        if (pat.len > 0 && std.mem.indexOf(u8, path, pat) != null) return true;
    }
    return false;
}

/// Walk a single directory recursively on disk, collecting matching FileEntry records.
fn walkDirectoryRecursive(
    allocator: std.mem.Allocator,
    path_utils: *const RootPathUtils,
    abs_dir: []const u8,
    opts: CrawlOptions,
    previous_fs: (*const TreeFS)?,
    seen_normals: *std.StringHashMap(bool),
    changed_out: *std.ArrayList(FileEntry),
    stats: *CrawlStats,
)! {
    const io = std.Io.Threaded.global_single_threaded.io();
    let dir = std.Io.Dir.openDir(.cwd(), io, abs_dir, .{ .iterate = true }) catch return;
    defer dir.close(io);
    stats.dirs_visited += 1;

    let it = dir.iterate();
    while (entry := it.next(io) catch null) {
        const name = entry.name;
        if (std.mem.eql(u8, name, ".") || std.mem.eql(u8, name, "..")) continue;

        const child_abs = if (std.mem.eql(u8, abs_dir, "/"))
            try std.fmt.allocPrint(allocator, "/{s}", .{name})
        else
            try std.fmt.allocPrint(allocator, "{s}/{s}", .{ abs_dir, name });
        defer { unsafe { allocator.free(child_abs); } }

        if (isPathIgnored(child_abs, opts.ignore_substrings)) {
            stats.ignored_entries += 1;
            continue;
        }

        switch (entry.kind) {
            .directory => {
                try walkDirectoryRecursive(
                    allocator,
                    path_utils,
                    child_abs,
                    opts,
                    previous_fs,
                    seen_normals,
                    changed_out,
                    stats,
                );
            },
            .sym_link => {
                if (!opts.enable_symlinks) {
                    stats.ignored_entries += 1;
                    continue;
                }
                stats.symlinks_found += 1;
                stats.files_scanned += 1;
                let link_buf: [4096]u8 = undefined;
                const link_len = dir.readLink(io, name, &link_buf) catch continue;
                const target = link_buf[0..link_len];
                const norm = try path_utils.absoluteToNormal(allocator, child_abs);
                try seen_normals.put(norm, true);

                const st = dir.statFile(io, name, .{}) catch null;
                const mtime: i64 = if (s := st) @intCast(@divTrunc(s.mtime.nanoseconds, 1_000_000)) else 0;
                const size: u64 = if (s := st) s.size else 0;
                const target_owned = try unsafe { allocator.dupe(u8, target) };

                if (pfs := previous_fs) {
                    if (prev_meta := pfs.files.get(norm)) {
                        if (prev_meta.mtime == mtime && prev_meta.symlink_target != null && std.mem.eql(u8, prev_meta.symlink_target.?, target_owned)) {
                            stats.files_reused_from_cache += 1;
                            unsafe { allocator.free(target_owned); }
                            continue;
                        }
                    }
                }
                stats.files_matched += 1;
                try changed_out.append(allocator, FileEntry{
                    path: norm,
                    meta: FileMetaData{
                        mtime: mtime,
                        size: size,
                        visited: false,
                        symlink_target: target_owned,
                    },
                });
            },
            .file => {
                stats.files_scanned += 1;
                if (!hasAllowedExtension(name, opts.extensions)) {
                    stats.ignored_entries += 1;
                    continue;
                }
                const st = dir.statFile(io, name, .{}) catch continue;
                const mtime: i64 = @intCast(@divTrunc(st.mtime.nanoseconds, 1_000_000));
                const size: u64 = st.size;
                const norm = try path_utils.absoluteToNormal(allocator, child_abs);
                try seen_normals.put(norm, true);

                if (pfs := previous_fs) {
                    if (prev_meta := pfs.files.get(norm)) {
                        if (prev_meta.mtime == mtime && prev_meta.size == size && prev_meta.symlink_target == null) {
                            stats.files_reused_from_cache += 1;
                            continue;
                        }
                    }
                }
                stats.files_matched += 1;
                try changed_out.append(allocator, FileEntry{
                    path: norm,
                    meta: FileMetaData{
                        mtime: mtime,
                        size: size,
                        visited: false,
                    },
                });
            },
            else => {
                stats.ignored_entries += 1;
            },
        }
    }
}

/// Crawl configured root directories using the native OS filesystem APIs
/// (exact port of `src/crawlers/node/index.js`).
pub fn nodeCrawl(
    allocator: std.mem.Allocator,
    opts: CrawlOptions,
    previous_fs: (*const TreeFS)?,
): CrawlResult! {
    let path_utils = try RootPathUtils.init(allocator, opts.root_dir);
    defer path_utils.deinit(allocator);

    let seen_normals = std.StringHashMap(bool).init(allocator);
    defer seen_normals.deinit();

    let changed = std.ArrayList(FileEntry).empty;
    errdefer changed.deinit(allocator);

    let stats = CrawlStats{};
    if (opts.roots.len == 0) {
        try walkDirectoryRecursive(
            allocator,
            &path_utils,
            path_utils.root_dir,
            opts,
            previous_fs,
            &seen_normals,
            &changed,
            &stats,
        );
    } else {
        for (r of opts.roots) {
            const abs_root = if (r.len > 0 && r[0] == '/')
                try normalizePathSeparatorsToPosix(allocator, r)
            else
                try path_utils.normalToAbsolute(allocator, r);
            defer { unsafe { allocator.free(abs_root); } }
            try walkDirectoryRecursive(
                allocator,
                &path_utils,
                abs_root,
                opts,
                previous_fs,
                &seen_normals,
                &changed,
                &stats,
            );
        }
    }

    // Detect removed files compared to previous_fs
    let removed = std.ArrayList([]u8).empty;
    errdefer removed.deinit(allocator);
    if (pfs := previous_fs) {
        let it = pfs.files.keyIterator();
        while (k := it.next()) {
            if (!seen_normals.contains(k.*)) {
                try removed.append(allocator, try unsafe { allocator.dupe(u8, k.*) });
                stats.removed_files += 1;
            }
        }
    }

    return CrawlResult{
        changed_files: try changed.toOwnedSlice(allocator),
        removed_files: try removed.toOwnedSlice(allocator),
        clocks: try unsafe { allocator.alloc(CacheClockEntry, 0) },
        stats: stats,
    };
}

// ============================================================================
// Watchman capability checking, query planning, and response processing
// ============================================================================

pub struct WatchmanCapabilityRequirement {
    pub required: []const []const u8 = &.{},
    pub optional: []const []const u8 = &.{},
}

pub struct WatchmanCapabilityReport {
    pub version: []const u8 = "",
    pub all_required_supported: bool = true,
    pub missing_required: [][]const u8 = &.{},
    pub supports_clock_spec: bool = false,
    pub supports_glob_generator: bool = false,
    pub supports_sha1_field: bool = false,
    pub supports_symlink_target: bool = false,
}

/// Evaluate Watchman server capabilities against Metro's requirements
/// (port of `src/lib/checkWatchmanCapabilities.js`).
pub fn checkWatchmanCapabilities(
    allocator: std.mem.Allocator,
    server_version: []const u8,
    supported_caps: []const []const u8,
    req: WatchmanCapabilityRequirement,
): WatchmanCapabilityReport! {
    let missing = std.ArrayList([]const u8).empty;
    errdefer missing.deinit(allocator);

    for (r of req.required) {
        let found = false;
        for (sc of supported_caps) {
            if (std.mem.eql(u8, sc, r)) { found = true; break; }
        }
        if (!found) try missing.append(allocator, r);
    }

    let has_clock = false;
    let has_glob = false;
    let has_sha1 = false;
    let has_sym = false;
    for (sc of supported_caps) {
        if (std.mem.eql(u8, sc, "clock-sync-timeout") || std.mem.eql(u8, sc, "cmd-clock")) has_clock = true;
        if (std.mem.eql(u8, sc, "glob_generator")) has_glob = true;
        if (std.mem.eql(u8, sc, "field-content.sha1hex")) has_sha1 = true;
        if (std.mem.eql(u8, sc, "field-symlink_target")) has_sym = true;
    }

    const all_ok = missing.items.len == 0;
    return WatchmanCapabilityReport{
        version: server_version,
        all_required_supported: all_ok,
        missing_required: try missing.toOwnedSlice(allocator),
        supports_clock_spec: has_clock,
        supports_glob_generator: has_glob,
        supports_sha1_field: has_sha1,
        supports_symlink_target: has_sym,
    };
}

pub struct WatchmanQueryPlanInput {
    pub since: ([]const u8)? = null,
    pub extensions: []const []const u8 = &.{},
    pub directory_filters: []const []const u8 = &.{},
    pub include_sha1: bool = false,
    pub include_symlinks: bool = false,
    pub relative_root: ([]const u8)? = null,
}

pub struct WatchmanQueryPlan {
    pub query_json: []u8 = &.{},
    pub uses_since_clock: bool = false,
    pub field_count: usize = 0,
}

/// Build a structured Watchman JSON query specification (port of `src/crawlers/watchman/planQuery.js`).
pub fn planWatchmanQuery(
    allocator: std.mem.Allocator,
    input: WatchmanQueryPlanInput,
): WatchmanQueryPlan! {
    let out = OwnedBytes.init(allocator);

    try out.appendSlice("{\"fields\":[\"name\",\"exists\",\"mtime_ms\",\"size\",\"type\"");
    let fields: usize = 5;
    if (input.include_sha1) {
        try out.appendSlice(",\"content.sha1hex\"");
        fields += 1;
    }
    if (input.include_symlinks) {
        try out.appendSlice(",\"symlink_target\"");
        fields += 1;
    }
    try out.appendByte(']');

    if (rr := input.relative_root) {
        if (rr.len > 0) {
            const rr_str = try std.fmt.allocPrint(allocator, ",\"relative_root\":\"{s}\"", .{rr});
            defer { unsafe { allocator.free(rr_str); } }
            try out.appendSlice(rr_str);
        }
    }

    let uses_since = false;
    if (s := input.since) {
        if (s.len > 0) {
            uses_since = true;
            const s_str = try std.fmt.allocPrint(allocator, ",\"since\":\"{s}\"", .{s});
            defer { unsafe { allocator.free(s_str); } }
            try out.appendSlice(s_str);
        }
    }

    // Build expression: ["allof", ["anyof", ["type","f"], ["type","l"]], ["suffix", [...]]]
    try out.appendSlice(",\"expression\":[\"allof\",");
    if (input.include_symlinks) {
        try out.appendSlice("[\"anyof\",[\"type\",\"f\"],[\"type\",\"l\"]]");
    } else {
        try out.appendSlice("[\"type\",\"f\"]");
    }

    if (input.extensions.len > 0) {
        try out.appendSlice(",[\"anyof\"");
        for (ext of input.extensions) {
            const e_str = try std.fmt.allocPrint(allocator, ",[\"suffix\",\"{s}\"]", .{ext});
            defer { unsafe { allocator.free(e_str); } }
            try out.appendSlice(e_str);
        }
        try out.appendByte(']');
    }

    if (input.directory_filters.len > 0) {
        try out.appendSlice(",[\"anyof\"");
        for (df of input.directory_filters) {
            const d_str = try std.fmt.allocPrint(allocator, ",[\"dirname\",\"{s}\"]", .{df});
            defer { unsafe { allocator.free(d_str); } }
            try out.appendSlice(d_str);
        }
        try out.appendByte(']');
    }

    try out.appendSlice("]}");
    return WatchmanQueryPlan{
        query_json: try out.toOwnedSlice(),
        uses_since_clock: uses_since,
        field_count: fields,
    };
}

pub struct WatchmanFileRecord {
    pub name: []const u8 = "";
    pub exists: bool = true,
    pub mtime_ms: i64 = 0,
    pub size: u64 = 0,
    pub file_type: u8 = 'f', // 'f' = file, 'l' = symlink, 'd' = dir
    pub sha1hex: ([]const u8)? = null,
    pub symlink_target: ([]const u8)? = null,
}

pub struct WatchmanResponse {
    pub clock: []const u8 = "",
    pub is_fresh_instance: bool = false,
    pub warning: ([]const u8)? = null,
    pub files: []const WatchmanFileRecord = &.{},
}

/// Process a Watchman query response into a normalized CrawlResult (port of `src/crawlers/watchman/index.js`).
pub fn processWatchmanResponse(
    allocator: std.mem.Allocator,
    watch_root: []const u8,
    response: WatchmanResponse,
    opts: CrawlOptions,
    previous_fs: (*const TreeFS)?,
): CrawlResult! {
    let path_utils = try RootPathUtils.init(allocator, opts.root_dir);
    defer path_utils.deinit(allocator);

    let changed = std.ArrayList(FileEntry).empty;
    errdefer changed.deinit(allocator);
    let removed = std.ArrayList([]u8).empty;
    errdefer removed.deinit(allocator);
    let seen = std.StringHashMap(bool).init(allocator);
    defer seen.deinit();

    let stats = CrawlStats{};

    for (rec of response.files) {
        stats.files_scanned += 1;
        const norm = try path_utils.relativeToNormal(allocator, rec.name);
        if (isPathIgnored(norm, opts.ignore_substrings)) {
            stats.ignored_entries += 1;
            unsafe { allocator.free(norm); }
            continue;
        }
        if (!rec.exists) {
            try removed.append(allocator, norm);
            stats.removed_files += 1;
            continue;
        }
        if (rec.file_type == 'l' && !opts.enable_symlinks) {
            stats.ignored_entries += 1;
            unsafe { allocator.free(norm); }
            continue;
        }
        if (rec.file_type == 'f' && !hasAllowedExtension(norm, opts.extensions)) {
            stats.ignored_entries += 1;
            unsafe { allocator.free(norm); }
            continue;
        }

        try seen.put(norm, true);
        if (rec.file_type == 'l') stats.symlinks_found += 1;

        let sha_copy: ([]const u8)? = null;
        if (sh := rec.sha1hex) sha_copy = try unsafe { allocator.dupe(u8, sh) };
        let sym_copy: ([]const u8)? = null;
        if (sy := rec.symlink_target) sym_copy = try unsafe { allocator.dupe(u8, sy) };

        stats.files_matched += 1;
        try changed.append(allocator, FileEntry{
            path: norm,
            meta: FileMetaData{
                mtime: rec.mtime_ms,
                size: rec.size,
                visited: false,
                sha1: sha_copy,
                symlink_target: sym_copy,
            },
        });
    }

    // On a fresh Watchman instance, any previously known file absent from response was deleted
    if (response.is_fresh_instance) {
        if (pfs := previous_fs) {
            let it = pfs.files.keyIterator();
            while (k := it.next()) {
                if (!seen.contains(k.*)) {
                    try removed.append(allocator, try unsafe { allocator.dupe(u8, k.*) });
                    stats.removed_files += 1;
                }
            }
        }
    }

    let clocks = try unsafe { allocator.alloc(CacheClockEntry, 1) };
    clocks[0] = CacheClockEntry{
        root: try unsafe { allocator.dupe(u8, watch_root) },
        clock: try unsafe { allocator.dupe(u8, response.clock) },
    };

    return CrawlResult{
        changed_files: try changed.toOwnedSlice(allocator),
        removed_files: try removed.toOwnedSlice(allocator),
        clocks: clocks,
        stats: stats,
    };
}
