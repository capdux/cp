// Decoupled frontend/backend DnsExchange channel and BufDnsStreamHandle (src/xfer/dns_exchange.rs, mod.rs).

const std = @import("std");
import { ManagedVec } from "cap:col";
import { DnsNetErr } from "../error.cp";
import { DnsMessage } from "../wire_dns.cp";

pub struct QueuedDnsPacket {
    request_id: u64 = 0,
    wire_bytes: []u8 = [],

    pub static fn init(alloc: std.mem.Allocator, req_id: u64, wire: []const u8): QueuedDnsPacket! {
        return QueuedDnsPacket{ request_id: req_id, wire_bytes: unsafe { alloc.dupe(u8, wire) }? };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.wire_bytes.len > 0) unsafe { alloc.free(_.wire_bytes); }
    }
}

/// Bounded outbound buffer mirroring `BufDnsStreamHandle` in src/xfer/mod.rs.
pub struct BufDnsStreamHandle {
    queue: ManagedVec<QueuedDnsPacket> = ManagedVec<QueuedDnsPacket>.init(std.heap.page_allocator),
    capacity: usize = 256,
    next_req_id: u64 = 1,
    closed: bool = false,
    dropped_count: u64 = 0,

    pub static fn init(capacity: usize): BufDnsStreamHandle {
        return BufDnsStreamHandle{ capacity: if (capacity == 0) 16 else capacity };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*p of _.queue.items) p.deinit(alloc);
        _.queue.deinit();
    }

    pub fn send(*_, alloc: std.mem.Allocator, msg: *const DnsMessage): u64! {
        if (_.closed) return DnsNetErr.ConnectionClosed;
        if (_.queue.items.len >= _.capacity) {
            _.dropped_count += 1;
            return DnsNetErr.BufferFull;
        }
        const wire = msg.toBytes(alloc)?;
        defer { unsafe { alloc.free(wire); } }
        const rid = _.next_req_id;
        _.next_req_id += 1;
        if (_.queue.capacity() == 0) {
            _.queue.alloc = alloc;
        }
        _.queue.push(QueuedDnsPacket.init(alloc, rid, wire)?)?;
        return rid;
    }

    pub fn popNext(*_): QueuedDnsPacket? {
        if (_.queue.items.len == 0) return null;
        return _.queue.orderedRemove(0);
    }

    pub fn shutdown(*_) { _.closed = true; }
    pub fn pendingCount(): usize { return _.queue.items.len; }
    pub fn isClosed(): bool { return _.closed; }
}

/// Shared response fan-out stream mirroring `client/rc_stream.rs`.
pub struct RcResponseFanout {
    subscribers: usize = 0,
    delivered: bool = false,
    cached_response: DnsMessage? = null,

    pub static fn init(): RcResponseFanout { return RcResponseFanout{}; }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (*r := _.cached_response) r.deinit(alloc);
    }

    pub fn subscribe(*_): usize {
        _.subscribers += 1;
        return _.subscribers;
    }

    pub fn publish(*_, alloc: std.mem.Allocator, resp: *const DnsMessage): !void {
        if (*old := _.cached_response) old.deinit(alloc);
        _.cached_response = resp.clone(alloc)?;
        _.delivered = true;
    }

    pub fn cloneForSubscriber(alloc: std.mem.Allocator): DnsMessage?! {
        if (r := _.cached_response) return r.clone(alloc)?;
        return null;
    }
}
