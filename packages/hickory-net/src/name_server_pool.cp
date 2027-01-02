// Multi-upstream NameServerPool with RTT EWMA latency scoring and failure backoff.

const std = @import("std");
import { ManagedVec } from "cap:col";
import { SocketAddr, DnsProtocol } from "./runtime.cp";

pub struct NameServerStats {
    addr: SocketAddr,
    protocol: DnsProtocol = .Udp,
    srtt_us: u64 = 20_000, // Smoothed RTT in microseconds (default 20ms)
    consecutive_failures: u32 = 0,
    total_queries: u64 = 0,
    total_failures: u64 = 0,
    backoff_until_ms: u64 = 0,

    pub static fn init(addr: SocketAddr, proto: DnsProtocol): NameServerStats {
        return NameServerStats{ addr: addr, protocol: proto };
    }

    pub fn recordSuccess(*_, rtt_us: u64) {
        _.total_queries += 1;
        _.consecutive_failures = 0;
        _.backoff_until_ms = 0;
        // EWMA smoothing: 7/8 old + 1/8 new
        _.srtt_us = (_.srtt_us * 7 + rtt_us) / 8;
    }

    pub fn recordFailure(*_, now_ms: u64) {
        _.total_queries += 1;
        _.total_failures += 1;
        _.consecutive_failures += 1;
        const shift: u5 = if (_.consecutive_failures > 6) 6 else @intCast(_.consecutive_failures);
        const penalty_ms: u64 = @as(u64, 500) << shift;
        _.backoff_until_ms = now_ms + penalty_ms;
    }

    pub fn isAvailable(now_ms: u64): bool {
        return now_ms >= _.backoff_until_ms;
    }

    /// Lower score = preferred upstream (prefers lowest SRTT + penalizes recent failures).
    pub fn priorityScore(now_ms: u64): u64 {
        const penalty: u64 = if (!_.isAvailable(now_ms)) 10_000_000 else @as(u64, _.consecutive_failures) * 200_000;
        return _.srtt_us + penalty;
    }
}

/// Upstream DNS nameserver pool selecting the lowest-latency healthy server.
pub struct NameServerPool {
    servers: ManagedVec<NameServerStats> = ManagedVec<NameServerStats>.init(std.heap.page_allocator),

    pub static fn init(): NameServerPool { return NameServerPool{}; }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.servers.deinit();
    }

    pub fn addServer(*_, alloc: std.mem.Allocator, addr: SocketAddr, proto: DnsProtocol): !void {
        if (_.servers.capacity() == 0) {
            _.servers.alloc = alloc;
        }
        _.servers.push(NameServerStats.init(addr, proto))?;
    }

    pub fn selectBest(now_ms: u64): usize? {
        if (_.servers.items.len == 0) return null;
        let best: usize = 0;
        let best_score = _.servers.items[0].priorityScore(now_ms);
        for (i of 1.._.servers.items.len) {
            const sc = _.servers.items[i].priorityScore(now_ms);
            if (sc < best_score) {
                best_score = sc;
                best = @intCast(i);
            }
        }
        return best;
    }

    pub fn len(): usize { return _.servers.items.len; }
}
