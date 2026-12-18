// Source: npm/fast-querystring@1.1.2 (https://github.com/anonrig/fast-querystring, MIT) | Upstream LOC: 311 -> CP LOC: 271 (87.1%)
const std = @import("std");

pub const noEscape: [128]u8 = [
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 1, 0, 0, 0, 0, 0, 1, 1, 1, 1, 0, 0, 1, 1, 0,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0,
    0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 1,
    0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 1, 0,
];

const UPPER_HEX: []const u8 = "0123456789ABCDEF";

fn appendHexByte(allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), byte: u8) -> !void {
    const encoded: [3]u8 = [ '%', UPPER_HEX[@as(usize, byte >> 4)], UPPER_HEX[@as(usize, byte & 0x0f)] ];
    try out.appendSlice(allocator, encoded[0..3]);
}

pub fn encodeString(allocator: std.mem.Allocator, str: []const u8) -> ![]u8 {
    const len = str.len;
    if (len == 0) return try allocator.alloc(u8, 0);
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);
    let lastPos: usize = 0;
    let i: usize = 0;

    while (i < len) {
        let c = str[i];
        while (c < 0x80) {
            if (noEscape[@as(usize, c)] != 1) {
                if (lastPos < i) try out.appendSlice(allocator, str[lastPos..i]);
                lastPos = i + 1;
                try appendHexByte(allocator, &out, c);
            }
            i += 1;
            if (i == len) break;
            c = str[i];
        }
        if (i == len) break;
        if (lastPos < i) try out.appendSlice(allocator, str[lastPos..i]);
        const seqLen = std.unicode.utf8ByteSequenceLength(c) catch return error.URIMalformed;
        if (i + seqLen > len) return error.URIMalformed;
        * = std.unicode.utf8Decode(str[i .. i + seqLen]) catch return error.URIMalformed;
        for (b of str[i .. i + seqLen]) try appendHexByte(allocator, &out, b);
        i += seqLen;
        lastPos = i;
    }

    if (lastPos == 0) {
        out.deinit(allocator);
        return try allocator.dupe(u8, str);
    }
    if (lastPos < len) try out.appendSlice(allocator, str[lastPos..len]);
    return try out.toOwnedSlice(allocator);
}

fn hexVal(ch: u8) -> (u8)? {
    if (ch >= '0' && ch <= '9') return ch - '0';
    if (ch >= 'a' && ch <= 'f') return ch - 'a' + 10;
    if (ch >= 'A' && ch <= 'F') return ch - 'A' + 10;
    return null;
}

pub fn fastDecode(allocator: std.mem.Allocator, input: []const u8) -> !([]u8)? {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);
    let i: usize = 0;
    while (i < input.len) {
        if (input[i] == '%') {
            if (i + 2 >= input.len) { out.deinit(allocator); return null; }
            const hi = hexVal(input[i + 1]);
            const lo = hexVal(input[i + 2]);
            if (hi == null || lo == null) { out.deinit(allocator); return null; }
            try out.append(allocator, (hi.? << 4) | lo.?);
            i += 3;
        } else {
            try out.append(allocator, input[i]);
            i += 1;
        }
    }
    if (!std.unicode.utf8ValidateSlice(out.items)) { out.deinit(allocator); return null; }
    return try out.toOwnedSlice(allocator);
}

fn decodePart(allocator: std.mem.Allocator, raw: []const u8, hasPlus: bool, shouldDecode: bool) -> ![]u8 {
    let owned = try allocator.dupe(u8, raw);
    errdefer allocator.free(owned);
    if (hasPlus) {
        for (i of 0..owned.len) if (owned[i] == '+') owned[i] = ' ';
    }
    if (shouldDecode) {
        if (d := try fastDecode(allocator, owned)) {
            allocator.free(owned);
            return d;
        }
    }
    return owned;
}

pub struct ParsedEntry {
    pub key: []u8,
    pub values: std.ArrayListUnmanaged([]u8),

    pub fn isArray() -> bool { return _.values.items.len > 1; }
    pub fn first() -> ([]const u8)? { return if (_.values.items.len == 0) null else _.values.items[0]; }
    pub fn deinit(*_, allocator: std.mem.Allocator) {
        allocator.free(_.key);
        for (v of _.values.items) allocator.free(v);
        _.values.deinit(allocator);
    }
}

pub struct ParsedQuery {
    pub entries: std.ArrayListUnmanaged(ParsedEntry),

    pub static fn init() -> ParsedQuery { return ParsedQuery{ .entries = .empty }; }
    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (i of 0.._.entries.items.len) _.entries.items[i].deinit(allocator);
        _.entries.deinit(allocator);
    }
    pub fn len() -> usize { return _.entries.items.len; }
    pub fn get(key: []const u8) -> ([]const u8)? {
        for (e of _.entries.items) if (std.mem.eql(u8, e.key, key)) return e.first();
        return null;
    }
    pub fn getAll(key: []const u8) -> []const []u8 {
        for (e of _.entries.items) if (std.mem.eql(u8, e.key, key)) return e.values.items;
        return &.{};
    }
    pub fn has(key: []const u8) -> bool { return _.get(key) != null; }

    fn insertOwned(*_, allocator: std.mem.Allocator, key: []u8, value: []u8) -> !void {
        for (*e of _.entries.items) {
            if (std.mem.eql(u8, e.key, key)) {
                allocator.free(key);
                try e.values.append(allocator, value);
                return;
            }
        }
        let vals: std.ArrayListUnmanaged([]u8) = .empty;
        errdefer vals.deinit(allocator);
        try vals.append(allocator, value);
        try _.entries.append(allocator, ParsedEntry{ .key = key, .values = vals });
    }
}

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

    let i: usize = 0;
    while (i <= inputLength) {
        const c: u8 = if (i != inputLength) input[i] else '&';
        if (c == '&') {
            const hasPair = equalityIndex > startingIndex;
            if (!hasPair) equalityIndex = @intCast(i);
            const rawKey = input[@intCast(startingIndex + 1)..@intCast(equalityIndex)];
            if (hasPair || rawKey.len > 0) {
                const keyOwned = try decodePart(allocator, rawKey, keyHasPlus, shouldDecodeKey);
                errdefer allocator.free(keyOwned);
                const valOwned = if (hasPair)
                    try decodePart(allocator, input[@intCast(equalityIndex + 1)..i], valueHasPlus, shouldDecodeValue)
                else
                    try allocator.alloc(u8, 0);
                try result.insertOwned(allocator, keyOwned, valOwned);
            }
            startingIndex = @intCast(i);
            equalityIndex = @intCast(i);
            shouldDecodeKey = false;
            shouldDecodeValue = false;
            keyHasPlus = false;
            valueHasPlus = false;
        } else if (c == '=') {
            if (equalityIndex <= startingIndex) equalityIndex = @intCast(i) else shouldDecodeValue = true;
        } else if (c == '+') {
            if (equalityIndex > startingIndex) valueHasPlus = true else keyHasPlus = true;
        } else if (c == '%') {
            if (equalityIndex > startingIndex) shouldDecodeValue = true else shouldDecodeKey = true;
        }
        i += 1;
    }
    return result;
}

pub enum PrimitiveKind { str, int, float, boolean, nullVal }

pub struct PrimitiveValue {
    pub kind: PrimitiveKind = .nullVal,
    pub strVal: []const u8 = "",
    pub intVal: i64 = 0,
    pub floatVal: f64 = 0.0,
    pub boolVal: bool = false,

    pub static fn fromString(s: []const u8) -> PrimitiveValue { return PrimitiveValue{ .kind = .str, .strVal = s }; }
    pub static fn fromInt(n: i64) -> PrimitiveValue { return PrimitiveValue{ .kind = .int, .intVal = n }; }
    pub static fn fromFloat(f: f64) -> PrimitiveValue { return PrimitiveValue{ .kind = .float, .floatVal = f }; }
    pub static fn fromBool(b: bool) -> PrimitiveValue { return PrimitiveValue{ .kind = .boolean, .boolVal = b }; }
    pub static fn fromNull() -> PrimitiveValue { return PrimitiveValue{ .kind = .nullVal }; }
}

pub struct QueryInputEntry {
    pub key: []const u8,
    pub isArray: bool = false,
    pub primitive: PrimitiveValue = PrimitiveValue{},
    pub array: []const PrimitiveValue = &.{},

    pub static fn single(key: []const u8, val: PrimitiveValue) -> QueryInputEntry {
        return QueryInputEntry{ .key = key, .isArray = false, .primitive = val };
    }
    pub static fn many(key: []const u8, vals: []const PrimitiveValue) -> QueryInputEntry {
        return QueryInputEntry{ .key = key, .isArray = true, .array = vals };
    }
}

pub fn getAsPrimitive(allocator: std.mem.Allocator, value: PrimitiveValue) -> ![]u8 {
    return switch (value.kind) {
        .str => try encodeString(allocator, value.strVal),
        .int => try std.fmt.allocPrint(allocator, "{d}", .{value.intVal}),
        .boolean => try allocator.dupe(u8, if (value.boolVal) "true" else "false"),
        .float => {
            if (!std.math.isFinite(value.floatVal)) return try allocator.alloc(u8, 0);
            const formatted = try std.fmt.allocPrint(allocator, "{d}", .{value.floatVal});
            if (value.floatVal < 1e21) return formatted;
            defer allocator.free(formatted);
            return try encodeString(allocator, formatted);
        },
        .nullVal => try allocator.alloc(u8, 0),
    };
}

pub fn stringify(allocator: std.mem.Allocator, entries: []const QueryInputEntry) -> ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);
    let i: usize = 0;
    for (entry of entries) {
        const encodedKey = try encodeString(allocator, entry.key);
        defer allocator.free(encodedKey);
        if (i > 0) try out.append(allocator, '&');
        if (entry.isArray) {
            let j: usize = 0;
            for (val of entry.array) {
                if (j > 0) try out.append(allocator, '&');
                try out.appendSlice(allocator, encodedKey);
                try out.append(allocator, '=');
                const prim = try getAsPrimitive(allocator, val);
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
