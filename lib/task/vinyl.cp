// Source: _ref/vinyl (https://github.com/gulpjs/vinyl, v3.0.1, MIT)
// ============================================================================
// lib/gulp/vinyl.cp — Virtual File Format (VinylFile) for cap:gulp
// ============================================================================

const std = @import("std");
import { ManagedVec } from "cap:col";

/// In-memory virtual file object modeled after Vinyl 3.x with zero-GC ownership.
pub struct VinylFile {
    pub cwd: []const u8 = ".",
    pub base: []const u8 = ".",
    pub path: []const u8 = "",
    pub contents: []u8 = &empty_vinyl_buf,
    pub has_contents: bool = false,
    pub is_dir: bool = false,
    pub symlink: ([]const u8)? = null,
    pub source_map: ([]const u8)? = null,
    pub stat_mtime: i128 = 0,
    pub stat_mode: u32 = 0o644,
    pub owns_contents: bool = false,
    pub owns_path: bool = false,
    pub owns_symlink: bool = false,
    pub owns_source_map: bool = false,
    pub history: ManagedVec<[]const u8> = ManagedVec<[]const u8>.init(std.heap.page_allocator),

    /// Create a new VinylFile referencing borrowed path and optional buffer contents.
    pub static fn init(cwd: []const u8, base: []const u8, file_path: []const u8): VinylFile {
        return VinylFile{
            .cwd = cwd,
            .base = base,
            .path = file_path,
            .contents = &empty_vinyl_buf,
            .has_contents = false,
            .is_dir = false,
            .symlink = null,
            .source_map = null,
            .stat_mtime = 0,
            .stat_mode = 0o644,
            .owns_contents = false,
            .owns_path = false,
            .owns_symlink = false,
            .owns_source_map = false,
            .history = ManagedVec<[]const u8>.init(std.heap.page_allocator),
        };
    }

    /// Create a VinylFile owning a freshly allocated copy of `data` and `file_path`.
    pub static fn initOwned(
        alloc: std.mem.Allocator,
        cwd: []const u8,
        base: []const u8,
        file_path: []const u8,
        data: []const u8,
    ): VinylFile! {
        const p_copy = unsafe { alloc.dupe(u8, file_path) }?;
        errdefer { unsafe { alloc.free(p_copy); } }
        const c_copy = unsafe { alloc.dupe(u8, data) }?;
        let f = VinylFile.init(cwd, base, p_copy);
        f.contents = c_copy;
        f.has_contents = true;
        f.owns_contents = true;
        f.owns_path = true;
        f.history = ManagedVec<[]const u8>.init(alloc);
        f.history.push(p_copy)?;
        return f;
    }

    /// Replace contents with a newly allocated copy of `new_data`.
    pub fn setContents(*_, alloc: std.mem.Allocator, new_data: []const u8): void! {
        const dup = unsafe { alloc.dupe(u8, new_data) }?;
        if (_.owns_contents && _.contents.len > 0) {
            unsafe { alloc.free(_.contents); }
        }
        _.contents = dup;
        _.has_contents = true;
        _.owns_contents = true;
    }

    /// Update file path and record previous paths in `history` (Vinyl spec).
    pub fn setPath(*_, alloc: std.mem.Allocator, new_path: []const u8): void! {
        const dup = unsafe { alloc.dupe(u8, new_path) }?;
        if (_.history.capacity() == 0) _.history.alloc = alloc;
        _.history.push(dup)?;
        _.path = dup;
        _.owns_path = true;
    }

    pub fn isBuffer(): bool {
        return _.has_contents && !_.is_dir;
    }

    pub fn isNull(): bool {
        return !_.has_contents;
    }

    pub fn isDirectory(): bool {
        return _.is_dir;
    }

    pub fn isSymbolic(): bool {
        return _.symlink != null;
    }

    /// Relative path from `base` to `path` (normalized with forward slashes).
    pub fn relative(): []const u8 {
        if (_.path.len == 0) return "";
        if (_.base.len == 0 || std.mem.eql(u8, _.base, ".")) {
            if (std.mem.startsWith(u8, _.path, "./")) return _.path[2..];
            return _.path;
        }
        const clean_base = std.mem.trimEnd(u8, _.base, "/");
        if (std.mem.startsWith(u8, _.path, clean_base)) {
            const rest = _.path[clean_base.len..];
            if (rest.len > 0 && rest[0] == '/') return rest[1..];
            return rest;
        }
        return _.path;
    }

    /// Directory portion of `path`.
    pub fn dirname(): []const u8 {
        if (idx := std.mem.lastIndexOfScalar(u8, _.path, '/')) {
            if (idx == 0) return "/";
            return _.path[0..idx];
        }
        return ".";
    }

    /// Filename including extension (e.g. "app.css").
    pub fn basename(): []const u8 {
        if (idx := std.mem.lastIndexOfScalar(u8, _.path, '/')) {
            return _.path[idx + 1 ..];
        }
        return _.path;
    }

    /// Extension including leading dot (e.g. ".css"), or "" if none.
    pub fn extname(): []const u8 {
        const base_name = _.basename();
        if (dot := std.mem.lastIndexOfScalar(u8, base_name, '.')) {
            if (dot == 0) return "";
            return base_name[dot..];
        }
        return "";
    }

    /// Filename without extension (e.g. "app").
    pub fn stem(): []const u8 {
        const base_name = _.basename();
        const ext = _.extname();
        return base_name[0 .. base_name.len - ext.len];
    }

    /// Replace file extension (e.g. `setExtname(alloc, ".min.css")`).
    pub fn setExtname(*_, alloc: std.mem.Allocator, new_ext: []const u8): void! {
        const old_ext = _.extname();
        const prefix = _.path[0 .. _.path.len - old_ext.len];
        const next_path = std.fmt.allocPrint(alloc, "{s}{s}", .{ prefix, new_ext })?;
        if (_.history.capacity() == 0) _.history.alloc = alloc;
        _.history.push(next_path)?;
        _.path = next_path;
        _.owns_path = true;
    }

    /// Set symlink target (owned copy).
    pub fn setSymlink(*_, alloc: std.mem.Allocator, target: []const u8): void! {
        const dup = unsafe { alloc.dupe(u8, target) }?;
        if (_.owns_symlink) {
            if (old := _.symlink) { unsafe { alloc.free(old); } }
        }
        _.symlink = dup;
        _.owns_symlink = true;
    }

    /// Attach SourceMap JSON string (owned copy).
    pub fn setSourceMap(*_, alloc: std.mem.Allocator, map_json: []const u8): void! {
        const dup = unsafe { alloc.dupe(u8, map_json) }?;
        if (_.owns_source_map) {
            if (old := _.source_map) { unsafe { alloc.free(old); } }
        }
        _.source_map = dup;
        _.owns_source_map = true;
    }

    /// Format a human-readable Vinyl debug string (e.g. `<VinylFile "styles/app.css" 128 B>`).
    pub fn inspect(alloc: std.mem.Allocator): []u8! {
        const rel = _.relative();
        if (sym := _.symlink) {
            return std.fmt.allocPrint(alloc, "<VinylFile \"{s}\" -> \"{s}\">", .{ rel, sym });
        }
        return std.fmt.allocPrint(alloc, "<VinylFile \"{s}\" {d} B>", .{ rel, _.contents.len });
    }

    /// Deep-clone this VinylFile (including contents buffer, symlink & source_map).
    pub fn clone(alloc: std.mem.Allocator): VinylFile! {
        let copy = VinylFile.initOwned(alloc, _.cwd, _.base, _.path, _.contents)?;
        copy.has_contents = _.has_contents;
        copy.is_dir = _.is_dir;
        if (sym := _.symlink) copy.setSymlink(alloc, sym)?;
        if (sm := _.source_map) copy.setSourceMap(alloc, sm)?;
        copy.stat_mtime = _.stat_mtime;
        copy.stat_mode = _.stat_mode;
        return copy;
    }

    /// Release owned buffers and history entries.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.owns_contents && _.contents.len > 0) {
            unsafe { alloc.free(_.contents); }
            _.contents = &empty_vinyl_buf;
            _.owns_contents = false;
        }
        if (_.owns_symlink) {
            if (sym := _.symlink) { unsafe { alloc.free(sym); } }
            _.symlink = null;
            _.owns_symlink = false;
        }
        if (_.owns_source_map) {
            if (sm := _.source_map) { unsafe { alloc.free(sm); } }
            _.source_map = null;
            _.owns_source_map = false;
        }
        for (h of _.history.items) {
            unsafe { alloc.free(h); }
        }
        _.history.deinit();
    }
}

let empty_vinyl_buf: [0]u8 = [];
