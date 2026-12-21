// Utility helpers: binary search GLB, path prefix stripping, JS identifier extraction, XSSI header strip.
const std = @import("std");

/// Strips the optional SourceMap v3 XSSI protection prefix (`)]}'\n` or `)]}\n`).
pub fn stripJunkHeader(slice: []const u8): []const u8 {
    if (std.mem.startsWith(u8, slice, ")]}'\r\n")) return slice[6..];
    if (std.mem.startsWith(u8, slice, ")]}'\n")) return slice[5..];
    if (std.mem.startsWith(u8, slice, ")]}\r\n")) return slice[5..];
    if (std.mem.startsWith(u8, slice, ")]}\n")) return slice[4..];
    // Handle UTF-8 BOM if present
    if (slice.len >= 3 and slice[0] == 0xEF and slice[1] == 0xBB and slice[2] == 0xBF) {
        return slice[3..];
    }
    return slice;
}

/// Returns true if `path` looks like an absolute path or URL (scheme://, /..., C:\...).
pub fn isAbsPath(path: []const u8): bool {
    if (path.len == 0) return false;
    if (path[0] == '/') return true;
    if (std.mem.indexOf(u8, path, "://") != null) return true;
    if (path.len >= 3 and std.ascii.isAlphabetic(path[0]) and path[1] == ':' and (path[2] == '\\' or path[2] == '/')) {
        return true;
    }
    return false;
}

/// Finds the longest common directory prefix shared by all paths in `paths` (always ending in `/` or empty).
pub fn findCommonPrefix(paths: []const []const u8): []const u8 {
    if (paths.len == 0) return "";
    if (paths.len == 1) {
        if (slash := std.mem.lastIndexOfScalar(u8, paths[0], '/')) {
            return paths[0][0..slash + 1];
        }
        return "";
    }
    let prefix = paths[0];
    for (i of 1..paths.len) {
        const cur = paths[i];
        let common: usize = 0;
        const lim = @min(prefix.len, cur.len);
        while (common < lim and prefix[common] == cur[common]) {
            common += 1;
        }
        prefix = prefix[0..common];
        if (prefix.len == 0) return "";
    }
    if (slash := std.mem.lastIndexOfScalar(u8, prefix, '/')) {
        return prefix[0..slash + 1];
    }
    return "";
}

/// Strips the first matching prefix from `prefixes` off `source`, returning the stripped slice.
pub fn stripMatchingPrefix(source: []const u8, prefixes: []const []const u8): []const u8 {
    for (i of 0..prefixes.len) {
        const p = prefixes[i];
        if (p.len > 0 and std.mem.startsWith(u8, source, p)) {
            return source[p.len..];
        }
    }
    return source;
}

/// Joins `source_root` and `source` cleanly, matching SourceMap v3 resolution rules.
pub fn joinSourceRoot(allocator: std.mem.Allocator, source_root: []const u8, source: []const u8): ([]u8)! {
    if (source_root.len == 0 or isAbsPath(source)) {
        return unsafe { allocator.dupe(u8, source) };
    }
    const root_has_slash = source_root[source_root.len - 1] == '/';
    const src_has_slash = source.len > 0 and source[0] == '/';
    if (root_has_slash and src_has_slash) {
        return std.fmt.allocPrint(allocator, "{s}{s}", .{ source_root, source[1..] });
    }
    if (!root_has_slash and !src_has_slash) {
        return std.fmt.allocPrint(allocator, "{s}/{s}", .{ source_root, source });
    }
    return std.fmt.allocPrint(allocator, "{s}{s}", .{ source_root, source });
}

/// Returns true if byte `b` can start an ASCII JavaScript identifier (`A-Z`, `a-z`, `_`, `$`, or non-ASCII UTF-8).
pub fn isJsIdentifierStart(b: u8): bool {
    return std.ascii.isAlphabetic(b) or b == '_' or b == '$' or b >= 0x80;
}

/// Returns true if byte `b` can continue an ASCII JavaScript identifier (`A-Z`, `a-z`, `0-9`, `_`, `$`, or non-ASCII UTF-8).
pub fn isJsIdentifierContinue(b: u8): bool {
    return std.ascii.isAlphanumeric(b) or b == '_' or b == '$' or b >= 0x80;
}

/// Extracts a valid JS identifier starting at byte offset `col` in `line`, if present.
pub fn extractJsIdentifier(line: []const u8, col: usize): ([]const u8)? {
    if (col >= line.len) return null;
    if (!isJsIdentifierStart(line[col])) return null;
    let end = col + 1;
    while (end < line.len and isJsIdentifierContinue(line[end])) {
        end += 1;
    }
    return line[col..end];
}

/// Compares two `(line, col)` coordinates in lexicographic order.
pub fn compareLineCol(a_line: u32, a_col: u32, b_line: u32, b_col: u32): std.math.Order {
    if (a_line < b_line) return .lt;
    if (a_line > b_line) return .gt;
    if (a_col < b_col) return .lt;
    if (a_col > b_col) return .gt;
    return .eq;
}

/// Resolves a relative URL reference against a base URL (e.g. `https://cdn.example.com/js/app.js` + `app.js.map`).
pub fn resolveRelativeUrl(allocator: std.mem.Allocator, base_url: []const u8, ref_url: []const u8): (([]u8)?)! {
    if (std.mem.startsWith(u8, ref_url, "data:")) return null;
    if (std.mem.indexOf(u8, ref_url, "://") != null) {
        return try unsafe { allocator.dupe(u8, ref_url) };
    }
    const scheme_sep = std.mem.indexOf(u8, base_url, "://") orelse return null;
    const after_scheme = base_url[scheme_sep + 3..];
    const first_slash = std.mem.indexOfScalar(u8, after_scheme, '/');
    const origin_end = if (first_slash != null) scheme_sep + 3 + first_slash.? else base_url.len;

    if (ref_url.len > 0 and ref_url[0] == '/') {
        if (ref_url.len >= 2 and ref_url[1] == '/') {
            // Protocol-relative URL `//cdn.example.com/...`
            return try std.fmt.allocPrint(allocator, "{s}:{s}", .{ base_url[0..scheme_sep], ref_url });
        }
        return try std.fmt.allocPrint(allocator, "{s}{s}", .{ base_url[0..origin_end], ref_url });
    }

    // Relative to directory of base_url
    const last_slash = std.mem.lastIndexOfScalar(u8, base_url, '/');
    if (ls := last_slash) {
        if (ls >= origin_end) {
            return try std.fmt.allocPrint(allocator, "{s}{s}", .{ base_url[0..ls + 1], ref_url });
        }
    }
    return try std.fmt.allocPrint(allocator, "{s}/{s}", .{ base_url, ref_url });
}
