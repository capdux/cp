// IPv4 CIDR subnet allocator, container DNS alias resolver, and multi-network manager.

const std = @import("std");
import { strEq } from "cap:ascii";
import { OwnedBytes, ManagedVec } from "cap:col";
import { TcErr } from "./error.cp";

fn dupeBytes(alloc: std.mem.Allocator, s: []const u8): ([]u8)! {
    let b = OwnedBytes.fromSlice(alloc, s)?;
    return b.toOwnedSlice();
}

fn freeBytes(alloc: std.mem.Allocator, s: []u8) {
    if (s.len == 0) return;
    let b = OwnedBytes{ alloc: alloc, buf: s, len: s.len, items: s };
    b.deinit();
}

/// Parsed IPv4 CIDR block (e.g. `172.20.0.0/16`) supporting sequential host IP allocation.
pub struct Ipv4Cidr {
    network_u32: u32 = 0,
    prefix_len: u8 = 24,
    next_host_offset: u32 = 2,

    pub static fn parse(spec: []const u8): Ipv4Cidr! {
        const slash = std.mem.indexOfScalar(u8, spec, '/') orelse return TcErr.NetworkError;
        const ip_str = spec[0..slash];
        const pfx = std.fmt.parseInt(u8, spec[slash + 1 ..], 10) catch return TcErr.NetworkError;
        if (pfx > 30) return TcErr.NetworkError;

        let parts: [4]u32 = std.mem.zeroes([4]u32);
        let idx: usize = 0;
        let pos: usize = 0;
        while (pos < ip_str.len && idx < 4) {
            let end = pos;
            while (end < ip_str.len && ip_str[end] != '.') : (end += 1) {}
            const oct = std.fmt.parseInt(u32, ip_str[pos..end], 10) catch return TcErr.NetworkError;
            if (oct > 255) return TcErr.NetworkError;
            parts[idx] = oct;
            idx += 1;
            pos = if (end < ip_str.len) end + 1 else ip_str.len;
        }
        if (idx != 4) return TcErr.NetworkError;

        const raw_ip: u32 = (parts[0] << 24) | (parts[1] << 16) | (parts[2] << 8) | parts[3];
        const shift: u5 = @intCast(32 - pfx);
        const mask: u32 = if (pfx == 0) 0 else (@as(u32, 0xFFFFFFFF) << shift);
        return Ipv4Cidr{
            network_u32: raw_ip & mask,
            prefix_len: pfx,
            next_host_offset: 2, // .1 reserved for gateway
        };
    }

    pub fn gatewayIp(alloc: std.mem.Allocator): ([]u8)! {
        return formatIpv4(alloc, _.network_u32 + 1);
    }

    pub fn allocateNextIp(*_, alloc: std.mem.Allocator): ([]u8)! {
        const host_bits: u5 = @intCast(32 - _.prefix_len);
        const max_hosts: u32 = (@as(u32, 1) << host_bits) - 1;
        if (_.next_host_offset >= max_hosts) return TcErr.NetworkError;
        const ip = _.network_u32 + _.next_host_offset;
        _.next_host_offset += 1;
        return formatIpv4(alloc, ip);
    }

    pub fn containsIp(ip_u32: u32): bool {
        const shift: u5 = @intCast(32 - _.prefix_len);
        const mask: u32 = if (_.prefix_len == 0) 0 else (@as(u32, 0xFFFFFFFF) << shift);
        return (ip_u32 & mask) == _.network_u32;
    }
}

fn formatIpv4(alloc: std.mem.Allocator, ip: u32): ([]u8)! {
    return std.fmt.allocPrint(alloc, "{d}.{d}.{d}.{d}", .{
        (ip >> 24) & 0xff,
        (ip >> 16) & 0xff,
        (ip >> 8) & 0xff,
        ip & 0xff,
    });
}

/// DNS alias mapping inside a Docker bridge network (`alias -> container IP`).
pub struct DnsAliasEntry {
    network_name: []u8 = [],
    alias: []u8 = [],
    container_id: []u8 = [],
    ip_address: []u8 = [],

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.network_name.len > 0) freeBytes(alloc, _.network_name);
        if (_.alias.len > 0) freeBytes(alloc, _.alias);
        if (_.container_id.len > 0) freeBytes(alloc, _.container_id);
        if (_.ip_address.len > 0) freeBytes(alloc, _.ip_address);
    }
}

/// Embedded Docker bridge DNS table resolving container names and network aliases.
pub struct NetworkDnsTable {
    entries: ManagedVec<DnsAliasEntry> = ManagedVec<DnsAliasEntry>.init(std.heap.page_allocator),

    pub static fn init(): NetworkDnsTable { return NetworkDnsTable{}; }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*e of _.entries.items) e.deinit(alloc);
        _.entries.deinit();
    }

    pub fn registerAlias(*_, alloc: std.mem.Allocator, net_name: []const u8, alias: []const u8, cid: []const u8, ip: []const u8): !void {
        const nn = dupeBytes(alloc, net_name)?;
        errdefer freeBytes(alloc, nn);
        const al = dupeBytes(alloc, alias)?;
        errdefer freeBytes(alloc, al);
        const c = dupeBytes(alloc, cid)?;
        errdefer freeBytes(alloc, c);
        if (_.entries.buf.len == 0) _.entries.alloc = alloc;
        _.entries.push(DnsAliasEntry{
            network_name: nn,
            alias: al,
            container_id: c,
            ip_address: dupeBytes(alloc, ip)?,
        })?;
    }

    pub fn resolve(net_name: []const u8, alias: []const u8): ([]const u8)? {
        for (e of _.entries.items) {
            if (strEq(e.network_name, net_name) && strEq(e.alias, alias)) {
                return e.ip_address;
            }
        }
        return null;
    }

    pub fn removeContainer(*_, alloc: std.mem.Allocator, cid: []const u8): usize {
        let write_idx: usize = 0;
        let removed: usize = 0;
        for (i of 0.._.entries.items.len) {
            if (strEq(_.entries.items[i].container_id, cid)) {
                let dead = _.entries.items[i];
                dead.deinit(alloc);
                removed += 1;
            } else {
                _.entries.items[write_idx] = _.entries.items[i];
                write_idx += 1;
            }
        }
        _.entries.truncate(write_idx);
        return removed;
    }

    pub fn count(): usize {
        return _.entries.items.len;
    }
}
