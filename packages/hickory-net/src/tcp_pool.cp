// RFC 7766 DNS-over-TCP connection pool with EDNS TCP Keepalive and idle eviction.

const std = @import("std");
import { ManagedVec } from "cap:col";
import { SocketAddr } from "./runtime.cp";
import { TcpDnsStream } from "./tcp.cp";

pub struct PooledTcpConn {
    stream: TcpDnsStream,
    last_used_ms: u64 = 0,
    keepalive_timeout_ms: u64 = 10_000,
    requests_served: u64 = 0,

    pub static fn init(peer: SocketAddr, now_ms: u64): PooledTcpConn {
        return PooledTcpConn{
            stream: TcpDnsStream.init(peer),
            last_used_ms: now_ms,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.stream.deinit(alloc);
    }

    pub fn isIdleExpired(now_ms: u64): bool {
        return now_ms >= _.last_used_ms + _.keepalive_timeout_ms;
    }
}

/// Reuses persistent DNS-over-TCP connections per peer address (RFC 7766).
pub struct TcpConnectionPool {
    conns: ManagedVec<PooledTcpConn> = ManagedVec<PooledTcpConn>.init(std.heap.page_allocator),
    max_conns: usize = 32,

    pub static fn init(max_conns: usize): TcpConnectionPool {
        return TcpConnectionPool{ max_conns: if (max_conns == 0) 8 else max_conns };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*c of _.conns.items) c.deinit(alloc);
        _.conns.deinit();
    }

    pub fn acquireOrCreate(*_, alloc: std.mem.Allocator, peer: SocketAddr, now_ms: u64): (*PooledTcpConn)! {
        for (i of 0.._.conns.items.len) {
            if (_.conns.items[i].stream.peer_addr.eql(peer) && !_.conns.items[i].stream.isClosed()) {
                _.conns.items[i].last_used_ms = now_ms;
                _.conns.items[i].requests_served += 1;
                return &_.conns.items[i];
            }
        }
        if (_.conns.items.len >= _.max_conns) {
            _.conns.items[0].deinit(alloc);
            * = _.conns.orderedRemove(0);
        }
        if (_.conns.capacity() == 0) {
            _.conns.alloc = alloc;
        }
        _.conns.push(PooledTcpConn.init(peer, now_ms))?;
        return &_.conns.items[_.conns.items.len - 1];
    }

    pub fn evictIdle(*_, alloc: std.mem.Allocator, now_ms: u64): usize {
        let write_idx: usize = 0;
        let evicted: usize = 0;
        for (i of 0.._.conns.items.len) {
            if (_.conns.items[i].stream.isClosed() || _.conns.items[i].isIdleExpired(now_ms)) {
                _.conns.items[i].deinit(alloc);
                evicted += 1;
            } else {
                if (write_idx != i) {
                    _.conns.items[write_idx] = _.conns.items[i];
                }
                write_idx += 1;
            }
        }
        _.conns.truncate(write_idx);
        return evicted;
    }

    pub fn len(): usize { return _.conns.items.len; }
}
