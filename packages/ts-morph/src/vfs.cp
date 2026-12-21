// Virtual File System Host (InMemoryFileSystemHost), StandardizedFilePath utilities, and glob matching.
import { strEq } from "cap:ascii";
import { TsMorphErr } from "./errors.cp";
const std = @import("std");

import { ManagedVec, OwnedBytes } from "cap:col";

/// Entry type for directory listing matching ts-morph RuntimeDirEntry.
pub struct RuntimeDirEntry {
    name: string = "",
    is_file: bool = false,
    is_directory: bool = false,
    is_symlink: bool = false,
}

/// Normalize backslashes, duplicate slashes, `.` and `..` segments into a standardized POSIX path.
pub fn standardizePath(alloc: std.mem.Allocator, raw_path: string): ![]u8 {
    if (raw_path.len == 0) return try unsafe { alloc.dupe(u8, "/") };

    let normalized = try unsafe { alloc.alloc(u8, raw_path.len) };
    defer { unsafe { alloc.free(normalized); } }
    let i: usize = 0;

    while (i < raw_path.len) : (i += 1) {

        const ch = raw_path[i];
        normalized[i] = if (ch == '\\') '/' else ch;
    }

    const is_abs = normalized.len > 0 and normalized[0] == '/';
    let parts = ManagedVec<string>.init(alloc);

    let it = std.mem.splitScalar(u8, normalized, '/');
    while (seg := it.next()) {
        if (seg.len == 0 or strEq(seg, ".")) continue;
        if (strEq(seg, "..")) {
            if (parts.items.len > 0 and !strEq(parts.items[parts.items.len - 1], "..")) {
                * = parts.pop();
            } else if (!is_abs) {
                try parts.push("..");
            }
            continue;
        }
        try parts.push(seg);
    }

    let out = OwnedBytes.init(alloc);
    if (is_abs) {
        try out.appendByte('/');
    }
    let idx: usize = 0;

    while (idx < parts.items.len) : (idx += 1) {

        const part = parts.items[idx];
        if (idx > 0) try out.appendByte('/');
        try out.appendSlice(part);
    }
    if (out.items.len == 0) {
        try out.appendByte(if (is_abs) '/' else '.');
    }
    return try out.toOwnedSlice();
}

/// Resolve a path against a base directory (`cwd`), returning a standardized absolute path.
pub fn resolvePath(alloc: std.mem.Allocator, base_dir: string, target: string): string! {
    if (target.len > 0 and (target[0] == '/' or target[0] == '\\')) {
        return try standardizePath(alloc, target);
    }
    const combined = try std.fmt.allocPrint(alloc, "{s}/{s}", .{ base_dir, target });
    defer { unsafe { alloc.free(combined); } }
    return try standardizePath(alloc, combined);
}

/// Join two path segments and standardize the result.
pub fn joinPaths(alloc: std.mem.Allocator, a: string, b: string): ![]u8 {
    if (a.len == 0) return try standardizePath(alloc, b);
    if (b.len == 0) return try standardizePath(alloc, a);
    const combined = try std.fmt.allocPrint(alloc, "{s}/{s}", .{ a, b });
    defer { unsafe { alloc.free(combined); } }
    return try standardizePath(alloc, combined);
}

/// Return the parent directory path of a standardized path.
pub fn getDirName(path: string): string {
    if (path.len == 0 or strEq(path, "/")) return "/";
    const trimmed = std.mem.trimEnd(u8, path, "/");
    if (trimmed.len == 0) return "/";
    if (idx := std.mem.lastIndexOfScalar(u8, trimmed, '/')) {
        if (idx == 0) return "/";
        return trimmed[0..idx];
    }
    return ".";
}

/// Return the base file or directory name of a path.
pub fn getBaseName(path: string): string {
    if (path.len == 0 or strEq(path, "/")) return "";
    const trimmed = std.mem.trimEnd(u8, path, "/");
    if (trimmed.len == 0) return "";
    if (idx := std.mem.lastIndexOfScalar(u8, trimmed, '/')) {
        return trimmed[idx + 1 ..];
    }
    return trimmed;
}

/// Return the file extension including the leading dot (handles `.d.ts` specially).
pub fn getExtension(path: string): string {
    const base = getBaseName(path);
    if (std.mem.endsWith(u8, base, ".d.ts")) return ".d.ts";
    if (std.mem.endsWith(u8, base, ".d.mts")) return ".d.mts";
    if (std.mem.endsWith(u8, base, ".d.cts")) return ".d.cts";
    if (idx := std.mem.lastIndexOfScalar(u8, base, '.')) {
        if (idx == 0) return "";
        return base[idx..];
    }
    return "";
}

/// Return the base name without its extension.
pub fn getBaseNameWithoutExtension(path: string): string {
    const base = getBaseName(path);
    const ext = getExtension(path);
    if (ext.len == 0 or ext.len >= base.len) return base;
    return base[0 .. base.len - ext.len];
}

/// True if `path` is an absolute POSIX path.
pub fn isAbsolutePath(path: string): bool {
    return path.len > 0 and path[0] == '/';
}

/// True if `ancestor` is an ancestor directory of `descendant`.
pub fn isPathAncestor(ancestor: string, descendant: string): bool {
    if (strEq(ancestor, "/")) return descendant.len > 1 and descendant[0] == '/';
    if (descendant.len <= ancestor.len) return false;
    if (!std.mem.startsWith(u8, descendant, ancestor)) return false;
    return descendant[ancestor.len] == '/';
}

/// Compute a relative POSIX path from `from_dir` to `to_path`.
pub fn getRelativePath(alloc: std.mem.Allocator, from_dir: string, to_path: string): string! {
    const norm_from = try standardizePath(alloc, from_dir);
    defer { unsafe { alloc.free(norm_from); } }
    const norm_to = try standardizePath(alloc, to_path);
    defer { unsafe { alloc.free(norm_to); } }

    let from_parts = ManagedVec<string>.init(alloc);
    let to_parts = ManagedVec<string>.init(alloc);

    let it1 = std.mem.splitScalar(u8, norm_from, '/');
    while (s := it1.next()) {
        if (s.len > 0) try from_parts.push(s);
    }
    let it2 = std.mem.splitScalar(u8, norm_to, '/');
    while (s := it2.next()) {
        if (s.len > 0) try to_parts.push(s);
    }

    let common: usize = 0;
    const min_len = if (from_parts.items.len < to_parts.items.len) from_parts.items.len else to_parts.items.len;
    while (common < min_len and strEq(from_parts.items[common], to_parts.items[common])) {
        common += 1;
    }

    let out = OwnedBytes.init(alloc);

    let up = from_parts.items.len - common;
    let first = true;
    while (up > 0) : (up -= 1) {
        if (!first) try out.appendByte('/');
        try out.appendSlice("..");
        first = false;
    }
    let j = common;
    while (j < to_parts.items.len) : (j += 1) {
        if (!first) try out.appendByte('/');
        try out.appendSlice(to_parts.items[j]);
        first = false;
    }
    if (out.items.len == 0) {
        try out.appendByte('.');
    }
    return try out.toOwnedSlice();
}

/// Compute a TypeScript module specifier (e.g. `./foo`, `../bar/baz`) from `from_file` to `to_file`.
pub fn getRelativePathAsModuleSpecifier(alloc: std.mem.Allocator, from_file: string, to_file: string): string! {
    const from_dir = getDirName(from_file);
    const rel = try getRelativePath(alloc, from_dir, to_file);
    defer { unsafe { alloc.free(rel); } }

    const ext = getExtension(rel);
    let stripped = rel;
    if (strEq(ext, ".ts") or strEq(ext, ".tsx") or strEq(ext, ".d.ts") or strEq(ext, ".js") or strEq(ext, ".jsx")) {
        stripped = rel[0 .. rel.len - ext.len];
    }
    if (std.mem.endsWith(u8, stripped, "/index")) {
        stripped = stripped[0 .. stripped.len - "/index".len];
    } else if (strEq(stripped, "index")) {
        stripped = ".";
    }

    if (std.mem.startsWith(u8, stripped, "../") or std.mem.startsWith(u8, stripped, "./") or strEq(stripped, ".")) {
        return try unsafe { alloc.dupe(u8, stripped) };
    }
    return try std.fmt.allocPrint(alloc, "./{s}", .{stripped});
}

/// Match a path against a glob pattern supporting `*`, `**`, `?`, `[abc]`, and `{a,b}`.
pub fn matchGlob(pattern: string, path: string): bool {
    // Handle brace expansion `{a,b}` at top level
    if (open_idx := std.mem.indexOfScalar(u8, pattern, '{')) {
        if (close_idx := std.mem.indexOfScalarPos(u8, pattern, open_idx + 1, '}')) {
            const prefix = pattern[0..open_idx];
            const inner = pattern[open_idx + 1 .. close_idx];
            const suffix = pattern[close_idx + 1 ..];
            let it = std.mem.splitScalar(u8, inner, ',');
            while (alt := it.next()) {
                let buf: [1024]u8 = undefined;
                if (prefix.len + alt.len + suffix.len <= buf.len) {
                    @memcpy(buf[0..prefix.len], prefix);
                    @memcpy(buf[prefix.len .. prefix.len + alt.len], alt);
                    @memcpy(buf[prefix.len + alt.len .. prefix.len + alt.len + suffix.len], suffix);
                    const candidate = buf[0 .. prefix.len + alt.len + suffix.len];
                    if (matchGlob(candidate, path)) return true;
                }
            }
            return false;
        }
    }
    return matchGlobInner(pattern, 0, path, 0);
}

fn matchGlobInner(pat: string, pi: usize, text: string, ti: usize): bool {
    let p = pi;
    let t = ti;
    while (p < pat.len) {
        const ch = pat[p];
        if (ch == '*') {
            if (p + 1 < pat.len and pat[p + 1] == '*') {
                // `**` matches across `/`
                let next_p = p + 2;
                if (next_p < pat.len and pat[next_p] == '/') next_p += 1;
                if (next_p >= pat.len) return true;
                let try_t = t;
                while (try_t <= text.len) : (try_t += 1) {
                    if (matchGlobInner(pat, next_p, text, try_t)) return true;
                }
                return false;
            } else {
                // Single `*` matches anything except `/`
                const next_p = p + 1;
                let try_t = t;
                while (try_t <= text.len) : (try_t += 1) {
                    if (matchGlobInner(pat, next_p, text, try_t)) return true;
                    if (try_t < text.len and text[try_t] == '/') break;
                }
                return false;
            }
        } else if (ch == '?') {
            if (t >= text.len or text[t] == '/') return false;
            p += 1;
            t += 1;
        } else if (ch == '[') {
            if (t >= text.len) return false;
            const close_opt = std.mem.indexOfScalarPos(u8, pat, p + 1, ']');
            if (close_opt == null) {
                if (text[t] != '[') return false;
                p += 1;
                t += 1;
            } else {
                const close_idx = close_opt.?;
                let matched = false;
                let negated = false;
                let k = p + 1;
                if (k < close_idx and (pat[k] == '!' or pat[k] == '^')) {
                    negated = true;
                    k += 1;
                }
                while (k < close_idx) {
                    if (k + 2 < close_idx and pat[k + 1] == '-') {
                        if (text[t] >= pat[k] and text[t] <= pat[k + 2]) matched = true;
                        k += 3;
                    } else {
                        if (text[t] == pat[k]) matched = true;
                        k += 1;
                    }
                }
                if (negated) matched = !matched;
                if (!matched) return false;
                p = close_idx + 1;
                t += 1;
            }
        } else {
            if (t >= text.len or text[t] != ch) return false;
            p += 1;
            t += 1;
        }
    }
    return t == text.len;
}

/// Internal file record stored in InMemoryFileSystemHost.
pub struct VirtualFile {
    path: []u8,
    content: []u8,
}

/// Pure in-memory virtual file system host mirroring ts-morph's `InMemoryFileSystemHost`.
pub struct InMemoryFileSystemHost {
    alloc: std.mem.Allocator,
    cwd: []u8,
    files: std.ArrayListUnmanaged(VirtualFile) = std.ArrayListUnmanaged(VirtualFile).empty,
    directories: std.ArrayListUnmanaged([]u8) = std.ArrayListUnmanaged([]u8).empty,
    case_sensitive: bool = true,

    pub static fn init(alloc: std.mem.Allocator): InMemoryFileSystemHost! {
        const root_cwd = try unsafe { alloc.dupe(u8, "/") };
        errdefer { unsafe { alloc.free(root_cwd); } }
        let host = InMemoryFileSystemHost{
            alloc: alloc,
            cwd: root_cwd,
        };
        const root_dir = try unsafe { alloc.dupe(u8, "/") };
        try host.directories.append(alloc, root_dir);
        return host;
    }

    pub fn deinit(*_) {
        for (f of _.files.items) {
            unsafe { _.alloc.free(f.path); }
            unsafe { _.alloc.free(f.content); }
        }
        _.files.deinit(_.alloc);
        for (d of _.directories.items) {
            unsafe { _.alloc.free(d); }
        }
        _.directories.deinit(_.alloc);
        unsafe { _.alloc.free(_.cwd); }
    }

    pub fn isCaseSensitive(): bool {
        return _.case_sensitive;
    }

    pub fn getCurrentDirectory(): string {
        return _.cwd;
    }

    pub fn setCurrentDirectory(*_, dir_path: string): !void {
        const norm = try resolvePath(_.alloc, _.cwd, dir_path);
        unsafe { _.alloc.free(_.cwd); }
        _.cwd = norm;
        try _.ensureDirInternal(norm);
    }

    fn pathEq(a: string, b: string): bool {
        if (_.case_sensitive) return strEq(a, b);
        return std.ascii.eqlIgnoreCase(a, b);
    }

    fn findFileIndex(norm_path: string): usize? {
        let i: usize = 0;

        while (i < _.files.items.len) : (i += 1) {

            const f = _.files.items[i];
            if (_.pathEq(f.path, norm_path)) return i;
        }
        return null;
    }

    fn findDirIndex(norm_path: string): usize? {
        let i: usize = 0;

        while (i < _.directories.items.len) : (i += 1) {

            const d = _.directories.items[i];
            if (_.pathEq(d, norm_path)) return i;
        }
        return null;
    }

    fn ensureDirInternal(*_, norm_dir: string): !void {
        if (_.findDirIndex(norm_dir) != null) return;
        // Recursively ensure parent directories
        if (!strEq(norm_dir, "/")) {
            const parent = getDirName(norm_dir);
            if (!strEq(parent, norm_dir)) {
                try _.ensureDirInternal(parent);
            }
        }
        const dup = try unsafe { _.alloc.dupe(u8, norm_dir) };
        try _.directories.append(_.alloc, dup);
    }

    /// Create a directory and all missing parent directories.
    pub fn mkdirSync(*_, dir_path: string): !void {
        const norm = try resolvePath(_.alloc, _.cwd, dir_path);
        defer { unsafe { _.alloc.free(norm); } }
        try _.ensureDirInternal(norm);
    }

    /// Write a file (creating parent directories automatically).
    pub fn writeFileSync(*_, file_path: string, content: string): !void {
        const norm = try resolvePath(_.alloc, _.cwd, file_path);
        defer { unsafe { _.alloc.free(norm); } }

        const parent = getDirName(norm);
        try _.ensureDirInternal(parent);

        if (idx := _.findFileIndex(norm)) {
            const new_content = try unsafe { _.alloc.dupe(u8, content) };
            unsafe { _.alloc.free(_.files.items[idx].content); }
            _.files.items[idx].content = new_content;
            return;
        }

        const dup_path = try unsafe { _.alloc.dupe(u8, norm) };
        errdefer { unsafe { _.alloc.free(dup_path); } }
        const dup_content = try unsafe { _.alloc.dupe(u8, content) };
        errdefer { unsafe { _.alloc.free(dup_content); } }
        try _.files.append(_.alloc, VirtualFile{
            .path = dup_path,
            .content = dup_content,
        });
    }

    /// Read a file's contents synchronously. Returns FileNotFoundError if absent.
    pub fn readFileSync(file_path: string): TsMorphErr!string {
        const norm = resolvePath(_.alloc, _.cwd, file_path) catch return TsMorphErr.OutOfMemory;
        defer { unsafe { _.alloc.free(norm); } }
        if (idx := _.findFileIndex(norm)) {
            return _.files.items[idx].content;
        }
        return TsMorphErr.FileNotFoundError;
    }

    /// Check if a file exists at `file_path`.
    pub fn fileExistsSync(file_path: string): bool {
        const norm = resolvePath(_.alloc, _.cwd, file_path) catch return false;
        defer { unsafe { _.alloc.free(norm); } }
        return _.findFileIndex(norm) != null;
    }

    /// Check if a directory exists at `dir_path`.
    pub fn directoryExistsSync(dir_path: string): bool {
        const norm = resolvePath(_.alloc, _.cwd, dir_path) catch return false;
        defer { unsafe { _.alloc.free(norm); } }
        return _.findDirIndex(norm) != null;
    }

    /// Delete a file or directory (recursively for directories).
    pub fn deleteSync(*_, target_path: string): !void {
        const norm = try resolvePath(_.alloc, _.cwd, target_path);
        defer { unsafe { _.alloc.free(norm); } }

        if (idx := _.findFileIndex(norm)) {
            const f = _.files.orderedRemove(idx);
            unsafe { _.alloc.free(f.path); }
            unsafe { _.alloc.free(f.content); }
            return;
        }

        if (_.findDirIndex(norm) != null) {
            // Remove all files inside this directory
            let i: usize = 0;
            while (i < _.files.items.len) {
                if (isPathAncestor(norm, _.files.items[i].path)) {
                    const f = _.files.orderedRemove(i);
                    unsafe { _.alloc.free(f.path); }
                    unsafe { _.alloc.free(f.content); }
                } else {
                    i += 1;
                }
            }
            // Remove the directory and all subdirectories
            let d: usize = 0;
            while (d < _.directories.items.len) {
                if (_.pathEq(_.directories.items[d], norm) or isPathAncestor(norm, _.directories.items[d])) {
                    const dp = _.directories.orderedRemove(d);
                    unsafe { _.alloc.free(dp); }
                } else {
                    d += 1;
                }
            }
            return;
        }

        return TsMorphErr.PathNotFoundError;
    }

    /// Copy a file or directory tree from `src_path` to `dest_path`.
    pub fn copySync(*_, src_path: string, dest_path: string): !void {
        const norm_src = try resolvePath(_.alloc, _.cwd, src_path);
        defer { unsafe { _.alloc.free(norm_src); } }
        const norm_dest = try resolvePath(_.alloc, _.cwd, dest_path);
        defer { unsafe { _.alloc.free(norm_dest); } }

        if (idx := _.findFileIndex(norm_src)) {
            const content_copy = try unsafe { _.alloc.dupe(u8, _.files.items[idx].content) };
            defer { unsafe { _.alloc.free(content_copy); } }
            try _.writeFileSync(norm_dest, content_copy);
            return;
        }

        if (_.findDirIndex(norm_src) != null) {
            try _.ensureDirInternal(norm_dest);
            // Collect files to copy first to avoid mutating while iterating
            let to_copy = ManagedVec<usize>.init(_.alloc);
            let i: usize = 0;

            while (i < _.files.items.len) : (i += 1) {

                const f = _.files.items[i];
                if (isPathAncestor(norm_src, f.path)) {
                    try to_copy.push(i);
                }
            }
            for (fi of to_copy.items) {
                const rel = _.files.items[fi].path[norm_src.len..];
                const new_path = try std.fmt.allocPrint(_.alloc, "{s}{s}", .{ norm_dest, rel });
                defer { unsafe { _.alloc.free(new_path); } }
                const content_copy = try unsafe { _.alloc.dupe(u8, _.files.items[fi].content) };
                defer { unsafe { _.alloc.free(content_copy); } }
                try _.writeFileSync(new_path, content_copy);
            }
            return;
        }

        return TsMorphErr.PathNotFoundError;
    }

    /// Move a file or directory tree from `src_path` to `dest_path`.
    pub fn moveSync(*_, src_path: string, dest_path: string): !void {
        try _.copySync(src_path, dest_path);
        try _.deleteSync(src_path);
    }

    /// Read immediate entries (files and subdirectories) of `dir_path`.
    pub fn readDirSync(alloc: std.mem.Allocator, dir_path: string): ![]RuntimeDirEntry {
        const norm = try resolvePath(_.alloc, _.cwd, dir_path);
        defer { unsafe { _.alloc.free(norm); } }

        if (_.findDirIndex(norm) == null) {
            return TsMorphErr.DirectoryNotFoundError;
        }

        let entries = std.ArrayListUnmanaged(RuntimeDirEntry).empty;
        errdefer entries.deinit(alloc);

        for (d of _.directories.items) {
            if (!_.pathEq(d, norm) and _.pathEq(getDirName(d), norm)) {
                try entries.append(alloc, RuntimeDirEntry{
                    .name = getBaseName(d),
                    .is_file = false,
                    .is_directory = true,
                    .is_symlink = false,
                });
            }
        }
        for (f of _.files.items) {
            if (_.pathEq(getDirName(f.path), norm)) {
                try entries.append(alloc, RuntimeDirEntry{
                    .name = getBaseName(f.path),
                    .is_file = true,
                    .is_directory = false,
                    .is_symlink = false,
                });
            }
        }
        return try entries.toOwnedSlice(alloc);
    }

    /// Match all files against a list of glob patterns (supports `!` negation patterns).
    pub fn globSync(alloc: std.mem.Allocator, patterns: []const string): ![]string {
        let matched = std.ArrayListUnmanaged(string).empty;
        errdefer matched.deinit(alloc);

        for (f of _.files.items) {
            let included = false;
            for (pat of patterns) {
                if (pat.len > 0 and pat[0] == '!') {
                    const neg = pat[1..];
                    const norm_neg = try resolvePath(_.alloc, _.cwd, neg);
                    defer { unsafe { _.alloc.free(norm_neg); } }
                    if (matchGlob(norm_neg, f.path) or matchGlob(neg, f.path)) {
                        included = false;
                    }
                } else {
                    const norm_pat = try resolvePath(_.alloc, _.cwd, pat);
                    defer { unsafe { _.alloc.free(norm_pat); } }
                    if (matchGlob(norm_pat, f.path) or matchGlob(pat, f.path)) {
                        included = true;
                    }
                }
            }
            if (included) {
                try matched.append(alloc, f.path);
            }
        }
        return try matched.toOwnedSlice(alloc);
    }

    /// Return total number of stored virtual files.
    pub fn getFileCount(): usize {
        return _.files.items.len;
    }

    /// Return total number of stored virtual directories.
    pub fn getDirectoryCount(): usize {
        return _.directories.items.len;
    }

    /// Collect all file paths stored in the VFS.
    pub fn getAllFilePaths(alloc: std.mem.Allocator): ![]string {
        let out = try unsafe { alloc.alloc(string, _.files.items.len) };
        let i: usize = 0;

        while (i < _.files.items.len) : (i += 1) {

            const f = _.files.items[i];
            out[i] = f.path;
        }
        return out;
    }

    /// Collect all directory paths stored in the VFS.
    pub fn getAllDirectoryPaths(alloc: std.mem.Allocator): ![]string {
        let out = try unsafe { alloc.alloc(string, _.directories.items.len) };
        let i: usize = 0;

        while (i < _.directories.items.len) : (i += 1) {

            const d = _.directories.items[i];
            out[i] = d;
        }
        return out;
    }
}
