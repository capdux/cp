// Direct `sval::Stream` methods on `ValueBuf` and fluent `ValueBufBuilder`.

const std = @import("std");
import {
    Tag,
    Label,
    Index,
    SvalResult,
    Token,
    TokenKind,
} from "sval";
import { ValueBuf, BufferedValue } from "./value_buf.cp";

/// Direct ergonomic `sval::Stream` writer wrapping a `*ValueBuf` (mirroring `impl sval::Stream for ValueBuf`).
pub struct ValueBufWriter {
    pub buf: *ValueBuf,

    pub static fn init(buf: *ValueBuf): ValueBufWriter {
        return ValueBufWriter { buf: buf };
    }

    pub fn writeNull(*_): SvalResult {
        return _.buf.emitToken(Token.empty(TokenKind.Null));
    }

    pub fn writeBool(*_, v: bool): SvalResult {
        let t = Token.empty(TokenKind.Bool);
        t.bool_val = v;
        return _.buf.emitToken(t);
    }

    pub fn writeU8(*_, v: u8): SvalResult {
        let t = Token.empty(TokenKind.U8);
        t.u128_val = @as(u128, v);
        return _.buf.emitToken(t);
    }

    pub fn writeU16(*_, v: u16): SvalResult {
        let t = Token.empty(TokenKind.U16);
        t.u128_val = @as(u128, v);
        return _.buf.emitToken(t);
    }

    pub fn writeU32(*_, v: u32): SvalResult {
        let t = Token.empty(TokenKind.U32);
        t.u128_val = @as(u128, v);
        return _.buf.emitToken(t);
    }

    pub fn writeU64(*_, v: u64): SvalResult {
        let t = Token.empty(TokenKind.U64);
        t.u128_val = @as(u128, v);
        return _.buf.emitToken(t);
    }

    pub fn writeU128(*_, v: u128): SvalResult {
        let t = Token.empty(TokenKind.U128);
        t.u128_val = v;
        return _.buf.emitToken(t);
    }

    pub fn writeI8(*_, v: i8): SvalResult {
        let t = Token.empty(TokenKind.I8);
        t.i128_val = @as(i128, v);
        return _.buf.emitToken(t);
    }

    pub fn writeI16(*_, v: i16): SvalResult {
        let t = Token.empty(TokenKind.I16);
        t.i128_val = @as(i128, v);
        return _.buf.emitToken(t);
    }

    pub fn writeI32(*_, v: i32): SvalResult {
        let t = Token.empty(TokenKind.I32);
        t.i128_val = @as(i128, v);
        return _.buf.emitToken(t);
    }

    pub fn writeI64(*_, v: i64): SvalResult {
        let t = Token.empty(TokenKind.I64);
        t.i128_val = @as(i128, v);
        return _.buf.emitToken(t);
    }

    pub fn writeI128(*_, v: i128): SvalResult {
        let t = Token.empty(TokenKind.I128);
        t.i128_val = v;
        return _.buf.emitToken(t);
    }

    pub fn writeF32(*_, v: f32): SvalResult {
        let t = Token.empty(TokenKind.F32);
        t.f32_val = v;
        return _.buf.emitToken(t);
    }

    pub fn writeF64(*_, v: f64): SvalResult {
        let t = Token.empty(TokenKind.F64);
        t.f64_val = v;
        return _.buf.emitToken(t);
    }

    pub fn textBegin(*_, num_bytes: usize?): SvalResult {
        let t = Token.empty(TokenKind.TextBegin);
        t.num_entries = num_bytes;
        return _.buf.emitToken(t);
    }

    pub fn textFragment(*_, s: []const u8): SvalResult {
        let t = Token.empty(TokenKind.TextFragment);
        t.text_val = s;
        return _.buf.emitToken(t);
    }

    pub fn textFragmentComputed(*_, s: []const u8): SvalResult {
        let t = Token.empty(TokenKind.TextFragmentComputed);
        t.text_val = s;
        return _.buf.emitToken(t);
    }

    pub fn textEnd(*_): SvalResult {
        return _.buf.emitToken(Token.empty(TokenKind.TextEnd));
    }

    /// Convenience helper writing a complete borrowed text value.
    pub fn writeText(*_, s: []const u8): SvalResult {
        const r1 = _.textBegin(s.len);
        if (!r1.isOk()) return r1;
        const r2 = _.textFragment(s);
        if (!r2.isOk()) return r2;
        return _.textEnd();
    }

    /// Convenience helper writing a complete computed (inline-owned) text value.
    pub fn writeTextComputed(*_, s: []const u8): SvalResult {
        const r1 = _.textBegin(s.len);
        if (!r1.isOk()) return r1;
        const r2 = _.textFragmentComputed(s);
        if (!r2.isOk()) return r2;
        return _.textEnd();
    }

    pub fn binaryBegin(*_, num_bytes: usize?): SvalResult {
        let t = Token.empty(TokenKind.BinaryBegin);
        t.num_entries = num_bytes;
        return _.buf.emitToken(t);
    }

    pub fn binaryFragment(*_, b: []const u8): SvalResult {
        let t = Token.empty(TokenKind.BinaryFragment);
        t.bytes_val = b;
        return _.buf.emitToken(t);
    }

    pub fn binaryFragmentComputed(*_, b: []const u8): SvalResult {
        let t = Token.empty(TokenKind.BinaryFragmentComputed);
        t.bytes_val = b;
        return _.buf.emitToken(t);
    }

    pub fn binaryEnd(*_): SvalResult {
        return _.buf.emitToken(Token.empty(TokenKind.BinaryEnd));
    }

    /// Convenience helper writing a complete borrowed binary value.
    pub fn writeBinary(*_, b: []const u8): SvalResult {
        const r1 = _.binaryBegin(b.len);
        if (!r1.isOk()) return r1;
        const r2 = _.binaryFragment(b);
        if (!r2.isOk()) return r2;
        return _.binaryEnd();
    }

    pub fn writeTag(*_, tag: Tag?, label: Label?, index: Index?): SvalResult {
        let t = Token.empty(TokenKind.Tag);
        t.tag_val = tag;
        t.label_val = label;
        t.index_val = index;
        return _.buf.emitToken(t);
    }

    pub fn writeTagHint(*_, tag: Tag): SvalResult {
        let t = Token.empty(TokenKind.TagHint);
        t.tag_val = tag;
        return _.buf.emitToken(t);
    }

    pub fn mapBegin(*_, num_entries: usize?): SvalResult {
        let t = Token.empty(TokenKind.MapBegin);
        t.num_entries = num_entries;
        return _.buf.emitToken(t);
    }

    pub fn mapKeyBegin(*_): SvalResult {
        return _.buf.emitToken(Token.empty(TokenKind.MapKeyBegin));
    }

    pub fn mapKeyEnd(*_): SvalResult {
        return _.buf.emitToken(Token.empty(TokenKind.MapKeyEnd));
    }

    pub fn mapValueBegin(*_): SvalResult {
        return _.buf.emitToken(Token.empty(TokenKind.MapValueBegin));
    }

    pub fn mapValueEnd(*_): SvalResult {
        return _.buf.emitToken(Token.empty(TokenKind.MapValueEnd));
    }

    pub fn mapEnd(*_): SvalResult {
        return _.buf.emitToken(Token.empty(TokenKind.MapEnd));
    }

    pub fn seqBegin(*_, num_entries: usize?): SvalResult {
        let t = Token.empty(TokenKind.SeqBegin);
        t.num_entries = num_entries;
        return _.buf.emitToken(t);
    }

    pub fn seqValueBegin(*_): SvalResult {
        return _.buf.emitToken(Token.empty(TokenKind.SeqValueBegin));
    }

    pub fn seqValueEnd(*_): SvalResult {
        return _.buf.emitToken(Token.empty(TokenKind.SeqValueEnd));
    }

    pub fn seqEnd(*_): SvalResult {
        return _.buf.emitToken(Token.empty(TokenKind.SeqEnd));
    }

    pub fn enumBegin(*_, tag: Tag?, label: Label?, index: Index?): SvalResult {
        let t = Token.empty(TokenKind.EnumBegin);
        t.tag_val = tag;
        t.label_val = label;
        t.index_val = index;
        return _.buf.emitToken(t);
    }

    pub fn enumEnd(*_, tag: Tag?, label: Label?, index: Index?): SvalResult {
        let t = Token.empty(TokenKind.EnumEnd);
        t.tag_val = tag;
        t.label_val = label;
        t.index_val = index;
        return _.buf.emitToken(t);
    }

    pub fn taggedBegin(*_, tag: Tag?, label: Label?, index: Index?): SvalResult {
        let t = Token.empty(TokenKind.TaggedBegin);
        t.tag_val = tag;
        t.label_val = label;
        t.index_val = index;
        return _.buf.emitToken(t);
    }

    pub fn taggedEnd(*_, tag: Tag?, label: Label?, index: Index?): SvalResult {
        let t = Token.empty(TokenKind.TaggedEnd);
        t.tag_val = tag;
        t.label_val = label;
        t.index_val = index;
        return _.buf.emitToken(t);
    }

    pub fn recordBegin(*_, tag: Tag?, label: Label?, index: Index?, num_entries: usize?): SvalResult {
        let t = Token.empty(TokenKind.RecordBegin);
        t.tag_val = tag;
        t.label_val = label;
        t.index_val = index;
        t.num_entries = num_entries;
        return _.buf.emitToken(t);
    }

    pub fn recordValueBegin(*_, tag: Tag?, label: Label): SvalResult {
        let t = Token.empty(TokenKind.RecordValueBegin);
        t.tag_val = tag;
        t.label_val = label;
        return _.buf.emitToken(t);
    }

    pub fn recordValueEnd(*_, tag: Tag?, label: Label): SvalResult {
        let t = Token.empty(TokenKind.RecordValueEnd);
        t.tag_val = tag;
        t.label_val = label;
        return _.buf.emitToken(t);
    }

    pub fn recordEnd(*_, tag: Tag?, label: Label?, index: Index?): SvalResult {
        let t = Token.empty(TokenKind.RecordEnd);
        t.tag_val = tag;
        t.label_val = label;
        t.index_val = index;
        return _.buf.emitToken(t);
    }

    pub fn tupleBegin(*_, tag: Tag?, label: Label?, index: Index?, num_entries: usize?): SvalResult {
        let t = Token.empty(TokenKind.TupleBegin);
        t.tag_val = tag;
        t.label_val = label;
        t.index_val = index;
        t.num_entries = num_entries;
        return _.buf.emitToken(t);
    }

    pub fn tupleValueBegin(*_, tag: Tag?, index: Index): SvalResult {
        let t = Token.empty(TokenKind.TupleValueBegin);
        t.tag_val = tag;
        t.index_val = index;
        return _.buf.emitToken(t);
    }

    pub fn tupleValueEnd(*_, tag: Tag?, index: Index): SvalResult {
        let t = Token.empty(TokenKind.TupleValueEnd);
        t.tag_val = tag;
        t.index_val = index;
        return _.buf.emitToken(t);
    }

    pub fn tupleEnd(*_, tag: Tag?, label: Label?, index: Index?): SvalResult {
        let t = Token.empty(TokenKind.TupleEnd);
        t.tag_val = tag;
        t.label_val = label;
        t.index_val = index;
        return _.buf.emitToken(t);
    }

    pub fn recordTupleBegin(*_, tag: Tag?, label: Label?, index: Index?, num_entries: usize?): SvalResult {
        let t = Token.empty(TokenKind.RecordTupleBegin);
        t.tag_val = tag;
        t.label_val = label;
        t.index_val = index;
        t.num_entries = num_entries;
        return _.buf.emitToken(t);
    }

    pub fn recordTupleValueBegin(*_, tag: Tag?, label: Label, index: Index): SvalResult {
        let t = Token.empty(TokenKind.RecordTupleValueBegin);
        t.tag_val = tag;
        t.label_val = label;
        t.index_val = index;
        return _.buf.emitToken(t);
    }

    pub fn recordTupleValueEnd(*_, tag: Tag?, label: Label, index: Index): SvalResult {
        let t = Token.empty(TokenKind.RecordTupleValueEnd);
        t.tag_val = tag;
        t.label_val = label;
        t.index_val = index;
        return _.buf.emitToken(t);
    }

    pub fn recordTupleEnd(*_, tag: Tag?, label: Label?, index: Index?): SvalResult {
        let t = Token.empty(TokenKind.RecordTupleEnd);
        t.tag_val = tag;
        t.label_val = label;
        t.index_val = index;
        return _.buf.emitToken(t);
    }

    /// Convenience helper writing a complete record field with a text value.
    pub fn writeRecordFieldText(*_, field_name: []const u8, val: []const u8): SvalResult {
        const lbl = Label.ident(field_name);
        const r1 = _.recordValueBegin(null, lbl);
        if (!r1.isOk()) return r1;
        const r2 = _.writeText(val);
        if (!r2.isOk()) return r2;
        return _.recordValueEnd(null, lbl);
    }

    /// Convenience helper writing a complete record field with an `i64` value.
    pub fn writeRecordFieldI64(*_, field_name: []const u8, val: i64): SvalResult {
        const lbl = Label.ident(field_name);
        const r1 = _.recordValueBegin(null, lbl);
        if (!r1.isOk()) return r1;
        const r2 = _.writeI64(val);
        if (!r2.isOk()) return r2;
        return _.recordValueEnd(null, lbl);
    }

    /// Convenience helper writing a complete record field with a `bool` value.
    pub fn writeRecordFieldBool(*_, field_name: []const u8, val: bool): SvalResult {
        const lbl = Label.ident(field_name);
        const r1 = _.recordValueBegin(null, lbl);
        if (!r1.isOk()) return r1;
        const r2 = _.writeBool(val);
        if (!r2.isOk()) return r2;
        return _.recordValueEnd(null, lbl);
    }

    /// Convenience helper writing a complete sequence element with an `i64` value.
    pub fn writeSeqItemI64(*_, val: i64): SvalResult {
        const r1 = _.seqValueBegin();
        if (!r1.isOk()) return r1;
        const r2 = _.writeI64(val);
        if (!r2.isOk()) return r2;
        return _.seqValueEnd();
    }

    /// Convenience helper writing a complete sequence element with a text value.
    pub fn writeSeqItemText(*_, val: []const u8): SvalResult {
        const r1 = _.seqValueBegin();
        if (!r1.isOk()) return r1;
        const r2 = _.writeText(val);
        if (!r2.isOk()) return r2;
        return _.seqValueEnd();
    }

    /// Convenience helper writing a complete map entry (`text -> text`).
    pub fn writeMapEntryText(*_, k: []const u8, v: []const u8): SvalResult {
        const r1 = _.mapKeyBegin();
        if (!r1.isOk()) return r1;
        const r2 = _.writeText(k);
        if (!r2.isOk()) return r2;
        const r3 = _.mapKeyEnd();
        if (!r3.isOk()) return r3;
        const r4 = _.mapValueBegin();
        if (!r4.isOk()) return r4;
        const r5 = _.writeText(v);
        if (!r5.isOk()) return r5;
        return _.mapValueEnd();
    }

    /// Finishes writing and returns an independent immutable `BufferedValue`.
    pub fn finish(*_): !BufferedValue {
        if (!_.buf.isComplete()) {
            return error.IncompleteValueBuf;
        }
        return _.buf.toValue();
    }

    /// Finishes writing and returns an owned immutable `BufferedValue`.
    pub fn finishOwned(*_): !BufferedValue {
        if (!_.buf.isComplete()) {
            return error.IncompleteValueBuf;
        }
        return _.buf.toOwnedValue();
    }
}
