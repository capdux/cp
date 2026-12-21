// Source: crates.io/prost (https://github.com/tokio-rs/prost)
// Core Message, Name, Oneof, Enumeration traits, message/group codecs, and
// google.protobuf well-known wrapper types (1:1 port of prost/src/{message.rs,
// name.rs, types.rs} and prost/src/encoding.rs `mod message` / `mod group`).

import {
    FEATURE_DERIVE,
    DecodeError,
    DecodeResult,
    DecodeStatus,
    EncodeError,
    EncodeStatus,
    UnknownEnumValue,
    write_str_into,
} from "./error.cp";
import {
    Bytes,
    ByteVec,
    SliceBuf,
    SliceBufMut,
    StringBuf,
    encode_varint,
    encode_varint_vec,
    encoded_len_varint,
    decode_varint,
} from "./encoding_varint.cp";
import {
    WireType,
    DecodeContext,
    check_wire_type,
    encode_key,
    decode_key,
    key_len,
    skip_field,
    bool_codec,
    int32_codec,
    int64_codec,
    uint32_codec,
    uint64_codec,
    float_codec,
    double_codec,
    string_codec,
    bytes_codec,
} from "./encoding_wire.cp";

// ===========================================================================
// Core Traits: Message, Name, Oneof, Enumeration
// ===========================================================================

/// A Protocol Buffers message (1:1 port of `prost::Message`).
pub trait Message {
    /// Encodes the message to a buffer without checking capacity.
    ///
    /// Meant to be used only by `Message` implementations.
    fn encode_raw(buf: *SliceBufMut);

    /// Decodes a field from a buffer and merges it into `_`.
    ///
    /// Meant to be used only by `Message` implementations.
    fn merge_field(*_, tag: u32, wire_type: WireType, buf: *SliceBuf, ctx: DecodeContext): DecodeStatus;

    /// Returns the encoded length of the message without a length delimiter.
    fn encoded_len(): usize;

    /// Clears the message, resetting all fields to their default values.
    fn clear(*_);
}

/// Associate a type name and package with a `Message` type (1:1 port of `prost::Name`).
pub trait Name {
    /// Simple name for this `Message` as it appears in the `.proto` file (e.g. `"FooBar"`).
    fn message_name(): string;

    /// Package name this message type is contained in (e.g. `"google.protobuf"`).
    fn package_name(): string;

    /// Writes the fully-qualified unique name (e.g. `"google.protobuf.BoolValue"`) into `out`.
    fn full_name_to(out: []u8): usize;

    /// Writes the Type URL (e.g. `"type.googleapis.com/google.protobuf.BoolValue"`) into `out`.
    fn type_url_to(out: []u8): usize;
}

/// Contract implemented by Protobuf `oneof` discriminated unions (mirrors `prost_derive::Oneof`).
@cfg(FEATURE_DERIVE)
pub trait Oneof {
    /// Encodes the active oneof variant into `buf`.
    fn encode_oneof(buf: *SliceBufMut);
    /// Merges a field with `tag` and `wire_type` into this oneof.
    fn merge_oneof(*_, tag: u32, wire_type: WireType, buf: *SliceBuf, ctx: DecodeContext): DecodeStatus;
    /// Returns the encoded length of the active oneof variant.
    fn encoded_len_oneof(): usize;
}

/// Contract implemented by Protobuf `enum` definitions (mirrors `prost_derive::Enumeration`).
@cfg(FEATURE_DERIVE)
pub trait Enumeration {
    /// Returns the integer discriminant of this enum variant.
    fn as_i32(): i32;
    /// Returns the Protobuf SCREAMING_SNAKE_CASE variant name.
    fn as_str_name(): string;
}

// ===========================================================================
// Name Formatting Helpers (prost/src/name.rs & prost/src/types.rs)
// ===========================================================================

/// Formats `"<package>.<name>"` into `out`, returning bytes written.
pub fn format_full_name(pkg: string, name: string, out: []u8): usize {
    let pos: usize = write_str_into(out, 0, pkg);
    pos = write_str_into(out, pos, ".");
    pos = write_str_into(out, pos, name);
    return pos;
}

/// Formats `"/<package>.<name>"` (default `Name::type_url`) into `out`.
pub fn format_default_type_url(pkg: string, name: string, out: []u8): usize {
    let pos: usize = write_str_into(out, 0, "/");
    pos = write_str_into(out, pos, pkg);
    pos = write_str_into(out, pos, ".");
    pos = write_str_into(out, pos, name);
    return pos;
}

/// Computes `"type.googleapis.com/<package>.<name>"` into `out`
/// (1:1 port of `prost::types::googleapis_type_url_for`).
pub fn format_googleapis_type_url(pkg: string, name: string, out: []u8): usize {
    let pos: usize = write_str_into(out, 0, "type.googleapis.com/");
    pos = write_str_into(out, pos, pkg);
    pos = write_str_into(out, pos, ".");
    pos = write_str_into(out, pos, name);
    return pos;
}

// ===========================================================================
// Generic Message Driver Functions (1:1 port of prost::Message default methods)
// ===========================================================================

/// Encodes `msg` into `buf`, returning `EncodeError` if `buf` has insufficient capacity.
pub fn message_encode(comptime M: type, msg: *const M, buf: *SliceBufMut): EncodeStatus {
    let required: usize = msg.encoded_len();
    let remaining: usize = buf.remaining_mut();
    if (required > remaining) {
        return EncodeStatus.fail(EncodeError.new(required, remaining));
    }
    msg.encode_raw(buf);
    return EncodeStatus.ok();
}

/// Encodes `msg` into a newly allocated `ByteVec`.
pub fn message_encode_to_vec(comptime M: type, msg: *const M): ByteVec {
    let len: usize = msg.encoded_len();
    let out = ByteVec.with_capacity(len);
    if (len == 0) {
        return out;
    }
    let storage = unsafe { out.allocator.alloc(u8, len) } catch return out;
    defer { unsafe { out.allocator.free(storage); } }
    let wbuf = SliceBufMut.new(storage);
    msg.encode_raw(*wbuf);
    out.extend_from_slice(wbuf.as_written());
    return out;
}

/// Encodes `msg` with a varint length delimiter into `buf`.
pub fn message_encode_length_delimited(comptime M: type, msg: *const M, buf: *SliceBufMut): EncodeStatus {
    let len: usize = msg.encoded_len();
    let required: usize = len + encoded_len_varint(len as u64);
    let remaining: usize = buf.remaining_mut();
    if (required > remaining) {
        return EncodeStatus.fail(EncodeError.new(required, remaining));
    }
    encode_varint(len as u64, buf);
    msg.encode_raw(buf);
    return EncodeStatus.ok();
}

/// Encodes `msg` with a varint length delimiter into a newly allocated `ByteVec`.
pub fn message_encode_length_delimited_to_vec(comptime M: type, msg: *const M): ByteVec {
    let len: usize = msg.encoded_len();
    let total: usize = len + encoded_len_varint(len as u64);
    let out = ByteVec.with_capacity(total);
    let storage = unsafe { out.allocator.alloc(u8, total) } catch return out;
    defer { unsafe { out.allocator.free(storage); } }
    let wbuf = SliceBufMut.new(storage);
    encode_varint(len as u64, *wbuf);
    msg.encode_raw(*wbuf);
    out.extend_from_slice(wbuf.as_written());
    return out;
}

/// Decodes an instance of `M` from `buf` and merges it into `msg`, consuming all remaining bytes.
pub fn message_merge(comptime M: type, msg: *M, buf: *SliceBuf): DecodeStatus {
    let ctx = DecodeContext.default();
    while (buf.has_remaining()) {
        let key_res = decode_key(buf);
        if (!key_res.is_ok) {
            return DecodeStatus.fail(key_res.err);
        }
        let st = msg.merge_field(key_res.value.tag, key_res.value.wire_type, buf, ctx);
        if (!st.is_ok) {
            return st;
        }
    }
    return DecodeStatus.ok();
}

/// Decodes a length-delimited instance of `M` from `buf` and merges it into `msg`.
pub fn message_merge_length_delimited(comptime M: type, msg: *M, buf: *SliceBuf): DecodeStatus {
    return message_codec.merge(M, .LengthDelimited, msg, buf, DecodeContext.default());
}

/// Decodes a fresh default-initialized instance of `M` from `buf`.
pub fn message_decode(comptime M: type, buf: *SliceBuf): DecodeResult<M> {
    let msg: M = M.default();
    let st = message_merge(M, *msg, buf);
    if (!st.is_ok) {
        return DecodeResult<M>.fail(st.err, msg);
    }
    return DecodeResult<M>.ok(msg);
}

/// Decodes a fresh length-delimited instance of `M` from `buf`.
pub fn message_decode_length_delimited(comptime M: type, buf: *SliceBuf): DecodeResult<M> {
    let msg: M = M.default();
    let st = message_merge_length_delimited(M, *msg, buf);
    if (!st.is_ok) {
        return DecodeResult<M>.fail(st.err, msg);
    }
    return DecodeResult<M>.ok(msg);
}

// ===========================================================================
// Embedded Message & Group Codecs (prost/src/encoding.rs `mod message` & `mod group`)
// ===========================================================================

/// Encoding and decoding functions for embedded Protobuf message fields
/// (1:1 port of `prost::encoding::message`).
pub static struct message_codec {
    /// Encodes an embedded message `msg` with `tag` into `buf`.
    pub fn encode(comptime M: type, tag: u32, msg: *const M, buf: *SliceBufMut) {
        encode_key(tag, .LengthDelimited, buf);
        encode_varint(msg.encoded_len() as u64, buf);
        msg.encode_raw(buf);
    }

    /// Decodes a length-delimited embedded message from `buf` and merges it into `msg`.
    pub fn merge(
        comptime M: type,
        wire_type: WireType,
        msg: *M,
        buf: *SliceBuf,
        ctx: DecodeContext,
    ): DecodeStatus {
        let chk = check_wire_type(.LengthDelimited, wire_type);
        if (!chk.is_ok) { return chk; }
        let lim = ctx.limit_reached();
        if (!lim.is_ok) { return lim; }

        let len_res = decode_varint(buf);
        if (!len_res.is_ok) { return DecodeStatus.fail(len_res.err); }
        let len: u64 = len_res.value;
        let remaining: usize = buf.remaining();
        if (len > (remaining as u64)) {
            return DecodeStatus.fail_msg("buffer underflow");
        }

        let inner_ctx = ctx.enter_recursion();
        let limit: usize = remaining - (len as usize);
        while (buf.remaining() > limit) {
            let k_res = decode_key(buf);
            if (!k_res.is_ok) { return DecodeStatus.fail(k_res.err); }
            let st = msg.merge_field(k_res.value.tag, k_res.value.wire_type, buf, inner_ctx);
            if (!st.is_ok) { return st; }
        }
        if (buf.remaining() != limit) {
            return DecodeStatus.fail_msg("delimited length exceeded");
        }
        return DecodeStatus.ok();
    }

    /// Encodes a repeated slice of embedded messages.
    pub fn encode_repeated(comptime M: type, tag: u32, messages: []const M, buf: *SliceBufMut) {
        let i: usize = 0;
        while (i < messages.len) {
            message_codec.encode(M, tag, &messages[i], buf);
            i += 1;
        }
    }

    /// Decodes a repeated embedded message element and appends it to `messages`.
    pub fn merge_repeated(
        comptime M: type,
        wire_type: WireType,
        messages: *std.ArrayListUnmanaged(M),
        allocator: std.mem.Allocator,
        buf: *SliceBuf,
        ctx: DecodeContext,
    ): DecodeStatus {
        let chk = check_wire_type(.LengthDelimited, wire_type);
        if (!chk.is_ok) { return chk; }
        let msg: M = M.default();
        let st = message_codec.merge(M, .LengthDelimited, *msg, buf, ctx);
        if (!st.is_ok) { return st; }
        messages.append(allocator, msg) catch {};
        return DecodeStatus.ok();
    }

    /// Returns the encoded byte length of an embedded message field.
    @inline
    pub fn encoded_len(comptime M: type, tag: u32, msg: *const M): usize {
        let len: usize = msg.encoded_len();
        return key_len(tag) + encoded_len_varint(len as u64) + len;
    }

    /// Returns the encoded byte length of a repeated slice of embedded messages.
    @inline
    pub fn encoded_len_repeated(comptime M: type, tag: u32, messages: []const M): usize {
        let total: usize = key_len(tag) * messages.len;
        let i: usize = 0;
        while (i < messages.len) {
            let len: usize = messages[i].encoded_len();
            total += encoded_len_varint(len as u64) + len;
            i += 1;
        }
        return total;
    }
}

/// Encoding and decoding functions for deprecated proto2 `group` fields
/// (1:1 port of `prost::encoding::group`).
pub static struct group_codec {
    /// Encodes a group message `msg` wrapped in `StartGroup` / `EndGroup` keys.
    pub fn encode(comptime M: type, tag: u32, msg: *const M, buf: *SliceBufMut) {
        encode_key(tag, .StartGroup, buf);
        msg.encode_raw(buf);
        encode_key(tag, .EndGroup, buf);
    }

    /// Decodes a proto2 group from `buf` until the matching `EndGroup` key is reached.
    pub fn merge(
        comptime M: type,
        tag: u32,
        wire_type: WireType,
        msg: *M,
        buf: *SliceBuf,
        ctx: DecodeContext,
    ): DecodeStatus {
        let chk = check_wire_type(.StartGroup, wire_type);
        if (!chk.is_ok) { return chk; }
        let lim = ctx.limit_reached();
        if (!lim.is_ok) { return lim; }

        let inner_ctx = ctx.enter_recursion();
        while (true) {
            let k_res = decode_key(buf);
            if (!k_res.is_ok) { return DecodeStatus.fail(k_res.err); }
            if (k_res.value.wire_type == .EndGroup) {
                if (k_res.value.tag != tag) {
                    return DecodeStatus.fail_msg("unexpected end group tag");
                }
                return DecodeStatus.ok();
            }
            let st = msg.merge_field(k_res.value.tag, k_res.value.wire_type, buf, inner_ctx);
            if (!st.is_ok) { return st; }
        }
    }

    /// Encodes a repeated slice of proto2 group messages.
    pub fn encode_repeated(comptime M: type, tag: u32, messages: []const M, buf: *SliceBufMut) {
        let i: usize = 0;
        while (i < messages.len) {
            group_codec.encode(M, tag, &messages[i], buf);
            i += 1;
        }
    }

    /// Decodes a repeated proto2 group element and appends it to `messages`.
    pub fn merge_repeated(
        comptime M: type,
        tag: u32,
        wire_type: WireType,
        messages: *std.ArrayListUnmanaged(M),
        allocator: std.mem.Allocator,
        buf: *SliceBuf,
        ctx: DecodeContext,
    ): DecodeStatus {
        let chk = check_wire_type(.StartGroup, wire_type);
        if (!chk.is_ok) { return chk; }
        let msg: M = M.default();
        let st = group_codec.merge(M, tag, .StartGroup, *msg, buf, ctx);
        if (!st.is_ok) { return st; }
        messages.append(allocator, msg) catch {};
        return DecodeStatus.ok();
    }

    /// Returns the encoded byte length of a single proto2 group field.
    @inline
    pub fn encoded_len(comptime M: type, tag: u32, msg: *const M): usize {
        return ((2 as usize) * key_len(tag)) + msg.encoded_len();
    }

    /// Returns the encoded byte length of a repeated slice of proto2 group fields.
    @inline
    pub fn encoded_len_repeated(comptime M: type, tag: u32, messages: []const M): usize {
        let total: usize = (2 as usize) * key_len(tag) * messages.len;
        let i: usize = 0;
        while (i < messages.len) {
            total += messages[i].encoded_len();
            i += 1;
        }
        return total;
    }
}

// ===========================================================================
// Box<M> Message Adapter (1:1 port of `impl<M: Message> Message for Box<M>`)
// ===========================================================================

/// Wrapper delegating `Message` operations to an inner message `M` (mirrors `Box<M>`).
pub struct BoxedMessage<M> {
    pub inner: M;

    /// Wraps `value` in a `BoxedMessage<M>`.
    pub static fn new(value: M): BoxedMessage<M> {
        return BoxedMessage<M>{ inner: value };
    }

    /// Delegates `encode_raw` to `_.inner`.
    pub fn encode_raw(buf: *SliceBufMut) {
        _.inner.encode_raw(buf);
    }

    /// Delegates `merge_field` to `_.inner`.
    pub fn merge_field(*_, tag: u32, wire_type: WireType, buf: *SliceBuf, ctx: DecodeContext): DecodeStatus {
        return _.inner.merge_field(tag, wire_type, buf, ctx);
    }

    /// Delegates `encoded_len` to `_.inner`.
    pub fn encoded_len(): usize {
        return _.inner.encoded_len();
    }

    /// Delegates `clear` to `_.inner`.
    pub fn clear(*_) {
        _.inner.clear();
    }
}

// ===========================================================================
// Protocol Buffers Well-Known Wrapper Types (1:1 port of prost/src/types.rs)
// ===========================================================================

/// `google.protobuf.BoolValue` wrapper message.
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub struct BoolValue {
    pub value: bool = false;

    pub static fn default(): BoolValue { return BoolValue{ value: false }; }
    pub static fn new(v: bool): BoolValue { return BoolValue{ value: v }; }

    pub fn encode_raw(buf: *SliceBufMut) {
        if (_.value) { bool_codec.encode(1, _.value, buf); }
    }

    pub fn merge_field(*_, tag: u32, wire_type: WireType, buf: *SliceBuf, ctx: DecodeContext): DecodeStatus {
        if (tag == 1) { return bool_codec.merge(wire_type, *_.value, buf, ctx); }
        return skip_field(wire_type, tag, buf, ctx);
    }

    pub fn encoded_len(): usize {
        return if (_.value) 2 else 0;
    }

    pub fn clear(*_) {
        _.value = false;
    }
}

impl Message for BoolValue {
    fn encode_raw(buf: *SliceBufMut) { _.encode_raw(buf); }
    fn merge_field(*_, tag: u32, wire_type: WireType, buf: *SliceBuf, ctx: DecodeContext): DecodeStatus {
        return _.merge_field(tag, wire_type, buf, ctx);
    }
    fn encoded_len(): usize { return _.encoded_len(); }
    fn clear(*_) { _.clear(); }
}

impl Name for BoolValue {
    fn message_name(): string { return "BoolValue"; }
    fn package_name(): string { return "google.protobuf"; }
    fn full_name_to(out: []u8): usize { return format_full_name("google.protobuf", "BoolValue", out); }
    fn type_url_to(out: []u8): usize { return format_googleapis_type_url("google.protobuf", "BoolValue", out); }
}

/// `google.protobuf.UInt32Value` wrapper message.
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub struct UInt32Value {
    pub value: u32 = 0;

    pub static fn default(): UInt32Value { return UInt32Value{ value: 0 }; }
    pub static fn new(v: u32): UInt32Value { return UInt32Value{ value: v }; }

    pub fn encode_raw(buf: *SliceBufMut) {
        if (_.value != 0) { uint32_codec.encode(1, _.value, buf); }
    }

    pub fn merge_field(*_, tag: u32, wire_type: WireType, buf: *SliceBuf, ctx: DecodeContext): DecodeStatus {
        if (tag == 1) { return uint32_codec.merge(wire_type, *_.value, buf, ctx); }
        return skip_field(wire_type, tag, buf, ctx);
    }

    pub fn encoded_len(): usize {
        return if (_.value != 0) uint32_codec.encoded_len(1, _.value) else 0;
    }

    pub fn clear(*_) {
        _.value = 0;
    }
}

impl Message for UInt32Value {
    fn encode_raw(buf: *SliceBufMut) { _.encode_raw(buf); }
    fn merge_field(*_, tag: u32, wire_type: WireType, buf: *SliceBuf, ctx: DecodeContext): DecodeStatus {
        return _.merge_field(tag, wire_type, buf, ctx);
    }
    fn encoded_len(): usize { return _.encoded_len(); }
    fn clear(*_) { _.clear(); }
}

impl Name for UInt32Value {
    fn message_name(): string { return "UInt32Value"; }
    fn package_name(): string { return "google.protobuf"; }
    fn full_name_to(out: []u8): usize { return format_full_name("google.protobuf", "UInt32Value", out); }
    fn type_url_to(out: []u8): usize { return format_googleapis_type_url("google.protobuf", "UInt32Value", out); }
}

/// `google.protobuf.UInt64Value` wrapper message.
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub struct UInt64Value {
    pub value: u64 = 0;

    pub static fn default(): UInt64Value { return UInt64Value{ value: 0 }; }
    pub static fn new(v: u64): UInt64Value { return UInt64Value{ value: v }; }

    pub fn encode_raw(buf: *SliceBufMut) {
        if (_.value != 0) { uint64_codec.encode(1, _.value, buf); }
    }

    pub fn merge_field(*_, tag: u32, wire_type: WireType, buf: *SliceBuf, ctx: DecodeContext): DecodeStatus {
        if (tag == 1) { return uint64_codec.merge(wire_type, *_.value, buf, ctx); }
        return skip_field(wire_type, tag, buf, ctx);
    }

    pub fn encoded_len(): usize {
        return if (_.value != 0) uint64_codec.encoded_len(1, _.value) else 0;
    }

    pub fn clear(*_) {
        _.value = 0;
    }
}

impl Message for UInt64Value {
    fn encode_raw(buf: *SliceBufMut) { _.encode_raw(buf); }
    fn merge_field(*_, tag: u32, wire_type: WireType, buf: *SliceBuf, ctx: DecodeContext): DecodeStatus {
        return _.merge_field(tag, wire_type, buf, ctx);
    }
    fn encoded_len(): usize { return _.encoded_len(); }
    fn clear(*_) { _.clear(); }
}

impl Name for UInt64Value {
    fn message_name(): string { return "UInt64Value"; }
    fn package_name(): string { return "google.protobuf"; }
    fn full_name_to(out: []u8): usize { return format_full_name("google.protobuf", "UInt64Value", out); }
    fn type_url_to(out: []u8): usize { return format_googleapis_type_url("google.protobuf", "UInt64Value", out); }
}

/// `google.protobuf.Int32Value` wrapper message.
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub struct Int32Value {
    pub value: i32 = 0;

    pub static fn default(): Int32Value { return Int32Value{ value: 0 }; }
    pub static fn new(v: i32): Int32Value { return Int32Value{ value: v }; }

    pub fn encode_raw(buf: *SliceBufMut) {
        if (_.value != 0) { int32_codec.encode(1, _.value, buf); }
    }

    pub fn merge_field(*_, tag: u32, wire_type: WireType, buf: *SliceBuf, ctx: DecodeContext): DecodeStatus {
        if (tag == 1) { return int32_codec.merge(wire_type, *_.value, buf, ctx); }
        return skip_field(wire_type, tag, buf, ctx);
    }

    pub fn encoded_len(): usize {
        return if (_.value != 0) int32_codec.encoded_len(1, _.value) else 0;
    }

    pub fn clear(*_) {
        _.value = 0;
    }
}

impl Message for Int32Value {
    fn encode_raw(buf: *SliceBufMut) { _.encode_raw(buf); }
    fn merge_field(*_, tag: u32, wire_type: WireType, buf: *SliceBuf, ctx: DecodeContext): DecodeStatus {
        return _.merge_field(tag, wire_type, buf, ctx);
    }
    fn encoded_len(): usize { return _.encoded_len(); }
    fn clear(*_) { _.clear(); }
}

impl Name for Int32Value {
    fn message_name(): string { return "Int32Value"; }
    fn package_name(): string { return "google.protobuf"; }
    fn full_name_to(out: []u8): usize { return format_full_name("google.protobuf", "Int32Value", out); }
    fn type_url_to(out: []u8): usize { return format_googleapis_type_url("google.protobuf", "Int32Value", out); }
}

/// `google.protobuf.Int64Value` wrapper message.
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub struct Int64Value {
    pub value: i64 = 0;

    pub static fn default(): Int64Value { return Int64Value{ value: 0 }; }
    pub static fn new(v: i64): Int64Value { return Int64Value{ value: v }; }

    pub fn encode_raw(buf: *SliceBufMut) {
        if (_.value != 0) { int64_codec.encode(1, _.value, buf); }
    }

    pub fn merge_field(*_, tag: u32, wire_type: WireType, buf: *SliceBuf, ctx: DecodeContext): DecodeStatus {
        if (tag == 1) { return int64_codec.merge(wire_type, *_.value, buf, ctx); }
        return skip_field(wire_type, tag, buf, ctx);
    }

    pub fn encoded_len(): usize {
        return if (_.value != 0) int64_codec.encoded_len(1, _.value) else 0;
    }

    pub fn clear(*_) {
        _.value = 0;
    }
}

impl Message for Int64Value {
    fn encode_raw(buf: *SliceBufMut) { _.encode_raw(buf); }
    fn merge_field(*_, tag: u32, wire_type: WireType, buf: *SliceBuf, ctx: DecodeContext): DecodeStatus {
        return _.merge_field(tag, wire_type, buf, ctx);
    }
    fn encoded_len(): usize { return _.encoded_len(); }
    fn clear(*_) { _.clear(); }
}

impl Name for Int64Value {
    fn message_name(): string { return "Int64Value"; }
    fn package_name(): string { return "google.protobuf"; }
    fn full_name_to(out: []u8): usize { return format_full_name("google.protobuf", "Int64Value", out); }
    fn type_url_to(out: []u8): usize { return format_googleapis_type_url("google.protobuf", "Int64Value", out); }
}

/// `google.protobuf.FloatValue` wrapper message.
@[Copy, Clone, Debug, PartialEq]
pub struct FloatValue {
    pub value: f32 = 0.0;

    pub static fn default(): FloatValue { return FloatValue{ value: 0.0 }; }
    pub static fn new(v: f32): FloatValue { return FloatValue{ value: v }; }

    pub fn encode_raw(buf: *SliceBufMut) {
        if (_.value != 0.0) { float_codec.encode(1, _.value, buf); }
    }

    pub fn merge_field(*_, tag: u32, wire_type: WireType, buf: *SliceBuf, ctx: DecodeContext): DecodeStatus {
        if (tag == 1) { return float_codec.merge(wire_type, *_.value, buf, ctx); }
        return skip_field(wire_type, tag, buf, ctx);
    }

    pub fn encoded_len(): usize {
        return if (_.value != 0.0) float_codec.encoded_len(1, _.value) else 0;
    }

    pub fn clear(*_) {
        _.value = 0.0;
    }
}

impl Message for FloatValue {
    fn encode_raw(buf: *SliceBufMut) { _.encode_raw(buf); }
    fn merge_field(*_, tag: u32, wire_type: WireType, buf: *SliceBuf, ctx: DecodeContext): DecodeStatus {
        return _.merge_field(tag, wire_type, buf, ctx);
    }
    fn encoded_len(): usize { return _.encoded_len(); }
    fn clear(*_) { _.clear(); }
}

impl Name for FloatValue {
    fn message_name(): string { return "FloatValue"; }
    fn package_name(): string { return "google.protobuf"; }
    fn full_name_to(out: []u8): usize { return format_full_name("google.protobuf", "FloatValue", out); }
    fn type_url_to(out: []u8): usize { return format_googleapis_type_url("google.protobuf", "FloatValue", out); }
}

/// `google.protobuf.DoubleValue` wrapper message.
@[Copy, Clone, Debug, PartialEq]
pub struct DoubleValue {
    pub value: f64 = 0.0;

    pub static fn default(): DoubleValue { return DoubleValue{ value: 0.0 }; }
    pub static fn new(v: f64): DoubleValue { return DoubleValue{ value: v }; }

    pub fn encode_raw(buf: *SliceBufMut) {
        if (_.value != 0.0) { double_codec.encode(1, _.value, buf); }
    }

    pub fn merge_field(*_, tag: u32, wire_type: WireType, buf: *SliceBuf, ctx: DecodeContext): DecodeStatus {
        if (tag == 1) { return double_codec.merge(wire_type, *_.value, buf, ctx); }
        return skip_field(wire_type, tag, buf, ctx);
    }

    pub fn encoded_len(): usize {
        return if (_.value != 0.0) double_codec.encoded_len(1, _.value) else 0;
    }

    pub fn clear(*_) {
        _.value = 0.0;
    }
}

impl Message for DoubleValue {
    fn encode_raw(buf: *SliceBufMut) { _.encode_raw(buf); }
    fn merge_field(*_, tag: u32, wire_type: WireType, buf: *SliceBuf, ctx: DecodeContext): DecodeStatus {
        return _.merge_field(tag, wire_type, buf, ctx);
    }
    fn encoded_len(): usize { return _.encoded_len(); }
    fn clear(*_) { _.clear(); }
}

impl Name for DoubleValue {
    fn message_name(): string { return "DoubleValue"; }
    fn package_name(): string { return "google.protobuf"; }
    fn full_name_to(out: []u8): usize { return format_full_name("google.protobuf", "DoubleValue", out); }
    fn type_url_to(out: []u8): usize { return format_googleapis_type_url("google.protobuf", "DoubleValue", out); }
}

/// `google.protobuf.StringValue` wrapper message.
pub struct StringValue {
    pub value: StringBuf = StringBuf.new();

    pub static fn default(): StringValue { return StringValue{ value: StringBuf.new() }; }
    pub static fn from_str(s: string): StringValue { return StringValue{ value: StringBuf.from_str(s) }; }

    pub fn deinit(*_) {
        _.value.deinit();
    }

    pub fn encode_raw(buf: *SliceBufMut) {
        if (!_.value.is_empty()) { string_codec.encode(1, _.value.as_str(), buf); }
    }

    pub fn merge_field(*_, tag: u32, wire_type: WireType, buf: *SliceBuf, ctx: DecodeContext): DecodeStatus {
        if (tag == 1) { return string_codec.merge(wire_type, *_.value, buf, ctx); }
        return skip_field(wire_type, tag, buf, ctx);
    }

    pub fn encoded_len(): usize {
        return if (!_.value.is_empty()) string_codec.encoded_len(1, _.value.as_str()) else 0;
    }

    pub fn clear(*_) {
        _.value.clear();
    }
}

impl Message for StringValue {
    fn encode_raw(buf: *SliceBufMut) { _.encode_raw(buf); }
    fn merge_field(*_, tag: u32, wire_type: WireType, buf: *SliceBuf, ctx: DecodeContext): DecodeStatus {
        return _.merge_field(tag, wire_type, buf, ctx);
    }
    fn encoded_len(): usize { return _.encoded_len(); }
    fn clear(*_) { _.clear(); }
}

impl Name for StringValue {
    fn message_name(): string { return "StringValue"; }
    fn package_name(): string { return "google.protobuf"; }
    fn full_name_to(out: []u8): usize { return format_full_name("google.protobuf", "StringValue", out); }
    fn type_url_to(out: []u8): usize { return format_googleapis_type_url("google.protobuf", "StringValue", out); }
}

/// `google.protobuf.BytesValue` wrapper message (zero-copy `Bytes` variant).
@[Copy, Clone, Debug]
pub struct BytesValue {
    pub value: Bytes = Bytes.empty();

    pub static fn default(): BytesValue { return BytesValue{ value: Bytes.empty() }; }
    pub static fn from_slice(s: []const u8): BytesValue { return BytesValue{ value: Bytes.from_slice(s) }; }

    pub fn encode_raw(buf: *SliceBufMut) {
        if (!_.value.is_empty()) { bytes_codec.encode_bytes(1, _.value, buf); }
    }

    pub fn merge_field(*_, tag: u32, wire_type: WireType, buf: *SliceBuf, ctx: DecodeContext): DecodeStatus {
        if (tag == 1) { return bytes_codec.merge_bytes(wire_type, *_.value, buf, ctx); }
        return skip_field(wire_type, tag, buf, ctx);
    }

    pub fn encoded_len(): usize {
        return if (!_.value.is_empty()) bytes_codec.encoded_len(1, _.value.as_slice()) else 0;
    }

    pub fn clear(*_) {
        _.value.clear();
    }
}

impl Message for BytesValue {
    fn encode_raw(buf: *SliceBufMut) { _.encode_raw(buf); }
    fn merge_field(*_, tag: u32, wire_type: WireType, buf: *SliceBuf, ctx: DecodeContext): DecodeStatus {
        return _.merge_field(tag, wire_type, buf, ctx);
    }
    fn encoded_len(): usize { return _.encoded_len(); }
    fn clear(*_) { _.clear(); }
}

impl Name for BytesValue {
    fn message_name(): string { return "BytesValue"; }
    fn package_name(): string { return "google.protobuf"; }
    fn full_name_to(out: []u8): usize { return format_full_name("google.protobuf", "BytesValue", out); }
    fn type_url_to(out: []u8): usize { return format_googleapis_type_url("google.protobuf", "BytesValue", out); }
}

/// `google.protobuf.BytesValue` wrapper message (owned `ByteVec` / `Vec<u8>` variant).
pub struct ByteVecValue {
    pub value: ByteVec = ByteVec.new();

    pub static fn default(): ByteVecValue { return ByteVecValue{ value: ByteVec.new() }; }

    pub fn deinit(*_) {
        _.value.deinit();
    }

    pub fn encode_raw(buf: *SliceBufMut) {
        if (!_.value.is_empty()) { bytes_codec.encode(1, _.value.as_slice(), buf); }
    }

    pub fn merge_field(*_, tag: u32, wire_type: WireType, buf: *SliceBuf, ctx: DecodeContext): DecodeStatus {
        if (tag == 1) { return bytes_codec.merge(wire_type, *_.value, buf, ctx); }
        return skip_field(wire_type, tag, buf, ctx);
    }

    pub fn encoded_len(): usize {
        return if (!_.value.is_empty()) bytes_codec.encoded_len(1, _.value.as_slice()) else 0;
    }

    pub fn clear(*_) {
        _.value.clear();
    }
}

impl Message for ByteVecValue {
    fn encode_raw(buf: *SliceBufMut) { _.encode_raw(buf); }
    fn merge_field(*_, tag: u32, wire_type: WireType, buf: *SliceBuf, ctx: DecodeContext): DecodeStatus {
        return _.merge_field(tag, wire_type, buf, ctx);
    }
    fn encoded_len(): usize { return _.encoded_len(); }
    fn clear(*_) { _.clear(); }
}

impl Name for ByteVecValue {
    fn message_name(): string { return "BytesValue"; }
    fn package_name(): string { return "google.protobuf"; }
    fn full_name_to(out: []u8): usize { return format_full_name("google.protobuf", "BytesValue", out); }
    fn type_url_to(out: []u8): usize { return format_googleapis_type_url("google.protobuf", "BytesValue", out); }
}

/// `google.protobuf.Empty` wrapper message (1:1 port of `impl Message for ()`).
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub struct EmptyValue {
    pub static fn default(): EmptyValue { return EmptyValue{}; }

    pub fn encode_raw(buf: *SliceBufMut) {
        * = buf;
    }

    pub fn merge_field(*_, tag: u32, wire_type: WireType, buf: *SliceBuf, ctx: DecodeContext): DecodeStatus {
        return skip_field(wire_type, tag, buf, ctx);
    }

    pub fn encoded_len(): usize {
        return 0;
    }

    pub fn clear(*_) {}
}

impl Message for EmptyValue {
    fn encode_raw(buf: *SliceBufMut) { _.encode_raw(buf); }
    fn merge_field(*_, tag: u32, wire_type: WireType, buf: *SliceBuf, ctx: DecodeContext): DecodeStatus {
        return _.merge_field(tag, wire_type, buf, ctx);
    }
    fn encoded_len(): usize { return _.encoded_len(); }
    fn clear(*_) { _.clear(); }
}

impl Name for EmptyValue {
    fn message_name(): string { return "Empty"; }
    fn package_name(): string { return "google.protobuf"; }
    fn full_name_to(out: []u8): usize { return format_full_name("google.protobuf", "Empty", out); }
    fn type_url_to(out: []u8): usize { return format_googleapis_type_url("google.protobuf", "Empty", out); }
}
