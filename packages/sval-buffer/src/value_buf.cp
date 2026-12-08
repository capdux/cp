// Structured value buffer (`ValueBuf`) and compact immutable `BufferedValue` (`src/value.rs`).

const std = @import("std");
import {
    Tag,
    Label,
    Index,
    SvalResult,
    SvalError,
    svalOk,
    svalErr,
    Token,
    TokenKind,
    TokenBuf,
    StreamCaps,
    DynStream,
} from "sval";
import { BufferError } from "./error.cp";
import { TextBuf, BinaryBuf } from "./fragments.cp";
import { PartKind, RawParts, makeRawPartsOwned, streamRawParts } from "./raw_encoding.cp";

/// Open container frame pushed on `ValueBuf.stack` so `*_end` can patch the
/// container's skip-list `body_len` and `num_entries`.
pub struct OpenFrame {
    pub kind: PartKind,
    pub len_offset: usize,
    pub body_start: usize,
    pub has_num_entries: bool,
    pub num_entries_offset: usize,
    pub observed_entries: u32,
}

/// Active sub-buffering mode for fragmented text/binary values.
pub enum BufferingState {
    Value,
    Text,
    Binary,
}

/// Buffers an arbitrary `sval` stream into a compact binary skip-list representation.
pub struct ValueBuf {
    pub alloc: std.mem.Allocator,
    pub parts: RawParts,
    pub stack: std.ArrayList(OpenFrame),
    pub buffering: BufferingState,
    pub active_text: TextBuf,
    pub active_binary: BinaryBuf,
    pub last_err: BufferError?,

    pub static fn init(alloc: std.mem.Allocator): ValueBuf {
        return ValueBuf {
            alloc: alloc,
            parts: RawParts.init(),
            stack: std.ArrayList(OpenFrame).empty,
            buffering: BufferingState.Value,
            active_text: TextBuf.init(),
            active_binary: BinaryBuf.init(),
            last_err: null,
        };
    }

    pub fn deinit(*_) {
        _.parts.deinit(_.alloc);
        _.stack.deinit(_.alloc);
        _.active_text.deinit(_.alloc);
        _.active_binary.deinit(_.alloc);
    }

    /// Returns `true` if a complete top-level value has been buffered with no open containers.
    pub fn isComplete(): bool {
        return _.stack.items.len == 0 && !_.parts.isEmpty() && _.buffering == BufferingState.Value;
    }

    /// Clears all buffered parts and state for reuse.
    pub fn clear(*_) {
        _.parts.clear(_.alloc);
        _.stack.clearRetainingCapacity();
        _.buffering = BufferingState.Value;
        _.active_text.clear();
        _.active_binary.clear();
        _.last_err = null;
    }

    /// Returns the last buffering error, if any.
    pub fn lastError(): BufferError? {
        return _.last_err;
    }

    /// Creates an independent immutable `BufferedValue` by cloning the encoded parts.
    pub fn toValue(): !BufferedValue {
        return BufferedValue {
            parts: try _.parts.clone(_.alloc),
        };
    }

    /// Creates a fully owned `BufferedValue` with all borrowed text/binary materialized inline.
    pub fn toOwnedValue(): !BufferedValue {
        return BufferedValue {
            parts: try makeRawPartsOwned(_.alloc, &_.parts),
        };
    }

    /// Streams this buffer's contents into `dst`.
    pub fn streamTo(*_, dst: *DynStream): SvalResult {
        return streamRawParts(&_.parts, _.parts.bytes.items, dst);
    }

    fn fail(*_, e: BufferError): SvalResult {
        _.last_err = e;
        return svalErr();
    }

    fn pushFrame(
        *_,
        k: PartKind,
        has_num_entries: bool,
        num_entries_hint: usize?,
        has_meta: bool,
        tag: Tag?,
        label: Label?,
        index: Index?,
    ): SvalResult {
        if (_.buffering != BufferingState.Value) {
            return _.fail(BufferError.unsupported("fragment", "container begin"));
        }
        const len_off = _.parts.beginContainer(
            _.alloc,
            k,
            has_num_entries,
            num_entries_hint,
            has_meta,
            tag,
            label,
            index,
        ) catch return _.fail(BufferError.outOfMemory());
        const body_start = _.parts.bytes.items.len;
        _.stack.append(_.alloc, OpenFrame {
            kind: k,
            len_offset: len_off,
            body_start: body_start,
            has_num_entries: has_num_entries,
            num_entries_offset: len_off + 4,
            observed_entries: 0,
        }) catch return _.fail(BufferError.outOfMemory());
        return svalOk();
    }

    fn popFrame(*_, expected: PartKind): SvalResult {
        if (_.buffering != BufferingState.Value) {
            return _.fail(BufferError.unsupported("fragment", "container end"));
        }
        if (_.stack.items.len == 0) {
            return _.fail(BufferError.invalidValue("unmatched container end"));
        }
        const frame = _.stack.pop().?;
        if (frame.kind != expected) {
            return _.fail(BufferError.invalidValue("mismatched container end"));
        }
        const body_len = @as(u32, @intCast(_.parts.bytes.items.len - frame.body_start));
        _.parts.patchU32(frame.len_offset, body_len);
        if (frame.has_num_entries) {
            _.parts.patchU32(frame.num_entries_offset, frame.observed_entries);
        }
        return svalOk();
    }

    fn bumpParentEntryCount(*_) {
        if (_.stack.items.len > 0) {
            _.stack.items[_.stack.items.len - 1].observed_entries += 1;
        }
    }

    /// Consumes a single `sval.Token` into the encoded buffer.
    pub fn emitToken(*_, tok: Token): SvalResult {
        switch (tok.kind) {
            TokenKind.Null => {
                if (_.buffering != BufferingState.Value) return _.fail(BufferError.unsupported("fragment", "null"));
                _.parts.writeNull(_.alloc) catch return _.fail(BufferError.outOfMemory());
                return svalOk();
            },
            TokenKind.Bool => {
                if (_.buffering != BufferingState.Value) return _.fail(BufferError.unsupported("fragment", "bool"));
                _.parts.writeBool(_.alloc, tok.bool_val) catch return _.fail(BufferError.outOfMemory());
                return svalOk();
            },
            TokenKind.U8 => {
                if (_.buffering != BufferingState.Value) return _.fail(BufferError.unsupported("fragment", "u8"));
                _.parts.writeU8Part(_.alloc, @as(u8, @intCast(tok.u128_val))) catch return _.fail(BufferError.outOfMemory());
                return svalOk();
            },
            TokenKind.U16 => {
                if (_.buffering != BufferingState.Value) return _.fail(BufferError.unsupported("fragment", "u16"));
                _.parts.writeU16Part(_.alloc, @as(u16, @intCast(tok.u128_val))) catch return _.fail(BufferError.outOfMemory());
                return svalOk();
            },
            TokenKind.U32 => {
                if (_.buffering != BufferingState.Value) return _.fail(BufferError.unsupported("fragment", "u32"));
                _.parts.writeU32Part(_.alloc, @as(u32, @intCast(tok.u128_val))) catch return _.fail(BufferError.outOfMemory());
                return svalOk();
            },
            TokenKind.U64 => {
                if (_.buffering != BufferingState.Value) return _.fail(BufferError.unsupported("fragment", "u64"));
                _.parts.writeU64Part(_.alloc, @as(u64, @intCast(tok.u128_val))) catch return _.fail(BufferError.outOfMemory());
                return svalOk();
            },
            TokenKind.U128 => {
                if (_.buffering != BufferingState.Value) return _.fail(BufferError.unsupported("fragment", "u128"));
                _.parts.writeU128Part(_.alloc, tok.u128_val) catch return _.fail(BufferError.outOfMemory());
                return svalOk();
            },
            TokenKind.I8 => {
                if (_.buffering != BufferingState.Value) return _.fail(BufferError.unsupported("fragment", "i8"));
                _.parts.writeI8Part(_.alloc, @as(i8, @intCast(tok.i128_val))) catch return _.fail(BufferError.outOfMemory());
                return svalOk();
            },
            TokenKind.I16 => {
                if (_.buffering != BufferingState.Value) return _.fail(BufferError.unsupported("fragment", "i16"));
                _.parts.writeI16Part(_.alloc, @as(i16, @intCast(tok.i128_val))) catch return _.fail(BufferError.outOfMemory());
                return svalOk();
            },
            TokenKind.I32 => {
                if (_.buffering != BufferingState.Value) return _.fail(BufferError.unsupported("fragment", "i32"));
                _.parts.writeI32Part(_.alloc, @as(i32, @intCast(tok.i128_val))) catch return _.fail(BufferError.outOfMemory());
                return svalOk();
            },
            TokenKind.I64 => {
                if (_.buffering != BufferingState.Value) return _.fail(BufferError.unsupported("fragment", "i64"));
                _.parts.writeI64Part(_.alloc, @as(i64, @intCast(tok.i128_val))) catch return _.fail(BufferError.outOfMemory());
                return svalOk();
            },
            TokenKind.I128 => {
                if (_.buffering != BufferingState.Value) return _.fail(BufferError.unsupported("fragment", "i128"));
                _.parts.writeI128Part(_.alloc, tok.i128_val) catch return _.fail(BufferError.outOfMemory());
                return svalOk();
            },
            TokenKind.F32 => {
                if (_.buffering != BufferingState.Value) return _.fail(BufferError.unsupported("fragment", "f32"));
                _.parts.writeF32Part(_.alloc, tok.f32_val) catch return _.fail(BufferError.outOfMemory());
                return svalOk();
            },
            TokenKind.F64 => {
                if (_.buffering != BufferingState.Value) return _.fail(BufferError.unsupported("fragment", "f64"));
                _.parts.writeF64Part(_.alloc, tok.f64_val) catch return _.fail(BufferError.outOfMemory());
                return svalOk();
            },
            TokenKind.TextBegin => {
                if (_.buffering != BufferingState.Value) return _.fail(BufferError.unsupported("fragment", "text_begin"));
                _.active_text.clear();
                _.buffering = BufferingState.Text;
                return svalOk();
            },
            TokenKind.TextFragment => {
                if (_.buffering != BufferingState.Text) return _.fail(BufferError.outsideContainer("text_fragment"));
                if (e := _.active_text.pushFragment(_.alloc, tok.text_val)) return _.fail(e);
                return svalOk();
            },
            TokenKind.TextFragmentComputed => {
                if (_.buffering != BufferingState.Text) return _.fail(BufferError.outsideContainer("text_fragment_computed"));
                if (e := _.active_text.pushFragmentComputed(_.alloc, tok.text_val)) return _.fail(e);
                return svalOk();
            },
            TokenKind.TextEnd => {
                if (_.buffering != BufferingState.Text) return _.fail(BufferError.outsideContainer("text_end"));
                _.buffering = BufferingState.Value;
                if (b := _.active_text.asBorrowedStr()) {
                    _.parts.writeBorrowedText(_.alloc, b) catch return _.fail(BufferError.outOfMemory());
                } else {
                    _.parts.writeInlineText(_.alloc, _.active_text.asStr()) catch return _.fail(BufferError.outOfMemory());
                }
                _.active_text.clear();
                return svalOk();
            },
            TokenKind.BinaryBegin => {
                if (_.buffering != BufferingState.Value) return _.fail(BufferError.unsupported("fragment", "binary_begin"));
                _.active_binary.clear();
                _.buffering = BufferingState.Binary;
                return svalOk();
            },
            TokenKind.BinaryFragment => {
                if (_.buffering != BufferingState.Binary) return _.fail(BufferError.outsideContainer("binary_fragment"));
                if (e := _.active_binary.pushFragment(_.alloc, tok.bytes_val)) return _.fail(e);
                return svalOk();
            },
            TokenKind.BinaryFragmentComputed => {
                if (_.buffering != BufferingState.Binary) return _.fail(BufferError.outsideContainer("binary_fragment_computed"));
                if (e := _.active_binary.pushFragmentComputed(_.alloc, tok.bytes_val)) return _.fail(e);
                return svalOk();
            },
            TokenKind.BinaryEnd => {
                if (_.buffering != BufferingState.Binary) return _.fail(BufferError.outsideContainer("binary_end"));
                _.buffering = BufferingState.Value;
                if (b := _.active_binary.asBorrowedSlice()) {
                    _.parts.writeBorrowedBinary(_.alloc, b) catch return _.fail(BufferError.outOfMemory());
                } else {
                    _.parts.writeInlineBinary(_.alloc, _.active_binary.asSlice()) catch return _.fail(BufferError.outOfMemory());
                }
                _.active_binary.clear();
                return svalOk();
            },
            TokenKind.Tag => {
                if (_.buffering != BufferingState.Value) return _.fail(BufferError.unsupported("fragment", "tag"));
                _.parts.writeTagPart(_.alloc, tok.tag_val, tok.label_val, tok.index_val) catch return _.fail(BufferError.outOfMemory());
                return svalOk();
            },
            TokenKind.TagHint => {
                if (_.buffering != BufferingState.Value) return _.fail(BufferError.unsupported("fragment", "tag_hint"));
                if (t := tok.tag_val) {
                    _.parts.writeTagHintPart(_.alloc, t) catch return _.fail(BufferError.outOfMemory());
                }
                return svalOk();
            },
            TokenKind.MapBegin => return _.pushFrame(PartKind.Map, true, tok.num_entries, false, null, null, null),
            TokenKind.MapKeyBegin => {
                _.bumpParentEntryCount();
                return _.pushFrame(PartKind.MapKey, false, null, false, null, null, null);
            },
            TokenKind.MapKeyEnd => return _.popFrame(PartKind.MapKey),
            TokenKind.MapValueBegin => return _.pushFrame(PartKind.MapValue, false, null, false, null, null, null),
            TokenKind.MapValueEnd => return _.popFrame(PartKind.MapValue),
            TokenKind.MapEnd => return _.popFrame(PartKind.Map),
            TokenKind.SeqBegin => return _.pushFrame(PartKind.Seq, true, tok.num_entries, false, null, null, null),
            TokenKind.SeqValueBegin => {
                _.bumpParentEntryCount();
                return _.pushFrame(PartKind.SeqValue, false, null, false, null, null, null);
            },
            TokenKind.SeqValueEnd => return _.popFrame(PartKind.SeqValue),
            TokenKind.SeqEnd => return _.popFrame(PartKind.Seq),
            TokenKind.EnumBegin => return _.pushFrame(PartKind.Enum, false, null, true, tok.tag_val, tok.label_val, tok.index_val),
            TokenKind.EnumEnd => return _.popFrame(PartKind.Enum),
            TokenKind.TaggedBegin => return _.pushFrame(PartKind.Tagged, false, null, true, tok.tag_val, tok.label_val, tok.index_val),
            TokenKind.TaggedEnd => return _.popFrame(PartKind.Tagged),
            TokenKind.RecordBegin => return _.pushFrame(PartKind.Record, true, tok.num_entries, true, tok.tag_val, tok.label_val, tok.index_val),
            TokenKind.RecordValueBegin => {
                _.bumpParentEntryCount();
                return _.pushFrame(PartKind.RecordValue, false, null, true, tok.tag_val, tok.label_val, null);
            },
            TokenKind.RecordValueEnd => return _.popFrame(PartKind.RecordValue),
            TokenKind.RecordEnd => return _.popFrame(PartKind.Record),
            TokenKind.TupleBegin => return _.pushFrame(PartKind.Tuple, true, tok.num_entries, true, tok.tag_val, tok.label_val, tok.index_val),
            TokenKind.TupleValueBegin => {
                _.bumpParentEntryCount();
                return _.pushFrame(PartKind.TupleValue, false, null, true, tok.tag_val, null, tok.index_val);
            },
            TokenKind.TupleValueEnd => return _.popFrame(PartKind.TupleValue),
            TokenKind.TupleEnd => return _.popFrame(PartKind.Tuple),
            TokenKind.RecordTupleBegin => return _.pushFrame(PartKind.RecordTuple, true, tok.num_entries, true, tok.tag_val, tok.label_val, tok.index_val),
            TokenKind.RecordTupleValueBegin => {
                _.bumpParentEntryCount();
                return _.pushFrame(PartKind.RecordTupleValue, false, null, true, tok.tag_val, tok.label_val, tok.index_val);
            },
            TokenKind.RecordTupleValueEnd => return _.popFrame(PartKind.RecordTupleValue),
            TokenKind.RecordTupleEnd => return _.popFrame(PartKind.RecordTuple),
        }
    }

    /// Returns a `sval.DynStream` interface that writes directly into this `ValueBuf`.
    pub fn asDynStream(*_): DynStream {
        return DynStream.init(_, valueBufEmit, StreamCaps.full());
    }
}

fn valueBufEmit(ctx: *anyopaque, tok: Token): SvalResult {
    let vb: *ValueBuf = unsafe { @ptrCast(@alignCast(ctx)) };
    return vb.emitToken(tok);
}

/// Compact immutable buffered value (`sval_buffer::Value`).
pub struct BufferedValue {
    pub parts: RawParts,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.parts.deinit(alloc);
    }

    pub fn byteLen(): usize {
        return _.parts.len();
    }

    pub fn isEmpty(): bool {
        return _.parts.isEmpty();
    }

    pub fn clone(alloc: std.mem.Allocator): !BufferedValue {
        return BufferedValue {
            parts: try _.parts.clone(alloc),
        };
    }

    pub fn intoOwned(alloc: std.mem.Allocator): !BufferedValue {
        return BufferedValue {
            parts: try makeRawPartsOwned(alloc, &_.parts),
        };
    }

    pub fn streamTo(*_, dst: *DynStream): SvalResult {
        return streamRawParts(&_.parts, _.parts.bytes.items, dst);
    }
}
