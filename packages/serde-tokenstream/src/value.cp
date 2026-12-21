// serde_tokenstream::value — Value AST, OrderedMap (ordered_map.rs), and literal decoders
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { SerdeTokenStreamError } from "./error.cp";
import { Literal, LiteralKind, TokenStream } from "./token.cp";

/// Key-value pair stored in `OrderedMap` or `Value.map`.
pub struct MapEntry {
    pub key: []u8,
    pub value: Value,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.key); }
        _.value.deinit(allocator);
    }
}

/// Ordered key-value map preserving insertion order (`serde_tokenstream::OrderedMap`).
pub struct OrderedMap {
    pub entries: std.ArrayList(MapEntry),
    pub allow_duplicates: bool = false,

    pub static fn init(): OrderedMap {
        return .{ .entries = .empty, .allow_duplicates = false };
    }

    pub static fn initAllowDuplicates(): OrderedMap {
        return .{ .entries = .empty, .allow_duplicates = true };
    }

    pub fn insert(*_, allocator: std.mem.Allocator, key: []const u8, value: Value): !void {
        if (!_.allow_duplicates and _.containsKey(key)) {
            return SerdeTokenStreamError.DuplicateKey;
        }
        const k = try unsafe { allocator.dupe(u8, key) };
        errdefer { unsafe { allocator.free(k); } }
        try _.entries.append(allocator, .{ .key = k, .value = value });
    }

    pub fn containsKey(key: []const u8): bool {
        for (e of _.entries.items) {
            if (std.mem.eql(u8, e.key, key)) return true;
        }
        return false;
    }

    pub fn get(*_, key: []const u8): (*const Value)? {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.entries.items[i].key, key)) {
                return &_.entries.items[i].value;
            }
        }
        return null;
    }

    pub fn getMut(*_, key: []const u8): (*Value)? {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.entries.items[i].key, key)) {
                return &_.entries.items[i].value;
            }
        }
        return null;
    }

    pub fn len(): usize {
        return _.entries.items.len;
    }

    pub fn isEmpty(): bool {
        return _.entries.items.len == 0;
    }

    pub fn keys(allocator: std.mem.Allocator): ![][]const u8 {
        let out = try unsafe { allocator.alloc([]const u8, _.entries.items.len) };
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            out[i] = _.entries.items[i].key;
        }
        return out;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            _.entries.items[i].deinit(allocator);
        }
        _.entries.deinit(allocator);
    }
}

/// Deserialized dynamic value produced by `TokenDe` (`fromTokenStream`).
pub const Value = union(enum) {
    unit: void,
    bool_val: bool,
    int_val: i64,
    uint_val: u64,
    float_val: f64,
    char_val: u21,
    string_val: []u8,
    bytes_val: []u8,
    seq: std.ArrayList(Value),
    map: OrderedMap,
    tokens: TokenStream,

    pub fn asBool(): bool? {
        return switch (_) {
            .bool_val => |b| b,
            else => null,
        };
    }

    pub fn asInt(): i64? {
        return switch (_) {
            .int_val => |v| v,
            .uint_val => |u| if (u <= @as(u64, std.math.maxInt(i64))) @intCast(u) else null,
            else => null,
        };
    }

    pub fn asUint(): u64? {
        return switch (_) {
            .uint_val => |u| u,
            .int_val => |v| if (v >= 0) @intCast(v) else null,
            else => null,
        };
    }

    pub fn asFloat(): f64? {
        return switch (_) {
            .float_val => |f| f,
            .int_val => |v| @floatFromInt(v),
            .uint_val => |u| @floatFromInt(u),
            else => null,
        };
    }

    pub fn asStr(): ([]const u8)? {
        return switch (_) {
            .string_val => |s| s,
            else => null,
        };
    }

    pub fn asBytes(): ([]const u8)? {
        return switch (_) {
            .bytes_val => |b| b,
            else => null,
        };
    }

    pub fn isUnit(): bool {
        return switch (_) {
            .unit => true,
            else => false,
        };
    }

    pub fn mapGet(*_, key: []const u8): (*const Value)? {
        return switch (_.*) {
            .map => |*m| m.get(key),
            else => null,
        };
    }

    pub fn seqLen(): usize? {
        return switch (_) {
            .seq => |s| s.items.len,
            else => null,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        switch (_.*) {
            .string_val => |s| unsafe { allocator.free(s) },
            .bytes_val => |b| unsafe { allocator.free(b) },
            .seq => |*s| {
                let i: usize = 0;
                while (i < s.items.len) : (i += 1) s.items[i].deinit(allocator);
                s.deinit(allocator);
            },
            .map => |*m| m.deinit(allocator),
            .tokens => |*ts| ts.deinit(allocator),
            else => {},
        }
    }
};

/// Strip numeric type suffix (`i8`..`i128`, `u8`..`u128`, `isize`, `usize`, `f32`, `f64`) and underscores.
pub fn stripNumericSuffixAndUnderscores(allocator: std.mem.Allocator, raw: []const u8): ![]u8 {
    let end = raw.len;
    const suffixes: [14][]const u8 = .{
        "isize", "usize", "i128", "u128", "i64", "u64", "i32", "u32", "i16", "u16", "i8", "u8", "f64", "f32",
    };
    for (suf of suffixes) {
        if (std.mem.endsWith(u8, raw, suf) and raw.len > suf.len) {
            const prev = raw[raw.len - suf.len - 1];
            // Avoid stripping hex digits like 'f' in 0xff unless suffix is explicitly separated
            if (!(std.mem.startsWith(u8, raw, "0x") or std.mem.startsWith(u8, raw, "0X")) or prev == '_') {
                end = raw.len - suf.len;
                break;
            }
        }
    }
    let out = OwnedBytes.init(allocator);
    for (c of raw[0..end]) {
        if (c != '_') try out.appendByte(c);
    }
    return try out.toOwnedSlice();
}

/// Decode a Rust integer literal (`123`, `0xff`, `0b1010`, `0o755`, `1_000i64`) with optional leading minus.
pub fn decodeIntLiteral(allocator: std.mem.Allocator, raw: []const u8, negative: bool): !i64 {
    const clean = try stripNumericSuffixAndUnderscores(allocator, raw);
    defer { unsafe { allocator.free(clean); } }
    if (clean.len == 0) return SerdeTokenStreamError.InvalidInteger;

    let base: u8 = 10;
    let digits: []const u8 = clean;
    if (std.mem.startsWith(u8, clean, "0x") or std.mem.startsWith(u8, clean, "0X")) {
        base = 16;
        digits = clean[2..];
    } else if (std.mem.startsWith(u8, clean, "0b") or std.mem.startsWith(u8, clean, "0B")) {
        base = 2;
        digits = clean[2..];
    } else if (std.mem.startsWith(u8, clean, "0o") or std.mem.startsWith(u8, clean, "0O")) {
        base = 8;
        digits = clean[2..];
    }
    if (digits.len == 0) return SerdeTokenStreamError.InvalidInteger;

    const mag = std.fmt.parseInt(u64, digits, base) catch return SerdeTokenStreamError.InvalidInteger;
    if (negative) {
        if (mag == @as(u64, std.math.maxInt(i64)) + 1) return std.math.minInt(i64);
        if (mag > @as(u64, std.math.maxInt(i64))) return SerdeTokenStreamError.InvalidInteger;
        return -@as(i64, @intCast(mag));
    }
    if (mag > @as(u64, std.math.maxInt(i64))) return SerdeTokenStreamError.InvalidInteger;
    return @intCast(mag);
}

/// Decode a Rust floating-point literal (`3.14`, `1e-5`, `2.5_f64`) with optional leading minus.
pub fn decodeFloatLiteral(allocator: std.mem.Allocator, raw: []const u8, negative: bool): !f64 {
    const clean = try stripNumericSuffixAndUnderscores(allocator, raw);
    defer { unsafe { allocator.free(clean); } }
    const val = std.fmt.parseFloat(f64, clean) catch return SerdeTokenStreamError.InvalidFloat;
    return if (negative) -val else val;
}

/// Decode a Rust quoted string (`"..."`) or raw string (`r#"..."#`) literal into an owned UTF-8 buffer.
pub fn decodeStringLiteral(allocator: std.mem.Allocator, lit: Literal): ![]u8 {
    if (lit.kind == .RawStr) {
        const first_q = std.mem.indexOfScalar(u8, lit.raw, '"') orelse return SerdeTokenStreamError.InvalidLiteral;
        const last_q = std.mem.lastIndexOfScalar(u8, lit.raw, '"') orelse return SerdeTokenStreamError.InvalidLiteral;
        if (last_q <= first_q) return SerdeTokenStreamError.InvalidLiteral;
        return try unsafe { allocator.dupe(u8, lit.raw[first_q + 1 .. last_q]) };
    }
    if (lit.kind != .Str and lit.kind != .ByteStr) return SerdeTokenStreamError.InvalidLiteral;
    const start_q: usize = if (lit.kind == .ByteStr) 2 else 1;
    if (lit.raw.len < start_q + 1 or lit.raw[lit.raw.len - 1] != '"') {
        return SerdeTokenStreamError.InvalidLiteral;
    }
    const inner = lit.raw[start_q .. lit.raw.len - 1];
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);

    let i: usize = 0;
    while (i < inner.len) {
        if (inner[i] == '\\' and i + 1 < inner.len) {
            i += 1;
            const esc = inner[i];
            switch (esc) {
                'n' => try out.append(allocator, '\n'),
                'r' => try out.append(allocator, '\r'),
                't' => try out.append(allocator, '\t'),
                '\\' => try out.append(allocator, '\\'),
                '"' => try out.append(allocator, '"'),
                '\'' => try out.append(allocator, '\''),
                '0' => try out.append(allocator, 0),
                'x' => {
                    if (i + 2 >= inner.len) return SerdeTokenStreamError.InvalidEscapeSequence;
                    const byte_val = std.fmt.parseInt(u8, inner[i + 1 .. i + 3], 16) catch return SerdeTokenStreamError.InvalidEscapeSequence;
                    try out.append(allocator, byte_val);
                    i += 2;
                },
                else => return SerdeTokenStreamError.InvalidEscapeSequence,
            }
            i += 1;
        } else {
            try out.append(allocator, inner[i]);
            i += 1;
        }
    }
    return try out.toOwnedSlice(allocator);
}

/// Decode a Rust char literal (`'a'`, `'\n'`, `b'z'`).
pub fn decodeCharLiteral(lit: Literal): !u21 {
    if (lit.kind != .Char and lit.kind != .ByteChar) return SerdeTokenStreamError.InvalidChar;
    const start_q: usize = if (lit.kind == .ByteChar) 2 else 1;
    if (lit.raw.len < start_q + 2 or lit.raw[lit.raw.len - 1] != '\'') {
        return SerdeTokenStreamError.InvalidChar;
    }
    const inner = lit.raw[start_q .. lit.raw.len - 1];
    if (inner.len == 1) return @as(u21, inner[0]);
    if (inner.len == 2 and inner[0] == '\\') {
        return switch (inner[1]) {
            'n' => '\n',
            'r' => '\r',
            't' => '\t',
            '\\' => '\\',
            '\'' => '\'',
            '"' => '"',
            '0' => 0,
            else => SerdeTokenStreamError.InvalidChar,
        };
    }
    return SerdeTokenStreamError.InvalidChar;
}
