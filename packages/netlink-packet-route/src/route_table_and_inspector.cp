// High-level RTNetlink RoutingTable (longest-prefix match), LinkTable, and diagnostic message inspector.
const std = @import("std");
import {
    AddressFamily,
    RTM_DELADDR,
    RTM_DELLINK,
    RTM_DELNEIGH,
    RTM_DELROUTE,
    RTM_GETADDR,
    RTM_GETLINK,
    RTM_GETNEIGH,
    RTM_GETROUTE,
    RTM_NEWADDR,
    RTM_NEWLINK,
    RTM_NEWNEIGH,
    RTM_NEWROUTE,
    RTM_SETLINK,
    RouteDecodeErr,
    RouteIpAddr,
    findRawNla,
    readCStringSafe,
    readU32LeSafe,
} from "./common.cp";
import { AddressMessage } from "./address.cp";
import { LinkMessage, RouteMessage, RouteNetlinkMessage, TcMessage } from "./message.cp";
import { LinkFlags, LinkLayerType } from "./link_flags_and_layers.cp";
import { RouteProtocolKind, RouteScopeKind, RouteTypeKind } from "./route_and_tc_enums.cp";

/// Map an `RTM_*` message type ID to its canonical kernel macro name.
pub fn rtmMessageTypeName(msg_type: u16): []const u8 {
    return switch (msg_type) {
        16 => "RTM_NEWLINK",
        17 => "RTM_DELLINK",
        18 => "RTM_GETLINK",
        19 => "RTM_SETLINK",
        20 => "RTM_NEWADDR",
        21 => "RTM_DELADDR",
        22 => "RTM_GETADDR",
        24 => "RTM_NEWROUTE",
        25 => "RTM_DELROUTE",
        26 => "RTM_GETROUTE",
        28 => "RTM_NEWNEIGH",
        29 => "RTM_DELNEIGH",
        30 => "RTM_GETNEIGH",
        32 => "RTM_NEWRULE",
        33 => "RTM_DELRULE",
        34 => "RTM_GETRULE",
        36 => "RTM_NEWQDISC",
        37 => "RTM_DELQDISC",
        38 => "RTM_GETQDISC",
        40 => "RTM_NEWTCLASS",
        41 => "RTM_DELTCLASS",
        42 => "RTM_GETTCLASS",
        44 => "RTM_NEWTFILTER",
        45 => "RTM_DELTFILTER",
        46 => "RTM_GETTFILTER",
        48 => "RTM_NEWACTION",
        49 => "RTM_DELACTION",
        50 => "RTM_GETACTION",
        52 => "RTM_NEWPREFIX",
        64 => "RTM_NEWNEIGHTBL",
        66 => "RTM_GETNEIGHTBL",
        67 => "RTM_SETNEIGHTBL",
        72 => "RTM_NEWADDRLABEL",
        73 => "RTM_DELADDRLABEL",
        74 => "RTM_GETADDRLABEL",
        88 => "RTM_NEWNSID",
        89 => "RTM_DELNSID",
        90 => "RTM_GETNSID",
        92 => "RTM_NEWSTATS",
        94 => "RTM_GETSTATS",
        100 => "RTM_NEWCHAIN",
        101 => "RTM_DELCHAIN",
        102 => "RTM_GETCHAIN",
        108 => "RTM_NEWLINKPROP",
        109 => "RTM_DELLINKPROP",
        else => "RTM_UNKNOWN",
    };
}

/// IPv4 RIB entry supporting longest-prefix-match lookup.
pub struct Ipv4RouteEntry {
    dst_ip: [4]u8 = [0, 0, 0, 0];
    prefix_len: u8 = 0;
    gateway: [4]u8 = [0, 0, 0, 0];
    has_gateway: bool = false;
    oif: u32 = 0;
    metric: u32 = 0;
    table: u32 = 254;
    protocol: RouteProtocolKind = .static_route;
    scope: RouteScopeKind = .universe;
    kind: RouteTypeKind = .unicast;

    pub fn dstU32(): u32 {
        return (@as(u32, _.dst_ip[0]) << 24) |
            (@as(u32, _.dst_ip[1]) << 16) |
            (@as(u32, _.dst_ip[2]) << 8) |
            @as(u32, _.dst_ip[3]);
    }

    pub fn maskU32(): u32 {
        if (_.prefix_len == 0) return 0;
        if (_.prefix_len >= 32) return 0xFFFF_FFFF;
        const shift: u5 = @intCast(32 - _.prefix_len);
        return (~@as(u32, 0)) << shift;
    }

    pub fn matchesIp(ip: [4]u8): bool {
        const target = (@as(u32, ip[0]) << 24) |
            (@as(u32, ip[1]) << 16) |
            (@as(u32, ip[2]) << 8) |
            @as(u32, ip[3]);
        const mask = _.maskU32();
        return (target & mask) == (_.dstU32() & mask);
    }

    pub fn isDefault(): bool {
        return _.prefix_len == 0;
    }

    /// Construct an `Ipv4RouteEntry` by extracting `RTA_DST`, `RTA_GATEWAY`, `RTA_OIF`, `RTA_PRIORITY`, `RTA_TABLE` from `RouteMessage`.
    pub static fn fromRouteMessage(msg: *const RouteMessage): Ipv4RouteEntry! {
        if (msg.header.address_family != .inet) {
            return RouteDecodeErr.InvalidAddressFamily;
        }
        let ent = Ipv4RouteEntry{
            .prefix_len = msg.header.destination_prefix_length,
            .table = @as(u32, msg.header.table),
            .protocol = RouteProtocolKind.fromRaw(msg.header.protocol),
            .scope = RouteScopeKind.fromRaw(msg.header.scope),
            .kind = RouteTypeKind.fromRaw(msg.header.kind),
        };
        // RTA_DST = 1, RTA_OIF = 4, RTA_GATEWAY = 5, RTA_PRIORITY = 6, RTA_TABLE = 15
        if (dst_nla := findRawNla(msg.attributes.items, 1)) {
            if (dst_nla.value.len >= 4) {
                @memcpy(&ent.dst_ip, dst_nla.value[0..4]);
            }
        }
        if (oif_nla := findRawNla(msg.attributes.items, 4)) {
            ent.oif = readU32LeSafe(oif_nla.value) catch 0;
        }
        if (gw_nla := findRawNla(msg.attributes.items, 5)) {
            if (gw_nla.value.len >= 4) {
                @memcpy(&ent.gateway, gw_nla.value[0..4]);
                ent.has_gateway = true;
            }
        }
        if (prio_nla := findRawNla(msg.attributes.items, 6)) {
            ent.metric = readU32LeSafe(prio_nla.value) catch 0;
        }
        if (tbl_nla := findRawNla(msg.attributes.items, 15)) {
            ent.table = readU32LeSafe(tbl_nla.value) catch ent.table;
        }
        return ent;
    }
}

/// In-memory IPv4 Routing Information Base (RIB) with longest-prefix-match and metric tie-breaking.
pub struct Ipv4RoutingTable {
    allocator: std.mem.Allocator;
    entries: std.ArrayListUnmanaged(Ipv4RouteEntry);

    pub static fn init(allocator: std.mem.Allocator): Ipv4RoutingTable {
        return .{ .allocator = allocator, .entries = .empty };
    }

    pub fn deinit(*_) {
        _.entries.deinit(_.allocator);
    }

    pub fn len(): usize {
        return _.entries.items.len;
    }

    pub fn isEmpty(): bool {
        return _.entries.items.len == 0;
    }

    pub fn addRoute(*_, entry: Ipv4RouteEntry): void! {
        try _.entries.append(_.allocator, entry);
    }

    pub fn ingestMessage(*_, msg: *const RouteMessage): void! {
        const entry = try Ipv4RouteEntry.fromRouteMessage(msg);
        try _.addRoute(entry);
    }

    /// Perform longest-prefix-match lookup for `dst_ip` in `table_id` (0 = any table).
    pub fn lookup(dst_ip: [4]u8, table_id: u32): Ipv4RouteEntry? {
        let best: Ipv4RouteEntry? = null;
        let i: usize = 0;
        while (i < _.entries.items.len) {
            const cur = _.entries.items[i];
            if (table_id != 0 && cur.table != table_id) {
                i += 1;
                continue;
            }
            if (cur.matchesIp(dst_ip)) {
                if (prev := best) {
                    if (cur.prefix_len > prev.prefix_len ||
                        (cur.prefix_len == prev.prefix_len && cur.metric < prev.metric))
                    {
                        best = cur;
                    }
                } else {
                    best = cur;
                }
            }
            i += 1;
        }
        return best;
    }

    pub fn removeByOif(*_, oif: u32): usize {
        let removed: usize = 0;
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (_.entries.items[i].oif == oif) {
                * = _.entries.swapRemove(i);
                removed += 1;
            } else {
                i += 1;
            }
        }
        return removed;
    }

    pub fn clear(*_) {
        _.entries.clearRetainingCapacity();
    }
}

/// Summary record for a network interface parsed from `LinkMessage`.
pub struct LinkSummary {
    allocator: std.mem.Allocator;
    index: u32;
    name: []u8;
    mtu: u32;
    flags: LinkFlags;
    layer_type: LinkLayerType;
    mac: [6]u8;
    has_mac: bool;

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.name); }
    }

    pub static fn fromLinkMessage(allocator: std.mem.Allocator, msg: *const LinkMessage): LinkSummary! {
        // IFLA_ADDRESS = 1, IFLA_IFNAME = 3, IFLA_MTU = 4
        let name_slice: []const u8 = "";
        if (nla := findRawNla(msg.attributes.items, 3)) {
            name_slice = readCStringSafe(nla.value);
        }
        let mtu: u32 = 1500;
        if (nla := findRawNla(msg.attributes.items, 4)) {
            mtu = readU32LeSafe(nla.value) catch 1500;
        }
        let mac: [6]u8 = [0, 0, 0, 0, 0, 0];
        let has_mac = false;
        if (nla := findRawNla(msg.attributes.items, 1)) {
            if (nla.value.len >= 6) {
                @memcpy(&mac, nla.value[0..6]);
                has_mac = true;
            }
        }
        return .{
            .allocator = allocator,
            .index = msg.header.index,
            .name = try unsafe { allocator.dupe(u8, name_slice) },
            .mtu = mtu,
            .flags = LinkFlags.fromBits(msg.header.flags),
            .layer_type = LinkLayerType.fromRaw(msg.header.link_layer_type),
            .mac = mac,
            .has_mac = has_mac,
        };
    }

    pub fn isUp(): bool {
        return _.flags.isUp();
    }

    pub fn isLoopback(): bool {
        return _.flags.isLoopback() || _.layer_type == .loopback;
    }
}

/// Format a human-readable diagnostic summary of any `RouteNetlinkMessage`.
pub fn formatRouteMessageSummaryAlloc(allocator: std.mem.Allocator, msg: *const RouteNetlinkMessage): ([]u8)! {
    const rtm_name = rtmMessageTypeName(msg.messageType());
    return switch (msg.*) {
        .new_link, .del_link, .get_link, .set_link, .new_link_prop, .del_link_prop => |m| std.fmt.allocPrint(
            allocator,
            "{s}(ifindex={d}, flags=0x{x}, attrs={d})",
            .{ rtm_name, m.header.index, m.header.flags, m.attributes.items.len },
        ),
        .new_address, .del_address, .get_address => |m| std.fmt.allocPrint(
            allocator,
            "{s}(ifindex={d}, family={s}, prefix=/{d}, attrs={d})",
            .{ rtm_name, m.header.index, m.header.family.name(), m.header.prefix_len, m.attributes.items.len },
        ),
        .new_route, .del_route, .get_route => |m| std.fmt.allocPrint(
            allocator,
            "{s}(family={s}, dst_len=/{d}, table={d}, attrs={d})",
            .{ rtm_name, m.header.address_family.name(), m.header.destination_prefix_length, m.header.table, m.attributes.items.len },
        ),
        .new_qdisc, .del_qdisc, .get_qdisc, .new_traffic_class, .del_traffic_class, .get_traffic_class, .new_traffic_filter, .del_traffic_filter, .get_traffic_filter, .new_traffic_chain, .del_traffic_chain, .get_traffic_chain => |m| std.fmt.allocPrint(
            allocator,
            "{s}(ifindex={d}, handle={x}:{x}, attrs={d})",
            .{ rtm_name, m.header.index, m.header.handle.major, m.header.handle.minor, m.attributes.items.len },
        ),
        else => std.fmt.allocPrint(allocator, "{s}(type={d})", .{ rtm_name, msg.messageType() }),
    };
}

/// Count the total number of attributes carried by a `RouteNetlinkMessage`.
pub fn routeMessageAttrCount(msg: *const RouteNetlinkMessage): usize {
    return switch (msg.*) {
        .new_link, .del_link, .get_link, .set_link, .new_link_prop, .del_link_prop => |m| m.attributes.items.len,
        .new_address, .del_address, .get_address => |m| m.attributes.items.len,
        .new_address_label, .del_address_label, .get_address_label => |m| m.attributes.items.len,
        .new_route, .del_route, .get_route => |m| m.attributes.items.len,
        .new_neighbour, .del_neighbour, .get_neighbour => |m| m.attributes.items.len,
        .new_neighbour_table, .get_neighbour_table, .set_neighbour_table => |m| m.attributes.items.len,
        .new_rule, .del_rule, .get_rule => |m| m.attributes.items.len,
        .new_qdisc, .del_qdisc, .get_qdisc, .new_traffic_class, .del_traffic_class, .get_traffic_class, .new_traffic_filter, .del_traffic_filter, .get_traffic_filter, .new_traffic_chain, .del_traffic_chain, .get_traffic_chain => |m| m.attributes.items.len,
        .new_traffic_action, .del_traffic_action, .get_traffic_action => |m| m.attributes.items.len,
        .new_prefix => |m| m.attributes.items.len,
        .new_nsid, .del_nsid, .get_nsid => |m| m.attributes.items.len,
        .new_stats, .get_stats => |m| m.attributes.items.len,
    };
}

/// Check whether a `RouteNetlinkMessage` is a link-layer message.
pub fn isLinkMessage(msg: *const RouteNetlinkMessage): bool {
    return switch (msg.*) {
        .new_link, .del_link, .get_link, .set_link, .new_link_prop, .del_link_prop => true,
        else => false,
    };
}

/// Check whether a `RouteNetlinkMessage` is an IP address message.
pub fn isAddressMessage(msg: *const RouteNetlinkMessage): bool {
    return switch (msg.*) {
        .new_address, .del_address, .get_address => true,
        else => false,
    };
}

/// Check whether a `RouteNetlinkMessage` is a routing table message.
pub fn isRouteMessage(msg: *const RouteNetlinkMessage): bool {
    return switch (msg.*) {
        .new_route, .del_route, .get_route => true,
        else => false,
    };
}

/// Check whether a `RouteNetlinkMessage` is a traffic control message.
pub fn isTcMessage(msg: *const RouteNetlinkMessage): bool {
    return switch (msg.*) {
        .new_qdisc, .del_qdisc, .get_qdisc, .new_traffic_class, .del_traffic_class, .get_traffic_class, .new_traffic_filter, .del_traffic_filter, .get_traffic_filter, .new_traffic_chain, .del_traffic_chain, .get_traffic_chain, .new_traffic_action, .del_traffic_action, .get_traffic_action => true,
        else => false,
    };
}

/// Format an IPv4 4-byte address as dotted decimal.
pub fn formatIpv4Alloc(allocator: std.mem.Allocator, ip: [4]u8): ([]u8)! {
    return std.fmt.allocPrint(allocator, "{d}.{d}.{d}.{d}", .{ ip[0], ip[1], ip[2], ip[3] });
}

/// Format a `RouteIpAddr` (IPv4 or IPv6) as a string.
pub fn formatRouteIpAlloc(allocator: std.mem.Allocator, ip: RouteIpAddr): ([]u8)! {
    return switch (ip) {
        .v4 => |a| formatIpv4Alloc(allocator, a),
        .v6 => |a| std.fmt.allocPrint(
            allocator,
            "{x:0>2}{x:0>2}:{x:0>2}{x:0>2}:{x:0>2}{x:0>2}:{x:0>2}{x:0>2}:{x:0>2}{x:0>2}:{x:0>2}{x:0>2}:{x:0>2}{x:0>2}:{x:0>2}{x:0>2}",
            .{
                a[0], a[1], a[2], a[3], a[4], a[5], a[6], a[7],
                a[8], a[9], a[10], a[11], a[12], a[13], a[14], a[15],
            },
        ),
    };
}

/// Parse a dotted-decimal IPv4 string into `[4]u8`.
pub fn parseIpv4Bytes(text: []const u8): [4]u8! {
    let out: [4]u8 = [0, 0, 0, 0];
    let idx: usize = 0;
    let start: usize = 0;
    let i: usize = 0;
    while (i <= text.len) {
        if (i == text.len || text[i] == '.') {
            if (idx >= 4 || i == start) return RouteDecodeErr.InvalidIpAddress;
            out[idx] = std.fmt.parseInt(u8, text[start..i], 10) catch return RouteDecodeErr.InvalidIpAddress;
            idx += 1;
            start = i + 1;
        }
        i += 1;
    }
    if (idx != 4) return RouteDecodeErr.InvalidIpAddress;
    return out;
}

/// Parse an IPv4 CIDR string `"a.b.c.d/prefix"` into `(ip, prefix_len)`.
pub struct Ipv4Cidr {
    ip: [4]u8;
    prefix_len: u8;
}

pub fn parseIpv4Cidr(text: []const u8): Ipv4Cidr! {
    const slash = std.mem.indexOfScalar(u8, text, '/') orelse return RouteDecodeErr.InvalidIpAddress;
    const ip = try parseIpv4Bytes(text[0..slash]);
    const plen = std.fmt.parseInt(u8, text[slash + 1..], 10) catch return RouteDecodeErr.InvalidIpAddress;
    if (plen > 32) return RouteDecodeErr.InvalidIpAddress;
    return .{ .ip = ip, .prefix_len = plen };
}

/// Build an IPv4 `Ipv4RouteEntry` directly from a CIDR string, gateway string, and outgoing interface index.
pub fn makeStaticIpv4Route(cidr: []const u8, gateway: ([]const u8)?, oif: u32, metric: u32): Ipv4RouteEntry! {
    const parsed = try parseIpv4Cidr(cidr);
    let gw: [4]u8 = [0, 0, 0, 0];
    let has_gw = false;
    if (g := gateway) {
        gw = try parseIpv4Bytes(g);
        has_gw = true;
    }
    return .{
        .dst_ip = parsed.ip,
        .prefix_len = parsed.prefix_len,
        .gateway = gw,
        .has_gateway = has_gw,
        .oif = oif,
        .metric = metric,
        .table = 254,
        .protocol = .static_route,
        .scope = .universe,
        .kind = .unicast,
    };
}

/// Check if an IPv4 address is in `127.0.0.0/8`.
pub fn isIpv4Loopback(ip: [4]u8): bool {
    return ip[0] == 127;
}

/// Check if an IPv4 address is RFC 1918 private (`10/8`, `172.16/12`, `192.168/16`).
pub fn isIpv4Private(ip: [4]u8): bool {
    if (ip[0] == 10) return true;
    if (ip[0] == 172 && ip[1] >= 16 && ip[1] <= 31) return true;
    if (ip[0] == 192 && ip[1] == 168) return true;
    return false;
}

/// Check if an IPv4 address is link-local (`169.254.0.0/16`).
pub fn isIpv4LinkLocal(ip: [4]u8): bool {
    return ip[0] == 169 && ip[1] == 254;
}

/// Check if an IPv4 address is multicast (`224.0.0.0/4`).
pub fn isIpv4Multicast(ip: [4]u8): bool {
    return ip[0] >= 224 && ip[0] <= 239;
}

/// Check if a 6-byte MAC address is broadcast (`ff:ff:ff:ff:ff:ff`).
pub fn isMacBroadcast(mac: [6]u8): bool {
    return mac[0] == 0xFF && mac[1] == 0xFF && mac[2] == 0xFF &&
        mac[3] == 0xFF && mac[4] == 0xFF && mac[5] == 0xFF;
}

/// Check if a 6-byte MAC address is multicast (LSB of first octet is 1).
pub fn isMacMulticast(mac: [6]u8): bool {
    return (mac[0] & 0x01) != 0;
}

/// Check if a 6-byte MAC address is locally administered (bit 1 of first octet is 1).
pub fn isMacLocallyAdministered(mac: [6]u8): bool {
    return (mac[0] & 0x02) != 0;
}

/// Check if a 6-byte MAC address is all zeros.
pub fn isMacZero(mac: [6]u8): bool {
    return mac[0] == 0 && mac[1] == 0 && mac[2] == 0 &&
        mac[3] == 0 && mac[4] == 0 && mac[5] == 0;
}

/// Count how many bits are set in a 32-bit netmask (or null if non-contiguous).
pub fn ipv4MaskToPrefixLen(mask: [4]u8): u8? {
    const bits: u32 = (@as(u32, mask[0]) << 24) |
        (@as(u32, mask[1]) << 16) |
        (@as(u32, mask[2]) << 8) |
        @as(u32, mask[3]);
    const inv = ~bits;
    // Valid contiguous mask has inv & (inv + 1) == 0
    if ((inv & (inv +% 1)) != 0) {
        return null;
    }
    return @intCast(@popCount(bits));
}

/// Convert a prefix length (`0..=32`) to a 4-byte IPv4 netmask.
pub fn prefixLenToIpv4Mask(prefix_len: u8): [4]u8! {
    if (prefix_len > 32) return RouteDecodeErr.InvalidIpAddress;
    const bits: u32 = if (prefix_len == 0)
        0
    else if (prefix_len == 32)
        0xFFFF_FFFF
    else
        (~@as(u32, 0)) << @as(u5, @intCast(32 - prefix_len));
    return [
        @intCast((bits >> 24) & 0xFF),
        @intCast((bits >> 16) & 0xFF),
        @intCast((bits >> 8) & 0xFF),
        @intCast(bits & 0xFF),
    ];
}
