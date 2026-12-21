// High-level Netlink message router (mirrors neli/src/router/synchronous.rs & asynchronous.rs).
const std = @import("std");
import { NlFamily, NlmF } from "./consts_nl.cp";
import { GenlFamilyInfo, buildGetFamilyRequest, parseNewFamilyResponse } from "./genl.cp";
import { NlPayload, Nlmsghdr } from "./nl.cp";
import { NlSocket } from "./socket.cp";
import { Buffer, Groups, NeliErr, NlmFFlags } from "./types.cp";

/// Response collection returned for a single routed request (`NlRouterReceiverHandle`).
pub struct RouterReceiver {
    allocator: std.mem.Allocator;
    seq: u32;
    messages: std.ArrayListUnmanaged(Nlmsghdr);
    head: usize;
    completed: bool;

    pub static fn init(allocator: std.mem.Allocator, seq: u32): RouterReceiver {
        return .{
            .allocator = allocator,
            .seq = seq,
            .messages = .empty,
            .head = 0,
            .completed = false,
        };
    }

    pub fn deinit(*_) {
        let i: usize = _.head;
        while (i < _.messages.items.len) {
            _.messages.items[i].deinit();
            i += 1;
        }
        _.messages.deinit(_.allocator);
    }

    pub fn push(*_, msg: Nlmsghdr): void! {
        try _.messages.append(_.allocator, msg);
    }

    pub fn next(*_): Nlmsghdr? {
        if (_.head >= _.messages.items.len) {
            return null;
        }
        const msg = _.messages.items[_.head];
        _.head += 1;
        if (_.head == _.messages.items.len) {
            _.messages.clearRetainingCapacity();
            _.head = 0;
        }
        return msg;
    }

    pub fn remaining(): usize {
        return _.messages.items.len - _.head;
    }

    pub fn isCompleted(): bool {
        return _.completed;
    }
}

/// High-level Netlink router managing sequence numbers, request/response correlation,
/// ACK/DUMP_DONE termination, multicast event queues, and Generic Netlink family resolution
/// (mirrors `neli::router::synchronous::NlRouter`).
pub struct NlRouter {
    allocator: std.mem.Allocator;
    socket: NlSocket;
    next_seq: u32;
    pending: std.AutoHashMapUnmanaged(u32, *RouterReceiver);
    multicast_queue: std.ArrayListUnmanaged(Nlmsghdr);
    multicast_head: usize;
    ack_enabled: bool;

    pub static fn connect(allocator: std.mem.Allocator, family: NlFamily, pid: u32?, groups: Groups): NlRouter! {
        const sock = try NlSocket.connect(allocator, family, pid, groups);
        return .{
            .allocator = allocator,
            .socket = sock,
            .next_seq = 1,
            .pending = .empty,
            .multicast_queue = .empty,
            .multicast_head = 0,
            .ack_enabled = true,
        };
    }

    pub fn deinit(*_) {
        _.pending.deinit(_.allocator);
        let i: usize = _.multicast_head;
        while (i < _.multicast_queue.items.len) {
            _.multicast_queue.items[i].deinit();
            i += 1;
        }
        _.multicast_queue.deinit(_.allocator);
        _.socket.deinit();
    }

    pub fn socketMut(*_): *NlSocket {
        return &_.socket;
    }

    pub fn socketRef(*_): *const NlSocket {
        return &_.socket;
    }

    pub fn setAckEnabled(*_, enable: bool) {
        _.ack_enabled = enable;
    }

    pub fn addMcastMembership(*_, group_id: u32): void! {
        try _.socket.addMcastMembership(group_id);
    }

    pub fn dropMcastMembership(*_, group_id: u32): bool {
        return _.socket.dropMcastMembership(group_id);
    }

    fn allocSeq(*_): u32 {
        const s = _.next_seq;
        _.next_seq +%= 1;
        if (_.next_seq == 0) _.next_seq = 1;
        return s;
    }

    /// Send a Netlink request, register a `RouterReceiver` for its sequence number, and return it.
    pub fn send(*_, nl_type: u16, flags: NlmFFlags, payload: NlPayload): (*RouterReceiver)! {
        const seq = _.allocSeq();
        let eff_flags = NlmFFlags.fromBits(flags.rawBits());
        eff_flags.set(NlmF.REQUEST);
        if (_.ack_enabled) {
            eff_flags.set(NlmF.ACK);
        }

        let msg = Nlmsghdr.init(nl_type, eff_flags, seq, _.socket.localPid(), payload);
        defer msg.deinit();

        let rx = try unsafe { _.allocator.create(RouterReceiver) };
        errdefer { unsafe { _.allocator.destroy(rx); } }
        rx.* = RouterReceiver.init(_.allocator, seq);
        errdefer rx.deinit();

        try _.pending.put(_.allocator, seq, rx);
        * = _.socket.sendMsg(&msg) catch |e| {
            * = _.pending.remove(seq);
            return e;
        };
        return rx;
    }

    /// Destroy a `RouterReceiver` previously returned by `send`.
    pub fn destroyReceiver(*_, rx: *RouterReceiver) {
        * = _.pending.remove(rx.seq);
        rx.deinit();
        unsafe { _.allocator.destroy(rx); }
    }

    /// Pump all currently available incoming datagrams from the socket and dispatch them
    /// either to matching pending `RouterReceiver`s or to the multicast queue.
    pub fn dispatchIncoming(*_): usize! {
        let dispatched: usize = 0;
        while (batch_opt := try _.socket.recvAll(_.allocator)) {
            let batch = batch_opt;
            defer batch.deinit(_.allocator);
            let i: usize = 0;
            while (i < batch.items.len) {
                const msg = batch.items[i];
                const seq = msg.nl_seq;
                if (rx := _.pending.get(seq)) {
                    const is_terminal: bool = switch (msg.nl_payload) {
                        .ack, .err, .dump_done => true,
                        else => !msg.isMultipart(),
                    };
                    try rx.push(msg);
                    if (is_terminal) {
                        rx.completed = true;
                        * = _.pending.remove(seq);
                    }
                } else {
                    try _.multicast_queue.append(_.allocator, msg);
                }
                dispatched += 1;
                i += 1;
            }
        }
        return dispatched;
    }

    /// Pop the next unsolicited / multicast Netlink message.
    pub fn nextMulticast(*_): Nlmsghdr? {
        if (_.multicast_head >= _.multicast_queue.items.len) {
            return null;
        }
        const msg = _.multicast_queue.items[_.multicast_head];
        _.multicast_head += 1;
        if (_.multicast_head == _.multicast_queue.items.len) {
            _.multicast_queue.clearRetainingCapacity();
            _.multicast_head = 0;
        }
        return msg;
    }

    pub fn pendingCount(): usize {
        return _.pending.count();
    }

    pub fn multicastCount(): usize {
        return _.multicast_queue.items.len - _.multicast_head;
    }

    /// Resolve a Generic Netlink family by sending `CTRL_CMD_GETFAMILY` and parsing the queued response.
    pub fn resolveGenlFamilyFromRx(*_, rx: *RouterReceiver): GenlFamilyInfo! {
        while (msg_opt := rx.next()) {
            let msg = msg_opt;
            defer msg.deinit();
            if (payload := msg.nl_payload.payloadSlice()) {
                return parseNewFamilyResponse(_.allocator, payload);
            }
        }
        return NeliErr.FamilyNotFound;
    }

    /// Build and transmit a `CTRL_CMD_GETFAMILY` lookup request for `family_name`.
    pub fn requestGenlFamily(*_, family_name: []const u8): (*RouterReceiver)! {
        let req = try buildGetFamilyRequest(_.allocator, family_name, 0);
        const payload = req.nl_payload;
        req.nl_payload = .empty;
        return _.send(req.nl_type, req.nl_flags, payload);
    }
}
