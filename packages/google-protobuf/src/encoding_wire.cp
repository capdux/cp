// Source: crates.io/prost (https://github.com/tokio-rs/prost)
// WireType, DecodeContext, key/skip_field codecs, BytesAdapter, and migrated
// varint!/fixed_width!/length_delimited!/encode_repeated!/merge_repeated_numeric!
// codecs (1:1 port of prost/src/encoding/{wire_type.rs, mod.rs}).

import {
    FEATURE_RECURSION_LIMIT,
    DecodeError,
    DecodeResult,
    DecodeStatus,
} from "./error.cp";
import {
    Bytes,
    ByteVec,
    SliceBuf,
    SliceBufMut,
    StringBuf,
    is_valid_utf8,
    encode_varint,
    encode_varint_vec,
    encoded_len_varint,
    decode_varint,
    zigzag_encode_i32,
    zigzag_decode_i32,
    zigzag_encode_i64,
    zigzag_decode_i64,
} from "./encoding_varint.cp";

// ===========================================================================
// WireType (1:1 port of prost/src/encoding/wire_type.rs)
// ===========================================================================

/// Represents the wire type for Protocol Buffers encoding.
///
/// The integer discriminant is equivalent to the encoded 3-bit wire type value.
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub enum WireType: u8 {
    /// Variable-length integer: `int32`, `int64`, `uint32`, `uint64`, `sint32`, `sint64`, `bool`, `enum`.
    Varint = 0,
    /// Fixed 64-bit little-endian: `fixed64`, `sfixed64`, `double`.
    SixtyFourBit = 1,
    /// Length-delimited payload: `string`, `bytes`, embedded messages, packed repeated fields.
    LengthDelimited = 2,
    /// Start of a deprecated proto2 group.
    StartGroup = 3,
    /// End of a deprecated proto2 group.
    EndGroup = 4,
    /// Fixed 32-bit little-endian: `fixed32`, `sfixed32`, `float`.
    ThirtyTwoBit = 5,

    /// Converts a raw `u64` wire type discriminant into a `WireType`
    /// (1:1 port of `impl TryFrom<u64> for WireType`).
    static fn try_from(value: u64): DecodeResult<WireType> {
        switch (value) {
            0 => return DecodeResult<WireType>.ok(.Varint),
            1 => return DecodeResult<WireType>.ok(.SixtyFourBit),
            2 => return DecodeResult<WireType>.ok(.LengthDelimited),
            3 => return DecodeResult<WireType>.ok(.StartGroup),
            4 => return DecodeResult<WireType>.ok(.EndGroup),
            5 => return DecodeResult<WireType>.ok(.ThirtyTwoBit),
            else => return DecodeResult<WireType>.fail(
                DecodeError.new("invalid wire type value"),
                .Varint,
            ),
        }
    }

    /// Returns the 3-bit integer value of this wire type.
    fn as_u8(): u8 {
        return _ as u8;
    }

    /// Returns the canonical human-readable name of this wire type.
    fn label(): string {
        switch (_) {
            .Varint => return "Varint",
            .SixtyFourBit => return "SixtyFourBit",
            .LengthDelimited => return "LengthDelimited",
            .StartGroup => return "StartGroup",
            .EndGroup => return "EndGroup",
            .ThirtyTwoBit => return "ThirtyTwoBit",
        }
    }
}

/// Checks that the `expected` wire type matches the `actual` wire type,
/// or returns a `DecodeStatus` error.
@inline
pub fn check_wire_type(expected: WireType, actual: WireType): DecodeStatus {
    if (expected != actual) {
        return DecodeStatus.fail_msg("invalid wire type");
    }
    return DecodeStatus.ok();
}

// ===========================================================================
// DecodeContext & Recursion Limit (1:1 port of prost/src/encoding.rs)
// ===========================================================================

/// Default nesting recursion limit matching the C++ Protobuf and Rust `prost` default (100).
@cfg(FEATURE_RECURSION_LIMIT)
pub const RECURSION_LIMIT: u32 = 100;

/// Additional information passed to every decode/merge function.
///
/// The context should be passed by value and can be freely copied. When passing
/// to a function which is decoding a nested object, call `enter_recursion()`.
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct DecodeContext {
    /// How many times we can recurse in the current decode stack before hitting
    /// `RECURSION_LIMIT`.
    pub recurse_count: u32 = 100;

    /// Creates a new `DecodeContext` initialized with `RECURSION_LIMIT`.
    @cfg(FEATURE_RECURSION_LIMIT)
    @inline
    pub static fn default(): DecodeContext {
        return DecodeContext{ recurse_count: RECURSION_LIMIT };
    }

    /// Creates a `DecodeContext` when recursion limits are disabled.
    @cfg(not(FEATURE_RECURSION_LIMIT))
    @inline
    pub static fn default(): DecodeContext {
        return DecodeContext{ recurse_count: 0 };
    }

    /// Creates a `DecodeContext` with an explicit recursion budget.
    @inline
    pub static fn with_limit(limit: u32): DecodeContext {
        return DecodeContext{ recurse_count: limit };
    }

    /// Call this function before recursively decoding a nested message or group.
    ///
    /// Returns a new `DecodeContext` with decremented recursion budget; continue to use
    /// the original context at the previous level of recursion.
    @cfg(FEATURE_RECURSION_LIMIT)
    @inline
    pub fn enter_recursion(): DecodeContext {
        let next: u32 = if (_.recurse_count > 0) _.recurse_count - 1 else 0;
        return DecodeContext{ recurse_count: next };
    }

    /// No-op recursion step when recursion limits are disabled.
    @cfg(not(FEATURE_RECURSION_LIMIT))
    @inline
    pub fn enter_recursion(): DecodeContext {
        return DecodeContext{ recurse_count: 0 };
    }

    /// Checks whether the recursion limit has been reached in the decode stack.
    ///
    /// Returns `Ok` if it is safe to continue recursing, or `Err("recursion limit reached")`.
    @cfg(FEATURE_RECURSION_LIMIT)
    @inline
    pub fn limit_reached(): DecodeStatus {
        if (_.recurse_count == 0) {
            return DecodeStatus.fail_msg("recursion limit reached");
        }
        return DecodeStatus.ok();
    }

    /// Always succeeds when recursion limits are disabled.
    @cfg(not(FEATURE_RECURSION_LIMIT))
    @inline
    pub fn limit_reached(): DecodeStatus {
        return DecodeStatus.ok();
    }
}

// ===========================================================================
// Field Key Codec, merge_loop, and skip_field
// ===========================================================================

/// Minimum valid Protobuf field tag number (`1`).
pub const MIN_TAG: u32 = 1;

/// Maximum valid Protobuf field tag number (`(1 << 29) - 1 = 536870911`).
pub const MAX_TAG: u32 = (1 << 29) - 1;

/// Decoded `(tag, wire_type)` pair returned by `decode_key`.
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub struct DecodedKey {
    /// Protobuf field tag (`1..=536870911`).
    pub tag: u32 = 0;
    /// Wire type of the following field payload.
    pub wire_type: WireType = .Varint;
}

/// Encodes a Protobuf field key (wire type designator + field tag) into `buf`.
@inline
pub fn encode_key(tag: u32, wire_type: WireType, buf: *SliceBufMut) {
    let key: u32 = (tag << 3) | (wire_type.as_u8() as u32);
    encode_varint(key as u64, buf);
}

/// Encodes a Protobuf field key into a growable `ByteVec`.
@inline
pub fn encode_key_vec(tag: u32, wire_type: WireType, buf: *ByteVec) {
    let key: u32 = (tag << 3) | (wire_type.as_u8() as u32);
    encode_varint_vec(key as u64, buf);
}

/// Decodes a Protobuf field key (wire type designator + field tag) from `buf`.
@inline
pub fn decode_key(buf: *SliceBuf): DecodeResult<DecodedKey> {
    let empty_key = DecodedKey{ tag: 0, wire_type: .Varint };
    let key_res = decode_varint(buf);
    if (!key_res.is_ok) {
        return DecodeResult<DecodedKey>.fail(key_res.err, empty_key);
    }
    let key: u64 = key_res.value;
    if (key > 0xFFFFFFFF) {
        return DecodeResult<DecodedKey>.fail(DecodeError.new("invalid key value"), empty_key);
    }
    let wt_res = WireType.try_from(key & 0x07);
    if (!wt_res.is_ok) {
        return DecodeResult<DecodedKey>.fail(wt_res.err, empty_key);
    }
    let tag: u32 = (key as u32) >> 3;
    if (tag < MIN_TAG) {
        return DecodeResult<DecodedKey>.fail(DecodeError.new("invalid tag value: 0"), empty_key);
    }
    return DecodeResult<DecodedKey>.ok(DecodedKey{ tag: tag, wire_type: wt_res.value });
}

/// Returns the encoded byte width of a Protobuf field key with the given `tag`
/// (between 1 and 5 bytes, inclusive).
@inline
pub fn key_len(tag: u32): usize {
    return encoded_len_varint((tag << 3) as u64);
}

/// Helper function abstracting reading a length-delimiter prefix followed by decoding
/// values until the delimited byte count is exhausted.
pub fn merge_loop(
    comptime T: type,
    value: *T,
    buf: *SliceBuf,
    ctx: DecodeContext,
    merge_step: fn(*T, *SliceBuf, DecodeContext) DecodeStatus,
): DecodeStatus {
    let len_res = decode_varint(buf);
    if (!len_res.is_ok) {
        return DecodeStatus.fail(len_res.err);
    }
    let len: u64 = len_res.value;
    let remaining: usize = buf.remaining();
    if (len > (remaining as u64)) {
        return DecodeStatus.fail_msg("buffer underflow");
    }

    let limit: usize = remaining - (len as usize);
    while (buf.remaining() > limit) {
        let step_res = merge_step(value, buf, ctx);
        if (!step_res.is_ok) {
            return step_res;
        }
    }

    if (buf.remaining() != limit) {
        return DecodeStatus.fail_msg("delimited length exceeded");
    }
    return DecodeStatus.ok();
}

/// Skips an unknown Protobuf field of `wire_type` and `tag` in `buf`, enforcing recursion limits.
pub fn skip_field(
    wire_type: WireType,
    tag: u32,
    buf: *SliceBuf,
    ctx: DecodeContext,
): DecodeStatus {
    let lim = ctx.limit_reached();
    if (!lim.is_ok) {
        return lim;
    }

    let skip_len: u64 = 0;
    switch (wire_type) {
        .Varint => {
            let v = decode_varint(buf);
            if (!v.is_ok) {
                return DecodeStatus.fail(v.err);
            }
            skip_len = 0;
        },
        .ThirtyTwoBit => {
            skip_len = 4;
        },
        .SixtyFourBit => {
            skip_len = 8;
        },
        .LengthDelimited => {
            let l = decode_varint(buf);
            if (!l.is_ok) {
                return DecodeStatus.fail(l.err);
            }
            skip_len = l.value;
        },
        .StartGroup => {
            while (true) {
                let inner = decode_key(buf);
                if (!inner.is_ok) {
                    return DecodeStatus.fail(inner.err);
                }
                if (inner.value.wire_type == .EndGroup) {
                    if (inner.value.tag != tag) {
                        return DecodeStatus.fail_msg("unexpected end group tag");
                    }
                    skip_len = 0;
                    break;
                }
                let st = skip_field(
                    inner.value.wire_type,
                    inner.value.tag,
                    buf,
                    ctx.enter_recursion(),
                );
                if (!st.is_ok) {
                    return st;
                }
            }
        },
        .EndGroup => {
            return DecodeStatus.fail_msg("unexpected end group tag");
        },
    }

    if (skip_len > (buf.remaining() as u64)) {
        return DecodeStatus.fail_msg("buffer underflow");
    }
    buf.advance(skip_len as usize);
    return DecodeStatus.ok();
}

// ===========================================================================
// BytesAdapter Trait (1:1 port of prost::encoding::BytesAdapter)
// ===========================================================================

/// Adapter trait unifying `Bytes` and `ByteVec` (`Vec<u8>`) for `bytes::encode`/`bytes::merge`.
pub trait BytesAdapter {
    /// Returns the byte length of this buffer.
    fn byte_len(): usize;
    /// Returns true if the buffer is empty.
    fn byte_is_empty(): bool;
    /// Replaces contents of this buffer with `src`.
    fn replace_with_slice(*_, src: []const u8);
    /// Appends this buffer's bytes to `out`.
    fn append_to_slice_buf(out: *SliceBufMut);
    /// Appends this buffer's bytes to `out`.
    fn append_to_vec(out: *ByteVec);
}

impl BytesAdapter for Bytes {
    fn byte_len(): usize {
        return _.len();
    }

    fn byte_is_empty(): bool {
        return _.is_empty();
    }

    fn replace_with_slice(*_, src: []const u8) {
        _.data = src;
        _.cursor = 0;
    }

    fn append_to_slice_buf(out: *SliceBufMut) {
        out.put_slice(_.as_slice());
    }

    fn append_to_vec(out: *ByteVec) {
        out.put_slice(_.as_slice());
    }
}

impl BytesAdapter for ByteVec {
    fn byte_len(): usize {
        return _.len();
    }

    fn byte_is_empty(): bool {
        return _.is_empty();
    }

    fn replace_with_slice(*_, src: []const u8) {
        _.replace_slice(src);
    }

    fn append_to_slice_buf(out: *SliceBufMut) {
        out.put_slice(_.as_slice());
    }

    fn append_to_vec(out: *ByteVec) {
        out.put_slice(_.as_slice());
    }
}

// ===========================================================================
// Generic Repeated Helpers (Migrated from encode_repeated! & merge_repeated_numeric!)
// ===========================================================================

/// Generic helper migrated from `encode_repeated!($ty)`: encodes each slice element with `tag`.
pub fn encode_repeated_generic(
    comptime T: type,
    tag: u32,
    values: []const T,
    buf: *SliceBufMut,
    encode_one: fn(u32, T, *SliceBufMut) void,
) {
    let i: usize = 0;
    while (i < values.len) {
        encode_one(tag, values[i], buf);
        i += 1;
    }
}

/// Generic helper migrated from `merge_repeated_numeric!`: decodes packed or unpacked numeric values.
pub fn merge_repeated_numeric_generic(
    comptime T: type,
    wire_type: WireType,
    expected_wire_type: WireType,
    values: *std.ArrayListUnmanaged(T),
    allocator: std.mem.Allocator,
    buf: *SliceBuf,
    ctx: DecodeContext,
    merge_one: fn(WireType, *T, *SliceBuf, DecodeContext) DecodeStatus,
): DecodeStatus {
    if (wire_type == .LengthDelimited) {
        // Packed repeated numeric encoding.
        let len_res = decode_varint(buf);
        if (!len_res.is_ok) {
            return DecodeStatus.fail(len_res.err);
        }
        let len: u64 = len_res.value;
        let remaining: usize = buf.remaining();
        if (len > (remaining as u64)) {
            return DecodeStatus.fail_msg("buffer underflow");
        }
        let limit: usize = remaining - (len as usize);
        while (buf.remaining() > limit) {
            let val: T = std.mem.zeroes(T);
            let st = merge_one(expected_wire_type, *val, buf, ctx);
            if (!st.is_ok) {
                return st;
            }
            values.append(allocator, val) catch {};
        }
        if (buf.remaining() != limit) {
            return DecodeStatus.fail_msg("delimited length exceeded");
        }
        return DecodeStatus.ok();
    } else {
        // Unpacked single-element numeric encoding.
        let chk = check_wire_type(expected_wire_type, wire_type);
        if (!chk.is_ok) {
            return chk;
        }
        let val: T = std.mem.zeroes(T);
        let st = merge_one(wire_type, *val, buf, ctx);
        if (!st.is_ok) {
            return st;
        }
        values.append(allocator, val) catch {};
        return DecodeStatus.ok();
    }
}

// ===========================================================================
// Varint Scalar Codecs (Migrated from prost `varint!` macro_rules!)
//   bool, int32, int64, uint32, uint64, sint32, sint64
// ===========================================================================

/// Encoding and decoding functions for Protobuf `bool` fields (migrated from `varint!(bool, ...)`).
pub static struct bool_codec {
    /// Encodes a `bool` field with `tag` into `buf`.
    pub fn encode(tag: u32, value: bool, buf: *SliceBufMut) {
        encode_key(tag, .Varint, buf);
        encode_varint(if (value) 1 else 0, buf);
    }

    /// Encodes a `bool` field with `tag` into a `ByteVec`.
    pub fn encode_vec(tag: u32, value: bool, buf: *ByteVec) {
        encode_key_vec(tag, .Varint, buf);
        encode_varint_vec(if (value) 1 else 0, buf);
    }

    /// Decodes a `bool` value from `buf` and merges it into `value`.
    pub fn merge(wire_type: WireType, value: *bool, buf: *SliceBuf, ctx: DecodeContext): DecodeStatus {
        * = ctx;
        let chk = check_wire_type(.Varint, wire_type);
        if (!chk.is_ok) { return chk; }
        let v = decode_varint(buf);
        if (!v.is_ok) { return DecodeStatus.fail(v.err); }
        value.* = v.value != 0;
        return DecodeStatus.ok();
    }

    /// Encodes an unpacked repeated `bool` slice.
    pub fn encode_repeated(tag: u32, values: []const bool, buf: *SliceBufMut) {
        let i: usize = 0;
        while (i < values.len) {
            bool_codec.encode(tag, values[i], buf);
            i += 1;
        }
    }

    /// Encodes a packed repeated `bool` slice.
    pub fn encode_packed(tag: u32, values: []const bool, buf: *SliceBufMut) {
        if (values.len == 0) { return; }
        encode_key(tag, .LengthDelimited, buf);
        encode_varint(values.len as u64, buf);
        let i: usize = 0;
        while (i < values.len) {
            encode_varint(if (values[i]) 1 else 0, buf);
            i += 1;
        }
    }

    /// Decodes packed or unpacked repeated `bool` values into `values`.
    pub fn merge_repeated(
        wire_type: WireType,
        values: *std.ArrayListUnmanaged(bool),
        allocator: std.mem.Allocator,
        buf: *SliceBuf,
        ctx: DecodeContext,
    ): DecodeStatus {
        return merge_repeated_numeric_generic(bool, wire_type, .Varint, values, allocator, buf, ctx, bool_codec.merge);
    }

    /// Returns the encoded byte length of a single `bool` field.
    @inline
    pub fn encoded_len(tag: u32, value: bool): usize {
        * = value;
        return key_len(tag) + 1;
    }

    /// Returns the encoded byte length of an unpacked repeated `bool` slice.
    @inline
    pub fn encoded_len_repeated(tag: u32, values: []const bool): usize {
        return (key_len(tag) + 1) * values.len;
    }

    /// Returns the encoded byte length of a packed repeated `bool` slice.
    @inline
    pub fn encoded_len_packed(tag: u32, values: []const bool): usize {
        if (values.len == 0) { return 0; }
        return key_len(tag) + encoded_len_varint(values.len as u64) + values.len;
    }
}

/// Encoding and decoding functions for Protobuf `int32` fields (migrated from `varint!(i32, int32)`).
pub static struct int32_codec {
    /// Encodes an `int32` field with `tag` into `buf` (sign-extended to 64-bit two's complement).
    pub fn encode(tag: u32, value: i32, buf: *SliceBufMut) {
        encode_key(tag, .Varint, buf);
        let ext: i64 = value as i64;
        let bits: u64 = @bitCast(ext);
        encode_varint(bits, buf);
    }

    /// Encodes an `int32` field with `tag` into a `ByteVec`.
    pub fn encode_vec(tag: u32, value: i32, buf: *ByteVec) {
        encode_key_vec(tag, .Varint, buf);
        let ext: i64 = value as i64;
        let bits: u64 = @bitCast(ext);
        encode_varint_vec(bits, buf);
    }

    /// Decodes an `int32` value from `buf` and merges it into `value`.
    pub fn merge(wire_type: WireType, value: *i32, buf: *SliceBuf, ctx: DecodeContext): DecodeStatus {
        * = ctx;
        let chk = check_wire_type(.Varint, wire_type);
        if (!chk.is_ok) { return chk; }
        let v = decode_varint(buf);
        if (!v.is_ok) { return DecodeStatus.fail(v.err); }
        let low: u32 = (v.value & 0xFFFFFFFF) as u32;
        value.* = @bitCast(low);
        return DecodeStatus.ok();
    }

    /// Encodes an unpacked repeated `int32` slice.
    pub fn encode_repeated(tag: u32, values: []const i32, buf: *SliceBufMut) {
        let i: usize = 0;
        while (i < values.len) {
            int32_codec.encode(tag, values[i], buf);
            i += 1;
        }
    }

    /// Encodes a packed repeated `int32` slice.
    pub fn encode_packed(tag: u32, values: []const i32, buf: *SliceBufMut) {
        if (values.len == 0) { return; }
        encode_key(tag, .LengthDelimited, buf);
        let total: usize = 0;
        let i: usize = 0;
        while (i < values.len) {
            let ext: i64 = values[i] as i64;
            let bits: u64 = @bitCast(ext);
            total += encoded_len_varint(bits);
            i += 1;
        }
        encode_varint(total as u64, buf);
        i = 0;
        while (i < values.len) {
            let ext: i64 = values[i] as i64;
            let bits: u64 = @bitCast(ext);
            encode_varint(bits, buf);
            i += 1;
        }
    }

    /// Decodes packed or unpacked repeated `int32` values into `values`.
    pub fn merge_repeated(
        wire_type: WireType,
        values: *std.ArrayListUnmanaged(i32),
        allocator: std.mem.Allocator,
        buf: *SliceBuf,
        ctx: DecodeContext,
    ): DecodeStatus {
        return merge_repeated_numeric_generic(i32, wire_type, .Varint, values, allocator, buf, ctx, int32_codec.merge);
    }

    /// Returns the encoded byte length of a single `int32` field.
    @inline
    pub fn encoded_len(tag: u32, value: i32): usize {
        let ext: i64 = value as i64;
        let bits: u64 = @bitCast(ext);
        return key_len(tag) + encoded_len_varint(bits);
    }

    /// Returns the encoded byte length of an unpacked repeated `int32` slice.
    @inline
    pub fn encoded_len_repeated(tag: u32, values: []const i32): usize {
        let total: usize = key_len(tag) * values.len;
        let i: usize = 0;
        while (i < values.len) {
            let ext: i64 = values[i] as i64;
            let bits: u64 = @bitCast(ext);
            total += encoded_len_varint(bits);
            i += 1;
        }
        return total;
    }

    /// Returns the encoded byte length of a packed repeated `int32` slice.
    @inline
    pub fn encoded_len_packed(tag: u32, values: []const i32): usize {
        if (values.len == 0) { return 0; }
        let payload: usize = 0;
        let i: usize = 0;
        while (i < values.len) {
            let ext: i64 = values[i] as i64;
            let bits: u64 = @bitCast(ext);
            payload += encoded_len_varint(bits);
            i += 1;
        }
        return key_len(tag) + encoded_len_varint(payload as u64) + payload;
    }
}

/// Encoding and decoding functions for Protobuf `int64` fields (migrated from `varint!(i64, int64)`).
pub static struct int64_codec {
    /// Encodes an `int64` field with `tag` into `buf`.
    pub fn encode(tag: u32, value: i64, buf: *SliceBufMut) {
        encode_key(tag, .Varint, buf);
        let bits: u64 = @bitCast(value);
        encode_varint(bits, buf);
    }

    /// Encodes an `int64` field with `tag` into a `ByteVec`.
    pub fn encode_vec(tag: u32, value: i64, buf: *ByteVec) {
        encode_key_vec(tag, .Varint, buf);
        let bits: u64 = @bitCast(value);
        encode_varint_vec(bits, buf);
    }

    /// Decodes an `int64` value from `buf` and merges it into `value`.
    pub fn merge(wire_type: WireType, value: *i64, buf: *SliceBuf, ctx: DecodeContext): DecodeStatus {
        * = ctx;
        let chk = check_wire_type(.Varint, wire_type);
        if (!chk.is_ok) { return chk; }
        let v = decode_varint(buf);
        if (!v.is_ok) { return DecodeStatus.fail(v.err); }
        value.* = @bitCast(v.value);
        return DecodeStatus.ok();
    }

    /// Encodes an unpacked repeated `int64` slice.
    pub fn encode_repeated(tag: u32, values: []const i64, buf: *SliceBufMut) {
        let i: usize = 0;
        while (i < values.len) {
            int64_codec.encode(tag, values[i], buf);
            i += 1;
        }
    }

    /// Encodes a packed repeated `int64` slice.
    pub fn encode_packed(tag: u32, values: []const i64, buf: *SliceBufMut) {
        if (values.len == 0) { return; }
        encode_key(tag, .LengthDelimited, buf);
        let total: usize = 0;
        let i: usize = 0;
        while (i < values.len) {
            let bits: u64 = @bitCast(values[i]);
            total += encoded_len_varint(bits);
            i += 1;
        }
        encode_varint(total as u64, buf);
        i = 0;
        while (i < values.len) {
            let bits: u64 = @bitCast(values[i]);
            encode_varint(bits, buf);
            i += 1;
        }
    }

    /// Decodes packed or unpacked repeated `int64` values into `values`.
    pub fn merge_repeated(
        wire_type: WireType,
        values: *std.ArrayListUnmanaged(i64),
        allocator: std.mem.Allocator,
        buf: *SliceBuf,
        ctx: DecodeContext,
    ): DecodeStatus {
        return merge_repeated_numeric_generic(i64, wire_type, .Varint, values, allocator, buf, ctx, int64_codec.merge);
    }

    /// Returns the encoded byte length of a single `int64` field.
    @inline
    pub fn encoded_len(tag: u32, value: i64): usize {
        let bits: u64 = @bitCast(value);
        return key_len(tag) + encoded_len_varint(bits);
    }

    /// Returns the encoded byte length of an unpacked repeated `int64` slice.
    @inline
    pub fn encoded_len_repeated(tag: u32, values: []const i64): usize {
        let total: usize = key_len(tag) * values.len;
        let i: usize = 0;
        while (i < values.len) {
            let bits: u64 = @bitCast(values[i]);
            total += encoded_len_varint(bits);
            i += 1;
        }
        return total;
    }

    /// Returns the encoded byte length of a packed repeated `int64` slice.
    @inline
    pub fn encoded_len_packed(tag: u32, values: []const i64): usize {
        if (values.len == 0) { return 0; }
        let payload: usize = 0;
        let i: usize = 0;
        while (i < values.len) {
            let bits: u64 = @bitCast(values[i]);
            payload += encoded_len_varint(bits);
            i += 1;
        }
        return key_len(tag) + encoded_len_varint(payload as u64) + payload;
    }
}

/// Encoding and decoding functions for Protobuf `uint32` fields (migrated from `varint!(u32, uint32)`).
pub static struct uint32_codec {
    /// Encodes a `uint32` field with `tag` into `buf`.
    pub fn encode(tag: u32, value: u32, buf: *SliceBufMut) {
        encode_key(tag, .Varint, buf);
        encode_varint(value as u64, buf);
    }

    /// Encodes a `uint32` field with `tag` into a `ByteVec`.
    pub fn encode_vec(tag: u32, value: u32, buf: *ByteVec) {
        encode_key_vec(tag, .Varint, buf);
        encode_varint_vec(value as u64, buf);
    }

    /// Decodes a `uint32` value from `buf` and merges it into `value`.
    pub fn merge(wire_type: WireType, value: *u32, buf: *SliceBuf, ctx: DecodeContext): DecodeStatus {
        * = ctx;
        let chk = check_wire_type(.Varint, wire_type);
        if (!chk.is_ok) { return chk; }
        let v = decode_varint(buf);
        if (!v.is_ok) { return DecodeStatus.fail(v.err); }
        value.* = (v.value & 0xFFFFFFFF) as u32;
        return DecodeStatus.ok();
    }

    /// Encodes an unpacked repeated `uint32` slice.
    pub fn encode_repeated(tag: u32, values: []const u32, buf: *SliceBufMut) {
        let i: usize = 0;
        while (i < values.len) {
            uint32_codec.encode(tag, values[i], buf);
            i += 1;
        }
    }

    /// Encodes a packed repeated `uint32` slice.
    pub fn encode_packed(tag: u32, values: []const u32, buf: *SliceBufMut) {
        if (values.len == 0) { return; }
        encode_key(tag, .LengthDelimited, buf);
        let total: usize = 0;
        let i: usize = 0;
        while (i < values.len) {
            total += encoded_len_varint(values[i] as u64);
            i += 1;
        }
        encode_varint(total as u64, buf);
        i = 0;
        while (i < values.len) {
            encode_varint(values[i] as u64, buf);
            i += 1;
        }
    }

    /// Decodes packed or unpacked repeated `uint32` values into `values`.
    pub fn merge_repeated(
        wire_type: WireType,
        values: *std.ArrayListUnmanaged(u32),
        allocator: std.mem.Allocator,
        buf: *SliceBuf,
        ctx: DecodeContext,
    ): DecodeStatus {
        return merge_repeated_numeric_generic(u32, wire_type, .Varint, values, allocator, buf, ctx, uint32_codec.merge);
    }

    /// Returns the encoded byte length of a single `uint32` field.
    @inline
    pub fn encoded_len(tag: u32, value: u32): usize {
        return key_len(tag) + encoded_len_varint(value as u64);
    }

    /// Returns the encoded byte length of an unpacked repeated `uint32` slice.
    @inline
    pub fn encoded_len_repeated(tag: u32, values: []const u32): usize {
        let total: usize = key_len(tag) * values.len;
        let i: usize = 0;
        while (i < values.len) {
            total += encoded_len_varint(values[i] as u64);
            i += 1;
        }
        return total;
    }

    /// Returns the encoded byte length of a packed repeated `uint32` slice.
    @inline
    pub fn encoded_len_packed(tag: u32, values: []const u32): usize {
        if (values.len == 0) { return 0; }
        let payload: usize = 0;
        let i: usize = 0;
        while (i < values.len) {
            payload += encoded_len_varint(values[i] as u64);
            i += 1;
        }
        return key_len(tag) + encoded_len_varint(payload as u64) + payload;
    }
}

/// Encoding and decoding functions for Protobuf `uint64` fields (migrated from `varint!(u64, uint64)`).
pub static struct uint64_codec {
    /// Encodes a `uint64` field with `tag` into `buf`.
    pub fn encode(tag: u32, value: u64, buf: *SliceBufMut) {
        encode_key(tag, .Varint, buf);
        encode_varint(value, buf);
    }

    /// Encodes a `uint64` field with `tag` into a `ByteVec`.
    pub fn encode_vec(tag: u32, value: u64, buf: *ByteVec) {
        encode_key_vec(tag, .Varint, buf);
        encode_varint_vec(value, buf);
    }

    /// Decodes a `uint64` value from `buf` and merges it into `value`.
    pub fn merge(wire_type: WireType, value: *u64, buf: *SliceBuf, ctx: DecodeContext): DecodeStatus {
        * = ctx;
        let chk = check_wire_type(.Varint, wire_type);
        if (!chk.is_ok) { return chk; }
        let v = decode_varint(buf);
        if (!v.is_ok) { return DecodeStatus.fail(v.err); }
        value.* = v.value;
        return DecodeStatus.ok();
    }

    /// Encodes an unpacked repeated `uint64` slice.
    pub fn encode_repeated(tag: u32, values: []const u64, buf: *SliceBufMut) {
        let i: usize = 0;
        while (i < values.len) {
            uint64_codec.encode(tag, values[i], buf);
            i += 1;
        }
    }

    /// Encodes a packed repeated `uint64` slice.
    pub fn encode_packed(tag: u32, values: []const u64, buf: *SliceBufMut) {
        if (values.len == 0) { return; }
        encode_key(tag, .LengthDelimited, buf);
        let total: usize = 0;
        let i: usize = 0;
        while (i < values.len) {
            total += encoded_len_varint(values[i]);
            i += 1;
        }
        encode_varint(total as u64, buf);
        i = 0;
        while (i < values.len) {
            encode_varint(values[i], buf);
            i += 1;
        }
    }

    /// Decodes packed or unpacked repeated `uint64` values into `values`.
    pub fn merge_repeated(
        wire_type: WireType,
        values: *std.ArrayListUnmanaged(u64),
        allocator: std.mem.Allocator,
        buf: *SliceBuf,
        ctx: DecodeContext,
    ): DecodeStatus {
        return merge_repeated_numeric_generic(u64, wire_type, .Varint, values, allocator, buf, ctx, uint64_codec.merge);
    }

    /// Returns the encoded byte length of a single `uint64` field.
    @inline
    pub fn encoded_len(tag: u32, value: u64): usize {
        return key_len(tag) + encoded_len_varint(value);
    }

    /// Returns the encoded byte length of an unpacked repeated `uint64` slice.
    @inline
    pub fn encoded_len_repeated(tag: u32, values: []const u64): usize {
        let total: usize = key_len(tag) * values.len;
        let i: usize = 0;
        while (i < values.len) {
            total += encoded_len_varint(values[i]);
            i += 1;
        }
        return total;
    }

    /// Returns the encoded byte length of a packed repeated `uint64` slice.
    @inline
    pub fn encoded_len_packed(tag: u32, values: []const u64): usize {
        if (values.len == 0) { return 0; }
        let payload: usize = 0;
        let i: usize = 0;
        while (i < values.len) {
            payload += encoded_len_varint(values[i]);
            i += 1;
        }
        return key_len(tag) + encoded_len_varint(payload as u64) + payload;
    }
}

/// Encoding and decoding functions for Protobuf ZigZag `sint32` fields (migrated from `varint!(i32, sint32, ...)`).
pub static struct sint32_codec {
    /// Encodes a ZigZag `sint32` field with `tag` into `buf`.
    pub fn encode(tag: u32, value: i32, buf: *SliceBufMut) {
        encode_key(tag, .Varint, buf);
        encode_varint(zigzag_encode_i32(value), buf);
    }

    /// Encodes a ZigZag `sint32` field with `tag` into a `ByteVec`.
    pub fn encode_vec(tag: u32, value: i32, buf: *ByteVec) {
        encode_key_vec(tag, .Varint, buf);
        encode_varint_vec(zigzag_encode_i32(value), buf);
    }

    /// Decodes a ZigZag `sint32` value from `buf` and merges it into `value`.
    pub fn merge(wire_type: WireType, value: *i32, buf: *SliceBuf, ctx: DecodeContext): DecodeStatus {
        * = ctx;
        let chk = check_wire_type(.Varint, wire_type);
        if (!chk.is_ok) { return chk; }
        let v = decode_varint(buf);
        if (!v.is_ok) { return DecodeStatus.fail(v.err); }
        value.* = zigzag_decode_i32(v.value);
        return DecodeStatus.ok();
    }

    /// Encodes an unpacked repeated `sint32` slice.
    pub fn encode_repeated(tag: u32, values: []const i32, buf: *SliceBufMut) {
        let i: usize = 0;
        while (i < values.len) {
            sint32_codec.encode(tag, values[i], buf);
            i += 1;
        }
    }

    /// Encodes a packed repeated `sint32` slice.
    pub fn encode_packed(tag: u32, values: []const i32, buf: *SliceBufMut) {
        if (values.len == 0) { return; }
        encode_key(tag, .LengthDelimited, buf);
        let total: usize = 0;
        let i: usize = 0;
        while (i < values.len) {
            total += encoded_len_varint(zigzag_encode_i32(values[i]));
            i += 1;
        }
        encode_varint(total as u64, buf);
        i = 0;
        while (i < values.len) {
            encode_varint(zigzag_encode_i32(values[i]), buf);
            i += 1;
        }
    }

    /// Decodes packed or unpacked repeated `sint32` values into `values`.
    pub fn merge_repeated(
        wire_type: WireType,
        values: *std.ArrayListUnmanaged(i32),
        allocator: std.mem.Allocator,
        buf: *SliceBuf,
        ctx: DecodeContext,
    ): DecodeStatus {
        return merge_repeated_numeric_generic(i32, wire_type, .Varint, values, allocator, buf, ctx, sint32_codec.merge);
    }

    /// Returns the encoded byte length of a single `sint32` field.
    @inline
    pub fn encoded_len(tag: u32, value: i32): usize {
        return key_len(tag) + encoded_len_varint(zigzag_encode_i32(value));
    }

    /// Returns the encoded byte length of an unpacked repeated `sint32` slice.
    @inline
    pub fn encoded_len_repeated(tag: u32, values: []const i32): usize {
        let total: usize = key_len(tag) * values.len;
        let i: usize = 0;
        while (i < values.len) {
            total += encoded_len_varint(zigzag_encode_i32(values[i]));
            i += 1;
        }
        return total;
    }

    /// Returns the encoded byte length of a packed repeated `sint32` slice.
    @inline
    pub fn encoded_len_packed(tag: u32, values: []const i32): usize {
        if (values.len == 0) { return 0; }
        let payload: usize = 0;
        let i: usize = 0;
        while (i < values.len) {
            payload += encoded_len_varint(zigzag_encode_i32(values[i]));
            i += 1;
        }
        return key_len(tag) + encoded_len_varint(payload as u64) + payload;
    }
}

/// Encoding and decoding functions for Protobuf ZigZag `sint64` fields (migrated from `varint!(i64, sint64, ...)`).
pub static struct sint64_codec {
    /// Encodes a ZigZag `sint64` field with `tag` into `buf`.
    pub fn encode(tag: u32, value: i64, buf: *SliceBufMut) {
        encode_key(tag, .Varint, buf);
        encode_varint(zigzag_encode_i64(value), buf);
    }

    /// Encodes a ZigZag `sint64` field with `tag` into a `ByteVec`.
    pub fn encode_vec(tag: u32, value: i64, buf: *ByteVec) {
        encode_key_vec(tag, .Varint, buf);
        encode_varint_vec(zigzag_encode_i64(value), buf);
    }

    /// Decodes a ZigZag `sint64` value from `buf` and merges it into `value`.
    pub fn merge(wire_type: WireType, value: *i64, buf: *SliceBuf, ctx: DecodeContext): DecodeStatus {
        * = ctx;
        let chk = check_wire_type(.Varint, wire_type);
        if (!chk.is_ok) { return chk; }
        let v = decode_varint(buf);
        if (!v.is_ok) { return DecodeStatus.fail(v.err); }
        value.* = zigzag_decode_i64(v.value);
        return DecodeStatus.ok();
    }

    /// Encodes an unpacked repeated `sint64` slice.
    pub fn encode_repeated(tag: u32, values: []const i64, buf: *SliceBufMut) {
        let i: usize = 0;
        while (i < values.len) {
            sint64_codec.encode(tag, values[i], buf);
            i += 1;
        }
    }

    /// Encodes a packed repeated `sint64` slice.
    pub fn encode_packed(tag: u32, values: []const i64, buf: *SliceBufMut) {
        if (values.len == 0) { return; }
        encode_key(tag, .LengthDelimited, buf);
        let total: usize = 0;
        let i: usize = 0;
        while (i < values.len) {
            total += encoded_len_varint(zigzag_encode_i64(values[i]));
            i += 1;
        }
        encode_varint(total as u64, buf);
        i = 0;
        while (i < values.len) {
            encode_varint(zigzag_encode_i64(values[i]), buf);
            i += 1;
        }
    }

    /// Decodes packed or unpacked repeated `sint64` values into `values`.
    pub fn merge_repeated(
        wire_type: WireType,
        values: *std.ArrayListUnmanaged(i64),
        allocator: std.mem.Allocator,
        buf: *SliceBuf,
        ctx: DecodeContext,
    ): DecodeStatus {
        return merge_repeated_numeric_generic(i64, wire_type, .Varint, values, allocator, buf, ctx, sint64_codec.merge);
    }

    /// Returns the encoded byte length of a single `sint64` field.
    @inline
    pub fn encoded_len(tag: u32, value: i64): usize {
        return key_len(tag) + encoded_len_varint(zigzag_encode_i64(value));
    }

    /// Returns the encoded byte length of an unpacked repeated `sint64` slice.
    @inline
    pub fn encoded_len_repeated(tag: u32, values: []const i64): usize {
        let total: usize = key_len(tag) * values.len;
        let i: usize = 0;
        while (i < values.len) {
            total += encoded_len_varint(zigzag_encode_i64(values[i]));
            i += 1;
        }
        return total;
    }

    /// Returns the encoded byte length of a packed repeated `sint64` slice.
    @inline
    pub fn encoded_len_packed(tag: u32, values: []const i64): usize {
        if (values.len == 0) { return 0; }
        let payload: usize = 0;
        let i: usize = 0;
        while (i < values.len) {
            payload += encoded_len_varint(zigzag_encode_i64(values[i]));
            i += 1;
        }
        return key_len(tag) + encoded_len_varint(payload as u64) + payload;
    }
}

// ===========================================================================
// Fixed-Width Scalar Codecs (Migrated from prost `fixed_width!` macro_rules!)
//   float, double, fixed32, fixed64, sfixed32, sfixed64
// ===========================================================================

/// Encoding and decoding functions for Protobuf `float` (`f32`) fields.
pub static struct float_codec {
    /// Encodes a `float` field with `tag` into `buf`.
    pub fn encode(tag: u32, value: f32, buf: *SliceBufMut) {
        encode_key(tag, .ThirtyTwoBit, buf);
        buf.put_f32_le(value);
    }

    /// Encodes a `float` field with `tag` into a `ByteVec`.
    pub fn encode_vec(tag: u32, value: f32, buf: *ByteVec) {
        encode_key_vec(tag, .ThirtyTwoBit, buf);
        buf.put_f32_le(value);
    }

    /// Decodes a `float` value from `buf` and merges it into `value`.
    pub fn merge(wire_type: WireType, value: *f32, buf: *SliceBuf, ctx: DecodeContext): DecodeStatus {
        * = ctx;
        let chk = check_wire_type(.ThirtyTwoBit, wire_type);
        if (!chk.is_ok) { return chk; }
        if (buf.remaining() < 4) { return DecodeStatus.fail_msg("buffer underflow"); }
        value.* = buf.get_f32_le();
        return DecodeStatus.ok();
    }

    /// Encodes an unpacked repeated `float` slice.
    pub fn encode_repeated(tag: u32, values: []const f32, buf: *SliceBufMut) {
        let i: usize = 0;
        while (i < values.len) {
            float_codec.encode(tag, values[i], buf);
            i += 1;
        }
    }

    /// Encodes a packed repeated `float` slice.
    pub fn encode_packed(tag: u32, values: []const f32, buf: *SliceBufMut) {
        if (values.len == 0) { return; }
        encode_key(tag, .LengthDelimited, buf);
        encode_varint((values.len as u64) * 4, buf);
        let i: usize = 0;
        while (i < values.len) {
            buf.put_f32_le(values[i]);
            i += 1;
        }
    }

    /// Decodes packed or unpacked repeated `float` values into `values`.
    pub fn merge_repeated(
        wire_type: WireType,
        values: *std.ArrayListUnmanaged(f32),
        allocator: std.mem.Allocator,
        buf: *SliceBuf,
        ctx: DecodeContext,
    ): DecodeStatus {
        return merge_repeated_numeric_generic(f32, wire_type, .ThirtyTwoBit, values, allocator, buf, ctx, float_codec.merge);
    }

    /// Returns the encoded byte length of a single `float` field.
    @inline
    pub fn encoded_len(tag: u32, value: f32): usize {
        * = value;
        return key_len(tag) + 4;
    }

    /// Returns the encoded byte length of an unpacked repeated `float` slice.
    @inline
    pub fn encoded_len_repeated(tag: u32, values: []const f32): usize {
        return (key_len(tag) + 4) * values.len;
    }

    /// Returns the encoded byte length of a packed repeated `float` slice.
    @inline
    pub fn encoded_len_packed(tag: u32, values: []const f32): usize {
        if (values.len == 0) { return 0; }
        let payload: usize = 4 * values.len;
        return key_len(tag) + encoded_len_varint(payload as u64) + payload;
    }
}

/// Encoding and decoding functions for Protobuf `double` (`f64`) fields.
pub static struct double_codec {
    /// Encodes a `double` field with `tag` into `buf`.
    pub fn encode(tag: u32, value: f64, buf: *SliceBufMut) {
        encode_key(tag, .SixtyFourBit, buf);
        buf.put_f64_le(value);
    }

    /// Encodes a `double` field with `tag` into a `ByteVec`.
    pub fn encode_vec(tag: u32, value: f64, buf: *ByteVec) {
        encode_key_vec(tag, .SixtyFourBit, buf);
        buf.put_f64_le(value);
    }

    /// Decodes a `double` value from `buf` and merges it into `value`.
    pub fn merge(wire_type: WireType, value: *f64, buf: *SliceBuf, ctx: DecodeContext): DecodeStatus {
        * = ctx;
        let chk = check_wire_type(.SixtyFourBit, wire_type);
        if (!chk.is_ok) { return chk; }
        if (buf.remaining() < 8) { return DecodeStatus.fail_msg("buffer underflow"); }
        value.* = buf.get_f64_le();
        return DecodeStatus.ok();
    }

    /// Encodes an unpacked repeated `double` slice.
    pub fn encode_repeated(tag: u32, values: []const f64, buf: *SliceBufMut) {
        let i: usize = 0;
        while (i < values.len) {
            double_codec.encode(tag, values[i], buf);
            i += 1;
        }
    }

    /// Encodes a packed repeated `double` slice.
    pub fn encode_packed(tag: u32, values: []const f64, buf: *SliceBufMut) {
        if (values.len == 0) { return; }
        encode_key(tag, .LengthDelimited, buf);
        encode_varint((values.len as u64) * 8, buf);
        let i: usize = 0;
        while (i < values.len) {
            buf.put_f64_le(values[i]);
            i += 1;
        }
    }

    /// Decodes packed or unpacked repeated `double` values into `values`.
    pub fn merge_repeated(
        wire_type: WireType,
        values: *std.ArrayListUnmanaged(f64),
        allocator: std.mem.Allocator,
        buf: *SliceBuf,
        ctx: DecodeContext,
    ): DecodeStatus {
        return merge_repeated_numeric_generic(f64, wire_type, .SixtyFourBit, values, allocator, buf, ctx, double_codec.merge);
    }

    /// Returns the encoded byte length of a single `double` field.
    @inline
    pub fn encoded_len(tag: u32, value: f64): usize {
        * = value;
        return key_len(tag) + 8;
    }

    /// Returns the encoded byte length of an unpacked repeated `double` slice.
    @inline
    pub fn encoded_len_repeated(tag: u32, values: []const f64): usize {
        return (key_len(tag) + 8) * values.len;
    }

    /// Returns the encoded byte length of a packed repeated `double` slice.
    @inline
    pub fn encoded_len_packed(tag: u32, values: []const f64): usize {
        if (values.len == 0) { return 0; }
        let payload: usize = 8 * values.len;
        return key_len(tag) + encoded_len_varint(payload as u64) + payload;
    }
}

/// Encoding and decoding functions for Protobuf `fixed32` (`u32`) fields.
pub static struct fixed32_codec {
    /// Encodes a `fixed32` field with `tag` into `buf`.
    pub fn encode(tag: u32, value: u32, buf: *SliceBufMut) {
        encode_key(tag, .ThirtyTwoBit, buf);
        buf.put_u32_le(value);
    }

    /// Encodes a `fixed32` field with `tag` into a `ByteVec`.
    pub fn encode_vec(tag: u32, value: u32, buf: *ByteVec) {
        encode_key_vec(tag, .ThirtyTwoBit, buf);
        buf.put_u32_le(value);
    }

    /// Decodes a `fixed32` value from `buf` and merges it into `value`.
    pub fn merge(wire_type: WireType, value: *u32, buf: *SliceBuf, ctx: DecodeContext): DecodeStatus {
        * = ctx;
        let chk = check_wire_type(.ThirtyTwoBit, wire_type);
        if (!chk.is_ok) { return chk; }
        if (buf.remaining() < 4) { return DecodeStatus.fail_msg("buffer underflow"); }
        value.* = buf.get_u32_le();
        return DecodeStatus.ok();
    }

    /// Encodes an unpacked repeated `fixed32` slice.
    pub fn encode_repeated(tag: u32, values: []const u32, buf: *SliceBufMut) {
        let i: usize = 0;
        while (i < values.len) {
            fixed32_codec.encode(tag, values[i], buf);
            i += 1;
        }
    }

    /// Encodes a packed repeated `fixed32` slice.
    pub fn encode_packed(tag: u32, values: []const u32, buf: *SliceBufMut) {
        if (values.len == 0) { return; }
        encode_key(tag, .LengthDelimited, buf);
        encode_varint((values.len as u64) * 4, buf);
        let i: usize = 0;
        while (i < values.len) {
            buf.put_u32_le(values[i]);
            i += 1;
        }
    }

    /// Decodes packed or unpacked repeated `fixed32` values into `values`.
    pub fn merge_repeated(
        wire_type: WireType,
        values: *std.ArrayListUnmanaged(u32),
        allocator: std.mem.Allocator,
        buf: *SliceBuf,
        ctx: DecodeContext,
    ): DecodeStatus {
        return merge_repeated_numeric_generic(u32, wire_type, .ThirtyTwoBit, values, allocator, buf, ctx, fixed32_codec.merge);
    }

    /// Returns the encoded byte length of a single `fixed32` field.
    @inline
    pub fn encoded_len(tag: u32, value: u32): usize {
        * = value;
        return key_len(tag) + 4;
    }

    /// Returns the encoded byte length of an unpacked repeated `fixed32` slice.
    @inline
    pub fn encoded_len_repeated(tag: u32, values: []const u32): usize {
        return (key_len(tag) + 4) * values.len;
    }

    /// Returns the encoded byte length of a packed repeated `fixed32` slice.
    @inline
    pub fn encoded_len_packed(tag: u32, values: []const u32): usize {
        if (values.len == 0) { return 0; }
        let payload: usize = 4 * values.len;
        return key_len(tag) + encoded_len_varint(payload as u64) + payload;
    }
}

/// Encoding and decoding functions for Protobuf `fixed64` (`u64`) fields.
pub static struct fixed64_codec {
    /// Encodes a `fixed64` field with `tag` into `buf`.
    pub fn encode(tag: u32, value: u64, buf: *SliceBufMut) {
        encode_key(tag, .SixtyFourBit, buf);
        buf.put_u64_le(value);
    }

    /// Encodes a `fixed64` field with `tag` into a `ByteVec`.
    pub fn encode_vec(tag: u32, value: u64, buf: *ByteVec) {
        encode_key_vec(tag, .SixtyFourBit, buf);
        buf.put_u64_le(value);
    }

    /// Decodes a `fixed64` value from `buf` and merges it into `value`.
    pub fn merge(wire_type: WireType, value: *u64, buf: *SliceBuf, ctx: DecodeContext): DecodeStatus {
        * = ctx;
        let chk = check_wire_type(.SixtyFourBit, wire_type);
        if (!chk.is_ok) { return chk; }
        if (buf.remaining() < 8) { return DecodeStatus.fail_msg("buffer underflow"); }
        value.* = buf.get_u64_le();
        return DecodeStatus.ok();
    }

    /// Encodes an unpacked repeated `fixed64` slice.
    pub fn encode_repeated(tag: u32, values: []const u64, buf: *SliceBufMut) {
        let i: usize = 0;
        while (i < values.len) {
            fixed64_codec.encode(tag, values[i], buf);
            i += 1;
        }
    }

    /// Encodes a packed repeated `fixed64` slice.
    pub fn encode_packed(tag: u32, values: []const u64, buf: *SliceBufMut) {
        if (values.len == 0) { return; }
        encode_key(tag, .LengthDelimited, buf);
        encode_varint((values.len as u64) * 8, buf);
        let i: usize = 0;
        while (i < values.len) {
            buf.put_u64_le(values[i]);
            i += 1;
        }
    }

    /// Decodes packed or unpacked repeated `fixed64` values into `values`.
    pub fn merge_repeated(
        wire_type: WireType,
        values: *std.ArrayListUnmanaged(u64),
        allocator: std.mem.Allocator,
        buf: *SliceBuf,
        ctx: DecodeContext,
    ): DecodeStatus {
        return merge_repeated_numeric_generic(u64, wire_type, .SixtyFourBit, values, allocator, buf, ctx, fixed64_codec.merge);
    }

    /// Returns the encoded byte length of a single `fixed64` field.
    @inline
    pub fn encoded_len(tag: u32, value: u64): usize {
        * = value;
        return key_len(tag) + 8;
    }

    /// Returns the encoded byte length of an unpacked repeated `fixed64` slice.
    @inline
    pub fn encoded_len_repeated(tag: u32, values: []const u64): usize {
        return (key_len(tag) + 8) * values.len;
    }

    /// Returns the encoded byte length of a packed repeated `fixed64` slice.
    @inline
    pub fn encoded_len_packed(tag: u32, values: []const u64): usize {
        if (values.len == 0) { return 0; }
        let payload: usize = 8 * values.len;
        return key_len(tag) + encoded_len_varint(payload as u64) + payload;
    }
}

/// Encoding and decoding functions for Protobuf `sfixed32` (`i32`) fields.
pub static struct sfixed32_codec {
    /// Encodes an `sfixed32` field with `tag` into `buf`.
    pub fn encode(tag: u32, value: i32, buf: *SliceBufMut) {
        encode_key(tag, .ThirtyTwoBit, buf);
        buf.put_i32_le(value);
    }

    /// Encodes an `sfixed32` field with `tag` into a `ByteVec`.
    pub fn encode_vec(tag: u32, value: i32, buf: *ByteVec) {
        encode_key_vec(tag, .ThirtyTwoBit, buf);
        buf.put_i32_le(value);
    }

    /// Decodes an `sfixed32` value from `buf` and merges it into `value`.
    pub fn merge(wire_type: WireType, value: *i32, buf: *SliceBuf, ctx: DecodeContext): DecodeStatus {
        * = ctx;
        let chk = check_wire_type(.ThirtyTwoBit, wire_type);
        if (!chk.is_ok) { return chk; }
        if (buf.remaining() < 4) { return DecodeStatus.fail_msg("buffer underflow"); }
        value.* = buf.get_i32_le();
        return DecodeStatus.ok();
    }

    /// Encodes an unpacked repeated `sfixed32` slice.
    pub fn encode_repeated(tag: u32, values: []const i32, buf: *SliceBufMut) {
        let i: usize = 0;
        while (i < values.len) {
            sfixed32_codec.encode(tag, values[i], buf);
            i += 1;
        }
    }

    /// Encodes a packed repeated `sfixed32` slice.
    pub fn encode_packed(tag: u32, values: []const i32, buf: *SliceBufMut) {
        if (values.len == 0) { return; }
        encode_key(tag, .LengthDelimited, buf);
        encode_varint((values.len as u64) * 4, buf);
        let i: usize = 0;
        while (i < values.len) {
            buf.put_i32_le(values[i]);
            i += 1;
        }
    }

    /// Decodes packed or unpacked repeated `sfixed32` values into `values`.
    pub fn merge_repeated(
        wire_type: WireType,
        values: *std.ArrayListUnmanaged(i32),
        allocator: std.mem.Allocator,
        buf: *SliceBuf,
        ctx: DecodeContext,
    ): DecodeStatus {
        return merge_repeated_numeric_generic(i32, wire_type, .ThirtyTwoBit, values, allocator, buf, ctx, sfixed32_codec.merge);
    }

    /// Returns the encoded byte length of a single `sfixed32` field.
    @inline
    pub fn encoded_len(tag: u32, value: i32): usize {
        * = value;
        return key_len(tag) + 4;
    }

    /// Returns the encoded byte length of an unpacked repeated `sfixed32` slice.
    @inline
    pub fn encoded_len_repeated(tag: u32, values: []const i32): usize {
        return (key_len(tag) + 4) * values.len;
    }

    /// Returns the encoded byte length of a packed repeated `sfixed32` slice.
    @inline
    pub fn encoded_len_packed(tag: u32, values: []const i32): usize {
        if (values.len == 0) { return 0; }
        let payload: usize = 4 * values.len;
        return key_len(tag) + encoded_len_varint(payload as u64) + payload;
    }
}

/// Encoding and decoding functions for Protobuf `sfixed64` (`i64`) fields.
pub static struct sfixed64_codec {
    /// Encodes an `sfixed64` field with `tag` into `buf`.
    pub fn encode(tag: u32, value: i64, buf: *SliceBufMut) {
        encode_key(tag, .SixtyFourBit, buf);
        buf.put_i64_le(value);
    }

    /// Encodes an `sfixed64` field with `tag` into a `ByteVec`.
    pub fn encode_vec(tag: u32, value: i64, buf: *ByteVec) {
        encode_key_vec(tag, .SixtyFourBit, buf);
        buf.put_i64_le(value);
    }

    /// Decodes an `sfixed64` value from `buf` and merges it into `value`.
    pub fn merge(wire_type: WireType, value: *i64, buf: *SliceBuf, ctx: DecodeContext): DecodeStatus {
        * = ctx;
        let chk = check_wire_type(.SixtyFourBit, wire_type);
        if (!chk.is_ok) { return chk; }
        if (buf.remaining() < 8) { return DecodeStatus.fail_msg("buffer underflow"); }
        value.* = buf.get_i64_le();
        return DecodeStatus.ok();
    }

    /// Encodes an unpacked repeated `sfixed64` slice.
    pub fn encode_repeated(tag: u32, values: []const i64, buf: *SliceBufMut) {
        let i: usize = 0;
        while (i < values.len) {
            sfixed64_codec.encode(tag, values[i], buf);
            i += 1;
        }
    }

    /// Encodes a packed repeated `sfixed64` slice.
    pub fn encode_packed(tag: u32, values: []const i64, buf: *SliceBufMut) {
        if (values.len == 0) { return; }
        encode_key(tag, .LengthDelimited, buf);
        encode_varint((values.len as u64) * 8, buf);
        let i: usize = 0;
        while (i < values.len) {
            buf.put_i64_le(values[i]);
            i += 1;
        }
    }

    /// Decodes packed or unpacked repeated `sfixed64` values into `values`.
    pub fn merge_repeated(
        wire_type: WireType,
        values: *std.ArrayListUnmanaged(i64),
        allocator: std.mem.Allocator,
        buf: *SliceBuf,
        ctx: DecodeContext,
    ): DecodeStatus {
        return merge_repeated_numeric_generic(i64, wire_type, .SixtyFourBit, values, allocator, buf, ctx, sfixed64_codec.merge);
    }

    /// Returns the encoded byte length of a single `sfixed64` field.
    @inline
    pub fn encoded_len(tag: u32, value: i64): usize {
        * = value;
        return key_len(tag) + 8;
    }

    /// Returns the encoded byte length of an unpacked repeated `sfixed64` slice.
    @inline
    pub fn encoded_len_repeated(tag: u32, values: []const i64): usize {
        return (key_len(tag) + 8) * values.len;
    }

    /// Returns the encoded byte length of a packed repeated `sfixed64` slice.
    @inline
    pub fn encoded_len_packed(tag: u32, values: []const i64): usize {
        if (values.len == 0) { return 0; }
        let payload: usize = 8 * values.len;
        return key_len(tag) + encoded_len_varint(payload as u64) + payload;
    }
}

// ===========================================================================
// Length-Delimited Codecs (Migrated from prost `length_delimited!` macro_rules!)
//   string_codec, bytes_codec
// ===========================================================================

/// Encoding and decoding functions for Protobuf UTF-8 `string` fields.
pub static struct string_codec {
    /// Encodes a `string` slice field with `tag` into `buf`.
    pub fn encode(tag: u32, value: string, buf: *SliceBufMut) {
        encode_key(tag, .LengthDelimited, buf);
        encode_varint(value.len as u64, buf);
        buf.put_slice(value);
    }

    /// Encodes a `string` slice field with `tag` into a `ByteVec`.
    pub fn encode_vec(tag: u32, value: string, buf: *ByteVec) {
        encode_key_vec(tag, .LengthDelimited, buf);
        encode_varint_vec(value.len as u64, buf);
        buf.put_slice(value);
    }

    /// Decodes a UTF-8 `string` field from `buf` into `value`.
    ///
    /// If the decoded bytes are not valid UTF-8, `value` is cleared before returning
    /// `DecodeError("invalid string value: data is not UTF-8 encoded")`, preserving
    /// the exact rollback guarantee of `prost::encoding::string::merge`.
    pub fn merge(
        wire_type: WireType,
        value: *StringBuf,
        buf: *SliceBuf,
        ctx: DecodeContext,
    ): DecodeStatus {
        let st = bytes_codec.merge_one_copy(wire_type, *value.raw, buf, ctx);
        if (!st.is_ok) {
            value.clear();
            return st;
        }
        if (!is_valid_utf8(value.as_bytes())) {
            value.clear();
            return DecodeStatus.fail_msg("invalid string value: data is not UTF-8 encoded");
        }
        return DecodeStatus.ok();
    }

    /// Decodes a UTF-8 `string` field as a zero-copy slice view from `buf`.
    pub fn merge_slice(
        wire_type: WireType,
        value: *string,
        buf: *SliceBuf,
        ctx: DecodeContext,
    ): DecodeStatus {
        * = ctx;
        let chk = check_wire_type(.LengthDelimited, wire_type);
        if (!chk.is_ok) { return chk; }
        let len_res = decode_varint(buf);
        if (!len_res.is_ok) { return DecodeStatus.fail(len_res.err); }
        let len: u64 = len_res.value;
        if (len > (buf.remaining() as u64)) {
            return DecodeStatus.fail_msg("buffer underflow");
        }
        let slice_bytes = buf.copy_to_bytes(len as usize);
        if (!is_valid_utf8(slice_bytes.as_slice())) {
            value.* = "";
            return DecodeStatus.fail_msg("invalid string value: data is not UTF-8 encoded");
        }
        value.* = slice_bytes.as_slice();
        return DecodeStatus.ok();
    }

    /// Encodes a repeated `string` slice.
    pub fn encode_repeated(tag: u32, values: []const string, buf: *SliceBufMut) {
        let i: usize = 0;
        while (i < values.len) {
            string_codec.encode(tag, values[i], buf);
            i += 1;
        }
    }

    /// Decodes a repeated `string` element and appends it to `values`.
    pub fn merge_repeated(
        wire_type: WireType,
        values: *std.ArrayListUnmanaged(StringBuf),
        allocator: std.mem.Allocator,
        buf: *SliceBuf,
        ctx: DecodeContext,
    ): DecodeStatus {
        let chk = check_wire_type(.LengthDelimited, wire_type);
        if (!chk.is_ok) { return chk; }
        let value = StringBuf.new();
        let st = string_codec.merge(wire_type, *value, buf, ctx);
        if (!st.is_ok) {
            value.deinit();
            return st;
        }
        values.append(allocator, value) catch {};
        return DecodeStatus.ok();
    }

    /// Returns the encoded byte length of a single `string` field.
    @inline
    pub fn encoded_len(tag: u32, value: string): usize {
        return key_len(tag) + encoded_len_varint(value.len as u64) + value.len;
    }

    /// Returns the encoded byte length of a repeated `string` slice.
    @inline
    pub fn encoded_len_repeated(tag: u32, values: []const string): usize {
        let total: usize = key_len(tag) * values.len;
        let i: usize = 0;
        while (i < values.len) {
            let n = values[i].len;
            total += encoded_len_varint(n as u64) + n;
            i += 1;
        }
        return total;
    }
}

/// Encoding and decoding functions for Protobuf `bytes` fields.
pub static struct bytes_codec {
    /// Encodes a `[]const u8` bytes field with `tag` into `buf`.
    pub fn encode(tag: u32, value: []const u8, buf: *SliceBufMut) {
        encode_key(tag, .LengthDelimited, buf);
        encode_varint(value.len as u64, buf);
        buf.put_slice(value);
    }

    /// Encodes a `[]const u8` bytes field with `tag` into a `ByteVec`.
    pub fn encode_vec(tag: u32, value: []const u8, buf: *ByteVec) {
        encode_key_vec(tag, .LengthDelimited, buf);
        encode_varint_vec(value.len as u64, buf);
        buf.put_slice(value);
    }

    /// Encodes a `Bytes` field with `tag` into `buf`.
    pub fn encode_bytes(tag: u32, value: Bytes, buf: *SliceBufMut) {
        bytes_codec.encode(tag, value.as_slice(), buf);
    }

    /// Decodes a `bytes` field from `buf` into a zero-copy `Bytes` view.
    pub fn merge_bytes(
        wire_type: WireType,
        value: *Bytes,
        buf: *SliceBuf,
        ctx: DecodeContext,
    ): DecodeStatus {
        * = ctx;
        let chk = check_wire_type(.LengthDelimited, wire_type);
        if (!chk.is_ok) { return chk; }
        let len_res = decode_varint(buf);
        if (!len_res.is_ok) { return DecodeStatus.fail(len_res.err); }
        let len: u64 = len_res.value;
        if (len > (buf.remaining() as u64)) {
            return DecodeStatus.fail_msg("buffer underflow");
        }
        value.* = buf.copy_to_bytes(len as usize);
        return DecodeStatus.ok();
    }

    /// Decodes a `bytes` field from `buf` into a `ByteVec`, copying once.
    pub fn merge(
        wire_type: WireType,
        value: *ByteVec,
        buf: *SliceBuf,
        ctx: DecodeContext,
    ): DecodeStatus {
        return bytes_codec.merge_one_copy(wire_type, value, buf, ctx);
    }

    /// Decodes a `bytes` field into `value` using a single copy from `buf`.
    pub fn merge_one_copy(
        wire_type: WireType,
        value: *ByteVec,
        buf: *SliceBuf,
        ctx: DecodeContext,
    ): DecodeStatus {
        * = ctx;
        let chk = check_wire_type(.LengthDelimited, wire_type);
        if (!chk.is_ok) { return chk; }
        let len_res = decode_varint(buf);
        if (!len_res.is_ok) { return DecodeStatus.fail(len_res.err); }
        let len: u64 = len_res.value;
        if (len > (buf.remaining() as u64)) {
            return DecodeStatus.fail_msg("buffer underflow");
        }
        let sub = buf.copy_to_bytes(len as usize);
        value.replace_slice(sub.as_slice());
        return DecodeStatus.ok();
    }

    /// Encodes a repeated `Bytes` slice.
    pub fn encode_repeated(tag: u32, values: []const Bytes, buf: *SliceBufMut) {
        let i: usize = 0;
        while (i < values.len) {
            bytes_codec.encode_bytes(tag, values[i], buf);
            i += 1;
        }
    }

    /// Decodes a repeated `bytes` element and appends it to `values`.
    pub fn merge_repeated(
        wire_type: WireType,
        values: *std.ArrayListUnmanaged(Bytes),
        allocator: std.mem.Allocator,
        buf: *SliceBuf,
        ctx: DecodeContext,
    ): DecodeStatus {
        let chk = check_wire_type(.LengthDelimited, wire_type);
        if (!chk.is_ok) { return chk; }
        let value = Bytes.empty();
        let st = bytes_codec.merge_bytes(wire_type, *value, buf, ctx);
        if (!st.is_ok) { return st; }
        values.append(allocator, value) catch {};
        return DecodeStatus.ok();
    }

    /// Returns the encoded byte length of a single `bytes` field.
    @inline
    pub fn encoded_len(tag: u32, value: []const u8): usize {
        return key_len(tag) + encoded_len_varint(value.len as u64) + value.len;
    }

    /// Returns the encoded byte length of a repeated `Bytes` slice.
    @inline
    pub fn encoded_len_repeated(tag: u32, values: []const Bytes): usize {
        let total: usize = key_len(tag) * values.len;
        let i: usize = 0;
        while (i < values.len) {
            let n = values[i].len();
            total += encoded_len_varint(n as u64) + n;
            i += 1;
        }
        return total;
    }
}
