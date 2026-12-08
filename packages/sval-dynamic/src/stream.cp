// Object-safe type-erased `sval::Stream` (`DynamicStream`, `StreamVTable`, `ErasedStream`).
// Ported 1:1 from crates.io/sval_dynamic@2.22.0 src/stream.rs.

import {
    SvalResult,
    svalOk,
    Tag,
    Label,
    Index,
    Token,
    TokenKind,
    StreamCaps,
    DynStream,
} from "../../sval/src/index.cp";
import { DynValue } from "./value.cp";

/// Callback signatures for all 47 methods of `sval_dynamic::stream::private::DispatchStream`.
pub type DispatchValueComputedFn = fn(ctx: *anyopaque, val: DynValue): SvalResult;
pub type DispatchNullFn = fn(ctx: *anyopaque): SvalResult;
pub type DispatchU8Fn = fn(ctx: *anyopaque, val: u8): SvalResult;
pub type DispatchU16Fn = fn(ctx: *anyopaque, val: u16): SvalResult;
pub type DispatchU32Fn = fn(ctx: *anyopaque, val: u32): SvalResult;
pub type DispatchU64Fn = fn(ctx: *anyopaque, val: u64): SvalResult;
pub type DispatchU128Fn = fn(ctx: *anyopaque, val: u128): SvalResult;
pub type DispatchI8Fn = fn(ctx: *anyopaque, val: i8): SvalResult;
pub type DispatchI16Fn = fn(ctx: *anyopaque, val: i16): SvalResult;
pub type DispatchI32Fn = fn(ctx: *anyopaque, val: i32): SvalResult;
pub type DispatchI64Fn = fn(ctx: *anyopaque, val: i64): SvalResult;
pub type DispatchI128Fn = fn(ctx: *anyopaque, val: i128): SvalResult;
pub type DispatchF32Fn = fn(ctx: *anyopaque, val: f32): SvalResult;
pub type DispatchF64Fn = fn(ctx: *anyopaque, val: f64): SvalResult;
pub type DispatchBoolFn = fn(ctx: *anyopaque, val: bool): SvalResult;
pub type DispatchOptLenFn = fn(ctx: *anyopaque, num: usize?): SvalResult;
pub type DispatchUnitFn = fn(ctx: *anyopaque): SvalResult;
pub type DispatchSliceFn = fn(ctx: *anyopaque, fragment: []const u8): SvalResult;
pub type DispatchTagMetaFn = fn(ctx: *anyopaque, t: Tag?, l: Label?, idx: Index?): SvalResult;
pub type DispatchTagHintFn = fn(ctx: *anyopaque, t: Tag): SvalResult;
pub type DispatchContainerBeginFn = fn(ctx: *anyopaque, t: Tag?, l: Label?, idx: Index?, num_entries: usize?): SvalResult;
pub type DispatchRecordFieldFn = fn(ctx: *anyopaque, t: Tag?, l: Label): SvalResult;
pub type DispatchTupleFieldFn = fn(ctx: *anyopaque, t: Tag?, idx: Index): SvalResult;
pub type DispatchRecordTupleFieldFn = fn(ctx: *anyopaque, t: Tag?, l: Label, idx: Index): SvalResult;

/// Full vtable for an object-safe `sval::Stream`.
pub struct StreamVTable {
    pub dispatch_value_computed: DispatchValueComputedFn,
    pub dispatch_null: DispatchNullFn,
    pub dispatch_u8: DispatchU8Fn,
    pub dispatch_u16: DispatchU16Fn,
    pub dispatch_u32: DispatchU32Fn,
    pub dispatch_u64: DispatchU64Fn,
    pub dispatch_u128: DispatchU128Fn,
    pub dispatch_i8: DispatchI8Fn,
    pub dispatch_i16: DispatchI16Fn,
    pub dispatch_i32: DispatchI32Fn,
    pub dispatch_i64: DispatchI64Fn,
    pub dispatch_i128: DispatchI128Fn,
    pub dispatch_f32: DispatchF32Fn,
    pub dispatch_f64: DispatchF64Fn,
    pub dispatch_bool: DispatchBoolFn,
    pub dispatch_text_begin: DispatchOptLenFn,
    pub dispatch_text_end: DispatchUnitFn,
    pub dispatch_text_fragment: DispatchSliceFn,
    pub dispatch_text_fragment_computed: DispatchSliceFn,
    pub dispatch_binary_begin: DispatchOptLenFn,
    pub dispatch_binary_end: DispatchUnitFn,
    pub dispatch_binary_fragment: DispatchSliceFn,
    pub dispatch_binary_fragment_computed: DispatchSliceFn,
    pub dispatch_map_begin: DispatchOptLenFn,
    pub dispatch_map_end: DispatchUnitFn,
    pub dispatch_map_key_begin: DispatchUnitFn,
    pub dispatch_map_key_end: DispatchUnitFn,
    pub dispatch_map_value_begin: DispatchUnitFn,
    pub dispatch_map_value_end: DispatchUnitFn,
    pub dispatch_seq_begin: DispatchOptLenFn,
    pub dispatch_seq_end: DispatchUnitFn,
    pub dispatch_seq_value_begin: DispatchUnitFn,
    pub dispatch_seq_value_end: DispatchUnitFn,
    pub dispatch_tagged_begin: DispatchTagMetaFn,
    pub dispatch_tagged_end: DispatchTagMetaFn,
    pub dispatch_tag: DispatchTagMetaFn,
    pub dispatch_tag_hint: DispatchTagHintFn,
    pub dispatch_record_begin: DispatchContainerBeginFn,
    pub dispatch_record_value_begin: DispatchRecordFieldFn,
    pub dispatch_record_value_end: DispatchRecordFieldFn,
    pub dispatch_record_end: DispatchTagMetaFn,
    pub dispatch_tuple_begin: DispatchContainerBeginFn,
    pub dispatch_tuple_value_begin: DispatchTupleFieldFn,
    pub dispatch_tuple_value_end: DispatchTupleFieldFn,
    pub dispatch_tuple_end: DispatchTagMetaFn,
    pub dispatch_record_tuple_begin: DispatchContainerBeginFn,
    pub dispatch_record_tuple_value_begin: DispatchRecordTupleFieldFn,
    pub dispatch_record_tuple_value_end: DispatchRecordTupleFieldFn,
    pub dispatch_record_tuple_end: DispatchTagMetaFn,
    pub dispatch_enum_begin: DispatchTagMetaFn,
    pub dispatch_enum_end: DispatchTagMetaFn,
}

/// Object-safe wrapper around any `sval::Stream` (mirrors `dyn sval_dynamic::Stream<'sval>`).
pub struct DynamicStream {
    pub ctx: *anyopaque,
    pub vtable: *const StreamVTable,

    /// Construct a `DynamicStream` from a mutable context pointer and vtable.
    pub static fn init(ctx: *anyopaque, vtable: *const StreamVTable): DynamicStream {
        return DynamicStream {
            ctx: ctx,
            vtable: vtable,
        };
    }

    /// Wrap a concrete `sval::DynStream` pointer as a `DynamicStream`.
    pub static fn fromSvalStream(s: *DynStream): DynamicStream {
        return DynamicStream {
            ctx: unsafe { @ptrCast(s) },
            vtable: &SVAL_STREAM_VTABLE,
        };
    }

    /// Wrap this stream inside an `ErasedStream` marker (mirrors `EraseStream::erase_stream`).
    pub fn eraseStream(*_): ErasedStream {
        return ErasedStream { inner: _.* };
    }

    /// Obtain a `sval::DynStream` bridge that forwards every emitted token back through
    /// this `DynamicStream`'s vtable (mirrors `impl sval::Stream for dyn Stream`).
    pub fn asSvalStream(*_): DynStream {
        return DynStream.init(unsafe { @ptrCast(_) }, dynamicStreamBridgeEmit, StreamCaps.full());
    }

    /// Stream a computed `DynValue` through this dynamic stream.
    pub fn valueComputed(*_, val: DynValue): SvalResult {
        return _.vtable.dispatch_value_computed(_.ctx, val);
    }

    pub fn emitNull(*_): SvalResult {
        return _.vtable.dispatch_null(_.ctx);
    }

    pub fn emitU8(*_, val: u8): SvalResult {
        return _.vtable.dispatch_u8(_.ctx, val);
    }

    pub fn emitU16(*_, val: u16): SvalResult {
        return _.vtable.dispatch_u16(_.ctx, val);
    }

    pub fn emitU32(*_, val: u32): SvalResult {
        return _.vtable.dispatch_u32(_.ctx, val);
    }

    pub fn emitU64(*_, val: u64): SvalResult {
        return _.vtable.dispatch_u64(_.ctx, val);
    }

    pub fn emitU128(*_, val: u128): SvalResult {
        return _.vtable.dispatch_u128(_.ctx, val);
    }

    pub fn emitI8(*_, val: i8): SvalResult {
        return _.vtable.dispatch_i8(_.ctx, val);
    }

    pub fn emitI16(*_, val: i16): SvalResult {
        return _.vtable.dispatch_i16(_.ctx, val);
    }

    pub fn emitI32(*_, val: i32): SvalResult {
        return _.vtable.dispatch_i32(_.ctx, val);
    }

    pub fn emitI64(*_, val: i64): SvalResult {
        return _.vtable.dispatch_i64(_.ctx, val);
    }

    pub fn emitI128(*_, val: i128): SvalResult {
        return _.vtable.dispatch_i128(_.ctx, val);
    }

    pub fn emitF32(*_, val: f32): SvalResult {
        return _.vtable.dispatch_f32(_.ctx, val);
    }

    pub fn emitF64(*_, val: f64): SvalResult {
        return _.vtable.dispatch_f64(_.ctx, val);
    }

    pub fn emitBool(*_, val: bool): SvalResult {
        return _.vtable.dispatch_bool(_.ctx, val);
    }

    pub fn textBegin(*_, num_bytes: usize?): SvalResult {
        return _.vtable.dispatch_text_begin(_.ctx, num_bytes);
    }

    pub fn textEnd(*_): SvalResult {
        return _.vtable.dispatch_text_end(_.ctx);
    }

    pub fn textFragment(*_, fragment: []const u8): SvalResult {
        return _.vtable.dispatch_text_fragment(_.ctx, fragment);
    }

    pub fn textFragmentComputed(*_, fragment: []const u8): SvalResult {
        return _.vtable.dispatch_text_fragment_computed(_.ctx, fragment);
    }

    pub fn binaryBegin(*_, num_bytes: usize?): SvalResult {
        return _.vtable.dispatch_binary_begin(_.ctx, num_bytes);
    }

    pub fn binaryEnd(*_): SvalResult {
        return _.vtable.dispatch_binary_end(_.ctx);
    }

    pub fn binaryFragment(*_, fragment: []const u8): SvalResult {
        return _.vtable.dispatch_binary_fragment(_.ctx, fragment);
    }

    pub fn binaryFragmentComputed(*_, fragment: []const u8): SvalResult {
        return _.vtable.dispatch_binary_fragment_computed(_.ctx, fragment);
    }

    pub fn mapBegin(*_, num_entries_hint: usize?): SvalResult {
        return _.vtable.dispatch_map_begin(_.ctx, num_entries_hint);
    }

    pub fn mapEnd(*_): SvalResult {
        return _.vtable.dispatch_map_end(_.ctx);
    }

    pub fn mapKeyBegin(*_): SvalResult {
        return _.vtable.dispatch_map_key_begin(_.ctx);
    }

    pub fn mapKeyEnd(*_): SvalResult {
        return _.vtable.dispatch_map_key_end(_.ctx);
    }

    pub fn mapValueBegin(*_): SvalResult {
        return _.vtable.dispatch_map_value_begin(_.ctx);
    }

    pub fn mapValueEnd(*_): SvalResult {
        return _.vtable.dispatch_map_value_end(_.ctx);
    }

    pub fn seqBegin(*_, num_elems_hint: usize?): SvalResult {
        return _.vtable.dispatch_seq_begin(_.ctx, num_elems_hint);
    }

    pub fn seqEnd(*_): SvalResult {
        return _.vtable.dispatch_seq_end(_.ctx);
    }

    pub fn seqValueBegin(*_): SvalResult {
        return _.vtable.dispatch_seq_value_begin(_.ctx);
    }

    pub fn seqValueEnd(*_): SvalResult {
        return _.vtable.dispatch_seq_value_end(_.ctx);
    }

    pub fn taggedBegin(*_, t: Tag?, l: Label?, idx: Index?): SvalResult {
        return _.vtable.dispatch_tagged_begin(_.ctx, t, l, idx);
    }

    pub fn taggedEnd(*_, t: Tag?, l: Label?, idx: Index?): SvalResult {
        return _.vtable.dispatch_tagged_end(_.ctx, t, l, idx);
    }

    pub fn emitTag(*_, t: Tag?, l: Label?, idx: Index?): SvalResult {
        return _.vtable.dispatch_tag(_.ctx, t, l, idx);
    }

    pub fn tagHint(*_, t: Tag): SvalResult {
        return _.vtable.dispatch_tag_hint(_.ctx, t);
    }

    pub fn recordBegin(*_, t: Tag?, l: Label?, idx: Index?, num_entries: usize?): SvalResult {
        return _.vtable.dispatch_record_begin(_.ctx, t, l, idx, num_entries);
    }

    pub fn recordValueBegin(*_, t: Tag?, l: Label): SvalResult {
        return _.vtable.dispatch_record_value_begin(_.ctx, t, l);
    }

    pub fn recordValueEnd(*_, t: Tag?, l: Label): SvalResult {
        return _.vtable.dispatch_record_value_end(_.ctx, t, l);
    }

    pub fn recordEnd(*_, t: Tag?, l: Label?, idx: Index?): SvalResult {
        return _.vtable.dispatch_record_end(_.ctx, t, l, idx);
    }

    pub fn tupleBegin(*_, t: Tag?, l: Label?, idx: Index?, num_entries: usize?): SvalResult {
        return _.vtable.dispatch_tuple_begin(_.ctx, t, l, idx, num_entries);
    }

    pub fn tupleValueBegin(*_, t: Tag?, idx: Index): SvalResult {
        return _.vtable.dispatch_tuple_value_begin(_.ctx, t, idx);
    }

    pub fn tupleValueEnd(*_, t: Tag?, idx: Index): SvalResult {
        return _.vtable.dispatch_tuple_value_end(_.ctx, t, idx);
    }

    pub fn tupleEnd(*_, t: Tag?, l: Label?, idx: Index?): SvalResult {
        return _.vtable.dispatch_tuple_end(_.ctx, t, l, idx);
    }

    pub fn recordTupleBegin(*_, t: Tag?, l: Label?, idx: Index?, num_entries: usize?): SvalResult {
        return _.vtable.dispatch_record_tuple_begin(_.ctx, t, l, idx, num_entries);
    }

    pub fn recordTupleValueBegin(*_, t: Tag?, l: Label, idx: Index): SvalResult {
        return _.vtable.dispatch_record_tuple_value_begin(_.ctx, t, l, idx);
    }

    pub fn recordTupleValueEnd(*_, t: Tag?, l: Label, idx: Index): SvalResult {
        return _.vtable.dispatch_record_tuple_value_end(_.ctx, t, l, idx);
    }

    pub fn recordTupleEnd(*_, t: Tag?, l: Label?, idx: Index?): SvalResult {
        return _.vtable.dispatch_record_tuple_end(_.ctx, t, l, idx);
    }

    pub fn enumBegin(*_, t: Tag?, l: Label?, idx: Index?): SvalResult {
        return _.vtable.dispatch_enum_begin(_.ctx, t, l, idx);
    }

    pub fn enumEnd(*_, t: Tag?, l: Label?, idx: Index?): SvalResult {
        return _.vtable.dispatch_enum_end(_.ctx, t, l, idx);
    }
}

/// Sealed wrapper mirroring `sval_dynamic::private::Erased<&mut dyn DispatchStream>`.
pub struct ErasedStream {
    pub inner: DynamicStream,

    pub fn unwrap(*_): *DynamicStream {
        return &_.inner;
    }
}

// ---- Bridge: Token -> DynamicStream vtable dispatch ----

fn dynamicStreamBridgeEmit(ctx: *anyopaque, tok: Token): SvalResult {
    let ds: *DynamicStream = unsafe { @ptrCast(@alignCast(ctx)) };
    switch (tok.kind) {
        TokenKind.Null => return ds.emitNull(),
        TokenKind.Bool => return ds.emitBool(tok.bool_val),
        TokenKind.U8 => return ds.emitU8(@intCast(tok.u128_val)),
        TokenKind.U16 => return ds.emitU16(@intCast(tok.u128_val)),
        TokenKind.U32 => return ds.emitU32(@intCast(tok.u128_val)),
        TokenKind.U64 => return ds.emitU64(@intCast(tok.u128_val)),
        TokenKind.U128 => return ds.emitU128(tok.u128_val),
        TokenKind.I8 => return ds.emitI8(@intCast(tok.i128_val)),
        TokenKind.I16 => return ds.emitI16(@intCast(tok.i128_val)),
        TokenKind.I32 => return ds.emitI32(@intCast(tok.i128_val)),
        TokenKind.I64 => return ds.emitI64(@intCast(tok.i128_val)),
        TokenKind.I128 => return ds.emitI128(tok.i128_val),
        TokenKind.F32 => return ds.emitF32(tok.f32_val),
        TokenKind.F64 => return ds.emitF64(tok.f64_val),
        TokenKind.TextBegin => return ds.textBegin(tok.num_entries),
        TokenKind.TextFragment => return ds.textFragment(tok.text_val),
        TokenKind.TextFragmentComputed => return ds.textFragmentComputed(tok.text_val),
        TokenKind.TextEnd => return ds.textEnd(),
        TokenKind.BinaryBegin => return ds.binaryBegin(tok.num_entries),
        TokenKind.BinaryFragment => return ds.binaryFragment(tok.bytes_val),
        TokenKind.BinaryFragmentComputed => return ds.binaryFragmentComputed(tok.bytes_val),
        TokenKind.BinaryEnd => return ds.binaryEnd(),
        TokenKind.MapBegin => return ds.mapBegin(tok.num_entries),
        TokenKind.MapKeyBegin => return ds.mapKeyBegin(),
        TokenKind.MapKeyEnd => return ds.mapKeyEnd(),
        TokenKind.MapValueBegin => return ds.mapValueBegin(),
        TokenKind.MapValueEnd => return ds.mapValueEnd(),
        TokenKind.MapEnd => return ds.mapEnd(),
        TokenKind.SeqBegin => return ds.seqBegin(tok.num_entries),
        TokenKind.SeqValueBegin => return ds.seqValueBegin(),
        TokenKind.SeqValueEnd => return ds.seqValueEnd(),
        TokenKind.SeqEnd => return ds.seqEnd(),
        TokenKind.EnumBegin => return ds.enumBegin(tok.tag_val, tok.label_val, tok.index_val),
        TokenKind.EnumEnd => return ds.enumEnd(tok.tag_val, tok.label_val, tok.index_val),
        TokenKind.TaggedBegin => return ds.taggedBegin(tok.tag_val, tok.label_val, tok.index_val),
        TokenKind.TaggedEnd => return ds.taggedEnd(tok.tag_val, tok.label_val, tok.index_val),
        TokenKind.Tag => return ds.emitTag(tok.tag_val, tok.label_val, tok.index_val),
        TokenKind.TagHint => {
            if (tok.tag_val != null) {
                return ds.tagHint(tok.tag_val.?);
            }
            return svalOk();
        },
        TokenKind.RecordBegin => return ds.recordBegin(tok.tag_val, tok.label_val, tok.index_val, tok.num_entries),
        TokenKind.RecordValueBegin => {
            if (tok.label_val != null) {
                return ds.recordValueBegin(tok.tag_val, tok.label_val.?);
            }
            return svalOk();
        },
        TokenKind.RecordValueEnd => {
            if (tok.label_val != null) {
                return ds.recordValueEnd(tok.tag_val, tok.label_val.?);
            }
            return svalOk();
        },
        TokenKind.RecordEnd => return ds.recordEnd(tok.tag_val, tok.label_val, tok.index_val),
        TokenKind.TupleBegin => return ds.tupleBegin(tok.tag_val, tok.label_val, tok.index_val, tok.num_entries),
        TokenKind.TupleValueBegin => {
            if (tok.index_val != null) {
                return ds.tupleValueBegin(tok.tag_val, tok.index_val.?);
            }
            return svalOk();
        },
        TokenKind.TupleValueEnd => {
            if (tok.index_val != null) {
                return ds.tupleValueEnd(tok.tag_val, tok.index_val.?);
            }
            return svalOk();
        },
        TokenKind.TupleEnd => return ds.tupleEnd(tok.tag_val, tok.label_val, tok.index_val),
        TokenKind.RecordTupleBegin => return ds.recordTupleBegin(tok.tag_val, tok.label_val, tok.index_val, tok.num_entries),
        TokenKind.RecordTupleValueBegin => {
            if (tok.label_val != null && tok.index_val != null) {
                return ds.recordTupleValueBegin(tok.tag_val, tok.label_val.?, tok.index_val.?);
            }
            return svalOk();
        },
        TokenKind.RecordTupleValueEnd => {
            if (tok.label_val != null && tok.index_val != null) {
                return ds.recordTupleValueEnd(tok.tag_val, tok.label_val.?, tok.index_val.?);
            }
            return svalOk();
        },
        TokenKind.RecordTupleEnd => return ds.recordTupleEnd(tok.tag_val, tok.label_val, tok.index_val),
    }
}

// ---- Concrete sval::DynStream vtable adapter ----

fn svalStreamDispatchValueComputed(ctx: *anyopaque, val: DynValue): SvalResult { let s: *DynStream = unsafe { @ptrCast(@alignCast(ctx)) }; let comp = s.computed(); return val.streamTo(&comp); }
fn svalStreamDispatchNull(ctx: *anyopaque): SvalResult { let s: *DynStream = unsafe { @ptrCast(@alignCast(ctx)) }; return s.emitNull(); }
fn svalStreamDispatchU8(ctx: *anyopaque, val: u8): SvalResult { let s: *DynStream = unsafe { @ptrCast(@alignCast(ctx)) }; return s.emitU8(val); }
fn svalStreamDispatchU16(ctx: *anyopaque, val: u16): SvalResult { let s: *DynStream = unsafe { @ptrCast(@alignCast(ctx)) }; return s.emitU16(val); }
fn svalStreamDispatchU32(ctx: *anyopaque, val: u32): SvalResult { let s: *DynStream = unsafe { @ptrCast(@alignCast(ctx)) }; return s.emitU32(val); }
fn svalStreamDispatchU64(ctx: *anyopaque, val: u64): SvalResult { let s: *DynStream = unsafe { @ptrCast(@alignCast(ctx)) }; return s.emitU64(val); }
fn svalStreamDispatchU128(ctx: *anyopaque, val: u128): SvalResult { let s: *DynStream = unsafe { @ptrCast(@alignCast(ctx)) }; return s.emitU128(val); }
fn svalStreamDispatchI8(ctx: *anyopaque, val: i8): SvalResult { let s: *DynStream = unsafe { @ptrCast(@alignCast(ctx)) }; return s.emitI8(val); }
fn svalStreamDispatchI16(ctx: *anyopaque, val: i16): SvalResult { let s: *DynStream = unsafe { @ptrCast(@alignCast(ctx)) }; return s.emitI16(val); }
fn svalStreamDispatchI32(ctx: *anyopaque, val: i32): SvalResult { let s: *DynStream = unsafe { @ptrCast(@alignCast(ctx)) }; return s.emitI32(val); }
fn svalStreamDispatchI64(ctx: *anyopaque, val: i64): SvalResult { let s: *DynStream = unsafe { @ptrCast(@alignCast(ctx)) }; return s.emitI64(val); }
fn svalStreamDispatchI128(ctx: *anyopaque, val: i128): SvalResult { let s: *DynStream = unsafe { @ptrCast(@alignCast(ctx)) }; return s.emitI128(val); }
fn svalStreamDispatchF32(ctx: *anyopaque, val: f32): SvalResult { let s: *DynStream = unsafe { @ptrCast(@alignCast(ctx)) }; return s.emitF32(val); }
fn svalStreamDispatchF64(ctx: *anyopaque, val: f64): SvalResult { let s: *DynStream = unsafe { @ptrCast(@alignCast(ctx)) }; return s.emitF64(val); }
fn svalStreamDispatchBool(ctx: *anyopaque, val: bool): SvalResult { let s: *DynStream = unsafe { @ptrCast(@alignCast(ctx)) }; return s.emitBool(val); }
fn svalStreamDispatchTextBegin(ctx: *anyopaque, num: usize?): SvalResult { let s: *DynStream = unsafe { @ptrCast(@alignCast(ctx)) }; return s.textBegin(num); }
fn svalStreamDispatchTextEnd(ctx: *anyopaque): SvalResult { let s: *DynStream = unsafe { @ptrCast(@alignCast(ctx)) }; return s.textEnd(); }
fn svalStreamDispatchTextFragment(ctx: *anyopaque, fragment: []const u8): SvalResult { let s: *DynStream = unsafe { @ptrCast(@alignCast(ctx)) }; return s.textFragment(fragment); }
fn svalStreamDispatchTextFragmentComputed(ctx: *anyopaque, fragment: []const u8): SvalResult { let s: *DynStream = unsafe { @ptrCast(@alignCast(ctx)) }; return s.textFragmentComputed(fragment); }
fn svalStreamDispatchBinaryBegin(ctx: *anyopaque, num: usize?): SvalResult { let s: *DynStream = unsafe { @ptrCast(@alignCast(ctx)) }; return s.binaryBegin(num); }
fn svalStreamDispatchBinaryEnd(ctx: *anyopaque): SvalResult { let s: *DynStream = unsafe { @ptrCast(@alignCast(ctx)) }; return s.binaryEnd(); }
fn svalStreamDispatchBinaryFragment(ctx: *anyopaque, fragment: []const u8): SvalResult { let s: *DynStream = unsafe { @ptrCast(@alignCast(ctx)) }; return s.binaryFragment(fragment); }
fn svalStreamDispatchBinaryFragmentComputed(ctx: *anyopaque, fragment: []const u8): SvalResult { let s: *DynStream = unsafe { @ptrCast(@alignCast(ctx)) }; return s.binaryFragmentComputed(fragment); }
fn svalStreamDispatchMapBegin(ctx: *anyopaque, num: usize?): SvalResult { let s: *DynStream = unsafe { @ptrCast(@alignCast(ctx)) }; return s.mapBegin(num); }
fn svalStreamDispatchMapEnd(ctx: *anyopaque): SvalResult { let s: *DynStream = unsafe { @ptrCast(@alignCast(ctx)) }; return s.mapEnd(); }
fn svalStreamDispatchMapKeyBegin(ctx: *anyopaque): SvalResult { let s: *DynStream = unsafe { @ptrCast(@alignCast(ctx)) }; return s.mapKeyBegin(); }
fn svalStreamDispatchMapKeyEnd(ctx: *anyopaque): SvalResult { let s: *DynStream = unsafe { @ptrCast(@alignCast(ctx)) }; return s.mapKeyEnd(); }
fn svalStreamDispatchMapValueBegin(ctx: *anyopaque): SvalResult { let s: *DynStream = unsafe { @ptrCast(@alignCast(ctx)) }; return s.mapValueBegin(); }
fn svalStreamDispatchMapValueEnd(ctx: *anyopaque): SvalResult { let s: *DynStream = unsafe { @ptrCast(@alignCast(ctx)) }; return s.mapValueEnd(); }
fn svalStreamDispatchSeqBegin(ctx: *anyopaque, num: usize?): SvalResult { let s: *DynStream = unsafe { @ptrCast(@alignCast(ctx)) }; return s.seqBegin(num); }
fn svalStreamDispatchSeqEnd(ctx: *anyopaque): SvalResult { let s: *DynStream = unsafe { @ptrCast(@alignCast(ctx)) }; return s.seqEnd(); }
fn svalStreamDispatchSeqValueBegin(ctx: *anyopaque): SvalResult { let s: *DynStream = unsafe { @ptrCast(@alignCast(ctx)) }; return s.seqValueBegin(); }
fn svalStreamDispatchSeqValueEnd(ctx: *anyopaque): SvalResult { let s: *DynStream = unsafe { @ptrCast(@alignCast(ctx)) }; return s.seqValueEnd(); }
fn svalStreamDispatchTaggedBegin(ctx: *anyopaque, t: Tag?, l: Label?, idx: Index?): SvalResult { let s: *DynStream = unsafe { @ptrCast(@alignCast(ctx)) }; return s.taggedBegin(t, l, idx); }
fn svalStreamDispatchTaggedEnd(ctx: *anyopaque, t: Tag?, l: Label?, idx: Index?): SvalResult { let s: *DynStream = unsafe { @ptrCast(@alignCast(ctx)) }; return s.taggedEnd(t, l, idx); }
fn svalStreamDispatchTag(ctx: *anyopaque, t: Tag?, l: Label?, idx: Index?): SvalResult { let s: *DynStream = unsafe { @ptrCast(@alignCast(ctx)) }; return s.emitTag(t, l, idx); }
fn svalStreamDispatchTagHint(ctx: *anyopaque, t: Tag): SvalResult { let s: *DynStream = unsafe { @ptrCast(@alignCast(ctx)) }; return s.tagHint(t); }
fn svalStreamDispatchRecordBegin(ctx: *anyopaque, t: Tag?, l: Label?, idx: Index?, num: usize?): SvalResult { let s: *DynStream = unsafe { @ptrCast(@alignCast(ctx)) }; return s.recordBegin(t, l, idx, num); }
fn svalStreamDispatchRecordValueBegin(ctx: *anyopaque, t: Tag?, l: Label): SvalResult { let s: *DynStream = unsafe { @ptrCast(@alignCast(ctx)) }; return s.recordValueBegin(t, l); }
fn svalStreamDispatchRecordValueEnd(ctx: *anyopaque, t: Tag?, l: Label): SvalResult { let s: *DynStream = unsafe { @ptrCast(@alignCast(ctx)) }; return s.recordValueEnd(t, l); }
fn svalStreamDispatchRecordEnd(ctx: *anyopaque, t: Tag?, l: Label?, idx: Index?): SvalResult { let s: *DynStream = unsafe { @ptrCast(@alignCast(ctx)) }; return s.recordEnd(t, l, idx); }
fn svalStreamDispatchTupleBegin(ctx: *anyopaque, t: Tag?, l: Label?, idx: Index?, num: usize?): SvalResult { let s: *DynStream = unsafe { @ptrCast(@alignCast(ctx)) }; return s.tupleBegin(t, l, idx, num); }
fn svalStreamDispatchTupleValueBegin(ctx: *anyopaque, t: Tag?, idx: Index): SvalResult { let s: *DynStream = unsafe { @ptrCast(@alignCast(ctx)) }; return s.tupleValueBegin(t, idx); }
fn svalStreamDispatchTupleValueEnd(ctx: *anyopaque, t: Tag?, idx: Index): SvalResult { let s: *DynStream = unsafe { @ptrCast(@alignCast(ctx)) }; return s.tupleValueEnd(t, idx); }
fn svalStreamDispatchTupleEnd(ctx: *anyopaque, t: Tag?, l: Label?, idx: Index?): SvalResult { let s: *DynStream = unsafe { @ptrCast(@alignCast(ctx)) }; return s.tupleEnd(t, l, idx); }
fn svalStreamDispatchRecordTupleBegin(ctx: *anyopaque, t: Tag?, l: Label?, idx: Index?, num: usize?): SvalResult { let s: *DynStream = unsafe { @ptrCast(@alignCast(ctx)) }; return s.recordTupleBegin(t, l, idx, num); }
fn svalStreamDispatchRecordTupleValueBegin(ctx: *anyopaque, t: Tag?, l: Label, idx: Index): SvalResult { let s: *DynStream = unsafe { @ptrCast(@alignCast(ctx)) }; return s.recordTupleValueBegin(t, l, idx); }
fn svalStreamDispatchRecordTupleValueEnd(ctx: *anyopaque, t: Tag?, l: Label, idx: Index): SvalResult { let s: *DynStream = unsafe { @ptrCast(@alignCast(ctx)) }; return s.recordTupleValueEnd(t, l, idx); }
fn svalStreamDispatchRecordTupleEnd(ctx: *anyopaque, t: Tag?, l: Label?, idx: Index?): SvalResult { let s: *DynStream = unsafe { @ptrCast(@alignCast(ctx)) }; return s.recordTupleEnd(t, l, idx); }
fn svalStreamDispatchEnumBegin(ctx: *anyopaque, t: Tag?, l: Label?, idx: Index?): SvalResult { let s: *DynStream = unsafe { @ptrCast(@alignCast(ctx)) }; return s.enumBegin(t, l, idx); }
fn svalStreamDispatchEnumEnd(ctx: *anyopaque, t: Tag?, l: Label?, idx: Index?): SvalResult { let s: *DynStream = unsafe { @ptrCast(@alignCast(ctx)) }; return s.enumEnd(t, l, idx); }

/// Shared vtable forwarding `DynamicStream` calls into any `sval::DynStream`.
pub const SVAL_STREAM_VTABLE: StreamVTable = StreamVTable {
    dispatch_value_computed: svalStreamDispatchValueComputed,
    dispatch_null: svalStreamDispatchNull,
    dispatch_u8: svalStreamDispatchU8,
    dispatch_u16: svalStreamDispatchU16,
    dispatch_u32: svalStreamDispatchU32,
    dispatch_u64: svalStreamDispatchU64,
    dispatch_u128: svalStreamDispatchU128,
    dispatch_i8: svalStreamDispatchI8,
    dispatch_i16: svalStreamDispatchI16,
    dispatch_i32: svalStreamDispatchI32,
    dispatch_i64: svalStreamDispatchI64,
    dispatch_i128: svalStreamDispatchI128,
    dispatch_f32: svalStreamDispatchF32,
    dispatch_f64: svalStreamDispatchF64,
    dispatch_bool: svalStreamDispatchBool,
    dispatch_text_begin: svalStreamDispatchTextBegin,
    dispatch_text_end: svalStreamDispatchTextEnd,
    dispatch_text_fragment: svalStreamDispatchTextFragment,
    dispatch_text_fragment_computed: svalStreamDispatchTextFragmentComputed,
    dispatch_binary_begin: svalStreamDispatchBinaryBegin,
    dispatch_binary_end: svalStreamDispatchBinaryEnd,
    dispatch_binary_fragment: svalStreamDispatchBinaryFragment,
    dispatch_binary_fragment_computed: svalStreamDispatchBinaryFragmentComputed,
    dispatch_map_begin: svalStreamDispatchMapBegin,
    dispatch_map_end: svalStreamDispatchMapEnd,
    dispatch_map_key_begin: svalStreamDispatchMapKeyBegin,
    dispatch_map_key_end: svalStreamDispatchMapKeyEnd,
    dispatch_map_value_begin: svalStreamDispatchMapValueBegin,
    dispatch_map_value_end: svalStreamDispatchMapValueEnd,
    dispatch_seq_begin: svalStreamDispatchSeqBegin,
    dispatch_seq_end: svalStreamDispatchSeqEnd,
    dispatch_seq_value_begin: svalStreamDispatchSeqValueBegin,
    dispatch_seq_value_end: svalStreamDispatchSeqValueEnd,
    dispatch_tagged_begin: svalStreamDispatchTaggedBegin,
    dispatch_tagged_end: svalStreamDispatchTaggedEnd,
    dispatch_tag: svalStreamDispatchTag,
    dispatch_tag_hint: svalStreamDispatchTagHint,
    dispatch_record_begin: svalStreamDispatchRecordBegin,
    dispatch_record_value_begin: svalStreamDispatchRecordValueBegin,
    dispatch_record_value_end: svalStreamDispatchRecordValueEnd,
    dispatch_record_end: svalStreamDispatchRecordEnd,
    dispatch_tuple_begin: svalStreamDispatchTupleBegin,
    dispatch_tuple_value_begin: svalStreamDispatchTupleValueBegin,
    dispatch_tuple_value_end: svalStreamDispatchTupleValueEnd,
    dispatch_tuple_end: svalStreamDispatchTupleEnd,
    dispatch_record_tuple_begin: svalStreamDispatchRecordTupleBegin,
    dispatch_record_tuple_value_begin: svalStreamDispatchRecordTupleValueBegin,
    dispatch_record_tuple_value_end: svalStreamDispatchRecordTupleValueEnd,
    dispatch_record_tuple_end: svalStreamDispatchRecordTupleEnd,
    dispatch_enum_begin: svalStreamDispatchEnumBegin,
    dispatch_enum_end: svalStreamDispatchEnumEnd,
};
