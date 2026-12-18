// devalue/src/utils.cp — Utilities, DevalueError, identifier generation, escaping & array index filtering
const std = @import("std");
import { MAX_ARRAY_INDEX, MAX_ARRAY_LEN } from "./constants.cp";

const NAME_CHARS: []const u8 = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ_$";
pub const MAX_CACHED_KEY_LENGTH: usize = 64;

pub const DevalueErr = error{
    CannotStringifyFunction, CannotStringifySymbol, CannotStringifyPromise,
    CannotStringifyNonPojo, CannotStringifySymbolKeys, CannotStringifyProtoKey,
    InvalidInput, InvalidCircularReference, InvalidArrayBufferEncoding,
    NonStringObjectKey, ProtoPropertyForbidden, UnknownType,
    InvalidFragment, InvalidReplacerResult, OutOfMemory,
};

pub struct DevalueError {
    name: []const u8,
    message: []u8,
    path: []u8,

    pub static fn init(allocator: std.mem.Allocator, message: []const u8, pathSegments: []const []const u8) -> !DevalueError {
        const msgCopy = try allocator.dupe(u8, message);
        errdefer allocator.free(msgCopy);
        let pathBuf = std.ArrayList(u8).empty;
        errdefer pathBuf.deinit(allocator);
        for (seg of pathSegments) try pathBuf.appendSlice(allocator, seg);
        return DevalueError{ .name = "DevalueError", .message = msgCopy, .path = try pathBuf.toOwnedSlice(allocator) };
    }

    pub fn deinit(allocator: std.mem.Allocator) {
        allocator.free(_.message);
        allocator.free(_.path);
    }
}

pub union(enum) PathSegment { Prop: []const u8, Index: u64, MapKey: []const u8 }

pub fn formatPath(allocator: std.mem.Allocator, segments: []const PathSegment) -> ![]u8 {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    for (seg of segments) {
        switch (seg) {
            .Prop => |key| {
                const formatted = try stringifyKey(allocator, key);
                defer allocator.free(formatted);
                try out.appendSlice(allocator, formatted);
            },
            .Index => |idx| {
                const formatted = try std.fmt.allocPrint(allocator, "[{d}]", .{idx});
                defer allocator.free(formatted);
                try out.appendSlice(allocator, formatted);
            },
            .MapKey => |formattedKey| {
                try out.appendSlice(allocator, ".get(");
                try out.appendSlice(allocator, formattedKey);
                try out.append(allocator, ')');
            },
        }
    }
    return try out.toOwnedSlice(allocator);
}

pub fn isReservedName(name: []const u8): bool {
    const reserved: [57][]const u8 = [
        "do", "if", "in", "for", "int", "let", "new", "try", "var",
        "byte", "case", "char", "else", "enum", "goto", "long", "this", "void", "with",
        "await", "break", "catch", "class", "const", "final", "float", "short", "super", "throw", "while", "yield",
        "delete", "double", "export", "import", "native", "return", "switch", "throws", "typeof",
        "boolean", "default", "extends", "finally", "package", "private",
        "abstract", "continue", "debugger", "function", "volatile",
        "interface", "protected", "transient", "implements", "instanceof", "synchronized",
    ];
    for (kw of reserved) { if (std.mem.eql(u8, name, kw)) return true; }
    return false;
}

pub fn getName(allocator: std.mem.Allocator, initialIndex: usize) -> ![]u8 {
    let chars = std.ArrayList(u8).empty;
    defer chars.deinit(allocator);
    let index: i64 = @as(i64, @intCast(initialIndex));
    const base: i64 = @as(i64, @intCast(NAME_CHARS.len));
    while (true) {
        try chars.append(allocator, NAME_CHARS[@as(usize, @intCast(@mod(index, base)))]);
        index = @divTrunc(index, base) - 1;
        if (index < 0) break;
    }
    const len = chars.items.len;
    let reversed = try allocator.alloc(u8, len);
    let i: usize = 0;
    while (i < len) : (i += 1) reversed[i] = chars.items[len - 1 - i];
    if (isReservedName(reversed)) {
        defer allocator.free(reversed);
        return try std.fmt.allocPrint(allocator, "{s}0", .{reversed});
    }
    return reversed;
}

pub fn stringifySparseArray(allocator: std.mem.Allocator, length: u64) -> ![]u8 {
    return try std.fmt.allocPrint(allocator, "(function(a){{a[{d}]=0;delete a[{d}];a.length={d};return a}}([]))", .{ MAX_ARRAY_INDEX, MAX_ARRAY_INDEX, length });
}

pub fn isValidIdentifier(key: []const u8): bool {
    if (key.len == 0) return false;
    const first = key[0];
    if (!std.ascii.isAlphabetic(first) && first != '_' && first != '$') return false;
    for (c of key[1..]) {
        if (!std.ascii.isAlphanumeric(c) && c != '_' && c != '$') return false;
    }
    return true;
}

pub fn stringifyKey(allocator: std.mem.Allocator, key: []const u8) -> ![]u8 {
    if (isValidIdentifier(key)) return try std.fmt.allocPrint(allocator, ".{s}", .{key});
    const quoted = try stringifyString(allocator, key);
    defer allocator.free(quoted);
    return try std.fmt.allocPrint(allocator, "[{s}]", .{quoted});
}

pub fn stringifyString(allocator: std.mem.Allocator, str: []const u8) -> ![]u8 {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    try out.append(allocator, '"');
    let i: usize = 0;
    while (i < str.len) : (i += 1) {
        const c = str[i];
        switch (c) {
            '"' => try out.appendSlice(allocator, "\\\""),
            '\\' => try out.appendSlice(allocator, "\\\\"),
            '<' => try out.appendSlice(allocator, "\\u003C"),
            0x08 => try out.appendSlice(allocator, "\\b"),
            0x0C => try out.appendSlice(allocator, "\\f"),
            '\n' => try out.appendSlice(allocator, "\\n"),
            '\r' => try out.appendSlice(allocator, "\\r"),
            '\t' => try out.appendSlice(allocator, "\\t"),
            0x00...0x07, 0x0B, 0x0E...0x1F => {
                const hex = try std.fmt.allocPrint(allocator, "\\u{x:0>4}", .{c});
                defer allocator.free(hex);
                try out.appendSlice(allocator, hex);
            },
            else => {
                if (c == 0xE2 && (i + 2) < str.len && str[i + 1] == 0x80 && (str[i + 2] == 0xA8 || str[i + 2] == 0xA9)) {
                    try out.appendSlice(allocator, if (str[i + 2] == 0xA8) "\\u2028" else "\\u2029");
                    i += 2;
                } else {
                    try out.append(allocator, c);
                }
            },
        }
    }
    try out.append(allocator, '"');
    return try out.toOwnedSlice(allocator);
}

pub fn safeKey(allocator: std.mem.Allocator, key: []const u8) -> ![]u8 {
    return if (isValidIdentifier(key)) try allocator.dupe(u8, key) else try stringifyString(allocator, key);
}

pub fn safeProp(allocator: std.mem.Allocator, key: []const u8) -> ![]u8 {
    return try stringifyKey(allocator, key);
}

pub struct KeyCache {
    allocator: std.mem.Allocator,
    map: std.StringHashMap([]u8),

    pub static fn init(allocator: std.mem.Allocator): KeyCache {
        return KeyCache{ .allocator = allocator, .map = std.StringHashMap([]u8).init(allocator) };
    }

    pub fn clear(*_) {
        let it = _.map.iterator();
        while (entry := it.next()) {
            _.allocator.free(entry.key_ptr.*);
            _.allocator.free(entry.value_ptr.*);
        }
        _.map.clearRetainingCapacity();
    }

    pub fn deinit(*_) {
        _.clear();
        _.map.deinit();
    }

    pub fn quoteKey(*_, key: []const u8) -> ![]const u8 {
        if (key.len > MAX_CACHED_KEY_LENGTH) return try stringifyString(_.allocator, key);
        if (cached := _.map.get(key)) return cached;
        if (_.map.count() >= 1024) _.clear();
        const keyCopy = try _.allocator.dupe(u8, key);
        errdefer _.allocator.free(keyCopy);
        const quoted = try stringifyString(_.allocator, key);
        errdefer _.allocator.free(quoted);
        try _.map.put(keyCopy, quoted);
        return quoted;
    }
}

pub fn isValidArrayIndex(n: i64): bool { return n >= 0 && @as(u64, @intCast(n)) <= MAX_ARRAY_INDEX; }
pub fn isValidArrayLen(n: i64): bool { return n >= 0 && @as(u64, @intCast(n)) <= MAX_ARRAY_LEN; }

pub fn isValidArrayIndexString(s: []const u8): bool {
    if (s.len == 0 || (s.len > 1 && s[0] == '0')) return false;
    for (c of s) { if (c < '0' || c > '9') return false; }
    const parsed = std.fmt.parseInt(u64, s, 10) catch return false;
    return parsed <= MAX_ARRAY_INDEX;
}

pub fn arrayIndexCut(keys: []const []const u8): usize {
    let i: usize = keys.len;
    while (i > 0) {
        i -= 1;
        if (isValidArrayIndexString(keys[i])) return i + 1;
    }
    return 0;
}

pub fn filterArrayIndices(allocator: std.mem.Allocator, keys: []const []const u8) -> ![][]const u8 {
    return try allocator.dupe([]const u8, keys[0..arrayIndexCut(keys)]);
}

pub fn decimalDigits(n: u64): usize {
    if (n == 0) return 1;
    let count: usize = 0;
    let v = n;
    while (v > 0) { v /= 10; count += 1; }
    return count;
}
