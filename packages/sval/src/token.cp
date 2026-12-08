// Flat token representation and TokenBuf recorder/replayer for sval's data model.
// Captures every event of `sval::Stream` for buffering, inspection, and replay.

import { SvalResult, SvalError, svalOk } from "./result.cp";
import { Tag, optTagEql } from "./tags.cp";
import { Label, Index, optLabelEql, optIndexEql } from "./data.cp";

const std = @import("std");

/// Discriminant for every event in the `sval::Stream` data model.
pub enum TokenKind {
    Null,
    Bool,
    TextBegin,
    TextFragment,
    TextFragmentComputed,
    TextEnd,
    BinaryBegin,
    BinaryFragment,
    BinaryFragmentComputed,
    BinaryEnd,
    U8,
    U16,
    U32,
    U64,
    U128,
    I8,
    I16,
    I32,
    I64,
    I128,
    F32,
    F64,
    MapBegin,
    MapKeyBegin,
    MapKeyEnd,
    MapValueBegin,
    MapValueEnd,
    MapEnd,
    SeqBegin,
    SeqValueBegin,
    SeqValueEnd,
    SeqEnd,
    EnumBegin,
    EnumEnd,
    TaggedBegin,
    TaggedEnd,
    Tag,
    TagHint,
    RecordBegin,
    RecordValueBegin,
    RecordValueEnd,
    RecordEnd,
    TupleBegin,
    TupleValueBegin,
    TupleValueEnd,
    TupleEnd,
    RecordTupleBegin,
    RecordTupleValueBegin,
    RecordTupleValueEnd,
    RecordTupleEnd,
}

/// A single structured streaming token in `sval`'s flat token stream.
pub struct Token {
    pub kind: TokenKind,
    pub bool_val: bool,
    pub u128_val: u128,
    pub i128_val: i128,
    pub f64_val: f64,
    pub f32_val: f32,
    pub text_val: []const u8,
    pub bytes_val: []const u8,
    pub num_entries: usize?,
    pub tag_val: Tag?,
    pub label_val: Label?,
    pub index_val: Index?,

    pub static fn empty(kind: TokenKind): Token {
        return Token {
            kind: kind,
            bool_val: false,
            u128_val: 0,
            i128_val: 0,
            f64_val: 0.0,
            f32_val: 0.0,
            text_val: "",
            bytes_val: "",
            num_entries: null,
            tag_val: null,
            label_val: null,
            index_val: null,
        };
    }

    pub static fn makeNull(): Token {
        return Token.empty(TokenKind.Null);
    }

    pub static fn makeBool(v: bool): Token {
        let t = Token.empty(TokenKind.Bool);
        t.bool_val = v;
        return t;
    }

    pub static fn makeTextBegin(num_bytes: usize?): Token {
        let t = Token.empty(TokenKind.TextBegin);
        t.num_entries = num_bytes;
        return t;
    }

    pub static fn makeTextFragment(fragment: []const u8): Token {
        let t = Token.empty(TokenKind.TextFragment);
        t.text_val = fragment;
        return t;
    }

    pub static fn makeTextFragmentComputed(fragment: []const u8): Token {
        let t = Token.empty(TokenKind.TextFragmentComputed);
        t.text_val = fragment;
        return t;
    }

    pub static fn makeTextEnd(): Token {
        return Token.empty(TokenKind.TextEnd);
    }

    pub static fn makeBinaryBegin(num_bytes: usize?): Token {
        let t = Token.empty(TokenKind.BinaryBegin);
        t.num_entries = num_bytes;
        return t;
    }

    pub static fn makeBinaryFragment(fragment: []const u8): Token {
        let t = Token.empty(TokenKind.BinaryFragment);
        t.bytes_val = fragment;
        return t;
    }

    pub static fn makeBinaryFragmentComputed(fragment: []const u8): Token {
        let t = Token.empty(TokenKind.BinaryFragmentComputed);
        t.bytes_val = fragment;
        return t;
    }

    pub static fn makeBinaryEnd(): Token {
        return Token.empty(TokenKind.BinaryEnd);
    }

    pub static fn makeU8(v: u8): Token {
        let t = Token.empty(TokenKind.U8);
        t.u128_val = @as(u128, v);
        return t;
    }

    pub static fn makeU16(v: u16): Token {
        let t = Token.empty(TokenKind.U16);
        t.u128_val = @as(u128, v);
        return t;
    }

    pub static fn makeU32(v: u32): Token {
        let t = Token.empty(TokenKind.U32);
        t.u128_val = @as(u128, v);
        return t;
    }

    pub static fn makeU64(v: u64): Token {
        let t = Token.empty(TokenKind.U64);
        t.u128_val = @as(u128, v);
        return t;
    }

    pub static fn makeU128(v: u128): Token {
        let t = Token.empty(TokenKind.U128);
        t.u128_val = v;
        return t;
    }

    pub static fn makeI8(v: i8): Token {
        let t = Token.empty(TokenKind.I8);
        t.i128_val = @as(i128, v);
        return t;
    }

    pub static fn makeI16(v: i16): Token {
        let t = Token.empty(TokenKind.I16);
        t.i128_val = @as(i128, v);
        return t;
    }

    pub static fn makeI32(v: i32): Token {
        let t = Token.empty(TokenKind.I32);
        t.i128_val = @as(i128, v);
        return t;
    }

    pub static fn makeI64(v: i64): Token {
        let t = Token.empty(TokenKind.I64);
        t.i128_val = @as(i128, v);
        return t;
    }

    pub static fn makeI128(v: i128): Token {
        let t = Token.empty(TokenKind.I128);
        t.i128_val = v;
        return t;
    }

    pub static fn makeF32(v: f32): Token {
        let t = Token.empty(TokenKind.F32);
        t.f32_val = v;
        t.f64_val = @floatCast(v);
        return t;
    }

    pub static fn makeF64(v: f64): Token {
        let t = Token.empty(TokenKind.F64);
        t.f64_val = v;
        return t;
    }

    pub static fn makeMapBegin(num_entries: usize?): Token {
        let t = Token.empty(TokenKind.MapBegin);
        t.num_entries = num_entries;
        return t;
    }

    pub static fn makeSeqBegin(num_entries: usize?): Token {
        let t = Token.empty(TokenKind.SeqBegin);
        t.num_entries = num_entries;
        return t;
    }

    pub static fn makeTagged(kind: TokenKind, tag: Tag?, label: Label?, index: Index?): Token {
        let t = Token.empty(kind);
        t.tag_val = tag;
        t.label_val = label;
        t.index_val = index;
        return t;
    }

    pub static fn makeContainer(kind: TokenKind, tag: Tag?, label: Label?, index: Index?, num_entries: usize?): Token {
        let t = Token.empty(kind);
        t.tag_val = tag;
        t.label_val = label;
        t.index_val = index;
        t.num_entries = num_entries;
        return t;
    }

    pub static fn makeTagHint(tag: Tag): Token {
        let t = Token.empty(TokenKind.TagHint);
        t.tag_val = tag;
        return t;
    }

    /// Deep structural equality between two tokens.
    pub fn eql(other: Token): bool {
        if (_.kind != other.kind) return false;
        if (_.bool_val != other.bool_val) return false;
        if (_.u128_val != other.u128_val) return false;
        if (_.i128_val != other.i128_val) return false;
        if (!std.mem.eql(u8, _.text_val, other.text_val)) return false;
        if (!std.mem.eql(u8, _.bytes_val, other.bytes_val)) return false;
        if (!optUsizeEql(_.num_entries, other.num_entries)) return false;
        if (!optTagEql(_.tag_val, other.tag_val)) return false;
        if (!optLabelEql(_.label_val, other.label_val)) return false;
        if (!optIndexEql(_.index_val, other.index_val)) return false;
        return true;
    }
}

fn optUsizeEql(a: usize?, b: usize?): bool {
    if (a == null && b == null) return true;
    if (a == null || b == null) return false;
    return a.? == b.?;
}

/// Dynamic buffer of `sval` tokens backed by a `std.mem.Allocator`.
pub struct TokenBuf {
    pub items: std.ArrayList(Token),
    pub allocator: std.mem.Allocator,

    pub static fn init(allocator: std.mem.Allocator): TokenBuf {
        return TokenBuf {
            items: std.ArrayList(Token).empty,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        _.items.deinit(_.allocator);
    }

    pub fn clear(*_) {
        _.items.clearRetainingCapacity();
    }

    pub fn len(): usize {
        return _.items.items.len;
    }

    pub fn isEmpty(): bool {
        return _.items.items.len == 0;
    }

    pub fn asSlice(): []const Token {
        return _.items.items;
    }

    pub fn push(*_, tok: Token): SvalResult {
        _.items.append(_.allocator, tok) catch {
            return SvalResult.fail(SvalError.bufferOverflow());
        };
        return svalOk();
    }
}
