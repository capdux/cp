// Source: npm/upath@3.0.8 (https://github.com/anodynos/upath, MIT) | Upstream LOC: 169 -> CP LOC: 650 (384.6%)

const std = @import("std");

/// Package version matching `upath.VERSION`.
pub const VERSION: []const u8 = "3.0.8";

/// Always `"/"` in `upath` (mirrors `upath.sep = "/"`).
pub const sep: []const u8 = "/";

/// POSIX path list delimiter (`":"`).
pub const delimiter: []const u8 = ":";

/// Parsed path components mirroring Node's `path.ParsedPath`.
pub struct ParsedPath {
    pub root: []u8,
    pub dir: []u8,
    pub base: []u8,
    pub ext: []u8,
    pub name: []u8,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        allocator.free(_.root);
        allocator.free(_.dir);
        allocator.free(_.base);
        allocator.free(_.ext);
        allocator.free(_.name);
    }
}

/// Input object for `format` mirroring Node's `path.FormatInputPathObject`.
pub struct FormatInputPathObject {
    pub dir: ([]const u8)?,
    pub root: ([]const u8)?,
    pub base: ([]const u8)?,
    pub name: ([]const u8)?,
    pub ext: ([]const u8)?,
}

/// Convert all backslashes to forward slashes and collapse duplicate slashes
/// (except a leading double-slash for UNC paths).
/// Mirrors `p.replace(/\\/g, "/").replace(/(?<!^)\/+/g, "/")`.
pub fn toUnix(allocator: std.mem.Allocator, p: []const u8) -> ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .{};
    errdefer out.deinit(allocator);
    if (p.len == 0) {
        return try out.toOwnedSlice(allocator);
    }
    let i: usize = 0;
    // Keep index 0 verbatim (after converting '\' -> '/')
    const c0: u8 = if (p[0] == '\\') '/' else p[0];
    try out.append(allocator, c0);
    i = 1;
    let prev_was_slash_after_0 = false;
    while (i < p.len) {
        const ch: u8 = if (p[i] == '\\') '/' else p[i];
        if (ch == '/') {
            if (!prev_was_slash_after_0) {
                try out.append(allocator, '/');
                prev_was_slash_after_0 = true;
            }
        } else {
            try out.append(allocator, ch);
            prev_was_slash_after_0 = false;
        }
        i += 1;
    }
    return try out.toOwnedSlice(allocator);
}

/// Returns `true` if `p` is an absolute path (starts with `/` or `\`).
pub fn isAbsolute(p: []const u8) -> bool {
    return p.len > 0 and (p[0] == '/' or p[0] == '\\');
}

/// Internal POSIX path normalization on an already-unixified path string.
fn normalizePosix(allocator: std.mem.Allocator, p: []const u8) -> ![]u8 {
    if (p.len == 0) {
        return try allocator.dupe(u8, ".");
    }
    const is_abs = p[0] == '/';
    const trailing_sep = p[p.len - 1] == '/';

    let parts: std.ArrayListUnmanaged([]const u8) = .{};
    defer parts.deinit(allocator);

    let it = std.mem.splitScalar(u8, p, '/');
    while (seg := it.next()) {
        if (seg.len == 0 or std.mem.eql(u8, seg, ".")) {
            continue;
        }
        if (std.mem.eql(u8, seg, "..")) {
            if (parts.items.len > 0 and !std.mem.eql(u8, parts.items[parts.items.len - 1], "..")) {
                * = parts.pop();
            } else if (!is_abs) {
                try parts.append(allocator, "..");
            }
        } else {
            try parts.append(allocator, seg);
        }
    }

    let out: std.ArrayListUnmanaged(u8) = .{};
    errdefer out.deinit(allocator);

    if (is_abs) {
        try out.append(allocator, '/');
    }
    let idx: usize = 0;
    while (idx < parts.items.len) {
        if (idx > 0) {
            try out.append(allocator, '/');
        }
        try out.appendSlice(allocator, parts.items[idx]);
        idx += 1;
    }
    if (out.items.len == 0) {
        try out.append(allocator, '.');
    }
    if (trailing_sep and out.items.len > 0 and out.items[out.items.len - 1] != '/') {
        try out.append(allocator, '/');
    }
    return try out.toOwnedSlice(allocator);
}

/// Normalize a path, converting `\` to `/` and collapsing redundant separators and `.`/`..` segments.
pub fn normalize(allocator: std.mem.Allocator, p: []const u8) -> ![]u8 {
    const unix = try toUnix(allocator, p);
    defer allocator.free(unix);
    const norm = try normalizePosix(allocator, unix);
    defer allocator.free(norm);
    return toUnix(allocator, norm);
}

/// Join all given path segments together using `/` as separator, then normalize the resulting path.
pub fn join(allocator: std.mem.Allocator, segments: []const []const u8) -> ![]u8 {
    if (segments.len == 0) {
        return try allocator.dupe(u8, ".");
    }
    let joined: std.ArrayListUnmanaged(u8) = .{};
    defer joined.deinit(allocator);
    let i: usize = 0;
    while (i < segments.len) {
        const seg = segments[i];
        if (seg.len > 0) {
            if (joined.items.len > 0) {
                try joined.append(allocator, '/');
            }
            const u = try toUnix(allocator, seg);
            defer allocator.free(u);
            try joined.appendSlice(allocator, u);
        }
        i += 1;
    }
    if (joined.items.len == 0) {
        return try allocator.dupe(u8, ".");
    }
    return normalize(allocator, joined.items);
}

/// Resolve a sequence of paths or path segments into an absolute POSIX path.
pub fn resolve(allocator: std.mem.Allocator, segments: []const []const u8) -> ![]u8 {
    let resolved: std.ArrayListUnmanaged(u8) = .{};
    defer resolved.deinit(allocator);
    let resolved_abs = false;

    let i: usize = segments.len;
    while (i > 0 and !resolved_abs) {
        i -= 1;
        const seg = segments[i];
        if (seg.len == 0) continue;
        const u = try toUnix(allocator, seg);
        defer allocator.free(u);
        if (resolved.items.len == 0) {
            try resolved.appendSlice(allocator, u);
        } else {
            let next: std.ArrayListUnmanaged(u8) = .{};
            errdefer next.deinit(allocator);
            try next.appendSlice(allocator, u);
            try next.append(allocator, '/');
            try next.appendSlice(allocator, resolved.items);
            resolved.deinit(allocator);
            resolved = next;
        }
        if (u.len > 0 and u[0] == '/') {
            resolved_abs = true;
        }
    }

    if (!resolved_abs) {
        let prefixed: std.ArrayListUnmanaged(u8) = .{};
        errdefer prefixed.deinit(allocator);
        try prefixed.append(allocator, '/');
        try prefixed.appendSlice(allocator, resolved.items);
        resolved.deinit(allocator);
        resolved = prefixed;
    }

    const norm = try normalizePosix(allocator, resolved.items);
    defer allocator.free(norm);
    // Strip trailing slash except root "/"
    if (norm.len > 1 and norm[norm.len - 1] == '/') {
        return toUnix(allocator, norm[0 .. norm.len - 1]);
    }
    return toUnix(allocator, norm);
}

/// Compute the relative path from `from_path` to `to_path` (both resolved as POSIX paths).
pub fn relative(allocator: std.mem.Allocator, from_path: []const u8, to_path: []const u8) -> ![]u8 {
    const from_arr: [1][]const u8 = [from_path];
    const to_arr: [1][]const u8 = [to_path];
    const f_abs = try resolve(allocator, &from_arr);
    defer allocator.free(f_abs);
    const t_abs = try resolve(allocator, &to_arr);
    defer allocator.free(t_abs);

    if (std.mem.eql(u8, f_abs, t_abs)) {
        return try allocator.dupe(u8, "");
    }

    let f_parts: std.ArrayListUnmanaged([]const u8) = .{};
    defer f_parts.deinit(allocator);
    let fit = std.mem.tokenizeScalar(u8, f_abs, '/');
    while (part := fit.next()) {
        try f_parts.append(allocator, part);
    }

    let t_parts: std.ArrayListUnmanaged([]const u8) = .{};
    defer t_parts.deinit(allocator);
    let tit = std.mem.tokenizeScalar(u8, t_abs, '/');
    while (part := tit.next()) {
        try t_parts.append(allocator, part);
    }

    let common: usize = 0;
    const min_len = if (f_parts.items.len < t_parts.items.len) f_parts.items.len else t_parts.items.len;
    while (common < min_len and std.mem.eql(u8, f_parts.items[common], t_parts.items[common])) {
        common += 1;
    }

    let out: std.ArrayListUnmanaged(u8) = .{};
    errdefer out.deinit(allocator);

    let up: usize = common;
    while (up < f_parts.items.len) {
        if (out.items.len > 0) try out.append(allocator, '/');
        try out.appendSlice(allocator, "..");
        up += 1;
    }

    let down: usize = common;
    while (down < t_parts.items.len) {
        if (out.items.len > 0) try out.append(allocator, '/');
        try out.appendSlice(allocator, t_parts.items[down]);
        down += 1;
    }

    return try out.toOwnedSlice(allocator);
}

/// Return the directory name of a path, similar to the Unix `dirname` command.
pub fn dirname(allocator: std.mem.Allocator, p: []const u8) -> ![]u8 {
    const u = try toUnix(allocator, p);
    defer allocator.free(u);
    if (u.len == 0) {
        return try allocator.dupe(u8, ".");
    }
    const has_root = u[0] == '/';
    let end: usize = u.len;
    while (end > 0 and u[end - 1] == '/') {
        end -= 1;
    }
    if (end == 0) {
        return try allocator.dupe(u8, if (has_root) "/" else ".");
    }
    while (end > 0 and u[end - 1] != '/') {
        end -= 1;
    }
    while (end > 0 and u[end - 1] == '/') {
        end -= 1;
    }
    if (end == 0) {
        return try allocator.dupe(u8, if (has_root) "/" else ".");
    }
    return toUnix(allocator, u[0..end]);
}

/// Return the last portion of a path, optionally stripping a trailing `suffix`.
pub fn basename(allocator: std.mem.Allocator, p: []const u8, suffix: ([]const u8)?) -> ![]u8 {
    const u = try toUnix(allocator, p);
    defer allocator.free(u);
    if (u.len == 0) {
        return try allocator.dupe(u8, "");
    }
    let end: usize = u.len;
    while (end > 0 and u[end - 1] == '/') {
        end -= 1;
    }
    if (end == 0) {
        return try allocator.dupe(u8, "");
    }
    let start: usize = end;
    while (start > 0 and u[start - 1] != '/') {
        start -= 1;
    }
    let base = u[start..end];
    if (suf := suffix) {
        if (suf.len > 0 and suf.len < base.len and std.mem.endsWith(u8, base, suf)) {
            base = base[0 .. base.len - suf.len];
        } else if (suf.len > 0 and std.mem.eql(u8, base, suf)) {
            base = "";
        }
    }
    return try allocator.dupe(u8, base);
}

/// Zero-allocation slice helper computing the POSIX extension of a path.
pub fn extnameSlice(p: []const u8) -> []const u8 {
    if (p.len == 0) return "";
    let end: usize = p.len;
    while (end > 0 and (p[end - 1] == '/' or p[end - 1] == '\\')) {
        end -= 1;
    }
    if (end == 0) return "";
    let start: usize = end;
    while (start > 0 and p[start - 1] != '/' and p[start - 1] != '\\') {
        start -= 1;
    }
    const base = p[start..end];
    if (base.len <= 1) return "";
    // Find last '.' after index 0
    let i: usize = base.len;
    while (i > 0) {
        i -= 1;
        if (base[i] == '.') {
            if (i == 0) return "";
            // If all preceding chars are '.', e.g. "..", it's not an extension
            if (i == 1 and base[0] == '.') return "";
            return base[i..];
        }
    }
    return "";
}

/// Return the extension of the path, from the last `.` to end of string in the last portion of the path.
pub fn extname(allocator: std.mem.Allocator, p: []const u8) -> ![]u8 {
    const u = try toUnix(allocator, p);
    defer allocator.free(u);
    return try allocator.dupe(u8, extnameSlice(u));
}

/// Return a path string from a `FormatInputPathObject` (mirrors `path.format`).
pub fn format(allocator: std.mem.Allocator, path_object: FormatInputPathObject) -> ![]u8 {
    const dir = path_object.dir orelse (path_object.root orelse "");
    const base_opt = path_object.base;
    let out: std.ArrayListUnmanaged(u8) = .{};
    defer out.deinit(allocator);

    if (dir.len > 0) {
        try out.appendSlice(allocator, dir);
        const root_str = path_object.root orelse "";
        if (!std.mem.eql(u8, dir, root_str) and dir[dir.len - 1] != '/' and dir[dir.len - 1] != '\\') {
            try out.append(allocator, '/');
        }
    }
    if (b := base_opt) {
        try out.appendSlice(allocator, b);
    } else {
        if (n := path_object.name) {
            try out.appendSlice(allocator, n);
        }
        if (e := path_object.ext) {
            if (e.len > 0 and e[0] != '.') {
                try out.append(allocator, '.');
            }
            try out.appendSlice(allocator, e);
        }
    }
    return toUnix(allocator, out.items);
}

/// Parse a path string into its `root`, `dir`, `base`, `ext`, and `name` components (mirrors `path.parse`).
pub fn parse(allocator: std.mem.Allocator, p: []const u8) -> !ParsedPath {
    const u = try toUnix(allocator, p);
    defer allocator.free(u);

    const root_slice: []const u8 = if (u.len > 0 and u[0] == '/') "/" else "";
    const root_copy = try allocator.dupe(u8, root_slice);
    errdefer allocator.free(root_copy);

    let dir_copy: []u8 = undefined;
    if (u.len == 0) {
        dir_copy = try allocator.dupe(u8, "");
    } else {
        let end: usize = u.len;
        while (end > 0 and u[end - 1] == '/') {
            end -= 1;
        }
        if (end == 0) {
            dir_copy = try allocator.dupe(u8, root_slice);
        } else {
            let slash: usize = end;
            while (slash > 0 and u[slash - 1] != '/') {
                slash -= 1;
            }
            if (slash == 0) {
                dir_copy = try allocator.dupe(u8, "");
            } else {
                let dir_end = slash;
                while (dir_end > 1 and u[dir_end - 1] == '/') {
                    dir_end -= 1;
                }
                if (dir_end == 1 and u[0] == '/') {
                    dir_copy = try allocator.dupe(u8, "/");
                } else {
                    dir_copy = try allocator.dupe(u8, u[0..dir_end]);
                }
            }
        }
    }
    errdefer allocator.free(dir_copy);

    const base_copy = try basename(allocator, u, null);
    errdefer allocator.free(base_copy);

    const ext_slice = extnameSlice(base_copy);
    const ext_copy = try allocator.dupe(u8, ext_slice);
    errdefer allocator.free(ext_copy);

    const name_len = base_copy.len - ext_slice.len;
    const name_copy = try allocator.dupe(u8, base_copy[0..name_len]);

    return ParsedPath{
        .root = root_copy,
        .dir = dir_copy,
        .base = base_copy,
        .ext = ext_copy,
        .name = name_copy,
    };
}

/// POSIX identity transform after `toUnix` (mirrors `upath.toNamespacedPath`).
pub fn toNamespacedPath(allocator: std.mem.Allocator, p: []const u8) -> ![]u8 {
    return toUnix(allocator, p);
}

/// Simple glob matcher supporting `*`, `**`, and `?` on unixified paths (mirrors `upath.matchesGlob`).
fn matchGlobImpl(p: []const u8, pi: usize, pat: []const u8, qi: usize) -> bool {
    if (qi == pat.len) return pi == p.len;
    if (pat[qi] == '*') {
        // Check for "**"
        if (qi + 1 < pat.len and pat[qi + 1] == '*') {
            let next_q = qi + 2;
            if (next_q < pat.len and pat[next_q] == '/') {
                next_q += 1;
            }
            let k = pi;
            while (k <= p.len) {
                if (matchGlobImpl(p, k, pat, next_q)) return true;
                k += 1;
            }
            return false;
        }
        // Single '*': matches any char except '/'
        let k = pi;
        while (k <= p.len) {
            if (matchGlobImpl(p, k, pat, qi + 1)) return true;
            if (k < p.len and p[k] == '/') break;
            k += 1;
        }
        return false;
    }
    if (pi == p.len) return false;
    if (pat[qi] == '?' and p[pi] != '/') {
        return matchGlobImpl(p, pi + 1, pat, qi + 1);
    }
    if (pat[qi] == p[pi]) {
        return matchGlobImpl(p, pi + 1, pat, qi + 1);
    }
    return false;
}

/// Test whether path `p` matches glob `pattern` (mirrors `upath.matchesGlob`).
pub fn matchesGlob(allocator: std.mem.Allocator, p: []const u8, pattern: []const u8) -> !bool {
    const up = try toUnix(allocator, p);
    defer allocator.free(up);
    const upat = try toUnix(allocator, pattern);
    defer allocator.free(upat);
    return matchGlobImpl(up, 0, upat, 0);
}

// ============================================================================
// Extra upath functions (1:1 port of dist/index.js)
// ============================================================================

/// Helper checking whether `ext` is a valid extension (non-empty, length <= `max_size`,
/// and not listed in `ignore_exts` with or without leading dot).
fn isValidExt(ext: []const u8, ignore_exts: []const []const u8, max_size: usize) -> bool {
    if (ext.len == 0 or ext.len > max_size) return false;
    let i: usize = 0;
    while (i < ignore_exts.len) {
        const ign = ignore_exts[i];
        if (ign.len > 0) {
            if (ign[0] == '.') {
                if (std.mem.eql(u8, ign, ext)) return false;
            } else {
                if (ext.len == ign.len + 1 and ext[0] == '.' and std.mem.eql(u8, ext[1..], ign)) {
                    return false;
                }
            }
        }
        i += 1;
    }
    return true;
}

/// Normalize a path, preserving a leading `./` if the original had one,
/// and preserving UNC `//` or `//./` prefixes.
pub fn normalizeSafe(allocator: std.mem.Allocator, p: []const u8) -> ![]u8 {
    const unix = try toUnix(allocator, p);
    defer allocator.free(unix);
    const result = try normalize(allocator, unix);
    if (std.mem.startsWith(u8, unix, "./") and !std.mem.startsWith(u8, result, "./") and !std.mem.startsWith(u8, result, "..")) {
        defer allocator.free(result);
        return try std.fmt.allocPrint(allocator, "./{s}", .{result});
    } else if (std.mem.startsWith(u8, unix, "//") and !std.mem.startsWith(u8, result, "//")) {
        defer allocator.free(result);
        if (std.mem.startsWith(u8, unix, "//./")) {
            return try std.fmt.allocPrint(allocator, "//.{s}", .{result});
        } else {
            return try std.fmt.allocPrint(allocator, "/{s}", .{result});
        }
    }
    return result;
}

/// Like `normalizeSafe` but also trims a trailing slash (unless the path is
/// root `/` or the `//./` DOS-device/UNC root).
pub fn normalizeTrim(allocator: std.mem.Allocator, p: []const u8) -> ![]u8 {
    const safe = try normalizeSafe(allocator, p);
    if (safe.len > 1 and safe[safe.len - 1] == '/' and !std.mem.eql(u8, safe, "//./")) {
        defer allocator.free(safe);
        return try allocator.dupe(u8, safe[0 .. safe.len - 1]);
    }
    return safe;
}

/// Like `join` but preserves a leading `./` from the first segment and
/// preserves UNC `//` or `//./` prefixes.
pub fn joinSafe(allocator: std.mem.Allocator, segments: []const []const u8) -> ![]u8 {
    const result = try join(allocator, segments);
    if (segments.len > 0) {
        const p0 = try toUnix(allocator, segments[0]);
        defer allocator.free(p0);
        if (std.mem.startsWith(u8, p0, "./") and !std.mem.startsWith(u8, result, "./") and !std.mem.startsWith(u8, result, "..")) {
            defer allocator.free(result);
            return try std.fmt.allocPrint(allocator, "./{s}", .{result});
        } else if (std.mem.startsWith(u8, p0, "//") and !std.mem.startsWith(u8, result, "//")) {
            defer allocator.free(result);
            if (std.mem.startsWith(u8, p0, "//./")) {
                return try std.fmt.allocPrint(allocator, "//.{s}", .{result});
            } else {
                return try std.fmt.allocPrint(allocator, "/{s}", .{result});
            }
        }
    }
    return result;
}

/// Add an extension to `file` if it doesn't already end with it.
pub fn addExt(allocator: std.mem.Allocator, file: []const u8, ext: []const u8) -> ![]u8 {
    if (ext.len == 0) {
        return try allocator.dupe(u8, file);
    }
    const dotted = if (ext[0] == '.') try allocator.dupe(u8, ext) else try std.fmt.allocPrint(allocator, ".{s}", .{ext});
    defer allocator.free(dotted);
    if (std.mem.endsWith(u8, file, dotted)) {
        return try allocator.dupe(u8, file);
    }
    return try std.fmt.allocPrint(allocator, "{s}{s}", .{ file, dotted });
}

/// Trim the extension from `filename` if it's a valid extension (not in
/// `ignore_exts` and not longer than `max_size`, default `7`).
pub fn trimExt(
    allocator: std.mem.Allocator,
    filename: []const u8,
    ignore_exts: ([]const []const u8)?,
    max_size: usize?,
) -> ![]u8 {
    const lim = max_size orelse 7;
    const empty: [0][]const u8 = [];
    const ign = ignore_exts orelse &empty;
    const old_ext = extnameSlice(filename);
    if (isValidExt(old_ext, ign, lim)) {
        return try allocator.dupe(u8, filename[0 .. filename.len - old_ext.len]);
    }
    return try allocator.dupe(u8, filename);
}

/// Remove a specific extension from `filename`. If the file doesn't have
/// that extension, return it unchanged.
pub fn removeExt(allocator: std.mem.Allocator, filename: []const u8, ext: []const u8) -> ![]u8 {
    if (ext.len == 0) {
        return try allocator.dupe(u8, filename);
    }
    const dotted = if (ext[0] == '.') try allocator.dupe(u8, ext) else try std.fmt.allocPrint(allocator, ".{s}", .{ext});
    defer allocator.free(dotted);
    if (std.mem.eql(u8, extnameSlice(filename), dotted)) {
        return trimExt(allocator, filename, null, dotted.len);
    }
    return try allocator.dupe(u8, filename);
}

/// Change the extension of `filename`. The old extension is trimmed first
/// (subject to `ignore_exts` / `max_size`), then `ext` is appended.
pub fn changeExt(
    allocator: std.mem.Allocator,
    filename: []const u8,
    ext: []const u8,
    ignore_exts: ([]const []const u8)?,
    max_size: usize?,
) -> ![]u8 {
    const trimmed = try trimExt(allocator, filename, ignore_exts, max_size);
    if (ext.len == 0) return trimmed;
    defer allocator.free(trimmed);
    if (ext[0] == '.') {
        return try std.fmt.allocPrint(allocator, "{s}{s}", .{ trimmed, ext });
    }
    return try std.fmt.allocPrint(allocator, "{s}.{s}", .{ trimmed, ext });
}

/// Add `ext` to `filename` only when it doesn't already have a valid
/// extension (not in `ignore_exts` and not longer than `max_size`).
pub fn defaultExt(
    allocator: std.mem.Allocator,
    filename: []const u8,
    ext: []const u8,
    ignore_exts: ([]const []const u8)?,
    max_size: usize?,
) -> ![]u8 {
    const lim = max_size orelse 7;
    const empty: [0][]const u8 = [];
    const ign = ignore_exts orelse &empty;
    const old_ext = extnameSlice(filename);
    if (isValidExt(old_ext, ign, lim)) {
        return try allocator.dupe(u8, filename);
    }
    return addExt(allocator, filename, ext);
}
