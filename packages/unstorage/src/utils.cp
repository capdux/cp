const std = @import("std");
import { OwnedBytes } from "cap:col";

import { strEq, startsWith, endsWith } from "cap:ascii";
import { destr } from "../../destr/src/index.cp";

// ============================================================================
// Errors & Driver Flags
// ============================================================================

pub err StorageError {
    NotFound,
    InvalidKey,
    ReadOnly,
    MissingRequiredOption,
    DriverUnavailable,
    Unauthorized,
    MethodNotAllowed,
    BadRequest,
    IoError,
    SerializationError,
    OutOfMemory,
}

pub struct DriverFlags {
    pub max_depth: bool = false,
    pub ttl: bool = false,
    pub readonly: bool = false,
    pub watchable: bool = false,
}

pub enum WatchEventKind {
    update,
    remove,
}

pub struct WatchEvent {
    pub kind: WatchEventKind,
    pub key: []const u8,
}

pub type WatchCallback = fn (WatchEventKind, []const u8) void;

// ============================================================================
// Storage Metadata & Options
// ============================================================================

pub struct StorageMeta {
    pub atime: i64? = null,
    pub mtime: i64? = null,
    pub size: usize? = null,
    pub ttl: u64? = null,
    pub etag: ([]const u8)? = null,
    pub content_type: ([]const u8)? = null,
    pub native_meta: ([]const u8)? = null,
}

pub struct TransactionOptions {
    pub ttl: u64? = null,
    pub max_depth: usize? = null,
    pub remove_meta: bool = false,
}

pub struct KeyValueEntry {
    pub key: []const u8,
    pub value: []const u8,
}

pub struct OwnedKeyValue {
    pub key: []u8,
    pub value: []u8,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.key); }
        unsafe { allocator.free(_.value); }
    }
}

pub fn freeOwnedKeyValues(allocator: std.mem.Allocator, items: []OwnedKeyValue) {
    for (i of 0..items.len) {
        items[i].deinit(allocator);
    }
    unsafe { allocator.free(items); }
}

pub fn freeKeyList(allocator: std.mem.Allocator, keys: [][]u8) {
    for (k of keys) unsafe { allocator.free(k); }
    unsafe { allocator.free(keys); }
}

// ============================================================================
// Key Normalization & Filtering (matching unstorage/src/utils.ts)
// ============================================================================

pub fn normalizeKey(allocator: std.mem.Allocator, raw_key: []const u8): ![]u8 {
    if (raw_key.len == 0) return try unsafe { allocator.alloc(u8, 0) };
    // Strip query string (?...)
    let key = raw_key;
    if (q := std.mem.indexOfScalar(u8, key, '?')) {
        key = key[0..q];
    }

    let out = OwnedBytes.init(allocator);

    let prev_colon = false;
    for (c of key) {
        const mapped = if (c == '/' || c == '\\') ':' else c;
        if (mapped == ':') {
            if (out.items.len > 0 && !prev_colon) {
                try out.appendByte(':');
                prev_colon = true;
            }
        } else {
            try out.appendByte(mapped);
            prev_colon = false;
        }
    }
    while (out.items.len > 0 && out.items[out.items.len - 1] == ':') {
        * = out.pop();
    }
    return try out.toOwnedSlice();
}

pub fn normalizeBaseKey(allocator: std.mem.Allocator, raw_base: []const u8): ![]u8 {
    const norm = try normalizeKey(allocator, raw_base);
    if (norm.len == 0) return norm;
    defer { unsafe { allocator.free(norm); } }
    let out = try unsafe { allocator.alloc(u8, norm.len + 1) };
    @memcpy(out[0..norm.len], norm);
    out[norm.len] = ':';
    return out;
}

pub fn joinKeys(allocator: std.mem.Allocator, parts: []const []const u8): ![]u8 {
    let combined = OwnedBytes.init(allocator);
    for (p of parts) {
        if (p.len == 0) continue;
        if (combined.items.len > 0) try combined.appendByte(':');
        try combined.appendSlice(p);
    }
    return try normalizeKey(allocator, combined.items);
}

pub fn hasDotSegment(key: []const u8): bool {
    if (key.len == 0) return false;
    let pos: usize = 0;
    while (pos < key.len) {
        let end = pos;
        while (end < key.len && key[end] != ':' && key[end] != '/' && key[end] != '\\') end += 1;
        const seg = key[pos..end];
        if (strEq(seg, ".") || strEq(seg, "..")) return true;
        pos = if (end < key.len) end + 1 else key.len;
    }
    return false;
}

pub fn filterKeyByBase(key: []const u8, base: []const u8): bool {
    if (base.len == 0) return true;
    if (endsWith(base, ":")) {
        return startsWith(key, base);
    }
    if (strEq(key, base)) return true;
    if (startsWith(key, base) && key.len > base.len && key[base.len] == ':') return true;
    return false;
}

pub fn getKeyDepth(key: []const u8): usize {
    if (key.len == 0) return 0;
    let colons: usize = 0;
    for (c of key) {
        if (c == ':') colons += 1;
    }
    return colons;
}

pub fn filterKeyByDepth(key: []const u8, max_depth: usize?): bool {
    const limit = max_depth orelse return true;
    let substr_count: usize = 0;
    let index: usize = 0;
    while (index < key.len) {
        if (key[index] == ':') {
            substr_count += 1;
            if (substr_count > limit) return false;
        }
        index += 1;
    }
    return true;
}

pub fn parentKey(key: []const u8): []const u8 {
    if (idx := std.mem.lastIndexOfScalar(u8, key, ':')) {
        return key[0..idx];
    }
    return "";
}

pub fn leafKey(key: []const u8): []const u8 {
    if (idx := std.mem.lastIndexOfScalar(u8, key, ':')) {
        return key[idx + 1 ..];
    }
    return key;
}

pub fn stripBasePrefix(key: []const u8, base: []const u8): []const u8 {
    if (base.len == 0) return key;
    if (startsWith(key, base)) {
        let rest = key[base.len..];
        if (rest.len > 0 && rest[0] == ':') rest = rest[1..];
        return rest;
    }
    return key;
}

pub fn isMetaKey(key: []const u8): bool {
    return endsWith(key, "$");
}

pub fn makeMetaKey(allocator: std.mem.Allocator, key: []const u8): ![]u8 {
    let out = try unsafe { allocator.alloc(u8, key.len + 1) };
    @memcpy(out[0..key.len], key);
    out[key.len] = '$';
    return out;
}

// ============================================================================
// Value Serialization & Destr Integration
// ============================================================================

pub fn isPrimitiveString(val: []const u8): bool {
    if (val.len == 0) return true;
    const first = val[0];
    if (first == '{' || first == '[' || first == '"') return false;
    if (strEq(val, "true") || strEq(val, "false") || strEq(val, "null")) return false;
    return true;
}

pub fn stringifyValue(allocator: std.mem.Allocator, val: []const u8): ![]u8 {
    return try unsafe { allocator.dupe(u8, val) };
}

pub fn parseDestrSafe(allocator: std.mem.Allocator, raw: []const u8): ![]u8 {
    // Use packages/destr to safely check/parse JSON strings
    const parsed = destr(allocator, raw) catch return try unsafe { allocator.dupe(u8, raw) };
    defer parsed.deinit(allocator);
    return switch (parsed) {
        .string => |s| try unsafe { allocator.dupe(u8, s) },
        else => try unsafe { allocator.dupe(u8, raw) },
    };
}

pub fn isRawMimeType(content_type: []const u8): bool {
    if (startsWith(content_type, "application/octet-stream")) return true;
    if (startsWith(content_type, "image/")) return true;
    if (startsWith(content_type, "audio/")) return true;
    if (startsWith(content_type, "video/")) return true;
    if (startsWith(content_type, "font/")) return true;
    return false;
}

// ============================================================================
// Driver Error Formatting & Option Validation
// ============================================================================

pub fn formatDriverError(allocator: std.mem.Allocator, driver_name: []const u8, message: []const u8): ![]u8 {
    return try std.fmt.allocPrint(allocator, "[unstorage] [{s}] {s}", .{ driver_name, message });
}

pub fn formatRequiredOptionError(allocator: std.mem.Allocator, driver_name: []const u8, option_name: []const u8): ![]u8 {
    return try std.fmt.allocPrint(allocator, "[unstorage] [{s}] Missing required option `{s}`.", .{ driver_name, option_name });
}

pub fn validateRequiredOption(val: []const u8): !void {
    if (val.len == 0) return StorageError.MissingRequiredOption;
}

pub fn encodeKeyToFsPath(allocator: std.mem.Allocator, base_dir: []const u8, key: []const u8): ![]u8 {
    if (hasDotSegment(key)) return StorageError.InvalidKey;
    let out = OwnedBytes.init(allocator);
    let b = base_dir;
    while (b.len > 1 && b[b.len - 1] == '/') b = b[0 .. b.len - 1];
    try out.appendSlice(b);
    if (key.len > 0) {
        try out.appendByte('/');
        for (c of key) {
            try out.appendByte(if (c == ':') '/' else c);
        }
    }
    return try out.toOwnedSlice();
}

pub fn decodeFsPathToKey(allocator: std.mem.Allocator, base_dir: []const u8, full_path: []const u8): ![]u8 {
    let b = base_dir;
    while (b.len > 1 && b[b.len - 1] == '/') b = b[0 .. b.len - 1];
    let rel = full_path;
    if (startsWith(full_path, b)) {
        rel = full_path[b.len..];
        if (rel.len > 0 && rel[0] == '/') rel = rel[1..];
    }
    return try normalizeKey(allocator, rel);
}

pub fn sortKeyList(keys: [][]u8) {
    if (keys.len <= 1) return;
    let i: usize = 1;
    while (i < keys.len) {
        const cur = keys[i];
        let j: usize = i;
        while (j > 0 && std.mem.order(u8, keys[j - 1], cur) == .gt) {
            keys[j] = keys[j - 1];
            j -= 1;
        }
        keys[j] = cur;
        i += 1;
    }
}
