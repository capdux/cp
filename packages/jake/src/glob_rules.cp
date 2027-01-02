import { Glob } from "cap:glob";
import { trim } from "cap:ascii";
import { joinPath, extname, dirname, basename } from "./file_utils.cp";
import { ArchiveFormat } from "./package_task.cp";
const std = @import("std");

import { ManagedVec, OwnedBytes } from "cap:col";

/// Pattern rule supporting directory-prefixed `%` stems such as `build/%.o` <- `src/%.c`.
pub struct StemRule {
    pub target_prefix: []u8 = "",
    pub target_suffix: []u8 = "",
    pub source_prefix: []u8 = "",
    pub source_suffix: []u8 = "",

    pub static fn parse(allocator: std.mem.Allocator, target_pat: []const u8, source_pat: []const u8): !StemRule {
        let t_pre: []const u8 = "";
        let t_suf: []const u8 = target_pat;
        if (pct := std.mem.indexOfScalar(u8, target_pat, '%')) {
            t_pre = target_pat[0..pct];
            t_suf = target_pat[pct + 1 ..];
        }
        let s_pre: []const u8 = "";
        let s_suf: []const u8 = source_pat;
        if (pct := std.mem.indexOfScalar(u8, source_pat, '%')) {
            s_pre = source_pat[0..pct];
            s_suf = source_pat[pct + 1 ..];
        }
        return StemRule{
            target_prefix: try unsafe { allocator.dupe(u8, t_pre) },
            target_suffix: try unsafe { allocator.dupe(u8, t_suf) },
            source_prefix: try unsafe { allocator.dupe(u8, s_pre) },
            source_suffix: try unsafe { allocator.dupe(u8, s_suf) },
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.target_prefix.len > 0) unsafe { allocator.free(_.target_prefix); }
        if (_.target_suffix.len > 0) unsafe { allocator.free(_.target_suffix); }
        if (_.source_prefix.len > 0) unsafe { allocator.free(_.source_prefix); }
        if (_.source_suffix.len > 0) unsafe { allocator.free(_.source_suffix); }
    }

    /// Extract the `%` stem from `target_path` if it matches this rule.
    pub fn matchStem(target_path: []const u8): ([]const u8)? {
        if (target_path.len < _.target_prefix.len + _.target_suffix.len) return null;
        if (!std.mem.startsWith(u8, target_path, _.target_prefix)) return null;
        if (!std.mem.endsWith(u8, target_path, _.target_suffix)) return null;
        return target_path[_.target_prefix.len .. target_path.len - _.target_suffix.len];
    }

    /// Substitute the matched stem into the source pattern (`build/foo/bar.o` -> `src/foo/bar.c`).
    pub fn resolveSource(allocator: std.mem.Allocator, target_path: []const u8): !([]u8)? {
        const stem = _.matchStem(target_path) orelse return null;
        return try std.fmt.allocPrint(allocator, "{s}{s}{s}", .{ _.source_prefix, stem, _.source_suffix });
    }
}

/// Check if a path matches a Unix glob pattern (reusing `cap:glob`).
pub fn matchesGlob(pattern: []const u8, path: []const u8): bool {
    return Glob.match(pattern, path);
}

/// Swap a file path's extension (e.g. `src/main.cp` + `.o` -> `src/main.o`).
pub fn replaceExtension(allocator: std.mem.Allocator, path: []const u8, new_ext: []const u8): ![]u8 {
    const ext = extname(path);
    const stem = if (ext.len > 0) path[0 .. path.len - ext.len] else path;
    return try std.fmt.allocPrint(allocator, "{s}{s}", .{ stem, new_ext });
}

/// Rebase a list of file paths from `from_dir` to `to_dir`, optionally changing extension.
pub fn rebasePaths(
    allocator: std.mem.Allocator,
    paths: []const []const u8,
    from_dir: []const u8,
    to_dir: []const u8,
    new_ext: ([]const u8)?,
): ![][]u8 {
    let out = try unsafe { allocator.alloc([]u8, paths.len) };
    let built: usize = 0;
    errdefer {
        for (i of 0..built) unsafe { allocator.free(out[@as(usize, @intCast(i))]); }
        unsafe { allocator.free(out); }
    }
    const clean_from = if (from_dir.len > 0 && from_dir[from_dir.len - 1] == '/') from_dir[0 .. from_dir.len - 1] else from_dir;
    for (i of 0..paths.len) {
        const idx = @as(usize, @intCast(i));
        let rel = paths[idx];
        if (clean_from.len > 0 && std.mem.startsWith(u8, rel, clean_from)) {
            rel = rel[clean_from.len..];
            if (rel.len > 0 && rel[0] == '/') rel = rel[1..];
        }
        const rebased = try joinPath(allocator, to_dir, rel);
        if (ext := new_ext) {
            defer { unsafe { allocator.free(rebased); } }
            out[idx] = try replaceExtension(allocator, rebased, ext);
        } else {
            out[idx] = rebased;
        }
        built += 1;
    }
    return out;
}

// ============================================================================
// Tar / Archive Command Builder (matching lib/package_task.js)
// ============================================================================

pub struct TarCommandOptions {
    pub format: ArchiveFormat = ArchiveFormat.TarGz,
    pub archive_path: []const u8 = "",
    pub root_dir: []const u8 = "",
    pub base_dir: []const u8 = "pkg",
    pub exclude_vcs: bool = true,
}

pub fn buildArchiveCommand(allocator: std.mem.Allocator, opts: TarCommandOptions): ![]u8 {
    const flags: []const u8 = switch (opts.format) {
        .Tar => "-cf",
        .TarGz => "-zcf",
        .TarBz2 => "-jcf",
        .Zip => "-qr",
    };
    if (opts.format == ArchiveFormat.Zip) {
        return try std.fmt.allocPrint(allocator, "cd {s} && zip {s} {s} {s}", .{
            opts.base_dir,
            flags,
            opts.archive_path,
            opts.root_dir,
        });
    }
    if (opts.exclude_vcs) {
        return try std.fmt.allocPrint(allocator, "tar -C {s} --exclude=.git {s} {s} {s}", .{
            opts.base_dir,
            flags,
            opts.archive_path,
            opts.root_dir,
        });
    }
    return try std.fmt.allocPrint(allocator, "tar -C {s} {s} {s} {s}", .{
        opts.base_dir,
        flags,
        opts.archive_path,
        opts.root_dir,
    });
}

// ============================================================================
// Build Manifest Serializer (key=hash persistence for incremental builds)
// ============================================================================

pub struct ManifestEntry {
    pub path: []u8 = "",
    pub digest: []u8 = "",
}

pub struct BuildManifest {
    pub entries: ManagedVec<ManifestEntry> = ManagedVec<ManifestEntry>.init(std.heap.page_allocator),

    pub static fn init(): BuildManifest {
        return BuildManifest{ entries: ManagedVec<ManifestEntry>.init(std.heap.page_allocator) };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (e of _.entries.items) {
            unsafe { allocator.free(e.path); }
            unsafe { allocator.free(e.digest); }
        }
        _.entries.deinit();
    }

    pub fn set(*_, allocator: std.mem.Allocator, path: []const u8, digest: []const u8): !void {
        if (_.entries.buf.len == 0) _.entries.alloc = allocator;
        for (i of 0.._.entries.items.len) {
            const idx = @as(usize, @intCast(i));
            if (std.mem.eql(u8, _.entries.items[idx].path, path)) {
                unsafe { allocator.free(_.entries.items[idx].digest); }
                _.entries.items[idx].digest = try unsafe { allocator.dupe(u8, digest) };
                return;
            }
        }
        const p = try unsafe { allocator.dupe(u8, path) };
        errdefer { unsafe { allocator.free(p); } }
        const d = try unsafe { allocator.dupe(u8, digest) };
        try _.entries.push(ManifestEntry{ path: p, digest: d });
    }

    pub fn get(path: []const u8): ([]const u8)? {
        for (e of _.entries.items) {
            if (std.mem.eql(u8, e.path, path)) return e.digest;
        }
        return null;
    }

    pub fn serialize(allocator: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(allocator);
        for (e of _.entries.items) {
            try out.appendSlice(e.path);
            try out.appendByte('=');
            try out.appendSlice(e.digest);
            try out.appendByte('\n');
        }
        return try out.toOwnedSlice();
    }

    pub static fn parse(allocator: std.mem.Allocator, raw: []const u8): !BuildManifest {
        let m = BuildManifest.init();
        errdefer m.deinit(allocator);
        let it = std.mem.splitScalar(u8, raw, '\n');
        while (line := it.next()) {
            const t = trim(line);
            if (t.len == 0 || t[0] == '#') continue;
            if (eq := std.mem.indexOfScalar(u8, t, '=')) {
                try m.set(allocator, t[0..eq], t[eq + 1 ..]);
            }
        }
        return m;
    }
}
