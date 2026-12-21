// NLMSG_DONE DoneBuffer and DoneMessage codec.
// Mirrors crates.io/netlink-packet-core@0.9.0 src/done.rs.

const std = @import("std");
import {
    NetlinkDecodeErr,
    parseI32,
    emitI32,
} from "./parsers.cp";

pub const DONE_HEADER_LEN: usize = 4;

/// Zero-copy read-only view over an `NLMSG_DONE` payload buffer.
pub struct DoneBuffer {
    buffer: []const u8;

    pub static fn init(buf: []const u8): DoneBuffer {
        return .{ .buffer = buf };
    }

    pub static fn initChecked(buf: []const u8): DoneBuffer! {
        const pkt = init(buf);
        try pkt.checkBufferLength();
        return pkt;
    }

    pub static fn new_checked(buf: []const u8): DoneBuffer! {
        return initChecked(buf);
    }

    pub fn checkBufferLength(): void! {
        if (_.buffer.len < DONE_HEADER_LEN) {
            return NetlinkDecodeErr.InvalidBufferLength;
        }
    }

    pub fn intoInner(): []const u8 {
        return _.buffer;
    }

    pub fn code(): i32 {
        return parseI32(_.buffer[0..4]) catch 0;
    }

    pub fn extendedAck(): []const u8 {
        return _.buffer[DONE_HEADER_LEN..];
    }

    pub fn extended_ack(): []const u8 {
        return _.extendedAck();
    }
}

/// Zero-copy mutable view over an `NLMSG_DONE` payload buffer.
pub struct DoneBufferMut {
    buffer: []u8;

    pub static fn init(buf: []u8): DoneBufferMut {
        return .{ .buffer = buf };
    }

    pub static fn initChecked(buf: []u8): DoneBufferMut! {
        if (buf.len < DONE_HEADER_LEN) {
            return NetlinkDecodeErr.InvalidBufferLength;
        }
        return .{ .buffer = buf };
    }

    pub fn code(): i32 {
        return parseI32(_.buffer[0..4]) catch 0;
    }

    pub fn setCode(*_, value: i32) {
        emitI32(_.buffer[0..4], value) catch {};
    }

    pub fn set_code(*_, value: i32) {
        _.setCode(value);
    }

    pub fn extendedAckMut(*_): []u8 {
        return _.buffer[DONE_HEADER_LEN..];
    }

    pub fn extended_ack_mut(*_): []u8 {
        return _.extendedAckMut();
    }
}

/// Represents an `NLMSG_DONE` multipart-termination message with optional extended ACK attributes.
pub struct DoneMessage {
    code: i32 = 0;
    extended_ack: []u8 = &.{};
    owned: bool = false;

    pub static fn init(allocator: std.mem.Allocator, err_code: i32, ack_bytes: []const u8): DoneMessage! {
        const copy = try unsafe { allocator.dupe(u8, ack_bytes) };
        return .{ .code = err_code, .extended_ack = copy, .owned = true };
    }

    pub static fn default(): DoneMessage {
        return .{ .code = 0, .extended_ack = &.{}, .owned = false };
    }

    pub fn bufferLen(): usize {
        return DONE_HEADER_LEN + _.extended_ack.len;
    }

    pub fn buffer_len(): usize {
        return _.bufferLen();
    }

    pub fn emit(buf: []u8): void! {
        if (buf.len < _.bufferLen()) return NetlinkDecodeErr.BufferTooSmall;
        let db = DoneBufferMut.init(buf);
        db.setCode(_.code);
        if (_.extended_ack.len > 0) {
            @memcpy(db.extendedAckMut()[0.._.extended_ack.len], _.extended_ack);
        }
    }

    pub static fn parse(allocator: std.mem.Allocator, db: DoneBuffer): DoneMessage! {
        const ack = db.extendedAck();
        const copy = try unsafe { allocator.dupe(u8, ack) };
        return .{
            .code = db.code(),
            .extended_ack = copy,
            .owned = true,
        };
    }

    pub static fn parseBytes(allocator: std.mem.Allocator, bytes: []const u8): DoneMessage! {
        if (bytes.len == 0) {
            // Linux kernel allows zero-sized NLMSG_DONE payloads
            return init(allocator, 0, &.{});
        }
        const db = try DoneBuffer.initChecked(bytes);
        return parse(allocator, db);
    }

    pub fn eql(other: DoneMessage): bool {
        if (_.code != other.code) return false;
        return std.mem.eql(u8, _.extended_ack, other.extended_ack);
    }

    pub fn clone(allocator: std.mem.Allocator): DoneMessage! {
        const copy = try unsafe { allocator.dupe(u8, _.extended_ack) };
        return .{ .code = _.code, .extended_ack = copy, .owned = true };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.owned) {
            unsafe { allocator.free(_.extended_ack); }
            _.extended_ack = &.{};
            _.owned = false;
        }
    }
}
