// quick-protobuf/src/sizeofs.cp
// Wire-type constants, tag helpers, and binary encoded size calculations
// matching crates.io/quick-protobuf@0.8.1 (src/sizeofs.rs).

/// Wire type 0: int32, int64, uint32, uint64, sint32, sint64, bool, enum.
pub const WIRE_TYPE_VARINT: u8 = 0;
/// Wire type 1: fixed64, sfixed64, double.
pub const WIRE_TYPE_FIXED64: u8 = 1;
/// Wire type 2: string, bytes, embedded messages, packed repeated fields.
pub const WIRE_TYPE_LENGTH_DELIMITED: u8 = 2;
/// Wire type 3: start group (deprecated).
pub const WIRE_TYPE_START_GROUP: u8 = 3;
/// Wire type 4: end group (deprecated).
pub const WIRE_TYPE_END_GROUP: u8 = 4;
/// Wire type 5: fixed32, sfixed32, float.
pub const WIRE_TYPE_FIXED32: u8 = 5;

/// Constructs a protobuf field tag from a field number and wire type.
pub fn makeTag(field_number: u32, wire_type: u8): u32 {
    return (field_number << 3) | ((wire_type & 0x7) as u32);
}

/// Extracts the field number from a protobuf tag.
pub fn tagFieldNumber(tag: u32): u32 {
    return tag >> 3;
}

/// Extracts the 3-bit wire type from a protobuf tag.
pub fn tagWireType(tag: u32): u8 {
    return (tag & 0x7) as u8;
}

/// ZigZag-encodes a signed 32-bit integer into an unsigned 32-bit integer.
pub fn zigzagEncode32(v: i32): u32 {
    const u: u32 = @bitCast(v);
    const sign: u32 = @bitCast(v >> 31);
    return (u << 1) ^ sign;
}

/// ZigZag-decodes an unsigned 32-bit integer into a signed 32-bit integer.
pub fn zigzagDecode32(n: u32): i32 {
    const half: i32 = @bitCast(n >> 1);
    const lsb: i32 = @intCast(n & 1);
    return half ^ (-lsb);
}

/// ZigZag-encodes a signed 64-bit integer into an unsigned 64-bit integer.
pub fn zigzagEncode64(v: i64): u64 {
    const u: u64 = @bitCast(v);
    const sign: u64 = @bitCast(v >> 63);
    return (u << 1) ^ sign;
}

/// ZigZag-decodes an unsigned 64-bit integer into a signed 64-bit integer.
pub fn zigzagDecode64(n: u64): i64 {
    const half: i64 = @bitCast(n >> 1);
    const lsb: i64 = @intCast(n & 1);
    return half ^ (-lsb);
}

/// Computes the binary size of a varint-encoded u64.
pub fn sizeofVarint(v: u64): usize {
    if (v <= 0x7F) return 1;
    if (v <= 0x3FFF) return 2;
    if (v <= 0x1FFFFF) return 3;
    if (v <= 0xFFFFFFF) return 4;
    if (v <= 0x7FFFFFFFF) return 5;
    if (v <= 0x3FFFFFFFFFF) return 6;
    if (v <= 0x1FFFFFFFFFFFF) return 7;
    if (v <= 0xFFFFFFFFFFFFFF) return 8;
    if (v <= 0x7FFFFFFFFFFFFFFF) return 9;
    return 10;
}

/// Computes the binary size of a length-delimited chunk (wire type 2):
/// varint(len) + len.
pub fn sizeofLen(len: usize): usize {
    return sizeofVarint(len as u64) + len;
}

/// Computes the binary size of a varint-encoded tag.
pub fn sizeofTag(tag: u32): usize {
    return sizeofVarint(tag as u64);
}

/// Computes the binary size of a varint-encoded int32 (sign-extended to 64 bits).
pub fn sizeofInt32(v: i32): usize {
    const ext: i64 = v as i64;
    const u: u64 = @bitCast(ext);
    return sizeofVarint(u);
}

/// Computes the binary size of a varint-encoded int64.
pub fn sizeofInt64(v: i64): usize {
    const u: u64 = @bitCast(v);
    return sizeofVarint(u);
}

/// Computes the binary size of a varint-encoded uint32.
pub fn sizeofUint32(v: u32): usize {
    return sizeofVarint(v as u64);
}

/// Computes the binary size of a varint-encoded uint64.
pub fn sizeofUint64(v: u64): usize {
    return sizeofVarint(v);
}

/// Computes the binary size of a ZigZag varint-encoded sint32.
pub fn sizeofSint32(v: i32): usize {
    return sizeofVarint(zigzagEncode32(v) as u64);
}

/// Computes the binary size of a ZigZag varint-encoded sint64.
pub fn sizeofSint64(v: i64): usize {
    return sizeofVarint(zigzagEncode64(v));
}

/// Computes the binary size of a varint-encoded bool (always 1).
pub fn sizeofBool(_v: bool): usize {
    return 1;
}

/// Computes the binary size of a varint-encoded enum (encoded as int32).
pub fn sizeofEnum(v: i32): usize {
    return sizeofInt32(v);
}

/// Computes the binary size of a fixed32 / sfixed32 / float (always 4).
pub fn sizeofFixed32(): usize {
    return 4;
}

/// Computes the binary size of a fixed64 / sfixed64 / double (always 8).
pub fn sizeofFixed64(): usize {
    return 8;
}

/// Computes the binary size of a length-delimited byte slice (tag excluded).
pub fn sizeofBytes(bytes: []const u8): usize {
    return sizeofLen(bytes.len);
}

/// Computes the binary size of a length-delimited UTF-8 string (tag excluded).
pub fn sizeofString(s: []const u8): usize {
    return sizeofLen(s.len);
}

export {
    WIRE_TYPE_VARINT,
    WIRE_TYPE_FIXED64,
    WIRE_TYPE_LENGTH_DELIMITED,
    WIRE_TYPE_START_GROUP,
    WIRE_TYPE_END_GROUP,
    WIRE_TYPE_FIXED32,
    makeTag,
    tagFieldNumber,
    tagWireType,
    zigzagEncode32,
    zigzagDecode32,
    zigzagEncode64,
    zigzagDecode64,
    sizeofVarint,
    sizeofLen,
    sizeofTag,
    sizeofInt32,
    sizeofInt64,
    sizeofUint32,
    sizeofUint64,
    sizeofSint32,
    sizeofSint64,
    sizeofBool,
    sizeofEnum,
    sizeofFixed32,
    sizeofFixed64,
    sizeofBytes,
    sizeofString,
};
