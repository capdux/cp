// RTNetlink Bonding link info constants and codec.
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

pub const BondConsts = struct {
    pub const IFLA_EVENT_BONDING_FAILOVER: u32 = 3;
    pub const IFLA_EVENT_BONDING_OPTIONS: u32 = 6;
    pub const IFLA_BOND_AD_INFO_AGGREGATOR: u16 = 1;
    pub const IFLA_BOND_AD_INFO_NUM_PORTS: u16 = 2;
    pub const IFLA_BOND_AD_INFO_ACTOR_KEY: u16 = 3;
    pub const IFLA_BOND_AD_INFO_PARTNER_KEY: u16 = 4;
    pub const IFLA_BOND_AD_INFO_PARTNER_MAC: u16 = 5;
    pub const IFLA_BOND_MODE: u16 = 1;
    pub const IFLA_BOND_ACTIVE_PORT: u16 = 2;
    pub const IFLA_BOND_MIIMON: u16 = 3;
    pub const IFLA_BOND_UPDELAY: u16 = 4;
    pub const IFLA_BOND_DOWNDELAY: u16 = 5;
    pub const IFLA_BOND_USE_CARRIER: u16 = 6;
    pub const IFLA_BOND_ARP_INTERVAL: u16 = 7;
    pub const IFLA_BOND_ARP_IP_TARGET: u16 = 8;
    pub const IFLA_BOND_ARP_VALIDATE: u16 = 9;
    pub const IFLA_BOND_ARP_ALL_TARGETS: u16 = 10;
    pub const IFLA_BOND_PRIMARY: u16 = 11;
    pub const IFLA_BOND_PRIMARY_RESELECT: u16 = 12;
    pub const IFLA_BOND_FAIL_OVER_MAC: u16 = 13;
    pub const IFLA_BOND_XMIT_HASH_POLICY: u16 = 14;
    pub const IFLA_BOND_RESEND_IGMP: u16 = 15;
    pub const IFLA_BOND_NUM_PEER_NOTIF: u16 = 16;
    pub const IFLA_BOND_ALL_PORTS_ACTIVE: u16 = 17;
    pub const IFLA_BOND_MIN_LINKS: u16 = 18;
    pub const IFLA_BOND_LP_INTERVAL: u16 = 19;
    pub const IFLA_BOND_PACKETS_PER_PORT: u16 = 20;
    pub const IFLA_BOND_AD_LACP_RATE: u16 = 21;
    pub const IFLA_BOND_AD_SELECT: u16 = 22;
    pub const IFLA_BOND_AD_INFO: u16 = 23;
    pub const IFLA_BOND_AD_ACTOR_SYS_PRIO: u16 = 24;
    pub const IFLA_BOND_AD_USER_PORT_KEY: u16 = 25;
    pub const IFLA_BOND_AD_ACTOR_SYSTEM: u16 = 26;
    pub const IFLA_BOND_TLB_DYNAMIC_LB: u16 = 27;
    pub const IFLA_BOND_PEER_NOTIF_DELAY: u16 = 28;
    pub const IFLA_BOND_AD_LACP_ACTIVE: u16 = 29;
    pub const IFLA_BOND_MISSED_MAX: u16 = 30;
    pub const IFLA_BOND_NS_IP6_TARGET: u16 = 31;
    pub const IFLA_BOND_COUPLED_CONTROL: u16 = 32;
    pub const IFLA_BOND_BROADCAST_NEIGH: u16 = 33;
    pub const IFLA_BOND_LACP_STRICT: u16 = 34;
    pub const BOND_MODE_ROUNDROBIN: u8 = 0;
    pub const BOND_MODE_ACTIVEBACKUP: u8 = 1;
    pub const BOND_MODE_XOR: u8 = 2;
    pub const BOND_MODE_BROADCAST: u8 = 3;
    pub const BOND_MODE_8023AD: u8 = 4;
    pub const BOND_MODE_TLB: u8 = 5;
    pub const BOND_MODE_ALB: u8 = 6;
    pub const BOND_STATE_ACTIVE: u8 = 0;
    pub const BOND_STATE_BACKUP: u8 = 1;
    pub const BOND_ARP_VALIDATE_NONE: u32 = 0;
    pub const BOND_XMIT_POLICY_LAYER2: u8 = 0;
    pub const BOND_XMIT_POLICY_LAYER34: u8 = 1;
    pub const BOND_XMIT_POLICY_LAYER23: u8 = 2;
    pub const BOND_XMIT_POLICY_ENCAP23: u8 = 3;
    pub const BOND_XMIT_POLICY_ENCAP34: u8 = 4;
    pub const BOND_XMIT_POLICY_VLAN_SRCMAC: u8 = 5;
    pub const BOND_OPT_ARP_ALL_TARGETS_ANY: u32 = 0;
    pub const BOND_OPT_ARP_ALL_TARGETS_ALL: u32 = 1;
    pub const BOND_PRI_RESELECT_ALWAYS: u8 = 0;
    pub const BOND_PRI_RESELECT_BETTER: u8 = 1;
    pub const BOND_PRI_RESELECT_FAILURE: u8 = 2;
    pub const BOND_FOM_NONE: u8 = 0;
    pub const BOND_FOM_ACTIVE: u8 = 1;
    pub const BOND_FOM_FOLLOW: u8 = 2;
    pub const BOND_ALL_PORT_ACTIVE_DROPPED: u8 = 0;
    pub const BOND_ALL_PORT_ACTIVE_DELIEVERD: u8 = 1;
    pub const AD_LACP_SLOW: u8 = 0;
    pub const AD_LACP_FAST: u8 = 1;
    pub const BOND_AD_STABLE: u8 = 0;
    pub const BOND_AD_BANDWIDTH: u8 = 1;
    pub const BOND_AD_COUNT: u8 = 2;
    pub const BOND_AD_ACTOR_PORT_PRIO: u8 = 3;
    pub const IFLA_BOND_PORT_STATE_ACTIVE: u8 = 0;
    pub const IFLA_BOND_PORT_STATE_BACKUP: u8 = 1;
    pub const IFLA_BOND_PORT_MII_STATUS_UP: u8 = 0;
    pub const IFLA_BOND_PORT_MII_STATUS_GOING_DOWN: u8 = 1;
    pub const IFLA_BOND_PORT_MII_STATUS_DOWN: u8 = 2;
    pub const IFLA_BOND_PORT_MII_STATUS_GOING_BACK: u8 = 3;
    pub const AD_CHURN_MONITOR: u8 = 0;
    pub const AD_CHURN: u8 = 1;
    pub const AD_NO_CHURN: u8 = 2;
    pub const IFLA_BOND_PORT_STATE: u16 = 1;
    pub const IFLA_BOND_PORT_MII_STATUS: u16 = 2;
    pub const IFLA_BOND_PORT_LINK_FAILURE_COUNT: u16 = 3;
    pub const IFLA_BOND_PORT_PERM_HWADDR: u16 = 4;
    pub const IFLA_BOND_PORT_QUEUE_ID: u16 = 5;
    pub const IFLA_BOND_PORT_AD_AGGREGATOR_ID: u16 = 6;
    pub const IFLA_BOND_PORT_AD_ACTOR_OPER_PORT_STATE: u16 = 7;
    pub const IFLA_BOND_PORT_AD_PARTNER_OPER_PORT_STATE: u16 = 8;
    pub const IFLA_BOND_PORT_PRIO: u16 = 9;
    pub const IFLA_BOND_PORT_ACTOR_PORT_PRIO: u16 = 10;
    pub const IFLA_BOND_PORT_AD_CHURN_ACTOR_STATE: u16 = 11;
    pub const IFLA_BOND_PORT_AD_CHURN_PARTNER_STATE: u16 = 12;
    pub const MACSEC_OFFLOAD_OFF: u8 = 0;
    pub const MACSEC_OFFLOAD_PHY: u8 = 1;
    pub const MACSEC_OFFLOAD_MAC: u8 = 2;

    pub fn nameOf(val: u32): []const u8 {
        return switch (val) {
            IFLA_EVENT_BONDING_FAILOVER => "IFLA_EVENT_BONDING_FAILOVER",
            IFLA_EVENT_BONDING_OPTIONS => "IFLA_EVENT_BONDING_OPTIONS",
            BOND_ARP_VALIDATE_NONE => "BOND_ARP_VALIDATE_NONE",
            BOND_OPT_ARP_ALL_TARGETS_ALL => "BOND_OPT_ARP_ALL_TARGETS_ALL",
            else => "UNKNOWN",
        };
    }

    pub fn isKnown(val: u32): bool {
        return switch (val) {
            IFLA_EVENT_BONDING_FAILOVER => true,
            IFLA_EVENT_BONDING_OPTIONS => true,
            BOND_ARP_VALIDATE_NONE => true,
            BOND_OPT_ARP_ALL_TARGETS_ALL => true,
            else => false,
        };
    }

    pub fn count(): usize {
        return 97;
    }
};

/// Typed RTNetlink NLA codec for BondInfoCodec attributes.
pub struct BondInfoCodec {
    allocator: std.mem.Allocator;
    items: std.ArrayListUnmanaged(RawRouteNla);

    pub static fn init(allocator: std.mem.Allocator): BondInfoCodec {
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

    pub static fn parse(allocator: std.mem.Allocator, payload: []const u8): BondInfoCodec! {
        const items = try parseRawNlas(allocator, payload);
        return .{ .allocator = allocator, .items = items };
    }

    pub fn hasIflaBondAdInfoAggregator(): bool {
        return _.has(BondConsts.IFLA_BOND_AD_INFO_AGGREGATOR);
    }

    pub fn getIflaBondAdInfoAggregator(): ([]const u8)? {
        const item = _.find(BondConsts.IFLA_BOND_AD_INFO_AGGREGATOR) orelse return null;
        return item.value;
    }

    pub fn setIflaBondAdInfoAggregator(*_, val: []const u8): void! {
        try _.setRaw(BondConsts.IFLA_BOND_AD_INFO_AGGREGATOR, val);
    }

    pub fn hasIflaBondAdInfoNumPorts(): bool {
        return _.has(BondConsts.IFLA_BOND_AD_INFO_NUM_PORTS);
    }

    pub fn getIflaBondAdInfoNumPorts(): ([]const u8)? {
        const item = _.find(BondConsts.IFLA_BOND_AD_INFO_NUM_PORTS) orelse return null;
        return item.value;
    }

    pub fn setIflaBondAdInfoNumPorts(*_, val: []const u8): void! {
        try _.setRaw(BondConsts.IFLA_BOND_AD_INFO_NUM_PORTS, val);
    }

    pub fn hasIflaBondAdInfoActorKey(): bool {
        return _.has(BondConsts.IFLA_BOND_AD_INFO_ACTOR_KEY);
    }

    pub fn getIflaBondAdInfoActorKey(): ([]const u8)? {
        const item = _.find(BondConsts.IFLA_BOND_AD_INFO_ACTOR_KEY) orelse return null;
        return item.value;
    }

    pub fn setIflaBondAdInfoActorKey(*_, val: []const u8): void! {
        try _.setRaw(BondConsts.IFLA_BOND_AD_INFO_ACTOR_KEY, val);
    }

    pub fn hasIflaBondAdInfoPartnerKey(): bool {
        return _.has(BondConsts.IFLA_BOND_AD_INFO_PARTNER_KEY);
    }

    pub fn getIflaBondAdInfoPartnerKey(): ([]const u8)? {
        const item = _.find(BondConsts.IFLA_BOND_AD_INFO_PARTNER_KEY) orelse return null;
        return item.value;
    }

    pub fn setIflaBondAdInfoPartnerKey(*_, val: []const u8): void! {
        try _.setRaw(BondConsts.IFLA_BOND_AD_INFO_PARTNER_KEY, val);
    }

    pub fn hasIflaBondAdInfoPartnerMac(): bool {
        return _.has(BondConsts.IFLA_BOND_AD_INFO_PARTNER_MAC);
    }

    pub fn getIflaBondAdInfoPartnerMac(): ([]const u8)? {
        const item = _.find(BondConsts.IFLA_BOND_AD_INFO_PARTNER_MAC) orelse return null;
        return item.value;
    }

    pub fn setIflaBondAdInfoPartnerMac(*_, val: []const u8): void! {
        try _.setRaw(BondConsts.IFLA_BOND_AD_INFO_PARTNER_MAC, val);
    }

    pub fn hasIflaBondMode(): bool {
        return _.has(BondConsts.IFLA_BOND_MODE);
    }

    pub fn getIflaBondMode(): ([]const u8)? {
        const item = _.find(BondConsts.IFLA_BOND_MODE) orelse return null;
        return item.value;
    }

    pub fn setIflaBondMode(*_, val: []const u8): void! {
        try _.setRaw(BondConsts.IFLA_BOND_MODE, val);
    }

    pub fn hasIflaBondActivePort(): bool {
        return _.has(BondConsts.IFLA_BOND_ACTIVE_PORT);
    }

    pub fn getIflaBondActivePort(): ([]const u8)? {
        const item = _.find(BondConsts.IFLA_BOND_ACTIVE_PORT) orelse return null;
        return item.value;
    }

    pub fn setIflaBondActivePort(*_, val: []const u8): void! {
        try _.setRaw(BondConsts.IFLA_BOND_ACTIVE_PORT, val);
    }

    pub fn hasIflaBondMiimon(): bool {
        return _.has(BondConsts.IFLA_BOND_MIIMON);
    }

    pub fn getIflaBondMiimon(): ([]const u8)? {
        const item = _.find(BondConsts.IFLA_BOND_MIIMON) orelse return null;
        return item.value;
    }

    pub fn setIflaBondMiimon(*_, val: []const u8): void! {
        try _.setRaw(BondConsts.IFLA_BOND_MIIMON, val);
    }

    pub fn hasIflaBondUpdelay(): bool {
        return _.has(BondConsts.IFLA_BOND_UPDELAY);
    }

    pub fn getIflaBondUpdelay(): ([]const u8)? {
        const item = _.find(BondConsts.IFLA_BOND_UPDELAY) orelse return null;
        return item.value;
    }

    pub fn setIflaBondUpdelay(*_, val: []const u8): void! {
        try _.setRaw(BondConsts.IFLA_BOND_UPDELAY, val);
    }

    pub fn hasIflaBondDowndelay(): bool {
        return _.has(BondConsts.IFLA_BOND_DOWNDELAY);
    }

    pub fn getIflaBondDowndelay(): ([]const u8)? {
        const item = _.find(BondConsts.IFLA_BOND_DOWNDELAY) orelse return null;
        return item.value;
    }

    pub fn setIflaBondDowndelay(*_, val: []const u8): void! {
        try _.setRaw(BondConsts.IFLA_BOND_DOWNDELAY, val);
    }

    pub fn hasIflaBondUseCarrier(): bool {
        return _.has(BondConsts.IFLA_BOND_USE_CARRIER);
    }

    pub fn getIflaBondUseCarrier(): ([]const u8)? {
        const item = _.find(BondConsts.IFLA_BOND_USE_CARRIER) orelse return null;
        return item.value;
    }

    pub fn setIflaBondUseCarrier(*_, val: []const u8): void! {
        try _.setRaw(BondConsts.IFLA_BOND_USE_CARRIER, val);
    }

    pub fn hasIflaBondArpInterval(): bool {
        return _.has(BondConsts.IFLA_BOND_ARP_INTERVAL);
    }

    pub fn getIflaBondArpInterval(): ([]const u8)? {
        const item = _.find(BondConsts.IFLA_BOND_ARP_INTERVAL) orelse return null;
        return item.value;
    }

    pub fn setIflaBondArpInterval(*_, val: []const u8): void! {
        try _.setRaw(BondConsts.IFLA_BOND_ARP_INTERVAL, val);
    }

    pub fn hasIflaBondArpIpTarget(): bool {
        return _.has(BondConsts.IFLA_BOND_ARP_IP_TARGET);
    }

    pub fn getIflaBondArpIpTarget(): ([]const u8)? {
        const item = _.find(BondConsts.IFLA_BOND_ARP_IP_TARGET) orelse return null;
        return item.value;
    }

    pub fn setIflaBondArpIpTarget(*_, val: []const u8): void! {
        try _.setRaw(BondConsts.IFLA_BOND_ARP_IP_TARGET, val);
    }

    pub fn hasIflaBondArpValidate(): bool {
        return _.has(BondConsts.IFLA_BOND_ARP_VALIDATE);
    }

    pub fn getIflaBondArpValidate(): ([]const u8)? {
        const item = _.find(BondConsts.IFLA_BOND_ARP_VALIDATE) orelse return null;
        return item.value;
    }

    pub fn setIflaBondArpValidate(*_, val: []const u8): void! {
        try _.setRaw(BondConsts.IFLA_BOND_ARP_VALIDATE, val);
    }

    pub fn hasIflaBondArpAllTargets(): bool {
        return _.has(BondConsts.IFLA_BOND_ARP_ALL_TARGETS);
    }

    pub fn getIflaBondArpAllTargets(): ([]const u8)? {
        const item = _.find(BondConsts.IFLA_BOND_ARP_ALL_TARGETS) orelse return null;
        return item.value;
    }

    pub fn setIflaBondArpAllTargets(*_, val: []const u8): void! {
        try _.setRaw(BondConsts.IFLA_BOND_ARP_ALL_TARGETS, val);
    }

    pub fn hasIflaBondPrimary(): bool {
        return _.has(BondConsts.IFLA_BOND_PRIMARY);
    }

    pub fn getIflaBondPrimary(): ([]const u8)? {
        const item = _.find(BondConsts.IFLA_BOND_PRIMARY) orelse return null;
        return item.value;
    }

    pub fn setIflaBondPrimary(*_, val: []const u8): void! {
        try _.setRaw(BondConsts.IFLA_BOND_PRIMARY, val);
    }

    pub fn hasIflaBondPrimaryReselect(): bool {
        return _.has(BondConsts.IFLA_BOND_PRIMARY_RESELECT);
    }

    pub fn getIflaBondPrimaryReselect(): ([]const u8)? {
        const item = _.find(BondConsts.IFLA_BOND_PRIMARY_RESELECT) orelse return null;
        return item.value;
    }

    pub fn setIflaBondPrimaryReselect(*_, val: []const u8): void! {
        try _.setRaw(BondConsts.IFLA_BOND_PRIMARY_RESELECT, val);
    }

    pub fn hasIflaBondFailOverMac(): bool {
        return _.has(BondConsts.IFLA_BOND_FAIL_OVER_MAC);
    }

    pub fn getIflaBondFailOverMac(): ([]const u8)? {
        const item = _.find(BondConsts.IFLA_BOND_FAIL_OVER_MAC) orelse return null;
        return item.value;
    }

    pub fn setIflaBondFailOverMac(*_, val: []const u8): void! {
        try _.setRaw(BondConsts.IFLA_BOND_FAIL_OVER_MAC, val);
    }

    pub fn hasIflaBondXmitHashPolicy(): bool {
        return _.has(BondConsts.IFLA_BOND_XMIT_HASH_POLICY);
    }

    pub fn getIflaBondXmitHashPolicy(): ([]const u8)? {
        const item = _.find(BondConsts.IFLA_BOND_XMIT_HASH_POLICY) orelse return null;
        return item.value;
    }

    pub fn setIflaBondXmitHashPolicy(*_, val: []const u8): void! {
        try _.setRaw(BondConsts.IFLA_BOND_XMIT_HASH_POLICY, val);
    }

    pub fn hasIflaBondResendIgmp(): bool {
        return _.has(BondConsts.IFLA_BOND_RESEND_IGMP);
    }

    pub fn getIflaBondResendIgmp(): ([]const u8)? {
        const item = _.find(BondConsts.IFLA_BOND_RESEND_IGMP) orelse return null;
        return item.value;
    }

    pub fn setIflaBondResendIgmp(*_, val: []const u8): void! {
        try _.setRaw(BondConsts.IFLA_BOND_RESEND_IGMP, val);
    }

    pub fn hasIflaBondNumPeerNotif(): bool {
        return _.has(BondConsts.IFLA_BOND_NUM_PEER_NOTIF);
    }

    pub fn getIflaBondNumPeerNotif(): ([]const u8)? {
        const item = _.find(BondConsts.IFLA_BOND_NUM_PEER_NOTIF) orelse return null;
        return item.value;
    }

    pub fn setIflaBondNumPeerNotif(*_, val: []const u8): void! {
        try _.setRaw(BondConsts.IFLA_BOND_NUM_PEER_NOTIF, val);
    }

    pub fn hasIflaBondAllPortsActive(): bool {
        return _.has(BondConsts.IFLA_BOND_ALL_PORTS_ACTIVE);
    }

    pub fn getIflaBondAllPortsActive(): ([]const u8)? {
        const item = _.find(BondConsts.IFLA_BOND_ALL_PORTS_ACTIVE) orelse return null;
        return item.value;
    }

    pub fn setIflaBondAllPortsActive(*_, val: []const u8): void! {
        try _.setRaw(BondConsts.IFLA_BOND_ALL_PORTS_ACTIVE, val);
    }

    pub fn hasIflaBondMinLinks(): bool {
        return _.has(BondConsts.IFLA_BOND_MIN_LINKS);
    }

    pub fn getIflaBondMinLinks(): ([]const u8)? {
        const item = _.find(BondConsts.IFLA_BOND_MIN_LINKS) orelse return null;
        return item.value;
    }

    pub fn setIflaBondMinLinks(*_, val: []const u8): void! {
        try _.setRaw(BondConsts.IFLA_BOND_MIN_LINKS, val);
    }

    pub fn hasIflaBondLpInterval(): bool {
        return _.has(BondConsts.IFLA_BOND_LP_INTERVAL);
    }

    pub fn getIflaBondLpInterval(): ([]const u8)? {
        const item = _.find(BondConsts.IFLA_BOND_LP_INTERVAL) orelse return null;
        return item.value;
    }

    pub fn setIflaBondLpInterval(*_, val: []const u8): void! {
        try _.setRaw(BondConsts.IFLA_BOND_LP_INTERVAL, val);
    }

    pub fn hasIflaBondPacketsPerPort(): bool {
        return _.has(BondConsts.IFLA_BOND_PACKETS_PER_PORT);
    }

    pub fn getIflaBondPacketsPerPort(): ([]const u8)? {
        const item = _.find(BondConsts.IFLA_BOND_PACKETS_PER_PORT) orelse return null;
        return item.value;
    }

    pub fn setIflaBondPacketsPerPort(*_, val: []const u8): void! {
        try _.setRaw(BondConsts.IFLA_BOND_PACKETS_PER_PORT, val);
    }

    pub fn hasIflaBondAdLacpRate(): bool {
        return _.has(BondConsts.IFLA_BOND_AD_LACP_RATE);
    }

    pub fn getIflaBondAdLacpRate(): ([]const u8)? {
        const item = _.find(BondConsts.IFLA_BOND_AD_LACP_RATE) orelse return null;
        return item.value;
    }

    pub fn setIflaBondAdLacpRate(*_, val: []const u8): void! {
        try _.setRaw(BondConsts.IFLA_BOND_AD_LACP_RATE, val);
    }

    pub fn hasIflaBondAdSelect(): bool {
        return _.has(BondConsts.IFLA_BOND_AD_SELECT);
    }

    pub fn getIflaBondAdSelect(): ([]const u8)? {
        const item = _.find(BondConsts.IFLA_BOND_AD_SELECT) orelse return null;
        return item.value;
    }

    pub fn setIflaBondAdSelect(*_, val: []const u8): void! {
        try _.setRaw(BondConsts.IFLA_BOND_AD_SELECT, val);
    }

    pub fn hasIflaBondAdInfo(): bool {
        return _.has(BondConsts.IFLA_BOND_AD_INFO);
    }

    pub fn getIflaBondAdInfo(): ([]const u8)? {
        const item = _.find(BondConsts.IFLA_BOND_AD_INFO) orelse return null;
        return item.value;
    }

    pub fn setIflaBondAdInfo(*_, val: []const u8): void! {
        try _.setRaw(BondConsts.IFLA_BOND_AD_INFO, val);
    }

    pub fn hasIflaBondAdActorSysPrio(): bool {
        return _.has(BondConsts.IFLA_BOND_AD_ACTOR_SYS_PRIO);
    }

    pub fn getIflaBondAdActorSysPrio(): ([]const u8)? {
        const item = _.find(BondConsts.IFLA_BOND_AD_ACTOR_SYS_PRIO) orelse return null;
        return item.value;
    }

    pub fn setIflaBondAdActorSysPrio(*_, val: []const u8): void! {
        try _.setRaw(BondConsts.IFLA_BOND_AD_ACTOR_SYS_PRIO, val);
    }

    pub fn hasIflaBondAdUserPortKey(): bool {
        return _.has(BondConsts.IFLA_BOND_AD_USER_PORT_KEY);
    }

    pub fn getIflaBondAdUserPortKey(): ([]const u8)? {
        const item = _.find(BondConsts.IFLA_BOND_AD_USER_PORT_KEY) orelse return null;
        return item.value;
    }

    pub fn setIflaBondAdUserPortKey(*_, val: []const u8): void! {
        try _.setRaw(BondConsts.IFLA_BOND_AD_USER_PORT_KEY, val);
    }

    pub fn hasIflaBondAdActorSystem(): bool {
        return _.has(BondConsts.IFLA_BOND_AD_ACTOR_SYSTEM);
    }

    pub fn getIflaBondAdActorSystem(): ([]const u8)? {
        const item = _.find(BondConsts.IFLA_BOND_AD_ACTOR_SYSTEM) orelse return null;
        return item.value;
    }

    pub fn setIflaBondAdActorSystem(*_, val: []const u8): void! {
        try _.setRaw(BondConsts.IFLA_BOND_AD_ACTOR_SYSTEM, val);
    }

    pub fn hasIflaBondTlbDynamicLb(): bool {
        return _.has(BondConsts.IFLA_BOND_TLB_DYNAMIC_LB);
    }

    pub fn getIflaBondTlbDynamicLb(): ([]const u8)? {
        const item = _.find(BondConsts.IFLA_BOND_TLB_DYNAMIC_LB) orelse return null;
        return item.value;
    }

    pub fn setIflaBondTlbDynamicLb(*_, val: []const u8): void! {
        try _.setRaw(BondConsts.IFLA_BOND_TLB_DYNAMIC_LB, val);
    }

    pub fn hasIflaBondPeerNotifDelay(): bool {
        return _.has(BondConsts.IFLA_BOND_PEER_NOTIF_DELAY);
    }

    pub fn getIflaBondPeerNotifDelay(): ([]const u8)? {
        const item = _.find(BondConsts.IFLA_BOND_PEER_NOTIF_DELAY) orelse return null;
        return item.value;
    }

    pub fn setIflaBondPeerNotifDelay(*_, val: []const u8): void! {
        try _.setRaw(BondConsts.IFLA_BOND_PEER_NOTIF_DELAY, val);
    }

    pub fn hasIflaBondAdLacpActive(): bool {
        return _.has(BondConsts.IFLA_BOND_AD_LACP_ACTIVE);
    }

    pub fn getIflaBondAdLacpActive(): ([]const u8)? {
        const item = _.find(BondConsts.IFLA_BOND_AD_LACP_ACTIVE) orelse return null;
        return item.value;
    }

    pub fn setIflaBondAdLacpActive(*_, val: []const u8): void! {
        try _.setRaw(BondConsts.IFLA_BOND_AD_LACP_ACTIVE, val);
    }

    pub fn hasIflaBondMissedMax(): bool {
        return _.has(BondConsts.IFLA_BOND_MISSED_MAX);
    }

    pub fn getIflaBondMissedMax(): ([]const u8)? {
        const item = _.find(BondConsts.IFLA_BOND_MISSED_MAX) orelse return null;
        return item.value;
    }

    pub fn setIflaBondMissedMax(*_, val: []const u8): void! {
        try _.setRaw(BondConsts.IFLA_BOND_MISSED_MAX, val);
    }

    pub fn hasIflaBondNsIp6Target(): bool {
        return _.has(BondConsts.IFLA_BOND_NS_IP6_TARGET);
    }

    pub fn getIflaBondNsIp6Target(): ([]const u8)? {
        const item = _.find(BondConsts.IFLA_BOND_NS_IP6_TARGET) orelse return null;
        return item.value;
    }

    pub fn setIflaBondNsIp6Target(*_, val: []const u8): void! {
        try _.setRaw(BondConsts.IFLA_BOND_NS_IP6_TARGET, val);
    }

    pub fn hasIflaBondCoupledControl(): bool {
        return _.has(BondConsts.IFLA_BOND_COUPLED_CONTROL);
    }

    pub fn getIflaBondCoupledControl(): ([]const u8)? {
        const item = _.find(BondConsts.IFLA_BOND_COUPLED_CONTROL) orelse return null;
        return item.value;
    }

    pub fn setIflaBondCoupledControl(*_, val: []const u8): void! {
        try _.setRaw(BondConsts.IFLA_BOND_COUPLED_CONTROL, val);
    }

    pub fn hasIflaBondBroadcastNeigh(): bool {
        return _.has(BondConsts.IFLA_BOND_BROADCAST_NEIGH);
    }

    pub fn getIflaBondBroadcastNeigh(): ([]const u8)? {
        const item = _.find(BondConsts.IFLA_BOND_BROADCAST_NEIGH) orelse return null;
        return item.value;
    }

    pub fn setIflaBondBroadcastNeigh(*_, val: []const u8): void! {
        try _.setRaw(BondConsts.IFLA_BOND_BROADCAST_NEIGH, val);
    }

    pub fn hasIflaBondLacpStrict(): bool {
        return _.has(BondConsts.IFLA_BOND_LACP_STRICT);
    }

    pub fn getIflaBondLacpStrict(): ([]const u8)? {
        const item = _.find(BondConsts.IFLA_BOND_LACP_STRICT) orelse return null;
        return item.value;
    }

    pub fn setIflaBondLacpStrict(*_, val: []const u8): void! {
        try _.setRaw(BondConsts.IFLA_BOND_LACP_STRICT, val);
    }

    pub fn hasIflaBondPortState(): bool {
        return _.has(BondConsts.IFLA_BOND_PORT_STATE);
    }

    pub fn getIflaBondPortState(): ([]const u8)? {
        const item = _.find(BondConsts.IFLA_BOND_PORT_STATE) orelse return null;
        return item.value;
    }

    pub fn setIflaBondPortState(*_, val: []const u8): void! {
        try _.setRaw(BondConsts.IFLA_BOND_PORT_STATE, val);
    }

    pub fn hasIflaBondPortMiiStatus(): bool {
        return _.has(BondConsts.IFLA_BOND_PORT_MII_STATUS);
    }

    pub fn getIflaBondPortMiiStatus(): ([]const u8)? {
        const item = _.find(BondConsts.IFLA_BOND_PORT_MII_STATUS) orelse return null;
        return item.value;
    }

    pub fn setIflaBondPortMiiStatus(*_, val: []const u8): void! {
        try _.setRaw(BondConsts.IFLA_BOND_PORT_MII_STATUS, val);
    }

    pub fn hasIflaBondPortLinkFailureCount(): bool {
        return _.has(BondConsts.IFLA_BOND_PORT_LINK_FAILURE_COUNT);
    }

    pub fn getIflaBondPortLinkFailureCount(): ([]const u8)? {
        const item = _.find(BondConsts.IFLA_BOND_PORT_LINK_FAILURE_COUNT) orelse return null;
        return item.value;
    }

    pub fn setIflaBondPortLinkFailureCount(*_, val: []const u8): void! {
        try _.setRaw(BondConsts.IFLA_BOND_PORT_LINK_FAILURE_COUNT, val);
    }

    pub fn hasIflaBondPortPermHwaddr(): bool {
        return _.has(BondConsts.IFLA_BOND_PORT_PERM_HWADDR);
    }

    pub fn getIflaBondPortPermHwaddr(): ([]const u8)? {
        const item = _.find(BondConsts.IFLA_BOND_PORT_PERM_HWADDR) orelse return null;
        return item.value;
    }

    pub fn setIflaBondPortPermHwaddr(*_, val: []const u8): void! {
        try _.setRaw(BondConsts.IFLA_BOND_PORT_PERM_HWADDR, val);
    }

    pub fn hasIflaBondPortQueueId(): bool {
        return _.has(BondConsts.IFLA_BOND_PORT_QUEUE_ID);
    }

    pub fn getIflaBondPortQueueId(): ([]const u8)? {
        const item = _.find(BondConsts.IFLA_BOND_PORT_QUEUE_ID) orelse return null;
        return item.value;
    }

    pub fn setIflaBondPortQueueId(*_, val: []const u8): void! {
        try _.setRaw(BondConsts.IFLA_BOND_PORT_QUEUE_ID, val);
    }

    pub fn hasIflaBondPortAdAggregatorId(): bool {
        return _.has(BondConsts.IFLA_BOND_PORT_AD_AGGREGATOR_ID);
    }

    pub fn getIflaBondPortAdAggregatorId(): ([]const u8)? {
        const item = _.find(BondConsts.IFLA_BOND_PORT_AD_AGGREGATOR_ID) orelse return null;
        return item.value;
    }

    pub fn setIflaBondPortAdAggregatorId(*_, val: []const u8): void! {
        try _.setRaw(BondConsts.IFLA_BOND_PORT_AD_AGGREGATOR_ID, val);
    }

    pub fn hasIflaBondPortAdActorOperPortState(): bool {
        return _.has(BondConsts.IFLA_BOND_PORT_AD_ACTOR_OPER_PORT_STATE);
    }

    pub fn getIflaBondPortAdActorOperPortState(): ([]const u8)? {
        const item = _.find(BondConsts.IFLA_BOND_PORT_AD_ACTOR_OPER_PORT_STATE) orelse return null;
        return item.value;
    }

    pub fn setIflaBondPortAdActorOperPortState(*_, val: []const u8): void! {
        try _.setRaw(BondConsts.IFLA_BOND_PORT_AD_ACTOR_OPER_PORT_STATE, val);
    }

    pub fn hasIflaBondPortAdPartnerOperPortState(): bool {
        return _.has(BondConsts.IFLA_BOND_PORT_AD_PARTNER_OPER_PORT_STATE);
    }

    pub fn getIflaBondPortAdPartnerOperPortState(): ([]const u8)? {
        const item = _.find(BondConsts.IFLA_BOND_PORT_AD_PARTNER_OPER_PORT_STATE) orelse return null;
        return item.value;
    }

    pub fn setIflaBondPortAdPartnerOperPortState(*_, val: []const u8): void! {
        try _.setRaw(BondConsts.IFLA_BOND_PORT_AD_PARTNER_OPER_PORT_STATE, val);
    }

    pub fn hasIflaBondPortPrio(): bool {
        return _.has(BondConsts.IFLA_BOND_PORT_PRIO);
    }

    pub fn getIflaBondPortPrio(): ([]const u8)? {
        const item = _.find(BondConsts.IFLA_BOND_PORT_PRIO) orelse return null;
        return item.value;
    }

    pub fn setIflaBondPortPrio(*_, val: []const u8): void! {
        try _.setRaw(BondConsts.IFLA_BOND_PORT_PRIO, val);
    }

    pub fn hasIflaBondPortActorPortPrio(): bool {
        return _.has(BondConsts.IFLA_BOND_PORT_ACTOR_PORT_PRIO);
    }

    pub fn getIflaBondPortActorPortPrio(): ([]const u8)? {
        const item = _.find(BondConsts.IFLA_BOND_PORT_ACTOR_PORT_PRIO) orelse return null;
        return item.value;
    }

    pub fn setIflaBondPortActorPortPrio(*_, val: []const u8): void! {
        try _.setRaw(BondConsts.IFLA_BOND_PORT_ACTOR_PORT_PRIO, val);
    }

    pub fn hasIflaBondPortAdChurnActorState(): bool {
        return _.has(BondConsts.IFLA_BOND_PORT_AD_CHURN_ACTOR_STATE);
    }

    pub fn getIflaBondPortAdChurnActorState(): ([]const u8)? {
        const item = _.find(BondConsts.IFLA_BOND_PORT_AD_CHURN_ACTOR_STATE) orelse return null;
        return item.value;
    }

    pub fn setIflaBondPortAdChurnActorState(*_, val: []const u8): void! {
        try _.setRaw(BondConsts.IFLA_BOND_PORT_AD_CHURN_ACTOR_STATE, val);
    }

    pub fn hasIflaBondPortAdChurnPartnerState(): bool {
        return _.has(BondConsts.IFLA_BOND_PORT_AD_CHURN_PARTNER_STATE);
    }

    pub fn getIflaBondPortAdChurnPartnerState(): ([]const u8)? {
        const item = _.find(BondConsts.IFLA_BOND_PORT_AD_CHURN_PARTNER_STATE) orelse return null;
        return item.value;
    }

    pub fn setIflaBondPortAdChurnPartnerState(*_, val: []const u8): void! {
        try _.setRaw(BondConsts.IFLA_BOND_PORT_AD_CHURN_PARTNER_STATE, val);
    }
}

/// Fixed-layout RTNetlink binary structure (14 bytes).
pub struct BondAdInfo {
    aggregator: u16 = 0;
    num_ports: u16 = 0;
    actor_key: u16 = 0;
    partner_key: u16 = 0;
    partner_mac_hi: u32 = 0;
    partner_mac_lo: u16 = 0;

    pub const WIRE_LEN: usize = 14;

    pub static fn parse(b: []const u8): BondAdInfo! {
        if (b.len < WIRE_LEN) return RouteDecodeErr.BufferTooSmall;
        return .{
            .aggregator = try readU16LeSafe(b[0..2]),
            .num_ports = try readU16LeSafe(b[2..4]),
            .actor_key = try readU16LeSafe(b[4..6]),
            .partner_key = try readU16LeSafe(b[6..8]),
            .partner_mac_hi = try readU32LeSafe(b[8..12]),
            .partner_mac_lo = try readU16LeSafe(b[12..14]),
        };
    }

    pub fn emit(buf: *RouteWireBuf): void! {
        try buf.writeU16Le(_.aggregator);
        try buf.writeU16Le(_.num_ports);
        try buf.writeU16Le(_.actor_key);
        try buf.writeU16Le(_.partner_key);
        try buf.writeU32Le(_.partner_mac_hi);
        try buf.writeU16Le(_.partner_mac_lo);
    }

    pub fn toBytes(allocator: std.mem.Allocator): ([]u8)! {
        let buf = RouteWireBuf.init(allocator);
        errdefer buf.deinit();
        try _.emit(&buf);
        return buf.toOwnedSlice();
    }
}
