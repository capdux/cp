// Asynchronous Netlink router wrapper, multicast subscriber filters, and packet capture recorder
// (mirrors neli/src/router/asynchronous.rs).
const std = @import("std");
import { NlFamily, NlmF } from "./consts_nl.cp";
import { NlPayload, Nlmsghdr } from "./nl.cp";
import { NlRouter, RouterReceiver } from "./router.cp";
import { Buffer, Groups, NeliErr, NlmFFlags } from "./types.cp";

/// Filter predicate for selecting multicast Netlink messages by `nl_type` range or set.
pub struct MulticastFilter {
    allocator: std.mem.Allocator;
    allowed_types: std.ArrayListUnmanaged(u16);
    allow_all: bool;

    pub static fn allowAll(allocator: std.mem.Allocator): MulticastFilter {
        return .{
            .allocator = allocator,
            .allowed_types = .empty,
            .allow_all = true,
        };
    }

    pub static fn onlyTypes(allocator: std.mem.Allocator, types: []const u16): MulticastFilter! {
        let f = MulticastFilter{
            .allocator = allocator,
            .allowed_types = .empty,
            .allow_all = false,
        };
        errdefer f.deinit();
        try f.allowed_types.appendSlice(allocator, types);
        return f;
    }

    pub fn deinit(*_) {
        _.allowed_types.deinit(_.allocator);
    }

    pub fn matches(nl_type: u16): bool {
        if (_.allow_all) return true;
        let i: usize = 0;
        while (i < _.allowed_types.items.len) {
            if (_.allowed_types.items[i] == nl_type) return true;
            i += 1;
        }
        return false;
    }
}

/// Captured Netlink wire frame for diagnostics and deterministic replay.
pub struct CapturedFrame {
    direction_tx: bool;
    nl_type: u16;
    nl_seq: u32;
    raw_bytes: Buffer;

    pub fn deinit(*_) {
        _.raw_bytes.deinit();
    }
}

/// In-memory Netlink wire recorder for debugging and regression playback.
pub struct PacketRecorder {
    allocator: std.mem.Allocator;
    frames: std.ArrayListUnmanaged(CapturedFrame);
    max_frames: usize;

    pub static fn init(allocator: std.mem.Allocator, max_frames: usize): PacketRecorder {
        return .{
            .allocator = allocator,
            .frames = .empty,
            .max_frames = if (max_frames == 0) 256 else max_frames,
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.frames.items.len) {
            _.frames.items[i].deinit();
            i += 1;
        }
        _.frames.deinit(_.allocator);
    }

    pub fn recordMsg(*_, direction_tx: bool, msg: *const Nlmsghdr): void! {
        if (_.frames.items.len >= _.max_frames) {
            return;
        }
        let buf = Buffer.init(_.allocator);
        errdefer buf.deinit();
        try msg.serialize(&buf);
        try _.frames.append(_.allocator, .{
            .direction_tx = direction_tx,
            .nl_type = msg.nl_type,
            .nl_seq = msg.nl_seq,
            .raw_bytes = buf,
        });
    }

    pub fn len(): usize {
        return _.frames.items.len;
    }

    pub fn clear(*_) {
        let i: usize = 0;
        while (i < _.frames.items.len) {
            _.frames.items[i].deinit();
            i += 1;
        }
        _.frames.clearRetainingCapacity();
    }
}

/// Asynchronous-style non-blocking Netlink router supporting filtered multicast streams and metrics.
pub struct AsyncNlRouter {
    inner: NlRouter;
    filter: MulticastFilter;
    total_sent: u64;
    total_received: u64;
    filtered_out: u64;

    pub static fn connect(allocator: std.mem.Allocator, family: NlFamily, pid: u32?, groups: Groups): AsyncNlRouter! {
        let r = try NlRouter.connect(allocator, family, pid, groups);
        r.socketMut().setNonblocking(true);
        return .{
            .inner = r,
            .filter = MulticastFilter.allowAll(allocator),
            .total_sent = 0,
            .total_received = 0,
            .filtered_out = 0,
        };
    }

    pub fn deinit(*_) {
        _.filter.deinit();
        _.inner.deinit();
    }

    pub fn setMulticastFilter(*_, filter: MulticastFilter) {
        _.filter.deinit();
        _.filter = filter;
    }

    pub fn routerMut(*_): *NlRouter {
        return &_.inner;
    }

    pub fn sendAsync(*_, nl_type: u16, flags: NlmFFlags, payload: NlPayload): (*RouterReceiver)! {
        const rx = try _.inner.send(nl_type, flags, payload);
        _.total_sent += 1;
        return rx;
    }

    pub fn pollDispatch(*_): usize! {
        const n = try _.inner.dispatchIncoming();
        _.total_received += @as(u64, @intCast(n));
        return n;
    }

    /// Pop the next multicast message matching `filter` (discarding non-matching ones).
    pub fn pollMulticast(*_): Nlmsghdr? {
        while (msg_opt := _.inner.nextMulticast()) {
            let msg = msg_opt;
            if (_.filter.matches(msg.nl_type)) {
                return msg;
            }
            msg.deinit();
            _.filtered_out += 1;
        }
        return null;
    }
}
