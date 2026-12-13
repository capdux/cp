// standback::path_ops — Rust std::path / std::ffi / std::collections backport helpers
const std = @import("std");

/// Split a POSIX/Windows path into `(parent, file_name)`.
pub struct PathSplit {
    pub parent: []const u8,
    pub file_name: []const u8,
}

/// Check if byte is a path separator (`/` or `\`).
pub fn isPathSep(b: u8): bool {
    return b == '/' or b == '\\';
}

/// Strip trailing path separators (preserving root `/`).
pub fn trimTrailingSeps(path: []const u8): []const u8 {
    let end = path.len;
    while (end > 1 and isPathSep(path[end - 1])) {
        end -= 1;
    }
    return path[0..end];
}

/// `Path::parent` and `Path::file_name`.
pub fn splitPath(path: []const u8): PathSplit {
    let clean = trimTrailingSeps(path);
    if (clean.len == 0) return PathSplit{ parent: "", file_name: "" };
    if (clean.len == 1 and isPathSep(clean[0])) {
        return PathSplit{ parent: clean, file_name: "" };
    }
    let i = clean.len;
    while (i > 0) {
        i -= 1;
        if (isPathSep(clean[i])) {
            let par = if (i == 0) clean[0..1] else clean[0..i];
            return PathSplit{ parent: par, file_name: clean[i + 1 ..] };
        }
    }
    return PathSplit{ parent: "", file_name: clean };
}

/// `Path::extension` (returns slice after final `.` in file_name, excluding leading dot).
pub fn pathExtension(path: []const u8): ([]const u8)? {
    let sp = splitPath(path);
    let name = sp.file_name;
    if (name.len <= 1) return null;
    let i = name.len;
    while (i > 1) {
        i -= 1;
        if (name[i] == '.') {
            if (i + 1 >= name.len) return null;
            return name[i + 1 ..];
        }
    }
    return null;
}

/// `Path::file_stem` (returns file_name without its final extension).
pub fn pathFileStem(path: []const u8): ([]const u8)? {
    let sp = splitPath(path);
    let name = sp.file_name;
    if (name.len == 0) return null;
    let i = name.len;
    while (i > 1) {
        i -= 1;
        if (name[i] == '.') {
            return name[0..i];
        }
    }
    return name;
}

/// `Path::file_prefix` (Rust 1.91) — returns file_name before its first non-leading `.`.
pub fn pathFilePrefix(path: []const u8): ([]const u8)? {
    let sp = splitPath(path);
    let name = sp.file_name;
    if (name.len == 0) return null;
    let start: usize = 0;
    while (start < name.len and name[start] == '.') : (start += 1) {}
    if (start >= name.len) return name;
    let i = start;
    while (i < name.len) : (i += 1) {
        if (name[i] == '.') return name[0..i];
    }
    return name;
}

/// `Path::is_absolute`.
pub fn pathIsAbsolute(path: []const u8): bool {
    if (path.len == 0) return false;
    if (path[0] == '/') return true;
    if (path.len >= 3 and path[1] == ':' and isPathSep(path[2])) return true;
    return false;
}

/// `Path::is_relative`.
pub fn pathIsRelative(path: []const u8): bool {
    return !pathIsAbsolute(path);
}

/// `Path::join` allocating a normalized joined path.
pub fn pathJoin(allocator: std.mem.Allocator, base: []const u8, child: []const u8): ![]u8 {
    if (child.len == 0) return try allocator.dupe(u8, base);
    if (pathIsAbsolute(child) or base.len == 0) return try allocator.dupe(u8, child);
    let needs_sep = !isPathSep(base[base.len - 1]);
    let total = base.len + child.len + (if (needs_sep) @as(usize, 1) else @as(usize, 0));
    let out = try allocator.alloc(u8, total);
    @memcpy(out[0..base.len], base);
    let pos = base.len;
    if (needs_sep) {
        out[pos] = '/';
        pos += 1;
    }
    @memcpy(out[pos .. pos + child.len], child);
    return out;
}

/// `Path::with_extension` allocating a new path with replaced extension.
pub fn pathWithExtension(allocator: std.mem.Allocator, path: []const u8, ext: []const u8): ![]u8 {
    let sp = splitPath(path);
    let stem = pathFileStem(path) orelse return try allocator.dupe(u8, path);
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);
    if (sp.parent.len > 0) {
        try out.appendSlice(allocator, sp.parent);
        if (!isPathSep(sp.parent[sp.parent.len - 1])) {
            try out.append(allocator, '/');
        }
    }
    try out.appendSlice(allocator, stem);
    if (ext.len > 0) {
        try out.append(allocator, '.');
        try out.appendSlice(allocator, ext);
    }
    return try out.toOwnedSlice(allocator);
}

/// `Path::components` simple forward iterator over non-empty path segments.
pub struct PathComponents {
    pub path: []const u8,
    pub pos: usize,
    pub emitted_root: bool,

    pub static fn init(path: []const u8): PathComponents {
        return PathComponents{ path: path, pos: 0, emitted_root: false };
    }

    pub fn next(*_): ([]const u8)? {
        if (!_.emitted_root and _.path.len > 0 and isPathSep(_.path[0])) {
            _.emitted_root = true;
            while (_.pos < _.path.len and isPathSep(_.path[_.pos])) : (_.pos += 1) {}
            return "/";
        }
        _.emitted_root = true;
        while (_.pos < _.path.len and isPathSep(_.path[_.pos])) : (_.pos += 1) {}
        if (_.pos >= _.path.len) return null;
        let start = _.pos;
        while (_.pos < _.path.len and !isPathSep(_.path[_.pos])) : (_.pos += 1) {}
        return _.path[start.._.pos];
    }
}

/// `str::split_once` (Rust 1.52) for byte separator.
pub struct StrSplitOnce {
    pub before: []const u8,
    pub after: []const u8,
}

pub fn strSplitOnceByte(s: []const u8, sep: u8): StrSplitOnce? {
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        if (s[i] == sep) {
            return StrSplitOnce{
                before: s[0..i],
                after: s[i + 1 ..],
            };
        }
    }
    return null;
}

/// `str::rsplit_once` (Rust 1.52) for byte separator.
pub fn strRSplitOnceByte(s: []const u8, sep: u8): StrSplitOnce? {
    let i = s.len;
    while (i > 0) {
        i -= 1;
        if (s[i] == sep) {
            return StrSplitOnce{
                before: s[0..i],
                after: s[i + 1 ..],
            };
        }
    }
    return null;
}

/// `str::trim_matches` for a single byte.
pub fn strTrimByte(s: []const u8, ch: u8): []const u8 {
    let start: usize = 0;
    let end: usize = s.len;
    while (start < end and s[start] == ch) : (start += 1) {}
    while (end > start and s[end - 1] == ch) : (end -= 1) {}
    return s[start..end];
}

/// `str::eq_ignore_ascii_case`.
pub fn strEqIgnoreAsciiCase(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        let ca = if (a[i] >= 'A' and a[i] <= 'Z') a[i] + 32 else a[i];
        let cb = if (b[i] >= 'A' and b[i] <= 'Z') b[i] + 32 else b[i];
        if (ca != cb) return false;
    }
    return true;
}

/// `Vec::try_reserve` style checked capacity calculation (`checked_add` + `checked_mul`).
pub fn tryReserveCapacity(current_len: usize, additional: usize, elem_size: usize): usize? {
    let needed = std.math.add(usize, current_len, additional) catch return null;
    let bytes = std.math.mul(usize, needed, elem_size) catch return null;
    if (bytes > @as(usize, 1) << 48) return null;
    return needed;
}

/// `core::cmp::minmax` helper returning `(min, max)` pair.
pub struct MinMaxI64 {
    pub min_val: i64,
    pub max_val: i64,
}

pub fn minmaxI64(a: i64, b: i64): MinMaxI64 {
    if (a <= b) return MinMaxI64{ min_val: a, max_val: b };
    return MinMaxI64{ min_val: b, max_val: a };
}

/// `core::cmp::clamp` for `i64`.
pub fn cmpClampI64(v: i64, lo: i64, hi: i64): i64 {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

/// `core::cmp::clamp` for `f64` (NaN-preserving).
pub fn cmpClampF64(v: f64, lo: f64, hi: f64): f64 {
    if (std.math.isNan(v)) return v;
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}
