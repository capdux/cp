// HTTP/3 DoH transport, RFC 9000 QUIC varint codec, H3ClientStream, and H3Server (src/h3/*).

const std = @import("std");
import { DnsNetErr } from "./error.cp";
import { SocketAddr } from "./runtime.cp";
import { DnsMessage } from "./wire_dns.cp";
import { DohRequest, DohResponse, HttpVersion, DEFAULT_DNS_QUERY_PATH } from "./http_doh.cp";

pub const H3_FRAME_DATA: u64 = 0x00;
pub const H3_FRAME_HEADERS: u64 = 0x01;
pub const H3_FRAME_SETTINGS: u64 = 0x04;
pub const H3_FRAME_GOAWAY: u64 = 0x07;

/// Encode a 62-bit RFC 9000 Section 16 QUIC variable-length integer.
pub fn encodeQuicVarint(buf: *std.ArrayList(u8), alloc: std.mem.Allocator, value: u64): !void {
    if (value < 64) {
        buf.append(alloc, @truncate(value))?;
    } else if (value < 16384) {
        buf.append(alloc, @truncate(0x40 | (value >> 8)))?;
        buf.append(alloc, @truncate(value & 0xff))?;
    } else if (value < 1073741824) {
        buf.append(alloc, @truncate(0x80 | (value >> 24)))?;
        buf.append(alloc, @truncate((value >> 16) & 0xff))?;
        buf.append(alloc, @truncate((value >> 8) & 0xff))?;
        buf.append(alloc, @truncate(value & 0xff))?;
    } else {
        buf.append(alloc, @truncate(0xc0 | (value >> 56)))?;
        buf.append(alloc, @truncate((value >> 48) & 0xff))?;
        buf.append(alloc, @truncate((value >> 40) & 0xff))?;
        buf.append(alloc, @truncate((value >> 32) & 0xff))?;
        buf.append(alloc, @truncate((value >> 24) & 0xff))?;
        buf.append(alloc, @truncate((value >> 16) & 0xff))?;
        buf.append(alloc, @truncate((value >> 8) & 0xff))?;
        buf.append(alloc, @truncate(value & 0xff))?;
    }
}

/// Decode an RFC 9000 QUIC variable-length integer, advancing `pos`.
pub fn decodeQuicVarint(data: []const u8, pos: *usize): u64! {
    if (pos.* >= data.len) return DnsNetErr.MessageTooShort;
    const first = data[pos.*];
    const prefix = first >> 6;
    const len: usize = @as(usize, 1) << @intCast(prefix);
    if (pos.* + len > data.len) return DnsNetErr.MessageTooShort;
    let val: u64 = first & 0x3f;
    for (i of 1..len) {
        val = (val << 8) | @as(u64, data[pos.* + i]);
    }
    pos.* += len;
    return val;
}

/// HTTP/3 DoH client stream (src/h3/h3_client_stream.rs `H3ClientStream`).
pub struct H3ClientStream {
    name_server: SocketAddr,
    dns_name: []u8 = [],
    http_endpoint: []u8 = [],
    shutdown: bool = false,
    requests_sent: u64 = 0,

    pub static fn init(alloc: std.mem.Allocator, ns: SocketAddr, dns_name: []const u8, endpoint: []const u8): H3ClientStream! {
        const dn = unsafe { alloc.dupe(u8, dns_name) }?;
        errdefer { unsafe { alloc.free(dn); } }
        return H3ClientStream{
            name_server: ns,
            dns_name: dn,
            http_endpoint: unsafe { alloc.dupe(u8, if (endpoint.len > 0) endpoint else DEFAULT_DNS_QUERY_PATH) }?,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.dns_name.len > 0) unsafe { alloc.free(_.dns_name); }
        if (_.http_endpoint.len > 0) unsafe { alloc.free(_.http_endpoint); }
    }

    pub fn buildDataFrame(alloc: std.mem.Allocator, payload: []const u8): ([]u8)! {
        let buf: std.ArrayList(u8) = std.ArrayList(u8).empty;
        errdefer buf.deinit(alloc);
        encodeQuicVarint(&buf, alloc, H3_FRAME_DATA)?;
        encodeQuicVarint(&buf, alloc, payload.len)?;
        buf.appendSlice(alloc, payload)?;
        return buf.toOwnedSlice(alloc);
    }

    pub fn sendQuery(*_, alloc: std.mem.Allocator, msg: *const DnsMessage): DohRequest! {
        if (_.shutdown) return DnsNetErr.ConnectionClosed;
        _.requests_sent += 1;
        return DohRequest.buildPost(alloc, .Http3, _.dns_name, _.http_endpoint, msg);
    }
}

/// HTTP/3 DoH server acceptor & request verifier (src/h3/h3_server.rs `H3Server`).
pub struct H3DnsServer {
    local_addr: SocketAddr,
    expected_host: []u8 = [],
    expected_path: []u8 = [],
    requests_handled: u64 = 0,

    pub static fn init(alloc: std.mem.Allocator, local_addr: SocketAddr, host: []const u8, path: []const u8): H3DnsServer! {
        const h = unsafe { alloc.dupe(u8, host) }?;
        errdefer { unsafe { alloc.free(h); } }
        return H3DnsServer{
            local_addr: local_addr,
            expected_host: h,
            expected_path: unsafe { alloc.dupe(u8, if (path.len > 0) path else DEFAULT_DNS_QUERY_PATH) }?,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.expected_host.len > 0) unsafe { alloc.free(_.expected_host); }
        if (_.expected_path.len > 0) unsafe { alloc.free(_.expected_path); }
    }

    pub fn localAddr(): SocketAddr { return _.local_addr; }

    pub fn acceptRequest(*_, alloc: std.mem.Allocator, req: *const DohRequest): DnsMessage! {
        req.verifyForServer(_.expected_host, _.expected_path)?;
        const wire = req.extractDnsWire(alloc)?;
        defer { unsafe { alloc.free(wire); } }
        _.requests_handled += 1;
        return DnsMessage.fromBytes(alloc, wire);
    }
}
