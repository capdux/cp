// built/src/util.cp — Code generation formatting, escaping, env parsing, and semver utilities
const std = @import("std");
import { Version } from "cap:semver";

pub const SOURCE_DATE_EPOCH: []const u8 = "SOURCE_DATE_EPOCH";
pub const BUILT_OVERRIDE_PREFIX: []const u8 = "BUILT_OVERRIDE_";
pub const BUILT_OVERRIDE_NONE: []const u8 = "BUILT_OVERRIDE_NONE";

pub const BuiltError = error {
    MissingEnvVar,
    InvalidOverrideValue,
    InvalidTimestamp,
    InvalidSemver,
    LockfileNotFound,
    LockfileParseError,
    GitNotFound,
    GitInvalidHead,
    IoError,
    OutOfMemory,
};

/// A name + version string pair as emitted in `DEPENDENCIES`.
pub struct NameVersion {
    name: []const u8,
    version: []const u8,
}

/// A name + parsed `cap:semver` Version pair returned by `parseVersions`.
pub struct ParsedDependencyVersion {
    name: []const u8,
    version: Version,
}

/// Parse an array of `(name, version_str)` dependency pairs using `cap:semver`.
pub fn parseVersions(
    alloc: std.mem.Allocator,
    entries: []const NameVersion,
): ![]ParsedDependencyVersion {
    let out = try unsafe { alloc.alloc(ParsedDependencyVersion, entries.len) };
    errdefer { unsafe { alloc.free(out); } }
    let i: usize = 0;
    while (i < entries.len) {
        const ver = Version.parse(entries[i].version) catch return BuiltError.InvalidSemver;
        out[i] = ParsedDependencyVersion {
            name: entries[i].name,
            version: ver,
        };
        i += 1;
    }
    return out;
}

/// Escape a string using Rust's `str::escape_default` rules into `out`.
pub fn appendEscapedDefault(
    alloc: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    input: []const u8,
): !void {
    for (b of input) {
        switch (b) {
            '\t' => try out.appendSlice(alloc, "\\t"),
            '\r' => try out.appendSlice(alloc, "\\r"),
            '\n' => try out.appendSlice(alloc, "\\n"),
            '\\' => try out.appendSlice(alloc, "\\\\"),
            '\'' => try out.appendSlice(alloc, "\\'"),
            '"' => try out.appendSlice(alloc, "\\\""),
            else => {
                if (b >= 0x20 && b <= 0x7e) {
                    try out.append(alloc, b);
                } else {
                    const hex = try std.fmt.allocPrint(alloc, "\\u{{{x}}}", .{b});
                    defer { unsafe { alloc.free(hex); } }
                    try out.appendSlice(alloc, hex);
                }
            },
        }
    }
}

/// Allocate an escaped copy of `input`.
pub fn escapeDefaultAlloc(alloc: std.mem.Allocator, input: []const u8): ![]u8 {
    let buf = std.ArrayListUnmanaged(u8).empty;
    errdefer buf.deinit(alloc);
    try appendEscapedDefault(alloc, &buf, input);
    return buf.toOwnedSlice(alloc);
}

/// Format an `Option<&str>` literal (`Some("...")` or `None`).
pub fn fmtOptionStr(alloc: std.mem.Allocator, opt: ([]const u8)?): ![]u8 {
    if (s := opt) {
        let buf = std.ArrayListUnmanaged(u8).empty;
        errdefer buf.deinit(alloc);
        try buf.appendSlice(alloc, "Some(\"");
        try appendEscapedDefault(alloc, &buf, s);
        try buf.appendSlice(alloc, "\")");
        return buf.toOwnedSlice(alloc);
    }
    return unsafe { alloc.dupe(u8, "None") };
}

/// Format an `Option<bool>` literal (`Some(true)`, `Some(false)`, or `None`).
pub fn fmtOptionBool(opt: bool?): []const u8 {
    if (v := opt) {
        return if (v) "Some(true)" else "Some(false)";
    }
    return "None";
}

/// Append a generated `#[doc = "..."]\n#[allow(dead_code)]\npub static NAME: TYPE = VAL;\n` block.
pub fn writeVariable(
    alloc: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    name: []const u8,
    datatype: []const u8,
    value_expr: []const u8,
    doc: []const u8,
): !void {
    try out.appendSlice(alloc, "#[doc = \"");
    try appendEscapedDefault(alloc, out, doc);
    try out.appendSlice(alloc, "\"]\n#[allow(dead_code)]\npub static ");
    try out.appendSlice(alloc, name);
    try out.appendSlice(alloc, ": ");
    try out.appendSlice(alloc, datatype);
    try out.appendSlice(alloc, " = ");
    try out.appendSlice(alloc, value_expr);
    try out.appendSlice(alloc, ";\n");
}

/// Append a generated `&str` static variable with escaped string value.
pub fn writeStrVariable(
    alloc: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    name: []const u8,
    value: []const u8,
    doc: []const u8,
): !void {
    let val_buf = std.ArrayListUnmanaged(u8).empty;
    defer val_buf.deinit(alloc);
    try val_buf.append(alloc, '"');
    try appendEscapedDefault(alloc, &val_buf, value);
    try val_buf.append(alloc, '"');
    try writeVariable(alloc, out, name, "&str", val_buf.items, doc);
}

/// Format an array of `&str` values as `["a", "b"]`.
pub fn fmtStrArray(alloc: std.mem.Allocator, items: []const []const u8): ![]u8 {
    let buf = std.ArrayListUnmanaged(u8).empty;
    errdefer buf.deinit(alloc);
    try buf.append(alloc, '[');
    let i: usize = 0;
    while (i < items.len) {
        if (i != 0) try buf.appendSlice(alloc, ", ");
        try buf.append(alloc, '"');
        try appendEscapedDefault(alloc, &buf, items[i]);
        try buf.append(alloc, '"');
        i += 1;
    }
    try buf.append(alloc, ']');
    return buf.toOwnedSlice(alloc);
}

/// Format an array of `(&str, &str)` tuples as `[("a", "1.0.0"), ...]`.
pub fn fmtTupleArray(alloc: std.mem.Allocator, items: []const NameVersion): ![]u8 {
    let buf = std.ArrayListUnmanaged(u8).empty;
    errdefer buf.deinit(alloc);
    try buf.append(alloc, '[');
    let i: usize = 0;
    while (i < items.len) {
        if (i != 0) try buf.appendSlice(alloc, ", ");
        try buf.appendSlice(alloc, "(\"");
        try appendEscapedDefault(alloc, &buf, items[i].name);
        try buf.appendSlice(alloc, "\", \"");
        try appendEscapedDefault(alloc, &buf, items[i].version);
        try buf.appendSlice(alloc, "\")");
        i += 1;
    }
    try buf.append(alloc, ']');
    return buf.toOwnedSlice(alloc);
}

/// Parse an override environment variable as `bool` (`"true"` / `"false"`).
pub fn parseEnvBool(s: []const u8): !bool {
    if (std.mem.eql(u8, s, "true")) return true;
    if (std.mem.eql(u8, s, "false")) return false;
    return BuiltError.InvalidOverrideValue;
}

/// Parse an override environment variable as `i64`.
pub fn parseEnvI64(s: []const u8): !i64 {
    return std.fmt.parseInt(i64, s, 10) catch return BuiltError.InvalidOverrideValue;
}

/// Parse an override environment variable as `u8`.
pub fn parseEnvU8(s: []const u8): !u8 {
    return std.fmt.parseInt(u8, s, 10) catch return BuiltError.InvalidOverrideValue;
}

/// Parse an optional override string (`"BUILT_OVERRIDE_NONE"` -> `null`).
pub fn parseEnvOptionStr(s: []const u8): ([]const u8)? {
    if (std.mem.eql(u8, s, BUILT_OVERRIDE_NONE)) return null;
    return s;
}

/// Parse a comma-separated list override variable, trimming ASCII whitespace on each item.
pub fn parseEnvStrList(alloc: std.mem.Allocator, s: []const u8): ![][]const u8 {
    let list = std.ArrayListUnmanaged([]const u8).empty;
    errdefer list.deinit(alloc);
    if (s.len == 0) return list.toOwnedSlice(alloc);
    let it = std.mem.splitScalar(u8, s, ',');
    while (part := it.next()) {
        const trimmed = std.mem.trim(u8, part, " \t\r\n");
        try list.append(alloc, trimmed);
    }
    return list.toOwnedSlice(alloc);
}

/// Sort a slice of strings lexicographically in-place.
pub fn sortStrings(items: [][]const u8) {
    if (items.len < 2) return;
    let i: usize = 1;
    while (i < items.len) {
        const key = items[i];
        let j: usize = i;
        while (j > 0 && std.mem.order(u8, items[j - 1], key) == .gt) {
            items[j] = items[j - 1];
            j -= 1;
        }
        items[j] = key;
        i += 1;
    }
}
