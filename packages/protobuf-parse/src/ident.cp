// ident.cp — Protobuf identifiers and path types
// Ported from crates.io/protobuf-parse@3.7.2:
//   protobuf_ident.rs, protobuf_abs_path.rs, protobuf_rel_path.rs,
//   protobuf_path.rs, proto_path.rs, rel_path.rs, path.rs

const std = @import("std");

import { OwnedBytes } from "cap:col";

pub err PathError {
    EmptyIdent,
    InvalidIdentChar,
    InvalidAbsPath,
    InvalidRelPath,
    InvalidProtoPath,
    OutOfMemory,
}

/// Single identifier in a `.proto` file (cannot be empty or contain `/`, `.`, `:`, `(`, `)`).
pub struct ProtobufIdent {
    raw: []const u8,

    pub static fn init(s: []const u8): ProtobufIdent! {
        if (s.len == 0) return error.EmptyIdent;
        for (c of s) {
            if (c == '/' or c == '.' or c == ':' or c == '(' or c == ')') {
                return error.InvalidIdentChar;
            }
        }
        return ProtobufIdent{ .raw = s };
    }

    pub static fn initOwned(allocator: std.mem.Allocator, s: []const u8): ProtobufIdent! {
        const checked = try ProtobufIdent.init(s);
        const dup = try unsafe { allocator.dupe(u8, checked.raw) };
        return ProtobufIdent{ .raw = dup };
    }

    pub fn deinit(_: ProtobufIdent, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.raw); }
    }

    pub fn asStr(_: ProtobufIdent): []const u8 {
        return _.raw;
    }

    pub fn eql(_: ProtobufIdent, other: ProtobufIdent): bool {
        return std.mem.eql(u8, _.raw, other.raw);
    }

    pub fn eqlStr(_: ProtobufIdent, other: []const u8): bool {
        return std.mem.eql(u8, _.raw, other);
    }
}

/// Relative dot-separated protobuf path, e.g. `""` or `"foo.bar.Baz"` (never starts or ends with `.`).
pub struct ProtobufRelPath {
    path: []const u8,

    pub static fn empty(allocator: std.mem.Allocator): ProtobufRelPath! {
        const buf = try unsafe { allocator.alloc(u8, 0) };
        return ProtobufRelPath{ .path = buf };
    }

    pub static fn fromSlice(allocator: std.mem.Allocator, s: []const u8): ProtobufRelPath! {
        if (s.len > 0) {
            if (s[0] == '.' or s[s.len - 1] == '.') return error.InvalidRelPath;
            if (std.mem.indexOf(u8, s, "..") != null) return error.InvalidRelPath;
        }
        const dup = try unsafe { allocator.dupe(u8, s) };
        return ProtobufRelPath{ .path = dup };
    }

    pub static fn fromIdent(allocator: std.mem.Allocator, ident: ProtobufIdent): ProtobufRelPath! {
        return ProtobufRelPath.fromSlice(allocator, ident.asStr());
    }

    pub fn deinit(*_: ProtobufRelPath, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.path); }
        _.path = "";
    }

    pub fn clone(_: ProtobufRelPath, allocator: std.mem.Allocator): ProtobufRelPath! {
        return ProtobufRelPath.fromSlice(allocator, _.path);
    }

    pub fn asStr(_: ProtobufRelPath): []const u8 {
        return _.path;
    }

    pub fn isEmpty(_: ProtobufRelPath): bool {
        return _.path.len == 0;
    }

    pub fn eql(_: ProtobufRelPath, other: ProtobufRelPath): bool {
        return std.mem.eql(u8, _.path, other.path);
    }

    pub fn eqlStr(_: ProtobufRelPath, s: []const u8): bool {
        return std.mem.eql(u8, _.path, s);
    }

    /// Returns the first component before `.` and the remainder, or null if empty.
    pub fn splitFirstComp(_: ProtobufRelPath): SplitRelResult? {
        if (_.path.len == 0) return null;
        if (idx := std.mem.indexOfScalar(u8, _.path, '.')) {
            return SplitRelResult{
                .first = _.path[0..idx],
                .rem = _.path[idx + 1 ..],
            };
        }
        return SplitRelResult{
            .first = _.path,
            .rem = "",
        };
    }

    /// Returns the parent prefix and last component, or null if empty.
    pub fn splitLastComp(_: ProtobufRelPath): SplitLastResult? {
        if (_.path.len == 0) return null;
        if (idx := std.mem.lastIndexOfScalar(u8, _.path, '.')) {
            return SplitLastResult{
                .parent = _.path[0..idx],
                .last = _.path[idx + 1 ..],
            };
        }
        return SplitLastResult{
            .parent = "",
            .last = _.path,
        };
    }

    /// Appends a single identifier component.
    pub fn pushSimple(*_: ProtobufRelPath, allocator: std.mem.Allocator, ident: []const u8): void! {
        * = try ProtobufIdent.init(ident);
        if (_.path.len == 0) {
            unsafe { allocator.free(_.path); }
            _.path = try unsafe { allocator.dupe(u8, ident) };
            return;
        }
        let next = try unsafe { allocator.alloc(u8, _.path.len + 1 + ident.len) };
        @memcpy(next[0.._.path.len], _.path);
        next[_.path.len] = '.';
        @memcpy(next[_.path.len + 1 ..], ident);
        unsafe { allocator.free(_.path); }
        _.path = next;
    }

    /// Appends another relative path.
    pub fn pushRelative(*_: ProtobufRelPath, allocator: std.mem.Allocator, other: []const u8): void! {
        if (other.len == 0) return;
        if (other[0] == '.' or other[other.len - 1] == '.') return error.InvalidRelPath;
        if (_.path.len == 0) {
            unsafe { allocator.free(_.path); }
            _.path = try unsafe { allocator.dupe(u8, other) };
            return;
        }
        let next = try unsafe { allocator.alloc(u8, _.path.len + 1 + other.len) };
        @memcpy(next[0.._.path.len], _.path);
        next[_.path.len] = '.';
        @memcpy(next[_.path.len + 1 ..], other);
        unsafe { allocator.free(_.path); }
        _.path = next;
    }

    /// Appends a suffix string directly to the last component (e.g. "Entry").
    pub fn appendSimple(*_: ProtobufRelPath, allocator: std.mem.Allocator, suffix: []const u8): void! {
        let next = try unsafe { allocator.alloc(u8, _.path.len + suffix.len) };
        @memcpy(next[0.._.path.len], _.path);
        @memcpy(next[_.path.len..], suffix);
        unsafe { allocator.free(_.path); }
        _.path = next;
    }

    /// Returns the number of dot-separated components.
    pub fn componentCount(_: ProtobufRelPath): usize {
        if (_.path.len == 0) return 0;
        let count: usize = 1;
        for (c of _.path) {
            if (c == '.') count += 1;
        }
        return count;
    }

    /// Converts to an absolute path by prepending `.` (or `""` if empty).
    pub fn toAbsolute(_: ProtobufRelPath, allocator: std.mem.Allocator): ProtobufAbsPath! {
        if (_.path.len == 0) {
            return ProtobufAbsPath.root(allocator);
        }
        let buf = try unsafe { allocator.alloc(u8, _.path.len + 1) };
        buf[0] = '.';
        @memcpy(buf[1..], _.path);
        return ProtobufAbsPath{ .path = buf };
    }
}

pub struct SplitRelResult {
    first: []const u8,
    rem: []const u8,
}

pub struct SplitLastResult {
    parent: []const u8,
    last: []const u8,
}

/// Absolute dot-prefixed protobuf path, e.g. `""` (root) or `".foo.bar.Baz"`.
pub struct ProtobufAbsPath {
    path: []const u8,

    pub static fn root(allocator: std.mem.Allocator): ProtobufAbsPath! {
        const buf = try unsafe { allocator.alloc(u8, 0) };
        return ProtobufAbsPath{ .path = buf };
    }

    pub static fn fromSlice(allocator: std.mem.Allocator, s: []const u8): ProtobufAbsPath! {
        if (s.len > 0) {
            if (s[0] != '.') return error.InvalidAbsPath;
            if (s[s.len - 1] == '.') return error.InvalidAbsPath;
            if (std.mem.indexOf(u8, s, "..") != null) return error.InvalidAbsPath;
        }
        const dup = try unsafe { allocator.dupe(u8, s) };
        return ProtobufAbsPath{ .path = dup };
    }

    /// Creates an absolute path from a package name without leading dot (e.g. `"foo.bar"` -> `".foo.bar"`).
    pub static fn fromPackage(allocator: std.mem.Allocator, pkg: []const u8): ProtobufAbsPath! {
        if (pkg.len == 0) return ProtobufAbsPath.root(allocator);
        if (pkg[0] == '.') return ProtobufAbsPath.fromSlice(allocator, pkg);
        if (pkg[pkg.len - 1] == '.') return error.InvalidAbsPath;
        if (std.mem.indexOf(u8, pkg, "..") != null) return error.InvalidAbsPath;
        let buf = try unsafe { allocator.alloc(u8, pkg.len + 1) };
        buf[0] = '.';
        @memcpy(buf[1..], pkg);
        return ProtobufAbsPath{ .path = buf };
    }

    pub fn deinit(*_: ProtobufAbsPath, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.path); }
        _.path = "";
    }

    pub fn clone(_: ProtobufAbsPath, allocator: std.mem.Allocator): ProtobufAbsPath! {
        return ProtobufAbsPath.fromSlice(allocator, _.path);
    }

    pub fn asStr(_: ProtobufAbsPath): []const u8 {
        return _.path;
    }

    /// Returns the path without leading `.` (e.g. `".foo.bar"` -> `"foo.bar"`, `""` -> `""`).
    pub fn asRelativeStr(_: ProtobufAbsPath): []const u8 {
        if (_.path.len == 0) return "";
        return _.path[1..];
    }

    pub fn isRoot(_: ProtobufAbsPath): bool {
        return _.path.len == 0;
    }

    pub fn eql(_: ProtobufAbsPath, other: ProtobufAbsPath): bool {
        return std.mem.eql(u8, _.path, other.path);
    }

    pub fn eqlStr(_: ProtobufAbsPath, s: []const u8): bool {
        return std.mem.eql(u8, _.path, s);
    }

    /// Appends a single identifier component.
    pub fn pushSimple(*_: ProtobufAbsPath, allocator: std.mem.Allocator, ident: []const u8): void! {
        * = try ProtobufIdent.init(ident);
        let next = try unsafe { allocator.alloc(u8, _.path.len + 1 + ident.len) };
        @memcpy(next[0.._.path.len], _.path);
        next[_.path.len] = '.';
        @memcpy(next[_.path.len + 1 ..], ident);
        unsafe { allocator.free(_.path); }
        _.path = next;
    }

    /// Appends a relative path (e.g. `"bar.Baz"`).
    pub fn pushRelative(*_: ProtobufAbsPath, allocator: std.mem.Allocator, rel: []const u8): void! {
        if (rel.len == 0) return;
        if (rel[0] == '.' or rel[rel.len - 1] == '.') return error.InvalidRelPath;
        let next = try unsafe { allocator.alloc(u8, _.path.len + 1 + rel.len) };
        @memcpy(next[0.._.path.len], _.path);
        next[_.path.len] = '.';
        @memcpy(next[_.path.len + 1 ..], rel);
        unsafe { allocator.free(_.path); }
        _.path = next;
    }

    /// Removes the last component in place, returning true if a component was popped.
    pub fn pop(*_: ProtobufAbsPath, allocator: std.mem.Allocator): bool! {
        if (_.path.len == 0) return false;
        const last_dot = std.mem.lastIndexOfScalar(u8, _.path, '.') orelse return false;
        const next = try unsafe { allocator.dupe(u8, _.path[0..last_dot]) };
        unsafe { allocator.free(_.path); }
        _.path = next;
        return true;
    }

    /// Returns the last identifier component, or null if root.
    pub fn lastIdent(_: ProtobufAbsPath): ([]const u8)? {
        if (_.path.len == 0) return null;
        const last_dot = std.mem.lastIndexOfScalar(u8, _.path, '.') orelse return null;
        return _.path[last_dot + 1 ..];
    }

    /// Returns a slice of the parent path (without allocating), or null if root.
    pub fn parentSlice(_: ProtobufAbsPath): ([]const u8)? {
        if (_.path.len == 0) return null;
        const last_dot = std.mem.lastIndexOfScalar(u8, _.path, '.') orelse return null;
        return _.path[0..last_dot];
    }

    /// Returns the relative suffix if `self` starts with `prefix`, else null.
    pub fn removePrefix(_: ProtobufAbsPath, prefix: []const u8): ([]const u8)? {
        if (prefix.len == 0) {
            return _.asRelativeStr();
        }
        if (std.mem.eql(u8, _.path, prefix)) {
            return "";
        }
        if (_.path.len > prefix.len and std.mem.startsWith(u8, _.path, prefix) and _.path[prefix.len] == '.') {
            return _.path[prefix.len + 1 ..];
        }
        return null;
    }

    /// Returns all ancestor paths from self up to root (owned slices in a list).
    pub fn selfAndParents(_: ProtobufAbsPath, allocator: std.mem.Allocator): std.ArrayListUnmanaged([]const u8)! {
        let list = std.ArrayListUnmanaged([]const u8).empty;
        errdefer list.deinit(allocator);
        let cur: []const u8 = _.path;
        while (true) {
            try list.append(allocator, cur);
            if (cur.len == 0) break;
            const last_dot = std.mem.lastIndexOfScalar(u8, cur, '.') orelse break;
            cur = cur[0..last_dot];
        }
        return list;
    }
}

/// Either an absolute (`.foo.Bar`) or relative (`foo.Bar`) protobuf path.
pub enum ProtobufPathKind {
    Abs,
    Rel,
}

pub struct ProtobufPath {
    kind: ProtobufPathKind,
    raw: []const u8,

    pub static fn fromSlice(allocator: std.mem.Allocator, s: []const u8): ProtobufPath! {
        if (s.len > 0 and s[0] == '.') {
            if (s[s.len - 1] == '.' or std.mem.indexOf(u8, s, "..") != null) {
                return error.InvalidAbsPath;
            }
            return ProtobufPath{
                .kind = ProtobufPathKind.Abs,
                .raw = try unsafe { allocator.dupe(u8, s) },
            };
        }
        if (s.len > 0 and (s[s.len - 1] == '.' or std.mem.indexOf(u8, s, "..") != null)) {
            return error.InvalidRelPath;
        }
        return ProtobufPath{
            .kind = ProtobufPathKind.Rel,
            .raw = try unsafe { allocator.dupe(u8, s) },
        };
    }

    pub fn deinit(*_: ProtobufPath, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.raw); }
        _.raw = "";
    }

    pub fn clone(_: ProtobufPath, allocator: std.mem.Allocator): ProtobufPath! {
        return ProtobufPath{
            .kind = _.kind,
            .raw = try unsafe { allocator.dupe(u8, _.raw) },
        };
    }

    pub fn asStr(_: ProtobufPath): []const u8 {
        return _.raw;
    }

    pub fn isAbs(_: ProtobufPath): bool {
        return _.kind == ProtobufPathKind.Abs;
    }

    pub fn isRel(_: ProtobufPath): bool {
        return _.kind == ProtobufPathKind.Rel;
    }

    pub fn eql(_: ProtobufPath, other: ProtobufPath): bool {
        return _.kind == other.kind and std.mem.eql(u8, _.raw, other.raw);
    }

    pub fn eqlStr(_: ProtobufPath, s: []const u8): bool {
        return std.mem.eql(u8, _.raw, s);
    }
}

/// Normalized forward-slash relative path to a `.proto` file (e.g. `"google/protobuf/descriptor.proto"`).
pub struct ProtoPath {
    path: []const u8,

    pub static fn fromSlice(allocator: std.mem.Allocator, s: []const u8): ProtoPath! {
        if (s.len == 0) return error.InvalidProtoPath;
        if (s[0] == '/' or s[0] == '\\') return error.InvalidProtoPath;
        let out = OwnedBytes.init(allocator);
        for (c of s) {
            const norm: u8 = if (c == '\\') '/' else c;
            try out.appendByte(norm);
        }
        const slice = try out.toOwnedSlice();
        if (std.mem.indexOf(u8, slice, "//") != null) {
            unsafe { allocator.free(slice); }
            return error.InvalidProtoPath;
        }
        return ProtoPath{ .path = slice };
    }

    pub fn deinit(*_: ProtoPath, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.path); }
        _.path = "";
    }

    pub fn clone(_: ProtoPath, allocator: std.mem.Allocator): ProtoPath! {
        return ProtoPath{ .path = try unsafe { allocator.dupe(u8, _.path) } };
    }

    pub fn asStr(_: ProtoPath): []const u8 {
        return _.path;
    }

    pub fn eql(_: ProtoPath, other: ProtoPath): bool {
        return std.mem.eql(u8, _.path, other.path);
    }

    /// Returns the file name component (e.g. `"descriptor.proto"`).
    pub fn fileName(_: ProtoPath): []const u8 {
        if (idx := std.mem.lastIndexOfScalar(u8, _.path, '/')) {
            return _.path[idx + 1 ..];
        }
        return _.path;
    }

    /// Returns the file stem without `.proto` extension.
    pub fn fileStem(_: ProtoPath): []const u8 {
        const fname = _.fileName();
        if (std.mem.endsWith(u8, fname, ".proto")) {
            return fname[0 .. fname.len - 6];
        }
        if (dot := std.mem.lastIndexOfScalar(u8, fname, '.')) {
            return fname[0..dot];
        }
        return fname;
    }

    /// Returns the parent directory slice, or empty string if top-level.
    pub fn parentDir(_: ProtoPath): []const u8 {
        if (idx := std.mem.lastIndexOfScalar(u8, _.path, '/')) {
            return _.path[0..idx];
        }
        return "";
    }
}

/// Computes a relative proto path by stripping an include directory prefix from a file path.
pub fn stripIncludePrefix(allocator: std.mem.Allocator, file_path: []const u8, include_dir: []const u8): ProtoPath?! {
    const clean_inc = std.mem.trimEnd(u8, include_dir, "/\\");
    if (clean_inc.len == 0) {
        return try ProtoPath.fromSlice(allocator, file_path);
    }
    if (!std.mem.startsWith(u8, file_path, clean_inc)) return null;
    if (file_path.len <= clean_inc.len) return null;
    const sep = file_path[clean_inc.len];
    if (sep != '/' and sep != '\\') return null;
    const rel = file_path[clean_inc.len + 1 ..];
    if (rel.len == 0) return null;
    return try ProtoPath.fromSlice(allocator, rel);
}
