// Core `Stream` interface (`DynStream`, `StreamCaps`, `ComputedStream`) for sval.
// Ported 1:1 from crates.io/sval@2.22.0 src/stream.rs.

import { SvalResult, svalOk } from "./result.cp";
import { Tag } from "./tags.cp";
import { Label, Index } from "./data.cp";
import { Token, TokenKind, TokenBuf } from "./token.cp";
import {
    defaultBinaryBegin,
    defaultBinaryFragment,
    defaultBinaryFragmentComputed,
    defaultBinaryEnd,
    defaultU8,
    defaultU16,
    defaultU32,
    defaultU64,
    defaultU128,
    defaultI8,
    defaultI16,
    defaultI32,
    defaultI128,
    defaultF32,
    defaultF64,
    defaultMapBegin,
    defaultMapKeyBegin,
    defaultMapKeyEnd,
    defaultMapValueBegin,
    defaultMapValueEnd,
    defaultMapEnd,
    defaultEnumBegin,
    defaultEnumEnd,
    defaultTaggedBegin,
    defaultTaggedEnd,
    defaultTag,
    defaultTagHint,
    defaultRecordBegin,
    defaultRecordValueBegin,
    defaultRecordValueEnd,
    defaultRecordEnd,
    defaultTupleBegin,
    defaultTupleValueBegin,
    defaultTupleValueEnd,
    defaultTupleEnd,
    defaultRecordTupleBegin,
    defaultRecordTupleValueBegin,
    defaultRecordTupleValueEnd,
    defaultRecordTupleEnd,
} from "./default_stream.cp";

/// Callback signature for concrete stream sinks receiving `sval` tokens.
pub type EmitTokenFn = fn(ctx: *anyopaque, tok: Token): SvalResult;

/// Capability bitflags declaring which optional `sval::Stream` data-model
/// extensions a concrete stream handles natively vs. delegating to `default_stream`.
pub struct StreamCaps {
    pub native_binary: bool,
    pub native_ints: bool,
    pub native_u64: bool,
    pub native_u128: bool,
    pub native_i128: bool,
    pub native_floats: bool,
    pub native_map: bool,
    pub native_enum: bool,
    pub native_tagged: bool,
    pub native_tag: bool,
    pub native_tag_hint: bool,
    pub native_record: bool,
    pub native_tuple: bool,
    pub native_record_tuple: bool,

    /// Minimal stream supporting only core primitives (`null`, `bool`, `text`, `i64`, `seq`).
    /// All other methods automatically fall back via `default_stream`.
    pub static fn minimal(): StreamCaps {
        return StreamCaps {
            native_binary: false,
            native_ints: false,
            native_u64: false,
            native_u128: false,
            native_i128: false,
            native_floats: false,
            native_map: false,
            native_enum: false,
            native_tagged: false,
            native_tag: false,
            native_tag_hint: false,
            native_record: false,
            native_tuple: false,
            native_record_tuple: false,
        };
    }

    /// Full stream supporting every event in `sval::Stream` natively (e.g., TokenBuf, sval_fmt).
    pub static fn full(): StreamCaps {
        return StreamCaps {
            native_binary: true,
            native_ints: true,
            native_u64: true,
            native_u128: true,
            native_i128: true,
            native_floats: true,
            native_map: true,
            native_enum: true,
            native_tagged: true,
            native_tag: true,
            native_tag_hint: true,
            native_record: true,
            native_tuple: true,
            native_record_tuple: true,
        };
    }

    /// JSON-style stream capabilities: native map, ints, floats, tagged/tag,
    /// while records delegate to map, tuples delegate to seq, binary delegates to seq of u8.
    pub static fn jsonLike(): StreamCaps {
        return StreamCaps {
            native_binary: false,
            native_ints: true,
            native_u64: true,
            native_u128: true,
            native_i128: true,
            native_floats: true,
            native_map: true,
            native_enum: false,
            native_tagged: true,
            native_tag: true,
            native_tag_hint: false,
            native_record: false,
            native_tuple: false,
            native_record_tuple: false,
        };
    }
}

/// Type-erased `sval::Stream` handle with automatic `default_stream` fallback dispatch.
pub struct DynStream {
    pub ctx: *anyopaque,
    pub emit_fn: EmitTokenFn,
    pub caps: StreamCaps,
    pub force_computed: bool,

    pub static fn init(ctx: *anyopaque, emit_fn: EmitTokenFn, caps: StreamCaps): DynStream {
        return DynStream {
            ctx: ctx,
            emit_fn: emit_fn,
            caps: caps,
            force_computed: false,
        };
    }

    /// Return a `Computed` view of this stream that converts borrowed fragments
    /// into computed fragments (mirrors `sval::Stream::value_computed`).
    pub fn computed(): DynStream {
        return DynStream {
            ctx: _.ctx,
            emit_fn: _.emit_fn,
            caps: _.caps,
            force_computed: true,
        };
    }

    /// Emit a raw token directly to the underlying sink.
    pub fn emitRaw(*_, tok: Token): SvalResult {
        return _.emit_fn(_.ctx, tok);
    }

    // ---- Primitives ----

    /// Stream `null`, the absence of any other meaningful value.
    pub fn emitNull(*_): SvalResult {
        return _.emitRaw(Token.makeNull());
    }

    /// Stream a boolean.
    pub fn emitBool(*_, value: bool): SvalResult {
        return _.emitRaw(Token.makeBool(value));
    }

    // ---- Text ----

    /// Start a UTF-8 text string with optional byte-length hint.
    pub fn textBegin(*_, num_bytes: usize?): SvalResult {
        return _.emitRaw(Token.makeTextBegin(num_bytes));
    }

    /// Stream a borrowed fragment of UTF-8 text.
    pub fn textFragment(*_, fragment: []const u8): SvalResult {
        if (_.force_computed) {
            return _.emitRaw(Token.makeTextFragmentComputed(fragment));
        }
        return _.emitRaw(Token.makeTextFragment(fragment));
    }

    /// Stream a computed (short-lived) fragment of UTF-8 text.
    pub fn textFragmentComputed(*_, fragment: []const u8): SvalResult {
        return _.emitRaw(Token.makeTextFragmentComputed(fragment));
    }

    /// Complete a UTF-8 text string.
    pub fn textEnd(*_): SvalResult {
        return _.emitRaw(Token.makeTextEnd());
    }

    /// Convenience helper: stream a complete text string in one call.
    pub fn text(*_, value: []const u8): SvalResult {
        const r1 = _.textBegin(value.len);
        if (!r1.ok) return r1;
        const r2 = _.textFragment(value);
        if (!r2.ok) return r2;
        return _.textEnd();
    }

    // ---- Binary ----

    /// Start a binary byte string with optional byte-length hint.
    pub fn binaryBegin(*_, num_bytes: usize?): SvalResult {
        if (_.caps.native_binary) {
            return _.emitRaw(Token.makeBinaryBegin(num_bytes));
        }
        return defaultBinaryBegin(_, num_bytes);
    }

    /// Stream a borrowed fragment of binary data.
    pub fn binaryFragment(*_, fragment: []const u8): SvalResult {
        if (_.caps.native_binary) {
            if (_.force_computed) {
                return _.emitRaw(Token.makeBinaryFragmentComputed(fragment));
            }
            return _.emitRaw(Token.makeBinaryFragment(fragment));
        }
        return defaultBinaryFragment(_, fragment);
    }

    /// Stream a computed fragment of binary data.
    pub fn binaryFragmentComputed(*_, fragment: []const u8): SvalResult {
        if (_.caps.native_binary) {
            return _.emitRaw(Token.makeBinaryFragmentComputed(fragment));
        }
        return defaultBinaryFragmentComputed(_, fragment);
    }

    /// Complete a binary byte string.
    pub fn binaryEnd(*_): SvalResult {
        if (_.caps.native_binary) {
            return _.emitRaw(Token.makeBinaryEnd());
        }
        return defaultBinaryEnd(_);
    }

    /// Convenience helper: stream a complete binary slice.
    pub fn binary(*_, value: []const u8): SvalResult {
        const r1 = _.binaryBegin(value.len);
        if (!r1.ok) return r1;
        const r2 = _.binaryFragment(value);
        if (!r2.ok) return r2;
        return _.binaryEnd();
    }

    // ---- Integers ----

    pub fn emitU8(*_, value: u8): SvalResult {
        if (_.caps.native_ints) return _.emitRaw(Token.makeU8(value));
        return defaultU8(_, value);
    }

    pub fn emitU16(*_, value: u16): SvalResult {
        if (_.caps.native_ints) return _.emitRaw(Token.makeU16(value));
        return defaultU16(_, value);
    }

    pub fn emitU32(*_, value: u32): SvalResult {
        if (_.caps.native_ints) return _.emitRaw(Token.makeU32(value));
        return defaultU32(_, value);
    }

    pub fn emitU64(*_, value: u64): SvalResult {
        if (_.caps.native_u64) return _.emitRaw(Token.makeU64(value));
        return defaultU64(_, value);
    }

    pub fn emitU128(*_, value: u128): SvalResult {
        if (_.caps.native_u128) return _.emitRaw(Token.makeU128(value));
        return defaultU128(_, value);
    }

    pub fn emitI8(*_, value: i8): SvalResult {
        if (_.caps.native_ints) return _.emitRaw(Token.makeI8(value));
        return defaultI8(_, value);
    }

    pub fn emitI16(*_, value: i16): SvalResult {
        if (_.caps.native_ints) return _.emitRaw(Token.makeI16(value));
        return defaultI16(_, value);
    }

    pub fn emitI32(*_, value: i32): SvalResult {
        if (_.caps.native_ints) return _.emitRaw(Token.makeI32(value));
        return defaultI32(_, value);
    }

    pub fn emitI64(*_, value: i64): SvalResult {
        return _.emitRaw(Token.makeI64(value));
    }

    pub fn emitI128(*_, value: i128): SvalResult {
        if (_.caps.native_i128) return _.emitRaw(Token.makeI128(value));
        return defaultI128(_, value);
    }

    // ---- Floats ----

    pub fn emitF32(*_, value: f32): SvalResult {
        if (_.caps.native_floats) return _.emitRaw(Token.makeF32(value));
        return defaultF32(_, value);
    }

    pub fn emitF64(*_, value: f64): SvalResult {
        if (_.caps.native_floats) return _.emitRaw(Token.makeF64(value));
        return defaultF64(_, value);
    }

    // ---- Maps ----

    pub fn mapBegin(*_, num_entries: usize?): SvalResult {
        if (_.caps.native_map) return _.emitRaw(Token.makeMapBegin(num_entries));
        return defaultMapBegin(_, num_entries);
    }

    pub fn mapKeyBegin(*_): SvalResult {
        if (_.caps.native_map) return _.emitRaw(Token.empty(TokenKind.MapKeyBegin));
        return defaultMapKeyBegin(_);
    }

    pub fn mapKeyEnd(*_): SvalResult {
        if (_.caps.native_map) return _.emitRaw(Token.empty(TokenKind.MapKeyEnd));
        return defaultMapKeyEnd(_);
    }

    pub fn mapValueBegin(*_): SvalResult {
        if (_.caps.native_map) return _.emitRaw(Token.empty(TokenKind.MapValueBegin));
        return defaultMapValueBegin(_);
    }

    pub fn mapValueEnd(*_): SvalResult {
        if (_.caps.native_map) return _.emitRaw(Token.empty(TokenKind.MapValueEnd));
        return defaultMapValueEnd(_);
    }

    pub fn mapEnd(*_): SvalResult {
        if (_.caps.native_map) return _.emitRaw(Token.empty(TokenKind.MapEnd));
        return defaultMapEnd(_);
    }

    // ---- Sequences ----

    pub fn seqBegin(*_, num_entries: usize?): SvalResult {
        return _.emitRaw(Token.makeSeqBegin(num_entries));
    }

    pub fn seqValueBegin(*_): SvalResult {
        return _.emitRaw(Token.empty(TokenKind.SeqValueBegin));
    }

    pub fn seqValueEnd(*_): SvalResult {
        return _.emitRaw(Token.empty(TokenKind.SeqValueEnd));
    }

    pub fn seqEnd(*_): SvalResult {
        return _.emitRaw(Token.empty(TokenKind.SeqEnd));
    }

    // ---- Enums ----

    pub fn enumBegin(*_, tag: Tag?, label: Label?, index: Index?): SvalResult {
        if (_.caps.native_enum) {
            return _.emitRaw(Token.makeTagged(TokenKind.EnumBegin, tag, label, index));
        }
        return defaultEnumBegin(_, tag, label, index);
    }

    pub fn enumEnd(*_, tag: Tag?, label: Label?, index: Index?): SvalResult {
        if (_.caps.native_enum) {
            return _.emitRaw(Token.makeTagged(TokenKind.EnumEnd, tag, label, index));
        }
        return defaultEnumEnd(_, tag, label, index);
    }

    // ---- Tagged / Tag / TagHint ----

    pub fn taggedBegin(*_, tag: Tag?, label: Label?, index: Index?): SvalResult {
        if (_.caps.native_tagged) {
            return _.emitRaw(Token.makeTagged(TokenKind.TaggedBegin, tag, label, index));
        }
        return defaultTaggedBegin(_, tag, label, index);
    }

    pub fn taggedEnd(*_, tag: Tag?, label: Label?, index: Index?): SvalResult {
        if (_.caps.native_tagged) {
            return _.emitRaw(Token.makeTagged(TokenKind.TaggedEnd, tag, label, index));
        }
        return defaultTaggedEnd(_, tag, label, index);
    }

    pub fn emitTag(*_, tag: Tag?, label: Label?, index: Index?): SvalResult {
        if (_.caps.native_tag) {
            return _.emitRaw(Token.makeTagged(TokenKind.Tag, tag, label, index));
        }
        return defaultTag(_, tag, label, index);
    }

    pub fn tagHint(*_, tag: Tag): SvalResult {
        if (_.caps.native_tag_hint) {
            return _.emitRaw(Token.makeTagHint(tag));
        }
        return defaultTagHint(_, tag);
    }

    // ---- Records ----

    pub fn recordBegin(*_, tag: Tag?, label: Label?, index: Index?, num_entries: usize?): SvalResult {
        if (_.caps.native_record) {
            return _.emitRaw(Token.makeContainer(TokenKind.RecordBegin, tag, label, index, num_entries));
        }
        return defaultRecordBegin(_, tag, label, index, num_entries);
    }

    pub fn recordValueBegin(*_, tag: Tag?, label: Label): SvalResult {
        if (_.caps.native_record) {
            return _.emitRaw(Token.makeTagged(TokenKind.RecordValueBegin, tag, label, null));
        }
        return defaultRecordValueBegin(_, tag, label);
    }

    pub fn recordValueEnd(*_, tag: Tag?, label: Label): SvalResult {
        if (_.caps.native_record) {
            return _.emitRaw(Token.makeTagged(TokenKind.RecordValueEnd, tag, label, null));
        }
        return defaultRecordValueEnd(_, tag, label);
    }

    pub fn recordEnd(*_, tag: Tag?, label: Label?, index: Index?): SvalResult {
        if (_.caps.native_record) {
            return _.emitRaw(Token.makeTagged(TokenKind.RecordEnd, tag, label, index));
        }
        return defaultRecordEnd(_, tag, label, index);
    }

    // ---- Tuples ----

    pub fn tupleBegin(*_, tag: Tag?, label: Label?, index: Index?, num_entries: usize?): SvalResult {
        if (_.caps.native_tuple) {
            return _.emitRaw(Token.makeContainer(TokenKind.TupleBegin, tag, label, index, num_entries));
        }
        return defaultTupleBegin(_, tag, label, index, num_entries);
    }

    pub fn tupleValueBegin(*_, tag: Tag?, index: Index): SvalResult {
        if (_.caps.native_tuple) {
            return _.emitRaw(Token.makeTagged(TokenKind.TupleValueBegin, tag, null, index));
        }
        return defaultTupleValueBegin(_, tag, index);
    }

    pub fn tupleValueEnd(*_, tag: Tag?, index: Index): SvalResult {
        if (_.caps.native_tuple) {
            return _.emitRaw(Token.makeTagged(TokenKind.TupleValueEnd, tag, null, index));
        }
        return defaultTupleValueEnd(_, tag, index);
    }

    pub fn tupleEnd(*_, tag: Tag?, label: Label?, index: Index?): SvalResult {
        if (_.caps.native_tuple) {
            return _.emitRaw(Token.makeTagged(TokenKind.TupleEnd, tag, label, index));
        }
        return defaultTupleEnd(_, tag, label, index);
    }

    // ---- RecordTuples ----

    pub fn recordTupleBegin(*_, tag: Tag?, label: Label?, index: Index?, num_entries: usize?): SvalResult {
        if (_.caps.native_record_tuple) {
            return _.emitRaw(Token.makeContainer(TokenKind.RecordTupleBegin, tag, label, index, num_entries));
        }
        return defaultRecordTupleBegin(_, tag, label, index, num_entries);
    }

    pub fn recordTupleValueBegin(*_, tag: Tag?, label: Label, index: Index): SvalResult {
        if (_.caps.native_record_tuple) {
            return _.emitRaw(Token.makeTagged(TokenKind.RecordTupleValueBegin, tag, label, index));
        }
        return defaultRecordTupleValueBegin(_, tag, label, index);
    }

    pub fn recordTupleValueEnd(*_, tag: Tag?, label: Label, index: Index): SvalResult {
        if (_.caps.native_record_tuple) {
            return _.emitRaw(Token.makeTagged(TokenKind.RecordTupleValueEnd, tag, label, index));
        }
        return defaultRecordTupleValueEnd(_, tag, label, index);
    }

    pub fn recordTupleEnd(*_, tag: Tag?, label: Label?, index: Index?): SvalResult {
        if (_.caps.native_record_tuple) {
            return _.emitRaw(Token.makeTagged(TokenKind.RecordTupleEnd, tag, label, index));
        }
        return defaultRecordTupleEnd(_, tag, label, index);
    }

    /// Replay a slice of recorded tokens through this stream (honoring this stream's capabilities).
    pub fn replayTokens(*_, tokens: []const Token): SvalResult {
        let i: usize = 0;
        while (i < tokens.len) {
            const r = _.replayOne(tokens[i]);
            if (!r.ok) return r;
            i += 1;
        }
        return svalOk();
    }

    /// Replay a single recorded token through this stream's capability-aware methods.
    pub fn replayOne(*_, tok: Token): SvalResult {
        switch (tok.kind) {
            TokenKind.Null => return _.emitNull(),
            TokenKind.Bool => return _.emitBool(tok.bool_val),
            TokenKind.TextBegin => return _.textBegin(tok.num_entries),
            TokenKind.TextFragment => return _.textFragment(tok.text_val),
            TokenKind.TextFragmentComputed => return _.textFragmentComputed(tok.text_val),
            TokenKind.TextEnd => return _.textEnd(),
            TokenKind.BinaryBegin => return _.binaryBegin(tok.num_entries),
            TokenKind.BinaryFragment => return _.binaryFragment(tok.bytes_val),
            TokenKind.BinaryFragmentComputed => return _.binaryFragmentComputed(tok.bytes_val),
            TokenKind.BinaryEnd => return _.binaryEnd(),
            TokenKind.U8 => return _.emitU8(@intCast(tok.u128_val)),
            TokenKind.U16 => return _.emitU16(@intCast(tok.u128_val)),
            TokenKind.U32 => return _.emitU32(@intCast(tok.u128_val)),
            TokenKind.U64 => return _.emitU64(@intCast(tok.u128_val)),
            TokenKind.U128 => return _.emitU128(tok.u128_val),
            TokenKind.I8 => return _.emitI8(@intCast(tok.i128_val)),
            TokenKind.I16 => return _.emitI16(@intCast(tok.i128_val)),
            TokenKind.I32 => return _.emitI32(@intCast(tok.i128_val)),
            TokenKind.I64 => return _.emitI64(@intCast(tok.i128_val)),
            TokenKind.I128 => return _.emitI128(tok.i128_val),
            TokenKind.F32 => return _.emitF32(tok.f32_val),
            TokenKind.F64 => return _.emitF64(tok.f64_val),
            TokenKind.MapBegin => return _.mapBegin(tok.num_entries),
            TokenKind.MapKeyBegin => return _.mapKeyBegin(),
            TokenKind.MapKeyEnd => return _.mapKeyEnd(),
            TokenKind.MapValueBegin => return _.mapValueBegin(),
            TokenKind.MapValueEnd => return _.mapValueEnd(),
            TokenKind.MapEnd => return _.mapEnd(),
            TokenKind.SeqBegin => return _.seqBegin(tok.num_entries),
            TokenKind.SeqValueBegin => return _.seqValueBegin(),
            TokenKind.SeqValueEnd => return _.seqValueEnd(),
            TokenKind.SeqEnd => return _.seqEnd(),
            TokenKind.EnumBegin => return _.enumBegin(tok.tag_val, tok.label_val, tok.index_val),
            TokenKind.EnumEnd => return _.enumEnd(tok.tag_val, tok.label_val, tok.index_val),
            TokenKind.TaggedBegin => return _.taggedBegin(tok.tag_val, tok.label_val, tok.index_val),
            TokenKind.TaggedEnd => return _.taggedEnd(tok.tag_val, tok.label_val, tok.index_val),
            TokenKind.Tag => return _.emitTag(tok.tag_val, tok.label_val, tok.index_val),
            TokenKind.TagHint => return _.tagHint(tok.tag_val.?),
            TokenKind.RecordBegin => return _.recordBegin(tok.tag_val, tok.label_val, tok.index_val, tok.num_entries),
            TokenKind.RecordValueBegin => return _.recordValueBegin(tok.tag_val, tok.label_val.?),
            TokenKind.RecordValueEnd => return _.recordValueEnd(tok.tag_val, tok.label_val.?),
            TokenKind.RecordEnd => return _.recordEnd(tok.tag_val, tok.label_val, tok.index_val),
            TokenKind.TupleBegin => return _.tupleBegin(tok.tag_val, tok.label_val, tok.index_val, tok.num_entries),
            TokenKind.TupleValueBegin => return _.tupleValueBegin(tok.tag_val, tok.index_val.?),
            TokenKind.TupleValueEnd => return _.tupleValueEnd(tok.tag_val, tok.index_val.?),
            TokenKind.TupleEnd => return _.tupleEnd(tok.tag_val, tok.label_val, tok.index_val),
            TokenKind.RecordTupleBegin => return _.recordTupleBegin(tok.tag_val, tok.label_val, tok.index_val, tok.num_entries),
            TokenKind.RecordTupleValueBegin => return _.recordTupleValueBegin(tok.tag_val, tok.label_val.?, tok.index_val.?),
            TokenKind.RecordTupleValueEnd => return _.recordTupleValueEnd(tok.tag_val, tok.label_val.?, tok.index_val.?),
            TokenKind.RecordTupleEnd => return _.recordTupleEnd(tok.tag_val, tok.label_val, tok.index_val),
        }
    }
}

fn tokenBufEmit(ctx: *anyopaque, tok: Token): SvalResult {
    let buf: *TokenBuf = unsafe { @ptrCast(@alignCast(ctx)) };
    return buf.push(tok);
}

/// Create a `DynStream` that records all tokens into a `TokenBuf`.
pub fn tokenBufStream(buf: *TokenBuf, caps: StreamCaps): DynStream {
    return DynStream.init(unsafe { @ptrCast(buf) }, tokenBufEmit, caps);
}
