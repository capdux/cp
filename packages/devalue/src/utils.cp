// devalue/src/utils.cp — Utilities, DevalueError, identifier generation, escaping & array index filtering
// 1:1 port of src/utils.js

const std = @import("std");
import { MAX_ARRAY_INDEX, MAX_ARRAY_LEN } from "./constants.cp";

const NAME_CHARS: []const u8 = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ_$";

/// Maximum key length cached by `KeyCache`.
pub const MAX_CACHED_KEY_LENGTH: usize = 64;

/// Error set returned by `devalue` serialization and parsing functions.
pub const DevalueErr = error{
    CannotStringifyFunction,
    CannotStringifySymbol,
    CannotStringifyPromise,
    CannotStringifyNonPojo,
    CannotStringifySymbolKeys,
    CannotStringifyProtoKey,
    InvalidInput,
    InvalidCircularReference,
    InvalidArrayBufferEncoding,
    NonStringObjectKey,
    ProtoPropertyForbidden,
    UnknownType,
    InvalidFragment,
    InvalidReplacerResult,
    OutOfMemory,
};

/// Detailed error metadata mirroring `class DevalueError extends Error`.
pub struct DevalueError {
    name: []const u8,
    message: []u8,
    path: []u8,

    pub static fn init(allocator: std.mem.Allocator, message: []const u8, pathSegments: []const []const u8) -> !DevalueError {
        const msgCopy = try allocator.dupe(u8, message);
        errdefer allocator.free(msgCopy);

        let pathBuf = std.ArrayList(u8).empty;
        errdefer pathBuf.deinit(allocator);
        for (seg of pathSegments) {
            try pathBuf.appendSlice(allocator, seg);
        }
        const pathCopy = try pathBuf.toOwnedSlice(allocator);
        return DevalueError{
            .name = "DevalueError",
            .message = msgCopy,
            .path = pathCopy,
        };
    }

    pub fn deinit(allocator: std.mem.Allocator) {
        allocator.free(_.message);
        allocator.free(_.path);
    }
}

/// Path segment recorded during traversal for `DevalueError.path`.
pub union PathSegment {
    Prop: []const u8,
    Index: u64,
    MapKey: []const u8,
}

/// Formats a list of `PathSegment`s into `.prop`, `[0]`, `["a-b"]`, or `.get(key)` segments.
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

/// Checks if a JavaScript identifier is a reserved keyword.
pub fn isReservedName(name: []const u8): bool {
    const reserved: [55][]const u8 = [
        "do", "if", "in", "for", "int", "let", "new", "try", "var",
        "byte", "case", "char", "else", "enum", "goto", "long", "this", "void", "with",
        "await", "break", "catch", "class", "const", "final", "float", "short", "super", "throw", "while", "yield",
        "delete", "double", "export", "import", "native", "return", "switch", "throws", "typeof",
        "boolean", "default", "extends", "finally", "package", "private",
        "abstract", "continue", "debugger", "function", "volatile",
        "interface", "protected", "transient", "implements",
    ];
    for (kw of reserved) {
        if (std.mem.eql(u8, name, kw)) return true;
    }
    if (std.mem.eql(u8, name, "instanceof") || std.mem.eql(u8, name, "synchronized")) {
        return true;
    }
    return false;
}

/// Returns the compact JavaScript identifier at `index`, appending `0` if it is a reserved keyword.
pub fn getName(allocator: std.mem.Allocator, initialIndex: usize) -> ![]u8 {
    let chars = std.ArrayList(u8).empty;
    defer chars.deinit(allocator);

    let index: i64 = @as(i64, @intCast(initialIndex));
    const base: i64 = @as(i64, @intCast(NAME_CHARS.len));
    while (true) {
        const rem = @as(usize, @intCast(@mod(index, base)));
        try chars.append(allocator, NAME_CHARS[rem]);
        index = @divTrunc(index, base) - 1;
        if (index < 0) break;
    }

    // Reverse chars into final name
    const len = chars.items.len;
    let reversed = try allocator.alloc(u8, len);
    let i: usize = 0;
    while (i < len) : (i += 1) {
        reversed[i] = chars.items[len - 1 - i];
    }

    if (isReservedName(reversed)) {
        defer allocator.free(reversed);
        return try std.fmt.allocPrint(allocator, "{s}0", .{reversed});
    }
    return reversed;
}

/// Emit an array expression whose storage is not proportional to its declared length.
/// Mirrors `stringify_sparse_array(length)` from `src/utils.js`.
pub fn stringifySparseArray(allocator: std.mem.Allocator, length: u64) -> ![]u8 {
    return try std.fmt.allocPrint(
        allocator,
        "(function(a){{a[{d}]=0;delete a[{d}];a.length={d};return a}}([]))",
        .{ MAX_ARRAY_INDEX, MAX_ARRAY_INDEX, length },
    );
}

/// Returns true if `key` matches `/^[a-zA-Z_$][a-zA-Z_$0-9]*$/`.
pub fn isValidIdentifier(key: []const u8): bool {
    if (key.len == 0) return false;
    const first = key[0];
    const firstOk = (first >= 'a' && first <= 'z') ||
        (first >= 'A' && first <= 'Z') ||
        first == '_' ||
        first == '$';
    if (!firstOk) return false;

    let i: usize = 1;
    while (i < key.len) : (i += 1) {
        const c = key[i];
        const ok = (c >= 'a' && c <= 'z') ||
            (c >= 'A' && c <= 'Z') ||
            (c >= '0' && c <= '9') ||
            c == '_' ||
            c == '$';
        if (!ok) return false;
    }
    return true;
}

/// Format a property key for `DevalueError.path` (`.foo` or `["foo-bar"]`).
pub fn stringifyKey(allocator: std.mem.Allocator, key: []const u8) -> ![]u8 {
    if (isValidIdentifier(key)) {
        return try std.fmt.allocPrint(allocator, ".{s}", .{key});
    }
    const quoted = try stringifyString(allocator, key);
    defer allocator.free(quoted);
    return try std.fmt.allocPrint(allocator, "[{s}]", .{quoted});
}

/// Escape and quote a UTF-8 string for safe embedding in JSON and `<script>` tags.
/// Escapes `"`, `\`, `<` (`\u003C`), control characters (`\b`, `\f`, `\n`, `\r`, `\t`, `\u00XX`),
/// and U+2028 / U+2029 line/paragraph separators.
pub fn stringifyString(allocator: std.mem.Allocator, str: []const u8) -> ![]u8 {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);

    try out.append(allocator, '"');
    let i: usize = 0;
    while (i < str.len) : (i += 1) {
        const c = str[i];
        if (c == '"') {
            try out.appendSlice(allocator, "\\\"");
        } else if (c == '\\') {
            try out.appendSlice(allocator, "\\\\");
        } else if (c == '<') {
            try out.appendSlice(allocator, "\\u003C");
        } else if (c == 0x08) {
            try out.appendSlice(allocator, "\\b");
        } else if (c == 0x0C) {
            try out.appendSlice(allocator, "\\f");
        } else if (c == '\n') {
            try out.appendSlice(allocator, "\\n");
        } else if (c == '\r') {
            try out.appendSlice(allocator, "\\r");
        } else if (c == '\t') {
            try out.appendSlice(allocator, "\\t");
        } else if (c < 0x20) {
            const hex = try std.fmt.allocPrint(allocator, "\\u{x:0>4}", .{c});
            defer allocator.free(hex);
            try out.appendSlice(allocator, hex);
        } else if (c == 0xE2 && (i + 2) < str.len && str[i + 1] == 0x80 && (str[i + 2] == 0xA8 || str[i + 2] == 0xA9)) {
            if (str[i + 2] == 0xA8) {
                try out.appendSlice(allocator, "\\u2028");
            } else {
                try out.appendSlice(allocator, "\\u2029");
            }
            i += 2;
        } else {
            try out.append(allocator, c);
        }
    }
    try out.append(allocator, '"');
    return try out.toOwnedSlice(allocator);
}

/// Format an object literal key for `uneval`: bare identifier if valid, else safely quoted string.
pub fn safeKey(allocator: std.mem.Allocator, key: []const u8) -> ![]u8 {
    if (isValidIdentifier(key)) {
        return try allocator.dupe(u8, key);
    }
    return try stringifyString(allocator, key);
}

/// Format a property access for `uneval`: `.key` if valid identifier, else `["key"]`.
pub fn safeProp(allocator: std.mem.Allocator, key: []const u8) -> ![]u8 {
    if (isValidIdentifier(key)) {
        return try std.fmt.allocPrint(allocator, ".{s}", .{key});
    }
    const quoted = try stringifyString(allocator, key);
    defer allocator.free(quoted);
    return try std.fmt.allocPrint(allocator, "[{s}]", .{quoted});
}

/// Bounded property-key quoting cache mirroring `quote_key` in `src/utils.js`.
pub struct KeyCache {
    allocator: std.mem.Allocator,
    map: std.StringHashMap([]u8),

    pub static fn init(allocator: std.mem.Allocator): KeyCache {
        return KeyCache{
            .allocator = allocator,
            .map = std.StringHashMap([]u8).init(allocator),
        };
    }

    pub fn deinit(*_) {
        let it = _.map.iterator();
        while (entry := it.next()) {
            _.allocator.free(entry.key_ptr.*);
            _.allocator.free(entry.value_ptr.*);
        }
        _.map.deinit();
    }

    pub fn clear(*_) {
        let it = _.map.iterator();
        while (entry := it.next()) {
            _.allocator.free(entry.key_ptr.*);
            _.allocator.free(entry.value_ptr.*);
        }
        _.map.clearRetainingCapacity();
    }

    /// Quote a property key, caching keys up to `MAX_CACHED_KEY_LENGTH` bytes (max 1024 entries).
    pub fn quoteKey(*_, key: []const u8) -> ![]const u8 {
        if (key.len > MAX_CACHED_KEY_LENGTH) {
            return try stringifyString(_.allocator, key);
        }
        if (cached := _.map.get(key)) {
            return cached;
        }
        if (_.map.count() >= 1024) {
            _.clear();
        }
        const keyCopy = try _.allocator.dupe(u8, key);
        errdefer _.allocator.free(keyCopy);
        const quoted = try stringifyString(_.allocator, key);
        errdefer _.allocator.free(quoted);
        try _.map.put(keyCopy, quoted);
        return quoted;
    }
}

/// Returns true if `n` is a valid JavaScript array index (`0 <= n <= MAX_ARRAY_INDEX`).
pub fn isValidArrayIndex(n: i64): bool {
    if (n < 0) return false;
    return @as(u64, @intCast(n)) <= MAX_ARRAY_INDEX;
}

/// Returns true if `n` is a valid JavaScript array length (`0 <= n <= MAX_ARRAY_LEN`).
pub fn isValidArrayLen(n: i64): bool {
    if (n < 0) return false;
    return @as(u64, @intCast(n)) <= MAX_ARRAY_LEN;
}

/// Returns true if `s` is a canonical decimal string representing a valid JavaScript array index.
pub fn isValidArrayIndexString(s: []const u8): bool {
    if (s.len == 0) return false;
    if (s.len > 1 && s[0] == '0') return false;
    for (c of s) {
        if (c < '0' || c > '9') return false;
    }
    const parsed = std.fmt.parseInt(u64, s, 10) catch return false;
    return parsed <= MAX_ARRAY_INDEX;
}

/// Returns the length of the leading run of valid array indices in `keys`.
pub fn arrayIndexCut(keys: []const []const u8): usize {
    let i: usize = keys.len;
    while (i > 0) {
        i -= 1;
        if (isValidArrayIndexString(keys[i])) {
            return i + 1;
        }
    }
    return 0;
}

/// Given the own enumerable string keys of an array-like value in property order,
/// returns the leading run of them that are valid array indices.
/// Mirrors `filterArrayIndices` (`filter_array_indices`) from `src/utils.js`.
pub fn filterArrayIndices(allocator: std.mem.Allocator, keys: []const []const u8) -> ![][]const u8 {
    const cut = arrayIndexCut(keys);
    return try allocator.dupe([]const u8, keys[0..cut]);
}

/// Returns the number of base-10 digits in a non-negative integer `n`.
pub fn decimalDigits(n: u64): usize {
    if (n == 0) return 1;
    let count: usize = 0;
    let v = n;
    while (v > 0) {
        v /= 10;
        count += 1;
    }
    return count;
}
