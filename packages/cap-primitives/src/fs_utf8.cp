// UTF-8 path validation, owned Utf8PathBuf manipulation, relative path diffing,
// and portable path normalization utilities for capability-based filesystems.
const std = @import("std");
import { CapIoError } from "./errors.cp";
import { containsNullByte, isAbsolutePath, pathExtension, pathFileName } from "./path_sandbox.cp";

/// Validate that a byte slice is well-formed UTF-8 and contains no embedded NUL bytes.
pub fn validateUtf8Path(raw: []const u8): void! {
    if (raw.len == 0) {
        return CapIoError.InvalidInput;
    }
    if (containsNullByte(raw)) {
        return CapIoError.NullByteInPath;
    }
    if (!std.unicode.utf8ValidateSlice(raw)) {
        return CapIoError.InvalidData;
    }
}

/// Owned UTF-8 path buffer with rich manipulation helpers.
pub struct Utf8PathBuf {
    allocator: std.mem.Allocator;
    buf: std.ArrayListUnmanaged(u8);

    pub static fn init(allocator: std.mem.Allocator): Utf8PathBuf {
        return .{
            .allocator = allocator,
            .buf = .empty,
        };
    }

    pub static fn fromSlice(allocator: std.mem.Allocator, text: []const u8): Utf8PathBuf! {
        try validateUtf8Path(text);
        let out = Utf8PathBuf.init(allocator);
        errdefer out.deinit();
        try out.buf.appendSlice(allocator, text);
        return out;
    }

    pub fn deinit(*_) {
        _.buf.deinit(_.allocator);
    }

    pub fn asStr(): []const u8 {
        return _.buf.items;
    }

    pub fn len(): usize {
        return _.buf.items.len;
    }

    pub fn isEmpty(): bool {
        return _.buf.items.len == 0;
    }

    pub fn isAbsolute(): bool {
        return isAbsolutePath(_.buf.items);
    }

    pub fn isRelative(): bool {
        return !_.isAbsolute();
    }

    pub fn fileName(): ([]const u8)? {
        return pathFileName(_.buf.items);
    }

    pub fn extension(): ([]const u8)? {
        return pathExtension(_.buf.items);
    }

    /// Return the filename without its final extension (file stem), or null if none.
    pub fn fileStem(): ([]const u8)? {
        const name = _.fileName() orelse return null;
        const dot = std.mem.lastIndexOfScalar(u8, name, '.') orelse return name;
        if (dot == 0) return name;
        return name[0..dot];
    }

    /// Return the parent directory slice, or null if there is no parent.
    pub fn parent(): ([]const u8)? {
        if (_.buf.items.len == 0) return null;
        let trimmed = _.buf.items;
        while (trimmed.len > 1 && trimmed[trimmed.len - 1] == '/') {
            trimmed = trimmed[0..trimmed.len - 1];
        }
        if (std.mem.eql(u8, trimmed, "/")) {
            return null;
        }
        const slash = std.mem.lastIndexOfScalar(u8, trimmed, '/') orelse return "";
        if (slash == 0) return "/";
        return trimmed[0..slash];
    }

    /// Push a path segment onto this buffer (rejecting NUL bytes and invalid UTF-8).
    pub fn push(*_, segment: []const u8): void! {
        try validateUtf8Path(segment);
        if (isAbsolutePath(segment)) {
            _.buf.clearRetainingCapacity();
            try _.buf.appendSlice(_.allocator, segment);
            return;
        }
        if (_.buf.items.len > 0 && _.buf.items[_.buf.items.len - 1] != '/') {
            try _.buf.append(_.allocator, '/');
        }
        try _.buf.appendSlice(_.allocator, segment);
    }

    /// Pop the last path component; returns true if the path was shortened.
    pub fn pop(*_): bool {
        if (p := _.parent()) {
            _.buf.items.len = p.len;
            return true;
        }
        return false;
    }

    /// Replace the filename component with `new_name`.
    pub fn setFileName(*_, new_name: []const u8): void! {
        try validateUtf8Path(new_name);
        if (_.fileName() != null) {
            * = _.pop();
        }
        try _.push(new_name);
    }

    /// Replace or append the file extension (without leading `.`).
    pub fn setExtension(*_, ext: []const u8): bool! {
        if (containsNullByte(ext) || !std.unicode.utf8ValidateSlice(ext)) {
            return CapIoError.InvalidData;
        }
        const name = _.fileName() orelse return false;
        const name_start = _.buf.items.len - name.len;
        if (dot := std.mem.lastIndexOfScalar(u8, name, '.')) {
            if (dot > 0) {
                _.buf.items.len = name_start + dot;
            }
        }
        if (ext.len > 0) {
            try _.buf.append(_.allocator, '.');
            try _.buf.appendSlice(_.allocator, ext);
        }
        return true;
    }

    pub fn clone(allocator: std.mem.Allocator): Utf8PathBuf! {
        let out = Utf8PathBuf.init(allocator);
        errdefer out.deinit();
        try out.buf.appendSlice(allocator, _.buf.items);
        return out;
    }

    pub fn eqlSlice(other: []const u8): bool {
        return std.mem.eql(u8, _.buf.items, other);
    }
}

/// Normalize a path lexically (collapsing `.` and redundant `/`, resolving interior `..`).
/// Preserves leading `/` for absolute paths; preserves leading `..` for relative paths.
pub fn normalizeLexicalAlloc(allocator: std.mem.Allocator, raw: []const u8): ([]u8)! {
    try validateUtf8Path(raw);
    const abs = isAbsolutePath(raw);

    let segs: std.ArrayListUnmanaged([]const u8) = .empty;
    defer segs.deinit(allocator);

    let pos: usize = 0;
    while (pos < raw.len) {
        while (pos < raw.len && raw[pos] == '/') {
            pos += 1;
        }
        if (pos >= raw.len) break;
        const start = pos;
        while (pos < raw.len && raw[pos] != '/') {
            pos += 1;
        }
        const seg = raw[start..pos];
        if (std.mem.eql(u8, seg, ".")) {
            continue;
        }
        if (std.mem.eql(u8, seg, "..")) {
            if (segs.items.len > 0 && !std.mem.eql(u8, segs.items[segs.items.len - 1], "..")) {
                * = segs.pop();
            } else if (!abs) {
                try segs.append(allocator, "..");
            }
            continue;
        }
        try segs.append(allocator, seg);
    }

    if (segs.items.len == 0) {
        return allocator.dupe(u8, if (abs) "/" else ".");
    }

    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);
    if (abs) {
        try out.append(allocator, '/');
    }
    let i: usize = 0;
    while (i < segs.items.len) {
        if (i > 0) try out.append(allocator, '/');
        try out.appendSlice(allocator, segs.items[i]);
        i += 1;
    }
    return out.toOwnedSlice(allocator);
}

/// Compute a relative path from `base` to `target` (both normalized paths of the same rootedness).
pub fn diffPathsAlloc(allocator: std.mem.Allocator, base: []const u8, target: []const u8): ([]u8)! {
    const nb = try normalizeLexicalAlloc(allocator, base);
    defer allocator.free(nb);
    const nt = try normalizeLexicalAlloc(allocator, target);
    defer allocator.free(nt);

    if (isAbsolutePath(nb) != isAbsolutePath(nt)) {
        return CapIoError.InvalidInput;
    }

    let b_segs: std.ArrayListUnmanaged([]const u8) = .empty;
    defer b_segs.deinit(allocator);
    let t_segs: std.ArrayListUnmanaged([]const u8) = .empty;
    defer t_segs.deinit(allocator);

    try splitSegments(allocator, nb, &b_segs);
    try splitSegments(allocator, nt, &t_segs);

    let common: usize = 0;
    while (common < b_segs.items.len && common < t_segs.items.len) {
        if (!std.mem.eql(u8, b_segs.items[common], t_segs.items[common])) {
            break;
        }
        common += 1;
    }

    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);

    let up: usize = b_segs.items.len - common;
    let first = true;
    while (up > 0) {
        if (!first) try out.append(allocator, '/');
        try out.appendSlice(allocator, "..");
        first = false;
        up -= 1;
    }

    let j: usize = common;
    while (j < t_segs.items.len) {
        if (!first) try out.append(allocator, '/');
        try out.appendSlice(allocator, t_segs.items[j]);
        first = false;
        j += 1;
    }

    if (out.items.len == 0) {
        return allocator.dupe(u8, ".");
    }
    return out.toOwnedSlice(allocator);
}

fn splitSegments(allocator: std.mem.Allocator, path: []const u8, out: *std.ArrayListUnmanaged([]const u8)): void! {
    let pos: usize = 0;
    while (pos < path.len) {
        while (pos < path.len && path[pos] == '/') {
            pos += 1;
        }
        if (pos >= path.len) break;
        const start = pos;
        while (pos < path.len && path[pos] != '/') {
            pos += 1;
        }
        const seg = path[start..pos];
        if (!std.mem.eql(u8, seg, ".")) {
            try out.append(allocator, seg);
        }
    }
}

/// Count the number of normal path components in a normalized relative path.
pub fn componentDepth(path: []const u8): usize {
    if (path.len == 0 || std.mem.eql(u8, path, ".") || std.mem.eql(u8, path, "/")) {
        return 0;
    }
    let count: usize = 0;
    let pos: usize = 0;
    while (pos < path.len) {
        while (pos < path.len && path[pos] == '/') {
            pos += 1;
        }
        if (pos >= path.len) break;
        const start = pos;
        while (pos < path.len && path[pos] != '/') {
            pos += 1;
        }
        const seg = path[start..pos];
        if (!std.mem.eql(u8, seg, ".")) {
            count += 1;
        }
    }
    return count;
}

/// Return true if `path` has a case-insensitive extension equal to `ext` (without leading `.`).
pub fn hasExtensionIgnoreCase(path: []const u8, ext: []const u8): bool {
    const actual = pathExtension(path) orelse return false;
    return std.ascii.eqlIgnoreCase(actual, ext);
}
