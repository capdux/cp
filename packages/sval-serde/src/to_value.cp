// Forward `serde::Serialize` values / `SerdeEvent` streams to `sval::DynStream`.
// Ported 1:1 from crates.io/sval_serde@2.22.0 src/to_value.rs.

import {
    SvalError,
    SvalErrorKind,
    SvalResult,
    svalOk,
    svalErr,
    RUST_OPTION_NONE,
    RUST_OPTION_SOME,
    RUST_UNIT,
    Label,
    Index,
    DynStream,
} from "../../sval/src/index.cp";
import { encodeCodepoint } from "cap:utf8";
import { SerdeEventKind, SerdeEvent } from "./to_serialize.cp";

const std = @import("std");

/// Error raised when bridging `serde -> sval` (`sval_serde::to_value::Error`).
pub struct ToValueError {
    pub ok: bool,
    pub message: []const u8,

    pub static fn success(): ToValueError { return ToValueError { ok: true, message: "" }; }
    pub static fn custom(msg: []const u8): ToValueError { return ToValueError { ok: false, message: msg }; }
    pub fn toSvalError(): SvalError {
        if (_.ok) return SvalError.ok();
        return SvalError.make(SvalErrorKind.Custom, _.message);
    }
    pub static fn fromSvalResult(res: SvalResult): ToValueError {
        if (res.isOk()) return ToValueError.success();
        return ToValueError.custom("sval stream error");
    }
}

/// Discriminant for an owned `SerdeValue` node representing the complete Serde data model.
pub enum SerdeValueKind {
    Bool, I8, I16, I32, I64, I128, U8, U16, U32, U64, U128, F32, F64, Char, Str, Bytes,
    None, Some, Unit, UnitStruct, UnitVariant, NewtypeStruct, NewtypeVariant,
    Seq, Tuple, TupleStruct, TupleVariant, Map, Struct, StructVariant,
}

/// Named field entry for `SerdeValue` structs and struct variants.
pub struct SerdeField {
    pub name: []const u8,
    pub value: *const SerdeValue,
}

/// Key-value pair entry for `SerdeValue` maps.
pub struct SerdeMapEntry {
    pub key: *const SerdeValue,
    pub value: *const SerdeValue,
}

const EMPTY_SERDE_VALUES: [0]SerdeValue = [];
const EMPTY_SERDE_FIELDS: [0]SerdeField = [];
const EMPTY_SERDE_MAP_ENTRIES: [0]SerdeMapEntry = [];

/// Structured representation of any `serde::Serialize` value for streaming into `sval`.
pub struct SerdeValue {
    pub kind: SerdeValueKind,
    pub bool_val: bool,
    pub i128_val: i128,
    pub u128_val: u128,
    pub f32_val: f32,
    pub f64_val: f64,
    pub char_val: u21,
    pub str_val: []const u8,
    pub bytes_val: []const u8,
    pub name: []const u8,
    pub variant: []const u8,
    pub variant_index: u32,
    pub inner: (*const SerdeValue)?,
    pub items: []const SerdeValue,
    pub fields: []const SerdeField,
    pub map_entries: []const SerdeMapEntry,

    pub static fn empty(kind: SerdeValueKind): SerdeValue {
        return SerdeValue {
            kind: kind,
            bool_val: false,
            i128_val: 0,
            u128_val: 0,
            f32_val: 0.0,
            f64_val: 0.0,
            char_val: 0,
            str_val: "",
            bytes_val: "",
            name: "",
            variant: "",
            variant_index: 0,
            inner: null,
            items: EMPTY_SERDE_VALUES[0..],
            fields: EMPTY_SERDE_FIELDS[0..],
            map_entries: EMPTY_SERDE_MAP_ENTRIES[0..],
        };
    }

    pub static fn makeBool(v: bool): SerdeValue { let s = SerdeValue.empty(SerdeValueKind.Bool); s.bool_val = v; return s; }
    pub static fn makeI8(v: i8): SerdeValue { let s = SerdeValue.empty(SerdeValueKind.I8); s.i128_val = @as(i128, v); return s; }
    pub static fn makeI16(v: i16): SerdeValue { let s = SerdeValue.empty(SerdeValueKind.I16); s.i128_val = @as(i128, v); return s; }
    pub static fn makeI32(v: i32): SerdeValue { let s = SerdeValue.empty(SerdeValueKind.I32); s.i128_val = @as(i128, v); return s; }
    pub static fn makeI64(v: i64): SerdeValue { let s = SerdeValue.empty(SerdeValueKind.I64); s.i128_val = @as(i128, v); return s; }
    pub static fn makeI128(v: i128): SerdeValue { let s = SerdeValue.empty(SerdeValueKind.I128); s.i128_val = v; return s; }
    pub static fn makeU8(v: u8): SerdeValue { let s = SerdeValue.empty(SerdeValueKind.U8); s.u128_val = @as(u128, v); return s; }
    pub static fn makeU16(v: u16): SerdeValue { let s = SerdeValue.empty(SerdeValueKind.U16); s.u128_val = @as(u128, v); return s; }
    pub static fn makeU32(v: u32): SerdeValue { let s = SerdeValue.empty(SerdeValueKind.U32); s.u128_val = @as(u128, v); return s; }
    pub static fn makeU64(v: u64): SerdeValue { let s = SerdeValue.empty(SerdeValueKind.U64); s.u128_val = @as(u128, v); return s; }
    pub static fn makeU128(v: u128): SerdeValue { let s = SerdeValue.empty(SerdeValueKind.U128); s.u128_val = v; return s; }
    pub static fn makeF32(v: f32): SerdeValue { let s = SerdeValue.empty(SerdeValueKind.F32); s.f32_val = v; return s; }
    pub static fn makeF64(v: f64): SerdeValue { let s = SerdeValue.empty(SerdeValueKind.F64); s.f64_val = v; return s; }
    pub static fn makeChar(c: u21): SerdeValue { let s = SerdeValue.empty(SerdeValueKind.Char); s.char_val = c; return s; }
    pub static fn makeStr(v: []const u8): SerdeValue { let s = SerdeValue.empty(SerdeValueKind.Str); s.str_val = v; return s; }
    pub static fn makeBytes(b: []const u8): SerdeValue { let s = SerdeValue.empty(SerdeValueKind.Bytes); s.bytes_val = b; return s; }
    pub static fn makeNone(): SerdeValue { return SerdeValue.empty(SerdeValueKind.None); }
    pub static fn makeSome(inner: *const SerdeValue): SerdeValue { let s = SerdeValue.empty(SerdeValueKind.Some); s.inner = inner; return s; }
    pub static fn makeUnit(): SerdeValue { return SerdeValue.empty(SerdeValueKind.Unit); }
    pub static fn makeUnitStruct(name: []const u8): SerdeValue { let s = SerdeValue.empty(SerdeValueKind.UnitStruct); s.name = name; return s; }
    pub static fn makeUnitVariant(name: []const u8, idx: u32, variant: []const u8): SerdeValue {
        let s = SerdeValue.empty(SerdeValueKind.UnitVariant);
        s.name = name;
        s.variant_index = idx;
        s.variant = variant;
        return s;
    }
    pub static fn makeNewtypeStruct(name: []const u8, inner: *const SerdeValue): SerdeValue {
        let s = SerdeValue.empty(SerdeValueKind.NewtypeStruct);
        s.name = name;
        s.inner = inner;
        return s;
    }
    pub static fn makeNewtypeVariant(name: []const u8, idx: u32, variant: []const u8, inner: *const SerdeValue): SerdeValue {
        let s = SerdeValue.empty(SerdeValueKind.NewtypeVariant);
        s.name = name;
        s.variant_index = idx;
        s.variant = variant;
        s.inner = inner;
        return s;
    }
    pub static fn makeSeq(items: []const SerdeValue): SerdeValue { let s = SerdeValue.empty(SerdeValueKind.Seq); s.items = items; return s; }
    pub static fn makeTuple(items: []const SerdeValue): SerdeValue { let s = SerdeValue.empty(SerdeValueKind.Tuple); s.items = items; return s; }
    pub static fn makeTupleStruct(name: []const u8, items: []const SerdeValue): SerdeValue {
        let s = SerdeValue.empty(SerdeValueKind.TupleStruct);
        s.name = name;
        s.items = items;
        return s;
    }
    pub static fn makeTupleVariant(name: []const u8, idx: u32, variant: []const u8, items: []const SerdeValue): SerdeValue {
        let s = SerdeValue.empty(SerdeValueKind.TupleVariant);
        s.name = name;
        s.variant_index = idx;
        s.variant = variant;
        s.items = items;
        return s;
    }
    pub static fn makeMap(entries: []const SerdeMapEntry): SerdeValue { let s = SerdeValue.empty(SerdeValueKind.Map); s.map_entries = entries; return s; }
    pub static fn makeStruct(name: []const u8, fields: []const SerdeField): SerdeValue {
        let s = SerdeValue.empty(SerdeValueKind.Struct);
        s.name = name;
        s.fields = fields;
        return s;
    }
    pub static fn makeStructVariant(name: []const u8, idx: u32, variant: []const u8, fields: []const SerdeField): SerdeValue {
        let s = SerdeValue.empty(SerdeValueKind.StructVariant);
        s.name = name;
        s.variant_index = idx;
        s.variant = variant;
        s.fields = fields;
        return s;
    }
}

/// Helper matching `sval_serde::to_value::StreamTuple` for emitting tuple / tuple-struct elements.
pub struct StreamTuple {
    pub dst: *DynStream,
    pub name: ([]const u8)?,
    pub index: usize,

    pub static fn begin(s: *DynStream, name: ([]const u8)?, len: usize?): !StreamTuple {
        const lbl: Label? = if (name != null) Label.init(name.?) else null;
        const r = s.tupleBegin(null, lbl, null, len);
        if (!r.isOk()) return error.SvalStreamFailed;
        return StreamTuple { dst: s, name: name, index: 0 };
    }

    pub fn serializeElement(*_, v: SerdeValue): SvalResult {
        const idx = Index.fromUsize(_.index);
        _.index += 1;
        let r = _.dst.tupleValueBegin(null, idx);
        if (!r.isOk()) return r;
        r = stream(_.dst, v);
        if (!r.isOk()) return r;
        return _.dst.tupleValueEnd(null, idx);
    }

    pub fn end(*_): SvalResult {
        const lbl: Label? = if (_.name != null) Label.init(_.name.?) else null;
        return _.dst.tupleEnd(null, lbl, null);
    }
}

/// Helper matching `sval_serde::to_value::StreamTupleVariant`.
pub struct StreamTupleVariant {
    pub dst: *DynStream,
    pub name: []const u8,
    pub variant: []const u8,
    pub variant_index: u32,
    pub index: usize,

    pub static fn begin(s: *DynStream, name: []const u8, idx: u32, variant: []const u8, len: usize?): !StreamTupleVariant {
        let r = s.enumBegin(null, Label.init(name), null);
        if (!r.isOk()) return error.SvalStreamFailed;
        r = s.tupleBegin(null, Label.init(variant), Index.fromI64(@as(i64, idx)), len);
        if (!r.isOk()) return error.SvalStreamFailed;
        return StreamTupleVariant { dst: s, name: name, variant: variant, variant_index: idx, index: 0 };
    }

    pub fn serializeField(*_, v: SerdeValue): SvalResult {
        const idx = Index.fromUsize(_.index);
        _.index += 1;
        let r = _.dst.tupleValueBegin(null, idx);
        if (!r.isOk()) return r;
        r = stream(_.dst, v);
        if (!r.isOk()) return r;
        return _.dst.tupleValueEnd(null, idx);
    }

    pub fn end(*_): SvalResult {
        let r = _.dst.tupleEnd(null, Label.init(_.variant), Index.fromI64(@as(i64, _.variant_index)));
        if (!r.isOk()) return r;
        return _.dst.enumEnd(null, Label.init(_.name), null);
    }
}

/// Helper matching `sval_serde::to_value::StreamRecord` for emitting struct fields.
pub struct StreamRecord {
    pub dst: *DynStream,
    pub name: []const u8,

    pub static fn begin(s: *DynStream, name: []const u8, len: usize?): !StreamRecord {
        const r = s.recordBegin(null, Label.init(name), null, len);
        if (!r.isOk()) return error.SvalStreamFailed;
        return StreamRecord { dst: s, name: name };
    }

    pub fn serializeField(*_, key: []const u8, v: SerdeValue): SvalResult {
        const lbl = Label.init(key);
        let r = _.dst.recordValueBegin(null, lbl);
        if (!r.isOk()) return r;
        r = stream(_.dst, v);
        if (!r.isOk()) return r;
        return _.dst.recordValueEnd(null, lbl);
    }

    pub fn end(*_): SvalResult {
        return _.dst.recordEnd(null, Label.init(_.name), null);
    }
}

/// Helper matching `sval_serde::to_value::StreamRecordVariant`.
pub struct StreamRecordVariant {
    pub dst: *DynStream,
    pub name: []const u8,
    pub variant: []const u8,
    pub variant_index: u32,

    pub static fn begin(s: *DynStream, name: []const u8, idx: u32, variant: []const u8, len: usize?): !StreamRecordVariant {
        let r = s.enumBegin(null, Label.init(name), null);
        if (!r.isOk()) return error.SvalStreamFailed;
        r = s.recordBegin(null, Label.init(variant), Index.fromI64(@as(i64, idx)), len);
        if (!r.isOk()) return error.SvalStreamFailed;
        return StreamRecordVariant { dst: s, name: name, variant: variant, variant_index: idx };
    }

    pub fn serializeField(*_, key: []const u8, v: SerdeValue): SvalResult {
        const lbl = Label.init(key);
        let r = _.dst.recordValueBegin(null, lbl);
        if (!r.isOk()) return r;
        r = stream(_.dst, v);
        if (!r.isOk()) return r;
        return _.dst.recordValueEnd(null, lbl);
    }

    pub fn end(*_): SvalResult {
        let r = _.dst.recordEnd(null, Label.init(_.variant), Index.fromI64(@as(i64, _.variant_index)));
        if (!r.isOk()) return r;
        return _.dst.enumEnd(null, Label.init(_.name), null);
    }
}

/// Wrapper around a `SerdeValue` that streams it as an `sval` value (`sval_serde::ToValue`).
pub struct ToValue {
    pub value: SerdeValue,

    pub static fn init(value: SerdeValue): ToValue { return ToValue { value: value }; }
    pub fn streamTo(s: *DynStream): SvalResult { return stream(s, _.value); }
}

const ASCII_TABLE: []const u8 =
    "\x00\x01\x02\x03\x04\x05\x06\x07\x08\x09\x0a\x0b\x0c\x0d\x0e\x0f" ++
    "\x10\x11\x12\x13\x14\x15\x16\x17\x18\x19\x1a\x1b\x1c\x1d\x1e\x1f" ++
    " !\"#$%&'()*+,-./0123456789:;<=>?" ++
    "@ABCDEFGHIJKLMNOPQRSTUVWXYZ[\\]^_" ++
    "`abcdefghijklmnopqrstuvwxyz{|}~\x7f";

/// Stream any `SerdeValue` into an `sval::DynStream` (`sval_serde::stream`).
pub fn stream(s: *DynStream, value: SerdeValue): SvalResult {
    switch (value.kind) {
        SerdeValueKind.Bool => return s.emitBool(value.bool_val),
        SerdeValueKind.I8 => return s.emitI8(@truncate(value.i128_val)),
        SerdeValueKind.I16 => return s.emitI16(@truncate(value.i128_val)),
        SerdeValueKind.I32 => return s.emitI32(@truncate(value.i128_val)),
        SerdeValueKind.I64 => return s.emitI64(@truncate(value.i128_val)),
        SerdeValueKind.I128 => return s.emitI128(value.i128_val),
        SerdeValueKind.U8 => return s.emitU8(@truncate(value.u128_val)),
        SerdeValueKind.U16 => return s.emitU16(@truncate(value.u128_val)),
        SerdeValueKind.U32 => return s.emitU32(@truncate(value.u128_val)),
        SerdeValueKind.U64 => return s.emitU64(@truncate(value.u128_val)),
        SerdeValueKind.U128 => return s.emitU128(value.u128_val),
        SerdeValueKind.F32 => return s.emitF32(value.f32_val),
        SerdeValueKind.F64 => return s.emitF64(value.f64_val),
        SerdeValueKind.Char => {
            if (value.char_val < 128) {
                const idx: usize = @intCast(value.char_val);
                let r = s.textBegin(1);
                if (!r.isOk()) return r;
                r = s.textFragment(ASCII_TABLE[idx .. idx + 1]);
                if (!r.isOk()) return r;
                return s.textEnd();
            }
            let buf: [4]u8 = [0, 0, 0, 0];
            const n = encodeCodepoint(value.char_val, buf[0..]);
            let r = s.textBegin(n);
            if (!r.isOk()) return r;
            r = s.textFragmentComputed(buf[0..n]);
            if (!r.isOk()) return r;
            return s.textEnd();
        },
        SerdeValueKind.Str => {
            let r = s.textBegin(value.str_val.len);
            if (!r.isOk()) return r;
            r = s.textFragment(value.str_val);
            if (!r.isOk()) return r;
            return s.textEnd();
        },
        SerdeValueKind.Bytes => {
            let r = s.binaryBegin(value.bytes_val.len);
            if (!r.isOk()) return r;
            r = s.binaryFragment(value.bytes_val);
            if (!r.isOk()) return r;
            return s.binaryEnd();
        },
        SerdeValueKind.None => return s.emitTag(RUST_OPTION_NONE, Label.init("None"), Index.fromI64(0)),
        SerdeValueKind.Some => {
            let r = s.taggedBegin(RUST_OPTION_SOME, Label.init("Some"), Index.fromI64(1));
            if (!r.isOk()) return r;
            if (value.inner != null) {
                r = stream(s, value.inner.?.*);
                if (!r.isOk()) return r;
            }
            return s.taggedEnd(RUST_OPTION_SOME, Label.init("Some"), Index.fromI64(1));
        },
        SerdeValueKind.Unit => return s.emitTag(RUST_UNIT, null, null),
        SerdeValueKind.UnitStruct => return s.emitTag(RUST_UNIT, Label.init(value.name), null),
        SerdeValueKind.UnitVariant => {
            let r = s.enumBegin(null, Label.init(value.name), null);
            if (!r.isOk()) return r;
            r = s.emitTag(RUST_UNIT, Label.init(value.variant), Index.fromI64(@as(i64, value.variant_index)));
            if (!r.isOk()) return r;
            return s.enumEnd(null, Label.init(value.name), null);
        },
        SerdeValueKind.NewtypeStruct => {
            const lbl = Label.init(value.name);
            let r = s.taggedBegin(null, lbl, null);
            if (!r.isOk()) return r;
            if (value.inner != null) {
                r = stream(s, value.inner.?.*);
                if (!r.isOk()) return r;
            }
            return s.taggedEnd(null, lbl, null);
        },
        SerdeValueKind.NewtypeVariant => {
            const elbl = Label.init(value.name);
            const vlbl = Label.init(value.variant);
            const vidx = Index.fromI64(@as(i64, value.variant_index));
            let r = s.enumBegin(null, elbl, null);
            if (!r.isOk()) return r;
            r = s.taggedBegin(null, vlbl, vidx);
            if (!r.isOk()) return r;
            if (value.inner != null) {
                r = stream(s, value.inner.?.*);
                if (!r.isOk()) return r;
            }
            r = s.taggedEnd(null, vlbl, vidx);
            if (!r.isOk()) return r;
            return s.enumEnd(null, elbl, null);
        },
        SerdeValueKind.Seq => {
            let r = s.seqBegin(value.items.len);
            if (!r.isOk()) return r;
            for (item of value.items) {
                r = s.seqValueBegin();
                if (!r.isOk()) return r;
                r = stream(s, item);
                if (!r.isOk()) return r;
                r = s.seqValueEnd();
                if (!r.isOk()) return r;
            }
            return s.seqEnd();
        },
        SerdeValueKind.Tuple => {
            let tup = StreamTuple.begin(s, null, value.items.len) catch return svalErr();
            for (item of value.items) {
                const r = tup.serializeElement(item);
                if (!r.isOk()) return r;
            }
            return tup.end();
        },
        SerdeValueKind.TupleStruct => {
            let tup = StreamTuple.begin(s, value.name, value.items.len) catch return svalErr();
            for (item of value.items) {
                const r = tup.serializeElement(item);
                if (!r.isOk()) return r;
            }
            return tup.end();
        },
        SerdeValueKind.TupleVariant => {
            let tv = StreamTupleVariant.begin(s, value.name, value.variant_index, value.variant, value.items.len) catch return svalErr();
            for (item of value.items) {
                const r = tv.serializeField(item);
                if (!r.isOk()) return r;
            }
            return tv.end();
        },
        SerdeValueKind.Map => {
            let r = s.mapBegin(value.map_entries.len);
            if (!r.isOk()) return r;
            for (entry of value.map_entries) {
                r = s.mapKeyBegin();
                if (!r.isOk()) return r;
                r = stream(s, entry.key.*);
                if (!r.isOk()) return r;
                r = s.mapKeyEnd();
                if (!r.isOk()) return r;
                r = s.mapValueBegin();
                if (!r.isOk()) return r;
                r = stream(s, entry.value.*);
                if (!r.isOk()) return r;
                r = s.mapValueEnd();
                if (!r.isOk()) return r;
            }
            return s.mapEnd();
        },
        SerdeValueKind.Struct => {
            let rec = StreamRecord.begin(s, value.name, value.fields.len) catch return svalErr();
            for (f of value.fields) {
                const r = rec.serializeField(f.name, f.value.*);
                if (!r.isOk()) return r;
            }
            return rec.end();
        },
        SerdeValueKind.StructVariant => {
            let rv = StreamRecordVariant.begin(s, value.name, value.variant_index, value.variant, value.fields.len) catch return svalErr();
            for (f of value.fields) {
                const r = rv.serializeField(f.name, f.value.*);
                if (!r.isOk()) return r;
            }
            return rv.end();
        },
    }
}

/// Replay a flat `SerdeEvent` slice back into an `sval::DynStream`.
pub fn streamEvents(s: *DynStream, events: []const SerdeEvent): SvalResult {
    for (ev of events) {
        let r = svalOk();
        switch (ev.kind) {
            SerdeEventKind.Bool => r = s.emitBool(ev.bool_val),
            SerdeEventKind.I8 => r = s.emitI8(@truncate(ev.i128_val)),
            SerdeEventKind.I16 => r = s.emitI16(@truncate(ev.i128_val)),
            SerdeEventKind.I32 => r = s.emitI32(@truncate(ev.i128_val)),
            SerdeEventKind.I64 => r = s.emitI64(@truncate(ev.i128_val)),
            SerdeEventKind.I128 => r = s.emitI128(ev.i128_val),
            SerdeEventKind.U8 => r = s.emitU8(@truncate(ev.u128_val)),
            SerdeEventKind.U16 => r = s.emitU16(@truncate(ev.u128_val)),
            SerdeEventKind.U32 => r = s.emitU32(@truncate(ev.u128_val)),
            SerdeEventKind.U64 => r = s.emitU64(@truncate(ev.u128_val)),
            SerdeEventKind.U128 => r = s.emitU128(ev.u128_val),
            SerdeEventKind.F32 => r = s.emitF32(ev.f32_val),
            SerdeEventKind.F64 => r = s.emitF64(ev.f64_val),
            SerdeEventKind.Char => {
                let buf: [4]u8 = [0, 0, 0, 0];
                const n = encodeCodepoint(ev.char_val, buf[0..]);
                r = s.textBegin(n);
                if (r.isOk()) r = s.textFragmentComputed(buf[0..n]);
                if (r.isOk()) r = s.textEnd();
            },
            SerdeEventKind.Str => {
                r = s.textBegin(ev.str_val.len);
                if (r.isOk()) r = s.textFragment(ev.str_val);
                if (r.isOk()) r = s.textEnd();
            },
            SerdeEventKind.Bytes => {
                r = s.binaryBegin(ev.bytes_val.len);
                if (r.isOk()) r = s.binaryFragment(ev.bytes_val);
                if (r.isOk()) r = s.binaryEnd();
            },
            SerdeEventKind.None => r = s.emitTag(RUST_OPTION_NONE, Label.init("None"), Index.fromI64(0)),
            SerdeEventKind.SomeBegin => r = s.taggedBegin(RUST_OPTION_SOME, Label.init("Some"), Index.fromI64(1)),
            SerdeEventKind.SomeEnd => r = s.taggedEnd(RUST_OPTION_SOME, Label.init("Some"), Index.fromI64(1)),
            SerdeEventKind.Unit => r = s.emitTag(RUST_UNIT, null, null),
            SerdeEventKind.UnitStruct => r = s.emitTag(RUST_UNIT, Label.init(ev.name), null),
            SerdeEventKind.UnitVariant => {
                r = s.enumBegin(null, Label.init(ev.name), null);
                if (r.isOk()) r = s.emitTag(RUST_UNIT, Label.init(ev.variant), Index.fromI64(@as(i64, ev.variant_index)));
                if (r.isOk()) r = s.enumEnd(null, Label.init(ev.name), null);
            },
            SerdeEventKind.NewtypeStructBegin => r = s.taggedBegin(null, Label.init(ev.name), null),
            SerdeEventKind.NewtypeStructEnd => r = s.taggedEnd(null, null, null),
            SerdeEventKind.NewtypeVariantBegin => {
                r = s.enumBegin(null, Label.init(ev.name), null);
                if (r.isOk()) r = s.taggedBegin(null, Label.init(ev.variant), Index.fromI64(@as(i64, ev.variant_index)));
            },
            SerdeEventKind.NewtypeVariantEnd => {
                r = s.taggedEnd(null, null, null);
                if (r.isOk()) r = s.enumEnd(null, null, null);
            },
            SerdeEventKind.SeqBegin => r = s.seqBegin(ev.len_hint),
            SerdeEventKind.SeqEnd => r = s.seqEnd(),
            SerdeEventKind.TupleBegin => r = s.tupleBegin(null, null, null, ev.len_hint),
            SerdeEventKind.TupleEnd => r = s.tupleEnd(null, null, null),
            SerdeEventKind.TupleStructBegin => r = s.tupleBegin(null, Label.init(ev.name), null, ev.len_hint),
            SerdeEventKind.TupleStructEnd => r = s.tupleEnd(null, null, null),
            SerdeEventKind.TupleVariantBegin => {
                r = s.enumBegin(null, Label.init(ev.name), null);
                if (r.isOk()) r = s.tupleBegin(null, Label.init(ev.variant), Index.fromI64(@as(i64, ev.variant_index)), ev.len_hint);
            },
            SerdeEventKind.TupleVariantEnd => {
                r = s.tupleEnd(null, null, null);
                if (r.isOk()) r = s.enumEnd(null, null, null);
            },
            SerdeEventKind.MapBegin => r = s.mapBegin(ev.len_hint),
            SerdeEventKind.MapKeyBegin => r = s.mapKeyBegin(),
            SerdeEventKind.MapValueBegin => r = s.mapValueBegin(),
            SerdeEventKind.MapEnd => r = s.mapEnd(),
            SerdeEventKind.StructBegin => r = s.recordBegin(null, Label.init(ev.name), null, ev.len_hint),
            SerdeEventKind.StructField => r = s.recordValueBegin(null, Label.init(ev.field_name)),
            SerdeEventKind.StructEnd => r = s.recordEnd(null, null, null),
            SerdeEventKind.StructVariantBegin => {
                r = s.enumBegin(null, Label.init(ev.name), null);
                if (r.isOk()) r = s.recordBegin(null, Label.init(ev.variant), Index.fromI64(@as(i64, ev.variant_index)), ev.len_hint);
            },
            SerdeEventKind.StructVariantField => r = s.recordValueBegin(null, Label.init(ev.field_name)),
            SerdeEventKind.StructVariantEnd => {
                r = s.recordEnd(null, null, null);
                if (r.isOk()) r = s.enumEnd(null, null, null);
            },
        }
        if (!r.isOk()) return r;
    }
    return svalOk();
}
