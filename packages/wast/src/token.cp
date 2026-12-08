// Common WAT/WAST tokens, numeric/float/string parsers, Id, Index, MemArg, and V128Const.
// Ported from crates.io/wast@264.0.0 src/token.rs and numeric parsing in src/lexer.rs.

import { Span, WastErr } from "./error.cp";

const std = @import("std");

/// An identifier in a WebAssembly text module, prefixed by `$` in source.
pub struct Id {
    pub name: []const u8,
    pub generation: u32,
    pub span: Span,

    pub static fn init(name: []const u8, span: Span): Id {
        return Id {
            name: name,
            generation: 0,
            span: span,
        };
    }

    pub static fn gensym(span: Span, generation: u32): Id {
        return Id {
            name: "gensym",
            generation: generation,
            span: span,
        };
    }

    pub fn isGensym(): bool {
        return _.generation != 0;
    }

    pub fn eql(other: Id): bool {
        return _.generation == other.generation && std.mem.eql(u8, _.name, other.name);
    }

    pub fn hash(): u64 {
        let h: u64 = 14695981039346656037;
        for (b of _.name) {
            h ^= @as(u64, b);
            h *%= 1099511628211;
        }
        h ^= @as(u64, _.generation);
        h *%= 1099511628211;
        return h;
    }
}

/// Discriminant for `Index` (either numeric u32 or symbolic `$id`).
pub enum IndexKind {
    Num,
    Id,
}

/// A reference to an item in a WebAssembly index space, either by number or `$id`.
pub struct Index {
    pub kind: IndexKind,
    pub num: u32,
    pub id: Id,
    pub span: Span,

    pub static fn fromNum(n: u32, span: Span): Index {
        return Index {
            kind: IndexKind.Num,
            num: n,
            id: Id.init("", span),
            span: span,
        };
    }

    pub static fn fromId(id: Id): Index {
        return Index {
            kind: IndexKind.Id,
            num: 0,
            id: id,
            span: id.span,
        };
    }

    pub fn isNum(): bool {
        return _.kind == IndexKind.Num;
    }

    pub fn isId(): bool {
        return _.kind == IndexKind.Id;
    }

    pub fn unwrapNum(): u32! {
        if (_.kind != IndexKind.Num) return error.InvalidIndex;
        return _.num;
    }

    pub fn resolveTo(*_, n: u32) {
        _.kind = IndexKind.Num;
        _.num = n;
    }
}

/// An `@name "foo"` annotation attached to modules, functions, locals, etc.
pub struct NameAnnotation {
    pub name: []const u8,
    pub span: Span,

    pub static fn init(name: []const u8, span: Span): NameAnnotation {
        return NameAnnotation { name: name, span: span };
    }
}

/// Raw 32-bit IEEE 754 float value (preserving exact NaN bit patterns).
pub struct Float32 {
    pub bits: u32,

    pub static fn fromBits(bits: u32): Float32 {
        return Float32 { bits: bits };
    }

    pub static fn fromF32(v: f32): Float32 {
        return Float32 { bits: @as(u32, @bitCast(v)) };
    }

    pub fn toF32(): f32 {
        return @as(f32, @bitCast(_.bits));
    }

    pub fn isNan(): bool {
        return (_.bits & 0x7F80_0000) == 0x7F80_0000 && (_.bits & 0x007F_FFFF) != 0;
    }

    pub fn isCanonicalNan(): bool {
        return (_.bits & 0x7FFF_FFFF) == 0x7FC0_0000;
    }

    pub fn isArithmeticNan(): bool {
        return (_.bits & 0x7FC0_0000) == 0x7FC0_0000;
    }

    pub fn eqlBits(other: Float32): bool {
        return _.bits == other.bits;
    }
}

/// Raw 64-bit IEEE 754 float value (preserving exact NaN bit patterns).
pub struct Float64 {
    pub bits: u64,

    pub static fn fromBits(bits: u64): Float64 {
        return Float64 { bits: bits };
    }

    pub static fn fromF64(v: f64): Float64 {
        return Float64 { bits: @as(u64, @bitCast(v)) };
    }

    pub fn toF64(): f64 {
        return @as(f64, @bitCast(_.bits));
    }

    pub fn isNan(): bool {
        return (_.bits & 0x7FF0_0000_0000_0000) == 0x7FF0_0000_0000_0000 && (_.bits & 0x000F_FFFF_FFFF_FFFF) != 0;
    }

    pub fn isCanonicalNan(): bool {
        return (_.bits & 0x7FFF_FFFF_FFFF_FFFF) == 0x7FF8_0000_0000_0000;
    }

    pub fn isArithmeticNan(): bool {
        return (_.bits & 0x7FF8_0000_0000_0000) == 0x7FF8_0000_0000_0000;
    }

    pub fn eqlBits(other: Float64): bool {
        return _.bits == other.bits;
    }
}

/// NaN matching pattern used in WAST `assert_return`.
pub enum NanPatternKind {
    CanonicalNan,
    ArithmeticNan,
    Value,
}

/// 32-bit float assertion pattern (exact bits or canonical/arithmetic NaN).
pub struct NanPatternF32 {
    pub kind: NanPatternKind,
    pub val: Float32,

    pub static fn canonical(): NanPatternF32 {
        return NanPatternF32 { kind: NanPatternKind.CanonicalNan, val: Float32.fromBits(0x7FC0_0000) };
    }

    pub static fn arithmetic(): NanPatternF32 {
        return NanPatternF32 { kind: NanPatternKind.ArithmeticNan, val: Float32.fromBits(0x7FC0_0000) };
    }

    pub static fn value(v: Float32): NanPatternF32 {
        return NanPatternF32 { kind: NanPatternKind.Value, val: v };
    }
}

/// 64-bit float assertion pattern (exact bits or canonical/arithmetic NaN).
pub struct NanPatternF64 {
    pub kind: NanPatternKind,
    pub val: Float64,

    pub static fn canonical(): NanPatternF64 {
        return NanPatternF64 { kind: NanPatternKind.CanonicalNan, val: Float64.fromBits(0x7FF8_0000_0000_0000) };
    }

    pub static fn arithmetic(): NanPatternF64 {
        return NanPatternF64 { kind: NanPatternKind.ArithmeticNan, val: Float64.fromBits(0x7FF8_0000_0000_0000) };
    }

    pub static fn value(v: Float64): NanPatternF64 {
        return NanPatternF64 { kind: NanPatternKind.Value, val: v };
    }
}

/// Shape of a 128-bit SIMD constant.
pub enum V128Shape {
    I8x16,
    I16x8,
    I32x4,
    I64x2,
    F32x4,
    F64x2,
}

/// A 128-bit SIMD vector constant stored in little-endian lane order.
pub struct V128Const {
    pub bytes: [16]u8,
    pub shape: V128Shape,

    pub static fn zero(): V128Const {
        return V128Const {
            bytes: [0; 16],
            shape: V128Shape.I8x16,
        };
    }

    pub static fn fromI8x16(lanes: [16]u8): V128Const {
        return V128Const {
            bytes: lanes,
            shape: V128Shape.I8x16,
        };
    }

    pub static fn fromI16x8(lanes: [8]u16): V128Const {
        let out: [16]u8 = [0; 16];
        let i: usize = 0;
        while (i < 8) {
            std.mem.writeInt(u16, out[i * 2 .. i * 2 + 2][0..2], lanes[i], std.builtin.Endian.little);
            i += 1;
        }
        return V128Const { bytes: out, shape: V128Shape.I16x8 };
    }

    pub static fn fromI32x4(lanes: [4]u32): V128Const {
        let out: [16]u8 = [0; 16];
        let i: usize = 0;
        while (i < 4) {
            std.mem.writeInt(u32, out[i * 4 .. i * 4 + 4][0..4], lanes[i], std.builtin.Endian.little);
            i += 1;
        }
        return V128Const { bytes: out, shape: V128Shape.I32x4 };
    }

    pub static fn fromI64x2(lanes: [2]u64): V128Const {
        let out: [16]u8 = [0; 16];
        std.mem.writeInt(u64, out[0..8], lanes[0], std.builtin.Endian.little);
        std.mem.writeInt(u64, out[8..16], lanes[1], std.builtin.Endian.little);
        return V128Const { bytes: out, shape: V128Shape.I64x2 };
    }

    pub static fn fromF32x4(lanes: [4]Float32): V128Const {
        let raw: [4]u32 = [lanes[0].bits, lanes[1].bits, lanes[2].bits, lanes[3].bits];
        let v = V128Const.fromI32x4(raw);
        return V128Const { bytes: v.bytes, shape: V128Shape.F32x4 };
    }

    pub static fn fromF64x2(lanes: [2]Float64): V128Const {
        let raw: [2]u64 = [lanes[0].bits, lanes[1].bits];
        let v = V128Const.fromI64x2(raw);
        return V128Const { bytes: v.bytes, shape: V128Shape.F64x2 };
    }

    pub fn toLeBytes(): [16]u8 {
        return _.bytes;
    }
}

/// Memory ordering for shared-everything threads / atomic instructions.
pub enum Ordering {
    SeqCst,
    AcqRel,
}

/// Memory access immediate (`align=...`, `offset=...`, optional memory index).
pub struct MemArg {
    pub align_val: u64,
    pub offset: u64,
    pub memory: Index,
    pub has_explicit_memory: bool,

    pub static fn default(natural_align: u64, span: Span): MemArg {
        return MemArg {
            align_val: natural_align,
            offset: 0,
            memory: Index.fromNum(0, span),
            has_explicit_memory: false,
        };
    }

    /// Returns log2(align_val) as required by the WebAssembly binary format.
    pub fn alignLog2(): u32 {
        if (_.align_val <= 1) return 0;
        let v = _.align_val;
        let log2: u32 = 0;
        while (v > 1) {
            v >>= 1;
            log2 += 1;
        }
        return log2;
    }
}

/// Token classification produced by the WAT lexer.
pub enum TokenKind {
    LineComment,
    BlockComment,
    Whitespace,
    LParen,
    RParen,
    Keyword,
    Reserved,
    Id,
    String,
    Integer,
    Float,
    Annotation,
}

/// A single lexical token referencing a byte range in the source text.
pub struct Token {
    pub kind: TokenKind,
    pub offset: usize,
    pub len: usize,

    pub static fn init(kind: TokenKind, offset: usize, len: usize): Token {
        return Token {
            kind: kind,
            offset: offset,
            len: len,
        };
    }

    pub fn span(): Span {
        return Span.fromOffset(_.offset);
    }

    pub fn src(input: []const u8): []const u8 {
        return input[_.offset .. _.offset + _.len];
    }

    pub fn isTrivia(): bool {
        return _.kind == TokenKind.Whitespace
            || _.kind == TokenKind.LineComment
            || _.kind == TokenKind.BlockComment;
    }
}

/// Returns true if `c` is a valid WebAssembly `idchar` (per WAT spec).
pub fn isIdChar(c: u8): bool {
    if (c >= '0' && c <= '9') return true;
    if (c >= 'A' && c <= 'Z') return true;
    if (c >= 'a' && c <= 'z') return true;
    return switch (c) {
        '!', '#', '$', '%', '&', '\'', '*', '+', '-', '.', '/', ':', '<', '=', '>', '?', '@', '\\', '^', '_', '`', '|', '~' => true,
        else => false,
    };
}

/// Returns true if `c` is a hex digit and returns its value 0..15.
pub fn hexDigitValue(c: u8): u8? {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return null;
}

/// Parses an unsigned 64-bit integer from a WAT integer token (decimal or `0x` hex, optional `+`, `_` separators).
pub fn parseWatU64(raw: []const u8): u64! {
    if (raw.len == 0) return error.InvalidNumber;
    let i: usize = 0;
    if (raw[0] == '+') {
        i = 1;
    } else if (raw[0] == '-') {
        return error.InvalidNumber;
    }
    if (i >= raw.len) return error.InvalidNumber;

    let base: u64 = 10;
    if (i + 2 <= raw.len && raw[i] == '0' && (raw[i + 1] == 'x' || raw[i + 1] == 'X')) {
        base = 16;
        i += 2;
    }
    if (i >= raw.len) return error.InvalidNumber;

    let acc: u64 = 0;
    let saw_digit: bool = false;
    while (i < raw.len) {
        const c = raw[i];
        i += 1;
        if (c == '_') continue;
        const digit_opt: u8? = if (base == 16) hexDigitValue(c) else if (c >= '0' && c <= '9') (c - '0') else null;
        const digit = digit_opt ?? return error.InvalidNumber;
        saw_digit = true;
        const mul = @mulWithOverflow(acc, base);
        if (mul[1] != 0) return error.Overflow;
        const add = @addWithOverflow(mul[0], @as(u64, digit));
        if (add[1] != 0) return error.Overflow;
        acc = add[0];
    }
    if (!saw_digit) return error.InvalidNumber;
    return acc;
}

/// Parses a signed 64-bit integer from a WAT integer token.
/// Also accepts unsigned 64-bit values that fit in `u64` when `allow_unsigned_wrap` is true (per WAT spec for i64.const).
pub fn parseWatI64(raw: []const u8, allow_unsigned_wrap: bool): i64! {
    if (raw.len == 0) return error.InvalidNumber;
    let negative: bool = false;
    let i: usize = 0;
    if (raw[0] == '-') {
        negative = true;
        i = 1;
    } else if (raw[0] == '+') {
        i = 1;
    }
    const mag = try parseWatU64(raw[i..]);
    if (negative) {
        const max_neg: u64 = 0x8000_0000_0000_0000;
        if (mag > max_neg) return error.Overflow;
        if (mag == max_neg) return -9223372036854775808;
        return -@as(i64, @intCast(mag));
    }
    if (mag <= 0x7FFF_FFFF_FFFF_FFFF) {
        return @as(i64, @intCast(mag));
    }
    if (allow_unsigned_wrap) {
        return @as(i64, @bitCast(mag));
    }
    return error.Overflow;
}

/// Parses an unsigned 32-bit integer from a WAT integer token.
pub fn parseWatU32(raw: []const u8): u32! {
    const v = try parseWatU64(raw);
    if (v > 0xFFFF_FFFF) return error.Overflow;
    return @as(u32, @intCast(v));
}

/// Parses a signed 32-bit integer from a WAT integer token (accepting u32 bit patterns for `i32.const` when `allow_unsigned_wrap` is true).
pub fn parseWatI32(raw: []const u8, allow_unsigned_wrap: bool): i32! {
    if (raw.len == 0) return error.InvalidNumber;
    let negative: bool = false;
    let i: usize = 0;
    if (raw[0] == '-') {
        negative = true;
        i = 1;
    } else if (raw[0] == '+') {
        i = 1;
    }
    const mag = try parseWatU64(raw[i..]);
    if (negative) {
        const max_neg: u64 = 0x8000_0000;
        if (mag > max_neg) return error.Overflow;
        if (mag == max_neg) return -2147483648;
        return -@as(i32, @intCast(mag));
    }
    if (mag <= 0x7FFF_FFFF) {
        return @as(i32, @intCast(mag));
    }
    if (allow_unsigned_wrap && mag <= 0xFFFF_FFFF) {
        return @as(i32, @bitCast(@as(u32, @intCast(mag))));
    }
    return error.Overflow;
}

/// Parses an 8-bit integer (signed or unsigned bit pattern) for SIMD `i8x16`.
pub fn parseWatI8(raw: []const u8): u8! {
    const v = try parseWatI32(raw, true);
    if (v < -128 || v > 255) return error.Overflow;
    return @as(u8, @truncate(@as(u32, @bitCast(v))));
}

/// Parses a 16-bit integer (signed or unsigned bit pattern) for SIMD `i16x8`.
pub fn parseWatI16(raw: []const u8): u16! {
    const v = try parseWatI32(raw, true);
    if (v < -32768 || v > 65535) return error.Overflow;
    return @as(u16, @truncate(@as(u32, @bitCast(v))));
}

/// Parses a WAT 64-bit float token (supports `inf`, `nan`, `nan:0x...`, decimal floats, hex floats `0x1.fp+3`, and `_` separators).
pub fn parseWatF64(raw: []const u8): Float64! {
    if (raw.len == 0) return error.InvalidNumber;
    let negative: bool = false;
    let s = raw;
    if (s[0] == '-') {
        negative = true;
        s = s[1..];
    } else if (s[0] == '+') {
        s = s[1..];
    }
    if (s.len == 0) return error.InvalidNumber;

    const sign_bit: u64 = if (negative) 0x8000_0000_0000_0000 else 0;

    if (std.mem.eql(u8, s, "inf")) {
        return Float64.fromBits(sign_bit | 0x7FF0_0000_0000_0000);
    }
    if (std.mem.eql(u8, s, "nan")) {
        return Float64.fromBits(sign_bit | 0x7FF8_0000_0000_0000);
    }
    if (std.mem.startsWith(u8, s, "nan:0x")) {
        const payload = try parseWatU64(s[4..]);
        if (payload == 0 || payload >= 0x0010_0000_0000_0000) return error.InvalidNumber;
        return Float64.fromBits(sign_bit | 0x7FF0_0000_0000_0000 | payload);
    }

    // Strip underscores into stack buffer for std.fmt.parseFloat
    let clean_buf: [256]u8 = undefined;
    let clean_len: usize = 0;
    if (negative) {
        clean_buf[0] = '-';
        clean_len = 1;
    }
    for (c of s) {
        if (c == '_') continue;
        if (clean_len >= clean_buf.len) return error.InvalidNumber;
        clean_buf[clean_len] = c;
        clean_len += 1;
    }
    const clean = clean_buf[0..clean_len];
    const parsed = std.fmt.parseFloat(f64, clean) catch return error.InvalidNumber;
    if (std.math.isInf(parsed)) return error.Overflow;
    let bits: u64 = @as(u64, @bitCast(parsed));
    if (negative) {
        bits |= 0x8000_0000_0000_0000;
    }
    return Float64.fromBits(bits);
}

/// Parses a WAT 32-bit float token (supports `inf`, `nan`, `nan:0x...`, decimal floats, hex floats, and `_` separators).
pub fn parseWatF32(raw: []const u8): Float32! {
    if (raw.len == 0) return error.InvalidNumber;
    let negative: bool = false;
    let s = raw;
    if (s[0] == '-') {
        negative = true;
        s = s[1..];
    } else if (s[0] == '+') {
        s = s[1..];
    }
    if (s.len == 0) return error.InvalidNumber;

    const sign_bit: u32 = if (negative) 0x8000_0000 else 0;

    if (std.mem.eql(u8, s, "inf")) {
        return Float32.fromBits(sign_bit | 0x7F80_0000);
    }
    if (std.mem.eql(u8, s, "nan")) {
        return Float32.fromBits(sign_bit | 0x7FC0_0000);
    }
    if (std.mem.startsWith(u8, s, "nan:0x")) {
        const payload = try parseWatU64(s[4..]);
        if (payload == 0 || payload >= 0x0080_0000) return error.InvalidNumber;
        return Float32.fromBits(sign_bit | 0x7F80_0000 | @as(u32, @intCast(payload)));
    }

    let clean_buf: [256]u8 = undefined;
    let clean_len: usize = 0;
    if (negative) {
        clean_buf[0] = '-';
        clean_len = 1;
    }
    for (c of s) {
        if (c == '_') continue;
        if (clean_len >= clean_buf.len) return error.InvalidNumber;
        clean_buf[clean_len] = c;
        clean_len += 1;
    }
    const clean = clean_buf[0..clean_len];
    const parsed = std.fmt.parseFloat(f32, clean) catch return error.InvalidNumber;
    if (std.math.isInf(parsed)) return error.Overflow;
    let bits: u32 = @as(u32, @bitCast(parsed));
    if (negative) {
        bits |= 0x8000_0000;
    }
    return Float32.fromBits(bits);
}

/// Unescapes a WAT string literal (with surrounding quotes) into raw bytes.
/// Supports `\t`, `\n`, `\r`, `\"`, `\'`, `\\`, `\xx` byte escapes, and `\u{...}` UTF-8 scalar escapes.
pub fn unescapeWatString(alloc: std.mem.Allocator, quoted: []const u8): []u8! {
    if (quoted.len < 2 || quoted[0] != '"' || quoted[quoted.len - 1] != '"') {
        return error.InvalidString;
    }
    const inner = quoted[1 .. quoted.len - 1];
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(alloc);

    let i: usize = 0;
    while (i < inner.len) {
        const c = inner[i];
        i += 1;
        if (c != '\\') {
            try out.append(alloc, c);
            continue;
        }
        if (i >= inner.len) return error.InvalidEscape;
        const esc = inner[i];
        i += 1;
        switch (esc) {
            't' => try out.append(alloc, '\t'),
            'n' => try out.append(alloc, '\n'),
            'r' => try out.append(alloc, '\r'),
            '"' => try out.append(alloc, '"'),
            '\'' => try out.append(alloc, '\''),
            '\\' => try out.append(alloc, '\\'),
            'u' => {
                if (i >= inner.len || inner[i] != '{') return error.InvalidUnicode;
                i += 1;
                let val: u32 = 0;
                let digits: usize = 0;
                while (i < inner.len && inner[i] != '}') {
                    const ch = inner[i];
                    i += 1;
                    if (ch == '_') continue;
                    const hd = hexDigitValue(ch) ?? return error.InvalidUnicode;
                    digits += 1;
                    if (digits > 8) return error.InvalidUnicode;
                    val = (val << 4) | @as(u32, hd);
                }
                if (i >= inner.len || inner[i] != '}' || digits == 0) return error.InvalidUnicode;
                i += 1;
                if (val > 0x10FFFF || (val >= 0xD800 && val <= 0xDFFF)) {
                    return error.InvalidUnicode;
                }
                let utf8_buf: [4]u8 = undefined;
                const cp: u21 = @as(u21, @intCast(val));
                const n = std.unicode.utf8Encode(cp, &utf8_buf) catch return error.InvalidUnicode;
                try out.appendSlice(alloc, utf8_buf[0..n]);
            },
            else => {
                // Must be two hex digits `\xx`
                const hi = hexDigitValue(esc) ?? return error.InvalidEscape;
                if (i >= inner.len) return error.InvalidEscape;
                const lo = hexDigitValue(inner[i]) ?? return error.InvalidEscape;
                i += 1;
                try out.append(alloc, (hi << 4) | lo);
            },
        }
    }
    return out.toOwnedSlice(alloc);
}

/// Validates that a byte slice is valid UTF-8 (required for WAT names/strings in UTF-8 positions).
pub fn isValidUtf8(bytes: []const u8): bool {
    return std.unicode.utf8ValidateSlice(bytes);
}
