// Stream state-machine validator for sval.
// Ensures every `sval::Stream` event sequence obeys the formal nesting grammar.

import { SvalResult, SvalError, SvalErrorKind, svalOk } from "./result.cp";
import { Tag } from "./tags.cp";
import { Label, Index } from "./data.cp";
import { Token, TokenKind } from "./token.cp";
import { DynStream, StreamCaps } from "./stream.cp";

pub const MAX_STREAM_DEPTH: usize = 64;

/// Active frame on the validator's nesting stack.
pub enum FrameKind {
    Root,
    Text,
    Binary,
    Seq,
    SeqValue,
    Map,
    MapKey,
    MapValue,
    MapAfterKey,
    Record,
    RecordValue,
    Tuple,
    TupleValue,
    RecordTuple,
    RecordTupleValue,
    Tagged,
    Enum,
}

/// Frame metadata stored per nesting level.
pub struct StreamFrame {
    pub kind: FrameKind,
    pub expected_len: usize?,
    pub actual_count: usize,
    pub has_value: bool,
}

/// Validating wrapper around a `DynStream` that enforces `sval`'s streaming grammar.
///
/// Can also be used standalone (with `inner = null`) as a pure stream validator.
pub struct StreamValidator {
    pub stack: [64]StreamFrame,
    pub depth: usize,
    pub completed: bool,
    pub total_tokens: usize,
    pub inner: (*DynStream)?,

    pub static fn init(inner: (*DynStream)?): StreamValidator {
        let frames: [64]StreamFrame = undefined;
        frames[0] = StreamFrame {
            kind: FrameKind.Root,
            expected_len: null,
            actual_count: 0,
            has_value: false,
        };
        return StreamValidator {
            stack: frames,
            depth: 1,
            completed: false,
            total_tokens: 0,
            inner: inner,
        };
    }

    pub fn reset(*_) {
        _.stack[0] = StreamFrame {
            kind: FrameKind.Root,
            expected_len: null,
            actual_count: 0,
            has_value: false,
        };
        _.depth = 1;
        _.completed = false;
        _.total_tokens = 0;
    }

    pub fn currentKind(): FrameKind {
        return _.stack[_.depth - 1].kind;
    }

    pub fn isComplete(): bool {
        return _.depth == 1 && _.completed;
    }

    fn pushFrame(*_, kind: FrameKind, expected_len: usize?): SvalResult {
        if (_.depth >= MAX_STREAM_DEPTH) {
            return SvalResult.fail(SvalError.invalidState("maximum stream nesting depth exceeded"));
        }
        _.stack[_.depth] = StreamFrame {
            kind: kind,
            expected_len: expected_len,
            actual_count: 0,
            has_value: false,
        };
        _.depth += 1;
        return svalOk();
    }

    fn popFrame(*_, expected: FrameKind): SvalResult {
        if (_.depth <= 1) {
            return SvalResult.fail(SvalError.invalidState("unexpected end token at root"));
        }
        if (_.stack[_.depth - 1].kind != expected) {
            return SvalResult.fail(SvalError.invalidState("mismatched container end token"));
        }
        _.depth -= 1;
        return svalOk();
    }

    fn canAcceptValue(): bool {
        const k = _.currentKind();
        switch (k) {
            FrameKind.Root => return !_.completed,
            FrameKind.SeqValue,
            FrameKind.MapKey,
            FrameKind.MapValue,
            FrameKind.RecordValue,
            FrameKind.TupleValue,
            FrameKind.RecordTupleValue,
            FrameKind.Tagged,
            FrameKind.Enum => return true,
            else => return false,
        }
    }

    fn markValueEmitted(*_) {
        if (_.depth == 1) {
            _.completed = true;
        } else {
            _.stack[_.depth - 1].has_value = true;
        }
    }

    /// Validate a single token and optionally forward it to `inner`.
    pub fn onToken(*_, tok: Token): SvalResult {
        _.total_tokens += 1;
        switch (tok.kind) {
            TokenKind.Null,
            TokenKind.Bool,
            TokenKind.U8,
            TokenKind.U16,
            TokenKind.U32,
            TokenKind.U64,
            TokenKind.U128,
            TokenKind.I8,
            TokenKind.I16,
            TokenKind.I32,
            TokenKind.I64,
            TokenKind.I128,
            TokenKind.F32,
            TokenKind.F64,
            TokenKind.Tag => {
                if (!_.canAcceptValue()) {
                    return SvalResult.fail(SvalError.invalidState("primitive value not allowed in current state"));
                }
                _.markValueEmitted();
            },
            TokenKind.TagHint => {
                // Tag hints may appear before a value or container
            },
            TokenKind.TextBegin => {
                if (!_.canAcceptValue()) {
                    return SvalResult.fail(SvalError.invalidState("text_begin not allowed in current state"));
                }
                const r = _.pushFrame(FrameKind.Text, tok.num_entries);
                if (!r.ok) return r;
            },
            TokenKind.TextFragment, TokenKind.TextFragmentComputed => {
                if (_.currentKind() != FrameKind.Text) {
                    return SvalResult.fail(SvalError.invalidState("text_fragment outside text_begin/text_end"));
                }
                _.stack[_.depth - 1].actual_count += tok.text_val.len;
            },
            TokenKind.TextEnd => {
                const r = _.popFrame(FrameKind.Text);
                if (!r.ok) return r;
                _.markValueEmitted();
            },
            TokenKind.BinaryBegin => {
                if (!_.canAcceptValue()) {
                    return SvalResult.fail(SvalError.invalidState("binary_begin not allowed in current state"));
                }
                const r = _.pushFrame(FrameKind.Binary, tok.num_entries);
                if (!r.ok) return r;
            },
            TokenKind.BinaryFragment, TokenKind.BinaryFragmentComputed => {
                if (_.currentKind() != FrameKind.Binary) {
                    return SvalResult.fail(SvalError.invalidState("binary_fragment outside binary_begin/binary_end"));
                }
                _.stack[_.depth - 1].actual_count += tok.bytes_val.len;
            },
            TokenKind.BinaryEnd => {
                const r = _.popFrame(FrameKind.Binary);
                if (!r.ok) return r;
                _.markValueEmitted();
            },
            TokenKind.SeqBegin => {
                if (!_.canAcceptValue()) {
                    return SvalResult.fail(SvalError.invalidState("seq_begin not allowed in current state"));
                }
                const r = _.pushFrame(FrameKind.Seq, tok.num_entries);
                if (!r.ok) return r;
            },
            TokenKind.SeqValueBegin => {
                if (_.currentKind() != FrameKind.Seq) {
                    return SvalResult.fail(SvalError.invalidState("seq_value_begin outside seq"));
                }
                _.stack[_.depth - 1].actual_count += 1;
                const r = _.pushFrame(FrameKind.SeqValue, null);
                if (!r.ok) return r;
            },
            TokenKind.SeqValueEnd => {
                const r = _.popFrame(FrameKind.SeqValue);
                if (!r.ok) return r;
            },
            TokenKind.SeqEnd => {
                const r = _.popFrame(FrameKind.Seq);
                if (!r.ok) return r;
                _.markValueEmitted();
            },
            TokenKind.MapBegin => {
                if (!_.canAcceptValue()) {
                    return SvalResult.fail(SvalError.invalidState("map_begin not allowed in current state"));
                }
                const r = _.pushFrame(FrameKind.Map, tok.num_entries);
                if (!r.ok) return r;
            },
            TokenKind.MapKeyBegin => {
                if (_.currentKind() != FrameKind.Map) {
                    return SvalResult.fail(SvalError.invalidState("map_key_begin outside map"));
                }
                _.stack[_.depth - 1].actual_count += 1;
                const r = _.pushFrame(FrameKind.MapKey, null);
                if (!r.ok) return r;
            },
            TokenKind.MapKeyEnd => {
                const r = _.popFrame(FrameKind.MapKey);
                if (!r.ok) return r;
                const r2 = _.pushFrame(FrameKind.MapAfterKey, null);
                if (!r2.ok) return r2;
            },
            TokenKind.MapValueBegin => {
                const r = _.popFrame(FrameKind.MapAfterKey);
                if (!r.ok) return r;
                const r2 = _.pushFrame(FrameKind.MapValue, null);
                if (!r2.ok) return r2;
            },
            TokenKind.MapValueEnd => {
                const r = _.popFrame(FrameKind.MapValue);
                if (!r.ok) return r;
            },
            TokenKind.MapEnd => {
                const r = _.popFrame(FrameKind.Map);
                if (!r.ok) return r;
                _.markValueEmitted();
            },
            TokenKind.RecordBegin => {
                if (!_.canAcceptValue()) {
                    return SvalResult.fail(SvalError.invalidState("record_begin not allowed in current state"));
                }
                const r = _.pushFrame(FrameKind.Record, tok.num_entries);
                if (!r.ok) return r;
            },
            TokenKind.RecordValueBegin => {
                if (_.currentKind() != FrameKind.Record) {
                    return SvalResult.fail(SvalError.invalidState("record_value_begin outside record"));
                }
                _.stack[_.depth - 1].actual_count += 1;
                const r = _.pushFrame(FrameKind.RecordValue, null);
                if (!r.ok) return r;
            },
            TokenKind.RecordValueEnd => {
                const r = _.popFrame(FrameKind.RecordValue);
                if (!r.ok) return r;
            },
            TokenKind.RecordEnd => {
                const r = _.popFrame(FrameKind.Record);
                if (!r.ok) return r;
                _.markValueEmitted();
            },
            TokenKind.TupleBegin => {
                if (!_.canAcceptValue()) {
                    return SvalResult.fail(SvalError.invalidState("tuple_begin not allowed in current state"));
                }
                const r = _.pushFrame(FrameKind.Tuple, tok.num_entries);
                if (!r.ok) return r;
            },
            TokenKind.TupleValueBegin => {
                if (_.currentKind() != FrameKind.Tuple) {
                    return SvalResult.fail(SvalError.invalidState("tuple_value_begin outside tuple"));
                }
                _.stack[_.depth - 1].actual_count += 1;
                const r = _.pushFrame(FrameKind.TupleValue, null);
                if (!r.ok) return r;
            },
            TokenKind.TupleValueEnd => {
                const r = _.popFrame(FrameKind.TupleValue);
                if (!r.ok) return r;
            },
            TokenKind.TupleEnd => {
                const r = _.popFrame(FrameKind.Tuple);
                if (!r.ok) return r;
                _.markValueEmitted();
            },
            TokenKind.RecordTupleBegin => {
                if (!_.canAcceptValue()) {
                    return SvalResult.fail(SvalError.invalidState("record_tuple_begin not allowed in current state"));
                }
                const r = _.pushFrame(FrameKind.RecordTuple, tok.num_entries);
                if (!r.ok) return r;
            },
            TokenKind.RecordTupleValueBegin => {
                if (_.currentKind() != FrameKind.RecordTuple) {
                    return SvalResult.fail(SvalError.invalidState("record_tuple_value_begin outside record_tuple"));
                }
                _.stack[_.depth - 1].actual_count += 1;
                const r = _.pushFrame(FrameKind.RecordTupleValue, null);
                if (!r.ok) return r;
            },
            TokenKind.RecordTupleValueEnd => {
                const r = _.popFrame(FrameKind.RecordTupleValue);
                if (!r.ok) return r;
            },
            TokenKind.RecordTupleEnd => {
                const r = _.popFrame(FrameKind.RecordTuple);
                if (!r.ok) return r;
                _.markValueEmitted();
            },
            TokenKind.TaggedBegin => {
                if (!_.canAcceptValue()) {
                    return SvalResult.fail(SvalError.invalidState("tagged_begin not allowed in current state"));
                }
                const r = _.pushFrame(FrameKind.Tagged, null);
                if (!r.ok) return r;
            },
            TokenKind.TaggedEnd => {
                const r = _.popFrame(FrameKind.Tagged);
                if (!r.ok) return r;
                _.markValueEmitted();
            },
            TokenKind.EnumBegin => {
                if (!_.canAcceptValue()) {
                    return SvalResult.fail(SvalError.invalidState("enum_begin not allowed in current state"));
                }
                const r = _.pushFrame(FrameKind.Enum, null);
                if (!r.ok) return r;
            },
            TokenKind.EnumEnd => {
                const r = _.popFrame(FrameKind.Enum);
                if (!r.ok) return r;
                _.markValueEmitted();
            },
        }

        if (_.inner != null) {
            return _.inner.?.replayOne(tok);
        }
        return svalOk();
    }

    pub fn asStream(*_): DynStream {
        return DynStream.init(unsafe { @ptrCast(_) }, validatorEmit, StreamCaps.full());
    }
}

fn validatorEmit(ctx: *anyopaque, tok: Token): SvalResult {
    let v: *StreamValidator = unsafe { @ptrCast(@alignCast(ctx)) };
    return v.onToken(tok);
}
