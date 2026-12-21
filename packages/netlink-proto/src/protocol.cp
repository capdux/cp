// Netlink request/response state machine (mirrors src/protocol/request.rs & src/protocol/protocol.rs).
const std = @import("std");
import {
    NLM_F_ACK,
    NLM_F_ECHO,
    NLM_F_MULTIPART,
    NLM_F_REQUEST,
    NetlinkMessage,
} from "netlink-packet-core";
import { SocketAddr } from "./sys.cp";

/// Composite key identifying an in-flight Netlink request by (sequence_number, port).
pub struct RequestId {
    sequence_number: u32 = 0;
    port: u32 = 0;

    pub static fn init(sequence_number: u32, port: u32): RequestId {
        return .{
            .sequence_number = sequence_number,
            .port = port,
        };
    }

    pub fn eql(other: RequestId): bool {
        return _.sequence_number == other.sequence_number && _.port == other.port;
    }
}

/// Strategy for determining whether a response is expected for each message in a batch.
pub const ExpectResponse = union(enum) {
    /// Derive expectation from NLM_F_REQUEST | NLM_F_ACK | NLM_F_ECHO flags.
    from_flags: void,
    /// Explicitly specify expectation per message in the batch.
    explicit: []bool,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        switch (_.*) {
            .explicit => |slice| unsafe { allocator.free(slice) },
            .from_flags => {},
        }
    }
};

/// A batched request submitted to the Netlink protocol state machine.
pub fn Request(comptime I: type, comptime M: type): type {
    return struct {
        const Self = @This();
        pub const Msg = NetlinkMessage(I);

        metadata: M,
        messages: []Msg,
        destination: SocketAddr,
        expect_response: ExpectResponse,

        pub fn deinit(*_, allocator: std.mem.Allocator) {
            let i: usize = 0;
            while (i < _.messages.len) {
                _.messages[i].deinit(allocator);
                i += 1;
            }
            unsafe { allocator.free(_.messages); }
            _.expect_response.deinit(allocator);
        }
    };
}

/// A matched response delivered by the protocol state machine.
pub fn Response(comptime I: type, comptime M: type): type {
    return struct {
        done: bool,
        message: NetlinkMessage(I),
        metadata: M,
    };
}

/// Unsolicited message received from a remote peer or kernel multicast group.
pub fn IncomingRequest(comptime I: type): type {
    return struct {
        message: NetlinkMessage(I),
        source: SocketAddr,
    };
}

/// Outgoing message batch waiting to be serialized and flushed to the socket.
pub fn OutgoingBatch(comptime I: type): type {
    return struct {
        messages: []NetlinkMessage(I),
        destination: SocketAddr,
    };
}

/// Pending request entry tracked in the protocol map.
fn PendingRequest(comptime M: type): type {
    return struct {
        expecting_ack: bool,
        metadata: M,
    };
}

/// Core Netlink protocol state machine matching upstream `netlink_proto::Protocol<T, M>`.
pub fn Protocol(comptime I: type, comptime M: type): type {
    return struct {
        const Self = @This();
        pub const Msg = NetlinkMessage(I);
        pub const Req = Request(I, M);
        pub const Resp = Response(I, M);
        pub const Incoming = IncomingRequest(I);
        pub const Outgoing = OutgoingBatch(I);
        const Pending = PendingRequest(M);

        allocator: std.mem.Allocator,
        sequence_id: u32,
        pending_requests: std.AutoHashMapUnmanaged(RequestId, Pending),
        incoming_responses: std.ArrayListUnmanaged(Resp),
        incoming_responses_head: usize,
        incoming_requests: std.ArrayListUnmanaged(Incoming),
        incoming_requests_head: usize,
        outgoing_messages: std.ArrayListUnmanaged(Outgoing),
        outgoing_messages_head: usize,

        pub static fn init(allocator: std.mem.Allocator): Self {
            return .{
                .allocator = allocator,
                .sequence_id = 0,
                .pending_requests = .empty,
                .incoming_responses = .empty,
                .incoming_responses_head = 0,
                .incoming_requests = .empty,
                .incoming_requests_head = 0,
                .outgoing_messages = .empty,
                .outgoing_messages_head = 0,
            };
        }

        pub fn deinit(*_) {
            _.pending_requests.deinit(_.allocator);

            let i: usize = _.incoming_responses_head;
            while (i < _.incoming_responses.items.len) {
                _.incoming_responses.items[i].message.deinit(_.allocator);
                i += 1;
            }
            _.incoming_responses.deinit(_.allocator);

            let j: usize = _.incoming_requests_head;
            while (j < _.incoming_requests.items.len) {
                _.incoming_requests.items[j].message.deinit(_.allocator);
                j += 1;
            }
            _.incoming_requests.deinit(_.allocator);

            let k: usize = _.outgoing_messages_head;
            while (k < _.outgoing_messages.items.len) {
                let m_idx: usize = 0;
                while (m_idx < _.outgoing_messages.items[k].messages.len) {
                    _.outgoing_messages.items[k].messages[m_idx].deinit(_.allocator);
                    m_idx += 1;
                }
                unsafe { _.allocator.free(_.outgoing_messages.items[k].messages); }
                k += 1;
            }
            _.outgoing_messages.deinit(_.allocator);
        }

        pub fn pendingCount(): usize {
            return _.pending_requests.count();
        }

        pub fn containsPending(seq: u32, port: u32): bool {
            return _.pending_requests.contains(RequestId.init(seq, port));
        }

        pub fn currentSequenceId(): u32 {
            return _.sequence_id;
        }

        pub fn incomingResponseCount(): usize {
            return _.incoming_responses.items.len - _.incoming_responses_head;
        }

        pub fn incomingRequestCount(): usize {
            return _.incoming_requests.items.len - _.incoming_requests_head;
        }

        pub fn outgoingCount(): usize {
            return _.outgoing_messages.items.len - _.outgoing_messages_head;
        }

        pub fn popIncomingResponse(*_): Resp? {
            if (_.incoming_responses_head >= _.incoming_responses.items.len) {
                return null;
            }
            const item = _.incoming_responses.items[_.incoming_responses_head];
            _.incoming_responses_head += 1;
            if (_.incoming_responses_head == _.incoming_responses.items.len) {
                _.incoming_responses.clearRetainingCapacity();
                _.incoming_responses_head = 0;
            }
            return item;
        }

        pub fn popIncomingRequest(*_): Incoming? {
            if (_.incoming_requests_head >= _.incoming_requests.items.len) {
                return null;
            }
            const item = _.incoming_requests.items[_.incoming_requests_head];
            _.incoming_requests_head += 1;
            if (_.incoming_requests_head == _.incoming_requests.items.len) {
                _.incoming_requests.clearRetainingCapacity();
                _.incoming_requests_head = 0;
            }
            return item;
        }

        pub fn popOutgoing(*_): Outgoing? {
            if (_.outgoing_messages_head >= _.outgoing_messages.items.len) {
                return null;
            }
            const item = _.outgoing_messages.items[_.outgoing_messages_head];
            _.outgoing_messages_head += 1;
            if (_.outgoing_messages_head == _.outgoing_messages.items.len) {
                _.outgoing_messages.clearRetainingCapacity();
                _.outgoing_messages_head = 0;
            }
            return item;
        }

        /// Route an incoming message to either a pending request or the unsolicited queue.
        pub fn handleMessage(*_, message: Msg, source: SocketAddr): void! {
            const req_id = RequestId.init(message.header.sequence_number, source.portNumber());
            if (pending := _.pending_requests.get(req_id)) {
                // A request is complete on Ack, Error, Done, Overrun, Noop, or a non-multipart
                // InnerMessage when we were not expecting an explicit ACK.
                const done: bool = switch (message.payload) {
                    .inner => blk: {
                        if ((message.header.flags & NLM_F_MULTIPART) == NLM_F_MULTIPART) {
                            break :blk false;
                        }
                        break :blk !pending.expecting_ack;
                    },
                    else => true,
                };

                const meta = pending.metadata;
                if (done) {
                    * = _.pending_requests.remove(req_id);
                }

                try _.incoming_responses.append(_.allocator, .{
                    .done = done,
                    .message = message,
                    .metadata = meta,
                });
            } else {
                try _.incoming_requests.append(_.allocator, .{
                    .message = message,
                    .source = source,
                });
            }
        }

        /// Register an outgoing request batch, assign sequence IDs, and track pending responses.
        pub fn request(*_, req_in: Req): void! {
            let req = req_in;
            defer req.expect_response.deinit(_.allocator);

            let idx: usize = 0;
            while (idx < req.messages.len) {
                _.setSequenceId(&req.messages[idx]);
                const req_id = RequestId.init(_.sequence_id, req.destination.portNumber());
                const flags = req.messages[idx].header.flags;

                const expects_response: bool = switch (req.expect_response) {
                    .from_flags => (flags & (NLM_F_REQUEST | NLM_F_ACK | NLM_F_ECHO)) != 0,
                    .explicit => |slice| if (idx < slice.len) slice[idx] else false,
                };

                if (expects_response) {
                    const expecting_ack = (flags & NLM_F_ACK) == NLM_F_ACK;
                    try _.pending_requests.put(_.allocator, req_id, .{
                        .expecting_ack = expecting_ack,
                        .metadata = req.metadata,
                    });
                }
                idx += 1;
            }

            try _.outgoing_messages.append(_.allocator, .{
                .messages = req.messages,
                .destination = req.destination,
            });
        }

        fn setSequenceId(*_, message: *Msg) {
            _.sequence_id +%= 1;
            message.header.sequence_number = _.sequence_id;
        }
    };
}
