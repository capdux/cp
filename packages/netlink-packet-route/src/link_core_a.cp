// RTNetlink Link core constants & attribute codec part 1.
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

pub const LinkCoreConstsA = struct {
    pub const IFLA_ADDRESS: u16 = 1;
    pub const IFLA_IFNAME: u16 = 3;
    pub const IFLA_MTU: u16 = 4;
    pub const IFLA_LINK: u16 = 5;
    pub const IFLA_QDISC: u16 = 6;
    pub const IFLA_STATS: u16 = 7;
    pub const IFLA_MASTER: u16 = 10;
    pub const IFLA_WIRELESS: u16 = 11;
    pub const IFLA_PROTINFO: u16 = 12;
    pub const IFLA_TXQLEN: u16 = 13;
    pub const IFLA_MAP: u16 = 14;
    pub const IFLA_OPERSTATE: u16 = 16;
    pub const IFLA_LINKMODE: u16 = 17;
    pub const IFLA_LINKINFO: u16 = 18;
    pub const IFLA_NET_NS_PID: u16 = 19;
    pub const IFLA_IFALIAS: u16 = 20;
    pub const IFLA_STATS64: u16 = 23;
    pub const IFLA_GROUP: u16 = 27;
    pub const IFLA_NET_NS_FD: u16 = 28;
    pub const IFLA_EXT_MASK: u16 = 29;
    pub const IFLA_PROMISCUITY: u16 = 30;
    pub const IFLA_NUM_TX_QUEUES: u16 = 31;
    pub const IFLA_NUM_RX_QUEUES: u16 = 32;
    pub const IFLA_CARRIER: u16 = 33;
    pub const IFLA_CARRIER_CHANGES: u16 = 35;
    pub const IFLA_PHYS_SWITCH_ID: u16 = 36;
    pub const IFLA_LINK_NETNSID: u16 = 37;
    pub const IFLA_PROTO_DOWN: u16 = 39;
    pub const IFLA_GSO_MAX_SEGS: u16 = 40;
    pub const IFLA_GSO_MAX_SIZE: u16 = 41;
    pub const IFLA_XDP: u16 = 43;
    pub const IFLA_EVENT: u16 = 44;
    pub const IFLA_NEW_NETNSID: u16 = 45;
    pub const IFLA_IF_NETNSID: u16 = 46;
    pub const IFLA_CARRIER_UP_COUNT: u16 = 47;
    pub const IFLA_CARRIER_DOWN_COUNT: u16 = 48;
    pub const IFLA_NEW_IFINDEX: u16 = 49;
    pub const IFLA_MIN_MTU: u16 = 50;
    pub const IFLA_MAX_MTU: u16 = 51;
    pub const IFLA_PROP_LIST: u16 = 52;
    pub const IFLA_PERM_ADDRESS: u16 = 54;
    pub const IFLA_PROTO_DOWN_REASON: u16 = 55;
    pub const IFLA_PARENT_DEV_NAME: u16 = 56;
    pub const IFLA_PARENT_DEV_BUS_NAME: u16 = 57;
    pub const IFLA_GRO_MAX_SIZE: u16 = 58;
    pub const IFLA_TSO_MAX_SIZE: u16 = 59;
    pub const IFLA_TSO_MAX_SEGS: u16 = 60;
    pub const IFLA_ALLMULTI: u16 = 61;
    pub const IFLA_DEVLINK_PORT: u16 = 62;
    pub const IFLA_GSO_IPV4_MAX_SIZE: u16 = 63;
    pub const IFLA_GRO_IPV4_MAX_SIZE: u16 = 64;
    pub const IFLA_DPLL_PIN: u16 = 65;
    pub const IFLA_NETNS_IMMUTABLE: u16 = 67;
    pub const DEVLINK_ATTR_BUS_NAME: u16 = 1;
    pub const DEVLINK_ATTR_DEV_NAME: u16 = 2;
    pub const IFLA_PROTO_DOWN_REASON_MASK: u16 = 1;
    pub const IFLA_PROTO_DOWN_REASON_VALUE: u16 = 2;
    pub const DPLL_A_PIN_ID: u16 = 1;
    pub const IFLA_EVENT_NONE: u32 = 0;
    pub const IFLA_EVENT_REBOOT: u32 = 1;
    pub const IFLA_EVENT_FEATURES: u32 = 2;
    pub const IFLA_EVENT_NOTIFY_PEERS: u32 = 4;
    pub const IFLA_EVENT_IGMP_RESEND: u32 = 5;
    pub const RTEXT_FILTER_SKIP_STATS: u32 = 1 << 3;
    pub const RTEXT_FILTER_MRP: u32 = 1 << 4;
    pub const RTEXT_FILTER_CFM_CONFIG: u32 = 1 << 5;
    pub const RTEXT_FILTER_CFM_STATUS: u32 = 1 << 6;
    pub const RTEXT_FILTER_MST: u32 = 1 << 7;
    pub const IFF_UP: u32 = 1 << 0;
    pub const IFF_BROADCAST: u32 = 1 << 1;
    pub const IFF_DEBUG: u32 = 1 << 2;
    pub const IFF_LOOPBACK: u32 = 1 << 3;
    pub const IFF_POINTOPOINT: u32 = 1 << 4;
    pub const IFF_NOTRAILERS: u32 = 1 << 5;
    pub const IFF_RUNNING: u32 = 1 << 6;
    pub const IFF_NOARP: u32 = 1 << 7;
    pub const IFF_PROMISC: u32 = 1 << 8;
    pub const IFF_ALLMULTI: u32 = 1 << 9;
    pub const IFF_CONTROLLER: u32 = 1 << 10;
    pub const IFF_PORT: u32 = 1 << 11;
    pub const IFF_MULTICAST: u32 = 1 << 12;
    pub const IFF_PORTSEL: u32 = 1 << 13;
    pub const IFF_AUTOMEDIA: u32 = 1 << 14;
    pub const IFF_DYNAMIC: u32 = 1 << 15;
    pub const IFF_LOWER_UP: u32 = 1 << 16;
    pub const IFF_DORMANT: u32 = 1 << 17;
    pub const IFF_ECHO: u32 = 1 << 18;
    pub const ARPHRD_NETROM: u16 = 0;
    pub const ARPHRD_ETHER: u16 = 1;
    pub const ARPHRD_EETHER: u16 = 2;
    pub const ARPHRD_AX25: u16 = 3;
    pub const ARPHRD_PRONET: u16 = 4;
    pub const ARPHRD_CHAOS: u16 = 5;
    pub const ARPHRD_IEEE802: u16 = 6;
    pub const ARPHRD_ARCNET: u16 = 7;
    pub const ARPHRD_APPLETLK: u16 = 8;
    pub const ARPHRD_DLCI: u16 = 15;
    pub const ARPHRD_ATM: u16 = 19;
    pub const ARPHRD_METRICOM: u16 = 23;
    pub const ARPHRD_IEEE1394: u16 = 24;
    pub const ARPHRD_EUI64: u16 = 27;
    pub const ARPHRD_INFINIBAND: u16 = 32;
    pub const ARPHRD_SLIP: u16 = 256;
    pub const ARPHRD_CSLIP: u16 = 257;
    pub const ARPHRD_SLIP6: u16 = 258;
    pub const ARPHRD_CSLIP6: u16 = 259;
    pub const ARPHRD_RSRVD: u16 = 260;
    pub const ARPHRD_ADAPT: u16 = 264;
    pub const ARPHRD_ROSE: u16 = 270;
    pub const ARPHRD_X25: u16 = 271;
    pub const ARPHRD_HWX25: u16 = 272;
    pub const ARPHRD_PPP: u16 = 512;
    pub const ARPHRD_CISCO: u16 = 513;
    pub const ARPHRD_LAPB: u16 = 516;

    pub fn nameOf(val: u16): []const u8 {
        return switch (val) {
            IFLA_ADDRESS => "IFLA_ADDRESS",
            IFLA_IFNAME => "IFLA_IFNAME",
            IFLA_MTU => "IFLA_MTU",
            IFLA_LINK => "IFLA_LINK",
            IFLA_QDISC => "IFLA_QDISC",
            IFLA_STATS => "IFLA_STATS",
            IFLA_MASTER => "IFLA_MASTER",
            IFLA_WIRELESS => "IFLA_WIRELESS",
            IFLA_PROTINFO => "IFLA_PROTINFO",
            IFLA_TXQLEN => "IFLA_TXQLEN",
            IFLA_MAP => "IFLA_MAP",
            IFLA_OPERSTATE => "IFLA_OPERSTATE",
            IFLA_LINKMODE => "IFLA_LINKMODE",
            IFLA_LINKINFO => "IFLA_LINKINFO",
            IFLA_NET_NS_PID => "IFLA_NET_NS_PID",
            IFLA_IFALIAS => "IFLA_IFALIAS",
            IFLA_STATS64 => "IFLA_STATS64",
            IFLA_GROUP => "IFLA_GROUP",
            IFLA_NET_NS_FD => "IFLA_NET_NS_FD",
            IFLA_EXT_MASK => "IFLA_EXT_MASK",
            IFLA_PROMISCUITY => "IFLA_PROMISCUITY",
            IFLA_NUM_TX_QUEUES => "IFLA_NUM_TX_QUEUES",
            IFLA_NUM_RX_QUEUES => "IFLA_NUM_RX_QUEUES",
            IFLA_CARRIER => "IFLA_CARRIER",
            IFLA_CARRIER_CHANGES => "IFLA_CARRIER_CHANGES",
            IFLA_PHYS_SWITCH_ID => "IFLA_PHYS_SWITCH_ID",
            IFLA_LINK_NETNSID => "IFLA_LINK_NETNSID",
            IFLA_PROTO_DOWN => "IFLA_PROTO_DOWN",
            IFLA_GSO_MAX_SEGS => "IFLA_GSO_MAX_SEGS",
            IFLA_GSO_MAX_SIZE => "IFLA_GSO_MAX_SIZE",
            IFLA_XDP => "IFLA_XDP",
            IFLA_EVENT => "IFLA_EVENT",
            IFLA_NEW_NETNSID => "IFLA_NEW_NETNSID",
            IFLA_IF_NETNSID => "IFLA_IF_NETNSID",
            IFLA_CARRIER_UP_COUNT => "IFLA_CARRIER_UP_COUNT",
            IFLA_CARRIER_DOWN_COUNT => "IFLA_CARRIER_DOWN_COUNT",
            IFLA_NEW_IFINDEX => "IFLA_NEW_IFINDEX",
            IFLA_MIN_MTU => "IFLA_MIN_MTU",
            IFLA_MAX_MTU => "IFLA_MAX_MTU",
            IFLA_PROP_LIST => "IFLA_PROP_LIST",
            IFLA_PERM_ADDRESS => "IFLA_PERM_ADDRESS",
            IFLA_PROTO_DOWN_REASON => "IFLA_PROTO_DOWN_REASON",
            IFLA_PARENT_DEV_NAME => "IFLA_PARENT_DEV_NAME",
            IFLA_PARENT_DEV_BUS_NAME => "IFLA_PARENT_DEV_BUS_NAME",
            IFLA_GRO_MAX_SIZE => "IFLA_GRO_MAX_SIZE",
            IFLA_TSO_MAX_SIZE => "IFLA_TSO_MAX_SIZE",
            IFLA_TSO_MAX_SEGS => "IFLA_TSO_MAX_SEGS",
            IFLA_ALLMULTI => "IFLA_ALLMULTI",
            IFLA_DEVLINK_PORT => "IFLA_DEVLINK_PORT",
            IFLA_GSO_IPV4_MAX_SIZE => "IFLA_GSO_IPV4_MAX_SIZE",
            IFLA_GRO_IPV4_MAX_SIZE => "IFLA_GRO_IPV4_MAX_SIZE",
            IFLA_DPLL_PIN => "IFLA_DPLL_PIN",
            IFLA_NETNS_IMMUTABLE => "IFLA_NETNS_IMMUTABLE",
            DEVLINK_ATTR_DEV_NAME => "DEVLINK_ATTR_DEV_NAME",
            ARPHRD_NETROM => "ARPHRD_NETROM",
            ARPHRD_APPLETLK => "ARPHRD_APPLETLK",
            ARPHRD_DLCI => "ARPHRD_DLCI",
            ARPHRD_IEEE1394 => "ARPHRD_IEEE1394",
            ARPHRD_SLIP => "ARPHRD_SLIP",
            ARPHRD_CSLIP => "ARPHRD_CSLIP",
            ARPHRD_SLIP6 => "ARPHRD_SLIP6",
            ARPHRD_CSLIP6 => "ARPHRD_CSLIP6",
            ARPHRD_RSRVD => "ARPHRD_RSRVD",
            ARPHRD_ADAPT => "ARPHRD_ADAPT",
            ARPHRD_ROSE => "ARPHRD_ROSE",
            ARPHRD_X25 => "ARPHRD_X25",
            ARPHRD_HWX25 => "ARPHRD_HWX25",
            ARPHRD_PPP => "ARPHRD_PPP",
            ARPHRD_CISCO => "ARPHRD_CISCO",
            ARPHRD_LAPB => "ARPHRD_LAPB",
            else => "UNKNOWN",
        };
    }

    pub fn isKnown(val: u16): bool {
        return switch (val) {
            IFLA_ADDRESS => true,
            IFLA_IFNAME => true,
            IFLA_MTU => true,
            IFLA_LINK => true,
            IFLA_QDISC => true,
            IFLA_STATS => true,
            IFLA_MASTER => true,
            IFLA_WIRELESS => true,
            IFLA_PROTINFO => true,
            IFLA_TXQLEN => true,
            IFLA_MAP => true,
            IFLA_OPERSTATE => true,
            IFLA_LINKMODE => true,
            IFLA_LINKINFO => true,
            IFLA_NET_NS_PID => true,
            IFLA_IFALIAS => true,
            IFLA_STATS64 => true,
            IFLA_GROUP => true,
            IFLA_NET_NS_FD => true,
            IFLA_EXT_MASK => true,
            IFLA_PROMISCUITY => true,
            IFLA_NUM_TX_QUEUES => true,
            IFLA_NUM_RX_QUEUES => true,
            IFLA_CARRIER => true,
            IFLA_CARRIER_CHANGES => true,
            IFLA_PHYS_SWITCH_ID => true,
            IFLA_LINK_NETNSID => true,
            IFLA_PROTO_DOWN => true,
            IFLA_GSO_MAX_SEGS => true,
            IFLA_GSO_MAX_SIZE => true,
            IFLA_XDP => true,
            IFLA_EVENT => true,
            IFLA_NEW_NETNSID => true,
            IFLA_IF_NETNSID => true,
            IFLA_CARRIER_UP_COUNT => true,
            IFLA_CARRIER_DOWN_COUNT => true,
            IFLA_NEW_IFINDEX => true,
            IFLA_MIN_MTU => true,
            IFLA_MAX_MTU => true,
            IFLA_PROP_LIST => true,
            IFLA_PERM_ADDRESS => true,
            IFLA_PROTO_DOWN_REASON => true,
            IFLA_PARENT_DEV_NAME => true,
            IFLA_PARENT_DEV_BUS_NAME => true,
            IFLA_GRO_MAX_SIZE => true,
            IFLA_TSO_MAX_SIZE => true,
            IFLA_TSO_MAX_SEGS => true,
            IFLA_ALLMULTI => true,
            IFLA_DEVLINK_PORT => true,
            IFLA_GSO_IPV4_MAX_SIZE => true,
            IFLA_GRO_IPV4_MAX_SIZE => true,
            IFLA_DPLL_PIN => true,
            IFLA_NETNS_IMMUTABLE => true,
            DEVLINK_ATTR_DEV_NAME => true,
            ARPHRD_NETROM => true,
            ARPHRD_APPLETLK => true,
            ARPHRD_DLCI => true,
            ARPHRD_IEEE1394 => true,
            ARPHRD_SLIP => true,
            ARPHRD_CSLIP => true,
            ARPHRD_SLIP6 => true,
            ARPHRD_CSLIP6 => true,
            ARPHRD_RSRVD => true,
            ARPHRD_ADAPT => true,
            ARPHRD_ROSE => true,
            ARPHRD_X25 => true,
            ARPHRD_HWX25 => true,
            ARPHRD_PPP => true,
            ARPHRD_CISCO => true,
            ARPHRD_LAPB => true,
            else => false,
        };
    }

    pub fn count(): usize {
        return 114;
    }
};

/// Typed RTNetlink NLA codec for LinkCoreCodecA attributes.
pub struct LinkCoreCodecA {
    allocator: std.mem.Allocator;
    items: std.ArrayListUnmanaged(RawRouteNla);

    pub static fn init(allocator: std.mem.Allocator): LinkCoreCodecA {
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

    pub static fn parse(allocator: std.mem.Allocator, payload: []const u8): LinkCoreCodecA! {
        const items = try parseRawNlas(allocator, payload);
        return .{ .allocator = allocator, .items = items };
    }

    pub fn hasIflaAddress(): bool {
        return _.has(LinkCoreConstsA.IFLA_ADDRESS);
    }

    pub fn getIflaAddress(): ([]const u8)? {
        const item = _.find(LinkCoreConstsA.IFLA_ADDRESS) orelse return null;
        return item.value;
    }

    pub fn setIflaAddress(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsA.IFLA_ADDRESS, val);
    }

    pub fn hasIflaIfname(): bool {
        return _.has(LinkCoreConstsA.IFLA_IFNAME);
    }

    pub fn getIflaIfname(): ([]const u8)? {
        const item = _.find(LinkCoreConstsA.IFLA_IFNAME) orelse return null;
        return item.value;
    }

    pub fn setIflaIfname(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsA.IFLA_IFNAME, val);
    }

    pub fn hasIflaMtu(): bool {
        return _.has(LinkCoreConstsA.IFLA_MTU);
    }

    pub fn getIflaMtu(): ([]const u8)? {
        const item = _.find(LinkCoreConstsA.IFLA_MTU) orelse return null;
        return item.value;
    }

    pub fn setIflaMtu(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsA.IFLA_MTU, val);
    }

    pub fn hasIflaLink(): bool {
        return _.has(LinkCoreConstsA.IFLA_LINK);
    }

    pub fn getIflaLink(): ([]const u8)? {
        const item = _.find(LinkCoreConstsA.IFLA_LINK) orelse return null;
        return item.value;
    }

    pub fn setIflaLink(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsA.IFLA_LINK, val);
    }

    pub fn hasIflaQdisc(): bool {
        return _.has(LinkCoreConstsA.IFLA_QDISC);
    }

    pub fn getIflaQdisc(): ([]const u8)? {
        const item = _.find(LinkCoreConstsA.IFLA_QDISC) orelse return null;
        return item.value;
    }

    pub fn setIflaQdisc(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsA.IFLA_QDISC, val);
    }

    pub fn hasIflaStats(): bool {
        return _.has(LinkCoreConstsA.IFLA_STATS);
    }

    pub fn getIflaStats(): ([]const u8)? {
        const item = _.find(LinkCoreConstsA.IFLA_STATS) orelse return null;
        return item.value;
    }

    pub fn setIflaStats(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsA.IFLA_STATS, val);
    }

    pub fn hasIflaMaster(): bool {
        return _.has(LinkCoreConstsA.IFLA_MASTER);
    }

    pub fn getIflaMaster(): ([]const u8)? {
        const item = _.find(LinkCoreConstsA.IFLA_MASTER) orelse return null;
        return item.value;
    }

    pub fn setIflaMaster(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsA.IFLA_MASTER, val);
    }

    pub fn hasIflaWireless(): bool {
        return _.has(LinkCoreConstsA.IFLA_WIRELESS);
    }

    pub fn getIflaWireless(): ([]const u8)? {
        const item = _.find(LinkCoreConstsA.IFLA_WIRELESS) orelse return null;
        return item.value;
    }

    pub fn setIflaWireless(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsA.IFLA_WIRELESS, val);
    }

    pub fn hasIflaProtinfo(): bool {
        return _.has(LinkCoreConstsA.IFLA_PROTINFO);
    }

    pub fn getIflaProtinfo(): ([]const u8)? {
        const item = _.find(LinkCoreConstsA.IFLA_PROTINFO) orelse return null;
        return item.value;
    }

    pub fn setIflaProtinfo(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsA.IFLA_PROTINFO, val);
    }

    pub fn hasIflaTxqlen(): bool {
        return _.has(LinkCoreConstsA.IFLA_TXQLEN);
    }

    pub fn getIflaTxqlen(): ([]const u8)? {
        const item = _.find(LinkCoreConstsA.IFLA_TXQLEN) orelse return null;
        return item.value;
    }

    pub fn setIflaTxqlen(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsA.IFLA_TXQLEN, val);
    }

    pub fn hasIflaMap(): bool {
        return _.has(LinkCoreConstsA.IFLA_MAP);
    }

    pub fn getIflaMap(): ([]const u8)? {
        const item = _.find(LinkCoreConstsA.IFLA_MAP) orelse return null;
        return item.value;
    }

    pub fn setIflaMap(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsA.IFLA_MAP, val);
    }

    pub fn hasIflaOperstate(): bool {
        return _.has(LinkCoreConstsA.IFLA_OPERSTATE);
    }

    pub fn getIflaOperstate(): ([]const u8)? {
        const item = _.find(LinkCoreConstsA.IFLA_OPERSTATE) orelse return null;
        return item.value;
    }

    pub fn setIflaOperstate(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsA.IFLA_OPERSTATE, val);
    }

    pub fn hasIflaLinkmode(): bool {
        return _.has(LinkCoreConstsA.IFLA_LINKMODE);
    }

    pub fn getIflaLinkmode(): ([]const u8)? {
        const item = _.find(LinkCoreConstsA.IFLA_LINKMODE) orelse return null;
        return item.value;
    }

    pub fn setIflaLinkmode(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsA.IFLA_LINKMODE, val);
    }

    pub fn hasIflaLinkinfo(): bool {
        return _.has(LinkCoreConstsA.IFLA_LINKINFO);
    }

    pub fn getIflaLinkinfo(): ([]const u8)? {
        const item = _.find(LinkCoreConstsA.IFLA_LINKINFO) orelse return null;
        return item.value;
    }

    pub fn setIflaLinkinfo(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsA.IFLA_LINKINFO, val);
    }

    pub fn hasIflaNetNsPid(): bool {
        return _.has(LinkCoreConstsA.IFLA_NET_NS_PID);
    }

    pub fn getIflaNetNsPid(): ([]const u8)? {
        const item = _.find(LinkCoreConstsA.IFLA_NET_NS_PID) orelse return null;
        return item.value;
    }

    pub fn setIflaNetNsPid(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsA.IFLA_NET_NS_PID, val);
    }

    pub fn hasIflaIfalias(): bool {
        return _.has(LinkCoreConstsA.IFLA_IFALIAS);
    }

    pub fn getIflaIfalias(): ([]const u8)? {
        const item = _.find(LinkCoreConstsA.IFLA_IFALIAS) orelse return null;
        return item.value;
    }

    pub fn setIflaIfalias(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsA.IFLA_IFALIAS, val);
    }

    pub fn hasIflaStats64(): bool {
        return _.has(LinkCoreConstsA.IFLA_STATS64);
    }

    pub fn getIflaStats64(): ([]const u8)? {
        const item = _.find(LinkCoreConstsA.IFLA_STATS64) orelse return null;
        return item.value;
    }

    pub fn setIflaStats64(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsA.IFLA_STATS64, val);
    }

    pub fn hasIflaGroup(): bool {
        return _.has(LinkCoreConstsA.IFLA_GROUP);
    }

    pub fn getIflaGroup(): ([]const u8)? {
        const item = _.find(LinkCoreConstsA.IFLA_GROUP) orelse return null;
        return item.value;
    }

    pub fn setIflaGroup(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsA.IFLA_GROUP, val);
    }

    pub fn hasIflaNetNsFd(): bool {
        return _.has(LinkCoreConstsA.IFLA_NET_NS_FD);
    }

    pub fn getIflaNetNsFd(): ([]const u8)? {
        const item = _.find(LinkCoreConstsA.IFLA_NET_NS_FD) orelse return null;
        return item.value;
    }

    pub fn setIflaNetNsFd(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsA.IFLA_NET_NS_FD, val);
    }

    pub fn hasIflaExtMask(): bool {
        return _.has(LinkCoreConstsA.IFLA_EXT_MASK);
    }

    pub fn getIflaExtMask(): ([]const u8)? {
        const item = _.find(LinkCoreConstsA.IFLA_EXT_MASK) orelse return null;
        return item.value;
    }

    pub fn setIflaExtMask(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsA.IFLA_EXT_MASK, val);
    }

    pub fn hasIflaPromiscuity(): bool {
        return _.has(LinkCoreConstsA.IFLA_PROMISCUITY);
    }

    pub fn getIflaPromiscuity(): ([]const u8)? {
        const item = _.find(LinkCoreConstsA.IFLA_PROMISCUITY) orelse return null;
        return item.value;
    }

    pub fn setIflaPromiscuity(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsA.IFLA_PROMISCUITY, val);
    }

    pub fn hasIflaNumTxQueues(): bool {
        return _.has(LinkCoreConstsA.IFLA_NUM_TX_QUEUES);
    }

    pub fn getIflaNumTxQueues(): ([]const u8)? {
        const item = _.find(LinkCoreConstsA.IFLA_NUM_TX_QUEUES) orelse return null;
        return item.value;
    }

    pub fn setIflaNumTxQueues(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsA.IFLA_NUM_TX_QUEUES, val);
    }

    pub fn hasIflaNumRxQueues(): bool {
        return _.has(LinkCoreConstsA.IFLA_NUM_RX_QUEUES);
    }

    pub fn getIflaNumRxQueues(): ([]const u8)? {
        const item = _.find(LinkCoreConstsA.IFLA_NUM_RX_QUEUES) orelse return null;
        return item.value;
    }

    pub fn setIflaNumRxQueues(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsA.IFLA_NUM_RX_QUEUES, val);
    }

    pub fn hasIflaCarrier(): bool {
        return _.has(LinkCoreConstsA.IFLA_CARRIER);
    }

    pub fn getIflaCarrier(): ([]const u8)? {
        const item = _.find(LinkCoreConstsA.IFLA_CARRIER) orelse return null;
        return item.value;
    }

    pub fn setIflaCarrier(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsA.IFLA_CARRIER, val);
    }

    pub fn hasIflaCarrierChanges(): bool {
        return _.has(LinkCoreConstsA.IFLA_CARRIER_CHANGES);
    }

    pub fn getIflaCarrierChanges(): ([]const u8)? {
        const item = _.find(LinkCoreConstsA.IFLA_CARRIER_CHANGES) orelse return null;
        return item.value;
    }

    pub fn setIflaCarrierChanges(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsA.IFLA_CARRIER_CHANGES, val);
    }

    pub fn hasIflaPhysSwitchId(): bool {
        return _.has(LinkCoreConstsA.IFLA_PHYS_SWITCH_ID);
    }

    pub fn getIflaPhysSwitchId(): ([]const u8)? {
        const item = _.find(LinkCoreConstsA.IFLA_PHYS_SWITCH_ID) orelse return null;
        return item.value;
    }

    pub fn setIflaPhysSwitchId(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsA.IFLA_PHYS_SWITCH_ID, val);
    }

    pub fn hasIflaLinkNetnsid(): bool {
        return _.has(LinkCoreConstsA.IFLA_LINK_NETNSID);
    }

    pub fn getIflaLinkNetnsid(): ([]const u8)? {
        const item = _.find(LinkCoreConstsA.IFLA_LINK_NETNSID) orelse return null;
        return item.value;
    }

    pub fn setIflaLinkNetnsid(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsA.IFLA_LINK_NETNSID, val);
    }

    pub fn hasIflaProtoDown(): bool {
        return _.has(LinkCoreConstsA.IFLA_PROTO_DOWN);
    }

    pub fn getIflaProtoDown(): ([]const u8)? {
        const item = _.find(LinkCoreConstsA.IFLA_PROTO_DOWN) orelse return null;
        return item.value;
    }

    pub fn setIflaProtoDown(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsA.IFLA_PROTO_DOWN, val);
    }

    pub fn hasIflaGsoMaxSegs(): bool {
        return _.has(LinkCoreConstsA.IFLA_GSO_MAX_SEGS);
    }

    pub fn getIflaGsoMaxSegs(): ([]const u8)? {
        const item = _.find(LinkCoreConstsA.IFLA_GSO_MAX_SEGS) orelse return null;
        return item.value;
    }

    pub fn setIflaGsoMaxSegs(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsA.IFLA_GSO_MAX_SEGS, val);
    }

    pub fn hasIflaGsoMaxSize(): bool {
        return _.has(LinkCoreConstsA.IFLA_GSO_MAX_SIZE);
    }

    pub fn getIflaGsoMaxSize(): ([]const u8)? {
        const item = _.find(LinkCoreConstsA.IFLA_GSO_MAX_SIZE) orelse return null;
        return item.value;
    }

    pub fn setIflaGsoMaxSize(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsA.IFLA_GSO_MAX_SIZE, val);
    }

    pub fn hasIflaXdp(): bool {
        return _.has(LinkCoreConstsA.IFLA_XDP);
    }

    pub fn getIflaXdp(): ([]const u8)? {
        const item = _.find(LinkCoreConstsA.IFLA_XDP) orelse return null;
        return item.value;
    }

    pub fn setIflaXdp(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsA.IFLA_XDP, val);
    }

    pub fn hasIflaEvent(): bool {
        return _.has(LinkCoreConstsA.IFLA_EVENT);
    }

    pub fn getIflaEvent(): ([]const u8)? {
        const item = _.find(LinkCoreConstsA.IFLA_EVENT) orelse return null;
        return item.value;
    }

    pub fn setIflaEvent(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsA.IFLA_EVENT, val);
    }

    pub fn hasIflaNewNetnsid(): bool {
        return _.has(LinkCoreConstsA.IFLA_NEW_NETNSID);
    }

    pub fn getIflaNewNetnsid(): ([]const u8)? {
        const item = _.find(LinkCoreConstsA.IFLA_NEW_NETNSID) orelse return null;
        return item.value;
    }

    pub fn setIflaNewNetnsid(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsA.IFLA_NEW_NETNSID, val);
    }

    pub fn hasIflaIfNetnsid(): bool {
        return _.has(LinkCoreConstsA.IFLA_IF_NETNSID);
    }

    pub fn getIflaIfNetnsid(): ([]const u8)? {
        const item = _.find(LinkCoreConstsA.IFLA_IF_NETNSID) orelse return null;
        return item.value;
    }

    pub fn setIflaIfNetnsid(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsA.IFLA_IF_NETNSID, val);
    }

    pub fn hasIflaCarrierUpCount(): bool {
        return _.has(LinkCoreConstsA.IFLA_CARRIER_UP_COUNT);
    }

    pub fn getIflaCarrierUpCount(): ([]const u8)? {
        const item = _.find(LinkCoreConstsA.IFLA_CARRIER_UP_COUNT) orelse return null;
        return item.value;
    }

    pub fn setIflaCarrierUpCount(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsA.IFLA_CARRIER_UP_COUNT, val);
    }

    pub fn hasIflaCarrierDownCount(): bool {
        return _.has(LinkCoreConstsA.IFLA_CARRIER_DOWN_COUNT);
    }

    pub fn getIflaCarrierDownCount(): ([]const u8)? {
        const item = _.find(LinkCoreConstsA.IFLA_CARRIER_DOWN_COUNT) orelse return null;
        return item.value;
    }

    pub fn setIflaCarrierDownCount(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsA.IFLA_CARRIER_DOWN_COUNT, val);
    }

    pub fn hasIflaNewIfindex(): bool {
        return _.has(LinkCoreConstsA.IFLA_NEW_IFINDEX);
    }

    pub fn getIflaNewIfindex(): ([]const u8)? {
        const item = _.find(LinkCoreConstsA.IFLA_NEW_IFINDEX) orelse return null;
        return item.value;
    }

    pub fn setIflaNewIfindex(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsA.IFLA_NEW_IFINDEX, val);
    }

    pub fn hasIflaMinMtu(): bool {
        return _.has(LinkCoreConstsA.IFLA_MIN_MTU);
    }

    pub fn getIflaMinMtu(): ([]const u8)? {
        const item = _.find(LinkCoreConstsA.IFLA_MIN_MTU) orelse return null;
        return item.value;
    }

    pub fn setIflaMinMtu(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsA.IFLA_MIN_MTU, val);
    }

    pub fn hasIflaMaxMtu(): bool {
        return _.has(LinkCoreConstsA.IFLA_MAX_MTU);
    }

    pub fn getIflaMaxMtu(): ([]const u8)? {
        const item = _.find(LinkCoreConstsA.IFLA_MAX_MTU) orelse return null;
        return item.value;
    }

    pub fn setIflaMaxMtu(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsA.IFLA_MAX_MTU, val);
    }

    pub fn hasIflaPropList(): bool {
        return _.has(LinkCoreConstsA.IFLA_PROP_LIST);
    }

    pub fn getIflaPropList(): ([]const u8)? {
        const item = _.find(LinkCoreConstsA.IFLA_PROP_LIST) orelse return null;
        return item.value;
    }

    pub fn setIflaPropList(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsA.IFLA_PROP_LIST, val);
    }

    pub fn hasIflaPermAddress(): bool {
        return _.has(LinkCoreConstsA.IFLA_PERM_ADDRESS);
    }

    pub fn getIflaPermAddress(): ([]const u8)? {
        const item = _.find(LinkCoreConstsA.IFLA_PERM_ADDRESS) orelse return null;
        return item.value;
    }

    pub fn setIflaPermAddress(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsA.IFLA_PERM_ADDRESS, val);
    }

    pub fn hasIflaProtoDownReason(): bool {
        return _.has(LinkCoreConstsA.IFLA_PROTO_DOWN_REASON);
    }

    pub fn getIflaProtoDownReason(): ([]const u8)? {
        const item = _.find(LinkCoreConstsA.IFLA_PROTO_DOWN_REASON) orelse return null;
        return item.value;
    }

    pub fn setIflaProtoDownReason(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsA.IFLA_PROTO_DOWN_REASON, val);
    }

    pub fn hasIflaParentDevName(): bool {
        return _.has(LinkCoreConstsA.IFLA_PARENT_DEV_NAME);
    }

    pub fn getIflaParentDevName(): ([]const u8)? {
        const item = _.find(LinkCoreConstsA.IFLA_PARENT_DEV_NAME) orelse return null;
        return item.value;
    }

    pub fn setIflaParentDevName(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsA.IFLA_PARENT_DEV_NAME, val);
    }

    pub fn hasIflaParentDevBusName(): bool {
        return _.has(LinkCoreConstsA.IFLA_PARENT_DEV_BUS_NAME);
    }

    pub fn getIflaParentDevBusName(): ([]const u8)? {
        const item = _.find(LinkCoreConstsA.IFLA_PARENT_DEV_BUS_NAME) orelse return null;
        return item.value;
    }

    pub fn setIflaParentDevBusName(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsA.IFLA_PARENT_DEV_BUS_NAME, val);
    }

    pub fn hasIflaGroMaxSize(): bool {
        return _.has(LinkCoreConstsA.IFLA_GRO_MAX_SIZE);
    }

    pub fn getIflaGroMaxSize(): ([]const u8)? {
        const item = _.find(LinkCoreConstsA.IFLA_GRO_MAX_SIZE) orelse return null;
        return item.value;
    }

    pub fn setIflaGroMaxSize(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsA.IFLA_GRO_MAX_SIZE, val);
    }

    pub fn hasIflaTsoMaxSize(): bool {
        return _.has(LinkCoreConstsA.IFLA_TSO_MAX_SIZE);
    }

    pub fn getIflaTsoMaxSize(): ([]const u8)? {
        const item = _.find(LinkCoreConstsA.IFLA_TSO_MAX_SIZE) orelse return null;
        return item.value;
    }

    pub fn setIflaTsoMaxSize(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsA.IFLA_TSO_MAX_SIZE, val);
    }

    pub fn hasIflaTsoMaxSegs(): bool {
        return _.has(LinkCoreConstsA.IFLA_TSO_MAX_SEGS);
    }

    pub fn getIflaTsoMaxSegs(): ([]const u8)? {
        const item = _.find(LinkCoreConstsA.IFLA_TSO_MAX_SEGS) orelse return null;
        return item.value;
    }

    pub fn setIflaTsoMaxSegs(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsA.IFLA_TSO_MAX_SEGS, val);
    }

    pub fn hasIflaAllmulti(): bool {
        return _.has(LinkCoreConstsA.IFLA_ALLMULTI);
    }

    pub fn getIflaAllmulti(): ([]const u8)? {
        const item = _.find(LinkCoreConstsA.IFLA_ALLMULTI) orelse return null;
        return item.value;
    }

    pub fn setIflaAllmulti(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsA.IFLA_ALLMULTI, val);
    }

    pub fn hasIflaDevlinkPort(): bool {
        return _.has(LinkCoreConstsA.IFLA_DEVLINK_PORT);
    }

    pub fn getIflaDevlinkPort(): ([]const u8)? {
        const item = _.find(LinkCoreConstsA.IFLA_DEVLINK_PORT) orelse return null;
        return item.value;
    }

    pub fn setIflaDevlinkPort(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsA.IFLA_DEVLINK_PORT, val);
    }

    pub fn hasIflaGsoIpv4MaxSize(): bool {
        return _.has(LinkCoreConstsA.IFLA_GSO_IPV4_MAX_SIZE);
    }

    pub fn getIflaGsoIpv4MaxSize(): ([]const u8)? {
        const item = _.find(LinkCoreConstsA.IFLA_GSO_IPV4_MAX_SIZE) orelse return null;
        return item.value;
    }

    pub fn setIflaGsoIpv4MaxSize(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsA.IFLA_GSO_IPV4_MAX_SIZE, val);
    }

    pub fn hasIflaGroIpv4MaxSize(): bool {
        return _.has(LinkCoreConstsA.IFLA_GRO_IPV4_MAX_SIZE);
    }

    pub fn getIflaGroIpv4MaxSize(): ([]const u8)? {
        const item = _.find(LinkCoreConstsA.IFLA_GRO_IPV4_MAX_SIZE) orelse return null;
        return item.value;
    }

    pub fn setIflaGroIpv4MaxSize(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsA.IFLA_GRO_IPV4_MAX_SIZE, val);
    }

    pub fn hasIflaDpllPin(): bool {
        return _.has(LinkCoreConstsA.IFLA_DPLL_PIN);
    }

    pub fn getIflaDpllPin(): ([]const u8)? {
        const item = _.find(LinkCoreConstsA.IFLA_DPLL_PIN) orelse return null;
        return item.value;
    }

    pub fn setIflaDpllPin(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsA.IFLA_DPLL_PIN, val);
    }

    pub fn hasIflaNetnsImmutable(): bool {
        return _.has(LinkCoreConstsA.IFLA_NETNS_IMMUTABLE);
    }

    pub fn getIflaNetnsImmutable(): ([]const u8)? {
        const item = _.find(LinkCoreConstsA.IFLA_NETNS_IMMUTABLE) orelse return null;
        return item.value;
    }

    pub fn setIflaNetnsImmutable(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsA.IFLA_NETNS_IMMUTABLE, val);
    }

    pub fn hasDevlinkAttrBusName(): bool {
        return _.has(LinkCoreConstsA.DEVLINK_ATTR_BUS_NAME);
    }

    pub fn getDevlinkAttrBusName(): ([]const u8)? {
        const item = _.find(LinkCoreConstsA.DEVLINK_ATTR_BUS_NAME) orelse return null;
        return item.value;
    }

    pub fn setDevlinkAttrBusName(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsA.DEVLINK_ATTR_BUS_NAME, val);
    }

    pub fn hasDevlinkAttrDevName(): bool {
        return _.has(LinkCoreConstsA.DEVLINK_ATTR_DEV_NAME);
    }

    pub fn getDevlinkAttrDevName(): ([]const u8)? {
        const item = _.find(LinkCoreConstsA.DEVLINK_ATTR_DEV_NAME) orelse return null;
        return item.value;
    }

    pub fn setDevlinkAttrDevName(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsA.DEVLINK_ATTR_DEV_NAME, val);
    }

    pub fn hasIflaProtoDownReasonMask(): bool {
        return _.has(LinkCoreConstsA.IFLA_PROTO_DOWN_REASON_MASK);
    }

    pub fn getIflaProtoDownReasonMask(): ([]const u8)? {
        const item = _.find(LinkCoreConstsA.IFLA_PROTO_DOWN_REASON_MASK) orelse return null;
        return item.value;
    }

    pub fn setIflaProtoDownReasonMask(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsA.IFLA_PROTO_DOWN_REASON_MASK, val);
    }

    pub fn hasIflaProtoDownReasonValue(): bool {
        return _.has(LinkCoreConstsA.IFLA_PROTO_DOWN_REASON_VALUE);
    }

    pub fn getIflaProtoDownReasonValue(): ([]const u8)? {
        const item = _.find(LinkCoreConstsA.IFLA_PROTO_DOWN_REASON_VALUE) orelse return null;
        return item.value;
    }

    pub fn setIflaProtoDownReasonValue(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsA.IFLA_PROTO_DOWN_REASON_VALUE, val);
    }

    pub fn hasDpllAPinId(): bool {
        return _.has(LinkCoreConstsA.DPLL_A_PIN_ID);
    }

    pub fn getDpllAPinId(): ([]const u8)? {
        const item = _.find(LinkCoreConstsA.DPLL_A_PIN_ID) orelse return null;
        return item.value;
    }

    pub fn setDpllAPinId(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsA.DPLL_A_PIN_ID, val);
    }

    pub fn hasArphrdNetrom(): bool {
        return _.has(LinkCoreConstsA.ARPHRD_NETROM);
    }

    pub fn getArphrdNetrom(): ([]const u8)? {
        const item = _.find(LinkCoreConstsA.ARPHRD_NETROM) orelse return null;
        return item.value;
    }

    pub fn setArphrdNetrom(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsA.ARPHRD_NETROM, val);
    }

    pub fn hasArphrdEther(): bool {
        return _.has(LinkCoreConstsA.ARPHRD_ETHER);
    }

    pub fn getArphrdEther(): ([]const u8)? {
        const item = _.find(LinkCoreConstsA.ARPHRD_ETHER) orelse return null;
        return item.value;
    }

    pub fn setArphrdEther(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsA.ARPHRD_ETHER, val);
    }

    pub fn hasArphrdEether(): bool {
        return _.has(LinkCoreConstsA.ARPHRD_EETHER);
    }

    pub fn getArphrdEether(): ([]const u8)? {
        const item = _.find(LinkCoreConstsA.ARPHRD_EETHER) orelse return null;
        return item.value;
    }

    pub fn setArphrdEether(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsA.ARPHRD_EETHER, val);
    }

    pub fn hasArphrdAx25(): bool {
        return _.has(LinkCoreConstsA.ARPHRD_AX25);
    }

    pub fn getArphrdAx25(): ([]const u8)? {
        const item = _.find(LinkCoreConstsA.ARPHRD_AX25) orelse return null;
        return item.value;
    }

    pub fn setArphrdAx25(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsA.ARPHRD_AX25, val);
    }

    pub fn hasArphrdPronet(): bool {
        return _.has(LinkCoreConstsA.ARPHRD_PRONET);
    }

    pub fn getArphrdPronet(): ([]const u8)? {
        const item = _.find(LinkCoreConstsA.ARPHRD_PRONET) orelse return null;
        return item.value;
    }

    pub fn setArphrdPronet(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsA.ARPHRD_PRONET, val);
    }

    pub fn hasArphrdChaos(): bool {
        return _.has(LinkCoreConstsA.ARPHRD_CHAOS);
    }

    pub fn getArphrdChaos(): ([]const u8)? {
        const item = _.find(LinkCoreConstsA.ARPHRD_CHAOS) orelse return null;
        return item.value;
    }

    pub fn setArphrdChaos(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsA.ARPHRD_CHAOS, val);
    }

    pub fn hasArphrdIeee802(): bool {
        return _.has(LinkCoreConstsA.ARPHRD_IEEE802);
    }

    pub fn getArphrdIeee802(): ([]const u8)? {
        const item = _.find(LinkCoreConstsA.ARPHRD_IEEE802) orelse return null;
        return item.value;
    }

    pub fn setArphrdIeee802(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsA.ARPHRD_IEEE802, val);
    }

    pub fn hasArphrdArcnet(): bool {
        return _.has(LinkCoreConstsA.ARPHRD_ARCNET);
    }

    pub fn getArphrdArcnet(): ([]const u8)? {
        const item = _.find(LinkCoreConstsA.ARPHRD_ARCNET) orelse return null;
        return item.value;
    }

    pub fn setArphrdArcnet(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsA.ARPHRD_ARCNET, val);
    }

    pub fn hasArphrdAppletlk(): bool {
        return _.has(LinkCoreConstsA.ARPHRD_APPLETLK);
    }

    pub fn getArphrdAppletlk(): ([]const u8)? {
        const item = _.find(LinkCoreConstsA.ARPHRD_APPLETLK) orelse return null;
        return item.value;
    }

    pub fn setArphrdAppletlk(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsA.ARPHRD_APPLETLK, val);
    }

    pub fn hasArphrdDlci(): bool {
        return _.has(LinkCoreConstsA.ARPHRD_DLCI);
    }

    pub fn getArphrdDlci(): ([]const u8)? {
        const item = _.find(LinkCoreConstsA.ARPHRD_DLCI) orelse return null;
        return item.value;
    }

    pub fn setArphrdDlci(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsA.ARPHRD_DLCI, val);
    }

    pub fn hasArphrdAtm(): bool {
        return _.has(LinkCoreConstsA.ARPHRD_ATM);
    }

    pub fn getArphrdAtm(): ([]const u8)? {
        const item = _.find(LinkCoreConstsA.ARPHRD_ATM) orelse return null;
        return item.value;
    }

    pub fn setArphrdAtm(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsA.ARPHRD_ATM, val);
    }

    pub fn hasArphrdMetricom(): bool {
        return _.has(LinkCoreConstsA.ARPHRD_METRICOM);
    }

    pub fn getArphrdMetricom(): ([]const u8)? {
        const item = _.find(LinkCoreConstsA.ARPHRD_METRICOM) orelse return null;
        return item.value;
    }

    pub fn setArphrdMetricom(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsA.ARPHRD_METRICOM, val);
    }

    pub fn hasArphrdIeee1394(): bool {
        return _.has(LinkCoreConstsA.ARPHRD_IEEE1394);
    }

    pub fn getArphrdIeee1394(): ([]const u8)? {
        const item = _.find(LinkCoreConstsA.ARPHRD_IEEE1394) orelse return null;
        return item.value;
    }

    pub fn setArphrdIeee1394(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsA.ARPHRD_IEEE1394, val);
    }

    pub fn hasArphrdEui64(): bool {
        return _.has(LinkCoreConstsA.ARPHRD_EUI64);
    }

    pub fn getArphrdEui64(): ([]const u8)? {
        const item = _.find(LinkCoreConstsA.ARPHRD_EUI64) orelse return null;
        return item.value;
    }

    pub fn setArphrdEui64(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsA.ARPHRD_EUI64, val);
    }

    pub fn hasArphrdInfiniband(): bool {
        return _.has(LinkCoreConstsA.ARPHRD_INFINIBAND);
    }

    pub fn getArphrdInfiniband(): ([]const u8)? {
        const item = _.find(LinkCoreConstsA.ARPHRD_INFINIBAND) orelse return null;
        return item.value;
    }

    pub fn setArphrdInfiniband(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsA.ARPHRD_INFINIBAND, val);
    }

    pub fn hasArphrdSlip(): bool {
        return _.has(LinkCoreConstsA.ARPHRD_SLIP);
    }

    pub fn getArphrdSlip(): ([]const u8)? {
        const item = _.find(LinkCoreConstsA.ARPHRD_SLIP) orelse return null;
        return item.value;
    }

    pub fn setArphrdSlip(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsA.ARPHRD_SLIP, val);
    }

    pub fn hasArphrdCslip(): bool {
        return _.has(LinkCoreConstsA.ARPHRD_CSLIP);
    }

    pub fn getArphrdCslip(): ([]const u8)? {
        const item = _.find(LinkCoreConstsA.ARPHRD_CSLIP) orelse return null;
        return item.value;
    }

    pub fn setArphrdCslip(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsA.ARPHRD_CSLIP, val);
    }

    pub fn hasArphrdSlip6(): bool {
        return _.has(LinkCoreConstsA.ARPHRD_SLIP6);
    }

    pub fn getArphrdSlip6(): ([]const u8)? {
        const item = _.find(LinkCoreConstsA.ARPHRD_SLIP6) orelse return null;
        return item.value;
    }

    pub fn setArphrdSlip6(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsA.ARPHRD_SLIP6, val);
    }

    pub fn hasArphrdCslip6(): bool {
        return _.has(LinkCoreConstsA.ARPHRD_CSLIP6);
    }

    pub fn getArphrdCslip6(): ([]const u8)? {
        const item = _.find(LinkCoreConstsA.ARPHRD_CSLIP6) orelse return null;
        return item.value;
    }

    pub fn setArphrdCslip6(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsA.ARPHRD_CSLIP6, val);
    }

    pub fn hasArphrdRsrvd(): bool {
        return _.has(LinkCoreConstsA.ARPHRD_RSRVD);
    }

    pub fn getArphrdRsrvd(): ([]const u8)? {
        const item = _.find(LinkCoreConstsA.ARPHRD_RSRVD) orelse return null;
        return item.value;
    }

    pub fn setArphrdRsrvd(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsA.ARPHRD_RSRVD, val);
    }

    pub fn hasArphrdAdapt(): bool {
        return _.has(LinkCoreConstsA.ARPHRD_ADAPT);
    }

    pub fn getArphrdAdapt(): ([]const u8)? {
        const item = _.find(LinkCoreConstsA.ARPHRD_ADAPT) orelse return null;
        return item.value;
    }

    pub fn setArphrdAdapt(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsA.ARPHRD_ADAPT, val);
    }

    pub fn hasArphrdRose(): bool {
        return _.has(LinkCoreConstsA.ARPHRD_ROSE);
    }

    pub fn getArphrdRose(): ([]const u8)? {
        const item = _.find(LinkCoreConstsA.ARPHRD_ROSE) orelse return null;
        return item.value;
    }

    pub fn setArphrdRose(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsA.ARPHRD_ROSE, val);
    }

    pub fn hasArphrdX25(): bool {
        return _.has(LinkCoreConstsA.ARPHRD_X25);
    }

    pub fn getArphrdX25(): ([]const u8)? {
        const item = _.find(LinkCoreConstsA.ARPHRD_X25) orelse return null;
        return item.value;
    }

    pub fn setArphrdX25(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsA.ARPHRD_X25, val);
    }

    pub fn hasArphrdHwx25(): bool {
        return _.has(LinkCoreConstsA.ARPHRD_HWX25);
    }

    pub fn getArphrdHwx25(): ([]const u8)? {
        const item = _.find(LinkCoreConstsA.ARPHRD_HWX25) orelse return null;
        return item.value;
    }

    pub fn setArphrdHwx25(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsA.ARPHRD_HWX25, val);
    }

    pub fn hasArphrdPpp(): bool {
        return _.has(LinkCoreConstsA.ARPHRD_PPP);
    }

    pub fn getArphrdPpp(): ([]const u8)? {
        const item = _.find(LinkCoreConstsA.ARPHRD_PPP) orelse return null;
        return item.value;
    }

    pub fn setArphrdPpp(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsA.ARPHRD_PPP, val);
    }

    pub fn hasArphrdCisco(): bool {
        return _.has(LinkCoreConstsA.ARPHRD_CISCO);
    }

    pub fn getArphrdCisco(): ([]const u8)? {
        const item = _.find(LinkCoreConstsA.ARPHRD_CISCO) orelse return null;
        return item.value;
    }

    pub fn setArphrdCisco(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsA.ARPHRD_CISCO, val);
    }

    pub fn hasArphrdLapb(): bool {
        return _.has(LinkCoreConstsA.ARPHRD_LAPB);
    }

    pub fn getArphrdLapb(): ([]const u8)? {
        const item = _.find(LinkCoreConstsA.ARPHRD_LAPB) orelse return null;
        return item.value;
    }

    pub fn setArphrdLapb(*_, val: []const u8): void! {
        try _.setRaw(LinkCoreConstsA.ARPHRD_LAPB, val);
    }
}

/// Fixed-layout RTNetlink binary structure (96 bytes).
pub struct LinkStats32 {
    rx_packets: u32 = 0;
    tx_packets: u32 = 0;
    rx_bytes: u32 = 0;
    tx_bytes: u32 = 0;
    rx_errors: u32 = 0;
    tx_errors: u32 = 0;
    rx_dropped: u32 = 0;
    tx_dropped: u32 = 0;
    multicast: u32 = 0;
    collisions: u32 = 0;
    rx_length_errors: u32 = 0;
    rx_over_errors: u32 = 0;
    rx_crc_errors: u32 = 0;
    rx_frame_errors: u32 = 0;
    rx_fifo_errors: u32 = 0;
    rx_missed_errors: u32 = 0;
    tx_aborted_errors: u32 = 0;
    tx_carrier_errors: u32 = 0;
    tx_fifo_errors: u32 = 0;
    tx_heartbeat_errors: u32 = 0;
    tx_window_errors: u32 = 0;
    rx_compressed: u32 = 0;
    tx_compressed: u32 = 0;
    rx_nohandler: u32 = 0;

    pub const WIRE_LEN: usize = 96;

    pub static fn parse(b: []const u8): LinkStats32! {
        if (b.len < WIRE_LEN) return RouteDecodeErr.BufferTooSmall;
        return .{
            .rx_packets = try readU32LeSafe(b[0..4]),
            .tx_packets = try readU32LeSafe(b[4..8]),
            .rx_bytes = try readU32LeSafe(b[8..12]),
            .tx_bytes = try readU32LeSafe(b[12..16]),
            .rx_errors = try readU32LeSafe(b[16..20]),
            .tx_errors = try readU32LeSafe(b[20..24]),
            .rx_dropped = try readU32LeSafe(b[24..28]),
            .tx_dropped = try readU32LeSafe(b[28..32]),
            .multicast = try readU32LeSafe(b[32..36]),
            .collisions = try readU32LeSafe(b[36..40]),
            .rx_length_errors = try readU32LeSafe(b[40..44]),
            .rx_over_errors = try readU32LeSafe(b[44..48]),
            .rx_crc_errors = try readU32LeSafe(b[48..52]),
            .rx_frame_errors = try readU32LeSafe(b[52..56]),
            .rx_fifo_errors = try readU32LeSafe(b[56..60]),
            .rx_missed_errors = try readU32LeSafe(b[60..64]),
            .tx_aborted_errors = try readU32LeSafe(b[64..68]),
            .tx_carrier_errors = try readU32LeSafe(b[68..72]),
            .tx_fifo_errors = try readU32LeSafe(b[72..76]),
            .tx_heartbeat_errors = try readU32LeSafe(b[76..80]),
            .tx_window_errors = try readU32LeSafe(b[80..84]),
            .rx_compressed = try readU32LeSafe(b[84..88]),
            .tx_compressed = try readU32LeSafe(b[88..92]),
            .rx_nohandler = try readU32LeSafe(b[92..96]),
        };
    }

    pub fn emit(buf: *RouteWireBuf): void! {
        try buf.writeU32Le(_.rx_packets);
        try buf.writeU32Le(_.tx_packets);
        try buf.writeU32Le(_.rx_bytes);
        try buf.writeU32Le(_.tx_bytes);
        try buf.writeU32Le(_.rx_errors);
        try buf.writeU32Le(_.tx_errors);
        try buf.writeU32Le(_.rx_dropped);
        try buf.writeU32Le(_.tx_dropped);
        try buf.writeU32Le(_.multicast);
        try buf.writeU32Le(_.collisions);
        try buf.writeU32Le(_.rx_length_errors);
        try buf.writeU32Le(_.rx_over_errors);
        try buf.writeU32Le(_.rx_crc_errors);
        try buf.writeU32Le(_.rx_frame_errors);
        try buf.writeU32Le(_.rx_fifo_errors);
        try buf.writeU32Le(_.rx_missed_errors);
        try buf.writeU32Le(_.tx_aborted_errors);
        try buf.writeU32Le(_.tx_carrier_errors);
        try buf.writeU32Le(_.tx_fifo_errors);
        try buf.writeU32Le(_.tx_heartbeat_errors);
        try buf.writeU32Le(_.tx_window_errors);
        try buf.writeU32Le(_.rx_compressed);
        try buf.writeU32Le(_.tx_compressed);
        try buf.writeU32Le(_.rx_nohandler);
    }

    pub fn toBytes(allocator: std.mem.Allocator): ([]u8)! {
        let buf = RouteWireBuf.init(allocator);
        errdefer buf.deinit();
        try _.emit(&buf);
        return buf.toOwnedSlice();
    }
}
