// RTNetlink AF_SPEC (IPv4/IPv6 DevConf, Inet6Stats, CacheInfo) constants and codec.
const std = @import("std");
import {
    RawRouteNla,
    RouteDecodeErr,
    RouteWireBuf,
    findRawNla,
    freeRawNlas,
    parseRawNlas,
    readCStringSafe,
    readI32LeSafe,
    readU16LeSafe,
    readU32LeSafe,
    readU64LeSafe,
} from "./common.cp";

pub const AfSpecConsts = struct {
    pub const IFLA_AF_SPEC: u16 = 26;
    pub const ARPHRD_MCTP: u16 = 290;
    pub const IFLA_INET_CONF: u16 = 1;
    pub const IPV4_DEVCONF_FORWARDING: u16 = 1;
    pub const IPV4_DEVCONF_MC_FORWARDING: u16 = 2;
    pub const IPV4_DEVCONF_PROXY_ARP: u16 = 3;
    pub const IPV4_DEVCONF_ACCEPT_REDIRECTS: u16 = 4;
    pub const IPV4_DEVCONF_SECURE_REDIRECTS: u16 = 5;
    pub const IPV4_DEVCONF_SEND_REDIRECTS: u16 = 6;
    pub const IPV4_DEVCONF_SHARED_MEDIA: u16 = 7;
    pub const IPV4_DEVCONF_RP_FILTER: u16 = 8;
    pub const IPV4_DEVCONF_ACCEPT_SOURCE_ROUTE: u16 = 9;
    pub const IPV4_DEVCONF_BOOTP_RELAY: u16 = 10;
    pub const IPV4_DEVCONF_LOG_MARTIANS: u16 = 11;
    pub const IPV4_DEVCONF_TAG: u16 = 12;
    pub const IPV4_DEVCONF_ARPFILTER: u16 = 13;
    pub const IPV4_DEVCONF_MEDIUM_ID: u16 = 14;
    pub const IPV4_DEVCONF_NOPOLICY: u16 = 16;
    pub const IPV4_DEVCONF_FORCE_IGMP_VERSION: u16 = 17;
    pub const IPV4_DEVCONF_ARP_ANNOUNCE: u16 = 18;
    pub const IPV4_DEVCONF_ARP_IGNORE: u16 = 19;
    pub const IPV4_DEVCONF_PROMOTE_SECONDARIES: u16 = 20;
    pub const IPV4_DEVCONF_ARP_ACCEPT: u16 = 21;
    pub const IPV4_DEVCONF_ARP_NOTIFY: u16 = 22;
    pub const IPV4_DEVCONF_ACCEPT_LOCAL: u16 = 23;
    pub const IPV4_DEVCONF_SRC_VMARK: u16 = 24;
    pub const IPV4_DEVCONF_ROUTE_LOCALNET: u16 = 26;
    pub const IPV4_DEVCONF_IGNORE_ROUTES_WITH_LINKDOWN: u16 = 29;
    pub const IPV4_DEVCONF_DROP_UNICAST_IN_L2_MULTICAST: u16 = 30;
    pub const IPV4_DEVCONF_DROP_GRATUITOUS_ARP: u16 = 31;
    pub const IPV4_DEVCONF_BC_FORWARDING: u16 = 32;
    pub const IPV4_DEVCONF_ARP_EVICT_NOCARRIER: u16 = 33;
    pub const IFLA_INET6_FLAGS: u16 = 1;
    pub const IFLA_INET6_CONF: u16 = 2;
    pub const IFLA_INET6_STATS: u16 = 3;
    pub const IFLA_INET6_CACHEINFO: u16 = 5;
    pub const IFLA_INET6_ICMP6STATS: u16 = 6;
    pub const IFLA_INET6_TOKEN: u16 = 7;
    pub const IFLA_INET6_ADDR_GEN_MODE: u16 = 8;
    pub const IFLA_INET6_RA_MTU: u16 = 9;
    pub const LINK_INET6_CACHE_INFO_LEN: usize = 16;
    pub const IFLA_MCTP_NET: u16 = 1;
    pub const IFLA_MCTP_PHYS_BINDING: u16 = 2;
    pub const MCTP_PHYS_BINDING_SMBUS: u8 = 0x01;
    pub const MCTP_PHYS_BINDING_PCIE_VDM: u8 = 0x02;
    pub const MCTP_PHYS_BINDING_USB: u8 = 0x03;
    pub const MCTP_PHYS_BINDING_KCS: u8 = 0x04;
    pub const MCTP_PHYS_BINDING_SERIAL: u8 = 0x05;
    pub const MCTP_PHYS_BINDING_I3C: u8 = 0x06;
    pub const MCTP_PHYS_BINDING_MMBI: u8 = 0x07;
    pub const MCTP_PHYS_BINDING_PCC: u8 = 0x08;
    pub const MCTP_PHYS_BINDING_UCIE: u8 = 0x09;
    pub const MCTP_PHYS_BINDING_VENDOR: u8 = 0xFF;

    pub fn nameOf(val: u16): []const u8 {
        return switch (val) {
            IFLA_AF_SPEC => "IFLA_AF_SPEC",
            ARPHRD_MCTP => "ARPHRD_MCTP",
            IFLA_INET_CONF => "IFLA_INET_CONF",
            IPV4_DEVCONF_MC_FORWARDING => "IPV4_DEVCONF_MC_FORWARDING",
            IPV4_DEVCONF_PROXY_ARP => "IPV4_DEVCONF_PROXY_ARP",
            IPV4_DEVCONF_ACCEPT_REDIRECTS => "IPV4_DEVCONF_ACCEPT_REDIRECTS",
            IPV4_DEVCONF_SECURE_REDIRECTS => "IPV4_DEVCONF_SECURE_REDIRECTS",
            IPV4_DEVCONF_SEND_REDIRECTS => "IPV4_DEVCONF_SEND_REDIRECTS",
            IPV4_DEVCONF_SHARED_MEDIA => "IPV4_DEVCONF_SHARED_MEDIA",
            IPV4_DEVCONF_RP_FILTER => "IPV4_DEVCONF_RP_FILTER",
            IPV4_DEVCONF_ACCEPT_SOURCE_ROUTE => "IPV4_DEVCONF_ACCEPT_SOURCE_ROUTE",
            IPV4_DEVCONF_BOOTP_RELAY => "IPV4_DEVCONF_BOOTP_RELAY",
            IPV4_DEVCONF_LOG_MARTIANS => "IPV4_DEVCONF_LOG_MARTIANS",
            IPV4_DEVCONF_TAG => "IPV4_DEVCONF_TAG",
            IPV4_DEVCONF_ARPFILTER => "IPV4_DEVCONF_ARPFILTER",
            IPV4_DEVCONF_MEDIUM_ID => "IPV4_DEVCONF_MEDIUM_ID",
            IPV4_DEVCONF_NOPOLICY => "IPV4_DEVCONF_NOPOLICY",
            IPV4_DEVCONF_FORCE_IGMP_VERSION => "IPV4_DEVCONF_FORCE_IGMP_VERSION",
            IPV4_DEVCONF_ARP_ANNOUNCE => "IPV4_DEVCONF_ARP_ANNOUNCE",
            IPV4_DEVCONF_ARP_IGNORE => "IPV4_DEVCONF_ARP_IGNORE",
            IPV4_DEVCONF_PROMOTE_SECONDARIES => "IPV4_DEVCONF_PROMOTE_SECONDARIES",
            IPV4_DEVCONF_ARP_ACCEPT => "IPV4_DEVCONF_ARP_ACCEPT",
            IPV4_DEVCONF_ARP_NOTIFY => "IPV4_DEVCONF_ARP_NOTIFY",
            IPV4_DEVCONF_ACCEPT_LOCAL => "IPV4_DEVCONF_ACCEPT_LOCAL",
            IPV4_DEVCONF_SRC_VMARK => "IPV4_DEVCONF_SRC_VMARK",
            IPV4_DEVCONF_IGNORE_ROUTES_WITH_LINKDOWN => "IPV4_DEVCONF_IGNORE_ROUTES_WITH_LINKDOWN",
            IPV4_DEVCONF_DROP_UNICAST_IN_L2_MULTICAST => "IPV4_DEVCONF_DROP_UNICAST_IN_L2_MULTICAST",
            IPV4_DEVCONF_DROP_GRATUITOUS_ARP => "IPV4_DEVCONF_DROP_GRATUITOUS_ARP",
            IPV4_DEVCONF_BC_FORWARDING => "IPV4_DEVCONF_BC_FORWARDING",
            IPV4_DEVCONF_ARP_EVICT_NOCARRIER => "IPV4_DEVCONF_ARP_EVICT_NOCARRIER",
            else => "UNKNOWN",
        };
    }

    pub fn isKnown(val: u16): bool {
        return switch (val) {
            IFLA_AF_SPEC => true,
            ARPHRD_MCTP => true,
            IFLA_INET_CONF => true,
            IPV4_DEVCONF_MC_FORWARDING => true,
            IPV4_DEVCONF_PROXY_ARP => true,
            IPV4_DEVCONF_ACCEPT_REDIRECTS => true,
            IPV4_DEVCONF_SECURE_REDIRECTS => true,
            IPV4_DEVCONF_SEND_REDIRECTS => true,
            IPV4_DEVCONF_SHARED_MEDIA => true,
            IPV4_DEVCONF_RP_FILTER => true,
            IPV4_DEVCONF_ACCEPT_SOURCE_ROUTE => true,
            IPV4_DEVCONF_BOOTP_RELAY => true,
            IPV4_DEVCONF_LOG_MARTIANS => true,
            IPV4_DEVCONF_TAG => true,
            IPV4_DEVCONF_ARPFILTER => true,
            IPV4_DEVCONF_MEDIUM_ID => true,
            IPV4_DEVCONF_NOPOLICY => true,
            IPV4_DEVCONF_FORCE_IGMP_VERSION => true,
            IPV4_DEVCONF_ARP_ANNOUNCE => true,
            IPV4_DEVCONF_ARP_IGNORE => true,
            IPV4_DEVCONF_PROMOTE_SECONDARIES => true,
            IPV4_DEVCONF_ARP_ACCEPT => true,
            IPV4_DEVCONF_ARP_NOTIFY => true,
            IPV4_DEVCONF_ACCEPT_LOCAL => true,
            IPV4_DEVCONF_SRC_VMARK => true,
            IPV4_DEVCONF_IGNORE_ROUTES_WITH_LINKDOWN => true,
            IPV4_DEVCONF_DROP_UNICAST_IN_L2_MULTICAST => true,
            IPV4_DEVCONF_DROP_GRATUITOUS_ARP => true,
            IPV4_DEVCONF_BC_FORWARDING => true,
            IPV4_DEVCONF_ARP_EVICT_NOCARRIER => true,
            else => false,
        };
    }

    pub fn count(): usize {
        return 53;
    }
};

/// Typed RTNetlink NLA codec for AfSpecCodec attributes.
pub struct AfSpecCodec {
    allocator: std.mem.Allocator;
    items: std.ArrayListUnmanaged(RawRouteNla);

    pub static fn init(allocator: std.mem.Allocator): AfSpecCodec {
        return .{ .allocator = allocator, .items = .{} };
    }

    pub fn deinit(*_) {
        freeRawNlas(_.allocator, &_.items);
    }

    pub fn len(): usize {
        return _.items.items.len;
    }

    pub fn isEmpty(): bool {
        return _.items.items.len == 0;
    }

    pub fn find(kind: u16): RawRouteNla? {
        return findRawNla(_.items.items, kind);
    }

    pub fn has(kind: u16): bool {
        return findRawNla(_.items.items, kind) != null;
    }

    pub fn setRaw(*_, kind: u16, value: []const u8): void! {
        let i: usize = 0;
        while (i < _.items.items.len) {
            if (_.items.items[i].kind == kind) {
                const dup = try unsafe { _.allocator.dupe(u8, value) };
                unsafe { _.allocator.free(_.items.items[i].value); }
                _.items.items[i].value = dup;
                return;
            }
            i += 1;
        }
        try _.items.append(_.allocator, try RawRouteNla.init(_.allocator, kind, value));
    }

    pub fn setU8(*_, kind: u16, val: u8): void! {
        const b: [1]u8 = [val];
        try _.setRaw(kind, &b);
    }

    pub fn setU16(*_, kind: u16, val: u16): void! {
        let b: [2]u8 = undefined;
        std.mem.writeInt(u16, &b, val, .little);
        try _.setRaw(kind, &b);
    }

    pub fn setU32(*_, kind: u16, val: u32): void! {
        let b: [4]u8 = undefined;
        std.mem.writeInt(u32, &b, val, .little);
        try _.setRaw(kind, &b);
    }

    pub fn setU64(*_, kind: u16, val: u64): void! {
        let b: [8]u8 = undefined;
        std.mem.writeInt(u64, &b, val, .little);
        try _.setRaw(kind, &b);
    }

    pub fn setString(*_, kind: u16, text: []const u8): void! {
        let tmp = try unsafe { _.allocator.alloc(u8, text.len + 1) };
        defer { unsafe { _.allocator.free(tmp); } }
        @memcpy(tmp[0..text.len], text);
        tmp[text.len] = 0;
        try _.setRaw(kind, tmp);
    }

    pub fn getU8(kind: u16): u8? {
        const item = _.find(kind) orelse return null;
        if (item.value.len < 1) return null;
        return item.value[0];
    }

    pub fn getU16(kind: u16): u16? {
        const item = _.find(kind) orelse return null;
        return readU16LeSafe(item.value) catch null;
    }

    pub fn getU32(kind: u16): u32? {
        const item = _.find(kind) orelse return null;
        return readU32LeSafe(item.value) catch null;
    }

    pub fn getU64(kind: u16): u64? {
        const item = _.find(kind) orelse return null;
        return readU64LeSafe(item.value) catch null;
    }

    pub fn getString(kind: u16): ([]const u8)? {
        const item = _.find(kind) orelse return null;
        return readCStringSafe(item.value);
    }

    pub fn emit(buf: *RouteWireBuf): void! {
        let i: usize = 0;
        while (i < _.items.items.len) {
            try _.items.items[i].emit(buf);
            i += 1;
        }
    }

    pub fn toBytes(allocator: std.mem.Allocator): ([]u8)! {
        let buf = RouteWireBuf.init(allocator);
        errdefer buf.deinit();
        try _.emit(&buf);
        return buf.toOwnedSlice();
    }

    pub static fn parse(allocator: std.mem.Allocator, payload: []const u8): AfSpecCodec! {
        const items = try parseRawNlas(allocator, payload);
        return .{ .allocator = allocator, .items = items };
    }

    pub fn hasIflaAfSpec(): bool {
        return _.has(AfSpecConsts.IFLA_AF_SPEC);
    }

    pub fn getIflaAfSpec(): ([]const u8)? {
        const item = _.find(AfSpecConsts.IFLA_AF_SPEC) orelse return null;
        return item.value;
    }

    pub fn setIflaAfSpec(*_, val: []const u8): void! {
        try _.setRaw(AfSpecConsts.IFLA_AF_SPEC, val);
    }

    pub fn hasArphrdMctp(): bool {
        return _.has(AfSpecConsts.ARPHRD_MCTP);
    }

    pub fn getArphrdMctp(): ([]const u8)? {
        const item = _.find(AfSpecConsts.ARPHRD_MCTP) orelse return null;
        return item.value;
    }

    pub fn setArphrdMctp(*_, val: []const u8): void! {
        try _.setRaw(AfSpecConsts.ARPHRD_MCTP, val);
    }

    pub fn hasIflaInetConf(): bool {
        return _.has(AfSpecConsts.IFLA_INET_CONF);
    }

    pub fn getIflaInetConf(): ([]const u8)? {
        const item = _.find(AfSpecConsts.IFLA_INET_CONF) orelse return null;
        return item.value;
    }

    pub fn setIflaInetConf(*_, val: []const u8): void! {
        try _.setRaw(AfSpecConsts.IFLA_INET_CONF, val);
    }

    pub fn hasIpv4DevconfForwarding(): bool {
        return _.has(AfSpecConsts.IPV4_DEVCONF_FORWARDING);
    }

    pub fn getIpv4DevconfForwarding(): ([]const u8)? {
        const item = _.find(AfSpecConsts.IPV4_DEVCONF_FORWARDING) orelse return null;
        return item.value;
    }

    pub fn setIpv4DevconfForwarding(*_, val: []const u8): void! {
        try _.setRaw(AfSpecConsts.IPV4_DEVCONF_FORWARDING, val);
    }

    pub fn hasIpv4DevconfMcForwarding(): bool {
        return _.has(AfSpecConsts.IPV4_DEVCONF_MC_FORWARDING);
    }

    pub fn getIpv4DevconfMcForwarding(): ([]const u8)? {
        const item = _.find(AfSpecConsts.IPV4_DEVCONF_MC_FORWARDING) orelse return null;
        return item.value;
    }

    pub fn setIpv4DevconfMcForwarding(*_, val: []const u8): void! {
        try _.setRaw(AfSpecConsts.IPV4_DEVCONF_MC_FORWARDING, val);
    }

    pub fn hasIpv4DevconfProxyArp(): bool {
        return _.has(AfSpecConsts.IPV4_DEVCONF_PROXY_ARP);
    }

    pub fn getIpv4DevconfProxyArp(): ([]const u8)? {
        const item = _.find(AfSpecConsts.IPV4_DEVCONF_PROXY_ARP) orelse return null;
        return item.value;
    }

    pub fn setIpv4DevconfProxyArp(*_, val: []const u8): void! {
        try _.setRaw(AfSpecConsts.IPV4_DEVCONF_PROXY_ARP, val);
    }

    pub fn hasIpv4DevconfAcceptRedirects(): bool {
        return _.has(AfSpecConsts.IPV4_DEVCONF_ACCEPT_REDIRECTS);
    }

    pub fn getIpv4DevconfAcceptRedirects(): ([]const u8)? {
        const item = _.find(AfSpecConsts.IPV4_DEVCONF_ACCEPT_REDIRECTS) orelse return null;
        return item.value;
    }

    pub fn setIpv4DevconfAcceptRedirects(*_, val: []const u8): void! {
        try _.setRaw(AfSpecConsts.IPV4_DEVCONF_ACCEPT_REDIRECTS, val);
    }

    pub fn hasIpv4DevconfSecureRedirects(): bool {
        return _.has(AfSpecConsts.IPV4_DEVCONF_SECURE_REDIRECTS);
    }

    pub fn getIpv4DevconfSecureRedirects(): ([]const u8)? {
        const item = _.find(AfSpecConsts.IPV4_DEVCONF_SECURE_REDIRECTS) orelse return null;
        return item.value;
    }

    pub fn setIpv4DevconfSecureRedirects(*_, val: []const u8): void! {
        try _.setRaw(AfSpecConsts.IPV4_DEVCONF_SECURE_REDIRECTS, val);
    }

    pub fn hasIpv4DevconfSendRedirects(): bool {
        return _.has(AfSpecConsts.IPV4_DEVCONF_SEND_REDIRECTS);
    }

    pub fn getIpv4DevconfSendRedirects(): ([]const u8)? {
        const item = _.find(AfSpecConsts.IPV4_DEVCONF_SEND_REDIRECTS) orelse return null;
        return item.value;
    }

    pub fn setIpv4DevconfSendRedirects(*_, val: []const u8): void! {
        try _.setRaw(AfSpecConsts.IPV4_DEVCONF_SEND_REDIRECTS, val);
    }

    pub fn hasIpv4DevconfSharedMedia(): bool {
        return _.has(AfSpecConsts.IPV4_DEVCONF_SHARED_MEDIA);
    }

    pub fn getIpv4DevconfSharedMedia(): ([]const u8)? {
        const item = _.find(AfSpecConsts.IPV4_DEVCONF_SHARED_MEDIA) orelse return null;
        return item.value;
    }

    pub fn setIpv4DevconfSharedMedia(*_, val: []const u8): void! {
        try _.setRaw(AfSpecConsts.IPV4_DEVCONF_SHARED_MEDIA, val);
    }

    pub fn hasIpv4DevconfRpFilter(): bool {
        return _.has(AfSpecConsts.IPV4_DEVCONF_RP_FILTER);
    }

    pub fn getIpv4DevconfRpFilter(): ([]const u8)? {
        const item = _.find(AfSpecConsts.IPV4_DEVCONF_RP_FILTER) orelse return null;
        return item.value;
    }

    pub fn setIpv4DevconfRpFilter(*_, val: []const u8): void! {
        try _.setRaw(AfSpecConsts.IPV4_DEVCONF_RP_FILTER, val);
    }

    pub fn hasIpv4DevconfAcceptSourceRoute(): bool {
        return _.has(AfSpecConsts.IPV4_DEVCONF_ACCEPT_SOURCE_ROUTE);
    }

    pub fn getIpv4DevconfAcceptSourceRoute(): ([]const u8)? {
        const item = _.find(AfSpecConsts.IPV4_DEVCONF_ACCEPT_SOURCE_ROUTE) orelse return null;
        return item.value;
    }

    pub fn setIpv4DevconfAcceptSourceRoute(*_, val: []const u8): void! {
        try _.setRaw(AfSpecConsts.IPV4_DEVCONF_ACCEPT_SOURCE_ROUTE, val);
    }

    pub fn hasIpv4DevconfBootpRelay(): bool {
        return _.has(AfSpecConsts.IPV4_DEVCONF_BOOTP_RELAY);
    }

    pub fn getIpv4DevconfBootpRelay(): ([]const u8)? {
        const item = _.find(AfSpecConsts.IPV4_DEVCONF_BOOTP_RELAY) orelse return null;
        return item.value;
    }

    pub fn setIpv4DevconfBootpRelay(*_, val: []const u8): void! {
        try _.setRaw(AfSpecConsts.IPV4_DEVCONF_BOOTP_RELAY, val);
    }

    pub fn hasIpv4DevconfLogMartians(): bool {
        return _.has(AfSpecConsts.IPV4_DEVCONF_LOG_MARTIANS);
    }

    pub fn getIpv4DevconfLogMartians(): ([]const u8)? {
        const item = _.find(AfSpecConsts.IPV4_DEVCONF_LOG_MARTIANS) orelse return null;
        return item.value;
    }

    pub fn setIpv4DevconfLogMartians(*_, val: []const u8): void! {
        try _.setRaw(AfSpecConsts.IPV4_DEVCONF_LOG_MARTIANS, val);
    }

    pub fn hasIpv4DevconfTag(): bool {
        return _.has(AfSpecConsts.IPV4_DEVCONF_TAG);
    }

    pub fn getIpv4DevconfTag(): ([]const u8)? {
        const item = _.find(AfSpecConsts.IPV4_DEVCONF_TAG) orelse return null;
        return item.value;
    }

    pub fn setIpv4DevconfTag(*_, val: []const u8): void! {
        try _.setRaw(AfSpecConsts.IPV4_DEVCONF_TAG, val);
    }

    pub fn hasIpv4DevconfArpfilter(): bool {
        return _.has(AfSpecConsts.IPV4_DEVCONF_ARPFILTER);
    }

    pub fn getIpv4DevconfArpfilter(): ([]const u8)? {
        const item = _.find(AfSpecConsts.IPV4_DEVCONF_ARPFILTER) orelse return null;
        return item.value;
    }

    pub fn setIpv4DevconfArpfilter(*_, val: []const u8): void! {
        try _.setRaw(AfSpecConsts.IPV4_DEVCONF_ARPFILTER, val);
    }

    pub fn hasIpv4DevconfMediumId(): bool {
        return _.has(AfSpecConsts.IPV4_DEVCONF_MEDIUM_ID);
    }

    pub fn getIpv4DevconfMediumId(): ([]const u8)? {
        const item = _.find(AfSpecConsts.IPV4_DEVCONF_MEDIUM_ID) orelse return null;
        return item.value;
    }

    pub fn setIpv4DevconfMediumId(*_, val: []const u8): void! {
        try _.setRaw(AfSpecConsts.IPV4_DEVCONF_MEDIUM_ID, val);
    }

    pub fn hasIpv4DevconfNopolicy(): bool {
        return _.has(AfSpecConsts.IPV4_DEVCONF_NOPOLICY);
    }

    pub fn getIpv4DevconfNopolicy(): ([]const u8)? {
        const item = _.find(AfSpecConsts.IPV4_DEVCONF_NOPOLICY) orelse return null;
        return item.value;
    }

    pub fn setIpv4DevconfNopolicy(*_, val: []const u8): void! {
        try _.setRaw(AfSpecConsts.IPV4_DEVCONF_NOPOLICY, val);
    }

    pub fn hasIpv4DevconfForceIgmpVersion(): bool {
        return _.has(AfSpecConsts.IPV4_DEVCONF_FORCE_IGMP_VERSION);
    }

    pub fn getIpv4DevconfForceIgmpVersion(): ([]const u8)? {
        const item = _.find(AfSpecConsts.IPV4_DEVCONF_FORCE_IGMP_VERSION) orelse return null;
        return item.value;
    }

    pub fn setIpv4DevconfForceIgmpVersion(*_, val: []const u8): void! {
        try _.setRaw(AfSpecConsts.IPV4_DEVCONF_FORCE_IGMP_VERSION, val);
    }

    pub fn hasIpv4DevconfArpAnnounce(): bool {
        return _.has(AfSpecConsts.IPV4_DEVCONF_ARP_ANNOUNCE);
    }

    pub fn getIpv4DevconfArpAnnounce(): ([]const u8)? {
        const item = _.find(AfSpecConsts.IPV4_DEVCONF_ARP_ANNOUNCE) orelse return null;
        return item.value;
    }

    pub fn setIpv4DevconfArpAnnounce(*_, val: []const u8): void! {
        try _.setRaw(AfSpecConsts.IPV4_DEVCONF_ARP_ANNOUNCE, val);
    }

    pub fn hasIpv4DevconfArpIgnore(): bool {
        return _.has(AfSpecConsts.IPV4_DEVCONF_ARP_IGNORE);
    }

    pub fn getIpv4DevconfArpIgnore(): ([]const u8)? {
        const item = _.find(AfSpecConsts.IPV4_DEVCONF_ARP_IGNORE) orelse return null;
        return item.value;
    }

    pub fn setIpv4DevconfArpIgnore(*_, val: []const u8): void! {
        try _.setRaw(AfSpecConsts.IPV4_DEVCONF_ARP_IGNORE, val);
    }

    pub fn hasIpv4DevconfPromoteSecondaries(): bool {
        return _.has(AfSpecConsts.IPV4_DEVCONF_PROMOTE_SECONDARIES);
    }

    pub fn getIpv4DevconfPromoteSecondaries(): ([]const u8)? {
        const item = _.find(AfSpecConsts.IPV4_DEVCONF_PROMOTE_SECONDARIES) orelse return null;
        return item.value;
    }

    pub fn setIpv4DevconfPromoteSecondaries(*_, val: []const u8): void! {
        try _.setRaw(AfSpecConsts.IPV4_DEVCONF_PROMOTE_SECONDARIES, val);
    }

    pub fn hasIpv4DevconfArpAccept(): bool {
        return _.has(AfSpecConsts.IPV4_DEVCONF_ARP_ACCEPT);
    }

    pub fn getIpv4DevconfArpAccept(): ([]const u8)? {
        const item = _.find(AfSpecConsts.IPV4_DEVCONF_ARP_ACCEPT) orelse return null;
        return item.value;
    }

    pub fn setIpv4DevconfArpAccept(*_, val: []const u8): void! {
        try _.setRaw(AfSpecConsts.IPV4_DEVCONF_ARP_ACCEPT, val);
    }

    pub fn hasIpv4DevconfArpNotify(): bool {
        return _.has(AfSpecConsts.IPV4_DEVCONF_ARP_NOTIFY);
    }

    pub fn getIpv4DevconfArpNotify(): ([]const u8)? {
        const item = _.find(AfSpecConsts.IPV4_DEVCONF_ARP_NOTIFY) orelse return null;
        return item.value;
    }

    pub fn setIpv4DevconfArpNotify(*_, val: []const u8): void! {
        try _.setRaw(AfSpecConsts.IPV4_DEVCONF_ARP_NOTIFY, val);
    }

    pub fn hasIpv4DevconfAcceptLocal(): bool {
        return _.has(AfSpecConsts.IPV4_DEVCONF_ACCEPT_LOCAL);
    }

    pub fn getIpv4DevconfAcceptLocal(): ([]const u8)? {
        const item = _.find(AfSpecConsts.IPV4_DEVCONF_ACCEPT_LOCAL) orelse return null;
        return item.value;
    }

    pub fn setIpv4DevconfAcceptLocal(*_, val: []const u8): void! {
        try _.setRaw(AfSpecConsts.IPV4_DEVCONF_ACCEPT_LOCAL, val);
    }

    pub fn hasIpv4DevconfSrcVmark(): bool {
        return _.has(AfSpecConsts.IPV4_DEVCONF_SRC_VMARK);
    }

    pub fn getIpv4DevconfSrcVmark(): ([]const u8)? {
        const item = _.find(AfSpecConsts.IPV4_DEVCONF_SRC_VMARK) orelse return null;
        return item.value;
    }

    pub fn setIpv4DevconfSrcVmark(*_, val: []const u8): void! {
        try _.setRaw(AfSpecConsts.IPV4_DEVCONF_SRC_VMARK, val);
    }

    pub fn hasIpv4DevconfRouteLocalnet(): bool {
        return _.has(AfSpecConsts.IPV4_DEVCONF_ROUTE_LOCALNET);
    }

    pub fn getIpv4DevconfRouteLocalnet(): ([]const u8)? {
        const item = _.find(AfSpecConsts.IPV4_DEVCONF_ROUTE_LOCALNET) orelse return null;
        return item.value;
    }

    pub fn setIpv4DevconfRouteLocalnet(*_, val: []const u8): void! {
        try _.setRaw(AfSpecConsts.IPV4_DEVCONF_ROUTE_LOCALNET, val);
    }

    pub fn hasIpv4DevconfIgnoreRoutesWithLinkdown(): bool {
        return _.has(AfSpecConsts.IPV4_DEVCONF_IGNORE_ROUTES_WITH_LINKDOWN);
    }

    pub fn getIpv4DevconfIgnoreRoutesWithLinkdown(): ([]const u8)? {
        const item = _.find(AfSpecConsts.IPV4_DEVCONF_IGNORE_ROUTES_WITH_LINKDOWN) orelse return null;
        return item.value;
    }

    pub fn setIpv4DevconfIgnoreRoutesWithLinkdown(*_, val: []const u8): void! {
        try _.setRaw(AfSpecConsts.IPV4_DEVCONF_IGNORE_ROUTES_WITH_LINKDOWN, val);
    }

    pub fn hasIpv4DevconfDropUnicastInL2Multicast(): bool {
        return _.has(AfSpecConsts.IPV4_DEVCONF_DROP_UNICAST_IN_L2_MULTICAST);
    }

    pub fn getIpv4DevconfDropUnicastInL2Multicast(): ([]const u8)? {
        const item = _.find(AfSpecConsts.IPV4_DEVCONF_DROP_UNICAST_IN_L2_MULTICAST) orelse return null;
        return item.value;
    }

    pub fn setIpv4DevconfDropUnicastInL2Multicast(*_, val: []const u8): void! {
        try _.setRaw(AfSpecConsts.IPV4_DEVCONF_DROP_UNICAST_IN_L2_MULTICAST, val);
    }

    pub fn hasIpv4DevconfDropGratuitousArp(): bool {
        return _.has(AfSpecConsts.IPV4_DEVCONF_DROP_GRATUITOUS_ARP);
    }

    pub fn getIpv4DevconfDropGratuitousArp(): ([]const u8)? {
        const item = _.find(AfSpecConsts.IPV4_DEVCONF_DROP_GRATUITOUS_ARP) orelse return null;
        return item.value;
    }

    pub fn setIpv4DevconfDropGratuitousArp(*_, val: []const u8): void! {
        try _.setRaw(AfSpecConsts.IPV4_DEVCONF_DROP_GRATUITOUS_ARP, val);
    }

    pub fn hasIpv4DevconfBcForwarding(): bool {
        return _.has(AfSpecConsts.IPV4_DEVCONF_BC_FORWARDING);
    }

    pub fn getIpv4DevconfBcForwarding(): ([]const u8)? {
        const item = _.find(AfSpecConsts.IPV4_DEVCONF_BC_FORWARDING) orelse return null;
        return item.value;
    }

    pub fn setIpv4DevconfBcForwarding(*_, val: []const u8): void! {
        try _.setRaw(AfSpecConsts.IPV4_DEVCONF_BC_FORWARDING, val);
    }

    pub fn hasIpv4DevconfArpEvictNocarrier(): bool {
        return _.has(AfSpecConsts.IPV4_DEVCONF_ARP_EVICT_NOCARRIER);
    }

    pub fn getIpv4DevconfArpEvictNocarrier(): ([]const u8)? {
        const item = _.find(AfSpecConsts.IPV4_DEVCONF_ARP_EVICT_NOCARRIER) orelse return null;
        return item.value;
    }

    pub fn setIpv4DevconfArpEvictNocarrier(*_, val: []const u8): void! {
        try _.setRaw(AfSpecConsts.IPV4_DEVCONF_ARP_EVICT_NOCARRIER, val);
    }

    pub fn hasIflaInet6Flags(): bool {
        return _.has(AfSpecConsts.IFLA_INET6_FLAGS);
    }

    pub fn getIflaInet6Flags(): ([]const u8)? {
        const item = _.find(AfSpecConsts.IFLA_INET6_FLAGS) orelse return null;
        return item.value;
    }

    pub fn setIflaInet6Flags(*_, val: []const u8): void! {
        try _.setRaw(AfSpecConsts.IFLA_INET6_FLAGS, val);
    }

    pub fn hasIflaInet6Conf(): bool {
        return _.has(AfSpecConsts.IFLA_INET6_CONF);
    }

    pub fn getIflaInet6Conf(): ([]const u8)? {
        const item = _.find(AfSpecConsts.IFLA_INET6_CONF) orelse return null;
        return item.value;
    }

    pub fn setIflaInet6Conf(*_, val: []const u8): void! {
        try _.setRaw(AfSpecConsts.IFLA_INET6_CONF, val);
    }

    pub fn hasIflaInet6Stats(): bool {
        return _.has(AfSpecConsts.IFLA_INET6_STATS);
    }

    pub fn getIflaInet6Stats(): ([]const u8)? {
        const item = _.find(AfSpecConsts.IFLA_INET6_STATS) orelse return null;
        return item.value;
    }

    pub fn setIflaInet6Stats(*_, val: []const u8): void! {
        try _.setRaw(AfSpecConsts.IFLA_INET6_STATS, val);
    }

    pub fn hasIflaInet6Cacheinfo(): bool {
        return _.has(AfSpecConsts.IFLA_INET6_CACHEINFO);
    }

    pub fn getIflaInet6Cacheinfo(): ([]const u8)? {
        const item = _.find(AfSpecConsts.IFLA_INET6_CACHEINFO) orelse return null;
        return item.value;
    }

    pub fn setIflaInet6Cacheinfo(*_, val: []const u8): void! {
        try _.setRaw(AfSpecConsts.IFLA_INET6_CACHEINFO, val);
    }

    pub fn hasIflaInet6Icmp6stats(): bool {
        return _.has(AfSpecConsts.IFLA_INET6_ICMP6STATS);
    }

    pub fn getIflaInet6Icmp6stats(): ([]const u8)? {
        const item = _.find(AfSpecConsts.IFLA_INET6_ICMP6STATS) orelse return null;
        return item.value;
    }

    pub fn setIflaInet6Icmp6stats(*_, val: []const u8): void! {
        try _.setRaw(AfSpecConsts.IFLA_INET6_ICMP6STATS, val);
    }

    pub fn hasIflaInet6Token(): bool {
        return _.has(AfSpecConsts.IFLA_INET6_TOKEN);
    }

    pub fn getIflaInet6Token(): ([]const u8)? {
        const item = _.find(AfSpecConsts.IFLA_INET6_TOKEN) orelse return null;
        return item.value;
    }

    pub fn setIflaInet6Token(*_, val: []const u8): void! {
        try _.setRaw(AfSpecConsts.IFLA_INET6_TOKEN, val);
    }

    pub fn hasIflaInet6AddrGenMode(): bool {
        return _.has(AfSpecConsts.IFLA_INET6_ADDR_GEN_MODE);
    }

    pub fn getIflaInet6AddrGenMode(): ([]const u8)? {
        const item = _.find(AfSpecConsts.IFLA_INET6_ADDR_GEN_MODE) orelse return null;
        return item.value;
    }

    pub fn setIflaInet6AddrGenMode(*_, val: []const u8): void! {
        try _.setRaw(AfSpecConsts.IFLA_INET6_ADDR_GEN_MODE, val);
    }

    pub fn hasIflaInet6RaMtu(): bool {
        return _.has(AfSpecConsts.IFLA_INET6_RA_MTU);
    }

    pub fn getIflaInet6RaMtu(): ([]const u8)? {
        const item = _.find(AfSpecConsts.IFLA_INET6_RA_MTU) orelse return null;
        return item.value;
    }

    pub fn setIflaInet6RaMtu(*_, val: []const u8): void! {
        try _.setRaw(AfSpecConsts.IFLA_INET6_RA_MTU, val);
    }

    pub fn hasIflaMctpNet(): bool {
        return _.has(AfSpecConsts.IFLA_MCTP_NET);
    }

    pub fn getIflaMctpNet(): ([]const u8)? {
        const item = _.find(AfSpecConsts.IFLA_MCTP_NET) orelse return null;
        return item.value;
    }

    pub fn setIflaMctpNet(*_, val: []const u8): void! {
        try _.setRaw(AfSpecConsts.IFLA_MCTP_NET, val);
    }

    pub fn hasIflaMctpPhysBinding(): bool {
        return _.has(AfSpecConsts.IFLA_MCTP_PHYS_BINDING);
    }

    pub fn getIflaMctpPhysBinding(): ([]const u8)? {
        const item = _.find(AfSpecConsts.IFLA_MCTP_PHYS_BINDING) orelse return null;
        return item.value;
    }

    pub fn setIflaMctpPhysBinding(*_, val: []const u8): void! {
        try _.setRaw(AfSpecConsts.IFLA_MCTP_PHYS_BINDING, val);
    }
}

/// Fixed-layout RTNetlink binary structure (16 bytes).
pub struct Inet6CacheInfo {
    max_reasm_len: u32 = 0;
    tstamp: u32 = 0;
    reachable_time: u32 = 0;
    retrans_time: u32 = 0;

    pub const WIRE_LEN: usize = 16;

    pub static fn parse(b: []const u8): Inet6CacheInfo! {
        if (b.len < WIRE_LEN) return RouteDecodeErr.BufferTooSmall;
        return .{
            .max_reasm_len = try readU32LeSafe(b[0..4]),
            .tstamp = try readU32LeSafe(b[4..8]),
            .reachable_time = try readU32LeSafe(b[8..12]),
            .retrans_time = try readU32LeSafe(b[12..16]),
        };
    }

    pub fn emit(buf: *RouteWireBuf): void! {
        try buf.writeU32Le(_.max_reasm_len);
        try buf.writeU32Le(_.tstamp);
        try buf.writeU32Le(_.reachable_time);
        try buf.writeU32Le(_.retrans_time);
    }

    pub fn toBytes(allocator: std.mem.Allocator): ([]u8)! {
        let buf = RouteWireBuf.init(allocator);
        errdefer buf.deinit();
        try _.emit(&buf);
        return buf.toOwnedSlice();
    }
}

/// Fixed-layout RTNetlink binary structure (128 bytes).
pub struct InetDevConf {
    forwarding: i32 = 0;
    mc_forwarding: i32 = 0;
    proxy_arp: i32 = 0;
    accept_redirects: i32 = 0;
    secure_redirects: i32 = 0;
    send_redirects: i32 = 0;
    shared_media: i32 = 0;
    rp_filter: i32 = 0;
    accept_source_route: i32 = 0;
    bootp_relay: i32 = 0;
    log_martians: i32 = 0;
    tag: i32 = 0;
    arpfilter: i32 = 0;
    medium_id: i32 = 0;
    noxfrm: i32 = 0;
    nopolicy: i32 = 0;
    force_igmp_version: i32 = 0;
    arp_announce: i32 = 0;
    arp_ignore: i32 = 0;
    promote_secondaries: i32 = 0;
    arp_accept: i32 = 0;
    arp_notify: i32 = 0;
    accept_local: i32 = 0;
    src_vmark: i32 = 0;
    proxy_arp_pvlan: i32 = 0;
    route_localnet: i32 = 0;
    igmpv2_unsolicited_report_interval: i32 = 0;
    igmpv3_unsolicited_report_interval: i32 = 0;
    ignore_routes_with_linkdown: i32 = 0;
    drop_unicast_in_l2_multicast: i32 = 0;
    drop_gratuitous_arp: i32 = 0;
    bc_forwarding: i32 = 0;

    pub const WIRE_LEN: usize = 128;

    pub static fn parse(b: []const u8): InetDevConf! {
        if (b.len < WIRE_LEN) return RouteDecodeErr.BufferTooSmall;
        return .{
            .forwarding = try readI32LeSafe(b[0..4]),
            .mc_forwarding = try readI32LeSafe(b[4..8]),
            .proxy_arp = try readI32LeSafe(b[8..12]),
            .accept_redirects = try readI32LeSafe(b[12..16]),
            .secure_redirects = try readI32LeSafe(b[16..20]),
            .send_redirects = try readI32LeSafe(b[20..24]),
            .shared_media = try readI32LeSafe(b[24..28]),
            .rp_filter = try readI32LeSafe(b[28..32]),
            .accept_source_route = try readI32LeSafe(b[32..36]),
            .bootp_relay = try readI32LeSafe(b[36..40]),
            .log_martians = try readI32LeSafe(b[40..44]),
            .tag = try readI32LeSafe(b[44..48]),
            .arpfilter = try readI32LeSafe(b[48..52]),
            .medium_id = try readI32LeSafe(b[52..56]),
            .noxfrm = try readI32LeSafe(b[56..60]),
            .nopolicy = try readI32LeSafe(b[60..64]),
            .force_igmp_version = try readI32LeSafe(b[64..68]),
            .arp_announce = try readI32LeSafe(b[68..72]),
            .arp_ignore = try readI32LeSafe(b[72..76]),
            .promote_secondaries = try readI32LeSafe(b[76..80]),
            .arp_accept = try readI32LeSafe(b[80..84]),
            .arp_notify = try readI32LeSafe(b[84..88]),
            .accept_local = try readI32LeSafe(b[88..92]),
            .src_vmark = try readI32LeSafe(b[92..96]),
            .proxy_arp_pvlan = try readI32LeSafe(b[96..100]),
            .route_localnet = try readI32LeSafe(b[100..104]),
            .igmpv2_unsolicited_report_interval = try readI32LeSafe(b[104..108]),
            .igmpv3_unsolicited_report_interval = try readI32LeSafe(b[108..112]),
            .ignore_routes_with_linkdown = try readI32LeSafe(b[112..116]),
            .drop_unicast_in_l2_multicast = try readI32LeSafe(b[116..120]),
            .drop_gratuitous_arp = try readI32LeSafe(b[120..124]),
            .bc_forwarding = try readI32LeSafe(b[124..128]),
        };
    }

    pub fn emit(buf: *RouteWireBuf): void! {
        try buf.writeI32Le(_.forwarding);
        try buf.writeI32Le(_.mc_forwarding);
        try buf.writeI32Le(_.proxy_arp);
        try buf.writeI32Le(_.accept_redirects);
        try buf.writeI32Le(_.secure_redirects);
        try buf.writeI32Le(_.send_redirects);
        try buf.writeI32Le(_.shared_media);
        try buf.writeI32Le(_.rp_filter);
        try buf.writeI32Le(_.accept_source_route);
        try buf.writeI32Le(_.bootp_relay);
        try buf.writeI32Le(_.log_martians);
        try buf.writeI32Le(_.tag);
        try buf.writeI32Le(_.arpfilter);
        try buf.writeI32Le(_.medium_id);
        try buf.writeI32Le(_.noxfrm);
        try buf.writeI32Le(_.nopolicy);
        try buf.writeI32Le(_.force_igmp_version);
        try buf.writeI32Le(_.arp_announce);
        try buf.writeI32Le(_.arp_ignore);
        try buf.writeI32Le(_.promote_secondaries);
        try buf.writeI32Le(_.arp_accept);
        try buf.writeI32Le(_.arp_notify);
        try buf.writeI32Le(_.accept_local);
        try buf.writeI32Le(_.src_vmark);
        try buf.writeI32Le(_.proxy_arp_pvlan);
        try buf.writeI32Le(_.route_localnet);
        try buf.writeI32Le(_.igmpv2_unsolicited_report_interval);
        try buf.writeI32Le(_.igmpv3_unsolicited_report_interval);
        try buf.writeI32Le(_.ignore_routes_with_linkdown);
        try buf.writeI32Le(_.drop_unicast_in_l2_multicast);
        try buf.writeI32Le(_.drop_gratuitous_arp);
        try buf.writeI32Le(_.bc_forwarding);
    }

    pub fn toBytes(allocator: std.mem.Allocator): ([]u8)! {
        let buf = RouteWireBuf.init(allocator);
        errdefer buf.deinit();
        try _.emit(&buf);
        return buf.toOwnedSlice();
    }
}
