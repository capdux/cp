// Connection handle, reply expectations, and unbounded in-memory channels (mirrors src/handle.rs).
const std = @import("std");
import { NetlinkMessage } from "netlink-packet-core";
import { SocketAddr } from "./sys.cp";
import { ExpectResponse, Request } from "./protocol.cp";
import { ProtoError } from "./errors.cp";

/// Describe whether a response for a message sent via `requestBatchWithExpectation`
/// should be delivered through the returned response stream.
pub const ReplyExpectation = enum(u8) {
    /// Wait for the response of the message.
    expected,
    /// Do not wait for a response; any reply is forwarded to the unsolicited stream.
    not_expected,

    pub fn isExpected(): bool {
        return _ == .expected;
    }
};

/// Pair of a message and its explicit reply expectation.
pub fn ExpectedMessage(comptime I: type): type {
    return struct {
        message: NetlinkMessage(I),
        expectation: ReplyExpectation,
    };
}

/// Unbounded FIFO channel for passing Netlink messages or requests between Handle and Connection.
pub fn UnboundedChannel(comptime T: type): type {
    return struct {
        const Self = @This();

        allocator: std.mem.Allocator,
        queue: std.ArrayListUnmanaged(T),
        head: usize,
        closed: bool,
        ref_count: usize,

        pub static fn create(allocator: std.mem.Allocator): (*Self)! {
            let ch = try unsafe { allocator.create(Self) };
            ch.* = .{
                .allocator = allocator,
                .queue = .empty,
                .head = 0,
                .closed = false,
                .ref_count = 1,
            };
            return ch;
        }

        pub fn retain(*_) {
            _.ref_count += 1;
        }

        pub fn close(*_) {
            _.closed = true;
        }

        pub fn isClosed(): bool {
            return _.closed;
        }

        pub fn len(): usize {
            return _.queue.items.len - _.head;
        }

        pub fn isEmpty(): bool {
            return _.len() == 0;
        }

        pub fn send(*_, item: T): void! {
            if (_.closed) {
                return ProtoError.ConnectionClosed;
            }
            try _.queue.append(_.allocator, item);
        }

        pub fn tryRecv(*_): T? {
            if (_.head >= _.queue.items.len) {
                return null;
            }
            const item = _.queue.items[_.head];
            _.head += 1;
            if (_.head == _.queue.items.len) {
                _.queue.clearRetainingCapacity();
                _.head = 0;
            }
            return item;
        }

        pub fn destroyRaw(*_) {
            _.queue.deinit(_.allocator);
            unsafe { _.allocator.destroy(_); }
        }
    };
}

/// Stream of responses returned by `ConnectionHandle.request*`.
pub fn ResponseStream(comptime I: type): type {
    return struct {
        const Self = @This();
        pub const Msg = NetlinkMessage(I);
        pub const Chan = UnboundedChannel(Msg);

        channel: *Chan,

        pub static fn init(channel: *Chan): Self {
            return .{ .channel = channel };
        }

        pub fn next(*_): Msg? {
            return _.channel.tryRecv();
        }

        pub fn isClosed(): bool {
            return _.channel.isClosed();
        }

        pub fn pendingLen(): usize {
            return _.channel.len();
        }

        pub fn deinit(*_, allocator: std.mem.Allocator) {
            while (item := _.channel.tryRecv()) {
                let m = item;
                m.deinit(allocator);
            }
            _.channel.destroyRaw();
        }
    };
}

fn Ptr(comptime T: type): type { return *T; }

/// A handle to submit requests to a `Connection`.
pub fn ConnectionHandle(comptime I: type): type {
    return struct {
        const Self = @This();
        pub const Msg = NetlinkMessage(I);
        pub const RespChan = UnboundedChannel(Msg);
        pub const RespStream = ResponseStream(I);
        pub const Req = Request(I, Ptr(RespChan));
        pub const ReqChan = UnboundedChannel(Req);
        pub const ExpMsg = ExpectedMessage(I);

        allocator: std.mem.Allocator,
        requests_tx: *ReqChan,

        pub static fn init(allocator: std.mem.Allocator, requests_tx: *ReqChan): Self {
            return .{
                .allocator = allocator,
                .requests_tx = requests_tx,
            };
        }

        pub fn isClosed(): bool {
            return _.requests_tx.isClosed();
        }

        /// Send a single Netlink request and return its response stream.
        pub fn request(*_, message: Msg, destination: SocketAddr): RespStream! {
            const slice: [1]Msg = [message];
            return _.requestBatch(&slice, destination);
        }

        /// Send a batch of Netlink messages as a single request; response expectation is derived from flags.
        pub fn requestBatch(*_, messages: []const Msg, destination: SocketAddr): RespStream! {
            if (_.requests_tx.isClosed()) {
                return ProtoError.ConnectionClosed;
            }
            const resp_ch = try RespChan.create(_.allocator);
            errdefer resp_ch.destroyRaw();

            const owned = try unsafe { _.allocator.dupe(Msg, messages) };
            errdefer { unsafe { _.allocator.free(owned); } }

            const req = Req{
                .metadata = resp_ch,
                .messages = owned,
                .destination = destination,
                .expect_response = .from_flags,
            };
            try _.requests_tx.send(req);
            return RespStream.init(resp_ch);
        }

        /// Send a batch of messages with explicit per-message reply expectations.
        pub fn requestBatchWithExpectation(*_, items: []const ExpMsg, destination: SocketAddr): RespStream! {
            if (_.requests_tx.isClosed()) {
                return ProtoError.ConnectionClosed;
            }
            const resp_ch = try RespChan.create(_.allocator);
            errdefer resp_ch.destroyRaw();

            let msgs = try unsafe { _.allocator.alloc(Msg, items.len) };
            errdefer { unsafe { _.allocator.free(msgs); } }
            let flags = try unsafe { _.allocator.alloc(bool, items.len) };
            errdefer { unsafe { _.allocator.free(flags); } }

            let i: usize = 0;
            while (i < items.len) {
                msgs[i] = items[i].message;
                flags[i] = items[i].expectation.isExpected();
                i += 1;
            }

            const req = Req{
                .metadata = resp_ch,
                .messages = msgs,
                .destination = destination,
                .expect_response = .{ .explicit = flags },
            };
            try _.requests_tx.send(req);
            return RespStream.init(resp_ch);
        }

        /// Send a fire-and-forget message without tracking a pending request.
        pub fn notify(*_, message: Msg, destination: SocketAddr): void! {
            if (_.requests_tx.isClosed()) {
                return ProtoError.ConnectionClosed;
            }
            let resp_ch = try RespChan.create(_.allocator);
            resp_ch.close();

            let msgs = try unsafe { _.allocator.alloc(Msg, 1) };
            errdefer { unsafe { _.allocator.free(msgs); } }
            msgs[0] = message;

            let flags = try unsafe { _.allocator.alloc(bool, 1) };
            errdefer { unsafe { _.allocator.free(flags); } }
            flags[0] = false;

            const req = Req{
                .metadata = resp_ch,
                .messages = msgs,
                .destination = destination,
                .expect_response = .{ .explicit = flags },
            };
            try _.requests_tx.send(req);
        }
    };
}
