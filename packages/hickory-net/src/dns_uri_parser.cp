// DNS server URI parser (udp://, tcp://, tls://, https://, quic://, h3://, mdns://).

const std = @import("std");
import { startsWith } from "cap:ascii";
import { DnsNetErr } from "./error.cp";
import { DnsProtocol } from "./runtime.cp";

pub struct ParsedDnsServerUri {
    protocol: DnsProtocol = .Udp,
    host: []u8 = [],
    port: u16 = 53,
    path: []u8 = [],

    pub static fn parse(alloc: std.mem.Allocator, raw: []const u8): ParsedDnsServerUri! {
        let proto: DnsProtocol = .Udp;
        let rest: []const u8 = raw;
        if (startsWith(raw, "udp://")) { proto = .Udp; rest = raw[6..]; }
        else if (startsWith(raw, "tcp://")) { proto = .Tcp; rest = raw[6..]; }
        else if (startsWith(raw, "tls://")) { proto = .Tls; rest = raw[6..]; }
        else if (startsWith(raw, "https://")) { proto = .Https; rest = raw[8..]; }
        else if (startsWith(raw, "quic://")) { proto = .Quic; rest = raw[7..]; }
        else if (startsWith(raw, "h3://")) { proto = .H3; rest = raw[5..]; }
        else if (startsWith(raw, "mdns://")) { proto = .Mdns; rest = raw[7..]; }
        else return DnsNetErr.InvalidSocketAddr;

        let hostport = rest;
        let path_part: []const u8 = if (proto == .Https || proto == .H3) "/dns-query" else "";
        if (slash := std.mem.indexOfScalar(u8, rest, '/')) {
            hostport = rest[0..slash];
            path_part = rest[slash..];
        }
        if (hostport.len == 0) return DnsNetErr.InvalidSocketAddr;

        let host_slice = hostport;
        let port: u16 = proto.defaultPort();
        if (colon := std.mem.lastIndexOfScalar(u8, hostport, ':')) {
            host_slice = hostport[0..colon];
            port = std.fmt.parseInt(u16, hostport[colon + 1 ..], 10) catch return DnsNetErr.InvalidSocketAddr;
        }

        const h = unsafe { alloc.dupe(u8, host_slice) }?;
        errdefer { unsafe { alloc.free(h); } }
        let p_dup: []u8 = [];
        if (path_part.len > 0) p_dup = unsafe { alloc.dupe(u8, path_part) }?;
        return ParsedDnsServerUri{ protocol: proto, host: h, port: port, path: p_dup };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.host.len > 0) unsafe { alloc.free(_.host); }
        if (_.path.len > 0) unsafe { alloc.free(_.path); }
    }

    pub fn format(alloc: std.mem.Allocator): ([]u8)! {
        return std.fmt.allocPrint(alloc, "{s}://{s}:{d}{s}", .{
            _.protocol.asStr(), _.host, _.port, _.path,
        });
    }
}
