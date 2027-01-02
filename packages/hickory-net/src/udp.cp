// DNS over UDP stream, client builder, 0x20 case randomization, and response validation (src/udp/*).

const std = @import("std");
import { eqIgnoreCase } from "cap:ascii";
import { ManagedVec } from "cap:col";
import { DnsNetErr } from "./error.cp";
import { SocketAddr, RuntimeContext } from "./runtime.cp";
import { DnsMessage, DnsQuery } from "./wire_dns.cp";
import { DnsRequestOptions } from "./xfer.cp";

pub const MAX_RECEIVE_BUFFER_SIZE: usize = 100;
pub const DEFAULT_UDP_MAX_PAYLOAD: u16 = 1232;
pub const MIN_UDP_PAYLOAD: u16 = 512;

/// Apply DNS 0x20 bit case randomization (draft-vixie-dnsext-dns0x20) to a domain name
/// to harden UDP queries against off-path spoofing.
pub fn randomizeQueryCase(alloc: std.mem.Allocator, name: []const u8, rt: *RuntimeContext): ([]u8)! {
    let out = unsafe { alloc.dupe(u8, name) }?;
    let bits = rt.nextU64();
    let bit_idx: u6 = 0;
    for (i of 0..out.len) {
        const c = out[i];
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')) {
            const flip = ((bits >> bit_idx) & 1) != 0;
            if (flip) {
                out[i] = c ^ 0x20;
            }
            if (bit_idx == 63) {
                bits = rt.nextU64();
                bit_idx = 0;
            } else {
                bit_idx += 1;
            }
        }
    }
    return out;
}

/// Validate that a UDP DNS response matches the original query's ID, peer address,
/// question count, and (optionally exact-case 0x20) QNAME/QTYPE/QCLASS.
pub fn validateUdpResponse(
    expected_peer: SocketAddr,
    actual_peer: SocketAddr,
    sent_query: *const DnsMessage,
    recv_resp: *const DnsMessage,
    strict_case: bool,
): !void {
    if (!expected_peer.eql(actual_peer)) return DnsNetErr.InvalidResponse;
    if (recv_resp.header.message_type != .Response) return DnsNetErr.InvalidResponse;
    if (recv_resp.header.id != sent_query.header.id) return DnsNetErr.InvalidQueryId;

    if (sent_query.queries.items.len > 0 && recv_resp.queries.items.len > 0) {
        const sq = sent_query.queries.items[0];
        const rq = recv_resp.queries.items[0];
        if (sq.query_type != rq.query_type || sq.query_class != rq.query_class) {
            return DnsNetErr.InvalidResponse;
        }
        if (strict_case) {
            if (!std.mem.eql(u8, sq.name, rq.name)) return DnsNetErr.InvalidResponse;
        } else {
            if (!eqIgnoreCase(sq.name, rq.name)) return DnsNetErr.InvalidResponse;
        }
    }
}

/// Queued UDP datagram stored in `UdpStream`.
pub struct UdpDatagram {
    peer: SocketAddr,
    bytes: []u8 = [],

    pub static fn init(alloc: std.mem.Allocator, peer: SocketAddr, data: []const u8): UdpDatagram! {
        return UdpDatagram{ peer: peer, bytes: unsafe { alloc.dupe(u8, data) }? };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.bytes.len > 0) { unsafe { alloc.free(_.bytes); } _.bytes = []; }
    }
}

/// Buffered UDP DNS stream mirroring `UdpStream` in src/udp/udp_stream.rs.
pub struct UdpStream {
    local_addr: SocketAddr,
    remote_addr: SocketAddr,
    outbound: ManagedVec<UdpDatagram> = ManagedVec<UdpDatagram>.init(std.heap.page_allocator),
    inbound: ManagedVec<UdpDatagram> = ManagedVec<UdpDatagram>.init(std.heap.page_allocator),
    max_buffer_size: usize = MAX_RECEIVE_BUFFER_SIZE,
    dropped_inbound: u64 = 0,

    pub static fn init(local_addr: SocketAddr, remote_addr: SocketAddr): UdpStream {
        return UdpStream{ local_addr: local_addr, remote_addr: remote_addr };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*d of _.outbound.items) d.deinit(alloc);
        _.outbound.deinit();
        for (*d of _.inbound.items) d.deinit(alloc);
        _.inbound.deinit();
    }

    pub fn sendMessage(*_, alloc: std.mem.Allocator, msg: *const DnsMessage): !void {
        const wire = msg.toBytes(alloc)?;
        defer { unsafe { alloc.free(wire); } }
        if (_.outbound.capacity() == 0) {
            _.outbound.alloc = alloc;
        }
        _.outbound.push(UdpDatagram.init(alloc, _.remote_addr, wire)?)?;
    }

    pub fn pushInbound(*_, alloc: std.mem.Allocator, from_peer: SocketAddr, wire: []const u8): bool! {
        if (_.inbound.items.len >= _.max_buffer_size) {
            _.dropped_inbound += 1;
            return false;
        }
        if (_.inbound.capacity() == 0) {
            _.inbound.alloc = alloc;
        }
        _.inbound.push(UdpDatagram.init(alloc, from_peer, wire)?)?;
        return true;
    }

    pub fn popInbound(*_): UdpDatagram? {
        if (_.inbound.items.len == 0) return null;
        return _.inbound.orderedRemove(0);
    }

    pub fn outboundCount(): usize { return _.outbound.items.len; }
    pub fn inboundCount(): usize { return _.inbound.items.len; }
}

/// Builder for `UdpClientStream` (src/udp/udp_client_stream.rs `UdpClientStreamBuilder`).
pub struct UdpClientStreamBuilder {
    name_server: SocketAddr,
    bind_addr: SocketAddr? = null,
    timeout_ms: u64 = 5000,
    avoid_local_udp_ports: ManagedVec<u16> = ManagedVec<u16>.init(std.heap.page_allocator),
    os_port_selection: bool = false,
    max_udp_payload: u16 = DEFAULT_UDP_MAX_PAYLOAD,

    pub static fn init(name_server: SocketAddr): UdpClientStreamBuilder {
        return UdpClientStreamBuilder{ name_server: name_server };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.avoid_local_udp_ports.deinit();
    }

    pub fn withBindAddr(*_, addr: SocketAddr): *UdpClientStreamBuilder { _.bind_addr = addr; return _; }
    pub fn withTimeoutMs(*_, ms: u64): *UdpClientStreamBuilder { _.timeout_ms = ms; return _; }
    pub fn withOsPortSelection(*_, enabled: bool): *UdpClientStreamBuilder { _.os_port_selection = enabled; return _; }
    pub fn withMaxPayload(*_, sz: u16): *UdpClientStreamBuilder {
        _.max_udp_payload = if (sz < MIN_UDP_PAYLOAD) MIN_UDP_PAYLOAD else sz;
        return _;
    }

    pub fn avoidPort(*_, alloc: std.mem.Allocator, port: u16): !void {
        if (_.avoid_local_udp_ports.capacity() == 0) {
            _.avoid_local_udp_ports.alloc = alloc;
        }
        _.avoid_local_udp_ports.push(port)?;
    }

    pub fn isPortAvoided(port: u16): bool {
        for (p of _.avoid_local_udp_ports.items) {
            if (p == port) return true;
        }
        return false;
    }

    pub fn selectSourcePort(rt: *RuntimeContext): u16 {
        let tries: usize = 0;
        while (tries < 64) : (tries += 1) {
            const p = rt.nextEphemeralPort();
            if (!_.isPortAvoided(p)) return p;
        }
        return rt.nextEphemeralPort();
    }

    pub fn build(rt: *RuntimeContext): UdpClientStream {
        let local = _.bind_addr orelse SocketAddr.initV4(
            _.name_server.v4,
            _.selectSourcePort(rt),
        );
        return UdpClientStream{
            name_server: _.name_server,
            local_addr: local,
            timeout_ms: _.timeout_ms,
            max_udp_payload: _.max_udp_payload,
        };
    }
}

/// DNS-over-UDP client stream (src/udp/udp_client_stream.rs `UdpClientStream`).
pub struct UdpClientStream {
    name_server: SocketAddr,
    local_addr: SocketAddr,
    timeout_ms: u64 = 5000,
    max_udp_payload: u16 = DEFAULT_UDP_MAX_PAYLOAD,
    queries_sent: u64 = 0,
    truncated_responses: u64 = 0,

    pub fn prepareQuery(*_, alloc: std.mem.Allocator, msg: *DnsMessage, opts: DnsRequestOptions, rt: *RuntimeContext): ([]u8)! {
        if (opts.case_randomization && msg.queries.items.len > 0) {
            const orig = msg.queries.items[0].name;
            const rand_name = randomizeQueryCase(alloc, orig, rt)?;
            unsafe { alloc.free(orig); }
            msg.queries.items[0].name = rand_name;
        }
        _.queries_sent += 1;
        return msg.toBytes(alloc);
    }

    pub fn shouldFallbackToTcp(*_, resp: *const DnsMessage): bool {
        if (resp.header.truncated) {
            _.truncated_responses += 1;
            return true;
        }
        return false;
    }
}
