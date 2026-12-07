// Source: npm/fast-querystring@1.1.2 (https://github.com/anonrig/fast-querystring, MIT) | Upstream LOC: 311 -> CP LOC: 500 (160.8%)

const std = @import("std");

/// Characters that do not need escaping when generating query strings:
/// `! - . _ ~ ' ( ) *`, digits, ASCII uppercase, ASCII lowercase.
/// Ported 1:1 from `lib/internals/querystring.js` (originally Node.js `lib/internal/querystring.js`).
pub const noEscape: [128]u8 = [
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, // 0 - 15
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, // 16 - 31
    0, 1, 0, 0, 0, 0, 0, 1, 1, 1, 1, 0, 0, 1, 1, 0, // 32 - 47
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, // 48 - 63
    0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, // 64 - 79
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 1, // 80 - 95
    0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, // 96 - 111
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 1, 0, // 112 - 127
];

const UPPER_HEX: []const u8 = "0123456789ABCDEF";

/// Append uppercase `%XX` percent-encoding for a single byte.
fn appendHexByte(allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), byte: u8) -> !void {
    let encoded: [3]u8 = [ '%', UPPER_HEX[@as(usize, byte >> 4)], UPPER_HEX[@as(usize, byte & 0x0f)] ];
    try out.appendSlice(allocator, encoded[0..3]);
}

/// Percent-encode a UTF-8 string according to RFC 3986 / Node.js `querystring.escape`.
/// Mirrors `encodeString(str)` from `lib/internals/querystring.js`.
pub fn encodeString(allocator: std.mem.Allocator, str: []const u8) -> ![]u8 {
    const len = str.len;
    if (len == 0) {
        return try allocator.alloc(u8, 0);
    }

    let out: std.ArrayListUnmanaged(u8) = .{};
    errdefer out.deinit(allocator);

    let lastPos: usize = 0;
    let i: usize = 0;

    while (i < len) {
        let c = str[i];

        // ASCII fast path
        while (c < 0x80) {
            if (noEscape[@as(usize, c)] != 1) {
                if (lastPos < i) {
                    try out.appendSlice(allocator, str[lastPos..i]);
                }
                lastPos = i + 1;
                try appendHexByte(allocator, &out, c);
            }

            i += 1;
            if (i == len) {
                break;
            }
            c = str[i];
        }

        if (i == len) {
            break;
        }

        if (lastPos < i) {
            try out.appendSlice(allocator, str[lastPos..i]);
        }

        // Multi-byte UTF-8 byte sequence: validate and percent-encode each UTF-8 byte
        const seqLen = std.unicode.utf8ByteSequenceLength(c) catch {
            return error.URIMalformed;
        };
        if (i + seqLen > len) {
            return error.URIMalformed;
        }
        * = std.unicode.utf8Decode(str[i .. i + seqLen]) catch {
            return error.URIMalformed;
        };

        let k: usize = 0;
        while (k < seqLen) {
            try appendHexByte(allocator, &out, str[i + k]);
            k += 1;
        }
        i += seqLen;
        lastPos = i;
    }

    if (lastPos == 0) {
        out.deinit(allocator);
        return try allocator.dupe(u8, str);
    }
    if (lastPos < len) {
        try out.appendSlice(allocator, str[lastPos..len]);
    }
    return try out.toOwnedSlice(allocator);
}

fn hexVal(ch: u8) -> (u8)? {
    if (ch >= '0' && ch <= '9') {
        return ch - '0';
    }
    if (ch >= 'a' && ch <= 'f') {
        return ch - 'a' + 10;
    }
    if (ch >= 'A' && ch <= 'F') {
        return ch - 'A' + 10;
    }
    return null;
}

/// Fast URI component decoder (mirrors `fast-decode-uri-component`).
/// Returns `null` if any `%` escape sequence is incomplete, has invalid hex digits,
/// or produces an invalid UTF-8 byte sequence.
pub fn fastDecode(allocator: std.mem.Allocator, input: []const u8) -> !([]u8)? {
    let out: std.ArrayListUnmanaged(u8) = .{};
    errdefer out.deinit(allocator);

    let i: usize = 0;
    while (i < input.len) {
        const ch = input[i];
        if (ch == '%') {
            if (i + 2 >= input.len) {
                out.deinit(allocator);
                return null;
            }
            const hi = hexVal(input[i + 1]);
            const lo = hexVal(input[i + 2]);
            if (hi == null || lo == null) {
                out.deinit(allocator);
                return null;
            }
            const byte: u8 = (hi.? << 4) | lo.?;
            try out.append(allocator, byte);
            i += 3;
        } else {
            try out.append(allocator, ch);
            i += 1;
        }
    }

    if (!std.unicode.utf8ValidateSlice(out.items)) {
        out.deinit(allocator);
        return null;
    }

    return try out.toOwnedSlice(allocator);
}

/// Replace all `'+'` characters in `input` with ASCII space `' '`.
fn replacePlusWithSpace(allocator: std.mem.Allocator, input: []const u8) -> ![]u8 {
    let buf = try allocator.dupe(u8, input);
    let i: usize = 0;
    while (i < buf.len) {
        if (buf[i] == '+') {
            buf[i] = ' ';
        }
        i += 1;
    }
    return buf;
}

/// Represents either a single string value or an array of string values for a parsed query key.
pub struct ParsedEntry {
    pub key: []u8,
    pub values: std.ArrayListUnmanaged([]u8),

    pub fn isArray() -> bool {
        return _.values.items.len > 1;
    }

    pub fn first() -> ([]const u8)? {
        if (_.values.items.len == 0) {
            return null;
        }
        return _.values.items[0];
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        allocator.free(_.key);
        let i: usize = 0;
        while (i < _.values.items.len) {
            allocator.free(_.values.items[i]);
            i += 1;
        }
        _.values.deinit(allocator);
    }
}

/// Parsed query string object preserving insertion order and supporting multi-value keys.
pub struct ParsedQuery {
    pub entries: std.ArrayListUnmanaged(ParsedEntry),

    pub static fn init() -> ParsedQuery {
        return ParsedQuery{
            .entries = .{},
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            _.entries.items[i].deinit(allocator);
            i += 1;
        }
        _.entries.deinit(allocator);
    }

    /// Number of unique keys in the parsed query object.
    pub fn len() -> usize {
        return _.entries.items.len;
    }

    /// Look up the first value for `key`, or `null` if absent.
    pub fn get(key: []const u8) -> ([]const u8)? {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[i].key, key)) {
                return _.entries.items[i].first();
            }
            i += 1;
        }
        return null;
    }

    /// Look up all values for `key` (returns empty slice if absent).
    pub fn getAll(key: []const u8) -> []const []u8 {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[i].key, key)) {
                return _.entries.items[i].values.items;
            }
            i += 1;
        }
        return &.{};
    }

    /// Check whether `key` exists in the parsed query object.
    pub fn has(key: []const u8) -> bool {
        return _.get(key) != null;
    }

    fn insertOwned(*_, allocator: std.mem.Allocator, key: []u8, value: []u8) -> !void {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[i].key, key)) {
                allocator.free(key);
                try _.entries.items[i].values.append(allocator, value);
                return;
            }
            i += 1;
        }
        let vals: std.ArrayListUnmanaged([]u8) = .{};
        errdefer vals.deinit(allocator);
        try vals.append(allocator, value);
        try _.entries.append(allocator, ParsedEntry{
            .key = key,
            .values = vals,
        });
    }
}

/// Parse a URL query string into a `ParsedQuery` map of key -> value(s).
/// Ported 1:1 from `lib/parse.js` in `fast-querystring@1.1.2`.
pub fn parse(allocator: std.mem.Allocator, input: []const u8) -> !ParsedQuery {
    let result = ParsedQuery.init();
    errdefer result.deinit(allocator);

    const inputLength = input.len;
    let startingIndex: i64 = -1;
    let equalityIndex: i64 = -1;
    let shouldDecodeKey = false;
    let shouldDecodeValue = false;
    let keyHasPlus = false;
    let valueHasPlus = false;

    // Boundary of inputLength + 1 to process the final pair inside the loop.
    let i: usize = 0;
    while (i < inputLength + 1) {
        const c: u8 = if (i != inputLength) input[i] else 38; // '&'

        // Handle '&' and end of input to flush the current key/value pair
        if (c == 38) {
            const hasBothKeyValuePair = equalityIndex > startingIndex;

            // Reuse equalityIndex to mark the end of key when '=' is absent
            if (!hasBothKeyValuePair) {
                equalityIndex = @as(i64, @intCast(i));
            }

            const keyStart: usize = @as(usize, @intCast(startingIndex + 1));
            const keyEnd: usize = @as(usize, @intCast(equalityIndex));
            const rawKey = input[keyStart..keyEnd];

            // Add key/value pair only if it contains '=' or key is non-empty
            if (hasBothKeyValuePair || rawKey.len > 0) {
                let keyOwned = if (keyHasPlus)
                    try replacePlusWithSpace(allocator, rawKey)
                else
                    try allocator.dupe(u8, rawKey);
                errdefer allocator.free(keyOwned);

                if (shouldDecodeKey) {
                    const decoded = try fastDecode(allocator, keyOwned);
                    if (d := decoded) {
                        allocator.free(keyOwned);
                        keyOwned = d;
                    }
                }

                let valOwned: []u8 = undefined;
                if (hasBothKeyValuePair) {
                    const valStart: usize = @as(usize, @intCast(equalityIndex + 1));
                    const rawVal = input[valStart..i];
                    valOwned = if (valueHasPlus)
                        try replacePlusWithSpace(allocator, rawVal)
                    else
                        try allocator.dupe(u8, rawVal);

                    if (shouldDecodeValue) {
                        const decodedVal = try fastDecode(allocator, valOwned);
                        if (d := decodedVal) {
                            allocator.free(valOwned);
                            valOwned = d;
                        }
                    }
                } else {
                    valOwned = try allocator.alloc(u8, 0);
                }

                try result.insertOwned(allocator, keyOwned, valOwned);
            }

            // Reset state for next pair
            startingIndex = @as(i64, @intCast(i));
            equalityIndex = @as(i64, @intCast(i));
            shouldDecodeKey = false;
            shouldDecodeValue = false;
            keyHasPlus = false;
            valueHasPlus = false;
        } else if (c == 61) {
            // '='
            if (equalityIndex <= startingIndex) {
                equalityIndex = @as(i64, @intCast(i));
            } else {
                // If '=' occurs again in the value, mark value for decoding
                shouldDecodeValue = true;
            }
        } else if (c == 43) {
            // '+'
            if (equalityIndex > startingIndex) {
                valueHasPlus = true;
            } else {
                keyHasPlus = true;
            }
        } else if (c == 37) {
            // '%'
            if (equalityIndex > startingIndex) {
                shouldDecodeValue = true;
            } else {
                shouldDecodeKey = true;
            }
        }

        i += 1;
    }

    return result;
}

/// Tag identifying the scalar type of a `PrimitiveValue`.
pub enum PrimitiveKind {
    str,
    int,
    float,
    boolean,
    nullVal,
}

/// Primitive scalar value supported by `stringify`.
pub struct PrimitiveValue {
    pub kind: PrimitiveKind = .nullVal,
    pub strVal: []const u8 = "",
    pub intVal: i64 = 0,
    pub floatVal: f64 = 0.0,
    pub boolVal: bool = false,

    pub static fn fromString(s: []const u8) -> PrimitiveValue {
        return PrimitiveValue{ .kind = .str, .strVal = s };
    }

    pub static fn fromInt(n: i64) -> PrimitiveValue {
        return PrimitiveValue{ .kind = .int, .intVal = n };
    }

    pub static fn fromFloat(f: f64) -> PrimitiveValue {
        return PrimitiveValue{ .kind = .float, .floatVal = f };
    }

    pub static fn fromBool(b: bool) -> PrimitiveValue {
        return PrimitiveValue{ .kind = .boolean, .boolVal = b };
    }

    pub static fn fromNull() -> PrimitiveValue {
        return PrimitiveValue{ .kind = .nullVal };
    }
}

/// Key/value entry passed to `stringify` (supports either a single primitive or an array of primitives).
pub struct QueryInputEntry {
    pub key: []const u8,
    pub isArray: bool = false,
    pub primitive: PrimitiveValue = PrimitiveValue{},
    pub array: []const PrimitiveValue = &.{},

    pub static fn single(key: []const u8, val: PrimitiveValue) -> QueryInputEntry {
        return QueryInputEntry{
            .key = key,
            .isArray = false,
            .primitive = val,
        };
    }

    pub static fn many(key: []const u8, vals: []const PrimitiveValue) -> QueryInputEntry {
        return QueryInputEntry{
            .key = key,
            .isArray = true,
            .array = vals,
        };
    }
}

/// Convert a `PrimitiveValue` to its percent-encoded query string representation.
/// Ported 1:1 from `getAsPrimitive(value)` in `lib/stringify.js`.
pub fn getAsPrimitive(allocator: std.mem.Allocator, value: PrimitiveValue) -> ![]u8 {
    if (value.kind == .str) {
        return try encodeString(allocator, value.strVal);
    }
    if (value.kind == .int) {
        return try std.fmt.allocPrint(allocator, "{d}", .{value.intVal});
    }
    if (value.kind == .boolean) {
        return try allocator.dupe(u8, if (value.boolVal) "true" else "false");
    }
    if (value.kind == .float) {
        if (!std.math.isFinite(value.floatVal)) {
            return try allocator.alloc(u8, 0);
        }
        const formatted = try std.fmt.allocPrint(allocator, "{d}", .{value.floatVal});
        if (value.floatVal < 1e21) {
            return formatted;
        }
        defer allocator.free(formatted);
        return try encodeString(allocator, formatted);
    }
    return try allocator.alloc(u8, 0);
}

/// Serialize a list of key/value entries into a URL query string.
/// Ported 1:1 from `lib/stringify.js` in `fast-querystring@1.1.2`.
pub fn stringify(allocator: std.mem.Allocator, entries: []const QueryInputEntry) -> ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .{};
    errdefer out.deinit(allocator);

    let i: usize = 0;
    while (i < entries.len) {
        const entry = entries[i];
        const encodedKey = try encodeString(allocator, entry.key);
        defer allocator.free(encodedKey);

        if (i > 0) {
            try out.append(allocator, '&');
        }

        if (entry.isArray) {
            let j: usize = 0;
            while (j < entry.array.len) {
                if (j > 0) {
                    try out.append(allocator, '&');
                }
                try out.appendSlice(allocator, encodedKey);
                try out.append(allocator, '=');
                const prim = try getAsPrimitive(allocator, entry.array[j]);
                defer allocator.free(prim);
                try out.appendSlice(allocator, prim);
                j += 1;
            }
        } else {
            try out.appendSlice(allocator, encodedKey);
            try out.append(allocator, '=');
            const prim = try getAsPrimitive(allocator, entry.primitive);
            defer allocator.free(prim);
            try out.appendSlice(allocator, prim);
        }

        i += 1;
    }

    return try out.toOwnedSlice(allocator);
}
