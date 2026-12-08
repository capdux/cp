// Token-verifying Serializer and TokenRecorder for serde-test.
// Mirrors crates.io/serde_test src/ser.rs.

const std = @import("std");
import { Token, tokenEql, formatToken } from "./token.cp";
import { SerdeTestError, SerdeError } from "./error.cp";

/// A Serializer that verifies every serialization call matches an expected token slice.
pub struct Serializer {
    tokens: []const Token;
    pos: usize;
    humanReadable: bool;
    pub lastError: SerdeTestError;

    pub static fn init(tokens: []const Token): Serializer {
        return Serializer{
            .tokens = tokens,
            .pos = 0,
            .humanReadable = true,
            .lastError = SerdeTestError.ok(),
        };
    }

    pub static fn initWithMode(tokens: []const Token, humanReadable: bool): Serializer {
        return Serializer{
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

    pub fn nextToken(*_): Token? {
        if (_.pos >= _.tokens.len) {
            return null;
        }
        const tok = _.tokens[_.pos];
        _.pos += 1;
        return tok;
    }

    pub fn peekToken(): Token? {
        if (_.pos >= _.tokens.len) {
            return null;
        }
        return _.tokens[_.pos];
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

    fn expectToken(*_, actual: Token): !void {
        if (expected := _.nextToken()) {
            if (tokenEql(expected, actual)) {
                return;
            }
            let tmp: [256]u8 = undefined;
            const actStr = formatToken(actual, &tmp);
            _.lastError = SerdeTestError.expectedDifferent(expected, actStr);
            return error.TokenMismatch;
        }
        let tmp: [256]u8 = undefined;
        const actStr = formatToken(actual, &tmp);
        _.lastError = SerdeTestError.expectedEndButSerialized(actStr);
        return error.EndOfTokens;
    }

    fn expectStrToken(*_, actual: string): !void {
        if (expected := _.nextToken()) {
            const matched = switch (std.meta.activeTag(expected)) {
                .Str => std.mem.eql(u8, expected.Str, actual),
                .BorrowedStr => std.mem.eql(u8, expected.BorrowedStr, actual),
                .String => std.mem.eql(u8, expected.String, actual),
                else => false,
            };
            if (matched) {
                return;
            }
            let tmp: [256]u8 = undefined;
            const actStr = formatToken(Token.tokStr(actual), &tmp);
            _.lastError = SerdeTestError.expectedDifferent(expected, actStr);
            return error.TokenMismatch;
        }
        let tmp: [256]u8 = undefined;
        const actStr = formatToken(Token.tokStr(actual), &tmp);
        _.lastError = SerdeTestError.expectedEndButSerialized(actStr);
        return error.EndOfTokens;
    }

    fn expectBytesToken(*_, actual: []const u8): !void {
        if (expected := _.nextToken()) {
            const matched = switch (std.meta.activeTag(expected)) {
                .Bytes => std.mem.eql(u8, expected.Bytes, actual),
                .BorrowedBytes => std.mem.eql(u8, expected.BorrowedBytes, actual),
                .ByteBuf => std.mem.eql(u8, expected.ByteBuf, actual),
                else => false,
            };
            if (matched) {
                return;
            }
            let tmp: [256]u8 = undefined;
            const actStr = formatToken(Token.tokBytes(actual), &tmp);
            _.lastError = SerdeTestError.expectedDifferent(expected, actStr);
            return error.TokenMismatch;
        }
        let tmp: [256]u8 = undefined;
        const actStr = formatToken(Token.tokBytes(actual), &tmp);
        _.lastError = SerdeTestError.expectedEndButSerialized(actStr);
        return error.EndOfTokens;
    }

    pub fn serializeBool(*_, v: bool): !void {
        return _.expectToken(Token.tokBool(v));
    }

    pub fn serializeI8(*_, v: i8): !void {
        return _.expectToken(Token.tokI8(v));
    }

    pub fn serializeI16(*_, v: i16): !void {
        return _.expectToken(Token.tokI16(v));
    }

    pub fn serializeI32(*_, v: i32): !void {
        return _.expectToken(Token.tokI32(v));
    }

    pub fn serializeI64(*_, v: i64): !void {
        return _.expectToken(Token.tokI64(v));
    }

    pub fn serializeU8(*_, v: u8): !void {
        return _.expectToken(Token.tokU8(v));
    }

    pub fn serializeU16(*_, v: u16): !void {
        return _.expectToken(Token.tokU16(v));
    }

    pub fn serializeU32(*_, v: u32): !void {
        return _.expectToken(Token.tokU32(v));
    }

    pub fn serializeU64(*_, v: u64): !void {
        return _.expectToken(Token.tokU64(v));
    }

    pub fn serializeF32(*_, v: f32): !void {
        return _.expectToken(Token.tokF32(v));
    }

    pub fn serializeF64(*_, v: f64): !void {
        return _.expectToken(Token.tokF64(v));
    }

    pub fn serializeChar(*_, v: u21): !void {
        return _.expectToken(Token.tokChar(v));
    }

    pub fn serializeStr(*_, v: string): !void {
        return _.expectStrToken(v);
    }

    pub fn serializeBytes(*_, v: []const u8): !void {
        return _.expectBytesToken(v);
    }

    pub fn serializeNone(*_): !void {
        return _.expectToken(.None);
    }

    pub fn serializeSomeHeader(*_): !void {
        return _.expectToken(.Some);
    }

    pub fn serializeUnit(*_): !void {
        return _.expectToken(.Unit);
    }

    pub fn serializeUnitStruct(*_, name: string): !void {
        return _.expectToken(Token.tokUnitStruct(name));
    }

    pub fn serializeUnitVariant(*_, name: string, variantIndex: u32, variant: string): !void {
        * = variantIndex;
        if (tok := _.peekToken()) {
            if (tok == .Enum) {
                try _.expectToken(Token.tokEnum(name));
                try _.expectStrToken(variant);
                return _.expectToken(.Unit);
            }
        }
        return _.expectToken(Token.tokUnitVariant(name, variant));
    }

    pub fn serializeNewtypeStructHeader(*_, name: string): !void {
        return _.expectToken(Token.tokNewtypeStruct(name));
    }

    pub fn serializeNewtypeVariantHeader(*_, name: string, variantIndex: u32, variant: string): !void {
        * = variantIndex;
        if (tok := _.peekToken()) {
            if (tok == .Enum) {
                try _.expectToken(Token.tokEnum(name));
                return _.expectStrToken(variant);
            }
        }
        return _.expectToken(Token.tokNewtypeVariant(name, variant));
    }

    pub fn serializeSeq(*_, len: usize?): !SeqSerializer {
        try _.expectToken(Token.tokSeq(len));
        return SeqSerializer{ .ser = _ };
    }

    pub fn serializeTuple(*_, len: usize): !TupleSerializer {
        try _.expectToken(Token.tokTuple(len));
        return TupleSerializer{ .ser = _ };
    }

    pub fn serializeTupleStruct(*_, name: string, len: usize): !TupleStructSerializer {
        try _.expectToken(Token.tokTupleStruct(name, len));
        return TupleStructSerializer{ .ser = _ };
    }

    pub fn serializeTupleVariant(*_, name: string, variantIndex: u32, variant: string, len: usize): !VariantSerializer {
        * = variantIndex;
        if (tok := _.peekToken()) {
            if (tok == .Enum) {
                try _.expectToken(Token.tokEnum(name));
                try _.expectStrToken(variant);
                try _.expectToken(Token.tokSeq(len));
                return VariantSerializer{ .ser = _, .endToken = .SeqEnd };
            }
        }
        try _.expectToken(Token.tokTupleVariant(name, variant, len));
        return VariantSerializer{ .ser = _, .endToken = .TupleVariantEnd };
    }

    pub fn serializeMap(*_, len: usize?): !MapSerializer {
        try _.expectToken(Token.tokMap(len));
        return MapSerializer{ .ser = _ };
    }

    pub fn serializeStruct(*_, name: string, len: usize): !StructSerializer {
        try _.expectToken(Token.tokStruct(name, len));
        return StructSerializer{ .ser = _ };
    }

    pub fn serializeStructVariant(*_, name: string, variantIndex: u32, variant: string, len: usize): !VariantSerializer {
        * = variantIndex;
        if (tok := _.peekToken()) {
            if (tok == .Enum) {
                try _.expectToken(Token.tokEnum(name));
                try _.expectStrToken(variant);
                try _.expectToken(Token.tokMap(len));
                return VariantSerializer{ .ser = _, .endToken = .MapEnd };
            }
        }
        try _.expectToken(Token.tokStructVariant(name, variant, len));
        return VariantSerializer{ .ser = _, .endToken = .StructVariantEnd };
    }

    pub fn recordCustomError(*_, msg: string): SerdeError {
        _.lastError = SerdeTestError.custom(msg);
        return error.Custom;
    }
}

pub struct SeqSerializer {
    pub ser: *Serializer;

    pub fn end(*_): !void {
        return _.ser.expectToken(.SeqEnd);
    }
}

pub struct TupleSerializer {
    pub ser: *Serializer;

    pub fn end(*_): !void {
        return _.ser.expectToken(.TupleEnd);
    }
}

pub struct TupleStructSerializer {
    pub ser: *Serializer;

    pub fn end(*_): !void {
        return _.ser.expectToken(.TupleStructEnd);
    }
}

pub struct MapSerializer {
    pub ser: *Serializer;

    pub fn serializeKeyStr(*_, key: string): !void {
        return _.ser.serializeStr(key);
    }

    pub fn end(*_): !void {
        return _.ser.expectToken(.MapEnd);
    }
}

pub struct StructSerializer {
    pub ser: *Serializer;

    pub fn serializeFieldKey(*_, key: string): !void {
        return _.ser.serializeStr(key);
    }

    pub fn skipField(*_, key: string): !void {
        * = key;
    }

    pub fn end(*_): !void {
        return _.ser.expectToken(.StructEnd);
    }
}

pub struct VariantSerializer {
    pub ser: *Serializer;
    pub endToken: Token;

    pub fn serializeFieldKey(*_, key: string): !void {
        return _.ser.serializeStr(key);
    }

    pub fn skipField(*_, key: string): !void {
        * = key;
    }

    pub fn end(*_): !void {
        return _.ser.expectToken(_.endToken);
    }
}

/// A recording serializer that captures all emitted tokens into an ArrayListUnmanaged(Token).
pub struct TokenRecorder {
    allocator: std.mem.Allocator;
    tokens: std.ArrayListUnmanaged(Token);
    humanReadable: bool;

    pub static fn init(allocator: std.mem.Allocator): TokenRecorder {
        return TokenRecorder{
            .allocator = allocator,
            .tokens = std.ArrayListUnmanaged(Token).empty,
            .humanReadable = true,
        };
    }

    pub static fn initWithMode(allocator: std.mem.Allocator, humanReadable: bool): TokenRecorder {
        return TokenRecorder{
            .allocator = allocator,
            .tokens = std.ArrayListUnmanaged(Token).empty,
            .humanReadable = humanReadable,
        };
    }

    pub fn deinit(*_) {
        _.tokens.deinit(_.allocator);
    }

    pub fn isHumanReadable(): bool {
        return _.humanReadable;
    }

    pub fn slice(): []const Token {
        return _.tokens.items;
    }

    pub fn len(): usize {
        return _.tokens.items.len;
    }

    pub fn clear(*_) {
        _.tokens.clearRetainingCapacity();
    }

    pub fn serializeBool(*_, v: bool): !void {
        try _.tokens.append(_.allocator, Token.tokBool(v));
    }

    pub fn serializeI8(*_, v: i8): !void {
        try _.tokens.append(_.allocator, Token.tokI8(v));
    }

    pub fn serializeI16(*_, v: i16): !void {
        try _.tokens.append(_.allocator, Token.tokI16(v));
    }

    pub fn serializeI32(*_, v: i32): !void {
        try _.tokens.append(_.allocator, Token.tokI32(v));
    }

    pub fn serializeI64(*_, v: i64): !void {
        try _.tokens.append(_.allocator, Token.tokI64(v));
    }

    pub fn serializeU8(*_, v: u8): !void {
        try _.tokens.append(_.allocator, Token.tokU8(v));
    }

    pub fn serializeU16(*_, v: u16): !void {
        try _.tokens.append(_.allocator, Token.tokU16(v));
    }

    pub fn serializeU32(*_, v: u32): !void {
        try _.tokens.append(_.allocator, Token.tokU32(v));
    }

    pub fn serializeU64(*_, v: u64): !void {
        try _.tokens.append(_.allocator, Token.tokU64(v));
    }

    pub fn serializeF32(*_, v: f32): !void {
        try _.tokens.append(_.allocator, Token.tokF32(v));
    }

    pub fn serializeF64(*_, v: f64): !void {
        try _.tokens.append(_.allocator, Token.tokF64(v));
    }

    pub fn serializeChar(*_, v: u21): !void {
        try _.tokens.append(_.allocator, Token.tokChar(v));
    }

    pub fn serializeStr(*_, v: string): !void {
        try _.tokens.append(_.allocator, Token.tokStr(v));
    }

    pub fn serializeBytes(*_, v: []const u8): !void {
        try _.tokens.append(_.allocator, Token.tokBytes(v));
    }

    pub fn serializeNone(*_): !void {
        try _.tokens.append(_.allocator, .None);
    }

    pub fn serializeSomeHeader(*_): !void {
        try _.tokens.append(_.allocator, .Some);
    }

    pub fn serializeUnit(*_): !void {
        try _.tokens.append(_.allocator, .Unit);
    }

    pub fn serializeUnitStruct(*_, name: string): !void {
        try _.tokens.append(_.allocator, Token.tokUnitStruct(name));
    }

    pub fn serializeUnitVariant(*_, name: string, variant: string): !void {
        try _.tokens.append(_.allocator, Token.tokUnitVariant(name, variant));
    }

    pub fn serializeNewtypeStructHeader(*_, name: string): !void {
        try _.tokens.append(_.allocator, Token.tokNewtypeStruct(name));
    }

    pub fn serializeNewtypeVariantHeader(*_, name: string, variant: string): !void {
        try _.tokens.append(_.allocator, Token.tokNewtypeVariant(name, variant));
    }

    pub fn serializeSeqStart(*_, seqLen: usize?): !void {
        try _.tokens.append(_.allocator, Token.tokSeq(seqLen));
    }

    pub fn serializeSeqEnd(*_): !void {
        try _.tokens.append(_.allocator, .SeqEnd);
    }

    pub fn serializeTupleStart(*_, tupLen: usize): !void {
        try _.tokens.append(_.allocator, Token.tokTuple(tupLen));
    }

    pub fn serializeTupleEnd(*_): !void {
        try _.tokens.append(_.allocator, .TupleEnd);
    }

    pub fn serializeTupleStructStart(*_, name: string, tupLen: usize): !void {
        try _.tokens.append(_.allocator, Token.tokTupleStruct(name, tupLen));
    }

    pub fn serializeTupleStructEnd(*_): !void {
        try _.tokens.append(_.allocator, .TupleStructEnd);
    }

    pub fn serializeTupleVariantStart(*_, name: string, variant: string, tupLen: usize): !void {
        try _.tokens.append(_.allocator, Token.tokTupleVariant(name, variant, tupLen));
    }

    pub fn serializeTupleVariantEnd(*_): !void {
        try _.tokens.append(_.allocator, .TupleVariantEnd);
    }

    pub fn serializeMapStart(*_, mapLen: usize?): !void {
        try _.tokens.append(_.allocator, Token.tokMap(mapLen));
    }

    pub fn serializeMapEnd(*_): !void {
        try _.tokens.append(_.allocator, .MapEnd);
    }

    pub fn serializeStructStart(*_, name: string, fieldLen: usize): !void {
        try _.tokens.append(_.allocator, Token.tokStruct(name, fieldLen));
    }

    pub fn serializeStructEnd(*_): !void {
        try _.tokens.append(_.allocator, .StructEnd);
    }

    pub fn serializeStructVariantStart(*_, name: string, variant: string, fieldLen: usize): !void {
        try _.tokens.append(_.allocator, Token.tokStructVariant(name, variant, fieldLen));
    }

    pub fn serializeStructVariantEnd(*_): !void {
        try _.tokens.append(_.allocator, .StructVariantEnd);
    }
}
