// Netlink Connection driver (mirrors src/connection.rs).
const std = @import("std");
import { NetlinkMessage } from "netlink-packet-core";
import { SocketAddr } from "./sys.cp";
import { NetlinkFramed } from "./framed.cp";
import { Protocol, Request } from "./protocol.cp";
import { UnboundedChannel } from "./handle.cp";

/// Unsolicited Netlink message paired with its source SocketAddr.
pub fn UnsolicitedItem(comptime I: type): type {
    return struct {
        message: NetlinkMessage(I),
        addr: SocketAddr,
    };
}

/// Polling state returned by `Connection.poll()`.
pub const PollState = enum(u8) {
    pending,
    ready_shutdown,
};

fn Ptr(comptime T: type): type { return *T; }

/// Connection to a Netlink socket coordinating requests, framing, and unsolicited events.
pub fn Connection(comptime I: type, comptime S: type): type {
    return struct {
        const Self = @This();
        pub const Msg = NetlinkMessage(I);
        pub const RespChan = UnboundedChannel(Msg);
        pub const Req = Request(I, Ptr(RespChan));
        pub const ReqChan = UnboundedChannel(Req);
        pub const Unsolicited = UnsolicitedItem(I);
        pub const UnsolicitedChan = UnboundedChannel(Unsolicited);
        pub const Framed = NetlinkFramed(I, S);
        pub const Proto = Protocol(I, Ptr(RespChan));

        allocator: std.mem.Allocator,
        socket: Framed,
        protocol: Proto,
        requests_rx: (*ReqChan)?,
        unsolicited_messages_tx: (*UnsolicitedChan)?,
        socket_closed: bool,
        forward_noop: bool,
        forward_done: bool,
        forward_ack: bool,
        dropped_unsolicited: u64,
        forwarded_responses: u64,

        pub static fn fromSocket(
            allocator: std.mem.Allocator,
            requests_rx: *ReqChan,
            unsolicited_messages_tx: *UnsolicitedChan,
            socket: S,
        ): Self! {
            const framed = try Framed.init(allocator, socket);
            return .{
                .allocator = allocator,
                .socket = framed,
                .protocol = Proto.init(allocator),
                .requests_rx = requests_rx,
                .unsolicited_messages_tx = unsolicited_messages_tx,
                .socket_closed = false,
                .forward_noop = false,
                .forward_done = false,
                .forward_ack = false,
                .dropped_unsolicited = 0,
                .forwarded_responses = 0,
            };
        }

        pub fn deinit(*_) {
            if (rx := _.requests_rx) {
                while (item := rx.tryRecv()) {
                    let r = item;
                    r.deinit(_.allocator);
                }
                rx.destroyRaw();
                _.requests_rx = null;
            }
            if (tx := _.unsolicited_messages_tx) {
                while (item := tx.tryRecv()) {
                    let m = item.message;
                    m.deinit(_.allocator);
                }
                tx.destroyRaw();
                _.unsolicited_messages_tx = null;
            }
            _.protocol.deinit();
            _.socket.deinit();
        }

        /// Whether `NetlinkPayload.noop` should be forwarded to response handlers.
        pub fn setForwardNoop(*_, value: bool) {
            _.forward_noop = value;
        }

        /// Whether `NetlinkPayload.done` should be forwarded to response handlers.
        pub fn setForwardDone(*_, value: bool) {
            _.forward_done = value;
        }

        /// Whether `NetlinkPayload.err` with code == null (ACK) should be forwarded to response handlers.
        pub fn setForwardAck(*_, value: bool) {
            _.forward_ack = value;
        }

        pub fn socketMut(*_): *S {
            return _.socket.getMut();
        }

        pub fn socketRef(): *const S {
            return _.socket.getRef();
        }

        pub fn protocolRef(): *const Proto {
            return &_.protocol;
        }

        pub fn isSocketClosed(): bool {
            return _.socket_closed;
        }

        pub fn unsolicitedChannel(): (*UnsolicitedChan)? {
            return _.unsolicited_messages_tx;
        }

        /// Drain one outgoing batch into the framed sink and flush it to the socket.
        pub fn pollSendMessages(*_) {
            if (_.protocol.outgoingCount() > 0) {
                switch (_.socket.pollReady()) {
                    .ready => {},
                    .pending => { return; },
                    .closed => {
                        _.socket_closed = true;
                        return;
                    },
                    .err => {
                        _.socket_closed = true;
                        return;
                    },
                }

                if (batch := _.protocol.popOutgoing()) {
                    defer { unsafe { _.allocator.free(batch.messages); } }
                    let i: usize = 0;
                    while (i < batch.messages.len) {
                        let msg = batch.messages[i];
                        msg.finalize();
                        _.socket.startSend(&msg, batch.destination) catch {
                            msg.deinit(_.allocator);
                            let rem: usize = i + 1;
                            while (rem < batch.messages.len) {
                                let rm = batch.messages[rem];
                                rm.deinit(_.allocator);
                                rem += 1;
                            }
                            _.socket_closed = true;
                            return;
                        };
                        msg.deinit(_.allocator);
                        i += 1;
                    }
                }
            }
            _.pollFlush();
        }

        pub fn pollFlush(*_) {
            switch (_.socket.pollFlush()) {
                .ready => {},
                .pending => {},
                .closed => _.socket_closed = true,
                .err => _.socket_closed = true,
            }
        }

        /// Read all currently available datagrams from the socket into the protocol state machine.
        pub fn pollReadMessages(*_) {
            while (true) {
                switch (_.socket.pollNext()) {
                    .ready => |item| {
                        _.protocol.handleMessage(item.message, item.addr) catch {
                            let m = item.message;
                            m.deinit(_.allocator);
                            _.socket_closed = true;
                            return;
                        };
                    },
                    .closed => {
                        _.socket_closed = true;
                        return;
                    },
                    .pending => { return; },
                }
            }
        }

        /// Drain all pending requests submitted via `ConnectionHandle`.
        pub fn pollRequests(*_) {
            if (rx := _.requests_rx) {
                while (req := rx.tryRecv()) {
                    _.protocol.request(req) catch {
                        let r = req;
                        r.deinit(_.allocator);
                    };
                }
                if (rx.isClosed()) {
                    rx.destroyRaw();
                    _.requests_rx = null;
                }
            }
        }

        /// Forward unsolicited incoming messages to the unsolicited channel (or drop if closed).
        pub fn forwardUnsolicitedMessages(*_) {
            while (item := _.protocol.popIncomingRequest()) {
                if (tx := _.unsolicited_messages_tx) {
                    if (!tx.isClosed()) {
                        tx.send(.{
                            .message = item.message,
                            .addr = item.source,
                        }) catch {
                            let m = item.message;
                            m.deinit(_.allocator);
                            _.dropped_unsolicited += 1;
                        };
                        continue;
                    }
                }
                let m = item.message;
                m.deinit(_.allocator);
                _.dropped_unsolicited += 1;
            }
        }

        /// Forward matched responses to their originating request streams, honoring forward_* flags.
        pub fn forwardResponses(*_) {
            while (resp := _.protocol.popIncomingResponse()) {
                let msg = resp.message;
                const tx = resp.metadata;

                const should_forward: bool = switch (msg.payload) {
                    .noop => _.forward_noop,
                    .done => _.forward_done,
                    .err => |err_msg| if (err_msg.code == null) _.forward_ack else true,
                    .overrun => true,
                    .inner => true,
                };

                if (should_forward && !tx.isClosed()) {
                    tx.send(msg) catch {
                        msg.deinit(_.allocator);
                    };
                    _.forwarded_responses += 1;
                } else {
                    msg.deinit(_.allocator);
                }

                if (resp.done) {
                    tx.close();
                }
            }
        }

        /// Determine whether this Connection has no remaining work and should shut down.
        pub fn shouldShutDown(): bool {
            if (_.socket_closed) {
                return true;
            }
            const req_closed = _.requests_rx == null;
            const unsol_closed = if (tx := _.unsolicited_messages_tx) tx.isClosed() else true;
            return req_closed && unsol_closed && _.protocol.pendingCount() == 0 && _.protocol.outgoingCount() == 0;
        }

        /// Run one complete poll cycle: read -> forward -> drain requests -> send -> check shutdown.
        pub fn poll(*_): PollState {
            _.pollReadMessages();
            _.forwardUnsolicitedMessages();
            _.forwardResponses();
            _.pollRequests();
            _.pollSendMessages();
            if (_.shouldShutDown()) {
                return .ready_shutdown;
            }
            return .pending;
        }
    };
}
