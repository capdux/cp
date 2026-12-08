// Structured `Value` model and streaming helpers for all primitive & composite types.
// Ported 1:1 from crates.io/sval@2.22.0 src/value.rs and src/data/*.rs.

import { SvalResult, svalOk } from "./result.cp";
import {
    Tag,
    RUST_OPTION_SOME,
    RUST_OPTION_NONE,
    RUST_UNIT,
    NUMBER,
    CONSTANT_SIZE,
    VALUE_IDENT,
    VALUE_OFFSET,
} from "./tags.cp";
import { Label, Index, Null, BinarySlice, NumberStr } from "./data.cp";
import { DynStream } from "./stream.cp";

const std = @import("std");

/// Discriminant for a dynamic `SvalValue` node.
pub enum ValueKind {
    Null,
    Unit,
    Bool,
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
    Text,
    Binary,
    Number,
    OptionNone,
    OptionSome,
    Tag,
    Tagged,
    Seq,
    Map,
    Record,
    Tuple,
    EnumVariant,
}

/// Key-value pair entry for `SvalValue` maps.
pub struct MapEntry {
    pub key: *const SvalValue,
    pub value: *const SvalValue,
}

/// Named field entry for `SvalValue` records.
pub struct RecordField {
    pub tag: Tag?,
    pub label: Label,
    pub value: *const SvalValue,
}

const EMPTY_VALUES: [0]SvalValue = [];
const EMPTY_MAP_ENTRIES: [0]MapEntry = [];
const EMPTY_RECORD_FIELDS: [0]RecordField = [];

/// Structured value tree that can stream itself into any `sval::DynStream`.
pub struct SvalValue {
    pub kind: ValueKind,
    pub bool_val: bool,
    pub u128_val: u128,
    pub i128_val: i128,
    pub f32_val: f32,
    pub f64_val: f64,
    pub text_val: []const u8,
    pub bytes_val: []const u8,
    pub tag_val: Tag?,
    pub label_val: Label?,
    pub index_val: Index?,
    pub inner: (*const SvalValue)?,
    pub seq_items: []const SvalValue,
    pub map_entries: []const MapEntry,
    pub record_fields: []const RecordField,

    pub static fn empty(kind: ValueKind): SvalValue {
        return SvalValue {
            kind: kind,
            bool_val: false,
            u128_val: 0,
            i128_val: 0,
            f32_val: 0.0,
            f64_val: 0.0,
            text_val: "",
            bytes_val: "",
            tag_val: null,
            label_val: null,
            index_val: null,
            inner: null,
            seq_items: EMPTY_VALUES[0..],
            map_entries: EMPTY_MAP_ENTRIES[0..],
            record_fields: EMPTY_RECORD_FIELDS[0..],
        };
    }

    pub static fn makeNull(): SvalValue {
        return SvalValue.empty(ValueKind.Null);
    }

    pub static fn makeUnit(): SvalValue {
        return SvalValue.empty(ValueKind.Unit);
    }

    pub static fn makeBool(v: bool): SvalValue {
        let val = SvalValue.empty(ValueKind.Bool);
        val.bool_val = v;
        return val;
    }

    pub static fn makeU8(v: u8): SvalValue {
        let val = SvalValue.empty(ValueKind.U8);
        val.u128_val = @as(u128, v);
        return val;
    }

    pub static fn makeU16(v: u16): SvalValue {
        let val = SvalValue.empty(ValueKind.U16);
        val.u128_val = @as(u128, v);
        return val;
    }

    pub static fn makeU32(v: u32): SvalValue {
        let val = SvalValue.empty(ValueKind.U32);
        val.u128_val = @as(u128, v);
        return val;
    }

    pub static fn makeU64(v: u64): SvalValue {
        let val = SvalValue.empty(ValueKind.U64);
        val.u128_val = @as(u128, v);
        return val;
    }

    pub static fn makeU128(v: u128): SvalValue {
        let val = SvalValue.empty(ValueKind.U128);
        val.u128_val = v;
        return val;
    }

    pub static fn makeI8(v: i8): SvalValue {
        let val = SvalValue.empty(ValueKind.I8);
        val.i128_val = @as(i128, v);
        return val;
    }

    pub static fn makeI16(v: i16): SvalValue {
        let val = SvalValue.empty(ValueKind.I16);
        val.i128_val = @as(i128, v);
        return val;
    }

    pub static fn makeI32(v: i32): SvalValue {
        let val = SvalValue.empty(ValueKind.I32);
        val.i128_val = @as(i128, v);
        return val;
    }

    pub static fn makeI64(v: i64): SvalValue {
        let val = SvalValue.empty(ValueKind.I64);
        val.i128_val = @as(i128, v);
        return val;
    }

    pub static fn makeI128(v: i128): SvalValue {
        let val = SvalValue.empty(ValueKind.I128);
        val.i128_val = v;
        return val;
    }

    pub static fn makeF32(v: f32): SvalValue {
        let val = SvalValue.empty(ValueKind.F32);
        val.f32_val = v;
        val.f64_val = @floatCast(v);
        return val;
    }

    pub static fn makeF64(v: f64): SvalValue {
        let val = SvalValue.empty(ValueKind.F64);
        val.f64_val = v;
        return val;
    }

    pub static fn makeText(s: []const u8): SvalValue {
        let val = SvalValue.empty(ValueKind.Text);
        val.text_val = s;
        return val;
    }

    pub static fn makeBinary(b: []const u8): SvalValue {
        let val = SvalValue.empty(ValueKind.Binary);
        val.bytes_val = b;
        return val;
    }

    pub static fn makeNumber(num_str: []const u8): SvalValue {
        let val = SvalValue.empty(ValueKind.Number);
        val.text_val = num_str;
        return val;
    }

    pub static fn makeNone(): SvalValue {
        return SvalValue.empty(ValueKind.OptionNone);
    }

    pub static fn makeSome(inner: *const SvalValue): SvalValue {
        let val = SvalValue.empty(ValueKind.OptionSome);
        val.inner = inner;
        return val;
    }

    pub static fn makeTag(tag: Tag?, label: Label?, index: Index?): SvalValue {
        let val = SvalValue.empty(ValueKind.Tag);
        val.tag_val = tag;
        val.label_val = label;
        val.index_val = index;
        return val;
    }

    pub static fn makeTagged(tag: Tag?, label: Label?, index: Index?, inner: *const SvalValue): SvalValue {
        let val = SvalValue.empty(ValueKind.Tagged);
        val.tag_val = tag;
        val.label_val = label;
        val.index_val = index;
        val.inner = inner;
        return val;
    }

    pub static fn makeSeq(items: []const SvalValue): SvalValue {
        let val = SvalValue.empty(ValueKind.Seq);
        val.seq_items = items;
        return val;
    }

    pub static fn makeMap(entries: []const MapEntry): SvalValue {
        let val = SvalValue.empty(ValueKind.Map);
        val.map_entries = entries;
        return val;
    }

    pub static fn makeRecord(label: Label?, fields: []const RecordField): SvalValue {
        let val = SvalValue.empty(ValueKind.Record);
        val.label_val = label;
        val.record_fields = fields;
        return val;
    }

    pub static fn makeTuple(label: Label?, items: []const SvalValue): SvalValue {
        let val = SvalValue.empty(ValueKind.Tuple);
        val.label_val = label;
        val.seq_items = items;
        return val;
    }

    pub static fn makeEnumVariant(enum_label: Label?, variant_label: Label?, variant_index: Index?, inner: (*const SvalValue)?): SvalValue {
        let val = SvalValue.empty(ValueKind.EnumVariant);
        val.label_val = enum_label;
        val.index_val = variant_index;
        val.inner = inner;
        if (variant_label != null) {
            val.text_val = variant_label.?.asStr();
        }
        return val;
    }

    /// Stream this value through the given `DynStream`.
    pub fn streamTo(s: *DynStream): SvalResult {
        switch (_.kind) {
            ValueKind.Null => return s.emitNull(),
            ValueKind.Unit => return s.emitTag(RUST_UNIT, null, null),
            ValueKind.Bool => return s.emitBool(_.bool_val),
            ValueKind.U8 => return s.emitU8(@intCast(_.u128_val)),
            ValueKind.U16 => return s.emitU16(@intCast(_.u128_val)),
            ValueKind.U32 => return s.emitU32(@intCast(_.u128_val)),
            ValueKind.U64 => return s.emitU64(@intCast(_.u128_val)),
            ValueKind.U128 => return s.emitU128(_.u128_val),
            ValueKind.I8 => return s.emitI8(@intCast(_.i128_val)),
            ValueKind.I16 => return s.emitI16(@intCast(_.i128_val)),
            ValueKind.I32 => return s.emitI32(@intCast(_.i128_val)),
            ValueKind.I64 => return s.emitI64(@intCast(_.i128_val)),
            ValueKind.I128 => return s.emitI128(_.i128_val),
            ValueKind.F32 => return s.emitF32(_.f32_val),
            ValueKind.F64 => return s.emitF64(_.f64_val),
            ValueKind.Text => return s.text(_.text_val),
            ValueKind.Binary => return s.binary(_.bytes_val),
            ValueKind.Number => return streamNumberStr(s, NumberStr.init(_.text_val)),
            ValueKind.OptionNone => return s.emitTag(RUST_OPTION_NONE, Label.ident("None"), Index.offset(0)),
            ValueKind.OptionSome => {
                const some_label = Label.ident("Some");
                const some_idx = Index.offset(1);
                const r1 = s.taggedBegin(RUST_OPTION_SOME, some_label, some_idx);
                if (!r1.ok) return r1;
                if (_.inner != null) {
                    const r2 = _.inner.?.streamTo(s);
                    if (!r2.ok) return r2;
                } else {
                    const r2 = s.emitNull();
                    if (!r2.ok) return r2;
                }
                return s.taggedEnd(RUST_OPTION_SOME, some_label, some_idx);
            },
            ValueKind.Tag => return s.emitTag(_.tag_val, _.label_val, _.index_val),
            ValueKind.Tagged => {
                const r1 = s.taggedBegin(_.tag_val, _.label_val, _.index_val);
                if (!r1.ok) return r1;
                if (_.inner != null) {
                    const r2 = _.inner.?.streamTo(s);
                    if (!r2.ok) return r2;
                } else {
                    const r2 = s.emitNull();
                    if (!r2.ok) return r2;
                }
                return s.taggedEnd(_.tag_val, _.label_val, _.index_val);
            },
            ValueKind.Seq => {
                const r1 = s.seqBegin(_.seq_items.len);
                if (!r1.ok) return r1;
                let i: usize = 0;
                while (i < _.seq_items.len) {
                    const r2 = s.seqValueBegin();
                    if (!r2.ok) return r2;
                    const r3 = _.seq_items[i].streamTo(s);
                    if (!r3.ok) return r3;
                    const r4 = s.seqValueEnd();
                    if (!r4.ok) return r4;
                    i += 1;
                }
                return s.seqEnd();
            },
            ValueKind.Map => {
                const r1 = s.mapBegin(_.map_entries.len);
                if (!r1.ok) return r1;
                let i: usize = 0;
                while (i < _.map_entries.len) {
                    const entry = _.map_entries[i];
                    const r2 = s.mapKeyBegin();
                    if (!r2.ok) return r2;
                    const r3 = entry.key.streamTo(s);
                    if (!r3.ok) return r3;
                    const r4 = s.mapKeyEnd();
                    if (!r4.ok) return r4;
                    const r5 = s.mapValueBegin();
                    if (!r5.ok) return r5;
                    const r6 = entry.value.streamTo(s);
                    if (!r6.ok) return r6;
                    const r7 = s.mapValueEnd();
                    if (!r7.ok) return r7;
                    i += 1;
                }
                return s.mapEnd();
            },
            ValueKind.Record => {
                const r1 = s.recordBegin(_.tag_val, _.label_val, _.index_val, _.record_fields.len);
                if (!r1.ok) return r1;
                let i: usize = 0;
                while (i < _.record_fields.len) {
                    const field = _.record_fields[i];
                    const r2 = s.recordValueBegin(field.tag, field.label);
                    if (!r2.ok) return r2;
                    const r3 = field.value.streamTo(s);
                    if (!r3.ok) return r3;
                    const r4 = s.recordValueEnd(field.tag, field.label);
                    if (!r4.ok) return r4;
                    i += 1;
                }
                return s.recordEnd(_.tag_val, _.label_val, _.index_val);
            },
            ValueKind.Tuple => {
                const r1 = s.tupleBegin(_.tag_val, _.label_val, _.index_val, _.seq_items.len);
                if (!r1.ok) return r1;
                let i: usize = 0;
                while (i < _.seq_items.len) {
                    const idx = Index.offset(i);
                    const r2 = s.tupleValueBegin(null, idx);
                    if (!r2.ok) return r2;
                    const r3 = _.seq_items[i].streamTo(s);
                    if (!r3.ok) return r3;
                    const r4 = s.tupleValueEnd(null, idx);
                    if (!r4.ok) return r4;
                    i += 1;
                }
                return s.tupleEnd(_.tag_val, _.label_val, _.index_val);
            },
            ValueKind.EnumVariant => {
                const r1 = s.enumBegin(_.tag_val, _.label_val, null);
                if (!r1.ok) return r1;
                const vlabel: Label? = if (_.text_val.len > 0) Label.ident(_.text_val) else null;
                if (_.inner != null) {
                    const r2 = s.taggedBegin(null, vlabel, _.index_val);
                    if (!r2.ok) return r2;
                    const r3 = _.inner.?.streamTo(s);
                    if (!r3.ok) return r3;
                    const r4 = s.taggedEnd(null, vlabel, _.index_val);
                    if (!r4.ok) return r4;
                } else {
                    const r2 = s.emitTag(null, vlabel, _.index_val);
                    if (!r2.ok) return r2;
                }
                return s.enumEnd(_.tag_val, _.label_val, null);
            },
        }
    }
}

// ============================================================================
// Direct Primitive & Data-Type Streaming Helpers (src/data/*.rs)
// ============================================================================

/// Stream a `Null` value.
pub fn streamNull(s: *DynStream, _: Null): SvalResult {
    return s.emitNull();
}

/// Stream a `BinarySlice` with `CONSTANT_SIZE` hint when fixed-length.
pub fn streamBinarySlice(s: *DynStream, bin: BinarySlice): SvalResult {
    const r1 = s.binaryBegin(bin.len());
    if (!r1.ok) return r1;
    const r2 = s.binaryFragment(bin.asSlice());
    if (!r2.ok) return r2;
    return s.binaryEnd();
}

/// Stream a `BinarySlice` with `CONSTANT_SIZE` tag hint (like Rust `BinaryArray<N>`).
pub fn streamBinaryArray(s: *DynStream, bin: BinarySlice): SvalResult {
    const r0 = s.tagHint(CONSTANT_SIZE);
    if (!r0.ok) return r0;
    return streamBinarySlice(s, bin);
}

/// Stream an arbitrary-precision decimal `NumberStr` tagged with `tags::NUMBER`.
pub fn streamNumberStr(s: *DynStream, num: NumberStr): SvalResult {
    const text = num.asStr();
    const r1 = s.taggedBegin(NUMBER, null, null);
    if (!r1.ok) return r1;
    const r2 = s.textBegin(text.len);
    if (!r2.ok) return r2;
    const r3 = s.textFragment(text);
    if (!r3.ok) return r3;
    const r4 = s.textEnd();
    if (!r4.ok) return r4;
    return s.taggedEnd(NUMBER, null, null);
}

/// Stream a `usize` array/slice of `i64` values as a sequence.
pub fn streamI64Slice(s: *DynStream, items: []const i64): SvalResult {
    const r1 = s.seqBegin(items.len);
    if (!r1.ok) return r1;
    let i: usize = 0;
    while (i < items.len) {
        const r2 = s.seqValueBegin();
        if (!r2.ok) return r2;
        const r3 = s.emitI64(items[i]);
        if (!r3.ok) return r3;
        const r4 = s.seqValueEnd();
        if (!r4.ok) return r4;
        i += 1;
    }
    return s.seqEnd();
}

/// Stream a slice of strings as a sequence.
pub fn streamStrSlice(s: *DynStream, items: []const []const u8): SvalResult {
    const r1 = s.seqBegin(items.len);
    if (!r1.ok) return r1;
    let i: usize = 0;
    while (i < items.len) {
        const r2 = s.seqValueBegin();
        if (!r2.ok) return r2;
        const r3 = s.text(items[i]);
        if (!r3.ok) return r3;
        const r4 = s.seqValueEnd();
        if (!r4.ok) return r4;
        i += 1;
    }
    return s.seqEnd();
}

/// Stream a string-to-string slice of key-value pairs as a map.
pub struct StrMapPair {
    pub key: []const u8,
    pub value: []const u8,
}

pub fn streamStrMap(s: *DynStream, pairs: []const StrMapPair): SvalResult {
    const r1 = s.mapBegin(pairs.len);
    if (!r1.ok) return r1;
    let i: usize = 0;
    while (i < pairs.len) {
        const r2 = s.mapKeyBegin();
        if (!r2.ok) return r2;
        const r3 = s.text(pairs[i].key);
        if (!r3.ok) return r3;
        const r4 = s.mapKeyEnd();
        if (!r4.ok) return r4;
        const r5 = s.mapValueBegin();
        if (!r5.ok) return r5;
        const r6 = s.text(pairs[i].value);
        if (!r6.ok) return r6;
        const r7 = s.mapValueEnd();
        if (!r7.ok) return r7;
        i += 1;
    }
    return s.mapEnd();
}

/// Stream a `VALUE_IDENT`-labeled record of string fields.
pub fn streamStrRecord(s: *DynStream, name: []const u8, fields: []const StrMapPair): SvalResult {
    const rec_label = Label.ident(name);
    const r1 = s.recordBegin(null, rec_label, null, fields.len);
    if (!r1.ok) return r1;
    let i: usize = 0;
    while (i < fields.len) {
        const flabel = Label.ident(fields[i].key);
        const r2 = s.recordValueBegin(null, flabel);
        if (!r2.ok) return r2;
        const r3 = s.text(fields[i].value);
        if (!r3.ok) return r3;
        const r4 = s.recordValueEnd(null, flabel);
        if (!r4.ok) return r4;
        i += 1;
    }
    return s.recordEnd(null, rec_label, null);
}
