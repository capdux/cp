// Streaming JSON formatter implementing `sval::Stream` (serde-compatible JSON output).
// Ported 1:1 from crates.io/sval_json@2.22.0 src/to_fmt.rs.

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
    NUMBER,
    RUST_OPTION_NONE,
    VALUE_IDENT,
    formatI128,
    formatU128,
    formatF32,
    formatF64,
} from "../../sval/src/index.cp";
import { JSON_VALUE, JSON_TEXT, JSON_NUMBER } from "./tags.cp";
import { JsonError } from "./error.cp";

const std = @import("std");

// ============================================================================
// JSON String Escaping Table (from miniserde / sval_json)
// ============================================================================

const BB: u8 = 'b'; // \x08
const TT: u8 = 't'; // \x09
const NN: u8 = 'n'; // \x0A
const FF: u8 = 'f'; // \x0C
const RR: u8 = 'r'; // \x0D
const QU: u8 = '"'; // \x22
const BS: u8 = '\\'; // \x5C
const UU: u8 = 'u'; // \x00..\x1F

const ESCAPE_TABLE: [256]u8 = [
    UU, UU, UU, UU, UU, UU, UU, UU, BB, TT, NN, UU, FF, RR, UU, UU,
    UU, UU, UU, UU, UU, UU, UU, UU, UU, UU, UU, UU, UU, UU, UU, UU,
    0,  0,  QU, 0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,
    0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,
    0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,
    0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  BS, 0,  0,  0,
    0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,
    0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,
    0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,
    0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,
    0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,
    0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,
    0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,
    0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,
    0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,
    0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,
];

const HEX_DIGITS: []const u8 = "0123456789abcdef";

// ============================================================================
// TextHandler & NumberTextHandler
// ============================================================================

pub enum TextHandlerKind {
    Escaped,
    Native,
    Number,
}

/// Normalizes arbitrary `sval::tags::NUMBER` decimal text into strict RFC 8259 JSON numbers:
/// strips leading zeroes (except `0.x`), strips leading `+`, converts `nan`/`inf` to `null`.
pub struct NumberTextHandler {
    pub at_start: bool,
    pub sign_negative: bool,
    pub leading_zeroes: usize,
    pub is_nan_or_infinity: bool,

    pub static fn init(): NumberTextHandler {
        return NumberTextHandler {
            at_start: true,
            sign_negative: false,
            leading_zeroes: 0,
            is_nan_or_infinity: false,
        };
    }

    pub fn writeFragment(*_, v: []const u8, out: *std.ArrayList(u8), allocator: std.mem.Allocator): bool {
        if (_.is_nan_or_infinity) {
            return true;
        }
        let range_start: usize = 0;
        let range_end: usize = 0;
        let i: usize = 0;
        while (i < v.len) {
            const b = v[i];
            if (b == '0' && _.at_start) {
                _.leading_zeroes += 1;
                range_start += 1;
                range_end += 1;
            } else if (b >= '0' && b <= '9') {
                if (_.at_start && _.sign_negative) {
                    out.append(allocator, '-') catch return false;
                }
                _.at_start = false;
                range_end += 1;
            } else if (b == '.') {
                if (_.at_start) {
                    if (_.sign_negative) {
                        out.append(allocator, '-') catch return false;
                    }
                    out.append(allocator, '0') catch return false;
                }
                _.at_start = false;
                range_end += 1;
            } else if (b == '-' && _.at_start) {
                _.sign_negative = true;
                range_start += 1;
                range_end += 1;
            } else if (b == '+' && _.at_start) {
                range_start += 1;
                range_end += 1;
            } else if (b == 's' || b == 'n' || b == 'i' || b == 'S' || b == 'N' || b == 'I') {
                _.is_nan_or_infinity = true;
                _.at_start = false;
                out.appendSlice(allocator, "null") catch return false;
                range_start = 0;
                range_end = 0;
                break;
            } else {
                range_end += 1;
            }
            i += 1;
        }
        if (range_end > range_start) {
            out.appendSlice(allocator, v[range_start..range_end]) catch return false;
        }
        return true;
    }

    pub fn finish(*_, out: *std.ArrayList(u8), allocator: std.mem.Allocator): bool {
        if (_.at_start) {
            out.append(allocator, '0') catch return false;
        }
        return true;
    }
}

/// Write JSON-escaped string bytes (without surrounding quotes) into `out`.
pub fn escapeStrToList(value: []const u8, out: *std.ArrayList(u8), allocator: std.mem.Allocator): bool {
    let start: usize = 0;
    let i: usize = 0;
    while (i < value.len) {
        const byte = value[i];
        const esc = ESCAPE_TABLE[byte];
        if (esc == 0) {
            i += 1;
            continue;
        }
        if (start < i) {
            out.appendSlice(allocator, value[start..i]) catch return false;
        }
        if (esc == BB) {
            out.appendSlice(allocator, "\\b") catch return false;
        } else if (esc == TT) {
            out.appendSlice(allocator, "\\t") catch return false;
        } else if (esc == NN) {
            out.appendSlice(allocator, "\\n") catch return false;
        } else if (esc == FF) {
            out.appendSlice(allocator, "\\f") catch return false;
        } else if (esc == RR) {
            out.appendSlice(allocator, "\\r") catch return false;
        } else if (esc == QU) {
            out.appendSlice(allocator, "\\\"") catch return false;
        } else if (esc == BS) {
            out.appendSlice(allocator, "\\\\") catch return false;
        } else {
            out.appendSlice(allocator, "\\u00") catch return false;
            out.append(allocator, HEX_DIGITS[@as(usize, byte >> 4)]) catch return false;
            out.append(allocator, HEX_DIGITS[@as(usize, byte & 0x0F)]) catch return false;
        }
        start = i + 1;
        i += 1;
    }
    if (start < value.len) {
        out.appendSlice(allocator, value[start..]) catch return false;
    }
    return true;
}

// ============================================================================
// JsonFormatter (`sval_json::Formatter`)
// ============================================================================

/// Streaming JSON formatter that implements `sval::Stream` into a byte buffer.
pub struct JsonFormatter {
    pub out: std.ArrayList(u8),
    pub allocator: std.mem.Allocator,
    pub is_internally_tagged: bool,
    pub is_current_depth_empty: bool,
    pub is_text_quoted: bool,
    pub text_handler: TextHandlerKind,
    pub number_handler: NumberTextHandler,
    pub err: JsonError?,

    pub static fn init(allocator: std.mem.Allocator): JsonFormatter {
        return JsonFormatter {
            out: std.ArrayList(u8).empty,
            allocator: allocator,
            is_internally_tagged: false,
            is_current_depth_empty: true,
            is_text_quoted: true,
            text_handler: TextHandlerKind.Escaped,
            number_handler: NumberTextHandler.init(),
            err: null,
        };
    }

    pub fn deinit(*_) {
        _.out.deinit(_.allocator);
    }

    pub fn reset(*_) {
        _.out.clearRetainingCapacity();
        _.is_internally_tagged = false;
        _.is_current_depth_empty = true;
        _.is_text_quoted = true;
        _.text_handler = TextHandlerKind.Escaped;
        _.number_handler = NumberTextHandler.init();
        _.err = null;
    }

    pub fn asStr(): []const u8 {
        return _.out.items;
    }

    pub fn toOwnedSlice(*_): ![]u8 {
        return try _.out.toOwnedSlice(_.allocator);
    }

    fn setErr(*_, e: JsonError): SvalResult {
        _.err = e;
        return SvalResult.fail(SvalError.custom(e.description()));
    }

    fn writeByte(*_, b: u8): SvalResult {
        _.out.append(_.allocator, b) catch {
            return _.setErr(JsonError.bufferOverflow());
        };
        return svalOk();
    }

    fn writeStr(*_, s: []const u8): SvalResult {
        _.out.appendSlice(_.allocator, s) catch {
            return _.setErr(JsonError.bufferOverflow());
        };
        return svalOk();
    }

    fn writeEscaped(*_, s: []const u8): SvalResult {
        if (!escapeStrToList(s, &_.out, _.allocator)) {
            return _.setErr(JsonError.bufferOverflow());
        }
        return svalOk();
    }

    fn internallyTaggedBegin(*_, label: Label?, index: Index?): SvalResult {
        if (_.is_internally_tagged) {
            _.is_internally_tagged = false;
            if (label != null) {
                return _.internallyTaggedMapBeginLabel(label.?.asStr());
            } else if (index != null) {
                if (idx64 := index.?.toI64()) {
                    return _.internallyTaggedMapBeginIndex(idx64);
                }
            }
        }
        return svalOk();
    }

    fn internallyTaggedEnd(*_, label: Label?, index: Index?): SvalResult {
        let has_idx = false;
        if (index != null) {
            has_idx = index.?.toI64() != null;
        }
        _.is_internally_tagged = (label != null) || has_idx;
        return svalOk();
    }

    fn internallyTaggedMapBeginLabel(*_, label: []const u8): SvalResult {
        const r1 = _.mapBegin();
        if (!r1.ok) return r1;
        const r2 = _.mapKeyBegin();
        if (!r2.ok) return r2;
        const r3 = _.writeEscaped(label);
        if (!r3.ok) return r3;
        return _.mapKeyEnd();
    }

    fn internallyTaggedMapBeginIndex(*_, idx: i64): SvalResult {
        const r1 = _.mapBegin();
        if (!r1.ok) return r1;
        const r2 = _.mapKeyBegin();
        if (!r2.ok) return r2;
        const r3 = _.emitI128(@as(i128, idx));
        if (!r3.ok) return r3;
        return _.mapKeyEnd();
    }

    fn internallyTaggedMapEnd(*_): SvalResult {
        return _.mapEnd();
    }

    fn emitNull(*_): SvalResult {
        _.is_current_depth_empty = false;
        return _.writeStr("null");
    }

    fn emitBool(*_, v: bool): SvalResult {
        _.is_current_depth_empty = false;
        return _.writeStr(if (v) "true" else "false");
    }

    fn textBegin(*_): SvalResult {
        _.is_current_depth_empty = false;
        if (_.is_text_quoted) {
            return _.writeByte('"');
        }
        return svalOk();
    }

    fn textFragment(*_, v: []const u8): SvalResult {
        switch (_.text_handler) {
            TextHandlerKind.Escaped => return _.writeEscaped(v),
            TextHandlerKind.Native => return _.writeStr(v),
            TextHandlerKind.Number => {
                if (!_.number_handler.writeFragment(v, &_.out, _.allocator)) {
                    return _.setErr(JsonError.bufferOverflow());
                }
                return svalOk();
            },
        }
    }

    fn textEnd(*_): SvalResult {
        if (_.is_text_quoted) {
            return _.writeByte('"');
        }
        return svalOk();
    }

    fn emitU128(*_, v: u128): SvalResult {
        _.is_current_depth_empty = false;
        let buf: [48]u8 = undefined;
        return _.writeStr(formatU128(v, buf[0..]));
    }

    fn emitI128(*_, v: i128): SvalResult {
        _.is_current_depth_empty = false;
        let buf: [48]u8 = undefined;
        return _.writeStr(formatI128(v, buf[0..]));
    }

    fn emitF32(*_, v: f32): SvalResult {
        _.is_current_depth_empty = false;
        if (std.math.isNan(v) || std.math.isInf(v)) {
            return _.emitNull();
        }
        let buf: [64]u8 = undefined;
        return _.writeStr(formatF32(v, buf[0..]));
    }

    fn emitF64(*_, v: f64): SvalResult {
        _.is_current_depth_empty = false;
        if (std.math.isNan(v) || std.math.isInf(v)) {
            return _.emitNull();
        }
        let buf: [64]u8 = undefined;
        return _.writeStr(formatF64(v, buf[0..]));
    }

    fn mapBegin(*_): SvalResult {
        if (!_.is_text_quoted) {
            return _.setErr(JsonError.invalidKey());
        }
        _.is_current_depth_empty = true;
        return _.writeByte('{');
    }

    fn mapKeyBegin(*_): SvalResult {
        _.is_text_quoted = false;
        _.is_internally_tagged = false;
        if (!_.is_current_depth_empty) {
            return _.writeStr(",\"");
        }
        return _.writeByte('"');
    }

    fn mapKeyEnd(*_): SvalResult {
        const r = _.writeStr("\":");
        if (!r.ok) return r;
        _.is_text_quoted = true;
        return svalOk();
    }

    fn mapEnd(*_): SvalResult {
        _.is_current_depth_empty = false;
        return _.writeByte('}');
    }

    fn seqBegin(*_): SvalResult {
        if (!_.is_text_quoted) {
            return _.setErr(JsonError.invalidKey());
        }
        _.is_current_depth_empty = true;
        return _.writeByte('[');
    }

    fn seqValueBegin(*_): SvalResult {
        _.is_internally_tagged = false;
        if (!_.is_current_depth_empty) {
            return _.writeByte(',');
        }
        return svalOk();
    }

    fn seqEnd(*_): SvalResult {
        _.is_current_depth_empty = false;
        return _.writeByte(']');
    }

    fn enumBegin(*_, label: Label?, index: Index?): SvalResult {
        const r = _.internallyTaggedBegin(label, index);
        if (!r.ok) return r;
        _.is_internally_tagged = true;
        _.is_current_depth_empty = true;
        return svalOk();
    }

    fn enumEnd(*_, tag: Tag?, label: Label?, index: Index?): SvalResult {
        if (_.is_current_depth_empty) {
            const r = _.emitTag(tag, label, index);
            if (!r.ok) return r;
        }
        if (_.is_internally_tagged) {
            return _.internallyTaggedMapEnd();
        }
        return _.internallyTaggedEnd(label, index);
    }

    fn taggedBegin(*_, tag: Tag?, label: Label?, index: Index?): SvalResult {
        if (tag != null) {
            const t = tag.?;
            if (t.eql(JSON_TEXT)) {
                _.text_handler = TextHandlerKind.Native;
            } else if (t.eql(JSON_VALUE)) {
                _.is_text_quoted = false;
                _.text_handler = TextHandlerKind.Native;
            } else if (t.eql(NUMBER)) {
                _.is_text_quoted = false;
                if (_.text_handler == TextHandlerKind.Escaped) {
                    _.text_handler = TextHandlerKind.Number;
                    _.number_handler = NumberTextHandler.init();
                }
            } else if (t.eql(JSON_NUMBER)) {
                _.is_text_quoted = false;
                _.text_handler = TextHandlerKind.Native;
            }
        }
        const r = _.internallyTaggedBegin(label, index);
        if (!r.ok) return r;
        _.is_current_depth_empty = true;
        return svalOk();
    }

    fn taggedEnd(*_, tag: Tag?, label: Label?, index: Index?): SvalResult {
        if (tag != null) {
            const t = tag.?;
            if (t.eql(JSON_TEXT)) {
                _.text_handler = TextHandlerKind.Escaped;
            } else if (t.eql(JSON_VALUE)) {
                _.is_text_quoted = true;
                _.text_handler = TextHandlerKind.Escaped;
            } else if (t.eql(NUMBER)) {
                _.is_text_quoted = true;
                if (_.text_handler == TextHandlerKind.Number) {
                    _.text_handler = TextHandlerKind.Escaped;
                    if (!_.number_handler.finish(&_.out, _.allocator)) {
                        return _.setErr(JsonError.bufferOverflow());
                    }
                }
            } else if (t.eql(JSON_NUMBER)) {
                _.is_text_quoted = true;
                _.text_handler = TextHandlerKind.Escaped;
            }
        }
        if (_.is_current_depth_empty) {
            const r = _.emitTag(tag, label, index);
            if (!r.ok) return r;
        }
        return _.internallyTaggedEnd(label, index);
    }

    fn emitTag(*_, tag: Tag?, label: Label?, index: Index?): SvalResult {
        _.is_internally_tagged = false;
        _.is_current_depth_empty = false;
        if (tag != null && tag.?.eql(RUST_OPTION_NONE)) {
            return _.emitNull();
        }
        if (label != null) {
            const r1 = _.textBegin();
            if (!r1.ok) return r1;
            const r2 = _.textFragment(label.?.asStr());
            if (!r2.ok) return r2;
            return _.textEnd();
        }
        if (index != null) {
            if (idx64 := index.?.toI64()) {
                return _.emitI128(@as(i128, idx64));
            }
        }
        return _.emitNull();
    }

    fn recordBegin(*_, label: Label?, index: Index?): SvalResult {
        const r = _.internallyTaggedBegin(label, index);
        if (!r.ok) return r;
        return _.mapBegin();
    }

    fn recordValueBegin(*_, label: Label): SvalResult {
        _.is_internally_tagged = false;
        if (!_.is_current_depth_empty) {
            const r = _.writeStr(",\"");
            if (!r.ok) return r;
        } else {
            const r = _.writeByte('"');
            if (!r.ok) return r;
        }
        if (label.tag() != null && label.tag().?.eql(VALUE_IDENT)) {
            const r = _.writeStr(label.asStr());
            if (!r.ok) return r;
        } else {
            const r = _.writeEscaped(label.asStr());
            if (!r.ok) return r;
        }
        return _.writeStr("\":");
    }

    fn recordEnd(*_, label: Label?, index: Index?): SvalResult {
        const r = _.mapEnd();
        if (!r.ok) return r;
        return _.internallyTaggedEnd(label, index);
    }

    fn tupleBegin(*_, label: Label?, index: Index?): SvalResult {
        const r = _.internallyTaggedBegin(label, index);
        if (!r.ok) return r;
        return _.seqBegin();
    }

    fn tupleEnd(*_, label: Label?, index: Index?): SvalResult {
        const r = _.seqEnd();
        if (!r.ok) return r;
        return _.internallyTaggedEnd(label, index);
    }

    /// Handle an incoming `sval` token.
    pub fn onToken(*_, tok: Token): SvalResult {
        switch (tok.kind) {
            TokenKind.Null => return _.emitNull(),
            TokenKind.Bool => return _.emitBool(tok.bool_val),
            TokenKind.TextBegin => return _.textBegin(),
            TokenKind.TextFragment, TokenKind.TextFragmentComputed => return _.textFragment(tok.text_val),
            TokenKind.TextEnd => return _.textEnd(),
            TokenKind.U8, TokenKind.U16, TokenKind.U32, TokenKind.U64, TokenKind.U128 => return _.emitU128(tok.u128_val),
            TokenKind.I8, TokenKind.I16, TokenKind.I32, TokenKind.I64, TokenKind.I128 => return _.emitI128(tok.i128_val),
            TokenKind.F32 => return _.emitF32(tok.f32_val),
            TokenKind.F64 => return _.emitF64(tok.f64_val),
            TokenKind.MapBegin => return _.mapBegin(),
            TokenKind.MapKeyBegin => return _.mapKeyBegin(),
            TokenKind.MapKeyEnd => return _.mapKeyEnd(),
            TokenKind.MapValueBegin, TokenKind.MapValueEnd => return svalOk(),
            TokenKind.MapEnd => return _.mapEnd(),
            TokenKind.SeqBegin => return _.seqBegin(),
            TokenKind.SeqValueBegin => return _.seqValueBegin(),
            TokenKind.SeqValueEnd => return svalOk(),
            TokenKind.SeqEnd => return _.seqEnd(),
            TokenKind.EnumBegin => return _.enumBegin(tok.label_val, tok.index_val),
            TokenKind.EnumEnd => return _.enumEnd(tok.tag_val, tok.label_val, tok.index_val),
            TokenKind.TaggedBegin => return _.taggedBegin(tok.tag_val, tok.label_val, tok.index_val),
            TokenKind.TaggedEnd => return _.taggedEnd(tok.tag_val, tok.label_val, tok.index_val),
            TokenKind.Tag => return _.emitTag(tok.tag_val, tok.label_val, tok.index_val),
            TokenKind.TagHint => return svalOk(),
            TokenKind.RecordBegin => return _.recordBegin(tok.label_val, tok.index_val),
            TokenKind.RecordValueBegin => return _.recordValueBegin(tok.label_val.?),
            TokenKind.RecordValueEnd => return svalOk(),
            TokenKind.RecordEnd => return _.recordEnd(tok.label_val, tok.index_val),
            TokenKind.TupleBegin => return _.tupleBegin(tok.label_val, tok.index_val),
            TokenKind.TupleValueBegin => return _.seqValueBegin(),
            TokenKind.TupleValueEnd => return svalOk(),
            TokenKind.TupleEnd => return _.tupleEnd(tok.label_val, tok.index_val),
            TokenKind.RecordTupleBegin => return _.recordBegin(tok.label_val, tok.index_val),
            TokenKind.RecordTupleValueBegin => return _.recordValueBegin(tok.label_val.?),
            TokenKind.RecordTupleValueEnd => return svalOk(),
            TokenKind.RecordTupleEnd => return _.recordEnd(tok.label_val, tok.index_val),
            else => return svalOk(),
        }
    }

    /// Return a `sval::DynStream` backed by this JSON formatter.
    pub fn asStream(*_): DynStream {
        const caps = StreamCaps {
            native_binary: false,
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
        return DynStream.init(unsafe { @ptrCast(_) }, jsonFormatterEmit, caps);
    }
}

fn jsonFormatterEmit(ctx: *anyopaque, tok: Token): SvalResult {
    let f: *JsonFormatter = unsafe { @ptrCast(@alignCast(ctx)) };
    return f.onToken(tok);
}
