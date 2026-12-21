// Stateful RTNetlink cache tracking live interfaces, addresses, and routes from RTM_NEW*/RTM_DEL* events.
const std = @import("std");
import {
    Ifa,
    Iff,
    Ifla,
    RtAddrFamily,
    Rta,
    Rtm,
} from "./consts_rtnl.cp";
import { Nlmsghdr } from "./nl.cp";
import { Ifaddrmsg, Ifinfomsg, Rtmsg } from "./rtnl.cp";
import { NeliErr } from "./types.cp";

/// Cached network interface record derived from `RTM_NEWLINK`.
pub struct CachedLink {
    allocator: std.mem.Allocator;
    ifindex: i32;
    name: []u8;
    mtu: u32;
    flags: u32;
    mac: [6]u8;
    has_mac: bool;

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.name); }
    }

    pub fn isUp(): bool {
        return (_.flags & Iff.UP) != 0;
    }

    pub fn isRunning(): bool {
        return (_.flags & Iff.RUNNING) != 0;
    }

    pub fn isLoopback(): bool {
        return (_.flags & Iff.LOOPBACK) != 0;
    }
}

/// Cached IPv4/IPv6 interface address record derived from `RTM_NEWADDR`.
pub struct CachedAddr {
    ifindex: u32;
    family: u8;
    prefix_len: u8;
    scope: u8;
    addr_bytes: [16]u8;
    addr_len: u8;

    pub fn isV4(): bool {
        return _.family == RtAddrFamily.INET && _.addr_len == 4;
    }

    pub fn isV6(): bool {
        return _.family == RtAddrFamily.INET6 && _.addr_len == 16;
    }

    pub fn eqlKey(other: CachedAddr): bool {
        if (_.ifindex != other.ifindex || _.family != other.family || _.prefix_len != other.prefix_len || _.addr_len != other.addr_len) {
            return false;
        }
        return std.mem.eql(u8, _.addr_bytes[0.._.addr_len], other.addr_bytes[0..other.addr_len]);
    }
}

/// Cached routing entry derived from `RTM_NEWROUTE`.
pub struct CachedRoute {
    family: u8;
    dst_len: u8;
    table: u32;
    protocol: u8;
    scope: u8;
    route_type: u8;
    dst_bytes: [16]u8;
    dst_bytes_len: u8;
    gw_bytes: [16]u8;
    gw_bytes_len: u8;
    oif: u32?;
    priority: u32?;

    pub fn isDefaultRoute(): bool {
        return _.dst_len == 0;
    }
}

/// In-memory RTNetlink state cache synchronized by applying `Nlmsghdr` updates.
pub struct RtnlStateCache {
    allocator: std.mem.Allocator;
    links: std.ArrayListUnmanaged(CachedLink);
    addrs: std.ArrayListUnmanaged(CachedAddr);
    routes: std.ArrayListUnmanaged(CachedRoute);
    events_applied: u64;

    pub static fn init(allocator: std.mem.Allocator): RtnlStateCache {
        return .{
            .allocator = allocator,
            .links = .empty,
            .addrs = .empty,
            .routes = .empty,
            .events_applied = 0,
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.links.items.len) {
            _.links.items[i].deinit();
            i += 1;
        }
        _.links.deinit(_.allocator);
        _.addrs.deinit(_.allocator);
        _.routes.deinit(_.allocator);
    }

    pub fn linkCount(): usize {
        return _.links.items.len;
    }

    pub fn addrCount(): usize {
        return _.addrs.items.len;
    }

    pub fn routeCount(): usize {
        return _.routes.items.len;
    }

    pub fn findLinkByIndex(ifindex: i32): CachedLink? {
        let i: usize = 0;
        while (i < _.links.items.len) {
            if (_.links.items[i].ifindex == ifindex) return _.links.items[i];
            i += 1;
        }
        return null;
    }

    pub fn findLinkByName(name: []const u8): CachedLink? {
        let i: usize = 0;
        while (i < _.links.items.len) {
            if (std.mem.eql(u8, _.links.items[i].name, name)) return _.links.items[i];
            i += 1;
        }
        return null;
    }

    /// Apply a single RTNetlink `Nlmsghdr` (`RTM_NEWLINK`, `RTM_DELLINK`, `RTM_NEWADDR`, `RTM_DELADDR`, `RTM_NEWROUTE`).
    pub fn applyMessage(*_, msg: *const Nlmsghdr): void! {
        const body = msg.nl_payload.payloadSlice() orelse return;

        switch (msg.nl_type) {
            Rtm.NEWLINK => {
                let info = try Ifinfomsg.deserialize(_.allocator, body);
                defer info.deinit();

                const name_str = info.rtattrs.getString(Ifla.IFNAME) orelse "";
                const mtu = (try info.rtattrs.getU32(Ifla.MTU)) orelse 1500;
                let mac: [6]u8 = [0, 0, 0, 0, 0, 0];
                let has_mac = false;
                if (ma := info.rtattrs.find(Ifla.ADDRESS)) {
                    const mb = ma.payloadBytes();
                    if (mb.len >= 6) {
                        @memcpy(&mac, mb[0..6]);
                        has_mac = true;
                    }
                }

                // Update existing or append new link.
                let i: usize = 0;
                while (i < _.links.items.len) {
                    if (_.links.items[i].ifindex == info.ifi_index) {
                        if (name_str.len > 0) {
                            const ndup = try unsafe { _.allocator.dupe(u8, name_str) };
                            unsafe { _.allocator.free(_.links.items[i].name); }
                            _.links.items[i].name = ndup;
                        }
                        _.links.items[i].mtu = mtu;
                        _.links.items[i].flags = info.ifi_flags;
                        if (has_mac) {
                            _.links.items[i].mac = mac;
                            _.links.items[i].has_mac = true;
                        }
                        _.events_applied += 1;
                        return;
                    }
                    i += 1;
                }

                try _.links.append(_.allocator, .{
                    .allocator = _.allocator,
                    .ifindex = info.ifi_index,
                    .name = try unsafe { _.allocator.dupe(u8, name_str) },
                    .mtu = mtu,
                    .flags = info.ifi_flags,
                    .mac = mac,
                    .has_mac = has_mac,
                });
                _.events_applied += 1;
            },
            Rtm.DELLINK => {
                let info = try Ifinfomsg.deserialize(_.allocator, body);
                defer info.deinit();
                let i: usize = 0;
                while (i < _.links.items.len) {
                    if (_.links.items[i].ifindex == info.ifi_index) {
                        let rem = _.links.swapRemove(i);
                        rem.deinit();
                        _.events_applied += 1;
                        return;
                    }
                    i += 1;
                }
            },
            Rtm.NEWADDR => {
                let info = try Ifaddrmsg.deserialize(_.allocator, body);
                defer info.deinit();

                let rec = CachedAddr{
                    .ifindex = info.ifa_index,
                    .family = info.ifa_family,
                    .prefix_len = info.ifa_prefixlen,
                    .scope = info.ifa_scope,
                    .addr_bytes = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0],
                    .addr_len = 0,
                };
                if (aa := info.rtattrs.find(Ifa.LOCAL) orelse info.rtattrs.find(Ifa.ADDRESS)) {
                    const ab = aa.payloadBytes();
                    const n = @min(ab.len, 16);
                    @memcpy(rec.addr_bytes[0..n], ab[0..n]);
                    rec.addr_len = @intCast(n);
                }

                let i: usize = 0;
                while (i < _.addrs.items.len) {
                    if (_.addrs.items[i].eqlKey(rec)) {
                        _.addrs.items[i] = rec;
                        _.events_applied += 1;
                        return;
                    }
                    i += 1;
                }
                try _.addrs.append(_.allocator, rec);
                _.events_applied += 1;
            },
            Rtm.DELADDR => {
                let info = try Ifaddrmsg.deserialize(_.allocator, body);
                defer info.deinit();
                let probe = CachedAddr{
                    .ifindex = info.ifa_index,
                    .family = info.ifa_family,
                    .prefix_len = info.ifa_prefixlen,
                    .scope = info.ifa_scope,
                    .addr_bytes = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0],
                    .addr_len = 0,
                };
                if (aa := info.rtattrs.find(Ifa.LOCAL) orelse info.rtattrs.find(Ifa.ADDRESS)) {
                    const ab = aa.payloadBytes();
                    const n = @min(ab.len, 16);
                    @memcpy(probe.addr_bytes[0..n], ab[0..n]);
                    probe.addr_len = @intCast(n);
                }
                let i: usize = 0;
                while (i < _.addrs.items.len) {
                    if (_.addrs.items[i].eqlKey(probe)) {
                        * = _.addrs.swapRemove(i);
                        _.events_applied += 1;
                        return;
                    }
                    i += 1;
                }
            },
            Rtm.NEWROUTE => {
                let info = try Rtmsg.deserialize(_.allocator, body);
                defer info.deinit();

                const table_id = (try info.rtattrs.getU32(Rta.TABLE)) orelse @as(u32, info.rtm_table);
                let route = CachedRoute{
                    .family = info.rtm_family,
                    .dst_len = info.rtm_dst_len,
                    .table = table_id,
                    .protocol = info.rtm_protocol,
                    .scope = info.rtm_scope,
                    .route_type = info.rtm_type,
                    .dst_bytes = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0],
                    .dst_bytes_len = 0,
                    .gw_bytes = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0],
                    .gw_bytes_len = 0,
                    .oif = try info.rtattrs.getU32(Rta.OIF),
                    .priority = try info.rtattrs.getU32(Rta.PRIORITY),
                };
                if (da := info.rtattrs.find(Rta.DST)) {
                    const db = da.payloadBytes();
                    const n = @min(db.len, 16);
                    @memcpy(route.dst_bytes[0..n], db[0..n]);
                    route.dst_bytes_len = @intCast(n);
                }
                if (ga := info.rtattrs.find(Rta.GATEWAY)) {
                    const gb = ga.payloadBytes();
                    const n = @min(gb.len, 16);
                    @memcpy(route.gw_bytes[0..n], gb[0..n]);
                    route.gw_bytes_len = @intCast(n);
                }
                try _.routes.append(_.allocator, route);
                _.events_applied += 1;
            },
            else => {},
        }
    }
}
