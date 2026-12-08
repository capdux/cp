// Streaming `Debug`-like writer implementing `sval::Stream` over a `DynTokenWrite`.
// Ported 1:1 from crates.io/sval_fmt@2.22.0 src/writer.rs.

import {
    SvalResult,
    SvalError,
    svalOk,
    Tag,
    Label,
    Index,
    Token,
    TokenKind,
    DynStream,
    StreamCaps,
} from "../../sval/src/index.cp";
import { NUMBER } from "./tags.cp";
import { FmtResult, DynTokenWrite } from "./token_write.cp";

fn fmtToSval(r: FmtResult): SvalResult {
    if (r.ok) return svalOk();
    return SvalResult.fail(SvalError.init());
}

/// A stream that writes `sval` values using a Rust `Debug`-like format.
///
/// The target for the writer is a `DynTokenWrite`. Standard buffers can be
/// adapted into a `DynTokenWrite` via `PlainWrite`.
pub struct FmtWriter {
    pub is_current_depth_empty: bool,
    pub is_number: bool,
    pub out: DynTokenWrite,

    /// Wrap the given `DynTokenWrite` into an `FmtWriter`.
    pub static fn init(out: DynTokenWrite): FmtWriter {
        return FmtWriter {
            is_current_depth_empty: true,
            is_number: false,
            out: out,
        };
    }

    pub fn emitNull(*_): SvalResult {
        return fmtToSval(_.out.writeNull());
    }

    pub fn emitBool(*_, value: bool): SvalResult {
        return fmtToSval(_.out.writeBool(value));
    }

    pub fn textBegin(*_): SvalResult {
        if (_.is_number) {
            return svalOk();
        }
        return fmtToSval(_.out.writeTextQuote());
    }

    pub fn textFragment(*_, fragment: []const u8): SvalResult {
        if (_.is_number) {
            return fmtToSval(_.out.writeNumber(fragment));
        }
        return fmtToSval(_.out.writeText(fragment));
    }

    pub fn textEnd(*_): SvalResult {
        if (_.is_number) {
            return svalOk();
        }
        return fmtToSval(_.out.writeTextQuote());
    }

    pub fn binaryBegin(*_): SvalResult {
        return _.seqBegin();
    }

    pub fn binaryFragment(*_, fragment: []const u8): SvalResult {
        let i: usize = 0;
        while (i < fragment.len) {
            const r1 = _.seqValueBegin();
            if (!r1.ok) return r1;
            const r2 = _.emitU8(fragment[i]);
            if (!r2.ok) return r2;
            const r3 = _.seqValueEnd();
            if (!r3.ok) return r3;
            i += 1;
        }
        return svalOk();
    }

    pub fn binaryEnd(*_): SvalResult {
        return _.seqEnd();
    }

    pub fn emitU8(*_, value: u8): SvalResult {
        return fmtToSval(_.out.writeU8(value));
    }

    pub fn emitU16(*_, value: u16): SvalResult {
        return fmtToSval(_.out.writeU16(value));
    }

    pub fn emitU32(*_, value: u32): SvalResult {
        return fmtToSval(_.out.writeU32(value));
    }

    pub fn emitU64(*_, value: u64): SvalResult {
        return fmtToSval(_.out.writeU64(value));
    }

    pub fn emitU128(*_, value: u128): SvalResult {
        return fmtToSval(_.out.writeU128(value));
    }

    pub fn emitI8(*_, value: i8): SvalResult {
        return fmtToSval(_.out.writeI8(value));
    }

    pub fn emitI16(*_, value: i16): SvalResult {
        return fmtToSval(_.out.writeI16(value));
    }

    pub fn emitI32(*_, value: i32): SvalResult {
        return fmtToSval(_.out.writeI32(value));
    }

    pub fn emitI64(*_, value: i64): SvalResult {
        return fmtToSval(_.out.writeI64(value));
    }

    pub fn emitI128(*_, value: i128): SvalResult {
        return fmtToSval(_.out.writeI128(value));
    }

    pub fn emitF32(*_, value: f32): SvalResult {
        return fmtToSval(_.out.writeF32(value));
    }

    pub fn emitF64(*_, value: f64): SvalResult {
        return fmtToSval(_.out.writeF64(value));
    }

    pub fn mapBegin(*_): SvalResult {
        _.is_number = false;
        _.is_current_depth_empty = true;
        return fmtToSval(_.out.writeMapBegin());
    }

    pub fn mapKeyBegin(*_): SvalResult {
        return fmtToSval(_.out.writeMapKeyBegin(_.is_current_depth_empty));
    }

    pub fn mapKeyEnd(*_): SvalResult {
        return fmtToSval(_.out.writeMapValueBegin(_.is_current_depth_empty));
    }

    pub fn mapValueBegin(*_): SvalResult {
        return svalOk();
    }

    pub fn mapValueEnd(*_): SvalResult {
        _.is_current_depth_empty = false;
        return svalOk();
    }

    pub fn mapEnd(*_): SvalResult {
        return fmtToSval(_.out.writeMapEnd(_.is_current_depth_empty));
    }

    pub fn seqBegin(*_): SvalResult {
        _.is_number = false;
        _.is_current_depth_empty = true;
        return fmtToSval(_.out.writeSeqBegin());
    }

    pub fn seqValueBegin(*_): SvalResult {
        return fmtToSval(_.out.writeSeqValueBegin(_.is_current_depth_empty));
    }

    pub fn seqValueEnd(*_): SvalResult {
        _.is_current_depth_empty = false;
        return svalOk();
    }

    pub fn seqEnd(*_): SvalResult {
        return fmtToSval(_.out.writeSeqEnd(_.is_current_depth_empty));
    }

    pub fn enumBegin(*_): SvalResult {
        _.is_current_depth_empty = true;
        return svalOk();
    }

    pub fn enumEnd(*_, tag: Tag?, label: Label?, index: Index?): SvalResult {
        if (_.is_current_depth_empty) {
            return _.emitTag(tag, label, index);
        }
        return svalOk();
    }

    pub fn taggedBegin(*_, tag: Tag?, label: Label?, index: Index?): SvalResult {
        * = index;
        _.is_current_depth_empty = false;

        if (tag != null && tag.?.eql(NUMBER)) {
            _.is_number = true;
        }

        if (label != null) {
            const r1 = fmtToSval(_.out.writeTupleType(label.?.asStr()));
            if (!r1.ok) return r1;
            const r2 = fmtToSval(_.out.writeTupleBegin());
            if (!r2.ok) return r2;
        }

        return svalOk();
    }

    pub fn taggedEnd(*_, tag: Tag?, label: Label?, index: Index?): SvalResult {
        * = index;
        if (tag != null && tag.?.eql(NUMBER)) {
            _.is_number = false;
        }

        if (label != null) {
            return fmtToSval(_.out.writeTupleEnd(false));
        }

        return svalOk();
    }

    pub fn emitTag(*_, tag: Tag?, label: Label?, index: Index?): SvalResult {
        * = tag;
        * = index;
        _.is_current_depth_empty = false;

        if (label != null) {
            return fmtToSval(_.out.writeType(label.?.asStr()));
        }
        return _.emitNull();
    }

    pub fn recordBegin(*_, label: Label?): SvalResult {
        _.is_number = false;
        _.is_current_depth_empty = true;

        if (label != null) {
            const r1 = fmtToSval(_.out.writeRecordType(label.?.asStr()));
            if (!r1.ok) return r1;
        }

        return fmtToSval(_.out.writeRecordBegin());
    }

    pub fn recordValueBegin(*_, label: Label): SvalResult {
        return fmtToSval(_.out.writeRecordValueBegin(label.asStr(), _.is_current_depth_empty));
    }

    pub fn recordValueEnd(*_): SvalResult {
        _.is_current_depth_empty = false;
        return svalOk();
    }

    pub fn recordEnd(*_): SvalResult {
        return fmtToSval(_.out.writeRecordEnd(_.is_current_depth_empty));
    }

    pub fn tupleBegin(*_, label: Label?): SvalResult {
        _.is_number = false;
        _.is_current_depth_empty = true;

        if (label != null) {
            const r1 = fmtToSval(_.out.writeTupleType(label.?.asStr()));
            if (!r1.ok) return r1;
        }

        return fmtToSval(_.out.writeTupleBegin());
    }

    pub fn tupleValueBegin(*_): SvalResult {
        return fmtToSval(_.out.writeTupleValueBegin(_.is_current_depth_empty));
    }

    pub fn tupleValueEnd(*_): SvalResult {
        _.is_current_depth_empty = false;
        return svalOk();
    }

    pub fn tupleEnd(*_): SvalResult {
        return fmtToSval(_.out.writeTupleEnd(_.is_current_depth_empty));
    }

    /// Dispatch a single `sval::Token` into the underlying `DynTokenWrite`.
    pub fn onToken(*_, tok: Token): SvalResult {
        switch (tok.kind) {
            TokenKind.Null => return _.emitNull(),
            TokenKind.Bool => return _.emitBool(tok.bool_val),
            TokenKind.TextBegin => return _.textBegin(),
            TokenKind.TextFragment, TokenKind.TextFragmentComputed => return _.textFragment(tok.text_val),
            TokenKind.TextEnd => return _.textEnd(),
            TokenKind.BinaryBegin => return _.binaryBegin(),
            TokenKind.BinaryFragment, TokenKind.BinaryFragmentComputed => return _.binaryFragment(tok.bytes_val),
            TokenKind.BinaryEnd => return _.binaryEnd(),
            TokenKind.U8 => return _.emitU8(@truncate(tok.u128_val)),
            TokenKind.U16 => return _.emitU16(@truncate(tok.u128_val)),
            TokenKind.U32 => return _.emitU32(@truncate(tok.u128_val)),
            TokenKind.U64 => return _.emitU64(@truncate(tok.u128_val)),
            TokenKind.U128 => return _.emitU128(tok.u128_val),
            TokenKind.I8 => return _.emitI8(@truncate(tok.i128_val)),
            TokenKind.I16 => return _.emitI16(@truncate(tok.i128_val)),
            TokenKind.I32 => return _.emitI32(@truncate(tok.i128_val)),
            TokenKind.I64 => return _.emitI64(@truncate(tok.i128_val)),
            TokenKind.I128 => return _.emitI128(tok.i128_val),
            TokenKind.F32 => return _.emitF32(tok.f32_val),
            TokenKind.F64 => return _.emitF64(tok.f64_val),
            TokenKind.MapBegin => return _.mapBegin(),
            TokenKind.MapKeyBegin => return _.mapKeyBegin(),
            TokenKind.MapKeyEnd => return _.mapKeyEnd(),
            TokenKind.MapValueBegin => return _.mapValueBegin(),
            TokenKind.MapValueEnd => return _.mapValueEnd(),
            TokenKind.MapEnd => return _.mapEnd(),
            TokenKind.SeqBegin => return _.seqBegin(),
            TokenKind.SeqValueBegin => return _.seqValueBegin(),
            TokenKind.SeqValueEnd => return _.seqValueEnd(),
            TokenKind.SeqEnd => return _.seqEnd(),
            TokenKind.EnumBegin => return _.enumBegin(),
            TokenKind.EnumEnd => return _.enumEnd(tok.tag_val, tok.label_val, tok.index_val),
            TokenKind.TaggedBegin => return _.taggedBegin(tok.tag_val, tok.label_val, tok.index_val),
            TokenKind.TaggedEnd => return _.taggedEnd(tok.tag_val, tok.label_val, tok.index_val),
            TokenKind.Tag => return _.emitTag(tok.tag_val, tok.label_val, tok.index_val),
            TokenKind.TagHint => return svalOk(),
            TokenKind.RecordBegin => return _.recordBegin(tok.label_val),
            TokenKind.RecordValueBegin => return _.recordValueBegin(tok.label_val.?),
            TokenKind.RecordValueEnd => return _.recordValueEnd(),
            TokenKind.RecordEnd => return _.recordEnd(),
            TokenKind.TupleBegin => return _.tupleBegin(tok.label_val),
            TokenKind.TupleValueBegin => return _.tupleValueBegin(),
            TokenKind.TupleValueEnd => return _.tupleValueEnd(),
            TokenKind.TupleEnd => return _.tupleEnd(),
            TokenKind.RecordTupleBegin => return _.recordBegin(tok.label_val),
            TokenKind.RecordTupleValueBegin => return _.recordValueBegin(tok.label_val.?),
            TokenKind.RecordTupleValueEnd => return _.recordValueEnd(),
            TokenKind.RecordTupleEnd => return _.recordEnd(),
        }
    }

    /// Return a `sval::DynStream` backed by this `FmtWriter`.
    pub fn asStream(*_): DynStream {
        const caps = StreamCaps {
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
        return DynStream.init(unsafe { @ptrCast(_) }, fmtWriterEmit, caps);
    }
}

fn fmtWriterEmit(ctx: *anyopaque, tok: Token): SvalResult {
    let w: *FmtWriter = unsafe { @ptrCast(@alignCast(ctx)) };
    return w.onToken(tok);
}
