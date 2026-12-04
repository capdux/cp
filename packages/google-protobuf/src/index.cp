// Source: crates.io/prost (https://github.com/tokio-rs/prost)
// @cap/google-protobuf — 1:1 pure CP port of Rust `prost` 0.13.5 Protocol Buffers
// wire format, varint/zigzag/scalar/bytes/string/message/group/map codecs,
// Message/Name/Oneof/Enumeration traits, and google.protobuf wrapper types.

import { U64Decode } from "../../unsigned-varint/src/index.cp";
import {
    SliceBuf,
    SliceBufMut,
    decode_varint,
    zigzag_decode_i64,
} from "./encoding_varint.cp";
import {
    WireType,
    DecodeContext,
    MIN_TAG,
    MAX_TAG,
    encode_key,
    decode_key,
    skip_field,
    uint64_codec,
    sint64_codec,
    fixed32_codec,
    fixed64_codec,
    bytes_codec,
} from "./encoding_wire.cp";

export * from "./error.cp";
export * from "./encoding_varint.cp";
export * from "./encoding_wire.cp";
export * from "./encoding_map.cp";
export * from "./message.cp";

// ===========================================================================
// Legacy Compatibility Thin Wrappers (2-5 line delegates to the 1:1 prost kernel)
// ===========================================================================

/// Wire type constant for varints (legacy alias for `WireType.Varint`).
pub const WIRE_VARINT: u8 = 0;
/// Wire type constant for 64-bit fixed values (legacy alias for `WireType.SixtyFourBit`).
pub const WIRE_I64: u8 = 1;
/// Wire type constant for length-delimited values (legacy alias for `WireType.LengthDelimited`).
pub const WIRE_LEN: u8 = 2;
/// Wire type constant for 32-bit fixed values (legacy alias for `WireType.ThirtyTwoBit`).
pub const WIRE_I32: u8 = 5;

/// Decoded field key result (legacy wrapper around `DecodedKey`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct FieldTag {
    pub field_number: u32,
    pub wire_type: u8,
    pub bytes_read: usize,
    pub ok: bool,
}

/// Decoded length-delimited slice range (legacy wrapper).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct BytesField {
    pub start: usize,
    pub len: usize,
    pub next_pos: usize,
    pub ok: bool,
}

/// Decoded ZigZag `sint64` value result (legacy wrapper).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Sint64Decode {
    pub value: i64,
    pub bytes_read: usize,
    pub ok: bool,
}

fn legacyWireType(wt: u8): WireType? {
    if (wt == WIRE_VARINT) { return .Varint; }
    if (wt == WIRE_I64) { return .SixtyFourBit; }
    if (wt == WIRE_LEN) { return .LengthDelimited; }
    if (wt == WIRE_I32) { return .ThirtyTwoBit; }
    return null;
}

/// Legacy wrapper: encodes a field tag and wire type into `out`, returning bytes written or 0.
pub fn encodeTag(field_number: u32, wire_type: u8, out: []u8): usize {
    let wt = legacyWireType(wire_type) ?? return 0;
    if (field_number < MIN_TAG || field_number > MAX_TAG) { return 0; }
    let wbuf = SliceBufMut.new(out);
    encode_key(field_number, wt, *wbuf);
    return wbuf.written();
}

/// Legacy wrapper: decodes a field tag and wire type from `buf`.
pub fn decodeTag(buf: []const u8): FieldTag {
    let rbuf = SliceBuf.new(buf);
    let res = decode_key(*rbuf);
    if (!res.is_ok || legacyWireType(res.value.wire_type.as_u8()) == null) {
        return FieldTag{ field_number: 0, wire_type: 0, bytes_read: 0, ok: false };
    }
    return FieldTag{ field_number: res.value.tag, wire_type: res.value.wire_type.as_u8(), bytes_read: rbuf.pos, ok: true };
}

/// Legacy wrapper: encodes a `uint64` varint field into `out`.
pub fn encodeVarintField(field_number: u32, val: u64, out: []u8): usize {
    if (field_number < MIN_TAG || field_number > MAX_TAG || out.len < uint64_codec.encoded_len(field_number, val)) { return 0; }
    let wbuf = SliceBufMut.new(out);
    uint64_codec.encode(field_number, val, *wbuf);
    return wbuf.written();
}

/// Legacy wrapper: encodes a ZigZag `sint64` field into `out`.
pub fn encodeSint64Field(field_number: u32, val: i64, out: []u8): usize {
    if (field_number < MIN_TAG || field_number > MAX_TAG || out.len < sint64_codec.encoded_len(field_number, val)) { return 0; }
    let wbuf = SliceBufMut.new(out);
    sint64_codec.encode(field_number, val, *wbuf);
    return wbuf.written();
}

/// Legacy wrapper: decodes an unsigned varint value starting at `buf[pos..]`.
pub fn decodeVarintValue(buf: []const u8, pos: usize): U64Decode {
    if (pos >= buf.len) { return U64Decode{ ok: false, value: 0, bytes_read: 0 }; }
    let rbuf = SliceBuf.from_offset(buf, pos);
    let res = decode_varint(*rbuf);
    if (!res.is_ok) { return U64Decode{ ok: false, value: 0, bytes_read: 0 }; }
    return U64Decode{ ok: true, value: res.value, bytes_read: rbuf.pos - pos };
}

/// Legacy wrapper: decodes a ZigZag `sint64` value starting at `buf[pos..]`.
pub fn decodeSint64Value(buf: []const u8, pos: usize): Sint64Decode {
    let d = decodeVarintValue(buf, pos);
    if (!d.ok) { return Sint64Decode{ value: 0, bytes_read: 0, ok: false }; }
    return Sint64Decode{ value: zigzag_decode_i64(d.value), bytes_read: d.bytes_read, ok: true };
}

/// Legacy wrapper: encodes a `fixed32` field into `out`.
pub fn encodeFixed32Field(field_number: u32, val: u32, out: []u8): usize {
    if (field_number < MIN_TAG || field_number > MAX_TAG || out.len < fixed32_codec.encoded_len(field_number, val)) { return 0; }
    let wbuf = SliceBufMut.new(out);
    fixed32_codec.encode(field_number, val, *wbuf);
    return wbuf.written();
}

/// Legacy wrapper: decodes a little-endian `u32` at `buf[pos..]`.
pub fn decodeFixed32(buf: []const u8, pos: usize): u32 {
    if (pos > buf.len || buf.len - pos < 4) { return 0; }
    let rbuf = SliceBuf.from_offset(buf, pos);
    return rbuf.get_u32_le();
}

/// Legacy wrapper: encodes a `fixed64` field into `out`.
pub fn encodeFixed64Field(field_number: u32, val: u64, out: []u8): usize {
    if (field_number < MIN_TAG || field_number > MAX_TAG || out.len < fixed64_codec.encoded_len(field_number, val)) { return 0; }
    let wbuf = SliceBufMut.new(out);
    fixed64_codec.encode(field_number, val, *wbuf);
    return wbuf.written();
}

/// Legacy wrapper: decodes a little-endian `u64` at `buf[pos..]`.
pub fn decodeFixed64(buf: []const u8, pos: usize): u64 {
    if (pos > buf.len || buf.len - pos < 8) { return 0; }
    let rbuf = SliceBuf.from_offset(buf, pos);
    return rbuf.get_u64_le();
}

/// Legacy wrapper: encodes a length-delimited `bytes`/`string` field into `out`.
pub fn encodeBytesField(field_number: u32, payload: string, out: []u8): usize {
    if (field_number < MIN_TAG || field_number > MAX_TAG || out.len < bytes_codec.encoded_len(field_number, payload)) { return 0; }
    let wbuf = SliceBufMut.new(out);
    bytes_codec.encode(field_number, payload, *wbuf);
    return wbuf.written();
}

/// Legacy wrapper: decodes a length-delimited field's `[start..start+len)` range at `buf[pos..]`.
pub fn decodeBytesField(buf: []const u8, pos: usize): BytesField {
    if (pos >= buf.len) { return BytesField{ start: 0, len: 0, next_pos: 0, ok: false }; }
    let rbuf = SliceBuf.from_offset(buf, pos);
    let len_res = decode_varint(*rbuf);
    if (!len_res.is_ok || len_res.value > (rbuf.remaining() as u64)) { return BytesField{ start: 0, len: 0, next_pos: 0, ok: false }; }
    let plen: usize = len_res.value as usize;
    return BytesField{ start: rbuf.pos, len: plen, next_pos: rbuf.pos + plen, ok: true };
}

/// Legacy wrapper: skips a field of `wire_type` starting at `buf[pos..]`, returning next offset or `-1`.
pub fn skipField(buf: []const u8, pos: usize, wire_type: u8): i64 {
    let wt = legacyWireType(wire_type) ?? return -1;
    if (pos > buf.len) { return -1; }
    let rbuf = SliceBuf.from_offset(buf, pos);
    let st = skip_field(wt, 1, *rbuf, DecodeContext.default());
    return if (st.is_ok) (rbuf.pos as i64) else -1;
}
