// RTNetlink Bridge & BridgePort link info constants and codec.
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

pub const BridgeConsts = struct {
    pub const IFLA_BROADCAST: u16 = 2;
    pub const IFLA_BRIDGE_FLAGS: u16 = 0;
    pub const IFLA_BRIDGE_MODE: u16 = 1;
    pub const IFLA_BRIDGE_VLAN_INFO: u16 = 2;
    pub const IFLA_BRIDGE_VLAN_TUNNEL_INFO: u16 = 3;
    pub const BRIDGE_VLAN_INFO_CONTROLLER: u16 = 1 << 0;
    pub const BRIDGE_VLAN_INFO_PVID: u16 = 1 << 1;
    pub const BRIDGE_VLAN_INFO_UNTAGGED: u16 = 1 << 2;
    pub const BRIDGE_VLAN_INFO_RANGE_BEGIN: u16 = 1 << 3;
    pub const BRIDGE_VLAN_INFO_RANGE_END: u16 = 1 << 4;
    pub const BRIDGE_VLAN_INFO_BRENTRY: u16 = 1 << 5;
    pub const BRIDGE_VLAN_INFO_ONLY_OPTS: u16 = 1 << 6;
    pub const BRIDGE_FLAGS_CONTROLLER: u16 = 1;
    pub const BRIDGE_FLAGS_SELF: u16 = 2;
    pub const BRIDGE_MODE_VEB: u16 = 0;
    pub const BRIDGE_MODE_VEPA: u16 = 1;
    pub const IFLA_BRIDGE_VLAN_TUNNEL_ID: u16 = 1;
    pub const IFLA_BRIDGE_VLAN_TUNNEL_VID: u16 = 2;
    pub const IFLA_BRIDGE_VLAN_TUNNEL_FLAGS: u16 = 3;
    pub const IFLA_BR_FORWARD_DELAY: u16 = 1;
    pub const IFLA_BR_HELLO_TIME: u16 = 2;
    pub const IFLA_BR_MAX_AGE: u16 = 3;
    pub const IFLA_BR_AGEING_TIME: u16 = 4;
    pub const IFLA_BR_STP_STATE: u16 = 5;
    pub const IFLA_BR_PRIORITY: u16 = 6;
    pub const IFLA_BR_VLAN_FILTERING: u16 = 7;
    pub const IFLA_BR_VLAN_PROTOCOL: u16 = 8;
    pub const IFLA_BR_GROUP_FWD_MASK: u16 = 9;
    pub const IFLA_BR_ROOT_ID: u16 = 10;
    pub const IFLA_BR_BRIDGE_ID: u16 = 11;
    pub const IFLA_BR_ROOT_PORT: u16 = 12;
    pub const IFLA_BR_ROOT_PATH_COST: u16 = 13;
    pub const IFLA_BR_TOPOLOGY_CHANGE: u16 = 14;
    pub const IFLA_BR_TOPOLOGY_CHANGE_DETECTED: u16 = 15;
    pub const IFLA_BR_HELLO_TIMER: u16 = 16;
    pub const IFLA_BR_TCN_TIMER: u16 = 17;
    pub const IFLA_BR_TOPOLOGY_CHANGE_TIMER: u16 = 18;
    pub const IFLA_BR_GC_TIMER: u16 = 19;
    pub const IFLA_BR_GROUP_ADDR: u16 = 20;
    pub const IFLA_BR_FDB_FLUSH: u16 = 21;
    pub const IFLA_BR_MCAST_ROUTER: u16 = 22;
    pub const IFLA_BR_MCAST_SNOOPING: u16 = 23;
    pub const IFLA_BR_MCAST_QUERY_USE_IFADDR: u16 = 24;
    pub const IFLA_BR_MCAST_QUERIER: u16 = 25;
    pub const IFLA_BR_MCAST_HASH_ELASTICITY: u16 = 26;
    pub const IFLA_BR_MCAST_HASH_MAX: u16 = 27;
    pub const IFLA_BR_MCAST_LAST_MEMBER_CNT: u16 = 28;
    pub const IFLA_BR_MCAST_STARTUP_QUERY_CNT: u16 = 29;
    pub const IFLA_BR_MCAST_LAST_MEMBER_INTVL: u16 = 30;
    pub const IFLA_BR_MCAST_MEMBERSHIP_INTVL: u16 = 31;
    pub const IFLA_BR_MCAST_QUERIER_INTVL: u16 = 32;
    pub const IFLA_BR_MCAST_QUERY_INTVL: u16 = 33;
    pub const IFLA_BR_MCAST_QUERY_RESPONSE_INTVL: u16 = 34;
    pub const IFLA_BR_MCAST_STARTUP_QUERY_INTVL: u16 = 35;
    pub const IFLA_BR_NF_CALL_IPTABLES: u16 = 36;
    pub const IFLA_BR_NF_CALL_IP6TABLES: u16 = 37;
    pub const IFLA_BR_NF_CALL_ARPTABLES: u16 = 38;
    pub const IFLA_BR_VLAN_DEFAULT_PVID: u16 = 39;
    pub const IFLA_BR_VLAN_STATS_ENABLED: u16 = 41;
    pub const IFLA_BR_MCAST_STATS_ENABLED: u16 = 42;
    pub const IFLA_BR_MCAST_IGMP_VERSION: u16 = 43;
    pub const IFLA_BR_MCAST_MLD_VERSION: u16 = 44;
    pub const IFLA_BR_VLAN_STATS_PER_PORT: u16 = 45;
    pub const IFLA_BR_MULTI_BOOLOPT: u16 = 46;
    pub const IFLA_BR_MCAST_QUERIER_STATE: u16 = 47;
    pub const IFLA_BR_FDB_N_LEARNED: u16 = 48;
    pub const IFLA_BR_FDB_MAX_LEARNED: u16 = 49;
    pub const IFLA_BR_STP_MODE: u16 = 50;
    pub const BRIDGE_QUERIER_IP_ADDRESS: u16 = 1;
    pub const BRIDGE_QUERIER_IP_PORT: u16 = 2;
    pub const BRIDGE_QUERIER_IP_OTHER_TIMER: u16 = 3;
    pub const BRIDGE_QUERIER_IPV6_ADDRESS: u16 = 5;
    pub const BRIDGE_QUERIER_IPV6_PORT: u16 = 6;
    pub const BRIDGE_QUERIER_IPV6_OTHER_TIMER: u16 = 7;
    pub const BR_NO_STP: u32 = 0;
    pub const BR_KERNEL_STP: u32 = 1;
    pub const BR_USER_STP: u32 = 2;
    pub const BR_STP_MODE_AUTO: u32 = 0;
    pub const BR_STP_MODE_USER: u32 = 1;
    pub const BR_STP_MODE_KERNEL: u32 = 2;
    pub const MDB_RTR_TYPE_DISABLED: u8 = 0;
    pub const MDB_RTR_TYPE_TEMP_QUERY: u8 = 1;
    pub const MDB_RTR_TYPE_PERM: u8 = 2;
    pub const MDB_RTR_TYPE_TEMP: u8 = 3;
    pub const BR_BOOLOPT_MDB_OFFLOAD_FAIL_NOTIFICATION: u32 = 1 << 3;
    pub const IFLA_BRPORT_STATE: u16 = 1;
    pub const IFLA_BRPORT_PRIORITY: u16 = 2;
    pub const IFLA_BRPORT_COST: u16 = 3;
    pub const IFLA_BRPORT_MODE: u16 = 4;
    pub const IFLA_BRPORT_GUARD: u16 = 5;
    pub const IFLA_BRPORT_PROTECT: u16 = 6;
    pub const IFLA_BRPORT_FAST_LEAVE: u16 = 7;
    pub const IFLA_BRPORT_LEARNING: u16 = 8;
    pub const IFLA_BRPORT_UNICAST_FLOOD: u16 = 9;
    pub const IFLA_BRPORT_PROXYARP: u16 = 10;
    pub const IFLA_BRPORT_PROXYARP_WIFI: u16 = 12;
    pub const IFLA_BRPORT_ROOT_ID: u16 = 13;
    pub const IFLA_BRPORT_BRIDGE_ID: u16 = 14;
    pub const IFLA_BRPORT_DESIGNATED_PORT: u16 = 15;
    pub const IFLA_BRPORT_DESIGNATED_COST: u16 = 16;
    pub const IFLA_BRPORT_ID: u16 = 17;
    pub const IFLA_BRPORT_NO: u16 = 18;
    pub const IFLA_BRPORT_TOPOLOGY_CHANGE_ACK: u16 = 19;
    pub const IFLA_BRPORT_CONFIG_PENDING: u16 = 20;
    pub const IFLA_BRPORT_MESSAGE_AGE_TIMER: u16 = 21;
    pub const IFLA_BRPORT_FORWARD_DELAY_TIMER: u16 = 22;
    pub const IFLA_BRPORT_HOLD_TIMER: u16 = 23;
    pub const IFLA_BRPORT_FLUSH: u16 = 24;
    pub const IFLA_BRPORT_MULTICAST_ROUTER: u16 = 25;
    pub const IFLA_BRPORT_MCAST_FLOOD: u16 = 27;
    pub const IFLA_BRPORT_MCAST_TO_UCAST: u16 = 28;
    pub const IFLA_BRPORT_VLAN_TUNNEL: u16 = 29;
    pub const IFLA_BRPORT_BCAST_FLOOD: u16 = 30;
    pub const IFLA_BRPORT_GROUP_FWD_MASK: u16 = 31;
    pub const IFLA_BRPORT_NEIGH_SUPPRESS: u16 = 32;
    pub const IFLA_BRPORT_ISOLATED: u16 = 33;
    pub const IFLA_BRPORT_BACKUP_PORT: u16 = 34;
    pub const IFLA_BRPORT_MRP_RING_OPEN: u16 = 35;
    pub const IFLA_BRPORT_MRP_IN_OPEN: u16 = 36;
    pub const IFLA_BRPORT_MCAST_EHT_HOSTS_LIMIT: u16 = 37;
    pub const IFLA_BRPORT_MCAST_EHT_HOSTS_CNT: u16 = 38;
    pub const IFLA_BRPORT_LOCKED: u16 = 39;
    pub const IFLA_BRPORT_MAB: u16 = 40;
    pub const IFLA_BRPORT_MCAST_N_GROUPS: u16 = 41;
    pub const IFLA_BRPORT_MCAST_MAX_GROUPS: u16 = 42;
    pub const IFLA_BRPORT_NEIGH_VLAN_SUPPRESS: u16 = 43;
    pub const IFLA_BRPORT_BACKUP_NHID: u16 = 44;
    pub const IFLA_BRPORT_NEIGH_FORWARD_GRAT: u16 = 45;
    pub const MACVLAN_MODE_BRIDGE: u32 = 4;
    pub const VLAN_FLAG_BRIDGE_BINDING: u32 = 0x10;

    pub fn nameOf(val: u16): []const u8 {
        return switch (val) {
            IFLA_BROADCAST => "IFLA_BROADCAST",
            IFLA_BRIDGE_FLAGS => "IFLA_BRIDGE_FLAGS",
            IFLA_BRIDGE_MODE => "IFLA_BRIDGE_MODE",
            IFLA_BRIDGE_VLAN_TUNNEL_INFO => "IFLA_BRIDGE_VLAN_TUNNEL_INFO",
            BRIDGE_VLAN_INFO_UNTAGGED => "BRIDGE_VLAN_INFO_UNTAGGED",
            BRIDGE_VLAN_INFO_RANGE_BEGIN => "BRIDGE_VLAN_INFO_RANGE_BEGIN",
            BRIDGE_VLAN_INFO_RANGE_END => "BRIDGE_VLAN_INFO_RANGE_END",
            BRIDGE_VLAN_INFO_BRENTRY => "BRIDGE_VLAN_INFO_BRENTRY",
            BRIDGE_VLAN_INFO_ONLY_OPTS => "BRIDGE_VLAN_INFO_ONLY_OPTS",
            IFLA_BR_STP_STATE => "IFLA_BR_STP_STATE",
            IFLA_BR_PRIORITY => "IFLA_BR_PRIORITY",
            IFLA_BR_VLAN_FILTERING => "IFLA_BR_VLAN_FILTERING",
            IFLA_BR_GROUP_FWD_MASK => "IFLA_BR_GROUP_FWD_MASK",
            IFLA_BR_ROOT_ID => "IFLA_BR_ROOT_ID",
            IFLA_BR_BRIDGE_ID => "IFLA_BR_BRIDGE_ID",
            IFLA_BR_ROOT_PORT => "IFLA_BR_ROOT_PORT",
            IFLA_BR_ROOT_PATH_COST => "IFLA_BR_ROOT_PATH_COST",
            IFLA_BR_TOPOLOGY_CHANGE => "IFLA_BR_TOPOLOGY_CHANGE",
            IFLA_BR_TOPOLOGY_CHANGE_DETECTED => "IFLA_BR_TOPOLOGY_CHANGE_DETECTED",
            IFLA_BR_TCN_TIMER => "IFLA_BR_TCN_TIMER",
            IFLA_BR_TOPOLOGY_CHANGE_TIMER => "IFLA_BR_TOPOLOGY_CHANGE_TIMER",
            IFLA_BR_GC_TIMER => "IFLA_BR_GC_TIMER",
            IFLA_BR_GROUP_ADDR => "IFLA_BR_GROUP_ADDR",
            IFLA_BR_FDB_FLUSH => "IFLA_BR_FDB_FLUSH",
            IFLA_BR_MCAST_ROUTER => "IFLA_BR_MCAST_ROUTER",
            IFLA_BR_MCAST_SNOOPING => "IFLA_BR_MCAST_SNOOPING",
            IFLA_BR_MCAST_QUERY_USE_IFADDR => "IFLA_BR_MCAST_QUERY_USE_IFADDR",
            IFLA_BR_MCAST_QUERIER => "IFLA_BR_MCAST_QUERIER",
            IFLA_BR_MCAST_HASH_ELASTICITY => "IFLA_BR_MCAST_HASH_ELASTICITY",
            IFLA_BR_MCAST_HASH_MAX => "IFLA_BR_MCAST_HASH_MAX",
            IFLA_BR_MCAST_LAST_MEMBER_CNT => "IFLA_BR_MCAST_LAST_MEMBER_CNT",
            IFLA_BR_MCAST_STARTUP_QUERY_CNT => "IFLA_BR_MCAST_STARTUP_QUERY_CNT",
            IFLA_BR_MCAST_LAST_MEMBER_INTVL => "IFLA_BR_MCAST_LAST_MEMBER_INTVL",
            IFLA_BR_MCAST_MEMBERSHIP_INTVL => "IFLA_BR_MCAST_MEMBERSHIP_INTVL",
            IFLA_BR_MCAST_QUERY_INTVL => "IFLA_BR_MCAST_QUERY_INTVL",
            IFLA_BR_MCAST_QUERY_RESPONSE_INTVL => "IFLA_BR_MCAST_QUERY_RESPONSE_INTVL",
            IFLA_BR_MCAST_STARTUP_QUERY_INTVL => "IFLA_BR_MCAST_STARTUP_QUERY_INTVL",
            IFLA_BR_NF_CALL_IPTABLES => "IFLA_BR_NF_CALL_IPTABLES",
            IFLA_BR_NF_CALL_IP6TABLES => "IFLA_BR_NF_CALL_IP6TABLES",
            IFLA_BR_NF_CALL_ARPTABLES => "IFLA_BR_NF_CALL_ARPTABLES",
            IFLA_BR_VLAN_DEFAULT_PVID => "IFLA_BR_VLAN_DEFAULT_PVID",
            IFLA_BR_VLAN_STATS_ENABLED => "IFLA_BR_VLAN_STATS_ENABLED",
            IFLA_BR_MCAST_STATS_ENABLED => "IFLA_BR_MCAST_STATS_ENABLED",
            IFLA_BR_MCAST_IGMP_VERSION => "IFLA_BR_MCAST_IGMP_VERSION",
            IFLA_BR_MCAST_MLD_VERSION => "IFLA_BR_MCAST_MLD_VERSION",
            IFLA_BR_VLAN_STATS_PER_PORT => "IFLA_BR_VLAN_STATS_PER_PORT",
            IFLA_BR_MULTI_BOOLOPT => "IFLA_BR_MULTI_BOOLOPT",
            IFLA_BR_MCAST_QUERIER_STATE => "IFLA_BR_MCAST_QUERIER_STATE",
            IFLA_BR_FDB_N_LEARNED => "IFLA_BR_FDB_N_LEARNED",
            IFLA_BR_FDB_MAX_LEARNED => "IFLA_BR_FDB_MAX_LEARNED",
            IFLA_BR_STP_MODE => "IFLA_BR_STP_MODE",
            IFLA_BRPORT_MAB => "IFLA_BRPORT_MAB",
            else => "UNKNOWN",
        };
    }

    pub fn isKnown(val: u16): bool {
        return switch (val) {
            IFLA_BROADCAST => true,
            IFLA_BRIDGE_FLAGS => true,
            IFLA_BRIDGE_MODE => true,
            IFLA_BRIDGE_VLAN_TUNNEL_INFO => true,
            BRIDGE_VLAN_INFO_UNTAGGED => true,
            BRIDGE_VLAN_INFO_RANGE_BEGIN => true,
            BRIDGE_VLAN_INFO_RANGE_END => true,
            BRIDGE_VLAN_INFO_BRENTRY => true,
            BRIDGE_VLAN_INFO_ONLY_OPTS => true,
            IFLA_BR_STP_STATE => true,
            IFLA_BR_PRIORITY => true,
            IFLA_BR_VLAN_FILTERING => true,
            IFLA_BR_GROUP_FWD_MASK => true,
            IFLA_BR_ROOT_ID => true,
            IFLA_BR_BRIDGE_ID => true,
            IFLA_BR_ROOT_PORT => true,
            IFLA_BR_ROOT_PATH_COST => true,
            IFLA_BR_TOPOLOGY_CHANGE => true,
            IFLA_BR_TOPOLOGY_CHANGE_DETECTED => true,
            IFLA_BR_TCN_TIMER => true,
            IFLA_BR_TOPOLOGY_CHANGE_TIMER => true,
            IFLA_BR_GC_TIMER => true,
            IFLA_BR_GROUP_ADDR => true,
            IFLA_BR_FDB_FLUSH => true,
            IFLA_BR_MCAST_ROUTER => true,
            IFLA_BR_MCAST_SNOOPING => true,
            IFLA_BR_MCAST_QUERY_USE_IFADDR => true,
            IFLA_BR_MCAST_QUERIER => true,
            IFLA_BR_MCAST_HASH_ELASTICITY => true,
            IFLA_BR_MCAST_HASH_MAX => true,
            IFLA_BR_MCAST_LAST_MEMBER_CNT => true,
            IFLA_BR_MCAST_STARTUP_QUERY_CNT => true,
            IFLA_BR_MCAST_LAST_MEMBER_INTVL => true,
            IFLA_BR_MCAST_MEMBERSHIP_INTVL => true,
            IFLA_BR_MCAST_QUERY_INTVL => true,
            IFLA_BR_MCAST_QUERY_RESPONSE_INTVL => true,
            IFLA_BR_MCAST_STARTUP_QUERY_INTVL => true,
            IFLA_BR_NF_CALL_IPTABLES => true,
            IFLA_BR_NF_CALL_IP6TABLES => true,
            IFLA_BR_NF_CALL_ARPTABLES => true,
            IFLA_BR_VLAN_DEFAULT_PVID => true,
            IFLA_BR_VLAN_STATS_ENABLED => true,
            IFLA_BR_MCAST_STATS_ENABLED => true,
            IFLA_BR_MCAST_IGMP_VERSION => true,
            IFLA_BR_MCAST_MLD_VERSION => true,
            IFLA_BR_VLAN_STATS_PER_PORT => true,
            IFLA_BR_MULTI_BOOLOPT => true,
            IFLA_BR_MCAST_QUERIER_STATE => true,
            IFLA_BR_FDB_N_LEARNED => true,
            IFLA_BR_FDB_MAX_LEARNED => true,
            IFLA_BR_STP_MODE => true,
            IFLA_BRPORT_MAB => true,
            else => false,
        };
    }

    pub fn count(): usize {
        return 130;
    }
};

/// Typed RTNetlink NLA codec for BridgeInfoCodec attributes.
pub struct BridgeInfoCodec {
    allocator: std.mem.Allocator;
    items: std.ArrayListUnmanaged(RawRouteNla);

    pub static fn init(allocator: std.mem.Allocator): BridgeInfoCodec {
        return .{ .allocator = allocator, .items = .empty };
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

    pub static fn parse(allocator: std.mem.Allocator, payload: []const u8): BridgeInfoCodec! {
        const items = try parseRawNlas(allocator, payload);
        return .{ .allocator = allocator, .items = items };
    }

    pub fn hasIflaBroadcast(): bool {
        return _.has(BridgeConsts.IFLA_BROADCAST);
    }

    pub fn getIflaBroadcast(): ([]const u8)? {
        const item = _.find(BridgeConsts.IFLA_BROADCAST) orelse return null;
        return item.value;
    }

    pub fn setIflaBroadcast(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.IFLA_BROADCAST, val);
    }

    pub fn hasIflaBridgeFlags(): bool {
        return _.has(BridgeConsts.IFLA_BRIDGE_FLAGS);
    }

    pub fn getIflaBridgeFlags(): ([]const u8)? {
        const item = _.find(BridgeConsts.IFLA_BRIDGE_FLAGS) orelse return null;
        return item.value;
    }

    pub fn setIflaBridgeFlags(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.IFLA_BRIDGE_FLAGS, val);
    }

    pub fn hasIflaBridgeMode(): bool {
        return _.has(BridgeConsts.IFLA_BRIDGE_MODE);
    }

    pub fn getIflaBridgeMode(): ([]const u8)? {
        const item = _.find(BridgeConsts.IFLA_BRIDGE_MODE) orelse return null;
        return item.value;
    }

    pub fn setIflaBridgeMode(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.IFLA_BRIDGE_MODE, val);
    }

    pub fn hasIflaBridgeVlanInfo(): bool {
        return _.has(BridgeConsts.IFLA_BRIDGE_VLAN_INFO);
    }

    pub fn getIflaBridgeVlanInfo(): ([]const u8)? {
        const item = _.find(BridgeConsts.IFLA_BRIDGE_VLAN_INFO) orelse return null;
        return item.value;
    }

    pub fn setIflaBridgeVlanInfo(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.IFLA_BRIDGE_VLAN_INFO, val);
    }

    pub fn hasIflaBridgeVlanTunnelInfo(): bool {
        return _.has(BridgeConsts.IFLA_BRIDGE_VLAN_TUNNEL_INFO);
    }

    pub fn getIflaBridgeVlanTunnelInfo(): ([]const u8)? {
        const item = _.find(BridgeConsts.IFLA_BRIDGE_VLAN_TUNNEL_INFO) orelse return null;
        return item.value;
    }

    pub fn setIflaBridgeVlanTunnelInfo(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.IFLA_BRIDGE_VLAN_TUNNEL_INFO, val);
    }

    pub fn hasBridgeVlanInfoController(): bool {
        return _.has(BridgeConsts.BRIDGE_VLAN_INFO_CONTROLLER);
    }

    pub fn getBridgeVlanInfoController(): ([]const u8)? {
        const item = _.find(BridgeConsts.BRIDGE_VLAN_INFO_CONTROLLER) orelse return null;
        return item.value;
    }

    pub fn setBridgeVlanInfoController(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.BRIDGE_VLAN_INFO_CONTROLLER, val);
    }

    pub fn hasBridgeVlanInfoPvid(): bool {
        return _.has(BridgeConsts.BRIDGE_VLAN_INFO_PVID);
    }

    pub fn getBridgeVlanInfoPvid(): ([]const u8)? {
        const item = _.find(BridgeConsts.BRIDGE_VLAN_INFO_PVID) orelse return null;
        return item.value;
    }

    pub fn setBridgeVlanInfoPvid(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.BRIDGE_VLAN_INFO_PVID, val);
    }

    pub fn hasBridgeVlanInfoUntagged(): bool {
        return _.has(BridgeConsts.BRIDGE_VLAN_INFO_UNTAGGED);
    }

    pub fn getBridgeVlanInfoUntagged(): ([]const u8)? {
        const item = _.find(BridgeConsts.BRIDGE_VLAN_INFO_UNTAGGED) orelse return null;
        return item.value;
    }

    pub fn setBridgeVlanInfoUntagged(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.BRIDGE_VLAN_INFO_UNTAGGED, val);
    }

    pub fn hasBridgeVlanInfoRangeBegin(): bool {
        return _.has(BridgeConsts.BRIDGE_VLAN_INFO_RANGE_BEGIN);
    }

    pub fn getBridgeVlanInfoRangeBegin(): ([]const u8)? {
        const item = _.find(BridgeConsts.BRIDGE_VLAN_INFO_RANGE_BEGIN) orelse return null;
        return item.value;
    }

    pub fn setBridgeVlanInfoRangeBegin(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.BRIDGE_VLAN_INFO_RANGE_BEGIN, val);
    }

    pub fn hasBridgeVlanInfoRangeEnd(): bool {
        return _.has(BridgeConsts.BRIDGE_VLAN_INFO_RANGE_END);
    }

    pub fn getBridgeVlanInfoRangeEnd(): ([]const u8)? {
        const item = _.find(BridgeConsts.BRIDGE_VLAN_INFO_RANGE_END) orelse return null;
        return item.value;
    }

    pub fn setBridgeVlanInfoRangeEnd(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.BRIDGE_VLAN_INFO_RANGE_END, val);
    }

    pub fn hasBridgeVlanInfoBrentry(): bool {
        return _.has(BridgeConsts.BRIDGE_VLAN_INFO_BRENTRY);
    }

    pub fn getBridgeVlanInfoBrentry(): ([]const u8)? {
        const item = _.find(BridgeConsts.BRIDGE_VLAN_INFO_BRENTRY) orelse return null;
        return item.value;
    }

    pub fn setBridgeVlanInfoBrentry(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.BRIDGE_VLAN_INFO_BRENTRY, val);
    }

    pub fn hasBridgeVlanInfoOnlyOpts(): bool {
        return _.has(BridgeConsts.BRIDGE_VLAN_INFO_ONLY_OPTS);
    }

    pub fn getBridgeVlanInfoOnlyOpts(): ([]const u8)? {
        const item = _.find(BridgeConsts.BRIDGE_VLAN_INFO_ONLY_OPTS) orelse return null;
        return item.value;
    }

    pub fn setBridgeVlanInfoOnlyOpts(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.BRIDGE_VLAN_INFO_ONLY_OPTS, val);
    }

    pub fn hasBridgeFlagsController(): bool {
        return _.has(BridgeConsts.BRIDGE_FLAGS_CONTROLLER);
    }

    pub fn getBridgeFlagsController(): ([]const u8)? {
        const item = _.find(BridgeConsts.BRIDGE_FLAGS_CONTROLLER) orelse return null;
        return item.value;
    }

    pub fn setBridgeFlagsController(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.BRIDGE_FLAGS_CONTROLLER, val);
    }

    pub fn hasBridgeFlagsSelf(): bool {
        return _.has(BridgeConsts.BRIDGE_FLAGS_SELF);
    }

    pub fn getBridgeFlagsSelf(): ([]const u8)? {
        const item = _.find(BridgeConsts.BRIDGE_FLAGS_SELF) orelse return null;
        return item.value;
    }

    pub fn setBridgeFlagsSelf(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.BRIDGE_FLAGS_SELF, val);
    }

    pub fn hasBridgeModeVeb(): bool {
        return _.has(BridgeConsts.BRIDGE_MODE_VEB);
    }

    pub fn getBridgeModeVeb(): ([]const u8)? {
        const item = _.find(BridgeConsts.BRIDGE_MODE_VEB) orelse return null;
        return item.value;
    }

    pub fn setBridgeModeVeb(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.BRIDGE_MODE_VEB, val);
    }

    pub fn hasBridgeModeVepa(): bool {
        return _.has(BridgeConsts.BRIDGE_MODE_VEPA);
    }

    pub fn getBridgeModeVepa(): ([]const u8)? {
        const item = _.find(BridgeConsts.BRIDGE_MODE_VEPA) orelse return null;
        return item.value;
    }

    pub fn setBridgeModeVepa(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.BRIDGE_MODE_VEPA, val);
    }

    pub fn hasIflaBridgeVlanTunnelId(): bool {
        return _.has(BridgeConsts.IFLA_BRIDGE_VLAN_TUNNEL_ID);
    }

    pub fn getIflaBridgeVlanTunnelId(): ([]const u8)? {
        const item = _.find(BridgeConsts.IFLA_BRIDGE_VLAN_TUNNEL_ID) orelse return null;
        return item.value;
    }

    pub fn setIflaBridgeVlanTunnelId(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.IFLA_BRIDGE_VLAN_TUNNEL_ID, val);
    }

    pub fn hasIflaBridgeVlanTunnelVid(): bool {
        return _.has(BridgeConsts.IFLA_BRIDGE_VLAN_TUNNEL_VID);
    }

    pub fn getIflaBridgeVlanTunnelVid(): ([]const u8)? {
        const item = _.find(BridgeConsts.IFLA_BRIDGE_VLAN_TUNNEL_VID) orelse return null;
        return item.value;
    }

    pub fn setIflaBridgeVlanTunnelVid(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.IFLA_BRIDGE_VLAN_TUNNEL_VID, val);
    }

    pub fn hasIflaBridgeVlanTunnelFlags(): bool {
        return _.has(BridgeConsts.IFLA_BRIDGE_VLAN_TUNNEL_FLAGS);
    }

    pub fn getIflaBridgeVlanTunnelFlags(): ([]const u8)? {
        const item = _.find(BridgeConsts.IFLA_BRIDGE_VLAN_TUNNEL_FLAGS) orelse return null;
        return item.value;
    }

    pub fn setIflaBridgeVlanTunnelFlags(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.IFLA_BRIDGE_VLAN_TUNNEL_FLAGS, val);
    }

    pub fn hasIflaBrForwardDelay(): bool {
        return _.has(BridgeConsts.IFLA_BR_FORWARD_DELAY);
    }

    pub fn getIflaBrForwardDelay(): ([]const u8)? {
        const item = _.find(BridgeConsts.IFLA_BR_FORWARD_DELAY) orelse return null;
        return item.value;
    }

    pub fn setIflaBrForwardDelay(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.IFLA_BR_FORWARD_DELAY, val);
    }

    pub fn hasIflaBrHelloTime(): bool {
        return _.has(BridgeConsts.IFLA_BR_HELLO_TIME);
    }

    pub fn getIflaBrHelloTime(): ([]const u8)? {
        const item = _.find(BridgeConsts.IFLA_BR_HELLO_TIME) orelse return null;
        return item.value;
    }

    pub fn setIflaBrHelloTime(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.IFLA_BR_HELLO_TIME, val);
    }

    pub fn hasIflaBrMaxAge(): bool {
        return _.has(BridgeConsts.IFLA_BR_MAX_AGE);
    }

    pub fn getIflaBrMaxAge(): ([]const u8)? {
        const item = _.find(BridgeConsts.IFLA_BR_MAX_AGE) orelse return null;
        return item.value;
    }

    pub fn setIflaBrMaxAge(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.IFLA_BR_MAX_AGE, val);
    }

    pub fn hasIflaBrAgeingTime(): bool {
        return _.has(BridgeConsts.IFLA_BR_AGEING_TIME);
    }

    pub fn getIflaBrAgeingTime(): ([]const u8)? {
        const item = _.find(BridgeConsts.IFLA_BR_AGEING_TIME) orelse return null;
        return item.value;
    }

    pub fn setIflaBrAgeingTime(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.IFLA_BR_AGEING_TIME, val);
    }

    pub fn hasIflaBrStpState(): bool {
        return _.has(BridgeConsts.IFLA_BR_STP_STATE);
    }

    pub fn getIflaBrStpState(): ([]const u8)? {
        const item = _.find(BridgeConsts.IFLA_BR_STP_STATE) orelse return null;
        return item.value;
    }

    pub fn setIflaBrStpState(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.IFLA_BR_STP_STATE, val);
    }

    pub fn hasIflaBrPriority(): bool {
        return _.has(BridgeConsts.IFLA_BR_PRIORITY);
    }

    pub fn getIflaBrPriority(): ([]const u8)? {
        const item = _.find(BridgeConsts.IFLA_BR_PRIORITY) orelse return null;
        return item.value;
    }

    pub fn setIflaBrPriority(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.IFLA_BR_PRIORITY, val);
    }

    pub fn hasIflaBrVlanFiltering(): bool {
        return _.has(BridgeConsts.IFLA_BR_VLAN_FILTERING);
    }

    pub fn getIflaBrVlanFiltering(): ([]const u8)? {
        const item = _.find(BridgeConsts.IFLA_BR_VLAN_FILTERING) orelse return null;
        return item.value;
    }

    pub fn setIflaBrVlanFiltering(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.IFLA_BR_VLAN_FILTERING, val);
    }

    pub fn hasIflaBrVlanProtocol(): bool {
        return _.has(BridgeConsts.IFLA_BR_VLAN_PROTOCOL);
    }

    pub fn getIflaBrVlanProtocol(): ([]const u8)? {
        const item = _.find(BridgeConsts.IFLA_BR_VLAN_PROTOCOL) orelse return null;
        return item.value;
    }

    pub fn setIflaBrVlanProtocol(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.IFLA_BR_VLAN_PROTOCOL, val);
    }

    pub fn hasIflaBrGroupFwdMask(): bool {
        return _.has(BridgeConsts.IFLA_BR_GROUP_FWD_MASK);
    }

    pub fn getIflaBrGroupFwdMask(): ([]const u8)? {
        const item = _.find(BridgeConsts.IFLA_BR_GROUP_FWD_MASK) orelse return null;
        return item.value;
    }

    pub fn setIflaBrGroupFwdMask(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.IFLA_BR_GROUP_FWD_MASK, val);
    }

    pub fn hasIflaBrRootId(): bool {
        return _.has(BridgeConsts.IFLA_BR_ROOT_ID);
    }

    pub fn getIflaBrRootId(): ([]const u8)? {
        const item = _.find(BridgeConsts.IFLA_BR_ROOT_ID) orelse return null;
        return item.value;
    }

    pub fn setIflaBrRootId(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.IFLA_BR_ROOT_ID, val);
    }

    pub fn hasIflaBrBridgeId(): bool {
        return _.has(BridgeConsts.IFLA_BR_BRIDGE_ID);
    }

    pub fn getIflaBrBridgeId(): ([]const u8)? {
        const item = _.find(BridgeConsts.IFLA_BR_BRIDGE_ID) orelse return null;
        return item.value;
    }

    pub fn setIflaBrBridgeId(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.IFLA_BR_BRIDGE_ID, val);
    }

    pub fn hasIflaBrRootPort(): bool {
        return _.has(BridgeConsts.IFLA_BR_ROOT_PORT);
    }

    pub fn getIflaBrRootPort(): ([]const u8)? {
        const item = _.find(BridgeConsts.IFLA_BR_ROOT_PORT) orelse return null;
        return item.value;
    }

    pub fn setIflaBrRootPort(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.IFLA_BR_ROOT_PORT, val);
    }

    pub fn hasIflaBrRootPathCost(): bool {
        return _.has(BridgeConsts.IFLA_BR_ROOT_PATH_COST);
    }

    pub fn getIflaBrRootPathCost(): ([]const u8)? {
        const item = _.find(BridgeConsts.IFLA_BR_ROOT_PATH_COST) orelse return null;
        return item.value;
    }

    pub fn setIflaBrRootPathCost(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.IFLA_BR_ROOT_PATH_COST, val);
    }

    pub fn hasIflaBrTopologyChange(): bool {
        return _.has(BridgeConsts.IFLA_BR_TOPOLOGY_CHANGE);
    }

    pub fn getIflaBrTopologyChange(): ([]const u8)? {
        const item = _.find(BridgeConsts.IFLA_BR_TOPOLOGY_CHANGE) orelse return null;
        return item.value;
    }

    pub fn setIflaBrTopologyChange(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.IFLA_BR_TOPOLOGY_CHANGE, val);
    }

    pub fn hasIflaBrTopologyChangeDetected(): bool {
        return _.has(BridgeConsts.IFLA_BR_TOPOLOGY_CHANGE_DETECTED);
    }

    pub fn getIflaBrTopologyChangeDetected(): ([]const u8)? {
        const item = _.find(BridgeConsts.IFLA_BR_TOPOLOGY_CHANGE_DETECTED) orelse return null;
        return item.value;
    }

    pub fn setIflaBrTopologyChangeDetected(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.IFLA_BR_TOPOLOGY_CHANGE_DETECTED, val);
    }

    pub fn hasIflaBrHelloTimer(): bool {
        return _.has(BridgeConsts.IFLA_BR_HELLO_TIMER);
    }

    pub fn getIflaBrHelloTimer(): ([]const u8)? {
        const item = _.find(BridgeConsts.IFLA_BR_HELLO_TIMER) orelse return null;
        return item.value;
    }

    pub fn setIflaBrHelloTimer(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.IFLA_BR_HELLO_TIMER, val);
    }

    pub fn hasIflaBrTcnTimer(): bool {
        return _.has(BridgeConsts.IFLA_BR_TCN_TIMER);
    }

    pub fn getIflaBrTcnTimer(): ([]const u8)? {
        const item = _.find(BridgeConsts.IFLA_BR_TCN_TIMER) orelse return null;
        return item.value;
    }

    pub fn setIflaBrTcnTimer(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.IFLA_BR_TCN_TIMER, val);
    }

    pub fn hasIflaBrTopologyChangeTimer(): bool {
        return _.has(BridgeConsts.IFLA_BR_TOPOLOGY_CHANGE_TIMER);
    }

    pub fn getIflaBrTopologyChangeTimer(): ([]const u8)? {
        const item = _.find(BridgeConsts.IFLA_BR_TOPOLOGY_CHANGE_TIMER) orelse return null;
        return item.value;
    }

    pub fn setIflaBrTopologyChangeTimer(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.IFLA_BR_TOPOLOGY_CHANGE_TIMER, val);
    }

    pub fn hasIflaBrGcTimer(): bool {
        return _.has(BridgeConsts.IFLA_BR_GC_TIMER);
    }

    pub fn getIflaBrGcTimer(): ([]const u8)? {
        const item = _.find(BridgeConsts.IFLA_BR_GC_TIMER) orelse return null;
        return item.value;
    }

    pub fn setIflaBrGcTimer(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.IFLA_BR_GC_TIMER, val);
    }

    pub fn hasIflaBrGroupAddr(): bool {
        return _.has(BridgeConsts.IFLA_BR_GROUP_ADDR);
    }

    pub fn getIflaBrGroupAddr(): ([]const u8)? {
        const item = _.find(BridgeConsts.IFLA_BR_GROUP_ADDR) orelse return null;
        return item.value;
    }

    pub fn setIflaBrGroupAddr(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.IFLA_BR_GROUP_ADDR, val);
    }

    pub fn hasIflaBrFdbFlush(): bool {
        return _.has(BridgeConsts.IFLA_BR_FDB_FLUSH);
    }

    pub fn getIflaBrFdbFlush(): ([]const u8)? {
        const item = _.find(BridgeConsts.IFLA_BR_FDB_FLUSH) orelse return null;
        return item.value;
    }

    pub fn setIflaBrFdbFlush(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.IFLA_BR_FDB_FLUSH, val);
    }

    pub fn hasIflaBrMcastRouter(): bool {
        return _.has(BridgeConsts.IFLA_BR_MCAST_ROUTER);
    }

    pub fn getIflaBrMcastRouter(): ([]const u8)? {
        const item = _.find(BridgeConsts.IFLA_BR_MCAST_ROUTER) orelse return null;
        return item.value;
    }

    pub fn setIflaBrMcastRouter(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.IFLA_BR_MCAST_ROUTER, val);
    }

    pub fn hasIflaBrMcastSnooping(): bool {
        return _.has(BridgeConsts.IFLA_BR_MCAST_SNOOPING);
    }

    pub fn getIflaBrMcastSnooping(): ([]const u8)? {
        const item = _.find(BridgeConsts.IFLA_BR_MCAST_SNOOPING) orelse return null;
        return item.value;
    }

    pub fn setIflaBrMcastSnooping(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.IFLA_BR_MCAST_SNOOPING, val);
    }

    pub fn hasIflaBrMcastQueryUseIfaddr(): bool {
        return _.has(BridgeConsts.IFLA_BR_MCAST_QUERY_USE_IFADDR);
    }

    pub fn getIflaBrMcastQueryUseIfaddr(): ([]const u8)? {
        const item = _.find(BridgeConsts.IFLA_BR_MCAST_QUERY_USE_IFADDR) orelse return null;
        return item.value;
    }

    pub fn setIflaBrMcastQueryUseIfaddr(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.IFLA_BR_MCAST_QUERY_USE_IFADDR, val);
    }

    pub fn hasIflaBrMcastQuerier(): bool {
        return _.has(BridgeConsts.IFLA_BR_MCAST_QUERIER);
    }

    pub fn getIflaBrMcastQuerier(): ([]const u8)? {
        const item = _.find(BridgeConsts.IFLA_BR_MCAST_QUERIER) orelse return null;
        return item.value;
    }

    pub fn setIflaBrMcastQuerier(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.IFLA_BR_MCAST_QUERIER, val);
    }

    pub fn hasIflaBrMcastHashElasticity(): bool {
        return _.has(BridgeConsts.IFLA_BR_MCAST_HASH_ELASTICITY);
    }

    pub fn getIflaBrMcastHashElasticity(): ([]const u8)? {
        const item = _.find(BridgeConsts.IFLA_BR_MCAST_HASH_ELASTICITY) orelse return null;
        return item.value;
    }

    pub fn setIflaBrMcastHashElasticity(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.IFLA_BR_MCAST_HASH_ELASTICITY, val);
    }

    pub fn hasIflaBrMcastHashMax(): bool {
        return _.has(BridgeConsts.IFLA_BR_MCAST_HASH_MAX);
    }

    pub fn getIflaBrMcastHashMax(): ([]const u8)? {
        const item = _.find(BridgeConsts.IFLA_BR_MCAST_HASH_MAX) orelse return null;
        return item.value;
    }

    pub fn setIflaBrMcastHashMax(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.IFLA_BR_MCAST_HASH_MAX, val);
    }

    pub fn hasIflaBrMcastLastMemberCnt(): bool {
        return _.has(BridgeConsts.IFLA_BR_MCAST_LAST_MEMBER_CNT);
    }

    pub fn getIflaBrMcastLastMemberCnt(): ([]const u8)? {
        const item = _.find(BridgeConsts.IFLA_BR_MCAST_LAST_MEMBER_CNT) orelse return null;
        return item.value;
    }

    pub fn setIflaBrMcastLastMemberCnt(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.IFLA_BR_MCAST_LAST_MEMBER_CNT, val);
    }

    pub fn hasIflaBrMcastStartupQueryCnt(): bool {
        return _.has(BridgeConsts.IFLA_BR_MCAST_STARTUP_QUERY_CNT);
    }

    pub fn getIflaBrMcastStartupQueryCnt(): ([]const u8)? {
        const item = _.find(BridgeConsts.IFLA_BR_MCAST_STARTUP_QUERY_CNT) orelse return null;
        return item.value;
    }

    pub fn setIflaBrMcastStartupQueryCnt(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.IFLA_BR_MCAST_STARTUP_QUERY_CNT, val);
    }

    pub fn hasIflaBrMcastLastMemberIntvl(): bool {
        return _.has(BridgeConsts.IFLA_BR_MCAST_LAST_MEMBER_INTVL);
    }

    pub fn getIflaBrMcastLastMemberIntvl(): ([]const u8)? {
        const item = _.find(BridgeConsts.IFLA_BR_MCAST_LAST_MEMBER_INTVL) orelse return null;
        return item.value;
    }

    pub fn setIflaBrMcastLastMemberIntvl(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.IFLA_BR_MCAST_LAST_MEMBER_INTVL, val);
    }

    pub fn hasIflaBrMcastMembershipIntvl(): bool {
        return _.has(BridgeConsts.IFLA_BR_MCAST_MEMBERSHIP_INTVL);
    }

    pub fn getIflaBrMcastMembershipIntvl(): ([]const u8)? {
        const item = _.find(BridgeConsts.IFLA_BR_MCAST_MEMBERSHIP_INTVL) orelse return null;
        return item.value;
    }

    pub fn setIflaBrMcastMembershipIntvl(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.IFLA_BR_MCAST_MEMBERSHIP_INTVL, val);
    }

    pub fn hasIflaBrMcastQuerierIntvl(): bool {
        return _.has(BridgeConsts.IFLA_BR_MCAST_QUERIER_INTVL);
    }

    pub fn getIflaBrMcastQuerierIntvl(): ([]const u8)? {
        const item = _.find(BridgeConsts.IFLA_BR_MCAST_QUERIER_INTVL) orelse return null;
        return item.value;
    }

    pub fn setIflaBrMcastQuerierIntvl(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.IFLA_BR_MCAST_QUERIER_INTVL, val);
    }

    pub fn hasIflaBrMcastQueryIntvl(): bool {
        return _.has(BridgeConsts.IFLA_BR_MCAST_QUERY_INTVL);
    }

    pub fn getIflaBrMcastQueryIntvl(): ([]const u8)? {
        const item = _.find(BridgeConsts.IFLA_BR_MCAST_QUERY_INTVL) orelse return null;
        return item.value;
    }

    pub fn setIflaBrMcastQueryIntvl(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.IFLA_BR_MCAST_QUERY_INTVL, val);
    }

    pub fn hasIflaBrMcastQueryResponseIntvl(): bool {
        return _.has(BridgeConsts.IFLA_BR_MCAST_QUERY_RESPONSE_INTVL);
    }

    pub fn getIflaBrMcastQueryResponseIntvl(): ([]const u8)? {
        const item = _.find(BridgeConsts.IFLA_BR_MCAST_QUERY_RESPONSE_INTVL) orelse return null;
        return item.value;
    }

    pub fn setIflaBrMcastQueryResponseIntvl(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.IFLA_BR_MCAST_QUERY_RESPONSE_INTVL, val);
    }

    pub fn hasIflaBrMcastStartupQueryIntvl(): bool {
        return _.has(BridgeConsts.IFLA_BR_MCAST_STARTUP_QUERY_INTVL);
    }

    pub fn getIflaBrMcastStartupQueryIntvl(): ([]const u8)? {
        const item = _.find(BridgeConsts.IFLA_BR_MCAST_STARTUP_QUERY_INTVL) orelse return null;
        return item.value;
    }

    pub fn setIflaBrMcastStartupQueryIntvl(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.IFLA_BR_MCAST_STARTUP_QUERY_INTVL, val);
    }

    pub fn hasIflaBrNfCallIptables(): bool {
        return _.has(BridgeConsts.IFLA_BR_NF_CALL_IPTABLES);
    }

    pub fn getIflaBrNfCallIptables(): ([]const u8)? {
        const item = _.find(BridgeConsts.IFLA_BR_NF_CALL_IPTABLES) orelse return null;
        return item.value;
    }

    pub fn setIflaBrNfCallIptables(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.IFLA_BR_NF_CALL_IPTABLES, val);
    }

    pub fn hasIflaBrNfCallIp6tables(): bool {
        return _.has(BridgeConsts.IFLA_BR_NF_CALL_IP6TABLES);
    }

    pub fn getIflaBrNfCallIp6tables(): ([]const u8)? {
        const item = _.find(BridgeConsts.IFLA_BR_NF_CALL_IP6TABLES) orelse return null;
        return item.value;
    }

    pub fn setIflaBrNfCallIp6tables(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.IFLA_BR_NF_CALL_IP6TABLES, val);
    }

    pub fn hasIflaBrNfCallArptables(): bool {
        return _.has(BridgeConsts.IFLA_BR_NF_CALL_ARPTABLES);
    }

    pub fn getIflaBrNfCallArptables(): ([]const u8)? {
        const item = _.find(BridgeConsts.IFLA_BR_NF_CALL_ARPTABLES) orelse return null;
        return item.value;
    }

    pub fn setIflaBrNfCallArptables(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.IFLA_BR_NF_CALL_ARPTABLES, val);
    }

    pub fn hasIflaBrVlanDefaultPvid(): bool {
        return _.has(BridgeConsts.IFLA_BR_VLAN_DEFAULT_PVID);
    }

    pub fn getIflaBrVlanDefaultPvid(): ([]const u8)? {
        const item = _.find(BridgeConsts.IFLA_BR_VLAN_DEFAULT_PVID) orelse return null;
        return item.value;
    }

    pub fn setIflaBrVlanDefaultPvid(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.IFLA_BR_VLAN_DEFAULT_PVID, val);
    }

    pub fn hasIflaBrVlanStatsEnabled(): bool {
        return _.has(BridgeConsts.IFLA_BR_VLAN_STATS_ENABLED);
    }

    pub fn getIflaBrVlanStatsEnabled(): ([]const u8)? {
        const item = _.find(BridgeConsts.IFLA_BR_VLAN_STATS_ENABLED) orelse return null;
        return item.value;
    }

    pub fn setIflaBrVlanStatsEnabled(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.IFLA_BR_VLAN_STATS_ENABLED, val);
    }

    pub fn hasIflaBrMcastStatsEnabled(): bool {
        return _.has(BridgeConsts.IFLA_BR_MCAST_STATS_ENABLED);
    }

    pub fn getIflaBrMcastStatsEnabled(): ([]const u8)? {
        const item = _.find(BridgeConsts.IFLA_BR_MCAST_STATS_ENABLED) orelse return null;
        return item.value;
    }

    pub fn setIflaBrMcastStatsEnabled(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.IFLA_BR_MCAST_STATS_ENABLED, val);
    }

    pub fn hasIflaBrMcastIgmpVersion(): bool {
        return _.has(BridgeConsts.IFLA_BR_MCAST_IGMP_VERSION);
    }

    pub fn getIflaBrMcastIgmpVersion(): ([]const u8)? {
        const item = _.find(BridgeConsts.IFLA_BR_MCAST_IGMP_VERSION) orelse return null;
        return item.value;
    }

    pub fn setIflaBrMcastIgmpVersion(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.IFLA_BR_MCAST_IGMP_VERSION, val);
    }

    pub fn hasIflaBrMcastMldVersion(): bool {
        return _.has(BridgeConsts.IFLA_BR_MCAST_MLD_VERSION);
    }

    pub fn getIflaBrMcastMldVersion(): ([]const u8)? {
        const item = _.find(BridgeConsts.IFLA_BR_MCAST_MLD_VERSION) orelse return null;
        return item.value;
    }

    pub fn setIflaBrMcastMldVersion(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.IFLA_BR_MCAST_MLD_VERSION, val);
    }

    pub fn hasIflaBrVlanStatsPerPort(): bool {
        return _.has(BridgeConsts.IFLA_BR_VLAN_STATS_PER_PORT);
    }

    pub fn getIflaBrVlanStatsPerPort(): ([]const u8)? {
        const item = _.find(BridgeConsts.IFLA_BR_VLAN_STATS_PER_PORT) orelse return null;
        return item.value;
    }

    pub fn setIflaBrVlanStatsPerPort(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.IFLA_BR_VLAN_STATS_PER_PORT, val);
    }

    pub fn hasIflaBrMultiBoolopt(): bool {
        return _.has(BridgeConsts.IFLA_BR_MULTI_BOOLOPT);
    }

    pub fn getIflaBrMultiBoolopt(): ([]const u8)? {
        const item = _.find(BridgeConsts.IFLA_BR_MULTI_BOOLOPT) orelse return null;
        return item.value;
    }

    pub fn setIflaBrMultiBoolopt(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.IFLA_BR_MULTI_BOOLOPT, val);
    }

    pub fn hasIflaBrMcastQuerierState(): bool {
        return _.has(BridgeConsts.IFLA_BR_MCAST_QUERIER_STATE);
    }

    pub fn getIflaBrMcastQuerierState(): ([]const u8)? {
        const item = _.find(BridgeConsts.IFLA_BR_MCAST_QUERIER_STATE) orelse return null;
        return item.value;
    }

    pub fn setIflaBrMcastQuerierState(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.IFLA_BR_MCAST_QUERIER_STATE, val);
    }

    pub fn hasIflaBrFdbNLearned(): bool {
        return _.has(BridgeConsts.IFLA_BR_FDB_N_LEARNED);
    }

    pub fn getIflaBrFdbNLearned(): ([]const u8)? {
        const item = _.find(BridgeConsts.IFLA_BR_FDB_N_LEARNED) orelse return null;
        return item.value;
    }

    pub fn setIflaBrFdbNLearned(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.IFLA_BR_FDB_N_LEARNED, val);
    }

    pub fn hasIflaBrFdbMaxLearned(): bool {
        return _.has(BridgeConsts.IFLA_BR_FDB_MAX_LEARNED);
    }

    pub fn getIflaBrFdbMaxLearned(): ([]const u8)? {
        const item = _.find(BridgeConsts.IFLA_BR_FDB_MAX_LEARNED) orelse return null;
        return item.value;
    }

    pub fn setIflaBrFdbMaxLearned(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.IFLA_BR_FDB_MAX_LEARNED, val);
    }

    pub fn hasIflaBrStpMode(): bool {
        return _.has(BridgeConsts.IFLA_BR_STP_MODE);
    }

    pub fn getIflaBrStpMode(): ([]const u8)? {
        const item = _.find(BridgeConsts.IFLA_BR_STP_MODE) orelse return null;
        return item.value;
    }

    pub fn setIflaBrStpMode(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.IFLA_BR_STP_MODE, val);
    }

    pub fn hasBridgeQuerierIpAddress(): bool {
        return _.has(BridgeConsts.BRIDGE_QUERIER_IP_ADDRESS);
    }

    pub fn getBridgeQuerierIpAddress(): ([]const u8)? {
        const item = _.find(BridgeConsts.BRIDGE_QUERIER_IP_ADDRESS) orelse return null;
        return item.value;
    }

    pub fn setBridgeQuerierIpAddress(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.BRIDGE_QUERIER_IP_ADDRESS, val);
    }

    pub fn hasBridgeQuerierIpPort(): bool {
        return _.has(BridgeConsts.BRIDGE_QUERIER_IP_PORT);
    }

    pub fn getBridgeQuerierIpPort(): ([]const u8)? {
        const item = _.find(BridgeConsts.BRIDGE_QUERIER_IP_PORT) orelse return null;
        return item.value;
    }

    pub fn setBridgeQuerierIpPort(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.BRIDGE_QUERIER_IP_PORT, val);
    }

    pub fn hasBridgeQuerierIpOtherTimer(): bool {
        return _.has(BridgeConsts.BRIDGE_QUERIER_IP_OTHER_TIMER);
    }

    pub fn getBridgeQuerierIpOtherTimer(): ([]const u8)? {
        const item = _.find(BridgeConsts.BRIDGE_QUERIER_IP_OTHER_TIMER) orelse return null;
        return item.value;
    }

    pub fn setBridgeQuerierIpOtherTimer(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.BRIDGE_QUERIER_IP_OTHER_TIMER, val);
    }

    pub fn hasBridgeQuerierIpv6Address(): bool {
        return _.has(BridgeConsts.BRIDGE_QUERIER_IPV6_ADDRESS);
    }

    pub fn getBridgeQuerierIpv6Address(): ([]const u8)? {
        const item = _.find(BridgeConsts.BRIDGE_QUERIER_IPV6_ADDRESS) orelse return null;
        return item.value;
    }

    pub fn setBridgeQuerierIpv6Address(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.BRIDGE_QUERIER_IPV6_ADDRESS, val);
    }

    pub fn hasBridgeQuerierIpv6Port(): bool {
        return _.has(BridgeConsts.BRIDGE_QUERIER_IPV6_PORT);
    }

    pub fn getBridgeQuerierIpv6Port(): ([]const u8)? {
        const item = _.find(BridgeConsts.BRIDGE_QUERIER_IPV6_PORT) orelse return null;
        return item.value;
    }

    pub fn setBridgeQuerierIpv6Port(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.BRIDGE_QUERIER_IPV6_PORT, val);
    }

    pub fn hasBridgeQuerierIpv6OtherTimer(): bool {
        return _.has(BridgeConsts.BRIDGE_QUERIER_IPV6_OTHER_TIMER);
    }

    pub fn getBridgeQuerierIpv6OtherTimer(): ([]const u8)? {
        const item = _.find(BridgeConsts.BRIDGE_QUERIER_IPV6_OTHER_TIMER) orelse return null;
        return item.value;
    }

    pub fn setBridgeQuerierIpv6OtherTimer(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.BRIDGE_QUERIER_IPV6_OTHER_TIMER, val);
    }

    pub fn hasIflaBrportState(): bool {
        return _.has(BridgeConsts.IFLA_BRPORT_STATE);
    }

    pub fn getIflaBrportState(): ([]const u8)? {
        const item = _.find(BridgeConsts.IFLA_BRPORT_STATE) orelse return null;
        return item.value;
    }

    pub fn setIflaBrportState(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.IFLA_BRPORT_STATE, val);
    }

    pub fn hasIflaBrportPriority(): bool {
        return _.has(BridgeConsts.IFLA_BRPORT_PRIORITY);
    }

    pub fn getIflaBrportPriority(): ([]const u8)? {
        const item = _.find(BridgeConsts.IFLA_BRPORT_PRIORITY) orelse return null;
        return item.value;
    }

    pub fn setIflaBrportPriority(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.IFLA_BRPORT_PRIORITY, val);
    }

    pub fn hasIflaBrportCost(): bool {
        return _.has(BridgeConsts.IFLA_BRPORT_COST);
    }

    pub fn getIflaBrportCost(): ([]const u8)? {
        const item = _.find(BridgeConsts.IFLA_BRPORT_COST) orelse return null;
        return item.value;
    }

    pub fn setIflaBrportCost(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.IFLA_BRPORT_COST, val);
    }

    pub fn hasIflaBrportMode(): bool {
        return _.has(BridgeConsts.IFLA_BRPORT_MODE);
    }

    pub fn getIflaBrportMode(): ([]const u8)? {
        const item = _.find(BridgeConsts.IFLA_BRPORT_MODE) orelse return null;
        return item.value;
    }

    pub fn setIflaBrportMode(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.IFLA_BRPORT_MODE, val);
    }

    pub fn hasIflaBrportGuard(): bool {
        return _.has(BridgeConsts.IFLA_BRPORT_GUARD);
    }

    pub fn getIflaBrportGuard(): ([]const u8)? {
        const item = _.find(BridgeConsts.IFLA_BRPORT_GUARD) orelse return null;
        return item.value;
    }

    pub fn setIflaBrportGuard(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.IFLA_BRPORT_GUARD, val);
    }

    pub fn hasIflaBrportProtect(): bool {
        return _.has(BridgeConsts.IFLA_BRPORT_PROTECT);
    }

    pub fn getIflaBrportProtect(): ([]const u8)? {
        const item = _.find(BridgeConsts.IFLA_BRPORT_PROTECT) orelse return null;
        return item.value;
    }

    pub fn setIflaBrportProtect(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.IFLA_BRPORT_PROTECT, val);
    }

    pub fn hasIflaBrportFastLeave(): bool {
        return _.has(BridgeConsts.IFLA_BRPORT_FAST_LEAVE);
    }

    pub fn getIflaBrportFastLeave(): ([]const u8)? {
        const item = _.find(BridgeConsts.IFLA_BRPORT_FAST_LEAVE) orelse return null;
        return item.value;
    }

    pub fn setIflaBrportFastLeave(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.IFLA_BRPORT_FAST_LEAVE, val);
    }

    pub fn hasIflaBrportLearning(): bool {
        return _.has(BridgeConsts.IFLA_BRPORT_LEARNING);
    }

    pub fn getIflaBrportLearning(): ([]const u8)? {
        const item = _.find(BridgeConsts.IFLA_BRPORT_LEARNING) orelse return null;
        return item.value;
    }

    pub fn setIflaBrportLearning(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.IFLA_BRPORT_LEARNING, val);
    }

    pub fn hasIflaBrportUnicastFlood(): bool {
        return _.has(BridgeConsts.IFLA_BRPORT_UNICAST_FLOOD);
    }

    pub fn getIflaBrportUnicastFlood(): ([]const u8)? {
        const item = _.find(BridgeConsts.IFLA_BRPORT_UNICAST_FLOOD) orelse return null;
        return item.value;
    }

    pub fn setIflaBrportUnicastFlood(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.IFLA_BRPORT_UNICAST_FLOOD, val);
    }

    pub fn hasIflaBrportProxyarp(): bool {
        return _.has(BridgeConsts.IFLA_BRPORT_PROXYARP);
    }

    pub fn getIflaBrportProxyarp(): ([]const u8)? {
        const item = _.find(BridgeConsts.IFLA_BRPORT_PROXYARP) orelse return null;
        return item.value;
    }

    pub fn setIflaBrportProxyarp(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.IFLA_BRPORT_PROXYARP, val);
    }

    pub fn hasIflaBrportProxyarpWifi(): bool {
        return _.has(BridgeConsts.IFLA_BRPORT_PROXYARP_WIFI);
    }

    pub fn getIflaBrportProxyarpWifi(): ([]const u8)? {
        const item = _.find(BridgeConsts.IFLA_BRPORT_PROXYARP_WIFI) orelse return null;
        return item.value;
    }

    pub fn setIflaBrportProxyarpWifi(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.IFLA_BRPORT_PROXYARP_WIFI, val);
    }

    pub fn hasIflaBrportRootId(): bool {
        return _.has(BridgeConsts.IFLA_BRPORT_ROOT_ID);
    }

    pub fn getIflaBrportRootId(): ([]const u8)? {
        const item = _.find(BridgeConsts.IFLA_BRPORT_ROOT_ID) orelse return null;
        return item.value;
    }

    pub fn setIflaBrportRootId(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.IFLA_BRPORT_ROOT_ID, val);
    }

    pub fn hasIflaBrportBridgeId(): bool {
        return _.has(BridgeConsts.IFLA_BRPORT_BRIDGE_ID);
    }

    pub fn getIflaBrportBridgeId(): ([]const u8)? {
        const item = _.find(BridgeConsts.IFLA_BRPORT_BRIDGE_ID) orelse return null;
        return item.value;
    }

    pub fn setIflaBrportBridgeId(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.IFLA_BRPORT_BRIDGE_ID, val);
    }

    pub fn hasIflaBrportDesignatedPort(): bool {
        return _.has(BridgeConsts.IFLA_BRPORT_DESIGNATED_PORT);
    }

    pub fn getIflaBrportDesignatedPort(): ([]const u8)? {
        const item = _.find(BridgeConsts.IFLA_BRPORT_DESIGNATED_PORT) orelse return null;
        return item.value;
    }

    pub fn setIflaBrportDesignatedPort(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.IFLA_BRPORT_DESIGNATED_PORT, val);
    }

    pub fn hasIflaBrportDesignatedCost(): bool {
        return _.has(BridgeConsts.IFLA_BRPORT_DESIGNATED_COST);
    }

    pub fn getIflaBrportDesignatedCost(): ([]const u8)? {
        const item = _.find(BridgeConsts.IFLA_BRPORT_DESIGNATED_COST) orelse return null;
        return item.value;
    }

    pub fn setIflaBrportDesignatedCost(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.IFLA_BRPORT_DESIGNATED_COST, val);
    }

    pub fn hasIflaBrportId(): bool {
        return _.has(BridgeConsts.IFLA_BRPORT_ID);
    }

    pub fn getIflaBrportId(): ([]const u8)? {
        const item = _.find(BridgeConsts.IFLA_BRPORT_ID) orelse return null;
        return item.value;
    }

    pub fn setIflaBrportId(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.IFLA_BRPORT_ID, val);
    }

    pub fn hasIflaBrportNo(): bool {
        return _.has(BridgeConsts.IFLA_BRPORT_NO);
    }

    pub fn getIflaBrportNo(): ([]const u8)? {
        const item = _.find(BridgeConsts.IFLA_BRPORT_NO) orelse return null;
        return item.value;
    }

    pub fn setIflaBrportNo(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.IFLA_BRPORT_NO, val);
    }

    pub fn hasIflaBrportTopologyChangeAck(): bool {
        return _.has(BridgeConsts.IFLA_BRPORT_TOPOLOGY_CHANGE_ACK);
    }

    pub fn getIflaBrportTopologyChangeAck(): ([]const u8)? {
        const item = _.find(BridgeConsts.IFLA_BRPORT_TOPOLOGY_CHANGE_ACK) orelse return null;
        return item.value;
    }

    pub fn setIflaBrportTopologyChangeAck(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.IFLA_BRPORT_TOPOLOGY_CHANGE_ACK, val);
    }

    pub fn hasIflaBrportConfigPending(): bool {
        return _.has(BridgeConsts.IFLA_BRPORT_CONFIG_PENDING);
    }

    pub fn getIflaBrportConfigPending(): ([]const u8)? {
        const item = _.find(BridgeConsts.IFLA_BRPORT_CONFIG_PENDING) orelse return null;
        return item.value;
    }

    pub fn setIflaBrportConfigPending(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.IFLA_BRPORT_CONFIG_PENDING, val);
    }

    pub fn hasIflaBrportMessageAgeTimer(): bool {
        return _.has(BridgeConsts.IFLA_BRPORT_MESSAGE_AGE_TIMER);
    }

    pub fn getIflaBrportMessageAgeTimer(): ([]const u8)? {
        const item = _.find(BridgeConsts.IFLA_BRPORT_MESSAGE_AGE_TIMER) orelse return null;
        return item.value;
    }

    pub fn setIflaBrportMessageAgeTimer(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.IFLA_BRPORT_MESSAGE_AGE_TIMER, val);
    }

    pub fn hasIflaBrportForwardDelayTimer(): bool {
        return _.has(BridgeConsts.IFLA_BRPORT_FORWARD_DELAY_TIMER);
    }

    pub fn getIflaBrportForwardDelayTimer(): ([]const u8)? {
        const item = _.find(BridgeConsts.IFLA_BRPORT_FORWARD_DELAY_TIMER) orelse return null;
        return item.value;
    }

    pub fn setIflaBrportForwardDelayTimer(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.IFLA_BRPORT_FORWARD_DELAY_TIMER, val);
    }

    pub fn hasIflaBrportHoldTimer(): bool {
        return _.has(BridgeConsts.IFLA_BRPORT_HOLD_TIMER);
    }

    pub fn getIflaBrportHoldTimer(): ([]const u8)? {
        const item = _.find(BridgeConsts.IFLA_BRPORT_HOLD_TIMER) orelse return null;
        return item.value;
    }

    pub fn setIflaBrportHoldTimer(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.IFLA_BRPORT_HOLD_TIMER, val);
    }

    pub fn hasIflaBrportFlush(): bool {
        return _.has(BridgeConsts.IFLA_BRPORT_FLUSH);
    }

    pub fn getIflaBrportFlush(): ([]const u8)? {
        const item = _.find(BridgeConsts.IFLA_BRPORT_FLUSH) orelse return null;
        return item.value;
    }

    pub fn setIflaBrportFlush(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.IFLA_BRPORT_FLUSH, val);
    }

    pub fn hasIflaBrportMulticastRouter(): bool {
        return _.has(BridgeConsts.IFLA_BRPORT_MULTICAST_ROUTER);
    }

    pub fn getIflaBrportMulticastRouter(): ([]const u8)? {
        const item = _.find(BridgeConsts.IFLA_BRPORT_MULTICAST_ROUTER) orelse return null;
        return item.value;
    }

    pub fn setIflaBrportMulticastRouter(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.IFLA_BRPORT_MULTICAST_ROUTER, val);
    }

    pub fn hasIflaBrportMcastFlood(): bool {
        return _.has(BridgeConsts.IFLA_BRPORT_MCAST_FLOOD);
    }

    pub fn getIflaBrportMcastFlood(): ([]const u8)? {
        const item = _.find(BridgeConsts.IFLA_BRPORT_MCAST_FLOOD) orelse return null;
        return item.value;
    }

    pub fn setIflaBrportMcastFlood(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.IFLA_BRPORT_MCAST_FLOOD, val);
    }

    pub fn hasIflaBrportMcastToUcast(): bool {
        return _.has(BridgeConsts.IFLA_BRPORT_MCAST_TO_UCAST);
    }

    pub fn getIflaBrportMcastToUcast(): ([]const u8)? {
        const item = _.find(BridgeConsts.IFLA_BRPORT_MCAST_TO_UCAST) orelse return null;
        return item.value;
    }

    pub fn setIflaBrportMcastToUcast(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.IFLA_BRPORT_MCAST_TO_UCAST, val);
    }

    pub fn hasIflaBrportVlanTunnel(): bool {
        return _.has(BridgeConsts.IFLA_BRPORT_VLAN_TUNNEL);
    }

    pub fn getIflaBrportVlanTunnel(): ([]const u8)? {
        const item = _.find(BridgeConsts.IFLA_BRPORT_VLAN_TUNNEL) orelse return null;
        return item.value;
    }

    pub fn setIflaBrportVlanTunnel(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.IFLA_BRPORT_VLAN_TUNNEL, val);
    }

    pub fn hasIflaBrportBcastFlood(): bool {
        return _.has(BridgeConsts.IFLA_BRPORT_BCAST_FLOOD);
    }

    pub fn getIflaBrportBcastFlood(): ([]const u8)? {
        const item = _.find(BridgeConsts.IFLA_BRPORT_BCAST_FLOOD) orelse return null;
        return item.value;
    }

    pub fn setIflaBrportBcastFlood(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.IFLA_BRPORT_BCAST_FLOOD, val);
    }

    pub fn hasIflaBrportGroupFwdMask(): bool {
        return _.has(BridgeConsts.IFLA_BRPORT_GROUP_FWD_MASK);
    }

    pub fn getIflaBrportGroupFwdMask(): ([]const u8)? {
        const item = _.find(BridgeConsts.IFLA_BRPORT_GROUP_FWD_MASK) orelse return null;
        return item.value;
    }

    pub fn setIflaBrportGroupFwdMask(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.IFLA_BRPORT_GROUP_FWD_MASK, val);
    }

    pub fn hasIflaBrportNeighSuppress(): bool {
        return _.has(BridgeConsts.IFLA_BRPORT_NEIGH_SUPPRESS);
    }

    pub fn getIflaBrportNeighSuppress(): ([]const u8)? {
        const item = _.find(BridgeConsts.IFLA_BRPORT_NEIGH_SUPPRESS) orelse return null;
        return item.value;
    }

    pub fn setIflaBrportNeighSuppress(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.IFLA_BRPORT_NEIGH_SUPPRESS, val);
    }

    pub fn hasIflaBrportIsolated(): bool {
        return _.has(BridgeConsts.IFLA_BRPORT_ISOLATED);
    }

    pub fn getIflaBrportIsolated(): ([]const u8)? {
        const item = _.find(BridgeConsts.IFLA_BRPORT_ISOLATED) orelse return null;
        return item.value;
    }

    pub fn setIflaBrportIsolated(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.IFLA_BRPORT_ISOLATED, val);
    }

    pub fn hasIflaBrportBackupPort(): bool {
        return _.has(BridgeConsts.IFLA_BRPORT_BACKUP_PORT);
    }

    pub fn getIflaBrportBackupPort(): ([]const u8)? {
        const item = _.find(BridgeConsts.IFLA_BRPORT_BACKUP_PORT) orelse return null;
        return item.value;
    }

    pub fn setIflaBrportBackupPort(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.IFLA_BRPORT_BACKUP_PORT, val);
    }

    pub fn hasIflaBrportMrpRingOpen(): bool {
        return _.has(BridgeConsts.IFLA_BRPORT_MRP_RING_OPEN);
    }

    pub fn getIflaBrportMrpRingOpen(): ([]const u8)? {
        const item = _.find(BridgeConsts.IFLA_BRPORT_MRP_RING_OPEN) orelse return null;
        return item.value;
    }

    pub fn setIflaBrportMrpRingOpen(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.IFLA_BRPORT_MRP_RING_OPEN, val);
    }

    pub fn hasIflaBrportMrpInOpen(): bool {
        return _.has(BridgeConsts.IFLA_BRPORT_MRP_IN_OPEN);
    }

    pub fn getIflaBrportMrpInOpen(): ([]const u8)? {
        const item = _.find(BridgeConsts.IFLA_BRPORT_MRP_IN_OPEN) orelse return null;
        return item.value;
    }

    pub fn setIflaBrportMrpInOpen(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.IFLA_BRPORT_MRP_IN_OPEN, val);
    }

    pub fn hasIflaBrportMcastEhtHostsLimit(): bool {
        return _.has(BridgeConsts.IFLA_BRPORT_MCAST_EHT_HOSTS_LIMIT);
    }

    pub fn getIflaBrportMcastEhtHostsLimit(): ([]const u8)? {
        const item = _.find(BridgeConsts.IFLA_BRPORT_MCAST_EHT_HOSTS_LIMIT) orelse return null;
        return item.value;
    }

    pub fn setIflaBrportMcastEhtHostsLimit(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.IFLA_BRPORT_MCAST_EHT_HOSTS_LIMIT, val);
    }

    pub fn hasIflaBrportMcastEhtHostsCnt(): bool {
        return _.has(BridgeConsts.IFLA_BRPORT_MCAST_EHT_HOSTS_CNT);
    }

    pub fn getIflaBrportMcastEhtHostsCnt(): ([]const u8)? {
        const item = _.find(BridgeConsts.IFLA_BRPORT_MCAST_EHT_HOSTS_CNT) orelse return null;
        return item.value;
    }

    pub fn setIflaBrportMcastEhtHostsCnt(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.IFLA_BRPORT_MCAST_EHT_HOSTS_CNT, val);
    }

    pub fn hasIflaBrportLocked(): bool {
        return _.has(BridgeConsts.IFLA_BRPORT_LOCKED);
    }

    pub fn getIflaBrportLocked(): ([]const u8)? {
        const item = _.find(BridgeConsts.IFLA_BRPORT_LOCKED) orelse return null;
        return item.value;
    }

    pub fn setIflaBrportLocked(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.IFLA_BRPORT_LOCKED, val);
    }

    pub fn hasIflaBrportMab(): bool {
        return _.has(BridgeConsts.IFLA_BRPORT_MAB);
    }

    pub fn getIflaBrportMab(): ([]const u8)? {
        const item = _.find(BridgeConsts.IFLA_BRPORT_MAB) orelse return null;
        return item.value;
    }

    pub fn setIflaBrportMab(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.IFLA_BRPORT_MAB, val);
    }

    pub fn hasIflaBrportMcastNGroups(): bool {
        return _.has(BridgeConsts.IFLA_BRPORT_MCAST_N_GROUPS);
    }

    pub fn getIflaBrportMcastNGroups(): ([]const u8)? {
        const item = _.find(BridgeConsts.IFLA_BRPORT_MCAST_N_GROUPS) orelse return null;
        return item.value;
    }

    pub fn setIflaBrportMcastNGroups(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.IFLA_BRPORT_MCAST_N_GROUPS, val);
    }

    pub fn hasIflaBrportMcastMaxGroups(): bool {
        return _.has(BridgeConsts.IFLA_BRPORT_MCAST_MAX_GROUPS);
    }

    pub fn getIflaBrportMcastMaxGroups(): ([]const u8)? {
        const item = _.find(BridgeConsts.IFLA_BRPORT_MCAST_MAX_GROUPS) orelse return null;
        return item.value;
    }

    pub fn setIflaBrportMcastMaxGroups(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.IFLA_BRPORT_MCAST_MAX_GROUPS, val);
    }

    pub fn hasIflaBrportNeighVlanSuppress(): bool {
        return _.has(BridgeConsts.IFLA_BRPORT_NEIGH_VLAN_SUPPRESS);
    }

    pub fn getIflaBrportNeighVlanSuppress(): ([]const u8)? {
        const item = _.find(BridgeConsts.IFLA_BRPORT_NEIGH_VLAN_SUPPRESS) orelse return null;
        return item.value;
    }

    pub fn setIflaBrportNeighVlanSuppress(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.IFLA_BRPORT_NEIGH_VLAN_SUPPRESS, val);
    }

    pub fn hasIflaBrportBackupNhid(): bool {
        return _.has(BridgeConsts.IFLA_BRPORT_BACKUP_NHID);
    }

    pub fn getIflaBrportBackupNhid(): ([]const u8)? {
        const item = _.find(BridgeConsts.IFLA_BRPORT_BACKUP_NHID) orelse return null;
        return item.value;
    }

    pub fn setIflaBrportBackupNhid(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.IFLA_BRPORT_BACKUP_NHID, val);
    }

    pub fn hasIflaBrportNeighForwardGrat(): bool {
        return _.has(BridgeConsts.IFLA_BRPORT_NEIGH_FORWARD_GRAT);
    }

    pub fn getIflaBrportNeighForwardGrat(): ([]const u8)? {
        const item = _.find(BridgeConsts.IFLA_BRPORT_NEIGH_FORWARD_GRAT) orelse return null;
        return item.value;
    }

    pub fn setIflaBrportNeighForwardGrat(*_, val: []const u8): void! {
        try _.setRaw(BridgeConsts.IFLA_BRPORT_NEIGH_FORWARD_GRAT, val);
    }
}

/// Fixed-layout RTNetlink binary structure (4 bytes).
pub struct BridgeVlanInfo {
    flags: u16 = 0;
    vid: u16 = 0;

    pub const WIRE_LEN: usize = 4;

    pub static fn parse(b: []const u8): BridgeVlanInfo! {
        if (b.len < WIRE_LEN) return RouteDecodeErr.BufferTooSmall;
        return .{
            .flags = try readU16LeSafe(b[0..2]),
            .vid = try readU16LeSafe(b[2..4]),
        };
    }

    pub fn emit(buf: *RouteWireBuf): void! {
        try buf.writeU16Le(_.flags);
        try buf.writeU16Le(_.vid);
    }

    pub fn toBytes(allocator: std.mem.Allocator): ([]u8)! {
        let buf = RouteWireBuf.init(allocator);
        errdefer buf.deinit();
        try _.emit(&buf);
        return buf.toOwnedSlice();
    }
}

/// Fixed-layout RTNetlink binary structure (8 bytes).
pub struct BridgeMdbEntry {
    ifindex: u32 = 0;
    state: u8 = 0;
    flags: u8 = 0;
    vid: u16 = 0;

    pub const WIRE_LEN: usize = 8;

    pub static fn parse(b: []const u8): BridgeMdbEntry! {
        if (b.len < WIRE_LEN) return RouteDecodeErr.BufferTooSmall;
        return .{
            .ifindex = try readU32LeSafe(b[0..4]),
            .state = b[4],
            .flags = b[5],
            .vid = try readU16LeSafe(b[6..8]),
        };
    }

    pub fn emit(buf: *RouteWireBuf): void! {
        try buf.writeU32Le(_.ifindex);
        try buf.writeU8(_.state);
        try buf.writeU8(_.flags);
        try buf.writeU16Le(_.vid);
    }

    pub fn toBytes(allocator: std.mem.Allocator): ([]u8)! {
        let buf = RouteWireBuf.init(allocator);
        errdefer buf.deinit();
        try _.emit(&buf);
        return buf.toOwnedSlice();
    }
}
