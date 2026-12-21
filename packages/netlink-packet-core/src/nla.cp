// Netlink Attribute (NLA / RTA) binary buffer views, DefaultNla, and NlasIterator.
// Mirrors crates.io/netlink-packet-core@0.9.0 src/nla.rs.

const std = @import("std");
import {
    NLA_F_NESTED,
    NLA_F_NET_BYTEORDER,
    NLA_TYPE_MASK,
    NLA_ALIGNTO,
    NLA_HEADER_SIZE,
    nlaAlign,
} from "./constants.cp";
import {
    NetlinkDecodeErr,
    parseU16,
    emitU16,
} from "./parsers.cp";

/// Zero-copy read-only view over a Netlink Attribute (NLA) TLV record.
pub struct NlaBuffer {
    buffer: []const u8;

    pub static fn init(buf: []const u8): NlaBuffer {
        return .{ .buffer = buf };
    }

    pub static fn initChecked(buf: []const u8): NlaBuffer! {
        const nla = init(buf);
        try nla.checkBufferLength();
        return nla;
    }

    pub static fn new_checked(buf: []const u8): NlaBuffer! {
        return initChecked(buf);
    }

    pub fn checkBufferLength(): void! {
        const len = _.buffer.len;
        if (len < NLA_HEADER_SIZE) {
            return NetlinkDecodeErr.NlaBufferTooSmall;
        }
        const nla_len: usize = _.length();
        if (len < nla_len) {
            return NetlinkDecodeErr.NlaLengthMismatch;
        }
        if (nla_len < NLA_HEADER_SIZE) {
            return NetlinkDecodeErr.NlaInvalidLength;
        }
    }

    pub fn intoInner(): []const u8 {
        return _.buffer;
    }

    /// Returns the attribute type with `NLA_F_NESTED` and `NLA_F_NET_BYTEORDER` masked out.
    pub fn kind(): u16 {
        const raw = parseU16(_.buffer[2..4]) catch 0;
        return raw & NLA_TYPE_MASK;
    }

    /// Returns the raw 16-bit type field including flags.
    pub fn rawKind(): u16 {
        return parseU16(_.buffer[2..4]) catch 0;
    }

    pub fn nestedFlag(): bool {
        const raw = parseU16(_.buffer[2..4]) catch 0;
        return (raw & NLA_F_NESTED) != 0;
    }

    pub fn nested_flag(): bool {
        return _.nestedFlag();
    }

    pub fn networkByteOrderFlag(): bool {
        const raw = parseU16(_.buffer[2..4]) catch 0;
        return (raw & NLA_F_NET_BYTEORDER) != 0;
    }

    pub fn network_byte_order_flag(): bool {
        return _.networkByteOrderFlag();
    }

    /// Returns the `nla_len` field (header + value, excluding trailing alignment padding).
    pub fn length(): u16 {
        return parseU16(_.buffer[0..2]) catch 0;
    }

    /// Returns the aligned total byte length of this NLA including trailing padding.
    pub fn alignedLength(): usize {
        return nlaAlign(_.length());
    }

    /// Returns the byte length of the value payload (`length - 4`).
    pub fn valueLength(): usize {
        const nla_len: usize = _.length();
        if (nla_len < NLA_HEADER_SIZE) return 0;
        return nla_len - NLA_HEADER_SIZE;
    }

    pub fn value_length(): usize {
        return _.valueLength();
    }

    /// Returns a zero-copy slice of the attribute's value payload.
    pub fn value(): []const u8 {
        const vlen = _.valueLength();
        return _.buffer[NLA_HEADER_SIZE..(NLA_HEADER_SIZE + vlen)];
    }
}

/// Zero-copy mutable view over a Netlink Attribute (NLA) TLV record.
pub struct NlaBufferMut {
    buffer: []u8;

    pub static fn init(buf: []u8): NlaBufferMut {
        return .{ .buffer = buf };
    }

    pub fn kind(): u16 {
        const raw = parseU16(_.buffer[2..4]) catch 0;
        return raw & NLA_TYPE_MASK;
    }

    pub fn rawKind(): u16 {
        return parseU16(_.buffer[2..4]) catch 0;
    }

    pub fn length(): u16 {
        return parseU16(_.buffer[0..2]) catch 0;
    }

    pub fn setKind(*_, attr_kind: u16) {
        emitU16(_.buffer[2..4], attr_kind & NLA_TYPE_MASK) catch {};
    }

    pub fn set_kind(*_, attr_kind: u16) {
        _.setKind(attr_kind);
    }

    pub fn setNestedFlag(*_) {
        const current = _.rawKind();
        emitU16(_.buffer[2..4], current | NLA_F_NESTED) catch {};
    }

    pub fn set_nested_flag(*_) {
        _.setNestedFlag();
    }

    pub fn setNetworkByteOrderFlag(*_) {
        const current = _.rawKind();
        emitU16(_.buffer[2..4], current | NLA_F_NET_BYTEORDER) catch {};
    }

    pub fn set_network_byte_order_flag(*_) {
        _.setNetworkByteOrderFlag();
    }

    pub fn setLength(*_, attr_len: u16) {
        emitU16(_.buffer[0..2], attr_len) catch {};
    }

    pub fn set_length(*_, attr_len: u16) {
        _.setLength(attr_len);
    }

    pub fn valueLength(): usize {
        const nla_len: usize = _.length();
        if (nla_len < NLA_HEADER_SIZE) return 0;
        return nla_len - NLA_HEADER_SIZE;
    }

    pub fn valueMut(*_): []u8 {
        const vlen = _.valueLength();
        return _.buffer[NLA_HEADER_SIZE..(NLA_HEADER_SIZE + vlen)];
    }

    pub fn value_mut(*_): []u8 {
        return _.valueMut();
    }
}

/// Owned generic Netlink Attribute (`DefaultNla`) holding raw type+flags and value bytes.
pub struct DefaultNla {
    kind_val: u16;
    value_bytes: []u8;
    owned: bool = true;

    pub static fn init(allocator: std.mem.Allocator, attr_kind: u16, val: []const u8): DefaultNla! {
        const copy = try unsafe { allocator.dupe(u8, val) };
        return .{ .kind_val = attr_kind, .value_bytes = copy, .owned = true };
    }

    pub fn kind(): u16 {
        return _.kind_val;
    }

    pub fn baseKind(): u16 {
        return _.kind_val & NLA_TYPE_MASK;
    }

    pub fn value(): []const u8 {
        return _.value_bytes;
    }

    pub fn valueLen(): usize {
        return _.value_bytes.len;
    }

    pub fn value_len(): usize {
        return _.valueLen();
    }

    pub fn isNested(): bool {
        return (_.kind_val & NLA_F_NESTED) != 0;
    }

    pub fn is_nested(): bool {
        return _.isNested();
    }

    pub fn isNetworkByteOrder(): bool {
        return (_.kind_val & NLA_F_NET_BYTEORDER) != 0;
    }

    pub fn is_network_byteorder(): bool {
        return _.isNetworkByteOrder();
    }

    /// Total 4-byte aligned length needed to emit this NLA (header + value + padding).
    pub fn bufferLen(): usize {
        return nlaAlign(_.value_bytes.len) + NLA_HEADER_SIZE;
    }

    pub fn buffer_len(): usize {
        return _.bufferLen();
    }

    /// Emits this NLA (including header, value, and zero-filled alignment padding) into `buf`.
    pub fn emit(buf: []u8): void! {
        const total = _.bufferLen();
        if (buf.len < total) return NetlinkDecodeErr.BufferTooSmall;
        let nb = NlaBufferMut.init(buf);
        nb.setKind(_.kind_val);
        if (_.isNetworkByteOrder()) nb.setNetworkByteOrderFlag();
        if (_.isNested()) nb.setNestedFlag();
        nb.setLength(@intCast(_.value_bytes.len + NLA_HEADER_SIZE));
        if (_.value_bytes.len > 0) {
            @memcpy(nb.valueMut()[0.._.value_bytes.len], _.value_bytes);
        }
        const padding = nlaAlign(_.value_bytes.len) - _.value_bytes.len;
        for (i of 0..padding) {
            buf[NLA_HEADER_SIZE + _.value_bytes.len + i] = 0;
        }
    }

    pub static fn parse(allocator: std.mem.Allocator, nb: NlaBuffer): DefaultNla! {
        let attr_kind = nb.kind();
        if (nb.networkByteOrderFlag()) attr_kind = attr_kind | NLA_F_NET_BYTEORDER;
        if (nb.nestedFlag()) attr_kind = attr_kind | NLA_F_NESTED;
        const copy = try unsafe { allocator.dupe(u8, nb.value()) };
        return .{ .kind_val = attr_kind, .value_bytes = copy, .owned = true };
    }

    pub fn eql(other: DefaultNla): bool {
        if (_.kind_val != other.kind_val) return false;
        return std.mem.eql(u8, _.value_bytes, other.value_bytes);
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.owned) {
            unsafe { allocator.free(_.value_bytes); }
            _.value_bytes = &.{};
            _.owned = false;
        }
    }
}

/// Computes total aligned buffer length for a slice of `DefaultNla` attributes.
pub fn nlaSliceBufferLen(nlas: []const DefaultNla): usize {
    let total: usize = 0;
    for (nla of nlas) {
        total += nla.bufferLen();
    }
    return total;
}

/// Emits a slice of `DefaultNla` attributes sequentially into `buf`.
pub fn emitNlaSlice(nlas: []const DefaultNla, buf: []u8): void! {
    let offset: usize = 0;
    for (nla of nlas) {
        const attr_len = nla.bufferLen();
        if (offset + attr_len > buf.len) return NetlinkDecodeErr.BufferTooSmall;
        try nla.emit(buf[offset..(offset + attr_len)]);
        offset += attr_len;
    }
}

/// Zero-copy iterator over a contiguous byte buffer of 4-byte aligned Netlink Attributes.
pub struct NlasIterator {
    position: usize = 0;
    buffer: []const u8;

    pub static fn init(buf: []const u8): NlasIterator {
        return .{ .position = 0, .buffer = buf };
    }

    /// Returns the next validated `NlaBuffer`, `null` at end-of-buffer, or a decode error.
    pub fn next(*_): (NlaBuffer?)! {
        if (_.position >= _.buffer.len) return null;
        const slice = _.buffer[_.position..];
        const nb = NlaBuffer.initChecked(slice) catch |e| {
            _.position = _.buffer.len;
            return e;
        };
        const step = nlaAlign(nb.length());
        if (step == 0) {
            _.position = _.buffer.len;
            return NetlinkDecodeErr.NlaInvalidLength;
        }
        _.position += step;
        return nb;
    }

    pub fn remaining(): []const u8 {
        if (_.position >= _.buffer.len) return &.{};
        return _.buffer[_.position..];
    }
}
