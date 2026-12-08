// packages/memfs/src/path_util.cp
// POSIX path normalization, resolution, step splitting, symlink path joining, glob matching, and encoding helpers
// Migrated from @jsonjoy.com/fs-core/lib/util.js, @jsonjoy.com/fs-node-utils/lib/path.js & encoding.js, @jsonjoy.com/fs-node/lib/glob.js

const std = @import("std");
import { SEP, Encoding } from "./constants.cp";
import { FsError } from "./errors.cp";

/// Check if a path is absolute (starts with '/')
pub fn isAbsolute(path: []const u8): bool {
    return path.len > 0 && path[0] == SEP;
}

/// Check if a path contains a NUL byte (invalid in POSIX paths)
pub fn validatePath(path: []const u8): void! {
    for (i of 0..path.len) {
        if (path[i] == 0) {
            return FsError.ERR_INVALID_ARG_VALUE;
        }
    }
}

/// Check if a path ends with '/' or '/.' (indicates directory-only resolution)
pub fn endsWithSep(path: []const u8): bool {
    if (path.len <= 1) return false;
    let i = path.len - 1;
    let ch = path[i];
    if (ch == '.' && i > 0) {
        i -= 1;
        ch = path[i];
    }
    return ch == SEP;
}

/// Strip trailing slashes while preserving "/" for root
pub fn stripTrailingSlashes(path: []const u8): []const u8 {
    let end = path.len;
    while (end > 1 && path[end - 1] == SEP) {
        end -= 1;
    }
    return path[0..end];
}

/// Normalize a POSIX path: collapses repeated '/', resolves '.' and '..' segments
pub fn normalizePath(alloc: std.mem.Allocator, raw: []const u8): ([]u8)! {
    if (raw.len == 0) {
        return alloc.dupe(u8, ".");
    }
    const abs = raw[0] == SEP;
    let segments = std.ArrayListUnmanaged([]const u8).empty;
    defer segments.deinit(alloc);

    let i: usize = 0;
    while (i < raw.len) {
        while (i < raw.len && raw[i] == SEP) {
            i += 1;
        }
        if (i >= raw.len) break;
        const start = i;
        while (i < raw.len && raw[i] != SEP) {
            i += 1;
        }
        const seg = raw[start..i];
        if (std.mem.eql(u8, seg, ".")) {
            continue;
        }
        if (std.mem.eql(u8, seg, "..")) {
            if (segments.items.len > 0 && !std.mem.eql(u8, segments.items[segments.items.len - 1], "..")) {
                * = segments.pop();
            } else if (!abs) {
                try segments.append(alloc, "..");
            }
            continue;
        }
        try segments.append(alloc, seg);
    }

    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(alloc);

    if (abs) {
        try out.append(alloc, SEP);
    }
    for (idx of 0..segments.items.len) {
        if (idx > 0) {
            try out.append(alloc, SEP);
        }
        try out.appendSlice(alloc, segments.items[idx]);
    }
    if (out.items.len == 0) {
        try out.append(alloc, '.');
    }
    return out.toOwnedSlice(alloc);
}

/// Resolve a path against a working directory `cwd` into a normalized absolute POSIX path
pub fn resolvePath(alloc: std.mem.Allocator, cwd: []const u8, target: []const u8): ([]u8)! {
    try validatePath(target);
    if (target.len == 0) {
        return normalizePath(alloc, if (cwd.len == 0) "/" else cwd);
    }
    if (isAbsolute(target)) {
        return normalizePath(alloc, target);
    }
    const base = if (cwd.len == 0) "/" else cwd;
    let combined = std.ArrayListUnmanaged(u8).empty;
    defer combined.deinit(alloc);
    try combined.appendSlice(alloc, base);
    if (base[base.len - 1] != SEP) {
        try combined.append(alloc, SEP);
    }
    try combined.appendSlice(alloc, target);
    return normalizePath(alloc, combined.items);
}

/// Join two path segments and normalize
pub fn joinPaths(alloc: std.mem.Allocator, a: []const u8, b: []const u8): ([]u8)! {
    if (a.len == 0) return normalizePath(alloc, b);
    if (b.len == 0) return normalizePath(alloc, a);
    let combined = std.ArrayListUnmanaged(u8).empty;
    defer combined.deinit(alloc);
    try combined.appendSlice(alloc, a);
    if (a[a.len - 1] != SEP && b[0] != SEP) {
        try combined.append(alloc, SEP);
    }
    try combined.appendSlice(alloc, b);
    return normalizePath(alloc, combined.items);
}

/// Return the directory name of a POSIX path (zero-allocation slice view where possible)
pub fn dirname(path: []const u8): []const u8 {
    if (path.len == 0) return ".";
    let end = path.len;
    while (end > 1 && path[end - 1] == SEP) {
        end -= 1;
    }
    if (end == 1 && path[0] == SEP) return "/";
    let i = end;
    while (i > 0) {
        i -= 1;
        if (path[i] == SEP) {
            if (i == 0) return "/";
            while (i > 1 && path[i - 1] == SEP) {
                i -= 1;
            }
            return path[0..i];
        }
    }
    return ".";
}

/// Return the base file/directory name of a POSIX path
pub fn basename(path: []const u8): []const u8 {
    if (path.len == 0) return "";
    let end = path.len;
    while (end > 0 && path[end - 1] == SEP) {
        end -= 1;
    }
    if (end == 0) return "";
    let i = end;
    while (i > 0) {
        i -= 1;
        if (path[i] == SEP) {
            return path[(i + 1)..end];
        }
    }
    return path[0..end];
}

/// Return the file extension including leading '.' (or empty slice if none)
pub fn extname(path: []const u8): []const u8 {
    const base = basename(path);
    if (base.len <= 1) return "";
    let i = base.len;
    while (i > 0) {
        i -= 1;
        if (base[i] == '.') {
            if (i == 0) return "";
            return base[i..base.len];
        }
    }
    return "";
}

/// Split an absolute or relative POSIX path into individual non-empty path steps.
/// Note: returns slices pointing into `path` (caller owns only the ArrayList).
pub fn splitSteps(alloc: std.mem.Allocator, path: []const u8): std.ArrayListUnmanaged([]const u8)! {
    let steps = std.ArrayListUnmanaged([]const u8).empty;
    errdefer steps.deinit(alloc);

    let i: usize = 0;
    while (i < path.len) {
        while (i < path.len && path[i] == SEP) {
            i += 1;
        }
        if (i >= path.len) break;
        const start = i;
        while (i < path.len && path[i] != SEP) {
            i += 1;
        }
        const seg = path[start..i];
        if (seg.len > 0) {
            try steps.append(alloc, seg);
        }
    }
    return steps;
}

/// Split a path into owned step strings (each duplicated with `alloc`)
pub fn splitOwnedSteps(alloc: std.mem.Allocator, path: []const u8): std.ArrayListUnmanaged([]u8)! {
    let steps = std.ArrayListUnmanaged([]u8).empty;
    errdefer {
        for (i of 0..steps.items.len) {
            alloc.free(steps.items[i]);
        }
        steps.deinit(alloc);
    }

    let i: usize = 0;
    while (i < path.len) {
        while (i < path.len && path[i] == SEP) {
            i += 1;
        }
        if (i >= path.len) break;
        const start = i;
        while (i < path.len && path[i] != SEP) {
            i += 1;
        }
        const seg = path[start..i];
        if (seg.len > 0) {
            try steps.append(alloc, try alloc.dupe(u8, seg));
        }
    }
    return steps;
}

/// Free a list of owned step strings
pub fn freeOwnedSteps(alloc: std.mem.Allocator, steps: *std.ArrayListUnmanaged([]u8)) {
    for (i of 0..steps.items.len) {
        alloc.free(steps.items[i]);
    }
    steps.deinit(alloc);
}

/// Join path steps into an absolute POSIX path ("/" if empty)
pub fn joinSteps(alloc: std.mem.Allocator, steps: []const []const u8): ([]u8)! {
    if (steps.len == 0) {
        return alloc.dupe(u8, "/");
    }
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(alloc);
    for (i of 0..steps.len) {
        try out.append(alloc, SEP);
        try out.appendSlice(alloc, steps[i]);
    }
    return out.toOwnedSlice(alloc);
}

/// Compute relative path from `from_abs` to `to_abs` (both normalized absolute paths)
pub fn relativePath(alloc: std.mem.Allocator, from_abs: []const u8, to_abs: []const u8): ([]u8)! {
    let from_steps = try splitSteps(alloc, from_abs);
    defer from_steps.deinit(alloc);
    let to_steps = try splitSteps(alloc, to_abs);
    defer to_steps.deinit(alloc);

    let common: usize = 0;
    while (common < from_steps.items.len && common < to_steps.items.len &&
        std.mem.eql(u8, from_steps.items[common], to_steps.items[common]))
    {
        common += 1;
    }

    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(alloc);

    let first = true;
    let up_idx: usize = common;
    while (up_idx < from_steps.items.len) : (up_idx += 1) {
        if (!first) try out.append(alloc, SEP);
        try out.appendSlice(alloc, "..");
        first = false;
    }
    let idx: usize = common;
    while (idx < to_steps.items.len) : (idx += 1) {
        if (!first) try out.append(alloc, SEP);
        try out.appendSlice(alloc, to_steps.items[idx]);
        first = false;
    }
    if (out.items.len == 0) {
        return alloc.dupe(u8, "");
    }
    return out.toOwnedSlice(alloc);
}

/// Check if `child_abs` is inside or equal to `parent_abs`
pub fn isSubpath(parent_abs: []const u8, child_abs: []const u8): bool {
    if (std.mem.eql(u8, parent_abs, "/")) return true;
    if (child_abs.len < parent_abs.len) return false;
    if (!std.mem.eql(u8, child_abs[0..parent_abs.len], parent_abs)) return false;
    return child_abs.len == parent_abs.len || child_abs[parent_abs.len] == SEP;
}

/// Match a single path segment against a glob pattern supporting `*`, `?`, and `[abc]` / `[a-z]`
pub fn globMatchSegment(pattern: []const u8, text: []const u8): bool {
    let pi: usize = 0;
    let ti: usize = 0;
    let star_pi: usize? = null;
    let star_ti: usize = 0;

    while (ti < text.len) {
        if (pi < pattern.len && pattern[pi] == '*') {
            star_pi = pi;
            star_ti = ti;
            pi += 1;
        } else if (pi < pattern.len && pattern[pi] == '?') {
            pi += 1;
            ti += 1;
        } else if (pi < pattern.len && pattern[pi] == '[') {
            // Character class [abc] or [!abc] or [a-z]
            let end = pi + 1;
            let negate = false;
            if (end < pattern.len && (pattern[end] == '!' || pattern[end] == '^')) {
                negate = true;
                end += 1;
            }
            let matched = false;
            let found_close = false;
            while (end < pattern.len) {
                if (pattern[end] == ']') {
                    found_close = true;
                    break;
                }
                if (end + 2 < pattern.len && pattern[end + 1] == '-' && pattern[end + 2] != ']') {
                    if (text[ti] >= pattern[end] && text[ti] <= pattern[end + 2]) {
                        matched = true;
                    }
                    end += 3;
                } else {
                    if (text[ti] == pattern[end]) {
                        matched = true;
                    }
                    end += 1;
                }
            }
            if (found_close && (matched != negate)) {
                pi = end + 1;
                ti += 1;
            } else if (sp := star_pi) {
                pi = sp + 1;
                star_ti += 1;
                ti = star_ti;
            } else {
                return false;
            }
        } else if (pi < pattern.len && pattern[pi] == text[ti]) {
            pi += 1;
            ti += 1;
        } else if (sp := star_pi) {
            pi = sp + 1;
            star_ti += 1;
            ti = star_ti;
        } else {
            return false;
        }
    }

    while (pi < pattern.len && pattern[pi] == '*') {
        pi += 1;
    }
    return pi == pattern.len;
}

/// Match a full path (split into steps) against a glob pattern supporting `**` recursive wildcards
pub fn matchGlobSteps(pat_steps: []const []const u8, path_steps: []const []const u8): bool {
    return matchGlobStepsAt(pat_steps, 0, path_steps, 0);
}

fn matchGlobStepsAt(
    pat_steps: []const []const u8,
    pi: usize,
    path_steps: []const []const u8,
    ti: usize,
): bool {
    if (pi == pat_steps.len && ti == path_steps.len) return true;
    if (pi == pat_steps.len) return false;

    if (std.mem.eql(u8, pat_steps[pi], "**")) {
        // '**' matches zero or more path segments
        let next_pi = pi + 1;
        while (next_pi < pat_steps.len && std.mem.eql(u8, pat_steps[next_pi], "**")) {
            next_pi += 1;
        }
        if (next_pi == pat_steps.len) return true;
        let k = ti;
        while (k <= path_steps.len) {
            if (matchGlobStepsAt(pat_steps, next_pi, path_steps, k)) {
                return true;
            }
            k += 1;
        }
        return false;
    }

    if (ti == path_steps.len) return false;
    if (!globMatchSegment(pat_steps[pi], path_steps[ti])) return false;
    return matchGlobStepsAt(pat_steps, pi + 1, path_steps, ti + 1);
}

/// Convert Unix timestamp in seconds (f64) to milliseconds (i64)
pub fn toUnixTimestampMs(seconds: f64): i64 {
    return (seconds * 1000.0) as i64;
}

/// Convert milliseconds (i64) to Unix timestamp in seconds (f64)
pub fn fromUnixTimestampMs(ms: i64): f64 {
    return (ms as f64) / 1000.0;
}

/// Encode raw bytes into the requested Encoding
pub fn encodeBytes(alloc: std.mem.Allocator, data: []const u8, enc: Encoding): ([]u8)! {
    return switch (enc) {
        .Utf8, .Latin1, .Buffer => alloc.dupe(u8, data),
        .Ascii => {
            let out = try alloc.alloc(u8, data.len);
            for (i of 0..data.len) {
                out[i] = data[i] & 0x7F;
            }
            return out;
        },
        .Hex => {
            const digits = "0123456789abcdef";
            let out = try alloc.alloc(u8, data.len * 2);
            for (i of 0..data.len) {
                const b = data[i];
                out[i * 2] = digits[b >> 4];
                out[i * 2 + 1] = digits[b & 0x0F];
            }
            return out;
        },
        .Base64 => encodeBase64(alloc, data, false),
        .Base64Url => encodeBase64(alloc, data, true),
        .Utf16le => alloc.dupe(u8, data),
    };
}

/// Decode encoded string bytes back into raw bytes
pub fn decodeBytes(alloc: std.mem.Allocator, text: []const u8, enc: Encoding): ([]u8)! {
    return switch (enc) {
        .Utf8, .Latin1, .Buffer, .Utf16le => alloc.dupe(u8, text),
        .Ascii => {
            let out = try alloc.alloc(u8, text.len);
            for (i of 0..text.len) {
                out[i] = text[i] & 0x7F;
            }
            return out;
        },
        .Hex => decodeHex(alloc, text),
        .Base64 => decodeBase64(alloc, text, false),
        .Base64Url => decodeBase64(alloc, text, true),
    };
}

fn hexVal(ch: u8): u8? {
    if (ch >= '0' && ch <= '9') return ch - '0';
    if (ch >= 'a' && ch <= 'f') return ch - 'a' + 10;
    if (ch >= 'A' && ch <= 'F') return ch - 'A' + 10;
    return null;
}

fn decodeHex(alloc: std.mem.Allocator, text: []const u8): ([]u8)! {
    const pairs = text.len / 2;
    let out = try alloc.alloc(u8, pairs);
    errdefer alloc.free(out);
    for (i of 0..pairs) {
        const hi = hexVal(text[i * 2]) ?? return FsError.InvalidEncoding;
        const lo = hexVal(text[i * 2 + 1]) ?? return FsError.InvalidEncoding;
        out[i] = (hi << 4) | lo;
    }
    return out;
}

fn encodeBase64(alloc: std.mem.Allocator, data: []const u8, url_safe: bool): ([]u8)! {
    const alphabet = if (url_safe)
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_"
    else
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(alloc);

    let i: usize = 0;
    while (i < data.len) {
        const b0: u32 = data[i];
        const has1 = i + 1 < data.len;
        const has2 = i + 2 < data.len;
        const b1: u32 = if (has1) data[i + 1] else 0;
        const b2: u32 = if (has2) data[i + 2] else 0;
        const triple: u32 = (b0 << 16) | (b1 << 8) | b2;

        try out.append(alloc, alphabet[(triple >> 18) & 0x3F]);
        try out.append(alloc, alphabet[(triple >> 12) & 0x3F]);
        if (has1) {
            try out.append(alloc, alphabet[(triple >> 6) & 0x3F]);
        } else if (!url_safe) {
            try out.append(alloc, '=');
        }
        if (has2) {
            try out.append(alloc, alphabet[triple & 0x3F]);
        } else if (!url_safe) {
            try out.append(alloc, '=');
        }
        i += 3;
    }
    return out.toOwnedSlice(alloc);
}

fn b64Val(ch: u8, url_safe: bool): u8? {
    if (ch >= 'A' && ch <= 'Z') return ch - 'A';
    if (ch >= 'a' && ch <= 'z') return ch - 'a' + 26;
    if (ch >= '0' && ch <= '9') return ch - '0' + 52;
    if (!url_safe) {
        if (ch == '+') return 62;
        if (ch == '/') return 63;
    } else {
        if (ch == '-') return 62;
        if (ch == '_') return 63;
    }
    return null;
}

fn decodeBase64(alloc: std.mem.Allocator, text: []const u8, url_safe: bool): ([]u8)! {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(alloc);

    let buf: u32 = 0;
    let bits: u32 = 0;
    for (i of 0..text.len) {
        const ch = text[i];
        if (ch == '=' || ch == ' ' || ch == '\n' || ch == '\r' || ch == '\t') {
            continue;
        }
        const v = b64Val(ch, url_safe) ?? return FsError.InvalidEncoding;
        buf = (buf << 6) | @as(u32, v);
        bits += 6;
        if (bits >= 8) {
            bits -= 8;
            const sh: u5 = @intCast(bits);
            try out.append(alloc, @as(u8, @truncate(buf >> sh)));
        }
    }
    return out.toOwnedSlice(alloc);
}
