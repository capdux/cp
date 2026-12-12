// Framed Netlink datagram transport (mirrors src/framed.rs).
const std = @import("std");
import {
    NLMSG_OVERRUN,
    NETLINK_HEADER_LEN,
    NetlinkHeader,
    NetlinkMessage,
    NetlinkPayload,
} from "netlink-packet-core";
import { SocketAddr, RecvResult, SendResult } from "./sys.cp";
import { ByteBuffer, CodecStats, NetlinkCodec } from "./codecs.cp";
import { ProtoError } from "./errors.cp";

/// Theoretical max netlink datagram size (64 KB reader, 8 KB writer).
pub const INITIAL_READER_CAPACITY: usize = 64 * 1024;
pub const INITIAL_WRITER_CAPACITY: usize = 8 * 1024;

/// A received frame pairing a decoded NetlinkMessage with its source SocketAddr.
pub fn FramedItem(comptime I: type): type {
    return struct {
        message: NetlinkMessage(I),
        addr: SocketAddr,
    };
}

/// Result of polling a NetlinkFramed stream for the next decoded message.
pub fn PollFrameResult(comptime I: type): type {
    return union(enum) {
        ready: FramedItem(I),
        pending: void,
        closed: void,
    };
}

/// Result of flushing outgoing frames on a NetlinkFramed sink.
pub const PollFlushResult = union(enum) {
    ready: void,
    pending: void,
    closed: void,
    err: i32,
};

/// Framed Netlink transport wrapping a socket `S` and message type `I`.
pub fn NetlinkFramed(comptime I: type, comptime S: type): type {
    return struct {
        const Self = @This();
        pub const Msg = NetlinkMessage(I);
        pub const Codec = NetlinkCodec(I);
        pub const Item = FramedItem(I);
        pub const PollNext = PollFrameResult(I);

        allocator: std.mem.Allocator,
        socket: S,
        reader: ByteBuffer,
        writer: ByteBuffer,
        in_addr: SocketAddr,
        out_addr: SocketAddr,
        flushed: bool,
        stats: CodecStats,

        pub static fn init(allocator: std.mem.Allocator, socket: S): Self! {
            let reader = try ByteBuffer.initCapacity(allocator, INITIAL_READER_CAPACITY);
            errdefer reader.deinit();
            let writer = try ByteBuffer.initCapacity(allocator, INITIAL_WRITER_CAPACITY);
            errdefer writer.deinit();
            return .{
                .allocator = allocator,
                .socket = socket,
                .reader = reader,
                .writer = writer,
                .in_addr = SocketAddr.init(0, 0),
                .out_addr = SocketAddr.init(0, 0),
                .flushed = true,
                .stats = .{},
            };
        }

        pub fn deinit(*_) {
            _.reader.deinit();
            _.writer.deinit();
            if (@hasDecl(S, "deinit")) {
                _.socket.deinit();
            }
        }

        pub fn getRef(): *const S {
            return &_.socket;
        }

        pub fn getMut(*_): *S {
            return &_.socket;
        }

        pub fn isFlushed(): bool {
            return _.flushed;
        }

        pub fn bufferedWriteLen(): usize {
            return _.writer.len();
        }

        pub fn bufferedReadLen(): usize {
            return _.reader.len();
        }

        pub fn codecStats(): CodecStats {
            return _.stats;
        }

        /// Poll for the next decoded NetlinkMessage from the underlying socket.
        /// Synthesizes an `NLMSG_OVERRUN` message on ENOBUFS, matching upstream `framed.rs`.
        pub fn pollNext(*_): PollNext {
            while (true) {
                const decoded = Codec.decode(_.allocator, &_.reader, &_.stats) catch {
                    return .{ .closed = {} };
                };
                if (msg := decoded) {
                    return .{ .ready = .{ .message = msg, .addr = _.in_addr } };
                }

                _.reader.clear();
                _.reader.reserve(INITIAL_READER_CAPACITY) catch {
                    return .{ .closed = {} };
                };

                switch (_.socket.pollRecvFrom(&_.reader.storage, _.allocator)) {
                    .ready => |addr| {
                        _.in_addr = addr;
                    },
                    .pending => return .{ .pending = {} },
                    .overrun => {
                        let hdr = NetlinkHeader.default();
                        hdr.length = @intCast(NETLINK_HEADER_LEN);
                        hdr.message_type = NLMSG_OVERRUN;
                        const empty = _.allocator.alloc(u8, 0) catch {
                            return .{ .closed = {} };
                        };
                        const msg = Msg.init(hdr, .{ .overrun = empty });
                        return .{ .ready = .{ .message = msg, .addr = SocketAddr.kernelUnicast() } };
                    },
                    .closed => return .{ .closed = {} },
                    .err => return .{ .closed = {} },
                }
            }
        }

        /// Check if the sink is ready to accept another outgoing frame; flushes first if needed.
        pub fn pollReady(*_): PollFlushResult {
            if (!_.flushed) {
                return _.pollFlush();
            }
            return .{ .ready = {} };
        }

        /// Encode a message into the outgoing datagram buffer targeting `addr`.
        pub fn startSend(*_, msg: *const Msg, addr: SocketAddr): void! {
            try Codec.encode(msg, &_.writer, &_.stats);
            _.out_addr = addr;
            _.flushed = false;
        }

        /// Flush the encoded outgoing datagram buffer to the underlying socket.
        pub fn pollFlush(*_): PollFlushResult {
            if (_.flushed) {
                return .{ .ready = {} };
            }
            const data = _.writer.asSlice();
            switch (_.socket.pollSendTo(data, _.out_addr)) {
                .ready => |n| {
                    const wrote_all = n == data.len;
                    _.writer.clear();
                    _.flushed = true;
                    if (!wrote_all) {
                        return .{ .err = 5 }; // EIO
                    }
                    return .{ .ready = {} };
                },
                .pending => return .{ .pending = {} },
                .closed => {
                    _.writer.clear();
                    _.flushed = true;
                    return .{ .closed = {} };
                },
                .err => |code| {
                    _.writer.clear();
                    _.flushed = true;
                    return .{ .err = code };
                },
            }
        }

        /// Flush any pending datagrams and mark the sink closed.
        pub fn pollClose(*_): PollFlushResult {
            return _.pollFlush();
        }
    };
}
