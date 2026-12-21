// NetlinkPayload, NetlinkMessage, and RawInnerMessage codec.
// Mirrors crates.io/netlink-packet-core@0.9.0 src/payload.rs & src/message.rs.

const std = @import("std");
import {
    NLMSG_NOOP,
    NLMSG_ERROR,
    NLMSG_DONE,
    NLMSG_OVERRUN,
    NETLINK_HEADER_LEN,
} from "./constants.cp";
import { NetlinkDecodeErr } from "./parsers.cp";
import { ErrorBuffer, ErrorMessage } from "./decode_error.cp";
import { DoneBuffer, DoneMessage } from "./done.cp";
import { NetlinkBuffer, NetlinkHeader } from "./buffer.cp";

/// Concrete raw protocol payload implementing the Netlink inner-message contract
/// (`messageType`, `bufferLen`, `serialize`, `deserialize`, `deinit`).
pub struct RawInnerMessage {
    msg_type: u16;
    data: []u8;
    owned: bool = true;

    pub static fn init(allocator: std.mem.Allocator, msg_type: u16, bytes: []const u8): RawInnerMessage! {
        const copy = try unsafe { allocator.dupe(u8, bytes) };
        return .{ .msg_type = msg_type, .data = copy, .owned = true };
    }

    pub fn messageType(): u16 {
        return _.msg_type;
    }

    pub fn bufferLen(): usize {
        return _.data.len;
    }

    pub fn serialize(buf: []u8): void! {
        if (buf.len < _.data.len) return NetlinkDecodeErr.BufferTooSmall;
        if (_.data.len > 0) {
            @memcpy(buf[0.._.data.len], _.data);
        }
    }

    pub static fn deserialize(allocator: std.mem.Allocator, header: NetlinkHeader, payload: []const u8): RawInnerMessage! {
        return init(allocator, header.message_type, payload);
    }

    pub fn eql(other: RawInnerMessage): bool {
        if (_.msg_type != other.msg_type) return false;
        return std.mem.eql(u8, _.data, other.data);
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.owned) {
            unsafe { allocator.free(_.data); }
            _.data = &.{};
            _.owned = false;
        }
    }
}

/// Tagged union representing any Netlink packet payload (`Done`, `Error`, `Noop`, `Overrun`, `InnerMessage`).
pub fn NetlinkPayload(comptime I: type): type {
    return union(enum) {
        const Self = @This();

        done: DoneMessage,
        err: ErrorMessage,
        noop: void,
        overrun: []u8,
        inner: I,

        pub fn messageType(): u16 {
            switch (_) {
                .done => return NLMSG_DONE,
                .err => return NLMSG_ERROR,
                .noop => return NLMSG_NOOP,
                .overrun => return NLMSG_OVERRUN,
                .inner => |m| return m.messageType(),
            }
        }

        pub fn message_type(): u16 {
            return _.messageType();
        }

        pub fn bufferLen(): usize {
            switch (_) {
                .noop => return 0,
                .done => |m| return m.bufferLen(),
                .err => |m| return m.bufferLen(),
                .overrun => |bytes| return bytes.len,
                .inner => |m| return m.bufferLen(),
            }
        }

        pub fn deinit(*_, allocator: std.mem.Allocator) {
            switch (_) {
                .noop => {},
                .done => |*m| m.deinit(allocator),
                .err => |*m| m.deinit(allocator),
                .overrun => |bytes| unsafe { allocator.free(bytes) },
                .inner => |*m| {
                    if (@hasDecl(I, "deinit")) {
                        m.deinit(allocator);
                    }
                },
            }
        }
    };
}

/// High-level Netlink message combining a `NetlinkHeader` with a `NetlinkPayload(I)`.
pub fn NetlinkMessage(comptime I: type): type {
    return struct {
        const Self = @This();
        pub const Payload = NetlinkPayload(I);

        header: NetlinkHeader,
        payload: Payload,

        pub static fn init(hdr: NetlinkHeader, pay: Payload): Self {
            return .{ .header = hdr, .payload = pay };
        }

        pub static fn fromPayload(pay: Payload): Self {
            let msg = Self {
                .header = NetlinkHeader.default(),
                .payload = pay,
            };
            msg.finalize();
            return msg;
        }

        pub fn bufferLen(): usize {
            return _.header.bufferLen() + _.payload.bufferLen();
        }

        pub fn buffer_len(): usize {
            return _.bufferLen();
        }

        /// Synchronizes `header.length` and `header.message_type` with the current payload.
        pub fn finalize(*_) {
            _.header.length = @intCast(_.bufferLen());
            _.header.message_type = _.payload.messageType();
        }

        /// Serializes header + payload into `buf`. Call `finalize()` first if header fields are unset.
        pub fn emit(buf: []u8): void! {
            const total = _.bufferLen();
            if (buf.len < total) return NetlinkDecodeErr.BufferTooSmall;
            try _.header.emit(buf[0..NETLINK_HEADER_LEN]);
            const payload_buf = buf[NETLINK_HEADER_LEN..total];
            switch (_.payload) {
                .noop => {},
                .done => |m| try m.emit(payload_buf),
                .err => |m| try m.emit(payload_buf),
                .overrun => |bytes| {
                    if (bytes.len > 0) @memcpy(payload_buf[0..bytes.len], bytes);
                },
                .inner => |m| try m.serialize(payload_buf),
            }
        }

        pub fn serialize(buf: []u8): void! {
            return _.emit(buf);
        }

        /// Allocates and returns a newly encoded Netlink packet byte slice.
        pub fn toBytes(allocator: std.mem.Allocator): ([]u8)! {
            const total = _.bufferLen();
            const out = try unsafe { allocator.alloc(u8, total) };
            errdefer { unsafe { allocator.free(out); } }
            try _.emit(out);
            return out;
        }

        /// Parses a validated `NetlinkBuffer` into a `NetlinkMessage(I)`.
        pub static fn parse(allocator: std.mem.Allocator, nb: NetlinkBuffer): Self! {
            const hdr = NetlinkHeader.parse(nb);
            const bytes = nb.payload();
            const pay: Payload = switch (hdr.message_type) {
                NLMSG_ERROR => .{ .err = try ErrorMessage.parseBytes(allocator, bytes) },
                NLMSG_NOOP => .noop,
                NLMSG_DONE => .{ .done = try DoneMessage.parseBytes(allocator, bytes) },
                NLMSG_OVERRUN => .{ .overrun = try unsafe { allocator.dupe(u8, bytes) } },
                else => .{ .inner = try I.deserialize(allocator, hdr, bytes) },
            };
            return .{ .header = hdr, .payload = pay };
        }

        /// Deserializes a raw byte slice into a `NetlinkMessage(I)`.
        pub static fn deserialize(allocator: std.mem.Allocator, buf: []const u8): Self! {
            const nb = try NetlinkBuffer.initChecked(buf);
            return parse(allocator, nb);
        }

        pub fn deinit(*_, allocator: std.mem.Allocator) {
            _.payload.deinit(allocator);
        }
    };
}
