// RTNetlink Tunnel/VLAN/VXLAN/Geneve/GRE/WireGuard/MacSec link info codec part 2.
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

pub const TunnelConstsB = struct {
    pub const HSR_PROTOCOL_PRP: u8 = 1;
    pub const IFLA_IPOIB_PKEY: u16 = 1;
    pub const IFLA_IPOIB_MODE: u16 = 2;
    pub const IFLA_IPOIB_UMCAST: u16 = 3;
    pub const IPOIB_MODE_DATAGRAM: u16 = 0;
    pub const IPOIB_MODE_CONNECTED: u16 = 1;
    pub const IFLA_IPTUN_LINK: u16 = 1;
    pub const IFLA_IPTUN_LOCAL: u16 = 2;
    pub const IFLA_IPTUN_REMOTE: u16 = 3;
    pub const IFLA_IPTUN_TTL: u16 = 4;
    pub const IFLA_IPTUN_TOS: u16 = 5;
    pub const IFLA_IPTUN_ENCAP_LIMIT: u16 = 6;
    pub const IFLA_IPTUN_FLOWINFO: u16 = 7;
    pub const IFLA_IPTUN_FLAGS: u16 = 8;
    pub const IFLA_IPTUN_PROTO: u16 = 9;
    pub const IFLA_IPTUN_PMTUDISC: u16 = 10;
    pub const IFLA_IPTUN_6RD_PREFIX: u16 = 11;
    pub const IFLA_IPTUN_6RD_RELAY_PREFIX: u16 = 12;
    pub const IFLA_IPTUN_6RD_PREFIXLEN: u16 = 13;
    pub const IFLA_IPTUN_6RD_RELAY_PREFIXLEN: u16 = 14;
    pub const IFLA_IPTUN_ENCAP_TYPE: u16 = 15;
    pub const IFLA_IPTUN_ENCAP_FLAGS: u16 = 16;
    pub const IFLA_IPTUN_ENCAP_SPORT: u16 = 17;
    pub const IFLA_IPTUN_ENCAP_DPORT: u16 = 18;
    pub const IFLA_IPTUN_COLLECT_METADATA: u16 = 19;
    pub const IFLA_IPTUN_FWMARK: u16 = 20;
    pub const TUNNEL_ENCAP_NONE: u16 = 0;
    pub const TUNNEL_ENCAP_FOU: u16 = 1;
    pub const TUNNEL_ENCAP_GUE: u16 = 2;
    pub const TUNNEL_ENCAP_MPLS: u16 = 3;
    pub const TUNNEL_ENCAP_FLAG_CSUM: u16 = 1 << 0;
    pub const TUNNEL_ENCAP_FLAG_CSUM6: u16 = 1 << 1;
    pub const TUNNEL_ENCAP_FLAG_REMCSUM: u16 = 1 << 2;
    pub const IFLA_IPVLAN_MODE: u16 = 1;
    pub const IFLA_IPVLAN_FLAGS: u16 = 2;
    pub const IPVLAN_MODE_L2: u16 = 0;
    pub const IPVLAN_MODE_L3: u16 = 1;
    pub const IPVLAN_MODE_L3S: u16 = 2;
    pub const IPVLAN_F_PRIVATE: u16 = 0x01;
    pub const IPVLAN_F_VEPA: u16 = 0x02;
    pub const IFLA_MACVLAN_MODE: u16 = 1;
    pub const IFLA_MACVLAN_FLAGS: u16 = 2;
    pub const IFLA_MACVLAN_MACADDR_MODE: u16 = 3;
    pub const IFLA_MACVLAN_MACADDR: u16 = 4;
    pub const IFLA_MACVLAN_MACADDR_DATA: u16 = 5;
    pub const IFLA_MACVLAN_MACADDR_COUNT: u16 = 6;
    pub const IFLA_MACVLAN_BC_QUEUE_LEN: u16 = 7;
    pub const IFLA_MACVLAN_BC_QUEUE_LEN_USED: u16 = 8;
    pub const IFLA_MACVLAN_BC_CUTOFF: u16 = 9;
    pub const MACVLAN_MODE_PRIVATE: u32 = 1;
    pub const MACVLAN_MODE_VEPA: u32 = 2;
    pub const MACVLAN_MODE_PASSTHRU: u32 = 8;
    pub const MACVLAN_MODE_SOURCE: u32 = 16;
    pub const MACVLAN_FLAG_NOPROMISC: u16 = 1;
    pub const MACVLAN_FLAG_NODST: u16 = 2;
    pub const MACVLAN_MACADDR_ADD: u32 = 0;
    pub const MACVLAN_MACADDR_DEL: u32 = 1;
    pub const MACVLAN_MACADDR_FLUSH: u32 = 2;
    pub const MACVLAN_MACADDR_SET: u32 = 3;
    pub const IFLA_MACSEC_SCI: u16 = 1;
    pub const IFLA_MACSEC_PORT: u16 = 2;
    pub const IFLA_MACSEC_ICV_LEN: u16 = 3;
    pub const IFLA_MACSEC_CIPHER_SUITE: u16 = 4;
    pub const IFLA_MACSEC_WINDOW: u16 = 5;
    pub const IFLA_MACSEC_ENCODING_SA: u16 = 6;
    pub const IFLA_MACSEC_ENCRYPT: u16 = 7;
    pub const IFLA_MACSEC_PROTECT: u16 = 8;
    pub const IFLA_MACSEC_INC_SCI: u16 = 9;
    pub const IFLA_MACSEC_ES: u16 = 10;
    pub const IFLA_MACSEC_SCB: u16 = 11;
    pub const IFLA_MACSEC_REPLAY_PROTECT: u16 = 12;
    pub const IFLA_MACSEC_VALIDATION: u16 = 13;
    pub const IFLA_MACSEC_OFFLOAD: u16 = 15;
    pub const MACSEC_VALIDATE_DISABLED: u8 = 0;
    pub const MACSEC_VALIDATE_CHECK: u8 = 1;
    pub const MACSEC_VALIDATE_STRICT: u8 = 2;
    pub const MACSEC_CIPHER_ID_GCM_AES_128: u64 = 0x0080C20001000001;
    pub const MACSEC_CIPHER_ID_GCM_AES_256: u64 = 0x0080C20001000002;
    pub const MACSEC_CIPHER_ID_GCM_AES_XPN_128: u64 = 0x0080C20001000003;
    pub const MACSEC_CIPHER_ID_GCM_AES_XPN_256: u64 = 0x0080C20001000004;
    pub const MACSEC_DEFAULT_CIPHER_ID: u64 = 0x0080020001000001;
    pub const NETKIT_L2: u32 = 0;
    pub const NETKIT_L3: u32 = 1;
    pub const NETKIT_PASS: u32 = 0;
    pub const NETKIT_DROP: u32 = 2;
    pub const NETKIT_REDIRECT: u32 = 7;
    pub const NETKIT_SCRUB_NONE: u32 = 0;
    pub const NETKIT_SCRUB_DEFAULT: u32 = 1;
    pub const IFLA_NETKIT_PEER_INFO: u16 = 1;
    pub const IFLA_NETKIT_PRIMARY: u16 = 2;
    pub const IFLA_NETKIT_POLICY: u16 = 3;
    pub const IFLA_NETKIT_PEER_POLICY: u16 = 4;
    pub const IFLA_NETKIT_MODE: u16 = 5;
    pub const IFLA_NETKIT_SCRUB: u16 = 6;
    pub const IFLA_NETKIT_PEER_SCRUB: u16 = 7;
    pub const IFLA_NETKIT_HEADROOM: u16 = 8;

    pub fn nameOf(val: u8): []const u8 {
        return switch (val) {
            HSR_PROTOCOL_PRP => "HSR_PROTOCOL_PRP",
            MACSEC_VALIDATE_DISABLED => "MACSEC_VALIDATE_DISABLED",
            MACSEC_VALIDATE_STRICT => "MACSEC_VALIDATE_STRICT",
            else => "UNKNOWN",
        };
    }

    pub fn isKnown(val: u8): bool {
        return switch (val) {
            HSR_PROTOCOL_PRP => true,
            MACSEC_VALIDATE_DISABLED => true,
            MACSEC_VALIDATE_STRICT => true,
            else => false,
        };
    }

    pub fn count(): usize {
        return 96;
    }
};

/// Typed RTNetlink NLA codec for TunnelInfoCodecB attributes.
pub struct TunnelInfoCodecB {
    allocator: std.mem.Allocator;
    items: std.ArrayListUnmanaged(RawRouteNla);

    pub static fn init(allocator: std.mem.Allocator): TunnelInfoCodecB {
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

    pub static fn parse(allocator: std.mem.Allocator, payload: []const u8): TunnelInfoCodecB! {
        const items = try parseRawNlas(allocator, payload);
        return .{ .allocator = allocator, .items = items };
    }

    pub fn hasIflaIpoibPkey(): bool {
        return _.has(TunnelConstsB.IFLA_IPOIB_PKEY);
    }

    pub fn getIflaIpoibPkey(): ([]const u8)? {
        const item = _.find(TunnelConstsB.IFLA_IPOIB_PKEY) orelse return null;
        return item.value;
    }

    pub fn setIflaIpoibPkey(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsB.IFLA_IPOIB_PKEY, val);
    }

    pub fn hasIflaIpoibMode(): bool {
        return _.has(TunnelConstsB.IFLA_IPOIB_MODE);
    }

    pub fn getIflaIpoibMode(): ([]const u8)? {
        const item = _.find(TunnelConstsB.IFLA_IPOIB_MODE) orelse return null;
        return item.value;
    }

    pub fn setIflaIpoibMode(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsB.IFLA_IPOIB_MODE, val);
    }

    pub fn hasIflaIpoibUmcast(): bool {
        return _.has(TunnelConstsB.IFLA_IPOIB_UMCAST);
    }

    pub fn getIflaIpoibUmcast(): ([]const u8)? {
        const item = _.find(TunnelConstsB.IFLA_IPOIB_UMCAST) orelse return null;
        return item.value;
    }

    pub fn setIflaIpoibUmcast(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsB.IFLA_IPOIB_UMCAST, val);
    }

    pub fn hasIpoibModeDatagram(): bool {
        return _.has(TunnelConstsB.IPOIB_MODE_DATAGRAM);
    }

    pub fn getIpoibModeDatagram(): ([]const u8)? {
        const item = _.find(TunnelConstsB.IPOIB_MODE_DATAGRAM) orelse return null;
        return item.value;
    }

    pub fn setIpoibModeDatagram(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsB.IPOIB_MODE_DATAGRAM, val);
    }

    pub fn hasIpoibModeConnected(): bool {
        return _.has(TunnelConstsB.IPOIB_MODE_CONNECTED);
    }

    pub fn getIpoibModeConnected(): ([]const u8)? {
        const item = _.find(TunnelConstsB.IPOIB_MODE_CONNECTED) orelse return null;
        return item.value;
    }

    pub fn setIpoibModeConnected(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsB.IPOIB_MODE_CONNECTED, val);
    }

    pub fn hasIflaIptunLink(): bool {
        return _.has(TunnelConstsB.IFLA_IPTUN_LINK);
    }

    pub fn getIflaIptunLink(): ([]const u8)? {
        const item = _.find(TunnelConstsB.IFLA_IPTUN_LINK) orelse return null;
        return item.value;
    }

    pub fn setIflaIptunLink(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsB.IFLA_IPTUN_LINK, val);
    }

    pub fn hasIflaIptunLocal(): bool {
        return _.has(TunnelConstsB.IFLA_IPTUN_LOCAL);
    }

    pub fn getIflaIptunLocal(): ([]const u8)? {
        const item = _.find(TunnelConstsB.IFLA_IPTUN_LOCAL) orelse return null;
        return item.value;
    }

    pub fn setIflaIptunLocal(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsB.IFLA_IPTUN_LOCAL, val);
    }

    pub fn hasIflaIptunRemote(): bool {
        return _.has(TunnelConstsB.IFLA_IPTUN_REMOTE);
    }

    pub fn getIflaIptunRemote(): ([]const u8)? {
        const item = _.find(TunnelConstsB.IFLA_IPTUN_REMOTE) orelse return null;
        return item.value;
    }

    pub fn setIflaIptunRemote(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsB.IFLA_IPTUN_REMOTE, val);
    }

    pub fn hasIflaIptunTtl(): bool {
        return _.has(TunnelConstsB.IFLA_IPTUN_TTL);
    }

    pub fn getIflaIptunTtl(): ([]const u8)? {
        const item = _.find(TunnelConstsB.IFLA_IPTUN_TTL) orelse return null;
        return item.value;
    }

    pub fn setIflaIptunTtl(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsB.IFLA_IPTUN_TTL, val);
    }

    pub fn hasIflaIptunTos(): bool {
        return _.has(TunnelConstsB.IFLA_IPTUN_TOS);
    }

    pub fn getIflaIptunTos(): ([]const u8)? {
        const item = _.find(TunnelConstsB.IFLA_IPTUN_TOS) orelse return null;
        return item.value;
    }

    pub fn setIflaIptunTos(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsB.IFLA_IPTUN_TOS, val);
    }

    pub fn hasIflaIptunEncapLimit(): bool {
        return _.has(TunnelConstsB.IFLA_IPTUN_ENCAP_LIMIT);
    }

    pub fn getIflaIptunEncapLimit(): ([]const u8)? {
        const item = _.find(TunnelConstsB.IFLA_IPTUN_ENCAP_LIMIT) orelse return null;
        return item.value;
    }

    pub fn setIflaIptunEncapLimit(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsB.IFLA_IPTUN_ENCAP_LIMIT, val);
    }

    pub fn hasIflaIptunFlowinfo(): bool {
        return _.has(TunnelConstsB.IFLA_IPTUN_FLOWINFO);
    }

    pub fn getIflaIptunFlowinfo(): ([]const u8)? {
        const item = _.find(TunnelConstsB.IFLA_IPTUN_FLOWINFO) orelse return null;
        return item.value;
    }

    pub fn setIflaIptunFlowinfo(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsB.IFLA_IPTUN_FLOWINFO, val);
    }

    pub fn hasIflaIptunFlags(): bool {
        return _.has(TunnelConstsB.IFLA_IPTUN_FLAGS);
    }

    pub fn getIflaIptunFlags(): ([]const u8)? {
        const item = _.find(TunnelConstsB.IFLA_IPTUN_FLAGS) orelse return null;
        return item.value;
    }

    pub fn setIflaIptunFlags(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsB.IFLA_IPTUN_FLAGS, val);
    }

    pub fn hasIflaIptunProto(): bool {
        return _.has(TunnelConstsB.IFLA_IPTUN_PROTO);
    }

    pub fn getIflaIptunProto(): ([]const u8)? {
        const item = _.find(TunnelConstsB.IFLA_IPTUN_PROTO) orelse return null;
        return item.value;
    }

    pub fn setIflaIptunProto(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsB.IFLA_IPTUN_PROTO, val);
    }

    pub fn hasIflaIptunPmtudisc(): bool {
        return _.has(TunnelConstsB.IFLA_IPTUN_PMTUDISC);
    }

    pub fn getIflaIptunPmtudisc(): ([]const u8)? {
        const item = _.find(TunnelConstsB.IFLA_IPTUN_PMTUDISC) orelse return null;
        return item.value;
    }

    pub fn setIflaIptunPmtudisc(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsB.IFLA_IPTUN_PMTUDISC, val);
    }

    pub fn hasIflaIptun6rdPrefix(): bool {
        return _.has(TunnelConstsB.IFLA_IPTUN_6RD_PREFIX);
    }

    pub fn getIflaIptun6rdPrefix(): ([]const u8)? {
        const item = _.find(TunnelConstsB.IFLA_IPTUN_6RD_PREFIX) orelse return null;
        return item.value;
    }

    pub fn setIflaIptun6rdPrefix(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsB.IFLA_IPTUN_6RD_PREFIX, val);
    }

    pub fn hasIflaIptun6rdRelayPrefix(): bool {
        return _.has(TunnelConstsB.IFLA_IPTUN_6RD_RELAY_PREFIX);
    }

    pub fn getIflaIptun6rdRelayPrefix(): ([]const u8)? {
        const item = _.find(TunnelConstsB.IFLA_IPTUN_6RD_RELAY_PREFIX) orelse return null;
        return item.value;
    }

    pub fn setIflaIptun6rdRelayPrefix(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsB.IFLA_IPTUN_6RD_RELAY_PREFIX, val);
    }

    pub fn hasIflaIptun6rdPrefixlen(): bool {
        return _.has(TunnelConstsB.IFLA_IPTUN_6RD_PREFIXLEN);
    }

    pub fn getIflaIptun6rdPrefixlen(): ([]const u8)? {
        const item = _.find(TunnelConstsB.IFLA_IPTUN_6RD_PREFIXLEN) orelse return null;
        return item.value;
    }

    pub fn setIflaIptun6rdPrefixlen(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsB.IFLA_IPTUN_6RD_PREFIXLEN, val);
    }

    pub fn hasIflaIptun6rdRelayPrefixlen(): bool {
        return _.has(TunnelConstsB.IFLA_IPTUN_6RD_RELAY_PREFIXLEN);
    }

    pub fn getIflaIptun6rdRelayPrefixlen(): ([]const u8)? {
        const item = _.find(TunnelConstsB.IFLA_IPTUN_6RD_RELAY_PREFIXLEN) orelse return null;
        return item.value;
    }

    pub fn setIflaIptun6rdRelayPrefixlen(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsB.IFLA_IPTUN_6RD_RELAY_PREFIXLEN, val);
    }

    pub fn hasIflaIptunEncapType(): bool {
        return _.has(TunnelConstsB.IFLA_IPTUN_ENCAP_TYPE);
    }

    pub fn getIflaIptunEncapType(): ([]const u8)? {
        const item = _.find(TunnelConstsB.IFLA_IPTUN_ENCAP_TYPE) orelse return null;
        return item.value;
    }

    pub fn setIflaIptunEncapType(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsB.IFLA_IPTUN_ENCAP_TYPE, val);
    }

    pub fn hasIflaIptunEncapFlags(): bool {
        return _.has(TunnelConstsB.IFLA_IPTUN_ENCAP_FLAGS);
    }

    pub fn getIflaIptunEncapFlags(): ([]const u8)? {
        const item = _.find(TunnelConstsB.IFLA_IPTUN_ENCAP_FLAGS) orelse return null;
        return item.value;
    }

    pub fn setIflaIptunEncapFlags(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsB.IFLA_IPTUN_ENCAP_FLAGS, val);
    }

    pub fn hasIflaIptunEncapSport(): bool {
        return _.has(TunnelConstsB.IFLA_IPTUN_ENCAP_SPORT);
    }

    pub fn getIflaIptunEncapSport(): ([]const u8)? {
        const item = _.find(TunnelConstsB.IFLA_IPTUN_ENCAP_SPORT) orelse return null;
        return item.value;
    }

    pub fn setIflaIptunEncapSport(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsB.IFLA_IPTUN_ENCAP_SPORT, val);
    }

    pub fn hasIflaIptunEncapDport(): bool {
        return _.has(TunnelConstsB.IFLA_IPTUN_ENCAP_DPORT);
    }

    pub fn getIflaIptunEncapDport(): ([]const u8)? {
        const item = _.find(TunnelConstsB.IFLA_IPTUN_ENCAP_DPORT) orelse return null;
        return item.value;
    }

    pub fn setIflaIptunEncapDport(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsB.IFLA_IPTUN_ENCAP_DPORT, val);
    }

    pub fn hasIflaIptunCollectMetadata(): bool {
        return _.has(TunnelConstsB.IFLA_IPTUN_COLLECT_METADATA);
    }

    pub fn getIflaIptunCollectMetadata(): ([]const u8)? {
        const item = _.find(TunnelConstsB.IFLA_IPTUN_COLLECT_METADATA) orelse return null;
        return item.value;
    }

    pub fn setIflaIptunCollectMetadata(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsB.IFLA_IPTUN_COLLECT_METADATA, val);
    }

    pub fn hasIflaIptunFwmark(): bool {
        return _.has(TunnelConstsB.IFLA_IPTUN_FWMARK);
    }

    pub fn getIflaIptunFwmark(): ([]const u8)? {
        const item = _.find(TunnelConstsB.IFLA_IPTUN_FWMARK) orelse return null;
        return item.value;
    }

    pub fn setIflaIptunFwmark(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsB.IFLA_IPTUN_FWMARK, val);
    }

    pub fn hasTunnelEncapNone(): bool {
        return _.has(TunnelConstsB.TUNNEL_ENCAP_NONE);
    }

    pub fn getTunnelEncapNone(): ([]const u8)? {
        const item = _.find(TunnelConstsB.TUNNEL_ENCAP_NONE) orelse return null;
        return item.value;
    }

    pub fn setTunnelEncapNone(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsB.TUNNEL_ENCAP_NONE, val);
    }

    pub fn hasTunnelEncapFou(): bool {
        return _.has(TunnelConstsB.TUNNEL_ENCAP_FOU);
    }

    pub fn getTunnelEncapFou(): ([]const u8)? {
        const item = _.find(TunnelConstsB.TUNNEL_ENCAP_FOU) orelse return null;
        return item.value;
    }

    pub fn setTunnelEncapFou(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsB.TUNNEL_ENCAP_FOU, val);
    }

    pub fn hasTunnelEncapGue(): bool {
        return _.has(TunnelConstsB.TUNNEL_ENCAP_GUE);
    }

    pub fn getTunnelEncapGue(): ([]const u8)? {
        const item = _.find(TunnelConstsB.TUNNEL_ENCAP_GUE) orelse return null;
        return item.value;
    }

    pub fn setTunnelEncapGue(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsB.TUNNEL_ENCAP_GUE, val);
    }

    pub fn hasTunnelEncapMpls(): bool {
        return _.has(TunnelConstsB.TUNNEL_ENCAP_MPLS);
    }

    pub fn getTunnelEncapMpls(): ([]const u8)? {
        const item = _.find(TunnelConstsB.TUNNEL_ENCAP_MPLS) orelse return null;
        return item.value;
    }

    pub fn setTunnelEncapMpls(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsB.TUNNEL_ENCAP_MPLS, val);
    }

    pub fn hasTunnelEncapFlagCsum(): bool {
        return _.has(TunnelConstsB.TUNNEL_ENCAP_FLAG_CSUM);
    }

    pub fn getTunnelEncapFlagCsum(): ([]const u8)? {
        const item = _.find(TunnelConstsB.TUNNEL_ENCAP_FLAG_CSUM) orelse return null;
        return item.value;
    }

    pub fn setTunnelEncapFlagCsum(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsB.TUNNEL_ENCAP_FLAG_CSUM, val);
    }

    pub fn hasTunnelEncapFlagCsum6(): bool {
        return _.has(TunnelConstsB.TUNNEL_ENCAP_FLAG_CSUM6);
    }

    pub fn getTunnelEncapFlagCsum6(): ([]const u8)? {
        const item = _.find(TunnelConstsB.TUNNEL_ENCAP_FLAG_CSUM6) orelse return null;
        return item.value;
    }

    pub fn setTunnelEncapFlagCsum6(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsB.TUNNEL_ENCAP_FLAG_CSUM6, val);
    }

    pub fn hasTunnelEncapFlagRemcsum(): bool {
        return _.has(TunnelConstsB.TUNNEL_ENCAP_FLAG_REMCSUM);
    }

    pub fn getTunnelEncapFlagRemcsum(): ([]const u8)? {
        const item = _.find(TunnelConstsB.TUNNEL_ENCAP_FLAG_REMCSUM) orelse return null;
        return item.value;
    }

    pub fn setTunnelEncapFlagRemcsum(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsB.TUNNEL_ENCAP_FLAG_REMCSUM, val);
    }

    pub fn hasIflaIpvlanMode(): bool {
        return _.has(TunnelConstsB.IFLA_IPVLAN_MODE);
    }

    pub fn getIflaIpvlanMode(): ([]const u8)? {
        const item = _.find(TunnelConstsB.IFLA_IPVLAN_MODE) orelse return null;
        return item.value;
    }

    pub fn setIflaIpvlanMode(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsB.IFLA_IPVLAN_MODE, val);
    }

    pub fn hasIflaIpvlanFlags(): bool {
        return _.has(TunnelConstsB.IFLA_IPVLAN_FLAGS);
    }

    pub fn getIflaIpvlanFlags(): ([]const u8)? {
        const item = _.find(TunnelConstsB.IFLA_IPVLAN_FLAGS) orelse return null;
        return item.value;
    }

    pub fn setIflaIpvlanFlags(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsB.IFLA_IPVLAN_FLAGS, val);
    }

    pub fn hasIpvlanModeL2(): bool {
        return _.has(TunnelConstsB.IPVLAN_MODE_L2);
    }

    pub fn getIpvlanModeL2(): ([]const u8)? {
        const item = _.find(TunnelConstsB.IPVLAN_MODE_L2) orelse return null;
        return item.value;
    }

    pub fn setIpvlanModeL2(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsB.IPVLAN_MODE_L2, val);
    }

    pub fn hasIpvlanModeL3(): bool {
        return _.has(TunnelConstsB.IPVLAN_MODE_L3);
    }

    pub fn getIpvlanModeL3(): ([]const u8)? {
        const item = _.find(TunnelConstsB.IPVLAN_MODE_L3) orelse return null;
        return item.value;
    }

    pub fn setIpvlanModeL3(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsB.IPVLAN_MODE_L3, val);
    }

    pub fn hasIpvlanModeL3s(): bool {
        return _.has(TunnelConstsB.IPVLAN_MODE_L3S);
    }

    pub fn getIpvlanModeL3s(): ([]const u8)? {
        const item = _.find(TunnelConstsB.IPVLAN_MODE_L3S) orelse return null;
        return item.value;
    }

    pub fn setIpvlanModeL3s(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsB.IPVLAN_MODE_L3S, val);
    }

    pub fn hasIpvlanFPrivate(): bool {
        return _.has(TunnelConstsB.IPVLAN_F_PRIVATE);
    }

    pub fn getIpvlanFPrivate(): ([]const u8)? {
        const item = _.find(TunnelConstsB.IPVLAN_F_PRIVATE) orelse return null;
        return item.value;
    }

    pub fn setIpvlanFPrivate(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsB.IPVLAN_F_PRIVATE, val);
    }

    pub fn hasIpvlanFVepa(): bool {
        return _.has(TunnelConstsB.IPVLAN_F_VEPA);
    }

    pub fn getIpvlanFVepa(): ([]const u8)? {
        const item = _.find(TunnelConstsB.IPVLAN_F_VEPA) orelse return null;
        return item.value;
    }

    pub fn setIpvlanFVepa(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsB.IPVLAN_F_VEPA, val);
    }

    pub fn hasIflaMacvlanMode(): bool {
        return _.has(TunnelConstsB.IFLA_MACVLAN_MODE);
    }

    pub fn getIflaMacvlanMode(): ([]const u8)? {
        const item = _.find(TunnelConstsB.IFLA_MACVLAN_MODE) orelse return null;
        return item.value;
    }

    pub fn setIflaMacvlanMode(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsB.IFLA_MACVLAN_MODE, val);
    }

    pub fn hasIflaMacvlanFlags(): bool {
        return _.has(TunnelConstsB.IFLA_MACVLAN_FLAGS);
    }

    pub fn getIflaMacvlanFlags(): ([]const u8)? {
        const item = _.find(TunnelConstsB.IFLA_MACVLAN_FLAGS) orelse return null;
        return item.value;
    }

    pub fn setIflaMacvlanFlags(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsB.IFLA_MACVLAN_FLAGS, val);
    }

    pub fn hasIflaMacvlanMacaddrMode(): bool {
        return _.has(TunnelConstsB.IFLA_MACVLAN_MACADDR_MODE);
    }

    pub fn getIflaMacvlanMacaddrMode(): ([]const u8)? {
        const item = _.find(TunnelConstsB.IFLA_MACVLAN_MACADDR_MODE) orelse return null;
        return item.value;
    }

    pub fn setIflaMacvlanMacaddrMode(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsB.IFLA_MACVLAN_MACADDR_MODE, val);
    }

    pub fn hasIflaMacvlanMacaddr(): bool {
        return _.has(TunnelConstsB.IFLA_MACVLAN_MACADDR);
    }

    pub fn getIflaMacvlanMacaddr(): ([]const u8)? {
        const item = _.find(TunnelConstsB.IFLA_MACVLAN_MACADDR) orelse return null;
        return item.value;
    }

    pub fn setIflaMacvlanMacaddr(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsB.IFLA_MACVLAN_MACADDR, val);
    }

    pub fn hasIflaMacvlanMacaddrData(): bool {
        return _.has(TunnelConstsB.IFLA_MACVLAN_MACADDR_DATA);
    }

    pub fn getIflaMacvlanMacaddrData(): ([]const u8)? {
        const item = _.find(TunnelConstsB.IFLA_MACVLAN_MACADDR_DATA) orelse return null;
        return item.value;
    }

    pub fn setIflaMacvlanMacaddrData(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsB.IFLA_MACVLAN_MACADDR_DATA, val);
    }

    pub fn hasIflaMacvlanMacaddrCount(): bool {
        return _.has(TunnelConstsB.IFLA_MACVLAN_MACADDR_COUNT);
    }

    pub fn getIflaMacvlanMacaddrCount(): ([]const u8)? {
        const item = _.find(TunnelConstsB.IFLA_MACVLAN_MACADDR_COUNT) orelse return null;
        return item.value;
    }

    pub fn setIflaMacvlanMacaddrCount(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsB.IFLA_MACVLAN_MACADDR_COUNT, val);
    }

    pub fn hasIflaMacvlanBcQueueLen(): bool {
        return _.has(TunnelConstsB.IFLA_MACVLAN_BC_QUEUE_LEN);
    }

    pub fn getIflaMacvlanBcQueueLen(): ([]const u8)? {
        const item = _.find(TunnelConstsB.IFLA_MACVLAN_BC_QUEUE_LEN) orelse return null;
        return item.value;
    }

    pub fn setIflaMacvlanBcQueueLen(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsB.IFLA_MACVLAN_BC_QUEUE_LEN, val);
    }

    pub fn hasIflaMacvlanBcQueueLenUsed(): bool {
        return _.has(TunnelConstsB.IFLA_MACVLAN_BC_QUEUE_LEN_USED);
    }

    pub fn getIflaMacvlanBcQueueLenUsed(): ([]const u8)? {
        const item = _.find(TunnelConstsB.IFLA_MACVLAN_BC_QUEUE_LEN_USED) orelse return null;
        return item.value;
    }

    pub fn setIflaMacvlanBcQueueLenUsed(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsB.IFLA_MACVLAN_BC_QUEUE_LEN_USED, val);
    }

    pub fn hasIflaMacvlanBcCutoff(): bool {
        return _.has(TunnelConstsB.IFLA_MACVLAN_BC_CUTOFF);
    }

    pub fn getIflaMacvlanBcCutoff(): ([]const u8)? {
        const item = _.find(TunnelConstsB.IFLA_MACVLAN_BC_CUTOFF) orelse return null;
        return item.value;
    }

    pub fn setIflaMacvlanBcCutoff(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsB.IFLA_MACVLAN_BC_CUTOFF, val);
    }

    pub fn hasMacvlanFlagNopromisc(): bool {
        return _.has(TunnelConstsB.MACVLAN_FLAG_NOPROMISC);
    }

    pub fn getMacvlanFlagNopromisc(): ([]const u8)? {
        const item = _.find(TunnelConstsB.MACVLAN_FLAG_NOPROMISC) orelse return null;
        return item.value;
    }

    pub fn setMacvlanFlagNopromisc(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsB.MACVLAN_FLAG_NOPROMISC, val);
    }

    pub fn hasMacvlanFlagNodst(): bool {
        return _.has(TunnelConstsB.MACVLAN_FLAG_NODST);
    }

    pub fn getMacvlanFlagNodst(): ([]const u8)? {
        const item = _.find(TunnelConstsB.MACVLAN_FLAG_NODST) orelse return null;
        return item.value;
    }

    pub fn setMacvlanFlagNodst(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsB.MACVLAN_FLAG_NODST, val);
    }

    pub fn hasIflaMacsecSci(): bool {
        return _.has(TunnelConstsB.IFLA_MACSEC_SCI);
    }

    pub fn getIflaMacsecSci(): ([]const u8)? {
        const item = _.find(TunnelConstsB.IFLA_MACSEC_SCI) orelse return null;
        return item.value;
    }

    pub fn setIflaMacsecSci(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsB.IFLA_MACSEC_SCI, val);
    }

    pub fn hasIflaMacsecPort(): bool {
        return _.has(TunnelConstsB.IFLA_MACSEC_PORT);
    }

    pub fn getIflaMacsecPort(): ([]const u8)? {
        const item = _.find(TunnelConstsB.IFLA_MACSEC_PORT) orelse return null;
        return item.value;
    }

    pub fn setIflaMacsecPort(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsB.IFLA_MACSEC_PORT, val);
    }

    pub fn hasIflaMacsecIcvLen(): bool {
        return _.has(TunnelConstsB.IFLA_MACSEC_ICV_LEN);
    }

    pub fn getIflaMacsecIcvLen(): ([]const u8)? {
        const item = _.find(TunnelConstsB.IFLA_MACSEC_ICV_LEN) orelse return null;
        return item.value;
    }

    pub fn setIflaMacsecIcvLen(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsB.IFLA_MACSEC_ICV_LEN, val);
    }

    pub fn hasIflaMacsecCipherSuite(): bool {
        return _.has(TunnelConstsB.IFLA_MACSEC_CIPHER_SUITE);
    }

    pub fn getIflaMacsecCipherSuite(): ([]const u8)? {
        const item = _.find(TunnelConstsB.IFLA_MACSEC_CIPHER_SUITE) orelse return null;
        return item.value;
    }

    pub fn setIflaMacsecCipherSuite(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsB.IFLA_MACSEC_CIPHER_SUITE, val);
    }

    pub fn hasIflaMacsecWindow(): bool {
        return _.has(TunnelConstsB.IFLA_MACSEC_WINDOW);
    }

    pub fn getIflaMacsecWindow(): ([]const u8)? {
        const item = _.find(TunnelConstsB.IFLA_MACSEC_WINDOW) orelse return null;
        return item.value;
    }

    pub fn setIflaMacsecWindow(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsB.IFLA_MACSEC_WINDOW, val);
    }

    pub fn hasIflaMacsecEncodingSa(): bool {
        return _.has(TunnelConstsB.IFLA_MACSEC_ENCODING_SA);
    }

    pub fn getIflaMacsecEncodingSa(): ([]const u8)? {
        const item = _.find(TunnelConstsB.IFLA_MACSEC_ENCODING_SA) orelse return null;
        return item.value;
    }

    pub fn setIflaMacsecEncodingSa(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsB.IFLA_MACSEC_ENCODING_SA, val);
    }

    pub fn hasIflaMacsecEncrypt(): bool {
        return _.has(TunnelConstsB.IFLA_MACSEC_ENCRYPT);
    }

    pub fn getIflaMacsecEncrypt(): ([]const u8)? {
        const item = _.find(TunnelConstsB.IFLA_MACSEC_ENCRYPT) orelse return null;
        return item.value;
    }

    pub fn setIflaMacsecEncrypt(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsB.IFLA_MACSEC_ENCRYPT, val);
    }

    pub fn hasIflaMacsecProtect(): bool {
        return _.has(TunnelConstsB.IFLA_MACSEC_PROTECT);
    }

    pub fn getIflaMacsecProtect(): ([]const u8)? {
        const item = _.find(TunnelConstsB.IFLA_MACSEC_PROTECT) orelse return null;
        return item.value;
    }

    pub fn setIflaMacsecProtect(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsB.IFLA_MACSEC_PROTECT, val);
    }

    pub fn hasIflaMacsecIncSci(): bool {
        return _.has(TunnelConstsB.IFLA_MACSEC_INC_SCI);
    }

    pub fn getIflaMacsecIncSci(): ([]const u8)? {
        const item = _.find(TunnelConstsB.IFLA_MACSEC_INC_SCI) orelse return null;
        return item.value;
    }

    pub fn setIflaMacsecIncSci(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsB.IFLA_MACSEC_INC_SCI, val);
    }

    pub fn hasIflaMacsecEs(): bool {
        return _.has(TunnelConstsB.IFLA_MACSEC_ES);
    }

    pub fn getIflaMacsecEs(): ([]const u8)? {
        const item = _.find(TunnelConstsB.IFLA_MACSEC_ES) orelse return null;
        return item.value;
    }

    pub fn setIflaMacsecEs(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsB.IFLA_MACSEC_ES, val);
    }

    pub fn hasIflaMacsecScb(): bool {
        return _.has(TunnelConstsB.IFLA_MACSEC_SCB);
    }

    pub fn getIflaMacsecScb(): ([]const u8)? {
        const item = _.find(TunnelConstsB.IFLA_MACSEC_SCB) orelse return null;
        return item.value;
    }

    pub fn setIflaMacsecScb(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsB.IFLA_MACSEC_SCB, val);
    }

    pub fn hasIflaMacsecReplayProtect(): bool {
        return _.has(TunnelConstsB.IFLA_MACSEC_REPLAY_PROTECT);
    }

    pub fn getIflaMacsecReplayProtect(): ([]const u8)? {
        const item = _.find(TunnelConstsB.IFLA_MACSEC_REPLAY_PROTECT) orelse return null;
        return item.value;
    }

    pub fn setIflaMacsecReplayProtect(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsB.IFLA_MACSEC_REPLAY_PROTECT, val);
    }

    pub fn hasIflaMacsecValidation(): bool {
        return _.has(TunnelConstsB.IFLA_MACSEC_VALIDATION);
    }

    pub fn getIflaMacsecValidation(): ([]const u8)? {
        const item = _.find(TunnelConstsB.IFLA_MACSEC_VALIDATION) orelse return null;
        return item.value;
    }

    pub fn setIflaMacsecValidation(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsB.IFLA_MACSEC_VALIDATION, val);
    }

    pub fn hasIflaMacsecOffload(): bool {
        return _.has(TunnelConstsB.IFLA_MACSEC_OFFLOAD);
    }

    pub fn getIflaMacsecOffload(): ([]const u8)? {
        const item = _.find(TunnelConstsB.IFLA_MACSEC_OFFLOAD) orelse return null;
        return item.value;
    }

    pub fn setIflaMacsecOffload(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsB.IFLA_MACSEC_OFFLOAD, val);
    }

    pub fn hasIflaNetkitPeerInfo(): bool {
        return _.has(TunnelConstsB.IFLA_NETKIT_PEER_INFO);
    }

    pub fn getIflaNetkitPeerInfo(): ([]const u8)? {
        const item = _.find(TunnelConstsB.IFLA_NETKIT_PEER_INFO) orelse return null;
        return item.value;
    }

    pub fn setIflaNetkitPeerInfo(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsB.IFLA_NETKIT_PEER_INFO, val);
    }

    pub fn hasIflaNetkitPrimary(): bool {
        return _.has(TunnelConstsB.IFLA_NETKIT_PRIMARY);
    }

    pub fn getIflaNetkitPrimary(): ([]const u8)? {
        const item = _.find(TunnelConstsB.IFLA_NETKIT_PRIMARY) orelse return null;
        return item.value;
    }

    pub fn setIflaNetkitPrimary(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsB.IFLA_NETKIT_PRIMARY, val);
    }

    pub fn hasIflaNetkitPolicy(): bool {
        return _.has(TunnelConstsB.IFLA_NETKIT_POLICY);
    }

    pub fn getIflaNetkitPolicy(): ([]const u8)? {
        const item = _.find(TunnelConstsB.IFLA_NETKIT_POLICY) orelse return null;
        return item.value;
    }

    pub fn setIflaNetkitPolicy(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsB.IFLA_NETKIT_POLICY, val);
    }

    pub fn hasIflaNetkitPeerPolicy(): bool {
        return _.has(TunnelConstsB.IFLA_NETKIT_PEER_POLICY);
    }

    pub fn getIflaNetkitPeerPolicy(): ([]const u8)? {
        const item = _.find(TunnelConstsB.IFLA_NETKIT_PEER_POLICY) orelse return null;
        return item.value;
    }

    pub fn setIflaNetkitPeerPolicy(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsB.IFLA_NETKIT_PEER_POLICY, val);
    }

    pub fn hasIflaNetkitMode(): bool {
        return _.has(TunnelConstsB.IFLA_NETKIT_MODE);
    }

    pub fn getIflaNetkitMode(): ([]const u8)? {
        const item = _.find(TunnelConstsB.IFLA_NETKIT_MODE) orelse return null;
        return item.value;
    }

    pub fn setIflaNetkitMode(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsB.IFLA_NETKIT_MODE, val);
    }

    pub fn hasIflaNetkitScrub(): bool {
        return _.has(TunnelConstsB.IFLA_NETKIT_SCRUB);
    }

    pub fn getIflaNetkitScrub(): ([]const u8)? {
        const item = _.find(TunnelConstsB.IFLA_NETKIT_SCRUB) orelse return null;
        return item.value;
    }

    pub fn setIflaNetkitScrub(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsB.IFLA_NETKIT_SCRUB, val);
    }

    pub fn hasIflaNetkitPeerScrub(): bool {
        return _.has(TunnelConstsB.IFLA_NETKIT_PEER_SCRUB);
    }

    pub fn getIflaNetkitPeerScrub(): ([]const u8)? {
        const item = _.find(TunnelConstsB.IFLA_NETKIT_PEER_SCRUB) orelse return null;
        return item.value;
    }

    pub fn setIflaNetkitPeerScrub(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsB.IFLA_NETKIT_PEER_SCRUB, val);
    }

    pub fn hasIflaNetkitHeadroom(): bool {
        return _.has(TunnelConstsB.IFLA_NETKIT_HEADROOM);
    }

    pub fn getIflaNetkitHeadroom(): ([]const u8)? {
        const item = _.find(TunnelConstsB.IFLA_NETKIT_HEADROOM) orelse return null;
        return item.value;
    }

    pub fn setIflaNetkitHeadroom(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsB.IFLA_NETKIT_HEADROOM, val);
    }
}
