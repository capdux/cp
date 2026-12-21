// RFC 1035 / 3596 / 6672 RDATA codecs for A, AAAA, CNAME, NS, PTR, and DNAME records.

const std = @import("std");
import { strEq, eqIgnoreCase } from "cap:ascii";
import { DnsNetErr } from "./error.cp";
import { Ipv4Addr, Ipv6Addr } from "./runtime.cp";
import { encodeDnsName, decodeDnsName, normalizeDnsName } from "./wire_dns.cp";

pub struct RDataA {
    addr: Ipv4Addr = Ipv4Addr.unspecified(),

    pub static fn decode(rdata: []const u8): RDataA! {
        if (rdata.len != 4) return DnsNetErr.MessageTooShort;
        return RDataA{ addr: Ipv4Addr.init(rdata[0], rdata[1], rdata[2], rdata[3]) };
    }

    pub fn encode(*_, alloc: std.mem.Allocator): ([]u8)! {
        return unsafe { alloc.dupe(u8, &_.addr.octets) };
    }

    pub fn format(alloc: std.mem.Allocator): ([]u8)! {
        return _.addr.format(alloc);
    }
}

pub struct RDataAAAA {
    addr: Ipv6Addr = Ipv6Addr.unspecified(),

    pub static fn decode(rdata: []const u8): RDataAAAA! {
        if (rdata.len != 16) return DnsNetErr.MessageTooShort;
        let b: [16]u8 = std.mem.zeroes([16]u8);
        for (i of 0..16) b[i] = rdata[i];
        return RDataAAAA{ addr: Ipv6Addr{ bytes: b } };
    }

    pub fn encode(*_, alloc: std.mem.Allocator): ([]u8)! {
        return unsafe { alloc.dupe(u8, &_.addr.bytes) };
    }

    pub fn format(alloc: std.mem.Allocator): ([]u8)! {
        return _.addr.format(alloc);
    }
}

/// Domain-name-valued RDATA shared by CNAME, NS, PTR, and DNAME records.
pub struct RDataName {
    target: []u8 = [],

    pub static fn init(alloc: std.mem.Allocator, name: []const u8): RDataName! {
        return RDataName{ target: normalizeDnsName(alloc, name)? };
    }

    pub static fn decode(alloc: std.mem.Allocator, wire: []const u8, offset: usize): RDataName! {
        let pos = offset;
        return RDataName{ target: decodeDnsName(alloc, wire, &pos)? };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.target.len > 0) { unsafe { alloc.free(_.target); } _.target = []; }
    }

    pub fn encode(alloc: std.mem.Allocator): ([]u8)! {
        let buf: std.ArrayList(u8) = std.ArrayList(u8).empty;
        errdefer buf.deinit(alloc);
        encodeDnsName(&buf, alloc, _.target)?;
        return buf.toOwnedSlice(alloc);
    }

    pub fn matches(other: []const u8): bool {
        return eqIgnoreCase(_.target, other);
    }
}

/// Construct reverse-DNS PTR lookup name (`4.3.2.1.in-addr.arpa.`) for an IPv4 address.
pub fn ipv4ToArpaName(alloc: std.mem.Allocator, ip: Ipv4Addr): ([]u8)! {
    return std.fmt.allocPrint(alloc, "{d}.{d}.{d}.{d}.in-addr.arpa.", .{
        ip.octets[3], ip.octets[2], ip.octets[1], ip.octets[0],
    });
}

/// Construct reverse-DNS nibble PTR lookup name (`...ip6.arpa.`) for an IPv6 address.
pub fn ipv6ToArpaName(alloc: std.mem.Allocator, ip: Ipv6Addr): ([]u8)! {
    const hex = "0123456789abcdef";
    let out: std.ArrayList(u8) = std.ArrayList(u8).empty;
    errdefer out.deinit(alloc);
    let idx: usize = 16;
    while (idx > 0) {
        idx -= 1;
        const b = ip.bytes[idx];
        const lo: usize = @intCast(b & 0x0f);
        const hi: usize = @intCast((b >> 4) & 0x0f);
        out.append(alloc, hex[lo])?;
        out.append(alloc, '.')?;
        out.append(alloc, hex[hi])?;
        out.append(alloc, '.')?;
    }
    out.appendSlice(alloc, "ip6.arpa.")?;
    return out.toOwnedSlice(alloc);
}

/// Compute the parent zone name of a DNS FQDN (`a.b.example.com.` -> `b.example.com.`, `com.` -> `.`, `.` -> `null`).
pub fn parentDnsZone(alloc: std.mem.Allocator, fqdn: []const u8): ([]u8)?! {
    const trimmed = std.mem.trimEnd(u8, fqdn, ".");
    if (trimmed.len == 0) return null;
    if (dot := std.mem.indexOfScalar(u8, trimmed, '.')) {
        return std.fmt.allocPrint(alloc, "{s}.", .{trimmed[dot + 1 ..]})?;
    }
    return unsafe { alloc.dupe(u8, ".") }?;
}

/// Count the number of DNS labels in an FQDN (excluding root `.`, e.g. `www.example.com.` -> 3).
pub fn countDnsLabels(fqdn: []const u8): u8 {
    const trimmed = std.mem.trimEnd(u8, fqdn, ".");
    if (trimmed.len == 0) return 0;
    let count: u8 = 1;
    for (c of trimmed) {
        if (c == '.') count += 1;
    }
    return count;
}

/// Check if `child` is a subdomain of (or equal to) `zone`.
pub fn isSubdomainOf(child: []const u8, zone: []const u8): bool {
    const c = std.mem.trimEnd(u8, child, ".");
    const z = std.mem.trimEnd(u8, zone, ".");
    if (z.len == 0) return true; // root zone contains everything
    if (eqIgnoreCase(c, z)) return true;
    if (c.len <= z.len) return false;
    const prefix_len = c.len - z.len;
    return c[prefix_len - 1] == '.' && eqIgnoreCase(c[prefix_len..], z);
}
