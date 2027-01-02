// Encrypted-first DNS transport selector and Happy Eyeballs connection racing coordinator.

const std = @import("std");
import { ManagedVec } from "cap:col";
import { DnsProtocol, SocketAddr } from "../runtime.cp";

pub enum TransportPreference: u8 {
    PreferEncrypted,
    PreferLowLatency,
    UdpOnly,
    TcpOnly,
    EncryptedOnly,
}

pub struct TransportEndpoint {
    addr: SocketAddr,
    protocol: DnsProtocol = .Udp,
    rtt_ms: u32 = 20,
    healthy: bool = true,

    pub static fn init(addr: SocketAddr, proto: DnsProtocol): TransportEndpoint {
        return TransportEndpoint{ addr: addr, protocol: proto };
    }

    pub fn securityRank(): u8 {
        return switch (_.protocol) {
            .H3 => 6,
            .Quic => 5,
            .Https => 4,
            .Tls => 3,
            .Tcp => 2,
            .Udp => 1,
            .Mdns => 0,
        };
    }
}

pub struct TransportSelector {
    preference: TransportPreference = .PreferEncrypted,
    endpoints: ManagedVec<TransportEndpoint> = ManagedVec<TransportEndpoint>.init(std.heap.page_allocator),

    pub static fn init(pref: TransportPreference): TransportSelector {
        return TransportSelector{ preference: pref };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.endpoints.deinit();
    }

    pub fn addEndpoint(*_, alloc: std.mem.Allocator, ep: TransportEndpoint): !void {
        if (_.endpoints.capacity() == 0) {
            _.endpoints.alloc = alloc;
        }
        _.endpoints.push(ep)?;
    }

    pub fn selectBest(): usize? {
        let best: usize? = null;
        for (i of 0.._.endpoints.items.len) {
            const ep = _.endpoints.items[i];
            if (!ep.healthy) continue;
            if (_.preference == .EncryptedOnly && !ep.protocol.isEncrypted()) continue;
            if (_.preference == .UdpOnly && ep.protocol != .Udp) continue;
            if (_.preference == .TcpOnly && ep.protocol != .Tcp) continue;

            if (bi := best) {
                const cur = _.endpoints.items[bi];
                const better = switch (_.preference) {
                    .PreferEncrypted, .EncryptedOnly => ep.securityRank() > cur.securityRank() ||
                        (ep.securityRank() == cur.securityRank() && ep.rtt_ms < cur.rtt_ms),
                    .PreferLowLatency, .UdpOnly, .TcpOnly => ep.rtt_ms < cur.rtt_ms,
                };
                if (better) best = @intCast(i);
            } else {
                best = @intCast(i);
            }
        }
        return best;
    }
}
