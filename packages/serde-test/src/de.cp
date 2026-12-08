// Token-driven Deserializer with SeqAccess, MapAccess, EnumAccess, and VariantAccess.
// Mirrors crates.io/serde_test src/de.rs.

const std = @import("std");
import { Token, tokenEql } from "./token.cp";
import { SerdeTestError, SerdeError } from "./error.cp";

pub enum EnumFormat {
    Seq,
    Map,
    Any,
}

pub enum VariantKind {
    Unit,
    Newtype,
    Tuple,
    Struct,
}

pub struct EnumHeader {
    pub variant: string;
    pub format: EnumFormat;
    pub expectedLen: usize?;
    pub endToken: Token?;
}

/// A Deserializer that replays a slice of Tokens for testing Deserialize implementations.
pub struct Deserializer {
    tokens: []const Token;
    pos: usize;
    humanReadable: bool;
    pub lastError: SerdeTestError;

    pub static fn init(tokens: []const Token): Deserializer {
        return Deserializer{
            .tokens = tokens,
            .pos = 0,
            .humanReadable = true,
            .lastError = SerdeTestError.ok(),
        };
    }

    pub static fn initWithMode(tokens: []const Token, humanReadable: bool): Deserializer {
        return Deserializer{
            .tokens = tokens,
            .pos = 0,
            .humanReadable = humanReadable,
            .lastError = SerdeTestError.ok(),
        };
    }

    pub fn isHumanReadable(): bool {
        return _.humanReadable;
    }

    pub fn setHumanReadable(*_, readable: bool) {
        _.humanReadable = readable;
    }

    pub fn peekTokenOpt(): Token? {
        if (_.pos >= _.tokens.len) {
            return null;
        }
        return _.tokens[_.pos];
    }

    pub fn peekToken(*_): !Token {
        if (tok := _.peekTokenOpt()) {
            return tok;
        }
        _.lastError = SerdeTestError.endOfTokens();
        return error.EndOfTokens;
    }

    pub fn nextTokenOpt(*_): Token? {
        if (_.pos >= _.tokens.len) {
            return null;
        }
        const tok = _.tokens[_.pos];
        _.pos += 1;
        return tok;
    }

    pub fn nextToken(*_): !Token {
        if (tok := _.nextTokenOpt()) {
            return tok;
        }
        _.lastError = SerdeTestError.endOfTokens();
        return error.EndOfTokens;
    }

    pub fn remaining(): usize {
        if (_.pos >= _.tokens.len) {
            return 0;
        }
        return _.tokens.len - _.pos;
    }

    pub fn consumed(): usize {
        return _.pos;
    }

    pub fn isFinished(): bool {
        return _.pos >= _.tokens.len;
    }

    pub fn assertNextToken(*_, expected: Token): !void {
        if (tok := _.nextTokenOpt()) {
            if (tokenEql(tok, expected)) {
                return;
            }
            _.lastError = SerdeTestError.deExpectedDifferent(tok, expected);
            return error.TokenMismatch;
        }
        _.lastError = SerdeTestError.deEndOfTokensWanting(expected);
        return error.EndOfTokens;
    }

    pub fn failUnexpected(*_, tok: Token): SerdeError {
        _.lastError = SerdeTestError.unexpectedToken(tok);
        return error.UnexpectedToken;
    }

    pub fn failCustom(*_, msg: string): SerdeError {
        _.lastError = SerdeTestError.custom(msg);
        return error.Custom;
    }

    pub fn deserializeBool(*_): !bool {
        const tok = try _.nextToken();
        return switch (std.meta.activeTag(tok)) {
            .Bool => tok.Bool,
            else => _.failUnexpected(tok),
        };
    }

    pub fn deserializeI8(*_): !i8 {
        const tok = try _.nextToken();
        return switch (std.meta.activeTag(tok)) {
            .I8 => tok.I8,
            .I16 => std.math.cast(i8, tok.I16) orelse _.failUnexpected(tok),
            .I32 => std.math.cast(i8, tok.I32) orelse _.failUnexpected(tok),
            .I64 => std.math.cast(i8, tok.I64) orelse _.failUnexpected(tok),
            .U8 => std.math.cast(i8, tok.U8) orelse _.failUnexpected(tok),
            .U16 => std.math.cast(i8, tok.U16) orelse _.failUnexpected(tok),
            .U32 => std.math.cast(i8, tok.U32) orelse _.failUnexpected(tok),
            .U64 => std.math.cast(i8, tok.U64) orelse _.failUnexpected(tok),
            else => _.failUnexpected(tok),
        };
    }

    pub fn deserializeI16(*_): !i16 {
        const tok = try _.nextToken();
        return switch (std.meta.activeTag(tok)) {
            .I8 => @as(i16, tok.I8),
            .I16 => tok.I16,
            .I32 => std.math.cast(i16, tok.I32) orelse _.failUnexpected(tok),
            .I64 => std.math.cast(i16, tok.I64) orelse _.failUnexpected(tok),
            .U8 => @as(i16, tok.U8),
            .U16 => std.math.cast(i16, tok.U16) orelse _.failUnexpected(tok),
            .U32 => std.math.cast(i16, tok.U32) orelse _.failUnexpected(tok),
            .U64 => std.math.cast(i16, tok.U64) orelse _.failUnexpected(tok),
            else => _.failUnexpected(tok),
        };
    }

    pub fn deserializeI32(*_): !i32 {
        const tok = try _.nextToken();
        return switch (std.meta.activeTag(tok)) {
            .I8 => @as(i32, tok.I8),
            .I16 => @as(i32, tok.I16),
            .I32 => tok.I32,
            .I64 => std.math.cast(i32, tok.I64) orelse _.failUnexpected(tok),
            .U8 => @as(i32, tok.U8),
            .U16 => @as(i32, tok.U16),
            .U32 => std.math.cast(i32, tok.U32) orelse _.failUnexpected(tok),
            .U64 => std.math.cast(i32, tok.U64) orelse _.failUnexpected(tok),
            else => _.failUnexpected(tok),
        };
    }

    pub fn deserializeI64(*_): !i64 {
        const tok = try _.nextToken();
        return switch (std.meta.activeTag(tok)) {
            .I8 => @as(i64, tok.I8),
            .I16 => @as(i64, tok.I16),
            .I32 => @as(i64, tok.I32),
            .I64 => tok.I64,
            .U8 => @as(i64, tok.U8),
            .U16 => @as(i64, tok.U16),
            .U32 => @as(i64, tok.U32),
            .U64 => std.math.cast(i64, tok.U64) orelse _.failUnexpected(tok),
            else => _.failUnexpected(tok),
        };
    }

    pub fn deserializeU8(*_): !u8 {
        const tok = try _.nextToken();
        return switch (std.meta.activeTag(tok)) {
            .U8 => tok.U8,
            .U16 => std.math.cast(u8, tok.U16) orelse _.failUnexpected(tok),
            .U32 => std.math.cast(u8, tok.U32) orelse _.failUnexpected(tok),
            .U64 => std.math.cast(u8, tok.U64) orelse _.failUnexpected(tok),
            .I8 => std.math.cast(u8, tok.I8) orelse _.failUnexpected(tok),
            .I16 => std.math.cast(u8, tok.I16) orelse _.failUnexpected(tok),
            .I32 => std.math.cast(u8, tok.I32) orelse _.failUnexpected(tok),
            .I64 => std.math.cast(u8, tok.I64) orelse _.failUnexpected(tok),
            else => _.failUnexpected(tok),
        };
    }

    pub fn deserializeU16(*_): !u16 {
        const tok = try _.nextToken();
        return switch (std.meta.activeTag(tok)) {
            .U8 => @as(u16, tok.U8),
            .U16 => tok.U16,
            .U32 => std.math.cast(u16, tok.U32) orelse _.failUnexpected(tok),
            .U64 => std.math.cast(u16, tok.U64) orelse _.failUnexpected(tok),
            .I8 => std.math.cast(u16, tok.I8) orelse _.failUnexpected(tok),
            .I16 => std.math.cast(u16, tok.I16) orelse _.failUnexpected(tok),
            .I32 => std.math.cast(u16, tok.I32) orelse _.failUnexpected(tok),
            .I64 => std.math.cast(u16, tok.I64) orelse _.failUnexpected(tok),
            else => _.failUnexpected(tok),
        };
    }

    pub fn deserializeU32(*_): !u32 {
        const tok = try _.nextToken();
        return switch (std.meta.activeTag(tok)) {
            .U8 => @as(u32, tok.U8),
            .U16 => @as(u32, tok.U16),
            .U32 => tok.U32,
            .U64 => std.math.cast(u32, tok.U64) orelse _.failUnexpected(tok),
            .I8 => std.math.cast(u32, tok.I8) orelse _.failUnexpected(tok),
            .I16 => std.math.cast(u32, tok.I16) orelse _.failUnexpected(tok),
            .I32 => std.math.cast(u32, tok.I32) orelse _.failUnexpected(tok),
            .I64 => std.math.cast(u32, tok.I64) orelse _.failUnexpected(tok),
            else => _.failUnexpected(tok),
        };
    }

    pub fn deserializeU64(*_): !u64 {
        const tok = try _.nextToken();
        return switch (std.meta.activeTag(tok)) {
            .U8 => @as(u64, tok.U8),
            .U16 => @as(u64, tok.U16),
            .U32 => @as(u64, tok.U32),
            .U64 => tok.U64,
            .I8 => std.math.cast(u64, tok.I8) orelse _.failUnexpected(tok),
            .I16 => std.math.cast(u64, tok.I16) orelse _.failUnexpected(tok),
            .I32 => std.math.cast(u64, tok.I32) orelse _.failUnexpected(tok),
            .I64 => std.math.cast(u64, tok.I64) orelse _.failUnexpected(tok),
            else => _.failUnexpected(tok),
        };
    }

    pub fn deserializeF32(*_): !f32 {
        const tok = try _.nextToken();
        return switch (std.meta.activeTag(tok)) {
            .F32 => tok.F32,
            .F64 => @as(f32, tok.F64),
            .I8 => @as(f32, @floatFromInt(tok.I8)),
            .I16 => @as(f32, @floatFromInt(tok.I16)),
            .I32 => @as(f32, @floatFromInt(tok.I32)),
            .I64 => @as(f32, @floatFromInt(tok.I64)),
            .U8 => @as(f32, @floatFromInt(tok.U8)),
            .U16 => @as(f32, @floatFromInt(tok.U16)),
            .U32 => @as(f32, @floatFromInt(tok.U32)),
            .U64 => @as(f32, @floatFromInt(tok.U64)),
            else => _.failUnexpected(tok),
        };
    }

    pub fn deserializeF64(*_): !f64 {
        const tok = try _.nextToken();
        return switch (std.meta.activeTag(tok)) {
            .F64 => tok.F64,
            .F32 => @as(f64, tok.F32),
            .I8 => @as(f64, @floatFromInt(tok.I8)),
            .I16 => @as(f64, @floatFromInt(tok.I16)),
            .I32 => @as(f64, @floatFromInt(tok.I32)),
            .I64 => @as(f64, @floatFromInt(tok.I64)),
            .U8 => @as(f64, @floatFromInt(tok.U8)),
            .U16 => @as(f64, @floatFromInt(tok.U16)),
            .U32 => @as(f64, @floatFromInt(tok.U32)),
            .U64 => @as(f64, @floatFromInt(tok.U64)),
            else => _.failUnexpected(tok),
        };
    }

    pub fn deserializeChar(*_): !u21 {
        const tok = try _.nextToken();
        return switch (std.meta.activeTag(tok)) {
            .Char => tok.Char,
            .Str => decodeSingleChar(tok.Str) orelse _.failUnexpected(tok),
            .BorrowedStr => decodeSingleChar(tok.BorrowedStr) orelse _.failUnexpected(tok),
            .String => decodeSingleChar(tok.String) orelse _.failUnexpected(tok),
            else => _.failUnexpected(tok),
        };
    }

    pub fn deserializeStr(*_): !string {
        const tok = try _.nextToken();
        return switch (std.meta.activeTag(tok)) {
            .Str => tok.Str,
            .BorrowedStr => tok.BorrowedStr,
            .String => tok.String,
            else => _.failUnexpected(tok),
        };
    }

    pub fn deserializeBytes(*_): ![]const u8 {
        const tok = try _.nextToken();
        return switch (std.meta.activeTag(tok)) {
            .Bytes => tok.Bytes,
            .BorrowedBytes => tok.BorrowedBytes,
            .ByteBuf => tok.ByteBuf,
            .Str => tok.Str,
            .BorrowedStr => tok.BorrowedStr,
            .String => tok.String,
            else => _.failUnexpected(tok),
        };
    }

    pub fn deserializeOptionHeader(*_): !bool {
        const tok = try _.peekToken();
        return switch (std.meta.activeTag(tok)) {
            .None => {
                * = _.nextTokenOpt();
                return false;
            },
            .Some => {
                * = _.nextTokenOpt();
                return true;
            },
            .Unit => {
                * = _.nextTokenOpt();
                return false;
            },
            else => true,
        };
    }

    pub fn deserializeUnit(*_): !void {
        const tok = try _.nextToken();
        return switch (std.meta.activeTag(tok)) {
            .Unit => {},
            .UnitStruct => {},
            else => _.failUnexpected(tok),
        };
    }

    pub fn deserializeUnitStruct(*_, name: string): !void {
        const tok = try _.peekToken();
        return switch (std.meta.activeTag(tok)) {
            .UnitStruct => {
                if (std.mem.eql(u8, tok.UnitStruct.name, name)) {
                    * = _.nextTokenOpt();
                    return;
                }
                return _.failUnexpected(tok);
            },
            .Unit => {
                * = _.nextTokenOpt();
                return;
            },
            else => _.failUnexpected(tok),
        };
    }

    pub fn deserializeNewtypeStructHeader(*_, name: string): !void {
        const tok = try _.peekToken();
        switch (std.meta.activeTag(tok)) {
            .NewtypeStruct => {
                if (std.mem.eql(u8, tok.NewtypeStruct.name, name)) {
                    * = _.nextTokenOpt();
                    return;
                }
                return _.failUnexpected(tok);
            },
            else => {
                // serde_test allows transparent deserialization if not wrapped in NewtypeStruct
                return;
            },
        }
    }

    pub fn deserializeSeq(*_): !SeqAccess {
        const tok = try _.nextToken();
        return switch (std.meta.activeTag(tok)) {
            .Seq => SeqAccess{ .de = _, .len = tok.Seq.len, .endToken = .SeqEnd },
            .Tuple => SeqAccess{ .de = _, .len = tok.Tuple.len, .endToken = .TupleEnd },
            .TupleStruct => SeqAccess{ .de = _, .len = tok.TupleStruct.len, .endToken = .TupleStructEnd },
            else => _.failUnexpected(tok),
        };
    }

    pub fn deserializeTuple(*_, expectedLen: usize): !SeqAccess {
        * = expectedLen;
        const tok = try _.nextToken();
        return switch (std.meta.activeTag(tok)) {
            .Tuple => SeqAccess{ .de = _, .len = tok.Tuple.len, .endToken = .TupleEnd },
            .Seq => SeqAccess{ .de = _, .len = tok.Seq.len, .endToken = .SeqEnd },
            else => _.failUnexpected(tok),
        };
    }

    pub fn deserializeTupleStruct(*_, name: string, expectedLen: usize): !SeqAccess {
        * = expectedLen;
        const tok = try _.nextToken();
        return switch (std.meta.activeTag(tok)) {
            .TupleStruct => {
                if (!std.mem.eql(u8, tok.TupleStruct.name, name)) {
                    return _.failUnexpected(tok);
                }
                return SeqAccess{ .de = _, .len = tok.TupleStruct.len, .endToken = .TupleStructEnd };
            },
            .Tuple => SeqAccess{ .de = _, .len = tok.Tuple.len, .endToken = .TupleEnd },
            .Seq => SeqAccess{ .de = _, .len = tok.Seq.len, .endToken = .SeqEnd },
            else => _.failUnexpected(tok),
        };
    }

    pub fn deserializeMap(*_): !MapAccess {
        const tok = try _.nextToken();
        return switch (std.meta.activeTag(tok)) {
            .Map => MapAccess{ .de = _, .len = tok.Map.len, .endToken = .MapEnd },
            .Struct => MapAccess{ .de = _, .len = tok.Struct.len, .endToken = .StructEnd },
            else => _.failUnexpected(tok),
        };
    }

    pub fn deserializeStruct(*_, name: string): !MapAccess {
        const tok = try _.nextToken();
        return switch (std.meta.activeTag(tok)) {
            .Struct => {
                if (!std.mem.eql(u8, tok.Struct.name, name)) {
                    return _.failUnexpected(tok);
                }
                return MapAccess{ .de = _, .len = tok.Struct.len, .endToken = .StructEnd };
            },
            .Map => MapAccess{ .de = _, .len = tok.Map.len, .endToken = .MapEnd },
            else => _.failUnexpected(tok),
        };
    }

    pub fn deserializeEnum(*_, name: string): !EnumAccess {
        const tok = try _.peekToken();
        return switch (std.meta.activeTag(tok)) {
            .Enum => {
                if (!std.mem.eql(u8, tok.Enum.name, name)) {
                    return _.failUnexpected(tok);
                }
                * = _.nextTokenOpt();
                const variant = try _.deserializeStr();
                return EnumAccess{
                    .de = _,
                    .variant = variant,
                    .kind = .Unit,
                    .isGenericEnum = true,
                    .expectedLen = null,
                    .endToken = null,
                };
            },
            .UnitVariant => {
                if (!std.mem.eql(u8, tok.UnitVariant.name, name)) {
                    return _.failUnexpected(tok);
                }
                * = _.nextTokenOpt();
                return EnumAccess{
                    .de = _,
                    .variant = tok.UnitVariant.variant,
                    .kind = .Unit,
                    .isGenericEnum = false,
                    .expectedLen = 0,
                    .endToken = null,
                };
            },
            .NewtypeVariant => {
                if (!std.mem.eql(u8, tok.NewtypeVariant.name, name)) {
                    return _.failUnexpected(tok);
                }
                * = _.nextTokenOpt();
                return EnumAccess{
                    .de = _,
                    .variant = tok.NewtypeVariant.variant,
                    .kind = .Newtype,
                    .isGenericEnum = false,
                    .expectedLen = 1,
                    .endToken = null,
                };
            },
            .TupleVariant => {
                if (!std.mem.eql(u8, tok.TupleVariant.name, name)) {
                    return _.failUnexpected(tok);
                }
                * = _.nextTokenOpt();
                return EnumAccess{
                    .de = _,
                    .variant = tok.TupleVariant.variant,
                    .kind = .Tuple,
                    .isGenericEnum = false,
                    .expectedLen = tok.TupleVariant.len,
                    .endToken = .TupleVariantEnd,
                };
            },
            .StructVariant => {
                if (!std.mem.eql(u8, tok.StructVariant.name, name)) {
                    return _.failUnexpected(tok);
                }
                * = _.nextTokenOpt();
                return EnumAccess{
                    .de = _,
                    .variant = tok.StructVariant.variant,
                    .kind = .Struct,
                    .isGenericEnum = false,
                    .expectedLen = tok.StructVariant.len,
                    .endToken = .StructVariantEnd,
                };
            },
            .Str => {
                * = _.nextTokenOpt();
                return EnumAccess{
                    .de = _,
                    .variant = tok.Str,
                    .kind = .Unit,
                    .isGenericEnum = false,
                    .expectedLen = 0,
                    .endToken = null,
                };
            },
            .BorrowedStr => {
                * = _.nextTokenOpt();
                return EnumAccess{
                    .de = _,
                    .variant = tok.BorrowedStr,
                    .kind = .Unit,
                    .isGenericEnum = false,
                    .expectedLen = 0,
                    .endToken = null,
                };
            },
            .String => {
                * = _.nextTokenOpt();
                return EnumAccess{
                    .de = _,
                    .variant = tok.String,
                    .kind = .Unit,
                    .isGenericEnum = false,
                    .expectedLen = 0,
                    .endToken = null,
                };
            },
            else => _.failUnexpected(tok),
        };
    }

    pub fn deserializeIdentifier(*_): !string {
        return _.deserializeStr();
    }

    /// Skips a single complete value (including nested containers, options, newtypes, and enums).
    pub fn skipValue(*_): !void {
        const tok = try _.nextToken();
        switch (std.meta.activeTag(tok)) {
            .Bool, .I8, .I16, .I32, .I64, .U8, .U16, .U32, .U64,
            .F32, .F64, .Char, .Str, .BorrowedStr, .String,
            .Bytes, .BorrowedBytes, .ByteBuf, .None, .Unit,
            .UnitStruct, .UnitVariant => {
                return;
            },
            .Some, .NewtypeStruct, .NewtypeVariant => {
                return _.skipValue();
            },
            .Enum => {
                // Variant name + payload
                try _.skipValue();
                if (_.peekTokenOpt() != null) {
                    try _.skipValue();
                }
                return;
            },
            .Seq => {
                while (true) {
                    const next = try _.peekToken();
                    if (next == .SeqEnd) {
                        * = _.nextTokenOpt();
                        return;
                    }
                    try _.skipValue();
                }
            },
            .Tuple => {
                while (true) {
                    const next = try _.peekToken();
                    if (next == .TupleEnd) {
                        * = _.nextTokenOpt();
                        return;
                    }
                    try _.skipValue();
                }
            },
            .TupleStruct => {
                while (true) {
                    const next = try _.peekToken();
                    if (next == .TupleStructEnd) {
                        * = _.nextTokenOpt();
                        return;
                    }
                    try _.skipValue();
                }
            },
            .TupleVariant => {
                while (true) {
                    const next = try _.peekToken();
                    if (next == .TupleVariantEnd) {
                        * = _.nextTokenOpt();
                        return;
                    }
                    try _.skipValue();
                }
            },
            .Map => {
                while (true) {
                    const next = try _.peekToken();
                    if (next == .MapEnd) {
                        * = _.nextTokenOpt();
                        return;
                    }
                    try _.skipValue();
                    try _.skipValue();
                }
            },
            .Struct => {
                while (true) {
                    const next = try _.peekToken();
                    if (next == .StructEnd) {
                        * = _.nextTokenOpt();
                        return;
                    }
                    try _.skipValue();
                    try _.skipValue();
                }
            },
            .StructVariant => {
                while (true) {
                    const next = try _.peekToken();
                    if (next == .StructVariantEnd) {
                        * = _.nextTokenOpt();
                        return;
                    }
                    try _.skipValue();
                    try _.skipValue();
                }
            },
            else => {
                return _.failUnexpected(tok);
            },
        }
    }
}

pub struct SeqAccess {
    pub de: *Deserializer;
    pub len: usize?;
    pub endToken: Token;

    pub fn sizeHint(): usize? {
        return _.len;
    }

    pub fn hasNext(*_): !bool {
        const tok = try _.de.peekToken();
        if (tokenEql(tok, _.endToken)) {
            return false;
        }
        return true;
    }

    pub fn finish(*_): !void {
        return _.de.assertNextToken(_.endToken);
    }
}

pub struct MapAccess {
    pub de: *Deserializer;
    pub len: usize?;
    pub endToken: Token;

    pub fn sizeHint(): usize? {
        return _.len;
    }

    pub fn hasNext(*_): !bool {
        const tok = try _.de.peekToken();
        if (tokenEql(tok, _.endToken)) {
            return false;
        }
        return true;
    }

    pub fn nextKeyStr(*_): !string? {
        if (!(try _.hasNext())) {
            return null;
        }
        return try _.de.deserializeStr();
    }

    pub fn finish(*_): !void {
        return _.de.assertNextToken(_.endToken);
    }
}

pub struct EnumAccess {
    pub de: *Deserializer;
    pub variant: string;
    pub kind: VariantKind;
    pub isGenericEnum: bool;
    pub expectedLen: usize?;
    pub endToken: Token?;

    pub fn unitVariant(*_): !void {
        if (_.isGenericEnum) {
            return _.de.deserializeUnit();
        }
        if (_.kind != .Unit) {
            _.de.lastError = SerdeTestError.custom("expected unit variant");
            return error.UnexpectedToken;
        }
    }

    pub fn newtypeVariant(*_): !*Deserializer {
        if (_.isGenericEnum or _.kind == .Newtype) {
            return _.de;
        }
        _.de.lastError = SerdeTestError.custom("expected newtype variant");
        return error.UnexpectedToken;
    }

    pub fn tupleVariant(*_): !SeqAccess {
        if (_.isGenericEnum) {
            return _.de.deserializeSeq();
        }
        if (_.kind != .Tuple) {
            _.de.lastError = SerdeTestError.custom("expected tuple variant");
            return error.UnexpectedToken;
        }
        return SeqAccess{
            .de = _.de,
            .len = _.expectedLen,
            .endToken = _.endToken orelse .TupleVariantEnd,
        };
    }

    pub fn structVariant(*_): !MapAccess {
        if (_.isGenericEnum) {
            return _.de.deserializeMap();
        }
        if (_.kind != .Struct) {
            _.de.lastError = SerdeTestError.custom("expected struct variant");
            return error.UnexpectedToken;
        }
        return MapAccess{
            .de = _.de,
            .len = _.expectedLen,
            .endToken = _.endToken orelse .StructVariantEnd,
        };
    }
}

fn decodeSingleChar(s: string): u21? {
    if (s.len == 0) {
        return null;
    }
    const cpLen = std.unicode.utf8ByteSequenceLength(s[0]) catch return null;
    if (cpLen != s.len) {
        return null;
    }
    return std.unicode.utf8Decode(s) catch null;
}
