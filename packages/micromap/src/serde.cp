// JSON serialization and deserialization support for `micromap` `Map` and `Set`.
// Ported 1:1 from Rust `micromap` 0.3.0 (`src/map/serialization.rs`, `src/set/serialization.rs`).

const std = @import("std");
import {
    MicroMapError,
    appendDebugValue,
    appendDisplayValue,
    appendEscapedQuoted,
} from "./common.cp";
import * as map_mod from "./map.cp";
import * as set_mod from "./set.cp";

/// Errors returned by JSON deserialization into `Map` or `Set`.
pub error MicroMapSerdeError {
    UnexpectedEof,
    ExpectedObjectStart,
    ExpectedArrayStart,
    ExpectedColon,
    ExpectedCommaOrEnd,
    ExpectedString,
    InvalidNumber,
    InvalidBool,
    InvalidEscape,
    CapacityExceeded,
    OutOfMemory,
}

/// Lightweight zero-allocation JSON scanner for deserializing `Map` and `Set`.
struct JsonCursor {
    src: []const u8,
    pos: usize,

    fn skipWs(*_) {
        while (_.pos < _.src.len) {
            const b = _.src[_.pos];
            if (b == ' ' || b == '\t' || b == '\r' || b == '\n') {
                _.pos += 1;
            } else {
                break;
            }
        }
    }

    fn peek(*_): u8? {
        _.skipWs();
        if (_.pos >= _.src.len) return null;
        return _.src[_.pos];
    }

    fn consumeByte(*_, expected: u8): bool {
        _.skipWs();
        if (_.pos < _.src.len && _.src[_.pos] == expected) {
            _.pos += 1;
            return true;
        }
        return false;
    }

    /// Parses a JSON string token and returns a slice into `src` (when unescaped) or
    /// allocates an unescaped copy using `alloc`.
    fn parseStringAlloc(*_, alloc: std.mem.Allocator): MicroMapSerdeError![]u8 {
        _.skipWs();
        if (_.pos >= _.src.len || _.src[_.pos] != '"') {
            return MicroMapSerdeError.ExpectedString;
        }
        _.pos += 1;
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(alloc);

        while (_.pos < _.src.len) {
            const b = _.src[_.pos];
            _.pos += 1;
            if (b == '"') {
                return out.toOwnedSlice(alloc) catch return MicroMapSerdeError.OutOfMemory;
            }
            if (b == '\\') {
                if (_.pos >= _.src.len) return MicroMapSerdeError.UnexpectedEof;
                const esc = _.src[_.pos];
                _.pos += 1;
                switch (esc) {
                    '"' => out.append(alloc, '"') catch return MicroMapSerdeError.OutOfMemory,
                    '\\' => out.append(alloc, '\\') catch return MicroMapSerdeError.OutOfMemory,
                    '/' => out.append(alloc, '/') catch return MicroMapSerdeError.OutOfMemory,
                    'n' => out.append(alloc, '\n') catch return MicroMapSerdeError.OutOfMemory,
                    'r' => out.append(alloc, '\r') catch return MicroMapSerdeError.OutOfMemory,
                    't' => out.append(alloc, '\t') catch return MicroMapSerdeError.OutOfMemory,
                    else => return MicroMapSerdeError.InvalidEscape,
                }
            } else {
                out.append(alloc, b) catch return MicroMapSerdeError.OutOfMemory;
            }
        }
        return MicroMapSerdeError.UnexpectedEof;
    }

    /// Parses a JSON string slice directly without allocating (valid when no escape sequences appear).
    fn parseStringBorrowed(*_): MicroMapSerdeError![]const u8 {
        _.skipWs();
        if (_.pos >= _.src.len || _.src[_.pos] != '"') {
            return MicroMapSerdeError.ExpectedString;
        }
        _.pos += 1;
        const start = _.pos;
        while (_.pos < _.src.len) {
            const b = _.src[_.pos];
            if (b == '"') {
                const slice = _.src[start.._.pos];
                _.pos += 1;
                return slice;
            }
            if (b == '\\') {
                return MicroMapSerdeError.InvalidEscape;
            }
            _.pos += 1;
        }
        return MicroMapSerdeError.UnexpectedEof;
    }

    /// Parses a signed or unsigned integer of type `IntT`.
    fn parseInt(*_, comptime IntT: type): MicroMapSerdeError!IntT {
        _.skipWs();
        const start = _.pos;
        if (_.pos < _.src.len && _.src[_.pos] == '-') {
            _.pos += 1;
        }
        let digits: usize = 0;
        while (_.pos < _.src.len && _.src[_.pos] >= '0' && _.src[_.pos] <= '9') {
            _.pos += 1;
            digits += 1;
        }
        if (digits == 0) {
            return MicroMapSerdeError.InvalidNumber;
        }
        return std.fmt.parseInt(IntT, _.src[start.._.pos], 10) catch {
            return MicroMapSerdeError.InvalidNumber;
        };
    }

    /// Parses a boolean literal (`true` or `false`).
    fn parseBool(*_): MicroMapSerdeError!bool {
        _.skipWs();
        if (std.mem.startsWith(u8, _.src[_.pos..], "true")) {
            _.pos += 4;
            return true;
        }
        if (std.mem.startsWith(u8, _.src[_.pos..], "false")) {
            _.pos += 5;
            return false;
        }
        return MicroMapSerdeError.InvalidBool;
    }
}

/// Serializes any `Map(K, V, N)` to a compact JSON object string.
pub fn serializeMapJson(
    comptime K: type,
    comptime V: type,
    comptime N: usize,
    alloc: std.mem.Allocator,
    m: *const map_mod.Map(K, V, N),
): ![]u8 {
    return m.toJson(alloc);
}

/// Serializes any `Set(T, N)` to a compact JSON array string.
pub fn serializeSetJson(
    comptime T: type,
    comptime N: usize,
    alloc: std.mem.Allocator,
    s: *const set_mod.Set(T, N),
): ![]u8 {
    return s.toJson(alloc);
}

/// Deserializes a JSON object `{"k": 123, ...}` into a `Map([]const u8, IntV, N)` borrowing key slices from `json`.
pub fn deserializeStrIntMapJson(
    comptime IntV: type,
    comptime N: usize,
    json: []const u8,
): MicroMapSerdeError!map_mod.Map([]const u8, IntV, N) {
    let cur = JsonCursor{ src: json, pos: 0 };
    if (!cur.consumeByte('{')) return MicroMapSerdeError.ExpectedObjectStart;

    let out = map_mod.Map([]const u8, IntV, N).new();
    if (cur.consumeByte('}')) return out;

    while (true) {
        const key = try cur.parseStringBorrowed();
        if (!cur.consumeByte(':')) return MicroMapSerdeError.ExpectedColon;
        const val = try cur.parseInt(IntV);
        * = out.insertChecked(key, val) catch return MicroMapSerdeError.CapacityExceeded;

        if (cur.consumeByte('}')) break;
        if (!cur.consumeByte(',')) return MicroMapSerdeError.ExpectedCommaOrEnd;
    }
    return out;
}

/// Deserializes a JSON object `{"k": "v", ...}` into a `Map([]const u8, []const u8, N)` borrowing slices from `json`.
pub fn deserializeStrStrMapJson(
    comptime N: usize,
    json: []const u8,
): MicroMapSerdeError!map_mod.Map([]const u8, []const u8, N) {
    let cur = JsonCursor{ src: json, pos: 0 };
    if (!cur.consumeByte('{')) return MicroMapSerdeError.ExpectedObjectStart;

    let out = map_mod.Map([]const u8, []const u8, N).new();
    if (cur.consumeByte('}')) return out;

    while (true) {
        const key = try cur.parseStringBorrowed();
        if (!cur.consumeByte(':')) return MicroMapSerdeError.ExpectedColon;
        const val = try cur.parseStringBorrowed();
        * = out.insertChecked(key, val) catch return MicroMapSerdeError.CapacityExceeded;

        if (cur.consumeByte('}')) break;
        if (!cur.consumeByte(',')) return MicroMapSerdeError.ExpectedCommaOrEnd;
    }
    return out;
}

/// Deserializes a JSON array `[1, 2, 3]` into a `Set(IntT, N)`.
pub fn deserializeIntSetJson(
    comptime IntT: type,
    comptime N: usize,
    json: []const u8,
): MicroMapSerdeError!set_mod.Set(IntT, N) {
    let cur = JsonCursor{ src: json, pos: 0 };
    if (!cur.consumeByte('[')) return MicroMapSerdeError.ExpectedArrayStart;

    let out = set_mod.Set(IntT, N).new();
    if (cur.consumeByte(']')) return out;

    while (true) {
        const elem = try cur.parseInt(IntT);
        * = out.insertChecked(elem) catch return MicroMapSerdeError.CapacityExceeded;

        if (cur.consumeByte(']')) break;
        if (!cur.consumeByte(',')) return MicroMapSerdeError.ExpectedCommaOrEnd;
    }
    return out;
}

/// Deserializes a JSON array `["a", "b"]` into a `Set([]const u8, N)` borrowing slices from `json`.
pub fn deserializeStrSetJson(
    comptime N: usize,
    json: []const u8,
): MicroMapSerdeError!set_mod.Set([]const u8, N) {
    let cur = JsonCursor{ src: json, pos: 0 };
    if (!cur.consumeByte('[')) return MicroMapSerdeError.ExpectedArrayStart;

    let out = set_mod.Set([]const u8, N).new();
    if (cur.consumeByte(']')) return out;

    while (true) {
        const elem = try cur.parseStringBorrowed();
        * = out.insertChecked(elem) catch return MicroMapSerdeError.CapacityExceeded;

        if (cur.consumeByte(']')) break;
        if (!cur.consumeByte(',')) return MicroMapSerdeError.ExpectedCommaOrEnd;
    }
    return out;
}

/// Deserializes a JSON array `[true, false]` into a `Set(bool, N)`.
pub fn deserializeBoolSetJson(
    comptime N: usize,
    json: []const u8,
): MicroMapSerdeError!set_mod.Set(bool, N) {
    let cur = JsonCursor{ src: json, pos: 0 };
    if (!cur.consumeByte('[')) return MicroMapSerdeError.ExpectedArrayStart;

    let out = set_mod.Set(bool, N).new();
    if (cur.consumeByte(']')) return out;

    while (true) {
        const elem = try cur.parseBool();
        * = out.insertChecked(elem) catch return MicroMapSerdeError.CapacityExceeded;

        if (cur.consumeByte(']')) break;
        if (!cur.consumeByte(',')) return MicroMapSerdeError.ExpectedCommaOrEnd;
    }
    return out;
}

/// Deserializes a JSON object `{"flag": true, ...}` into a `Map([]const u8, bool, N)`.
pub fn deserializeStrBoolMapJson(
    comptime N: usize,
    json: []const u8,
): MicroMapSerdeError!map_mod.Map([]const u8, bool, N) {
    let cur = JsonCursor{ src: json, pos: 0 };
    if (!cur.consumeByte('{')) return MicroMapSerdeError.ExpectedObjectStart;

    let out = map_mod.Map([]const u8, bool, N).new();
    if (cur.consumeByte('}')) return out;

    while (true) {
        const key = try cur.parseStringBorrowed();
        if (!cur.consumeByte(':')) return MicroMapSerdeError.ExpectedColon;
        const val = try cur.parseBool();
        * = out.insertChecked(key, val) catch return MicroMapSerdeError.CapacityExceeded;

        if (cur.consumeByte('}')) break;
        if (!cur.consumeByte(',')) return MicroMapSerdeError.ExpectedCommaOrEnd;
    }
    return out;
}

/// Deserializes a JSON object with stringified integer keys `{"1": 10, "2": 20}` into `Map(IntK, IntV, N)`.
pub fn deserializeIntIntMapJson(
    comptime IntK: type,
    comptime IntV: type,
    comptime N: usize,
    json: []const u8,
): MicroMapSerdeError!map_mod.Map(IntK, IntV, N) {
    let cur = JsonCursor{ src: json, pos: 0 };
    if (!cur.consumeByte('{')) return MicroMapSerdeError.ExpectedObjectStart;

    let out = map_mod.Map(IntK, IntV, N).new();
    if (cur.consumeByte('}')) return out;

    while (true) {
        const key_str = try cur.parseStringBorrowed();
        const key = std.fmt.parseInt(IntK, key_str, 10) catch {
            return MicroMapSerdeError.InvalidNumber;
        };
        if (!cur.consumeByte(':')) return MicroMapSerdeError.ExpectedColon;
        const val = try cur.parseInt(IntV);
        * = out.insertChecked(key, val) catch return MicroMapSerdeError.CapacityExceeded;

        if (cur.consumeByte('}')) break;
        if (!cur.consumeByte(',')) return MicroMapSerdeError.ExpectedCommaOrEnd;
    }
    return out;
}

/// Deserializes a JSON object `{"k": 123}` allocating unescaped key copies into `alloc`.
/// Caller must free each key slice when done.
pub fn deserializeOwnedStrIntMapJson(
    comptime IntV: type,
    comptime N: usize,
    alloc: std.mem.Allocator,
    json: []const u8,
): MicroMapSerdeError!map_mod.Map([]u8, IntV, N) {
    let cur = JsonCursor{ src: json, pos: 0 };
    if (!cur.consumeByte('{')) return MicroMapSerdeError.ExpectedObjectStart;

    let out = map_mod.Map([]u8, IntV, N).new();
    if (cur.consumeByte('}')) return out;

    while (true) {
        const key = try cur.parseStringAlloc(alloc);
        if (!cur.consumeByte(':')) {
            alloc.free(key);
            return MicroMapSerdeError.ExpectedColon;
        }
        const val = cur.parseInt(IntV) catch |e| {
            alloc.free(key);
            return e;
        };
        * = out.insertChecked(key, val) catch {
            alloc.free(key);
            return MicroMapSerdeError.CapacityExceeded;
        };

        if (cur.consumeByte('}')) break;
        if (!cur.consumeByte(',')) return MicroMapSerdeError.ExpectedCommaOrEnd;
    }
    return out;
}
