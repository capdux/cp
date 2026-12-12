// Top-level Netlink message header (Nlmsghdr) and payload union (NlPayload)
// (mirrors neli/src/nl.rs).
const std = @import("std");
import { NLMSG_HDRLEN, NlmF, Nlmsg, nlmsgAlign } from "./consts_nl.cp";
import { Nlmsgerr } from "./err.cp";
import { Buffer, ByteReader, NeliErr, NlmFFlags } from "./types.cp";

/// Netlink payload variants matching `neli::nl::NlPayload`.
pub const NlPayload = union(enum) {
    noop: void,
    ack: Nlmsgerr,
    err: Nlmsgerr,
    dump_done: i32,
    overrun: Buffer,
    payload: Buffer,
    empty: void,

    pub fn deinit(*_) {
        switch (_.*) {
            .ack => |*m| m.deinit(),
            .err => |*m| m.deinit(),
            .overrun => |*b| b.deinit(),
            .payload => |*b| b.deinit(),
            else => {},
        }
    }

    pub fn isAck(): bool {
        return switch (_) {
            .ack => true,
            else => false,
        };
    }

    pub fn isError(): bool {
        return switch (_) {
            .err => true,
            else => false,
        };
    }

    pub fn isDone(): bool {
        return switch (_) {
            .dump_done => true,
            else => false,
        };
    }

    pub fn payloadSlice(): ([]const u8)? {
        return switch (_) {
            .payload => |b| b.asSlice(),
            else => null,
        };
    }
};

/// Standard 16-byte Netlink message header + typed `NlPayload` (mirrors `neli::nl::Nlmsghdr`).
pub struct Nlmsghdr {
    nl_len: u32 = 16;
    nl_type: u16 = 0;
    nl_flags: NlmFFlags = NlmFFlags.empty();
    nl_seq: u32 = 0;
    nl_pid: u32 = 0;
    nl_payload: NlPayload = .{ .empty = {} };

    pub static fn init(
        nl_type: u16,
        nl_flags: NlmFFlags,
        nl_seq: u32,
        nl_pid: u32,
        nl_payload: NlPayload,
    ): Nlmsghdr {
        let msg = Nlmsghdr{
            .nl_len = @intCast(NLMSG_HDRLEN),
            .nl_type = nl_type,
            .nl_flags = nl_flags,
            .nl_seq = nl_seq,
            .nl_pid = nl_pid,
            .nl_payload = nl_payload,
        };
        msg.recomputeLen();
        return msg;
    }

    pub fn deinit(*_) {
        _.nl_payload.deinit();
    }

    pub fn payloadLen(): usize {
        return switch (_.nl_payload) {
            .noop, .empty => 0,
            .dump_done => 4,
            .ack => |m| 4 + m.orig_header_bytes.len(),
            .err => |m| 4 + m.orig_header_bytes.len(),
            .overrun => |b| b.len(),
            .payload => |b| b.len(),
        };
    }

    pub fn recomputeLen(*_) {
        _.nl_len = @intCast(NLMSG_HDRLEN + _.payloadLen());
    }

    pub fn isMultipart(): bool {
        return _.nl_flags.contains(NlmF.MULTI);
    }

    /// Serialize this `Nlmsghdr` + payload (with 4-byte Netlink alignment) into `dst`.
    pub fn serialize(dst: *Buffer): void! {
        let body = Buffer.init(dst.allocator);
        defer body.deinit();

        switch (_.nl_payload) {
            .noop, .empty => {},
            .dump_done => |code| try body.appendI32Le(code),
            .ack => |m| try m.serialize(&body),
            .err => |m| try m.serialize(&body),
            .overrun => |b| try body.appendSlice(b.asSlice()),
            .payload => |b| try body.appendSlice(b.asSlice()),
        }

        const total_len: u32 = @intCast(NLMSG_HDRLEN + body.len());
        try dst.appendU32Le(total_len);
        try dst.appendU16Le(_.nl_type);
        try dst.appendU16Le(_.nl_flags.rawBits());
        try dst.appendU32Le(_.nl_seq);
        try dst.appendU32Le(_.nl_pid);
        try dst.appendSlice(body.asSlice());
        try dst.padToAlign();
    }

    /// Deserialize a single `Nlmsghdr` from `reader`, advancing past 4-byte alignment padding.
    pub static fn deserialize(allocator: std.mem.Allocator, reader: *ByteReader): Nlmsghdr! {
        if (reader.remaining() < NLMSG_HDRLEN) {
            return NeliErr.UnexpectedEof;
        }
        const nl_len = try reader.readU32Le();
        const nl_type = try reader.readU16Le();
        const nl_flags_raw = try reader.readU16Le();
        const nl_seq = try reader.readU32Le();
        const nl_pid = try reader.readU32Le();

        if (nl_len < NLMSG_HDRLEN) {
            return NeliErr.InvalidHeader;
        }
        const body_len: usize = @as(usize, nl_len) - NLMSG_HDRLEN;
        if (reader.remaining() < body_len) {
            return NeliErr.UnexpectedEof;
        }
        const body = try reader.readBytes(body_len);
        reader.skipAlignPadding(@as(usize, nl_len));

        const payload: NlPayload = switch (nl_type) {
            Nlmsg.NOOP => .{ .noop = {} },
            Nlmsg.DONE => blk: {
                let code: i32 = 0;
                if (body.len >= 4) {
                    code = std.mem.readInt(i32, body[0..4], .little);
                }
                break :blk .{ .dump_done = code };
            },
            Nlmsg.ERROR => blk: {
                const em = try Nlmsgerr.deserialize(allocator, body, nl_flags_raw);
                if (em.isAck()) {
                    break :blk .{ .ack = em };
                }
                break :blk .{ .err = em };
            },
            Nlmsg.OVERRUN => .{ .overrun = try Buffer.fromSlice(allocator, body) },
            else => if (body.len == 0)
                .{ .empty = {} }
            else
                .{ .payload = try Buffer.fromSlice(allocator, body) },
        };

        return .{
            .nl_len = nl_len,
            .nl_type = nl_type,
            .nl_flags = NlmFFlags.fromBits(nl_flags_raw),
            .nl_seq = nl_seq,
            .nl_pid = nl_pid,
            .nl_payload = payload,
        };
    }
}

/// Deserialize a multi-message Netlink datagram buffer into a list of `Nlmsghdr`.
pub fn parseAllMessages(allocator: std.mem.Allocator, datagram: []const u8): std.ArrayListUnmanaged(Nlmsghdr)! {
    let out: std.ArrayListUnmanaged(Nlmsghdr) = .{};
    errdefer {
        let i: usize = 0;
        while (i < out.items.len) {
            out.items[i].deinit();
            i += 1;
        }
        out.deinit(allocator);
    }

    let reader = ByteReader.init(datagram);
    while (reader.remaining() >= NLMSG_HDRLEN) {
        const msg = try Nlmsghdr.deserialize(allocator, &reader);
        try out.append(allocator, msg);
    }
    return out;
}
