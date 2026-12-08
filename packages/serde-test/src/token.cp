// Token definitions and formatting utilities for serde-test.
// Mirrors crates.io/serde_test src/token.rs.

const std = @import("std");

pub struct UnitStructPayload {
    pub name: string;
}

pub struct UnitVariantPayload {
    pub name: string;
    pub variant: string;
}

pub struct NewtypeStructPayload {
    pub name: string;
}

pub struct NewtypeVariantPayload {
    pub name: string;
    pub variant: string;
}

pub struct SeqPayload {
    pub len: usize?;
}

pub struct TuplePayload {
    pub len: usize;
}

pub struct TupleStructPayload {
    pub name: string;
    pub len: usize;
}

pub struct TupleVariantPayload {
    pub name: string;
    pub variant: string;
    pub len: usize;
}

pub struct MapPayload {
    pub len: usize?;
}

pub struct StructPayload {
    pub name: string;
    pub len: usize;
}

pub struct StructVariantPayload {
    pub name: string;
    pub variant: string;
    pub len: usize;
}

pub struct EnumPayload {
    pub name: string;
}

pub enum TokenTag {
    Bool,
    I8,
    I16,
    I32,
    I64,
    U8,
    U16,
    U32,
    U64,
    F32,
    F64,
    Char,
    Str,
    BorrowedStr,
    String,
    Bytes,
    BorrowedBytes,
    ByteBuf,
    None,
    Some,
    Unit,
    UnitStruct,
    UnitVariant,
    NewtypeStruct,
    NewtypeVariant,
    Seq,
    SeqEnd,
    Tuple,
    TupleEnd,
    TupleStruct,
    TupleStructEnd,
    TupleVariant,
    TupleVariantEnd,
    Map,
    MapEnd,
    Struct,
    StructEnd,
    StructVariant,
    StructVariantEnd,
    Enum,
}

/// A serialized or deserialized Serde token representing a single Serializer/Deserializer call.
pub union(TokenTag) Token {
    Bool: bool,
    I8: i8,
    I16: i16,
    I32: i32,
    I64: i64,
    U8: u8,
    U16: u16,
    U32: u32,
    U64: u64,
    F32: f32,
    F64: f64,
    Char: u21,
    Str: string,
    BorrowedStr: string,
    String: string,
    Bytes: []const u8,
    BorrowedBytes: []const u8,
    ByteBuf: []const u8,
    None,
    Some,
    Unit,
    UnitStruct: UnitStructPayload,
    UnitVariant: UnitVariantPayload,
    NewtypeStruct: NewtypeStructPayload,
    NewtypeVariant: NewtypeVariantPayload,
    Seq: SeqPayload,
    SeqEnd,
    Tuple: TuplePayload,
    TupleEnd,
    TupleStruct: TupleStructPayload,
    TupleStructEnd,
    TupleVariant: TupleVariantPayload,
    TupleVariantEnd,
    Map: MapPayload,
    MapEnd,
    Struct: StructPayload,
    StructEnd,
    StructVariant: StructVariantPayload,
    StructVariantEnd,
    Enum: EnumPayload,

    pub static fn tokBool(v: bool): Token {
        return Token{ .Bool = v };
    }

    pub static fn tokI8(v: i8): Token {
        return Token{ .I8 = v };
    }

    pub static fn tokI16(v: i16): Token {
        return Token{ .I16 = v };
    }

    pub static fn tokI32(v: i32): Token {
        return Token{ .I32 = v };
    }

    pub static fn tokI64(v: i64): Token {
        return Token{ .I64 = v };
    }

    pub static fn tokU8(v: u8): Token {
        return Token{ .U8 = v };
    }

    pub static fn tokU16(v: u16): Token {
        return Token{ .U16 = v };
    }

    pub static fn tokU32(v: u32): Token {
        return Token{ .U32 = v };
    }

    pub static fn tokU64(v: u64): Token {
        return Token{ .U64 = v };
    }

    pub static fn tokF32(v: f32): Token {
        return Token{ .F32 = v };
    }

    pub static fn tokF64(v: f64): Token {
        return Token{ .F64 = v };
    }

    pub static fn tokChar(v: u21): Token {
        return Token{ .Char = v };
    }

    pub static fn tokStr(v: string): Token {
        return Token{ .Str = v };
    }

    pub static fn tokBorrowedStr(v: string): Token {
        return Token{ .BorrowedStr = v };
    }

    pub static fn tokString(v: string): Token {
        return Token{ .String = v };
    }

    pub static fn tokBytes(v: []const u8): Token {
        return Token{ .Bytes = v };
    }

    pub static fn tokBorrowedBytes(v: []const u8): Token {
        return Token{ .BorrowedBytes = v };
    }

    pub static fn tokByteBuf(v: []const u8): Token {
        return Token{ .ByteBuf = v };
    }

    pub static fn tokNone(): Token {
        return .None;
    }

    pub static fn tokSome(): Token {
        return .Some;
    }

    pub static fn tokUnit(): Token {
        return .Unit;
    }

    pub static fn tokUnitStruct(name: string): Token {
        return Token{ .UnitStruct = UnitStructPayload{ .name = name } };
    }

    pub static fn tokUnitVariant(name: string, variant: string): Token {
        return Token{ .UnitVariant = UnitVariantPayload{ .name = name, .variant = variant } };
    }

    pub static fn tokNewtypeStruct(name: string): Token {
        return Token{ .NewtypeStruct = NewtypeStructPayload{ .name = name } };
    }

    pub static fn tokNewtypeVariant(name: string, variant: string): Token {
        return Token{ .NewtypeVariant = NewtypeVariantPayload{ .name = name, .variant = variant } };
    }

    pub static fn tokSeq(len: usize?): Token {
        return Token{ .Seq = SeqPayload{ .len = len } };
    }

    pub static fn tokSeqEnd(): Token {
        return .SeqEnd;
    }

    pub static fn tokTuple(len: usize): Token {
        return Token{ .Tuple = TuplePayload{ .len = len } };
    }

    pub static fn tokTupleEnd(): Token {
        return .TupleEnd;
    }

    pub static fn tokTupleStruct(name: string, len: usize): Token {
        return Token{ .TupleStruct = TupleStructPayload{ .name = name, .len = len } };
    }

    pub static fn tokTupleStructEnd(): Token {
        return .TupleStructEnd;
    }

    pub static fn tokTupleVariant(name: string, variant: string, len: usize): Token {
        return Token{ .TupleVariant = TupleVariantPayload{ .name = name, .variant = variant, .len = len } };
    }

    pub static fn tokTupleVariantEnd(): Token {
        return .TupleVariantEnd;
    }

    pub static fn tokMap(len: usize?): Token {
        return Token{ .Map = MapPayload{ .len = len } };
    }

    pub static fn tokMapEnd(): Token {
        return .MapEnd;
    }

    pub static fn tokStruct(name: string, len: usize): Token {
        return Token{ .Struct = StructPayload{ .name = name, .len = len } };
    }

    pub static fn tokStructEnd(): Token {
        return .StructEnd;
    }

    pub static fn tokStructVariant(name: string, variant: string, len: usize): Token {
        return Token{ .StructVariant = StructVariantPayload{ .name = name, .variant = variant, .len = len } };
    }

    pub static fn tokStructVariantEnd(): Token {
        return .StructVariantEnd;
    }

    pub static fn tokEnum(name: string): Token {
        return Token{ .Enum = EnumPayload{ .name = name } };
    }

    pub fn tag(): TokenTag {
        return std.meta.activeTag(_);
    }

    pub fn isPrimitive(): bool {
        return switch (_) {
            .Bool, .I8, .I16, .I32, .I64, .U8, .U16, .U32, .U64,
            .F32, .F64, .Char, .Str, .BorrowedStr, .String,
            .Bytes, .BorrowedBytes, .ByteBuf, .None, .Unit,
            .UnitStruct, .UnitVariant => true,
            else => false,
        };
    }

    pub fn isContainerStart(): bool {
        return switch (_) {
            .Seq, .Tuple, .TupleStruct, .TupleVariant, .Map, .Struct, .StructVariant => true,
            else => false,
        };
    }

    pub fn isContainerEnd(): bool {
        return switch (_) {
            .SeqEnd, .TupleEnd, .TupleStructEnd, .TupleVariantEnd, .MapEnd, .StructEnd, .StructVariantEnd => true,
            else => false,
        };
    }

    pub fn matchingEnd(): Token? {
        return switch (_) {
            .Seq => .SeqEnd,
            .Tuple => .TupleEnd,
            .TupleStruct => .TupleStructEnd,
            .TupleVariant => .TupleVariantEnd,
            .Map => .MapEnd,
            .Struct => .StructEnd,
            .StructVariant => .StructVariantEnd,
            else => null,
        };
    }

    pub fn kindName(): string {
        return tokenKindName(std.meta.activeTag(_));
    }

    pub fn eql(other: Token): bool {
        return tokenEql(_, other);
    }
}

pub fn tokenKindName(tag: TokenTag): string {
    return switch (tag) {
        .Bool => "Bool",
        .I8 => "I8",
        .I16 => "I16",
        .I32 => "I32",
        .I64 => "I64",
        .U8 => "U8",
        .U16 => "U16",
        .U32 => "U32",
        .U64 => "U64",
        .F32 => "F32",
        .F64 => "F64",
        .Char => "Char",
        .Str => "Str",
        .BorrowedStr => "BorrowedStr",
        .String => "String",
        .Bytes => "Bytes",
        .BorrowedBytes => "BorrowedBytes",
        .ByteBuf => "ByteBuf",
        .None => "None",
        .Some => "Some",
        .Unit => "Unit",
        .UnitStruct => "UnitStruct",
        .UnitVariant => "UnitVariant",
        .NewtypeStruct => "NewtypeStruct",
        .NewtypeVariant => "NewtypeVariant",
        .Seq => "Seq",
        .SeqEnd => "SeqEnd",
        .Tuple => "Tuple",
        .TupleEnd => "TupleEnd",
        .TupleStruct => "TupleStruct",
        .TupleStructEnd => "TupleStructEnd",
        .TupleVariant => "TupleVariant",
        .TupleVariantEnd => "TupleVariantEnd",
        .Map => "Map",
        .MapEnd => "MapEnd",
        .Struct => "Struct",
        .StructEnd => "StructEnd",
        .StructVariant => "StructVariant",
        .StructVariantEnd => "StructVariantEnd",
        .Enum => "Enum",
    };
}

fn optUsizeEql(a: usize?, b: usize?): bool {
    if (va := a) {
        if (vb := b) {
            return va == vb;
        }
        return false;
    }
    return b == null;
}

/// Deep equality comparison between two Tokens, matching serde_test's PartialEq semantics.
pub fn tokenEql(a: Token, b: Token): bool {
    if (std.meta.activeTag(a) != std.meta.activeTag(b)) {
        return false;
    }
    return switch (std.meta.activeTag(a)) {
        .Bool => a.Bool == b.Bool,
        .I8 => a.I8 == b.I8,
        .I16 => a.I16 == b.I16,
        .I32 => a.I32 == b.I32,
        .I64 => a.I64 == b.I64,
        .U8 => a.U8 == b.U8,
        .U16 => a.U16 == b.U16,
        .U32 => a.U32 == b.U32,
        .U64 => a.U64 == b.U64,
        .F32 => a.F32 == b.F32 or (std.math.isNan(a.F32) and std.math.isNan(b.F32)),
        .F64 => a.F64 == b.F64 or (std.math.isNan(a.F64) and std.math.isNan(b.F64)),
        .Char => a.Char == b.Char,
        .Str => std.mem.eql(u8, a.Str, b.Str),
        .BorrowedStr => std.mem.eql(u8, a.BorrowedStr, b.BorrowedStr),
        .String => std.mem.eql(u8, a.String, b.String),
        .Bytes => std.mem.eql(u8, a.Bytes, b.Bytes),
        .BorrowedBytes => std.mem.eql(u8, a.BorrowedBytes, b.BorrowedBytes),
        .ByteBuf => std.mem.eql(u8, a.ByteBuf, b.ByteBuf),
        .None, .Some, .Unit, .SeqEnd, .TupleEnd, .TupleStructEnd,
        .TupleVariantEnd, .MapEnd, .StructEnd, .StructVariantEnd => true,
        .UnitStruct => std.mem.eql(u8, a.UnitStruct.name, b.UnitStruct.name),
        .UnitVariant => std.mem.eql(u8, a.UnitVariant.name, b.UnitVariant.name) and std.mem.eql(u8, a.UnitVariant.variant, b.UnitVariant.variant),
        .NewtypeStruct => std.mem.eql(u8, a.NewtypeStruct.name, b.NewtypeStruct.name),
        .NewtypeVariant => std.mem.eql(u8, a.NewtypeVariant.name, b.NewtypeVariant.name) and std.mem.eql(u8, a.NewtypeVariant.variant, b.NewtypeVariant.variant),
        .Seq => optUsizeEql(a.Seq.len, b.Seq.len),
        .Tuple => a.Tuple.len == b.Tuple.len,
        .TupleStruct => std.mem.eql(u8, a.TupleStruct.name, b.TupleStruct.name) and a.TupleStruct.len == b.TupleStruct.len,
        .TupleVariant => std.mem.eql(u8, a.TupleVariant.name, b.TupleVariant.name) and std.mem.eql(u8, a.TupleVariant.variant, b.TupleVariant.variant) and a.TupleVariant.len == b.TupleVariant.len,
        .Map => optUsizeEql(a.Map.len, b.Map.len),
        .Struct => std.mem.eql(u8, a.Struct.name, b.Struct.name) and a.Struct.len == b.Struct.len,
        .StructVariant => std.mem.eql(u8, a.StructVariant.name, b.StructVariant.name) and std.mem.eql(u8, a.StructVariant.variant, b.StructVariant.variant) and a.StructVariant.len == b.StructVariant.len,
        .Enum => std.mem.eql(u8, a.Enum.name, b.Enum.name),
    };
}

/// Checks if two token slices are element-wise equal.
pub fn tokensEql(a: []const Token, b: []const Token): bool {
    if (a.len != b.len) {
        return false;
    }
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        if (!tokenEql(a[i], b[i])) {
            return false;
        }
    }
    return true;
}

/// Formats a single Token into a caller-provided buffer (matching Rust Debug/Display).
pub fn formatToken(tok: Token, buf: []u8): string {
    return switch (std.meta.activeTag(tok)) {
        .Bool => std.fmt.bufPrint(buf, "Bool({s})", .{if (tok.Bool) "true" else "false"}) catch "Bool(?)",
        .I8 => std.fmt.bufPrint(buf, "I8({d})", .{tok.I8}) catch "I8(?)",
        .I16 => std.fmt.bufPrint(buf, "I16({d})", .{tok.I16}) catch "I16(?)",
        .I32 => std.fmt.bufPrint(buf, "I32({d})", .{tok.I32}) catch "I32(?)",
        .I64 => std.fmt.bufPrint(buf, "I64({d})", .{tok.I64}) catch "I64(?)",
        .U8 => std.fmt.bufPrint(buf, "U8({d})", .{tok.U8}) catch "U8(?)",
        .U16 => std.fmt.bufPrint(buf, "U16({d})", .{tok.U16}) catch "U16(?)",
        .U32 => std.fmt.bufPrint(buf, "U32({d})", .{tok.U32}) catch "U32(?)",
        .U64 => std.fmt.bufPrint(buf, "U64({d})", .{tok.U64}) catch "U64(?)",
        .F32 => std.fmt.bufPrint(buf, "F32({d})", .{tok.F32}) catch "F32(?)",
        .F64 => std.fmt.bufPrint(buf, "F64({d})", .{tok.F64}) catch "F64(?)",
        .Char => std.fmt.bufPrint(buf, "Char(U+{X:0>4})", .{@as(u32, tok.Char)}) catch "Char(?)",
        .Str => std.fmt.bufPrint(buf, "Str(\"{s}\")", .{tok.Str}) catch "Str(?)",
        .BorrowedStr => std.fmt.bufPrint(buf, "BorrowedStr(\"{s}\")", .{tok.BorrowedStr}) catch "BorrowedStr(?)",
        .String => std.fmt.bufPrint(buf, "String(\"{s}\")", .{tok.String}) catch "String(?)",
        .Bytes => std.fmt.bufPrint(buf, "Bytes(len={d})", .{tok.Bytes.len}) catch "Bytes(?)",
        .BorrowedBytes => std.fmt.bufPrint(buf, "BorrowedBytes(len={d})", .{tok.BorrowedBytes.len}) catch "BorrowedBytes(?)",
        .ByteBuf => std.fmt.bufPrint(buf, "ByteBuf(len={d})", .{tok.ByteBuf.len}) catch "ByteBuf(?)",
        .None => std.fmt.bufPrint(buf, "None", .{}) catch "None",
        .Some => std.fmt.bufPrint(buf, "Some", .{}) catch "Some",
        .Unit => std.fmt.bufPrint(buf, "Unit", .{}) catch "Unit",
        .UnitStruct => std.fmt.bufPrint(buf, "UnitStruct {{ name: \"{s}\" }}", .{tok.UnitStruct.name}) catch "UnitStruct",
        .UnitVariant => std.fmt.bufPrint(buf, "UnitVariant {{ name: \"{s}\", variant: \"{s}\" }}", .{ tok.UnitVariant.name, tok.UnitVariant.variant }) catch "UnitVariant",
        .NewtypeStruct => std.fmt.bufPrint(buf, "NewtypeStruct {{ name: \"{s}\" }}", .{tok.NewtypeStruct.name}) catch "NewtypeStruct",
        .NewtypeVariant => std.fmt.bufPrint(buf, "NewtypeVariant {{ name: \"{s}\", variant: \"{s}\" }}", .{ tok.NewtypeVariant.name, tok.NewtypeVariant.variant }) catch "NewtypeVariant",
        .Seq => if (l := tok.Seq.len)
            (std.fmt.bufPrint(buf, "Seq {{ len: Some({d}) }}", .{l}) catch "Seq")
        else
            (std.fmt.bufPrint(buf, "Seq {{ len: None }}", .{}) catch "Seq"),
        .SeqEnd => std.fmt.bufPrint(buf, "SeqEnd", .{}) catch "SeqEnd",
        .Tuple => std.fmt.bufPrint(buf, "Tuple {{ len: {d} }}", .{tok.Tuple.len}) catch "Tuple",
        .TupleEnd => std.fmt.bufPrint(buf, "TupleEnd", .{}) catch "TupleEnd",
        .TupleStruct => std.fmt.bufPrint(buf, "TupleStruct {{ name: \"{s}\", len: {d} }}", .{ tok.TupleStruct.name, tok.TupleStruct.len }) catch "TupleStruct",
        .TupleStructEnd => std.fmt.bufPrint(buf, "TupleStructEnd", .{}) catch "TupleStructEnd",
        .TupleVariant => std.fmt.bufPrint(buf, "TupleVariant {{ name: \"{s}\", variant: \"{s}\", len: {d} }}", .{ tok.TupleVariant.name, tok.TupleVariant.variant, tok.TupleVariant.len }) catch "TupleVariant",
        .TupleVariantEnd => std.fmt.bufPrint(buf, "TupleVariantEnd", .{}) catch "TupleVariantEnd",
        .Map => if (l := tok.Map.len)
            (std.fmt.bufPrint(buf, "Map {{ len: Some({d}) }}", .{l}) catch "Map")
        else
            (std.fmt.bufPrint(buf, "Map {{ len: None }}", .{}) catch "Map"),
        .MapEnd => std.fmt.bufPrint(buf, "MapEnd", .{}) catch "MapEnd",
        .Struct => std.fmt.bufPrint(buf, "Struct {{ name: \"{s}\", len: {d} }}", .{ tok.Struct.name, tok.Struct.len }) catch "Struct",
        .StructEnd => std.fmt.bufPrint(buf, "StructEnd", .{}) catch "StructEnd",
        .StructVariant => std.fmt.bufPrint(buf, "StructVariant {{ name: \"{s}\", variant: \"{s}\", len: {d} }}", .{ tok.StructVariant.name, tok.StructVariant.variant, tok.StructVariant.len }) catch "StructVariant",
        .StructVariantEnd => std.fmt.bufPrint(buf, "StructVariantEnd", .{}) catch "StructVariantEnd",
        .Enum => std.fmt.bufPrint(buf, "Enum {{ name: \"{s}\" }}", .{tok.Enum.name}) catch "Enum",
    };
}

/// Formats a token slice into an allocated string.
pub fn formatTokensAlloc(allocator: std.mem.Allocator, tokens: []const Token): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);
    try out.append(allocator, '[');
    let tmp: [256]u8 = undefined;
    let i: usize = 0;
    while (i < tokens.len) : (i += 1) {
        if (i > 0) {
            try out.appendSlice(allocator, ", ");
        }
        const s = formatToken(tokens[i], &tmp);
        try out.appendSlice(allocator, s);
    }
    try out.append(allocator, ']');
    return out.toOwnedSlice(allocator);
}

/// Convenience builder for constructing token sequences dynamically.
pub struct TokenBuilder {
    allocator: std.mem.Allocator;
    items: std.ArrayListUnmanaged(Token);

    pub static fn init(allocator: std.mem.Allocator): TokenBuilder {
        return TokenBuilder{
            .allocator = allocator,
            .items = std.ArrayListUnmanaged(Token).empty,
        };
    }

    pub fn deinit(*_) {
        _.items.deinit(_.allocator);
    }

    pub fn push(*_, tok: Token): !void {
        try _.items.append(_.allocator, tok);
    }

    pub fn pushBool(*_, v: bool): !void {
        try _.push(Token.tokBool(v));
    }

    pub fn pushI8(*_, v: i8): !void {
        try _.push(Token.tokI8(v));
    }

    pub fn pushI16(*_, v: i16): !void {
        try _.push(Token.tokI16(v));
    }

    pub fn pushI32(*_, v: i32): !void {
        try _.push(Token.tokI32(v));
    }

    pub fn pushI64(*_, v: i64): !void {
        try _.push(Token.tokI64(v));
    }

    pub fn pushU8(*_, v: u8): !void {
        try _.push(Token.tokU8(v));
    }

    pub fn pushU16(*_, v: u16): !void {
        try _.push(Token.tokU16(v));
    }

    pub fn pushU32(*_, v: u32): !void {
        try _.push(Token.tokU32(v));
    }

    pub fn pushU64(*_, v: u64): !void {
        try _.push(Token.tokU64(v));
    }

    pub fn pushF32(*_, v: f32): !void {
        try _.push(Token.tokF32(v));
    }

    pub fn pushF64(*_, v: f64): !void {
        try _.push(Token.tokF64(v));
    }

    pub fn pushChar(*_, v: u21): !void {
        try _.push(Token.tokChar(v));
    }

    pub fn pushStr(*_, v: string): !void {
        try _.push(Token.tokStr(v));
    }

    pub fn pushBorrowedStr(*_, v: string): !void {
        try _.push(Token.tokBorrowedStr(v));
    }

    pub fn pushString(*_, v: string): !void {
        try _.push(Token.tokString(v));
    }

    pub fn pushBytes(*_, v: []const u8): !void {
        try _.push(Token.tokBytes(v));
    }

    pub fn pushNone(*_): !void {
        try _.push(.None);
    }

    pub fn pushSome(*_): !void {
        try _.push(.Some);
    }

    pub fn pushUnit(*_): !void {
        try _.push(.Unit);
    }

    pub fn pushSeq(*_, seqLen: usize?): !void {
        try _.push(Token.tokSeq(seqLen));
    }

    pub fn pushSeqEnd(*_): !void {
        try _.push(.SeqEnd);
    }

    pub fn pushMap(*_, mapLen: usize?): !void {
        try _.push(Token.tokMap(mapLen));
    }

    pub fn pushMapEnd(*_): !void {
        try _.push(.MapEnd);
    }

    pub fn pushStruct(*_, name: string, fieldLen: usize): !void {
        try _.push(Token.tokStruct(name, fieldLen));
    }

    pub fn pushStructEnd(*_): !void {
        try _.push(.StructEnd);
    }

    pub fn slice(): []const Token {
        return _.items.items;
    }

    pub fn len(): usize {
        return _.items.items.len;
    }

    pub fn clear(*_) {
        _.items.clearRetainingCapacity();
    }
}
