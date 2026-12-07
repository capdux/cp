// NetlinkBuffer, NetlinkBufferMut, NetlinkHeader, and NetlinkPacketIterator.
// Mirrors crates.io/netlink-packet-core@0.9.0 src/buffer.rs & src/header.rs.

const std = @import("std");
import {
    NETLINK_HEADER_LEN,
    NLMSG_ALIGNTO,
    nlmsgAlign,
    NetlinkFlags,
} from "./constants.cp";
import {
    NetlinkDecodeErr,
    parseU16,
    parseU32,
    emitU16,
    emitU32,
} from "./parsers.cp";

const LENGTH_OFF: usize = 0;
const TYPE_OFF: usize = 4;
const FLAGS_OFF: usize = 6;
const SEQ_OFF: usize = 8;
const PORT_OFF: usize = 12;

/// Zero-copy read-only view over a raw Netlink packet buffer.
pub struct NetlinkBuffer {
    buffer: []const u8;

    pub static fn init(buf: []const u8): NetlinkBuffer {
        return .{ .buffer = buf };
    }

    pub static fn initChecked(buf: []const u8): NetlinkBuffer! {
        const pkt = init(buf);
        try pkt.checkBufferLength();
        return pkt;
    }

    pub static fn new_checked(buf: []const u8): NetlinkBuffer! {
        return initChecked(buf);
    }

    pub fn checkBufferLength(): void! {
        const len = _.buffer.len;
        if (len < NETLINK_HEADER_LEN) {
            return NetlinkDecodeErr.InvalidBufferLength;
        }
        const pkt_len: usize = _.length();
        if (len < pkt_len) {
            return NetlinkDecodeErr.InvalidBufferLength;
        }
        if (pkt_len < NETLINK_HEADER_LEN) {
            return NetlinkDecodeErr.InvalidHeaderLength;
        }
    }

    pub fn intoInner(): []const u8 {
        return _.buffer;
    }

    pub fn length(): u32 {
        return parseU32(_.buffer[LENGTH_OFF..(LENGTH_OFF + 4)]) catch 0;
    }

    pub fn messageType(): u16 {
        return parseU16(_.buffer[TYPE_OFF..(TYPE_OFF + 2)]) catch 0;
    }

    pub fn message_type(): u16 {
        return _.messageType();
    }

    pub fn flags(): u16 {
        return parseU16(_.buffer[FLAGS_OFF..(FLAGS_OFF + 2)]) catch 0;
    }

    pub fn flagsSet(): NetlinkFlags {
        return NetlinkFlags.fromBits(_.flags());
    }

    pub fn sequenceNumber(): u32 {
        return parseU32(_.buffer[SEQ_OFF..(SEQ_OFF + 4)]) catch 0;
    }

    pub fn sequence_number(): u32 {
        return _.sequenceNumber();
    }

    pub fn portNumber(): u32 {
        return parseU32(_.buffer[PORT_OFF..(PORT_OFF + 4)]) catch 0;
    }

    pub fn port_number(): u32 {
        return _.portNumber();
    }

    pub fn payloadLength(): usize {
        const total: usize = _.length();
        if (total < NETLINK_HEADER_LEN) return 0;
        return total - NETLINK_HEADER_LEN;
    }

    pub fn payload_length(): usize {
        return _.payloadLength();
    }

    pub fn payload(): []const u8 {
        const total: usize = _.length();
        return _.buffer[NETLINK_HEADER_LEN..total];
    }
}

/// Zero-copy mutable view over a raw Netlink packet buffer.
pub struct NetlinkBufferMut {
    buffer: []u8;

    pub static fn init(buf: []u8): NetlinkBufferMut {
        return .{ .buffer = buf };
    }

    pub static fn initChecked(buf: []u8): NetlinkBufferMut! {
        if (buf.len < NETLINK_HEADER_LEN) {
            return NetlinkDecodeErr.InvalidBufferLength;
        }
        const pkt = init(buf);
        const total: usize = pkt.length();
        if (buf.len < total or total < NETLINK_HEADER_LEN) {
            return NetlinkDecodeErr.InvalidBufferLength;
        }
        return pkt;
    }

    pub fn length(): u32 {
        return parseU32(_.buffer[LENGTH_OFF..(LENGTH_OFF + 4)]) catch 0;
    }

    pub fn setLength(*_, value: u32) {
        emitU32(_.buffer[LENGTH_OFF..(LENGTH_OFF + 4)], value) catch {};
    }

    pub fn set_length(*_, value: u32) {
        _.setLength(value);
    }

    pub fn setMessageType(*_, value: u16) {
        emitU16(_.buffer[TYPE_OFF..(TYPE_OFF + 2)], value) catch {};
    }

    pub fn set_message_type(*_, value: u16) {
        _.setMessageType(value);
    }

    pub fn setFlags(*_, value: u16) {
        emitU16(_.buffer[FLAGS_OFF..(FLAGS_OFF + 2)], value) catch {};
    }

    pub fn set_flags(*_, value: u16) {
        _.setFlags(value);
    }

    pub fn setSequenceNumber(*_, value: u32) {
        emitU32(_.buffer[SEQ_OFF..(SEQ_OFF + 4)], value) catch {};
    }

    pub fn set_sequence_number(*_, value: u32) {
        _.setSequenceNumber(value);
    }

    pub fn setPortNumber(*_, value: u32) {
        emitU32(_.buffer[PORT_OFF..(PORT_OFF + 4)], value) catch {};
    }

    pub fn set_port_number(*_, value: u32) {
        _.setPortNumber(value);
    }

    pub fn payloadMut(*_): []u8 {
        const total: usize = _.length();
        return _.buffer[NETLINK_HEADER_LEN..total];
    }

    pub fn payload_mut(*_): []u8 {
        return _.payloadMut();
    }
}

/// High-level representation of the 16-byte Netlink packet header.
pub struct NetlinkHeader {
    length: u32 = 0;
    message_type: u16 = 0;
    flags: u16 = 0;
    sequence_number: u32 = 0;
    port_number: u32 = 0;

    pub static fn default(): NetlinkHeader {
        return .{};
    }

    pub static fn init(
        msg_len: u32,
        msg_type: u16,
        hdr_flags: u16,
        seq: u32,
        port: u32,
    ): NetlinkHeader {
        return .{
            .length = msg_len,
            .message_type = msg_type,
            .flags = hdr_flags,
            .sequence_number = seq,
            .port_number = port,
        };
    }

    pub fn bufferLen(): usize {
        * = _;
        return NETLINK_HEADER_LEN;
    }

    pub fn buffer_len(): usize {
        return _.bufferLen();
    }

    pub fn emit(buf: []u8): void! {
        if (buf.len < NETLINK_HEADER_LEN) return NetlinkDecodeErr.BufferTooSmall;
        let nb = NetlinkBufferMut.init(buf);
        nb.setLength(_.length);
        nb.setMessageType(_.message_type);
        nb.setFlags(_.flags);
        nb.setSequenceNumber(_.sequence_number);
        nb.setPortNumber(_.port_number);
    }

    pub static fn parse(nb: NetlinkBuffer): NetlinkHeader {
        return .{
            .length = nb.length(),
            .message_type = nb.messageType(),
            .flags = nb.flags(),
            .sequence_number = nb.sequenceNumber(),
            .port_number = nb.portNumber(),
        };
    }

    pub static fn parseBytes(bytes: []const u8): NetlinkHeader! {
        const nb = try NetlinkBuffer.initChecked(bytes);
        return parse(nb);
    }

    pub fn hasFlag(mask: u16): bool {
        return (_.flags & mask) == mask;
    }

    pub fn setFlag(*_, mask: u16) {
        _.flags = _.flags | mask;
    }

    pub fn clearFlag(*_, mask: u16) {
        _.flags = _.flags & (~mask);
    }

    pub fn eql(other: NetlinkHeader): bool {
        return _.length == other.length and
            _.message_type == other.message_type and
            _.flags == other.flags and
            _.sequence_number == other.sequence_number and
            _.port_number == other.port_number;
    }
}

/// Iterates over a stream of concatenated, 4-byte aligned Netlink packets in a receive buffer.
pub struct NetlinkPacketIterator {
    buffer: []const u8;
    offset: usize = 0;

    pub static fn init(buf: []const u8): NetlinkPacketIterator {
        return .{ .buffer = buf, .offset = 0 };
    }

    pub fn next(*_): (NetlinkBuffer?)! {
        if (_.offset >= _.buffer.len) return null;
        const slice = _.buffer[_.offset..];
        const nb = NetlinkBuffer.initChecked(slice) catch |e| {
            _.offset = _.buffer.len;
            return e;
        };
        const step = nlmsgAlign(nb.length());
        if (step == 0) {
            _.offset = _.buffer.len;
            return NetlinkDecodeErr.InvalidHeaderLength;
        }
        if (_.offset + step > _.buffer.len) {
            _.offset = _.buffer.len;
        } else {
            _.offset += step;
        }
        return nb;
    }

    pub fn remaining(): []const u8 {
        if (_.offset >= _.buffer.len) return &.{};
        return _.buffer[_.offset..];
    }
}
