// Abstract filesystem for Cargo.toml auto-discovery & workspace resolution
// 1:1 port of crates.io/cargo_toml@1.0.1 src/afs.rs

const std = @import("std");
import { CargoTomlError } from "./error.cp";
import { StringList } from "./types.cp";

fn getGlobalIo(): std.Io {
    return std.Io.Threaded.global_single_threaded.io();
}

/// Normalize a relative path by stripping leading `./`, leading `/`, and trailing `/`.
pub fn trimRelPath(p: []const u8): []const u8 {
    let s = p;
    while (s.len >= 2 && s[0] == '.' && s[1] == '/') { s = s[2..]; }
    while (s.len > 0 && s[0] == '/') { s = s[1..]; }
    while (s.len > 0 && s[s.len - 1] == '/') { s = s[0 .. s.len - 1]; }
    if (std.mem.eql(u8, s, ".")) return "";
    return s;
}

/// Join two POSIX-style paths cleanly without duplicate `/`.
pub fn joinPath(alloc: std.mem.Allocator, base: []const u8, rel: []const u8): ![]u8 {
    if (base.len == 0 || std.mem.eql(u8, base, ".")) return try unsafe { alloc.dupe(u8, rel) };
    if (rel.len == 0 || std.mem.eql(u8, rel, ".")) return try unsafe { alloc.dupe(u8, base) };
    if (rel[0] == '/') return try unsafe { alloc.dupe(u8, rel) };
    let trimmed = base;
    while (trimmed.len > 1 && trimmed[trimmed.len - 1] == '/') {
        trimmed = trimmed[0 .. trimmed.len - 1];
    }
    if (trimmed.len == 1 && trimmed[0] == '/') return try std.fmt.allocPrint(alloc, "/{s}", .{ rel });
    return try std.fmt.allocPrint(alloc, "{s}/{s}", .{ trimmed, rel });
}

/// Return the parent directory of a path, or `null` if none exists.
pub fn parentPath(p: []const u8): ([]const u8)? {
    if (p.len == 0) return null;
    let end = p.len;
    while (end > 1 && p[end - 1] == '/') { end -= 1; }
    const trimmed = p[0..end];
    if (std.mem.eql(u8, trimmed, "/")) return null;
    if (slash := std.mem.lastIndexOfScalar(u8, trimmed, '/')) {
        return if (slash == 0) "/" else trimmed[0..slash];
    }
    return "";
}

/// Return the final path component (file name) of a path, or `null` if empty.
pub fn fileNameOf(p: []const u8): ([]const u8)? {
    if (p.len == 0) return null;
    let end = p.len;
    while (end > 0 && p[end - 1] == '/') { end -= 1; }
    if (end == 0) return null;
    const trimmed = p[0..end];
    if (slash := std.mem.lastIndexOfScalar(u8, trimmed, '/')) return trimmed[slash + 1 ..];
    return trimmed;
}

/// Result of reading a root workspace `Cargo.toml` file from an `AbstractFilesystem`.
pub struct WorkspaceRawResult {
    content: []u8 = "",
    base_path: []u8 = "",

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.content.len > 0) { unsafe { alloc.free(_.content); } _.content = ""; }
        if (_.base_path.len > 0) { unsafe { alloc.free(_.base_path); } _.base_path = ""; }
    }
}

/// Set of entry names inside a single directory.
pub struct FileNameSet {
    names: StringList = StringList.init(),

    pub static fn init(): FileNameSet { return FileNameSet {}; }
    pub fn len(): usize { return _.names.len(); }
    pub fn isEmpty(): bool { return _.names.isEmpty(); }
    pub fn slice(): []const []const u8 { return _.names.slice(); }
    pub fn insert(*_, alloc: std.mem.Allocator, name: []const u8): ! { * = try _.names.pushUnique(alloc, name); }
    pub fn contains(name: []const u8): bool { return _.names.contains(name); }

    pub fn get(name: []const u8): ([]const u8)? {
        for (n of _.names.slice()) {
            if (std.mem.eql(u8, n, name)) return n;
        }
        return null;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) { _.names.deinit(alloc); }
}

/// Real OS filesystem implementation of `AbstractFilesystem`.
pub struct FsFilesystem {
    root_path: []const u8 = ".",

    pub static fn init(root: []const u8): FsFilesystem {
        return FsFilesystem { root_path: if (root.len == 0) "." else root };
    }

    pub fn fileNamesIn(alloc: std.mem.Allocator, rel_path: []const u8): !FileNameSet {
        const io = getGlobalIo();
        const target = if (rel_path.len == 0)
            try unsafe { alloc.dupe(u8, _.root_path) }
        else
            try joinPath(alloc, _.root_path, rel_path);
        defer { unsafe { alloc.free(target); } }

        let dir = std.Io.Dir.openDir(.cwd(), io, target, .{ .iterate = true }) catch {
            return CargoTomlError.NotFound;
        };
        defer dir.close(io);

        let out = FileNameSet.init();
        errdefer out.deinit(alloc);
        let it = dir.iterate();
        while (entry := it.next(io) catch null) {
            try out.insert(alloc, entry.name);
        }
        return out;
    }

    pub fn readFile(alloc: std.mem.Allocator, file_path: []const u8): ![]u8 {
        return std.Io.Dir.readFileAlloc(.cwd(), getGlobalIo(), file_path, alloc, @enumFromInt(16 * 1024 * 1024)) catch {
            return CargoTomlError.Io;
        };
    }

    pub fn readRootWorkspaceRaw(alloc: std.mem.Allocator, rel_path_hint: ([]const u8)?): !WorkspaceRawResult {
        if (hint := rel_path_hint) {
            const ws_dir = try joinPath(alloc, _.root_path, hint);
            errdefer { unsafe { alloc.free(ws_dir); } }
            const toml_path = try joinPath(alloc, ws_dir, "Cargo.toml");
            defer { unsafe { alloc.free(toml_path); } }
            const data = _.readFile(alloc, toml_path) catch return CargoTomlError.Workspace;
            return WorkspaceRawResult { content: data, base_path: ws_dir };
        }
        let cur_opt = parentPath(_.root_path);
        while (cur := cur_opt) {
            const toml_path = try joinPath(alloc, cur, "Cargo.toml");
            defer { unsafe { alloc.free(toml_path); } }
            if (data := _.readFile(alloc, toml_path) catch null) {
                if (std.mem.indexOf(u8, data, "[workspace]") != null) {
                    return WorkspaceRawResult { content: data, base_path: try unsafe { alloc.dupe(u8, cur) } };
                }
                unsafe { alloc.free(data); }
            }
            if (cur.len == 0 || std.mem.eql(u8, cur, "/")) break;
            cur_opt = parentPath(cur);
        }
        return CargoTomlError.NotFound;
    }
}

/// Alias matching upstream `cargo_toml::Filesystem`.
pub type Filesystem = FsFilesystem;

pub struct MemoryFileEntry {
    path: []const u8 = "",
    content: []const u8 = "",
}

/// Deterministic in-memory virtual filesystem for auto-discovery & workspace testing.
pub struct MemoryFilesystem {
    files: std.ArrayList(MemoryFileEntry) = .empty,
    workspace_toml: ([]const u8)? = null,
    workspace_base_path: []const u8 = "",

    pub static fn init(): MemoryFilesystem { return MemoryFilesystem {}; }

    pub fn addFile(*_, alloc: std.mem.Allocator, rel_path: []const u8, content: []const u8): ! {
        const norm = trimRelPath(rel_path);
        for (*e of _.files.items) {
            if (std.mem.eql(u8, e.path, norm)) {
                if (e.content.len > 0) unsafe { alloc.free(e.content); }
                e.content = try unsafe { alloc.dupe(u8, content) };
                return;
            }
        }
        const p_dup = try unsafe { alloc.dupe(u8, norm) };
        errdefer { unsafe { alloc.free(p_dup); } }
        const c_dup = try unsafe { alloc.dupe(u8, content) };
        errdefer { unsafe { alloc.free(c_dup); } }
        try _.files.append(alloc, MemoryFileEntry { path: p_dup, content: c_dup });
    }

    pub fn addEmptyFile(*_, alloc: std.mem.Allocator, rel_path: []const u8): ! {
        try _.addFile(alloc, rel_path, "");
    }

    pub fn setRootWorkspace(*_, alloc: std.mem.Allocator, base_path: []const u8, content: []const u8): ! {
        if (old := _.workspace_toml) { if (old.len > 0) unsafe { alloc.free(old); } _.workspace_toml = null; }
        if (_.workspace_base_path.len > 0) { unsafe { alloc.free(_.workspace_base_path); } _.workspace_base_path = ""; }
        _.workspace_toml = try unsafe { alloc.dupe(u8, content) };
        _.workspace_base_path = try unsafe { alloc.dupe(u8, base_path) };
    }

    pub fn fileNamesIn(alloc: std.mem.Allocator, rel_path: []const u8): !FileNameSet {
        const norm_dir = trimRelPath(rel_path);
        let out = FileNameSet.init();
        errdefer out.deinit(alloc);
        let found_dir = norm_dir.len == 0;

        for (e of _.files.items) {
            if (norm_dir.len == 0) {
                if (slash := std.mem.indexOfScalar(u8, e.path, '/')) {
                    try out.insert(alloc, e.path[0..slash]);
                } else if (e.path.len > 0) {
                    try out.insert(alloc, e.path);
                }
            } else if (e.path.len > norm_dir.len &&
                std.mem.startsWith(u8, e.path, norm_dir) &&
                e.path[norm_dir.len] == '/')
            {
                found_dir = true;
                const rest = e.path[norm_dir.len + 1 ..];
                if (slash := std.mem.indexOfScalar(u8, rest, '/')) {
                    try out.insert(alloc, rest[0..slash]);
                } else if (rest.len > 0) {
                    try out.insert(alloc, rest);
                }
            }
        }
        if (!found_dir) {
            out.deinit(alloc);
            return CargoTomlError.NotFound;
        }
        return out;
    }

    pub fn readRootWorkspaceRaw(alloc: std.mem.Allocator, rel_path_hint: ([]const u8)?): !WorkspaceRawResult {
        * = rel_path_hint;
        if (ws := _.workspace_toml) {
            const c_dup = try unsafe { alloc.dupe(u8, ws) };
            errdefer { unsafe { alloc.free(c_dup); } }
            return WorkspaceRawResult { content: c_dup, base_path: try unsafe { alloc.dupe(u8, _.workspace_base_path) } };
        }
        return CargoTomlError.NotFound;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*e of _.files.items) {
            if (e.path.len > 0) unsafe { alloc.free(e.path); }
            if (e.content.len > 0) unsafe { alloc.free(e.content); }
        }
        _.files.deinit(alloc);
        if (ws := _.workspace_toml) { if (ws.len > 0) unsafe { alloc.free(ws); } _.workspace_toml = null; }
        if (_.workspace_base_path.len > 0) { unsafe { alloc.free(_.workspace_base_path); } _.workspace_base_path = ""; }
    }
}

pub enum AbstractFilesystemKind { Os, Memory }

/// Unified abstract filesystem wrapping either `FsFilesystem` or `MemoryFilesystem`.
pub struct AbstractFilesystem {
    kind: AbstractFilesystemKind = .Os,
    os_fs: FsFilesystem = FsFilesystem {},
    mem_fs: (*const MemoryFilesystem)? = null,

    pub static fn fromOs(fs: FsFilesystem): AbstractFilesystem {
        return AbstractFilesystem { kind: .Os, os_fs: fs };
    }

    pub static fn fromMemory(fs: *const MemoryFilesystem): AbstractFilesystem {
        return AbstractFilesystem { kind: .Memory, mem_fs: fs };
    }

    pub fn fileNamesIn(alloc: std.mem.Allocator, rel_path: []const u8): !FileNameSet {
        return switch (_.kind) {
            .Os => try _.os_fs.fileNamesIn(alloc, rel_path),
            .Memory => if (m := _.mem_fs) try m.fileNamesIn(alloc, rel_path) else CargoTomlError.NotFound,
        };
    }

    pub fn readRootWorkspaceRaw(alloc: std.mem.Allocator, rel_path_hint: ([]const u8)?): !WorkspaceRawResult {
        return switch (_.kind) {
            .Os => try _.os_fs.readRootWorkspaceRaw(alloc, rel_path_hint),
            .Memory => if (m := _.mem_fs) try m.readRootWorkspaceRaw(alloc, rel_path_hint) else CargoTomlError.NotFound,
        };
    }
}
