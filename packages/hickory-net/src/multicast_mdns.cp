// Multicast DNS (RFC 6762 mDNS) query types, multicast groups, and stream abstractions (src/multicast/*).

const std = @import("std");
import { DnsNetErr } from "./error.cp";
import { Ipv4Addr, Ipv6Addr, SocketAddr } from "./runtime.cp";
import { DnsMessage } from "./wire_dns.cp";

pub const MDNS_PORT: u16 = 5353;

/// RFC 6762 mDNS IPv4 multicast address `224.0.0.251:5353`.
pub fn mdnsIpv4Addr(): SocketAddr {
    return SocketAddr.initV4(Ipv4Addr.init(224, 0, 0, 251), MDNS_PORT);
}

/// RFC 6762 mDNS IPv6 multicast address `[ff02::fb]:5353`.
pub fn mdnsIpv6Addr(): SocketAddr {
    return SocketAddr.initV6(Ipv6Addr.mdnsMulticast(), MDNS_PORT);
}

/// Mode of mDNS query operation (src/multicast/mod.rs `MdnsQueryType`).
pub enum MdnsQueryType: u8 {
    OneShot,
    OneShotJoin,
    OneShotJoinTimeToLive,
    Continuous,

    pub fn bindOn5353(): bool {
        return _ == .Continuous;
    }

    pub fn joinMulticast(): bool {
        return _ != .OneShot;
    }

    pub fn sender(): bool {
        return true;
    }
}

/// RFC 6762 mDNS stream managing multicast group membership and QU (unicast-response) bit handling.
pub struct MdnsStream {
    multicast_addr: SocketAddr,
    query_type: MdnsQueryType = .OneShot,
    packet_ttl: u32 = 255,
    joined_group: bool = false,
    sent_packets: u64 = 0,
    received_packets: u64 = 0,

    pub static fn newIpv4(query_type: MdnsQueryType, packet_ttl: u32?): MdnsStream {
        return MdnsStream{
            multicast_addr: mdnsIpv4Addr(),
            query_type: query_type,
            packet_ttl: packet_ttl orelse 255,
            joined_group: query_type.joinMulticast(),
        };
    }

    pub static fn newIpv6(query_type: MdnsQueryType, packet_ttl: u32?): MdnsStream {
        return MdnsStream{
            multicast_addr: mdnsIpv6Addr(),
            query_type: query_type,
            packet_ttl: packet_ttl orelse 255,
            joined_group: query_type.joinMulticast(),
        };
    }

    pub fn multicastAddr(): SocketAddr { return _.multicast_addr; }

    /// Prepare an RFC 6762 compliant mDNS query wire buffer:
    /// - Message ID MUST be 0 (RFC 6762 Section 18.1)
    /// - RD bit MUST be 0 (RFC 6762 Section 18.6)
    /// - Sets QU (unicast-response) bit for OneShot queries.
    pub fn encodeMdnsQuery(*_, alloc: std.mem.Allocator, msg: *const DnsMessage): ([]u8)! {
        let m = msg.clone(alloc)?;
        defer m.deinit(alloc);
        m.header.id = 0;
        m.header.recursion_desired = false;
        if (_.query_type == .OneShot) {
            for (*q of m.queries.items) {
                q.mdns_unicast_response = true;
            }
        }
        _.sent_packets += 1;
        return m.toBytes(alloc);
    }

    /// Check whether a domain name belongs to the `.local.` mDNS top-level domain.
    pub static fn isLocalDomain(name: []const u8): bool {
        if (name.len < 6) return false;
        const trimmed = std.mem.trimEnd(u8, name, ".");
        if (trimmed.len < 6) return false;
        const suffix = trimmed[trimmed.len - 6 ..];
        return std.ascii.eqlIgnoreCase(suffix, ".local");
    }
}
